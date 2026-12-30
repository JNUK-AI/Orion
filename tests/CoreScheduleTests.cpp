#include "orion/World.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <limits>
#include <map>
#include <orion/Schedule.h>
#include <orion/Simulation.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace orion::Tests {
namespace {
constexpr unsigned hostFrequency   = 60; ///< Host updates per second.
constexpr ScenarioTime quarterTime = { .numerator = 1, .denominator = 4 }; ///< Aligned event.
constexpr ScenarioTime splitTime   = { .numerator = 1, .denominator = 7 }; ///< Event between both output rates.
constexpr ScenarioTime coarseUnit  = { .numerator = 1, .denominator = 300 }; ///< Unit that cannot express sevenths.
constexpr ScenarioTime largeRate   = { .numerator = 1, .denominator = 1000000001 }; ///< Rate above the capacity limit.
constexpr ScenarioTime halfTick    = { .numerator = 1, .denominator = 120 }; ///< Two samples per host tick.
constexpr ScenarioTime localStep   = { .numerator = 1, .denominator = 240 }; ///< Four steps per host tick.
constexpr ScenarioTime badPeriod   = { .numerator = 241, .denominator = 480 }; ///< Period between supported multiples.
constexpr double half              = 0.5; ///< Local fraction outside the communication boundary.
/// @brief Create two independent clocks.
/// @details The quantum also admits the event at one seventh of a second.
/// @return One second of work.
SchedulePlan examplePlan()
{
    const SolverTiming slow { .key = "slow",
        .phase                     = 3,
        .input                     = { .numerator = 1, .denominator = hostFrequency },
        .output                    = { .numerator = 1, .denominator = hostFrequency },
        .maximum                   = { .numerator = 1, .denominator = hostFrequency },
        .quantum                   = { .numerator = 1, .denominator = 2100 },
        .policy                    = InputPolicy::Hold };
    const SolverTiming fast { .key = "fast",
        .phase                     = 3,
        .input                     = { .numerator = 1, .denominator = 100 },
        .output                    = { .numerator = 1, .denominator = 100 },
        .maximum                   = { .numerator = 1, .denominator = 100 },
        .quantum                   = { .numerator = 1, .denominator = 2100 },
        .policy                    = InputPolicy::Hold };
    return { .hostTicks = hostFrequency,
        .solvers        = { slow, fast },
        .events
        = { { .key = "quarter", .phase = 1, .at = quarterTime }, { .key = "split", .phase = 2, .at = splitTime },
            { .key = "after", .phase = 2, .at = quarterTime }, { .key = "alpha", .phase = 2, .at = quarterTime } } };
}

/// @brief Record a staged run.
/// @details Each solver independently checks the start of the next interval.
struct Trial final {
    std::map<std::string, std::uint64_t> through; ///< Last completed substep per solver.
    std::map<std::string, unsigned> steps; ///< Internal advances per participant.
    std::map<std::string, unsigned> outputs; ///< Complete publications.
    std::map<std::string, unsigned> inputs; ///< New input samples.
    std::vector<std::string> trace; ///< Communication order.
    bool refuse = false; ///< Inject failure on the first fast publication.
};

/// @brief Check a required scheduler invariant outside test macros.
/// @details If a participant misses its boundary, stop the trial immediately.
/// @param valid Expected condition.
void requireTrial(bool valid)
{
    if (!valid) {
        throw std::logic_error("Invalid trial boundary");
    }
}

/// @brief Execute one instruction in a private candidate.
/// @details A publication requires all integration through its endpoint.
/// @param state Disposable participant state.
/// @param action Requested operation.
/// @return False for a refused boundary.
bool executeTrial(Trial& state, const ScheduledAction& action)
{
    const std::uint64_t end = action.end.numerator;
    if (action.kind == ActionKind::Integrate) {
        requireTrial(state.through[action.key] == action.begin.numerator);
        requireTrial(end > action.begin.numerator);
        state.through[action.key] = end;
        ++state.steps[action.key];
        return true;
    }
    if (action.kind == ActionKind::Output) {
        requireTrial(state.through[action.key] == end);
        ++state.outputs[action.key];
        if (state.refuse && (action.key == "fast")) {
            return false;
        }
    }
    if (action.kind == ActionKind::Input) {
        ++state.inputs[action.key];
    }
    if (action.kind == ActionKind::Event) {
        requireTrial(state.through["slow"] == end);
        requireTrial(state.through["fast"] == end);
    }
    state.trace.push_back(action.key + "@" + std::to_string(end));
    return true;
}

/// @brief Verify the independent complete interval counts.
/// @details Both solvers use one input per output period.
/// @param trial Results after one second.
void verifyOutputs(const Trial& trial)
{
    const std::map<std::string, unsigned> expected { { "slow", 60U }, { "fast", 100U } };
    EXPECT_EQ(trial.outputs, expected);
    EXPECT_EQ(trial.inputs, expected);
}

/// @brief Check the two event times and tie order.
/// @details The aligned time also contains input and output actions.
/// @param trace Ordered communication record.
void verifyEvents(const std::vector<std::string>& trace)
{
    EXPECT_EQ(std::ranges::count(trace, "quarter@525"), 1);
    EXPECT_EQ(std::ranges::count(trace, "split@300"), 1);
    const std::vector<std::string>::const_iterator quarter = std::ranges::find(trace, "quarter@525");
    constexpr std::ptrdiff_t eventCount                    = 3;
    requireTrial(trace.cend() - quarter >= eventCount);
    const std::vector<std::string> expected { "quarter@525", "after@525", "alpha@525" };
    const std::vector<std::string> actual(quarter, quarter + eventCount);
    EXPECT_EQ(actual, expected);
}
}

