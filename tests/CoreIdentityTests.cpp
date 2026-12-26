#include "PersistenceFixture.h"
#include <fstream>
#include <orion/Project.h>
#include <orion/Simulation.h>

namespace orion::Tests {
/// @brief Use a disposable root for migration.
/// @details Keep the original fixtures intact.
class ProjectMigration : public Persistence { };

/// @brief Protect optional data.
/// @details Unknown fields must survive an attempted save.
TEST_F(ProjectMigration, Unknown)
{
    std::ofstream(file) << "version: 1\nfuture: null\nentities: []\n";
    const World world = loadProject(file, registry);
    EXPECT_THROW(saveProject(file, world), std::runtime_error);
}
}

namespace orion::Tests {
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
static World district(const std::filesystem::path& root, const std::string& name, const Registry& registry)
{
    World source;
    source.create("Station", 42);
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
    town.connect({ Relation::Service, first, second });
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
    town.connect({ Relation::Network, first, second });
    town.connect({ Relation::Network, second, first });
    town.connect({ Relation::Ownership, first, second });
    const std::string shape = newObject();
    town.represent({ first, shape, newObject() });
    town.represent({ first, shape, newObject() });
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
}

namespace orion::Tests {
/// @brief Rebase an external mesh without changing the hierarchy.
/// @details Start with the protected fixture and use a separate known schema input.
TEST_F(ProjectMigration, LinkedComponents)
{
    const std::filesystem::path corpus      = std::filesystem::path(__FILE__).parent_path() / "legacy";
    const std::filesystem::path destination = root / "nested" / "new.world";
    std::filesystem::create_directory(destination.parent_path());
    std::filesystem::copy_file(corpus / "part.obj", root / "part.obj");
    registry.addBehaviour("Drive", { { "speed", 1 } }, [](Entity&, const Parameters&, const Step&) { });
    EXPECT_THROW(migrateProject(corpus / "linked.world", destination, registry), std::runtime_error);
    ASSERT_FALSE(std::filesystem::exists(destination));
    World original;
    const Id lamp           = original.create("Lamp");
    original.at(lamp).light = Light { .halfAngle = 30 };
    original.at(lamp).scripts.push_back({ "Drive", { { "speed", 19 } } });
    const Id child             = original.create("Triangle");
    original.at(child).surface = importObj(root / "part.obj");
    ASSERT_TRUE(original.reparent(child, lamp));
    saveProject(file, original);
    migrateProject(file, destination, registry);
    const World loaded = loadProject(destination, registry);
    EXPECT_EQ(loaded.at(lamp), original.at(lamp));
    EXPECT_EQ(loaded.parent(child), lamp);
    ASSERT_TRUE(loaded.at(child).surface.has_value());
    EXPECT_EQ(loaded.at(child).surface->source, original.at(child).surface->source);
    EXPECT_EQ(loaded.at(child).surface->mesh->size(), 3U);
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
    for (const auto& [before, after] :
        std::map<std::string, std::string> { { live.handle(other).object, first.object }, { "next: 44", "next: 42" },
            { "orion.light: 1", "orion.light: 9" }, { "enabled: true", "enabled: null" } }) {
        std::string damaged = bytes;
        const size_t offset = damaged.find(before);
        ASSERT_NE(offset, std::string::npos);
        damaged.replace(offset, before.size(), after);
        std::ofstream(file) << damaged;
        EXPECT_THROW(live = loadProject(file, registry), std::exception);
        EXPECT_EQ(live.resolve(first), 42U);
    }
    std::ofstream(file) << bytes << "optional: null\n";
    const World protectedDraft = loadProject(file, registry);
    EXPECT_TRUE(protectedDraft.readOnly());
    EXPECT_THROW(saveProject(file, protectedDraft), std::runtime_error);
    std::ofstream(file) << bytes;
    EXPECT_EQ(loadProject(file, registry), live);
}
}
