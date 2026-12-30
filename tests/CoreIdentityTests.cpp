#include "../src/orion/Publication.h"
#include "PersistenceFixture.h"
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <ios>
#include <iterator>
#include <map>
#include <orion/Identity.h>
#include <orion/Project.h>
#include <orion/Simulation.h>
#include <orion/World.h>
#include <stdexcept>
#include <string>
#include <utility>

namespace orion::Tests {
namespace {
constexpr Id station = 42; ///< Local handle in both districts.
/// @brief Use a disposable root for migration.
/// @details Keep the original fixtures intact.
class ProjectMigration : public Persistence {
protected:
    /// @brief Check rejection without losing the live objects.
    /// @details Propagate unexpected exceptions to the test framework.
    /// @param live Original project.
    /// @return True after rejection of invalid input.
    bool rejectedReload(World& live) const
    {
        try {
            live = loadProject(file, registry);
            return false;
        } catch (const std::runtime_error&) {
            return true;
        }
    }

    /// @brief Attempt one invalid reload.
    /// @details The old handle must remain current.
    /// @param live Original project.
    /// @param first Current station handle.
    /// @param bytes Supported version 2 document.
    /// @param change Source fragment and replacement.
    void checkDamage(World& live, const ObjectHandle& first, const std::string& bytes,
        const std::pair<const std::string, std::string>& change) const
    {
        const auto& [before, after] = change;
        std::string damaged         = bytes;
        const size_t offset         = damaged.find(before);
        ASSERT_NE(offset, std::string::npos);
        damaged.replace(offset, before.size(), after);
        std::ofstream(file) << damaged;
        EXPECT_TRUE(rejectedReload(live));
        EXPECT_EQ(live.resolve(first), 42U);
    }