/// @brief Count exact outputs and check deterministic replay.
/// @details Reversing declarations must preserve tie order.
TEST(ExactSchedule, Cadence)
{
    SchedulePlan plan = examplePlan();
    Schedule first(plan);
    std::ranges::reverse(plan.solvers);
    std::ranges::reverse(plan.events);
    Schedule replay(plan);
    Trial original;
    Trial copy;
    for (std::uint64_t tick = 0; tick < hostFrequency; ++tick) {
        requireTrial(first.advance({ .tick = tick }, original, executeTrial));
        requireTrial(replay.advance({ .tick = tick }, copy, executeTrial));
    }
    EXPECT_EQ(original.trace, copy.trace);
    verifyOutputs(original);
    verifyEvents(original.trace);
    EXPECT_EQ(first.elapsed().numerator, first.elapsed().denominator);
}

/// @brief Reject unsupported schedules before a participant can run.
/// @details Test unrepresentable rates, invalid steps and ambiguous keys.
TEST(ExactSchedule, Limits)
{
    SchedulePlan plan            = examplePlan();
    plan.solvers.front().quantum = coarseUnit;
    EXPECT_THROW(Schedule { plan }, std::invalid_argument);
    plan                       = examplePlan();
    plan.solvers.back().policy = InputPolicy::Exact;
    EXPECT_THROW(Schedule { plan }, std::invalid_argument);
    plan                        = examplePlan();
    plan.solvers.back().maximum = { .numerator = 0, .denominator = 1 };
    EXPECT_THROW(Schedule { plan }, std::invalid_argument);
    plan                   = examplePlan();
    plan.events.front().at = { .numerator = 1, .denominator = 0 };
    EXPECT_THROW(Schedule { plan }, std::invalid_argument);
    plan.events.front().at = largeRate;
    EXPECT_THROW(Schedule { plan }, std::overflow_error);
    plan.events.front().at = { .numerator = std::numeric_limits<std::uint64_t>::max(), .denominator = 1 };
    EXPECT_THROW(Schedule { plan }, std::overflow_error);
    plan = examplePlan();
    plan.events.push_back(plan.events.front());
    EXPECT_THROW(Schedule { plan }, std::invalid_argument);
    plan           = examplePlan();
    plan.hostTicks = std::numeric_limits<std::uint64_t>::max();
    EXPECT_THROW(Schedule { plan }, std::overflow_error);
}

/// @brief Check input support and local subcycles.
/// @details Exact samples precede each substep.
TEST(ExactSchedule, Subcycle)
{
    SchedulePlan plan { .hostTicks = 1,
        .solvers                   = { { .key = "slow",
            .phase          = 1,
            .input          = halfTick,
            .output         = { .numerator = 1, .denominator = hostFrequency },
            .maximum        = localStep,
            .quantum        = localStep,
            .policy         = InputPolicy::Hold } },
        .events                    = { } };
    Schedule run(plan);
    Trial trial;
    ASSERT_TRUE(run.advance({ }, trial, executeTrial));
    EXPECT_EQ(trial.inputs.at("slow"), 2U);
    EXPECT_EQ(trial.steps.at("slow"), 4U);
    EXPECT_EQ(trial.outputs.at("slow"), 1U);
    plan.solvers.front().policy = InputPolicy::Exact;
    EXPECT_THROW(Schedule { plan }, std::invalid_argument);
    plan.solvers.front().input = localStep;
    Schedule exact(plan);
    Trial complete;
    ASSERT_TRUE(exact.advance({ }, complete, executeTrial));
    EXPECT_EQ(complete.inputs.at("slow"), 4U);
    plan.solvers.front().output = badPeriod;
    EXPECT_THROW(Schedule { plan }, std::invalid_argument);
}

