#include <gtest/gtest.h>
#include <orion/Exchange.h>
#include <stdexcept>
#include <utility>

namespace orion::Tests {
namespace {
/// @brief Stage a single unit.
/// @details A retry must start at the committed private value.
/// @param input Opening snapshot.
/// @return Candidate response.
ExchangeReply issue(const ExchangeInput& input)
{
    return { .outputs = { { "amount", 1 } }, .next = input.opening + 1, .effect = "issue" };
}

/// @brief Make a participant with one output.
/// @details The default contract carries integrated joules.
/// @return A complete plan.
ExchangePlan single()
{
    ExchangePlan plan;
    Participant writer;
    writer.name             = "first";
    writer.phase            = 1;
    writer.writes["amount"] = ExchangePort { };
    writer.respond          = issue;
    plan.members.push_back(writer);
    return plan;
}

/// @brief Add an independent second writer.
/// @details The result copies the received value.
/// @param input Declared inputs.
/// @return Second field.
ExchangeReply receive(const ExchangeInput& input)
{
    return { .outputs = { { "copy", input.reads.at("amount") } }, .next = input.opening, .effect = { } };
}

/// @brief Build a forward connection.
/// @details Each role writes one field.
/// @return Ordered participants.
ExchangePlan pairPlan()
{
    ExchangePlan plan = single();
    Participant reader;
    reader.name            = "second";
    reader.phase           = 2;
    reader.reads["amount"] = ExchangePort { };
    reader.writes["copy"]  = ExchangePort { };
    reader.respond         = receive;
    plan.members.push_back(reader);
    plan.balances.push_back({ .supplied = { "amount" }, .used = { "copy" } });
    return plan;
}
}

/// @brief Reject duplicate or missing authority.
/// @details Distinct names cannot share a write.
TEST(ExchangeAdmission, Writers)
{
    ExchangePlan plan                    = pairPlan();
    plan.members.back().writes["amount"] = ExchangePort { };
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    plan.members.back().writes.erase("amount");
    plan.members.back().reads["missing"] = ExchangePort { };
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    plan.members.back().reads.erase("missing");
    EXPECT_NO_THROW(Exchange { plan });
}

/// @brief Reject incompatible time and unit contracts.
/// @details Exact agreements require compatible signs and valid coverage.
TEST(ExchangeAdmission, Ports)
{
    ExchangePlan plan  = pairPlan();
    ExchangePort& port = plan.members.back().reads.at("amount");
    port.unit          = ExchangeUnit::Watt;
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    port      = ExchangePort { };
    port.rule = ExchangeRule::Hold;
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    port           = ExchangePort { };
    port.tolerance = 1;
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    port       = ExchangePort { };
    port.until = 0;
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
}

/// @brief Require an explicit bound on feedback.
/// @details Duplicate phases are ambiguous.
TEST(ExchangeAdmission, Feedback)
{
    ExchangePlan plan                  = pairPlan();
    plan.members.front().reads["copy"] = ExchangePort { };
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    plan.limit = 2;
    EXPECT_NO_THROW(Exchange { plan });
    plan.members.back().phase = 1;
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
}

/// @brief Publish once after convergence.
/// @details Reject a stale opening and preserve all committed data.
TEST(ExchangeCommit, Once)
{
    ExchangePlan plan                  = pairPlan();
    plan.members.front().reads["copy"] = ExchangePort { };
    plan.limit                         = 2;
    plan.events.emplace("stop", 1);
    Exchange group(plan);
    EXPECT_EQ(group.advance(0, 2), ExchangeStatus::Published);
    EXPECT_EQ(group.state().values.at("first"), 1);
    EXPECT_EQ(group.state().effects.size(), 1U);
    EXPECT_TRUE(group.state().pending.empty());
    const ExchangeState committed = group.state();
    EXPECT_EQ(group.advance(0, 2), ExchangeStatus::Stale);
    EXPECT_EQ(group.state(), committed);
}

/// @brief Reject a candidate after staging.
/// @details The failed revision has no visible side effects.
TEST(ExchangeCommit, Discard)
{
    ExchangePlan plan                  = pairPlan();
    plan.members.front().reads["copy"] = ExchangePort { };
    plan.limit                         = 1;
    plan.events.emplace("stop", 1);
    Exchange group(plan);
    const ExchangeState before = group.state();
    EXPECT_EQ(group.advance(0, 2), ExchangeStatus::Unconverged);
    EXPECT_EQ(group.state(), before);
    EXPECT_EQ(group.age(), 2U);
}

/// @brief Retain a nonzero baseline through a failed step.
/// @details An event exactly at the boundary remains pending until the next successful interval.
TEST(ExchangeCommit, Boundary)
{
    ExchangePlan plan = pairPlan();
    plan.events.emplace("boundary", 1);
    Exchange group(plan);
    ASSERT_EQ(group.advance(0, 1), ExchangeStatus::Published);
    const ExchangeState saved = group.state();
    EXPECT_TRUE(saved.pending.contains("boundary"));
    EXPECT_EQ(group.advance(1, 2, { { "second", issue } }), ExchangeStatus::Invalid);
    EXPECT_EQ(group.state(), saved);
    EXPECT_EQ(group.age(), 1U);
    EXPECT_EQ(group.advance(1, 2), ExchangeStatus::Published);
    EXPECT_EQ(group.state().events.at("boundary"), 1U);
    EXPECT_EQ(group.state().revision, 2U);
}

/// @brief Reject a request beyond validity.
/// @details An earlier valid interval still succeeds.
TEST(ExchangeCommit, Coverage)
{
    ExchangePlan plan                              = pairPlan();
    plan.members.back().reads.at("amount").until   = 1;
    plan.members.back().writes.at("copy").until    = 1;
    plan.members.front().writes.at("amount").until = 1;
    Exchange group(plan);
    EXPECT_EQ(group.advance(0, 2), ExchangeStatus::Unavailable);
    EXPECT_EQ(group.state().revision, 0U);
    EXPECT_EQ(group.advance(0, 1), ExchangeStatus::Published);
}
}

