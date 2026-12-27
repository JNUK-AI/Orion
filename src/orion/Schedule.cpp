#include "orion/PhysicalProfile.h"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <orion/Schedule.h>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace orion {
namespace {
/// @brief Store an unsigned time count.
/// @details The scale specifies the units.
using Count = std::uint64_t;
/// @brief Store the actions for one boundary or tick.
/// @details Preserve execution order after compilation.
using Batch                 = std::vector<ScheduledAction>;
constexpr Count hostRate    = 60; ///< Host ticks per second.
constexpr Count scaleLimit  = 1000000000; ///< Maximum common units per second.
constexpr Count tickLimit   = 60000; ///< Maximum host ticks per program.
constexpr Count actionLimit = 250000; ///< Maximum operations per program.
constexpr Count solverLimit = 64; ///< Maximum simultaneous participants.

/// @brief Reject a malformed plan.
/// @details Failure prevents publication of the program.
/// @param valid Required condition.
void requireTiming(bool valid)
{
    if (!valid) {
        throw std::invalid_argument("Invalid or unreachable schedule boundary");
    }
}

/// @brief Bound schedule storage and arithmetic.
/// @details Throw before allocation or multiplication.
/// @param valid True within the supported range.
void requireCapacity(bool valid)
{
    if (!valid) {
        throw std::overflow_error("Schedule capacity exceeded");
    }
}

/// @brief Reduce an exact offset.
/// @details Reject a zero denominator.
/// @param value Seconds as a ratio.
/// @return Reduced ratio.
ScenarioTime reduced(ScenarioTime value)
{
    requireTiming(value.denominator != 0);
    const Count divisor = std::gcd(value.numerator, value.denominator);
    return { .numerator = value.numerator / divisor, .denominator = value.denominator / divisor };
}

/// @brief Include one period in the common time base.
/// @details Divide before multiplication to avoid intermediate overflow.
/// @param scale Current units per second.
/// @param time Required exact offset.
void includeTime(Count& scale, ScenarioTime time)
{
    const Count denominator = reduced(time).denominator;
    const Count factor      = denominator / std::gcd(denominator, scale);
    requireCapacity(factor <= scaleLimit / scale);
    scale *= factor;
}

/// @brief Check names and compute the communication rate.
/// @details The host is always present.
/// @param plan Complete declaration.
/// @return Common units per second.
Count resolution(const SchedulePlan& plan)
{
    requireTiming((plan.hostTicks > 0) && !plan.solvers.empty());
    requireCapacity(
        (plan.hostTicks <= tickLimit) && (plan.solvers.size() <= solverLimit) && (plan.events.size() <= actionLimit));
    Count scale = hostRate;
    std::set<std::string> keys;
    for (const SolverTiming& solver : plan.solvers) {
        requireTiming(!solver.key.empty() && keys.insert(solver.key).second);
        for (const ScenarioTime time : { solver.input, solver.output, solver.maximum, solver.quantum }) {
            requireTiming(time.numerator > 0);
            includeTime(scale, time);
        }
    }
    for (const ScheduleEvent& event : plan.events) {
        requireTiming(!event.key.empty() && keys.insert(event.key).second);
        includeTime(scale, event.at);
    }
    return scale;
}

/// @brief Convert a reduced time to exact units.
/// @details The scale already includes every denominator.
/// @param time Rational seconds.
/// @param scale Units per second.
/// @return Nonnegative unit count.
Count units(ScenarioTime time, Count scale)
{
    const ScenarioTime ratio = reduced(time);
    const Count factor       = scale / ratio.denominator;
    requireCapacity(ratio.numerator <= std::numeric_limits<Count>::max() / factor);
    return ratio.numerator * factor;
}

/// @brief Store an admitted participant on the common lattice.
/// @details Keep a copy of the declared timing policy.
struct Participant final {
    SolverTiming solver; ///< Original timing policy.
    Count input; ///< Sample period.
    Count output; ///< Publication period.
    Count maximum; ///< Internal step bound.
    Count quantum; ///< Required step divisor.
};

/// @brief Check local timing constraints.
/// @details Round the step bound down to a supported multiple.
/// @param solver Participant declaration.
/// @param scale Common units per second.
/// @return Validated periods.
Participant admit(const SolverTiming& solver, Count scale)
{
    const Count maximum = units(solver.maximum, scale);
    const Count quantum = units(solver.quantum, scale);
    requireTiming(maximum >= quantum);
    requireTiming((solver.policy == InputPolicy::Hold) || (solver.policy == InputPolicy::Exact));
    const Count input  = units(solver.input, scale);
    const Count output = units(solver.output, scale);
    requireTiming(((input % quantum) == 0) && ((output % quantum) == 0));
    return {
        .solver = solver, .input = input, .output = output, .maximum = maximum - (maximum % quantum), .quantum = quantum
    };
}

/// @brief Collect a finite program before any execution.
/// @details Every participant reaches the same communication boundaries.
struct Compiler final {
    Count scale; ///< Common units per second.
    Count horizon; ///< End of the last complete host tick.
    std::map<Count, Batch> marks; ///< Ordered communication boundaries.
    Count actions = 0; ///< Storage consumed by all operations.
};

/// @brief Mark periodic input or output times.
/// @details Sample at zero. Publish only after a complete period.
/// @param compiler Program under construction.
/// @param participant Checked solver.
/// @param kind Input or output.
void periodic(Compiler& compiler, const Participant& participant, ActionKind kind)
{
    const bool input   = kind == ActionKind::Input;
    const Count period = input ? participant.input : participant.output;
    const Count last   = input ? compiler.horizon - 1 : compiler.horizon;
    for (Count time = input ? 0 : period; time <= last;) {
        ++compiler.actions;
        requireCapacity(compiler.actions <= actionLimit);
        const ScenarioTime instant { .numerator = time, .denominator = compiler.scale };
        compiler.marks[time].push_back({ .kind = kind,
            .key                               = participant.solver.key,
            .phase                             = participant.solver.phase,
            .begin                             = instant,
            .end                               = instant });
        if (period > last - time) {
            break;
        }
        time += period;
    }
}

/// @brief Subcycle one participant to the next boundary.
/// @details Require the declared sample support at every internal step.
/// @param compiler Program under construction.
/// @param participant Checked solver.
/// @param start Opening boundary.
/// @param end Next common instant.
/// @param batch Accumulated instructions for this tick.
void integrate(Compiler& compiler, const Participant& participant, Count start, Count end, Batch& batch)
{
    requireTiming(((end - start) % participant.quantum) == 0);
    while (start < end) {
        requireTiming((participant.solver.policy == InputPolicy::Hold) || ((start % participant.input) == 0));
        const Count next = start + std::min(end - start, participant.maximum);
        ++compiler.actions;
        requireCapacity(compiler.actions <= actionLimit);
        batch.push_back({ .kind = ActionKind::Integrate,
            .key                = participant.solver.key,
            .phase              = participant.solver.phase,
            .begin              = { .numerator = start, .denominator = compiler.scale },
            .end                = { .numerator = next, .denominator = compiler.scale } });
        start = next;
    }
}

/// @brief Order operations at equal instants.
/// @details Complete integration before communication. Use phase then stable name.
/// @param action One scheduled operation.
/// @return Lexicographic ordering key.
std::tuple<Count, bool, unsigned, std::string_view, ActionKind> orderKey(const ScheduledAction& action)
{
    return std::tuple { action.end.numerator, action.kind != ActionKind::Integrate, action.phase,
        std::string_view(action.key), action.kind };
}
}

