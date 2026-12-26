#include "../src/orion/Publication.h"
#include "PersistenceFixture.h"
#include <cerrno>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <memory>
#include <orion/Document.h>
#include <orion/Project.h>
#include <orion/Publication.h>
#include <orion/Simulation.h>
#include <orion/World.h>
#include <sstream>
#include <stdexcept>
#include <stdio.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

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
    EXPECT_THROW(saveProject(file, loaded), std::runtime_error);
    const World copy = loadProject(file, registry);
    checkChild(copy);
    checkScript(copy);
    checkLamp(copy);
    std::ifstream saved(file);
    std::stringstream contents;
    contents << saved.rdbuf();
    EXPECT_NE(contents.str().find("futureField"), std::string::npos);
}

/// @brief Isolate independent local writers.
/// @details Use the temporary project fixture.
class LocalPublication : public Persistence { };

/// @brief Isolate checks of the installed root.
/// @details Use the temporary project fixture.
class PublicationOutcome : public Persistence { };

/// @brief Refuse a new file at an occupied path.
/// @details Two attempts with the same bytes must still have distinct identities.
TEST_F(LocalPublication, SameBytes)
{
    World writer;
    saveProject(file, writer);
    const World stale = loadProject(file, registry);
    saveProject(file, writer);
    EXPECT_THROW(saveProject(file, stale), PublicationConflict);
    EXPECT_THROW(saveProject(file, World()), PublicationConflict);
    std::filesystem::remove(file);
    EXPECT_THROW(saveProject(file, writer), PublicationConflict);
    saveProject(root / "recovered.world", stale);
    EXPECT_EQ(loadProject(root / "recovered.world", registry), stale);
}

/// @brief Keep history separate from publication.
/// @details Undo and redo each save against the last accepted revision.
TEST_F(LocalPublication, History)
{
    Document document;
    document.draft().create("first");
    saveProject(file, document.draft());
    document.markSaved();
    document.draft().at(1).name = "second";
    saveProject(file, document.draft());
    document.markSaved();
    ASSERT_TRUE(document.undo());
    saveProject(file, document.draft());
    document.markSaved();
    EXPECT_EQ(loadProject(file, registry).at(1).name, "first");
    ASSERT_TRUE(document.redo());
    saveProject(file, document.draft());
    EXPECT_EQ(loadProject(file, registry).at(1).name, "second");
}

/// @brief Fail only a directory barrier.
/// @details Keep the real file barrier before rename.
/// @param descriptor File or directory.
/// @return Failure for directories and the kernel result otherwise.
int failDirectory(int descriptor)
{
    struct stat info { };
    if ((fstat(descriptor, &info) != 0) || S_ISDIR(info.st_mode)) {
        return -1;
    }
    return fsync(descriptor);
}

/// @brief Return the observed publication state.
/// @details Distinguish errors before rename from uncertainty and conflict.
/// @param path Local destination.
/// @param parent Pinned revision.
/// @param operations Injected system operation.
/// @return A short diagnostic for comparison.
std::string outcome(const std::filesystem::path& path, const std::shared_ptr<const FileParent>& parent,
    const FileOperations& operations)
{
    try {
        publishFile(path, "new", parent, operations);
        return "success";
    } catch (const DurabilityUnknown& error) {
        return error.what();
    } catch (const PublicationConflict&) {
        return "conflict";
    } catch (const std::runtime_error& error) {
        return error.what();
    }
}

/// @brief Check each failure before installation.
/// @details Compare original bytes after each failed operation.
/// @param file Temporary destination.
/// @param parent Retained original file.
void checkStaging(const std::filesystem::path& file, const std::shared_ptr<const FileParent>& parent)
{
    FileOperations writeFailure;
    writeFailure.transfer = [](int, const void*, size_t) -> ssize_t { return -1; };
    EXPECT_EQ(outcome(file, parent, writeFailure), "Cannot write staged file");
    EXPECT_EQ(readParent(file)->bytes, "old");
    FileOperations renameFailure;
    renameFailure.install = [](int, const char*, int, const char*, unsigned) noexcept {
        errno = EIO;
        return -1;
    };
    EXPECT_EQ(outcome(file, parent, renameFailure), "Cannot install " + file.string());
    EXPECT_EQ(readParent(file)->bytes, "old");
    FileOperations fileFailure;
    fileFailure.sync = [](int) { return -1; };
    EXPECT_EQ(outcome(file, parent, fileFailure), "Cannot synchronise staged file");
    EXPECT_EQ(readParent(file)->bytes, "old");
}

/// @brief Inject failures around the publication point.
/// @details Each failure retains the old parent. Inspect the new bytes before recovery.
TEST_F(PublicationOutcome, Barriers)
{
    const std::shared_ptr<const FileParent> parent = publishFile(file, "old", nullptr);
    checkStaging(file, parent);
    FileOperations uncertain;
    uncertain.sync = failDirectory;
    EXPECT_TRUE(outcome(file, parent, uncertain).starts_with("Durability uncertain. New file visible."));
    const std::shared_ptr<const FileParent> installed = readParent(file);
    EXPECT_EQ(installed->bytes, "new");
    EXPECT_EQ(outcome(file, parent, { }), "conflict");
    EXPECT_EQ(publishFile(file, "reviewed", installed)->bytes, "reviewed");
    EXPECT_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator()), 1);
}

/// @brief Retain group access on replacement.
/// @details The initial private file has an explicit mode change.
TEST_F(PublicationOutcome, Permissions)
{
    World world;
    saveProject(file, world);
    constexpr std::filesystem::perms mode
        = std::filesystem::perms::owner_read | std::filesystem::perms::owner_write | std::filesystem::perms::group_read;
    std::filesystem::permissions(file, mode);
    saveProject(file, world);
    EXPECT_EQ(std::filesystem::status(file).permissions(), mode);
}

/// @brief Record allocator reuse and reject stale replacement in version 1.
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
    EXPECT_THROW(saveProject(file, later), std::runtime_error);
    EXPECT_EQ(later.at(first).name, "second");
    World winner = loadProject(file, registry);
    EXPECT_EQ(winner.entities().size(), 3U);
    EXPECT_EQ(winner.at(first).name, "first");

    invalidateLamp(winner, first);
    expectInvalidLamp(file, winner);
    EXPECT_EQ(loadProject(file, registry).at(first).name, "first");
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
