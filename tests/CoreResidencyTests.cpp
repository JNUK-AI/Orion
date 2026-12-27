#include <gtest/gtest.h>
#include <orion/Acceptance.h>
#include <orion/Replay.h>
#include <orion/Residency.h>
#include <orion/World.h>
#include <stdexcept>
#include <type_traits>

namespace orion::Tests {
static_assert(!std::is_same_v<EffectiveInput, ReplayEvent>);
namespace {
constexpr const char* car    = "10000000000000000000000000000001"; ///< Persistent vehicle.
constexpr const char* depot  = "20000000000000000000000000000002"; ///< Persistent depot.
constexpr const char* bridge = "30000000000000000000000000000003"; ///< Persistent bridge.
/// @brief Make a scoped snapshot.
/// @details The unloaded vehicle is still known.
/// @return Partial coverage.
RegionIndex region()
{
    RegionIndex index;
    index.scope.region   = "north";
    index.scope.form     = "survey";
    index.scope.revision = 1;
    index.entries.emplace(car, Residency::Unloaded);
    index.entries.emplace(depot, Residency::Retired);
    return index;
}

/// @brief Make one pending arrival.
/// @details Only the owner can deliver it.
/// @return Initial authority.
OwnedRecord initial()
{
    OwnedRecord record;
    record.object = car;
    record.owner  = "west";
    record.pending.emplace("arrival", 2);
    return record;
}
}

/// @brief Separate absent and unavailable results.
/// @details An unloaded object retains its identity.
TEST(RegionalLookup, Coverage)
{
    RegionIndex index = region();
    EXPECT_EQ(index.lookup(car), Residency::Unloaded);
    EXPECT_EQ(index.lookup(depot), Residency::Retired);
    EXPECT_EQ(index.lookup(bridge), Residency::Unknown);
    index.scope.complete = true;
    EXPECT_EQ(index.lookup(bridge), Residency::Absent);
    index.available = false;
    EXPECT_EQ(index.lookup(car), Residency::Unavailable);
    EXPECT_FALSE(index.page(1).available);
    index                   = region();
    const RegionPage before = index.page(1);
    EXPECT_THROW(index.publish("invalid", Residency::Resident, false), std::invalid_argument);
    EXPECT_EQ(index.scope, before.scope);
    EXPECT_EQ(index.lookup(car), Residency::Unloaded);
    index.publish(car, Residency::Resident, false);
    EXPECT_EQ(index.lookup(car), Residency::Resident);
    EXPECT_EQ(index.lookup(depot), Residency::Retired);
    EXPECT_THROW(index.page(1, before.next), std::invalid_argument);
    index.publish(car, Residency::Unavailable, false);
    EXPECT_EQ(index.lookup(car), Residency::Unavailable);
    index.publish(car, Residency::Absent, true);
    EXPECT_EQ(index.lookup(car), Residency::Absent);
    index.publish(car, Residency::Unknown, false);
    EXPECT_EQ(index.lookup(car), Residency::Unknown);
}

/// @brief Bind cursors to the entire scope.
/// @details A scope change cannot reuse a page.
TEST(RegionalLookup, Cursor)
{
    RegionIndex index      = region();
    const RegionPage first = index.page(1);
    ASSERT_TRUE(first.next.has_value());
    EXPECT_FALSE(first.scope.complete);
    EXPECT_EQ(index.page(1, first.next).entries.begin()->first, depot);
    ++index.scope.revision;
    EXPECT_THROW(index.page(1, first.next), std::invalid_argument);
    index            = region();
    index.scope.form = "mesh";
    EXPECT_THROW(index.page(1, first.next), std::invalid_argument);
    index              = region();
    index.scope.region = "south";
    EXPECT_THROW(index.page(1, first.next), std::invalid_argument);
    EXPECT_THROW(index.page(0), std::invalid_argument);
}

/// @brief Retain complete local enumeration.
/// @details Continue by compact handle.
TEST(RegionalLookup, Local)
{
    World world;
    world.create("first", 1);
    world.create("last", 2);
    const LocalPage first = localPage(world, 0, 1);
    EXPECT_TRUE(first.complete);
    EXPECT_TRUE(first.more);
    EXPECT_EQ(localPage(world, first.ids.front(), 1).ids.front(), 2U);
}

/// @brief Reject a changed queue and an obsolete owner.
/// @details Replica validity excludes the end instant.
TEST(PartitionAuthority, Fence)
{
    Authority authority(initial());
    const Replica copy    = authority.replica(2);
    OwnedRecord candidate = authority.prepare("east", 1);
    candidate.pending.clear();
    EXPECT_FALSE(authority.commit(candidate));
    EXPECT_EQ(authority.record().owner, "west");
    EXPECT_TRUE(authority.commit(authority.prepare("east", 1)));
    EXPECT_FALSE(authority.write("west", 1, 2));
    EXPECT_TRUE(authority.write("east", 2, 2));
    EXPECT_TRUE(copy.valid(1, 1));
    EXPECT_FALSE(copy.valid(1, 2));
    EXPECT_FALSE(copy.valid(2, 1));
}

/// @brief Discard a prepared candidate after a new write.
/// @details The epoch still belongs to the original writer.
TEST(PartitionAuthority, Interruption)
{
    Authority authority(initial());
    const OwnedRecord staged = authority.prepare("east", 1);
    ASSERT_TRUE(authority.write("west", 1, 1));
    EXPECT_FALSE(authority.commit(staged));
    EXPECT_THROW(authority.prepare("east", 3), std::invalid_argument);
    EXPECT_TRUE(authority.commit(authority.prepare("east", 1)));
    EXPECT_TRUE(authority.deliver("west", 1, 2).empty());
    EXPECT_EQ(authority.deliver("east", 2, 2).size(), 1U);
    EXPECT_TRUE(authority.deliver("east", 2, 2).empty());
}

/// @brief Recover a service transfer after the endpoint returns.
/// @details Reject incomplete coverage, stale views and a second delivery.
TEST(PartitionAuthority, Service)
{
    RegionIndex index = region();
    Authority source(initial());
    const OwnedRecord staged = source.prepare(bridge, 1);
    index.publish(bridge, Residency::Unloaded, true);
    const RegionScope prior = index.scope;
    EXPECT_FALSE(source.commitResident(staged, index, prior));
    EXPECT_EQ(source.record(), initial());
    Authority recovered(source.record());
    index.publish(bridge, Residency::Resident, true);
    EXPECT_FALSE(recovered.commitResident(staged, index, prior));
    index.available = false;
    EXPECT_FALSE(recovered.commitResident(staged, index, index.scope));
    index.available = true;
    EXPECT_TRUE(recovered.commitResident(staged, index, index.scope));
    EXPECT_FALSE(recovered.commitResident(staged, index, index.scope));
    EXPECT_FALSE(recovered.write("west", 1, 2));
    EXPECT_EQ(recovered.deliver(bridge, 2, 2).size(), 1U);
    EXPECT_TRUE(recovered.deliver(bridge, 2, 2).empty());
}

/// @brief Sort independent input batches deterministically.
/// @details Workers cannot affect tie order or the object stream.
TEST(ExecutionProfile, Order)
{
    EffectiveInput first;
    first.subject         = car;
    first.system          = "supply";
    EffectiveInput second = first;
    second.sequence       = 1;
    EXPECT_EQ(orderInputs({ second, first }, 2), orderInputs({ first, second }, 1));
    EXPECT_EQ(orderInputs({ second, first }, 2).front().sequence, 0U);
    EXPECT_THROW(orderInputs({ first, first }, 1), std::invalid_argument);
    EXPECT_THROW(orderInputs({ first }, 0), std::invalid_argument);
    EXPECT_NE(streamSeed("rain", "supply", car), streamSeed("rain", "supply", depot));
}

/// @brief Require every declared checkpoint component.
/// @details A partial state cannot support restart.
TEST(ExecutionProfile, Completeness)
{
    const ModuleSet required { "network", "tank" };
    EXPECT_FALSE(canRestart(required, { "tank" }));
    EXPECT_FALSE(canRestart({ }, { }));
    EXPECT_TRUE(canRestart(required, required));
}
}
