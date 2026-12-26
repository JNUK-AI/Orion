#include "PersistenceFixture.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <orion/Project.h>
#include <orion/Simulation.h>
#include <orion/World.h>
#include <sstream>
#include <stdexcept>
#include <string>

/// @file
/// @brief Version 1 compatibility and migration controls.
namespace orion::Tests {
namespace {
constexpr float cone        = 30; ///< Valid half angle in degrees.
constexpr float invalidCone = 90; ///< Excluded endpoint in degrees.
constexpr double offset     = 6400000; ///< Global displacement in metres.
constexpr double separation = 0.01; ///< Detail in metres.

/// @brief Reject an unavailable script.
/// @details Load the copy before registration.
/// @param file Temporary project.
/// @param registry Definitions without the script.
void expectMissingDrive(const std::filesystem::path& file, const Registry& registry)
{
    try {
        loadProject(file, registry);
    } catch (const std::out_of_range&) {
        return;
    }
    FAIL();
}

/// @brief Check the linked triangle.
/// @details Require the original parent and vertex count.
/// @param copy Reopened world.
void checkChild(const World& copy)
{
    EXPECT_EQ(copy.parent(2), 1U);

    const Entity& child = copy.at(2);
    if (!child.surface) {
        FAIL();
    }
    EXPECT_EQ(child.surface->mesh->size(), 3U);
}

/// @brief Check the script parameter.
/// @details Compare the stored value with the fixture.
/// @param copy Reopened world.
void checkScript(const World& copy)
{
    ASSERT_EQ(copy.at(1).scripts.size(), 1U);
    EXPECT_FLOAT_EQ(copy.at(1).scripts.front().parameters.at("speed"), 19);
}

/// @brief Check the stored cone.
/// @details Require a lamp with the original angle.
/// @param copy Reopened world.
void checkLamp(const World& copy)
{
    const Entity& parent = copy.at(1);
    if (!parent.light) {
        FAIL();
    }
    EXPECT_FLOAT_EQ(parent.light->halfAngle, cone);
}

/// @brief Compare local allocation after deletion.
/// @details Create one more entity in each draft.
/// @param live Original world.
/// @param earlier Reloaded draft.
/// @param removed Deleted identifier.
void checkAllocation(World& live, World& earlier, Id removed)
{
    EXPECT_EQ(removed, 3U);
    EXPECT_EQ(live.create("D"), 4U);
    EXPECT_EQ(earlier.create("D"), removed);
}

/// @brief Reject the invalid angle.
/// @details Attempt a save over the second draft.
/// @param file Temporary project.
/// @param winner Invalid draft.
void expectInvalidLamp(const std::filesystem::path& file, const World& winner)
{
    try {
        saveProject(file, winner);
    } catch (const std::runtime_error&) {
        return;
    }
    FAIL();
}

/// @brief Change the cone to the excluded endpoint.
/// @details Check the saved value before the change.
/// @param winner Reopened draft.
/// @param first Lamp identifier.
void invalidateLamp(World& winner, Id first)
{
    Entity& parent = winner.at(first);
    if (!parent.light) {
        FAIL();
    }
    EXPECT_FLOAT_EQ(parent.light->halfAngle, cone);
    parent.light->halfAngle = invalidCone;
}

/// @brief Check the version 1 document controls.
/// @details Read the frozen inputs and save only to the temporary directory.
TEST_F(Persistence, LegacyScene)
{
    const std::filesystem::path corpus = std::filesystem::path(__FILE__).parent_path() / "legacy";
    EXPECT_TRUE(loadProject(corpus / "empty.world", registry).entities().empty());
    std::filesystem::copy_file(corpus / "part.obj", root / "part.obj");
    std::filesystem::copy_file(corpus / "linked.world", file);
    expectMissingDrive(file, registry);
    registry.addBehaviour("Drive", { { "speed", 1 } }, [](Entity&, const Parameters&, const Step&) { });
    const World loaded = loadProject(file, registry);
    saveProject(file, loaded);
    const World copy = loadProject(file, registry);
    checkChild(copy);
    checkScript(copy);
    checkLamp(copy);
    std::ifstream saved(file);
    std::stringstream contents;
    contents << saved.rdbuf();
    EXPECT_EQ(contents.str().find("futureField"), std::string::npos);
}

/// @brief Record allocator reuse and stale replacement in version 1.
/// @details These observations identify migration risks. Two independent drafts share a temporary file.
TEST_F(Persistence, LegacyDrafts)
{
    World live;
    const Id first = live.create("A");
    live.create("B");
    const Id removed = live.create("C");
    live.erase(removed);
    live.at(first).light = Light { .halfAngle = cone };
    saveProject(file, live);
    World earlier = loadProject(file, registry);
    World later   = loadProject(file, registry);
    checkAllocation(live, earlier, removed);
    earlier.at(first).name = "first";
    later.at(first).name   = "second";
    saveProject(file, earlier);
    saveProject(file, later);
    World winner = loadProject(file, registry);
    EXPECT_EQ(winner.entities().size(), 2U);
    EXPECT_EQ(winner.at(first).name, "second");

    invalidateLamp(winner, first);
    expectInvalidLamp(file, winner);
    EXPECT_EQ(loadProject(file, registry).at(first).name, "second");
}

/// @brief Record the loss of a centimetre at a large offset.
/// @details Compare two positions in metres in the existing transform representation.
TEST(Hierarchy, LegacyPrecision)
{
    Transform first;
    Transform second;
    first.position  = { static_cast<float>(offset), 0, 0 };
    second.position = { static_cast<float>(offset + separation), 0, 0 };
    EXPECT_EQ(first.position, second.position);
}

}
}