/// @brief Verify a failed batch leaves the committed state intact.
/// @details Retry the same tick and reject duplicate or fractional input.
TEST(ScheduleCommit, Rollback)
{
    Schedule run(examplePlan());
    Trial trial;
    trial.refuse = true;
    EXPECT_FALSE(run.advance({ }, trial, executeTrial));
    EXPECT_TRUE(trial.trace.empty());
    EXPECT_TRUE(trial.outputs.empty());
    EXPECT_EQ(run.elapsed().numerator, 0U);
    trial.refuse = false;
    EXPECT_THROW(run.advance({ 0, half }, trial, executeTrial), std::invalid_argument);
    EXPECT_THROW(run.advance({ 1 }, trial, executeTrial), std::invalid_argument);
    ASSERT_TRUE(run.advance({ }, trial, executeTrial));
    EXPECT_EQ(trial.outputs.at("fast"), 1U);
    EXPECT_THROW(run.advance({ }, trial, executeTrial), std::invalid_argument);
    EXPECT_EQ(run.elapsed().numerator, 35U);
}

/// @brief Use the actual Play tick as the scenario source.
/// @details Paused wall time cannot consume scheduled work.
TEST(ScheduleCommit, Preview)
{
    Schedule schedule(examplePlan());
    Trial trial;
    Registry registry;
    registry.addSystem(
        "test", [&](World&, const Step& step) { requireTrial(schedule.advance(step.clock, trial, executeTrial)); });
    Simulation preview;
    preview.play(World { }, registry);
    preview.pause(true);
    preview.advance(1, { });
    EXPECT_TRUE(trial.trace.empty());
    preview.step({ });
    EXPECT_EQ(trial.outputs.at("slow"), 1U);
    preview.pause(false);
    preview.advance(Step::seconds, { });
    EXPECT_EQ(trial.outputs.at("slow"), 2U);
}

namespace {
/// @brief Advance the prefix with bounded trace storage.
/// @details Validate all internal start times and count every published interval.
/// @param live Admitted schedule.
/// @param state Current participants.
/// @param restart Committed tick before recovery.
void runPrefix(Schedule& live, Trial& state, std::uint64_t restart)
{
    for (std::uint64_t tick = 0; tick < restart; ++tick) {
        requireTrial(live.advance({ .tick = tick }, state, executeTrial));
        state.trace.clear();
    }
}

/// @brief Finish the restored schedule.
/// @details Keep each subsequent action for ordered comparison.
/// @param schedule Original or restored schedule.
/// @param trial Matching committed state.
/// @param first Starting host tick.
/// @param end Exclusive tick limit.
void runSuffix(Schedule& schedule, Trial& trial, std::uint64_t first, std::uint64_t end)
{
    for (std::uint64_t tick = first; tick < end; ++tick) {
        requireTrial(schedule.advance({ .tick = tick }, trial, executeTrial));
    }
}
}

/// @brief Restore the exact cursor after a long run.
/// @details Compare every action after a rejected tick and retry at two rates.
TEST(ScheduleCommit, Continuation)
{
    constexpr std::uint64_t duration = 12000;
    constexpr std::uint64_t restart  = duration - 2;
    SchedulePlan plan                = examplePlan();
    plan.hostTicks                   = duration;
    Schedule live(plan);
    Trial state;
    runPrefix(live, state, restart);
    Trial copy = state;
    const PhysicalClock position { .tick = restart };
    Schedule restored(plan, position);
    EXPECT_THROW(Schedule(plan, PhysicalClock { .tick = duration + 1 }), std::invalid_argument);
    EXPECT_THROW(Schedule(plan, PhysicalClock { .tick = restart, .fraction = half }), std::invalid_argument);
    ASSERT_EQ(restored.elapsed().numerator, live.elapsed().numerator);
    copy.refuse = true;
    EXPECT_FALSE(restored.advance({ .tick = restart }, copy, executeTrial));
    EXPECT_EQ(copy.trace, state.trace);
    copy.refuse = false;
    runSuffix(live, state, restart, duration);
    runSuffix(restored, copy, restart, duration);
    EXPECT_EQ(copy.trace, state.trace);
    EXPECT_EQ(copy.outputs.at("fast"), 20000U);
    EXPECT_EQ(copy.outputs.at("slow"), duration);
}
}