namespace orion::Tests {
/// @brief Require one directed equation per stock transfer.
/// @details Reject missing, duplicated and reversed legs before any callback.
TEST(ExchangeAdmission, Legs)
{
    ExchangePlan plan = pairPlan();
    plan.members.back().writes.emplace("next", ExchangePort { });
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    plan.balances.push_back({ .supplied = { "copy" }, .used = { "next" } });
    EXPECT_NO_THROW(Exchange { plan });
    plan = pairPlan();
    plan.balances.clear();
    plan.members.front().debit = "amount";
    plan.members.back().credit = "copy";
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    plan.balances.push_back({ .supplied = { "amount" }, .used = { "copy" } });
    EXPECT_NO_THROW(Exchange { plan });
    plan.members.back().reads.clear();
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    plan.members.back().reads.emplace("amount", ExchangePort { });
    plan.balances.push_back(plan.balances.front());
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
    plan.balances.pop_back();
    std::swap(plan.balances.front().supplied, plan.balances.front().used);
    EXPECT_THROW(Exchange { plan }, std::invalid_argument);
}

/// @brief Restore one completed group without invoking a script.
/// @details Compare pending events, stream positions and the next complete revision.
TEST(ExchangeCommit, Continuation)
{
    ExchangePlan plan = pairPlan();
    plan.events.emplace("stop", 1);
    Exchange live(plan);
    ASSERT_EQ(live.advance(0, 1), ExchangeStatus::Published);
    const ExchangeState saved = live.state();
    ExchangeState corrupt     = saved;
    corrupt.pending.clear();
    EXPECT_THROW(Exchange(plan, corrupt), std::invalid_argument);
    corrupt = saved;
    corrupt.streams.at("first").discard(1);
    EXPECT_THROW(Exchange(plan, corrupt), std::invalid_argument);
    corrupt                   = saved;
    corrupt.fields.at("copy") = 0;
    EXPECT_THROW(Exchange(plan, corrupt), std::invalid_argument);
    Exchange restored(plan, saved);
    ASSERT_EQ(restored.state(), saved);
    EXPECT_EQ(restored.advance(1, 2), ExchangeStatus::Published);
    EXPECT_EQ(live.advance(1, 2), ExchangeStatus::Published);
    EXPECT_EQ(restored.state(), live.state());
}
}
