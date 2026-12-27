#pragma once
#include <cstdint>
#include <orion/Namespace.h>
#include <orion/PhysicalProfile.h>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace orion {
/// @brief Express elapsed time as a fraction of a second.
/// @details The origin belongs to the scenario. Denominators must be positive.
struct ScenarioTime final {
    std::uint64_t numerator   = 0; ///< Elapsed units.
    std::uint64_t denominator = 1; ///< Units per second.
};

/// @brief Locate evidence on a civil axis.
/// @details The regional mapping defines the epoch and scale.
struct ValidTime final {
    std::int64_t seconds; ///< Whole seconds since the stated epoch.
};

/// @brief Select a prefix of an assertion log.
/// @details Zero selects the empty prefix.
struct KnowledgeRevision final {
    std::uint64_t number; ///< Inclusive ordinal.
};

/// @brief Declare permitted input support.
/// @details No policy permits future samples.
enum class InputPolicy {
    Exact, ///< Require a sample at every local step start.
    Hold ///< Keep the latest input until the next sample.
};

/// @brief Declare one participant before Play.
/// @details All periods start at the scenario origin.
struct SolverTiming final {
    std::string key; ///< Unique stable name.
    unsigned phase; ///< Order for simultaneous communication.
    ScenarioTime input; ///< Input period.
    ScenarioTime output; ///< Complete output period.
    ScenarioTime maximum; ///< Maximum internal step.
    ScenarioTime quantum; ///< Smallest supported step unit.
    InputPolicy policy; ///< Input interpolation rule.
};

/// @brief Request one exact split.
/// @details The event key is unique across the plan.
struct ScheduleEvent final {
    std::string key; ///< Stable event name.
    unsigned phase; ///< Communication order.
    ScenarioTime at; ///< Offset from the common origin.
};

/// @brief Bound a synchronous schedule.
/// @details The compiler checks the entire horizon before the first action.
struct SchedulePlan final {
    std::uint64_t hostTicks; ///< Number of complete 60 Hz ticks.
    std::vector<SolverTiming> solvers; ///< Declared participants.
    std::vector<ScheduleEvent> events; ///< Required splits.
};

/// @brief Identify the operation at a communication boundary.
/// @details Complete integration first. For one solver publish before the next sample.
enum class ActionKind {
    Integrate, ///< Advance without publication.
    Output, ///< Publish a complete participant interval.
    Event, ///< Apply a unique event.
    Input ///< Acquire a new sample.
};

/// @brief Describe a single operation in the compiled program.
/// @details All offsets have the same denominator. Only integration has a duration.
struct ScheduledAction final {
    ActionKind kind; ///< Operation on private state.
    std::string key; ///< Participant or event.
    unsigned phase; ///< Tie order.
    ScenarioTime begin; ///< Inclusive start.
    ScenarioTime end; ///< Required boundary.
};

/// @brief Run exact communication on the existing host clock.
/// @details Copies retain the program and committed cursor for replay.
class Schedule final {
public:
    /// @brief Compile all ticks and required splits.
    /// @details Invalid timing throws invalid_argument. Capacity and arithmetic limits throw overflow_error.
    /// @param plan Finite scenario from tick zero.
    explicit Schedule(const SchedulePlan& plan);
    /// @brief Restore the next tick of a pinned programme.
    /// @details Reject fractional and out of range positions before any action. The host verifies the plan identity.
    /// @param plan Exact schedule from the saved manifest.
    /// @param position Committed host tick.
    Schedule(const SchedulePlan& plan, PhysicalClock position);

    /// @brief Inspect the committed boundary.
    /// @details This never includes an incomplete host tick.
    /// @return Exact scenario offset.
    ScenarioTime elapsed() const;

    /// @brief Stage a complete tick with all participants.
    /// @details A refusal or exception discards the private state. Keep external side effects outside the callback.
    /// @tparam State Independent value copy with a nonthrowing swap.
    /// @tparam Execute Operation that returns true on success.
    /// @param clock Opening host boundary. Reject skipped, repeated and fractional ticks.
    /// @param state Committed participant values and outputs.
    /// @param execute Function of candidate state and one instruction.
    /// @return True after publication or false for a refused instruction.
    template <class State, class Execute> bool advance(PhysicalClock clock, State& state, Execute execute)
    {
        static_assert(std::is_nothrow_swappable_v<State>);
        const std::span<const ScheduledAction> batch = instructions(clock);
        State candidate(state);
        for (const ScheduledAction& action : batch) {
            if (!execute(candidate, action)) {
                return false;
            }
        }
        using std::swap;
        swap(state, candidate);
        ++cursor;
        return true;
    }

private:
    /// @brief Check the next opening host instant.
    /// @details Reject an exhausted program before copying participant state.
    /// @param clock Supplied physical clock.
    /// @return Borrowed immutable operations for this tick.
    std::span<const ScheduledAction> instructions(PhysicalClock clock) const;
    std::uint64_t scale  = 60; ///< Exact units per second.
    std::uint64_t cursor = 0; ///< Committed host ticks.
    std::vector<std::vector<ScheduledAction>> program; ///< Actions per host tick.
};
}