Schedule::Schedule(const SchedulePlan& plan)
    : scale(resolution(plan))
    , program(plan.hostTicks)
{
    const Count stride = scale / hostRate;
    Compiler compiler { .scale = scale, .horizon = stride * plan.hostTicks, .marks = { } };
    for (Count time = stride; time <= compiler.horizon; time += stride) {
        compiler.marks.try_emplace(time);
    }
    std::vector<Participant> participants;
    for (const SolverTiming& solver : plan.solvers) {
        const Participant participant = admit(solver, scale);
        participants.push_back(participant);
        periodic(compiler, participant, ActionKind::Input);
        periodic(compiler, participant, ActionKind::Output);
    }
    for (const ScheduleEvent& event : plan.events) {
        const Count time = units(event.at, scale);
        requireTiming(time <= compiler.horizon);
        ++compiler.actions;
        requireCapacity(compiler.actions <= actionLimit);
        const ScenarioTime instant { .numerator = time, .denominator = scale };
        compiler.marks[time].push_back(
            { .kind = ActionKind::Event, .key = event.key, .phase = event.phase, .begin = instant, .end = instant });
    }
    Count previous = 0;
    for (const auto& [time, communication] : compiler.marks) {
        Batch& batch = program.at(previous / stride);
        for (const Participant& participant : participants) {
            integrate(compiler, participant, previous, time, batch);
        }
        batch.insert(batch.end(), communication.begin(), communication.end());
        previous = time;
    }
    for (Batch& batch : program) {
        std::ranges::sort(batch, { }, orderKey);
    }
}

Schedule::Schedule(const SchedulePlan& plan, PhysicalClock position)
    : Schedule(plan)
{
    requireTiming((position.tick <= program.size()) && (position.fraction >= 0) && (position.fraction <= 0));
    cursor = position.tick;
}

ScenarioTime Schedule::elapsed() const
{
    return { .numerator = cursor * (scale / hostRate), .denominator = scale };
}

std::span<const ScheduledAction> Schedule::instructions(PhysicalClock clock) const
{
    requireTiming(
        (cursor < program.size()) && (clock.tick == cursor) && (clock.fraction >= 0) && (clock.fraction <= 0));
    return program.at(cursor);
}
}