    /// @brief Try each invalid document independently.
    /// @details The original live station must survive each rejection.
    /// @param live Original document.
    /// @param first Current station.
    /// @param bytes Source text.
    /// @param changes Replacement fragments.
    void checkChanges(World& live, const ObjectHandle& first, const std::string& bytes,
        const std::map<std::string, std::string>& changes) const
    {
        for (const std::pair<const std::string, std::string>& change : changes) {
            checkDamage(live, first, bytes, change);
        }
    }
};

/// @brief Protect optional data.
/// @details Unknown fields must survive an attempted save.
TEST_F(ProjectMigration, Unknown)
{
    std::ofstream(file) << "version: 1\nfuture: null\nentities: []\n";
    const World world = loadProject(file, registry);
    EXPECT_THROW(saveProject(file, world), std::runtime_error);
}

/// @brief Use a private world to test durable identity.
/// @details Each test has a separate installation.
class PersistentObjects : public Persistence { };

/// @brief Compare references across two documents.
/// @details All imported identifiers are synthetic.
class ObjectRelations : public Persistence { };

/// @brief Build a versioned scene.
/// @details Keep both the original and migrated worlds.
/// @param root Fresh scratch directory.
/// @param name File stem.
/// @param registry Installed components.
/// @return Versioned draft with one object at local handle 42.
World district(const std::filesystem::path& root, const std::string& name, const Registry& registry)
{
    World source;
    source.create("Station", station);
    const std::filesystem::path legacy = root / (name + ".world");
    const std::filesystem::path result = root / (name + "-v2.world");
    saveProject(legacy, source);
    migrateProject(legacy, result, registry);
    return loadProject(result, registry);
}

/// @brief Reject a stale handle after reload and Play.
/// @details Retired objects remain unavailable.
TEST_F(PersistentObjects, Retirement)
{
    World draft = district(root, "town", registry);
    draft.create("B");
    const Id last              = draft.create("C");
    const ObjectHandle retired = draft.handle(last);
    const ObjectHandle first   = draft.handle(42);
    draft.erase(last);
    saveProject(file, draft);
    World loaded = loadProject(file, registry);
    EXPECT_GT(loaded.create("D"), last);
    EXPECT_EQ(loaded.locate(retired.object), 0U);
    EXPECT_TRUE(loaded.identities()->retired.contains(retired.object));
    EXPECT_EQ(loaded.resolve(first), 0U);
    EXPECT_EQ(loaded.locate(first.object), 42U);
    Simulation play;
    play.play(loaded, registry);
    EXPECT_EQ(play.world().resolve(loaded.handle(42)), 0U);
    EXPECT_EQ(play.world().locate(first.object), 42U);
    EXPECT_THROW(saveProject(file, play.world()), std::runtime_error);
}

/// @brief Check links across duplicate, unload and reload.
/// @details Preserve service coverage through a missing endpoint.
TEST_F(ObjectRelations, Districts)
{
    World town               = district(root, "first", registry);
    const World other        = district(root, "second", registry);
    const Id imported        = town.merge(other).at(42);
    const std::string first  = town.handle(42).object;
    const std::string second = other.handle(42).object;
    ASSERT_NE(imported, 42U);
    EXPECT_EQ(town.locate(second), imported);
    EXPECT_THROW(town.merge(other), std::invalid_argument);
    EXPECT_EQ(town.entities().size(), 2U);
    town.connect({ .kind = Relation::Service, .from = first, .to = second });
    const World detached = town.unload(imported);
    saveProject(file, town);
    World loaded = loadProject(file, registry);
    EXPECT_EQ(loaded.locate(second), 0U);
    EXPECT_EQ(loaded.identities()->links.front().to, second);
    loaded.merge(detached);
    EXPECT_NE(loaded.locate(second), 0U);
    EXPECT_NE(loaded.merge(other, true).at(42), loaded.locate(second));
}

/// @brief Check graph topology and independent representations.
/// @details The transform graph must stay acyclic.
TEST_F(ObjectRelations, Duplicate)
{
    World town     = district(root, "linked", registry);
    const Id child = town.create("Child");
    ASSERT_TRUE(town.reparent(child, 42));
    EXPECT_FALSE(town.reparent(42, child));
    const std::string first  = town.handle(42).object;
    const std::string second = town.handle(child).object;
    town.connect({ .kind = Relation::Network, .from = first, .to = second });
    town.connect({ .kind = Relation::Network, .from = second, .to = first });
    town.connect({ .kind = Relation::Ownership, .from = first, .to = second });
    const std::string shape = newObject();
    town.represent({ .object = first, .key = shape, .revision = newObject() });
    town.represent({ .object = first, .key = shape, .revision = newObject() });
    const Id copy = town.duplicate(42);
    saveProject(file, town);
    const World loaded       = loadProject(file, registry);
    const ObjectTable& table = *loaded.identities();
    ASSERT_EQ(table.links.size(), 6U);
    EXPECT_EQ(table.links.at(3).from, loaded.handle(copy).object);
    EXPECT_EQ(loaded.parent(loaded.locate(table.links.at(3).to)), copy);
    EXPECT_EQ(table.links.at(4).to, loaded.handle(copy).object);
    EXPECT_EQ(table.forms.size(), 4U);
    EXPECT_NE(table.forms.back().key, shape);
}

/// @brief Check retries and explicit downgrade.
/// @details Preserve the original and reject a changed source.
TEST_F(ProjectMigration, Retry)
{
    World source;
    source.create("A");
    source.create("B");
    source.erase(source.create("C"));
    saveProject(file, source);
    const std::filesystem::path next = root / "new.world";
    const MigrationMap map           = migrateProject(file, next, registry);
    EXPECT_EQ(map.legacy.size(), 2U);
    EXPECT_EQ(migrateProject(file, root / "retry.world", registry, &map), map);
    EXPECT_THROW(migrateProject(file, next, registry), std::runtime_error);
    EXPECT_EQ(loadProject(file, registry).identities(), nullptr);
    EXPECT_TRUE(exportLegacy(next, root / "old.world", registry).contains("retired"));
    EXPECT_EQ(loadProject(root / "old.world", registry).identities(), nullptr);
    std::ofstream(file, std::ios::app) << "\n";
    EXPECT_THROW(migrateProject(file, root / "stale.world", registry, &map), std::runtime_error);
    EXPECT_FALSE(std::filesystem::exists(root / "stale.world"));
}

/// @brief Collect the reason for a refused migration.
/// @details Successful migration returns an empty message.
/// @param source Extended scene.
/// @param destination Fresh output path.
/// @param registry Installed definitions.
/// @return Diagnostic from the reader.
std::string migrationFailure(
    const std::filesystem::path& source, const std::filesystem::path& destination, const Registry& registry)
{
    try {
        migrateProject(source, destination, registry);
        return { };
    } catch (const std::runtime_error& error) {
        return error.what();
    }
}

/// @brief Check that the rejected document remains readable and intact.
/// @details Compare the retained source with its preflight bytes.
/// @param extended Protected document.
/// @param registry Installed definitions.
/// @param bytes Source before the migration attempt.
void checkProtected(const std::filesystem::path& extended, const Registry& registry, const std::string& bytes)
{
    EXPECT_TRUE(loadProject(extended, registry).readOnly());
    EXPECT_EQ(readParent(extended)->bytes, bytes);
}

/// @brief Protect an extended copy of a supported scene.
/// @details Check the specific refusal and preserve the full source document.
/// @param source Supported legacy path.
/// @param registry Installed project definitions.
void protectExtendedCopy(const std::filesystem::path& source, const Registry& registry)
{
    const std::filesystem::path extended = source.parent_path() / "extended.world";
    const std::filesystem::path output   = source.parent_path() / "blocked.world";
    std::filesystem::copy_file(source, extended);
    std::ofstream(extended, std::ios::app) << "\nfutureField: retained\n";
    const std::string bytes = readParent(extended)->bytes;
    EXPECT_NE(migrationFailure(extended, output, registry).find("unknown fields"), std::string::npos);
    EXPECT_FALSE(std::filesystem::exists(output));
    checkProtected(extended, registry, bytes);
}

/// @brief Get the linked surface of a required scene component.
/// @details A missing child surface fails the test.
/// @param entity Child of the script owner.
/// @return Borrowed mesh and material.
const Surface& requiredSurface(const Entity& entity)
{
    if (!entity.surface) {
        throw std::logic_error("Missing linked surface");
    }
    return *entity.surface;
}

/// @brief Check the linked mesh.
/// @details Keep the triangle and the original source path.
/// @param original Original child.
/// @param copy Migrated child.
void checkSurface(const Entity& original, const Entity& copy)
{
    const Surface& surface = requiredSurface(copy);
    EXPECT_EQ(surface.source, requiredSurface(original).source);
    ASSERT_NE(surface.mesh, nullptr);
    EXPECT_EQ(surface.mesh->size(), 3U);
}

/// @brief Compare linked components after relocation.
/// @details Check the exact parent, cone and script and the resolved triangle.
/// @param original Live legacy scene.
/// @param copy Migrated document.
/// @param lamp Scripted parent.
/// @param child Linked child.
void checkComponents(const World& original, const World& copy, Id lamp, Id child)
{
    EXPECT_EQ(copy.at(lamp), original.at(lamp));
    EXPECT_EQ(copy.parent(child), lamp);
    checkSurface(original.at(child), copy.at(child));
}

/// @brief Register the test behaviour.
/// @details The handler does not execute during migration.
/// @param registry Test definitions.
void registerDrive(Registry& registry)
{
    registry.addBehaviour("Drive", { { "speed", 1 } }, [](Entity&, const Parameters&, const Step&) { });
}

/// @brief Rebase an external mesh without changing the hierarchy.
/// @details Start with the protected fixture and use a separate known schema input.
TEST_F(ProjectMigration, LinkedComponents)
{
    const std::filesystem::path corpus      = std::filesystem::path(__FILE__).parent_path() / "legacy";
    const std::filesystem::path destination = root / "nested" / "new.world";
    std::filesystem::create_directory(destination.parent_path());
    std::filesystem::copy_file(corpus / "part.obj", root / "part.obj");
    registerDrive(registry);
    EXPECT_THROW(migrateProject(corpus / "linked.world", destination, registry), std::runtime_error);
    ASSERT_FALSE(std::filesystem::exists(destination));
    constexpr float cone   = 30;
    constexpr double speed = 19;
    World original;
    const Id lamp           = original.create("Lamp");
    original.at(lamp).light = Light { .halfAngle = cone };
    original.at(lamp).scripts.push_back({ .key = "Drive", .parameters = { { "speed", speed } } });
    const Id child             = original.create("Triangle");
    original.at(child).surface = importObj(root / "part.obj");
    ASSERT_TRUE(original.reparent(child, lamp));
    const Id highest = original.create("Removed");
    original.erase(highest);
    saveProject(file, original);
    World reopened = loadProject(file, registry);
    EXPECT_EQ(reopened.create("Next"), highest);
    EXPECT_EQ(original.create("Next"), highest + 1U);
    const std::string bytes    = readParent(file)->bytes;
    const MigrationMap mapping = migrateProject(file, destination, registry);
    EXPECT_FALSE(mapping.legacy.contains(highest));
    ASSERT_EQ(mapping.legacy.size(), 2U);
    const std::filesystem::path repeat = root / "repeat" / "copy.world";
    std::filesystem::create_directory(repeat.parent_path());
    EXPECT_EQ(migrateProject(file, repeat, registry, &mapping), mapping);
    const World second = loadProject(repeat, registry);
    ASSERT_NE(second.identities(), nullptr);
    EXPECT_TRUE(second.identities()->retired.empty());
    EXPECT_EQ(second.identities()->objects, mapping.legacy);
    checkComponents(original, second, lamp, child);
    protectExtendedCopy(file, registry);
    EXPECT_EQ(readParent(file)->bytes, bytes);
    const World loaded = loadProject(destination, registry);
    ASSERT_NE(loaded.identities(), nullptr);
    EXPECT_EQ(*loaded.identities(), *second.identities());
    checkComponents(original, loaded, lamp, child);
    EXPECT_EQ(loadProject(file, registry).identities(), nullptr);
}

/// @brief Check invalid envelopes without changing the live world.
/// @details Reject a bad allocator or a collision. Preserve unknown optional data.
TEST_F(ProjectMigration, Boundaries)
{
    World live               = district(root, "controls", registry);
    const ObjectHandle first = live.handle(42);
    const Id other           = live.create("Other");
    saveProject(file, live);
    std::ifstream input(file);
    const std::string bytes(std::istreambuf_iterator<char>(input), { });
    const std::map<std::string, std::string> changes { { live.handle(other).object, first.object },
        { "next: 44", "next: 42" }, { "orion.light: 1", "orion.light: 9" }, { "enabled: true", "enabled: null" } };
    checkChanges(live, first, bytes, changes);
    std::ofstream(file) << bytes << "optional: null\n";
    const World protectedDraft = loadProject(file, registry);
    EXPECT_TRUE(protectedDraft.readOnly());
    EXPECT_THROW(saveProject(file, protectedDraft), std::runtime_error);
    std::ofstream(file) << bytes;
    EXPECT_EQ(loadProject(file, registry), live);
}
}
}
