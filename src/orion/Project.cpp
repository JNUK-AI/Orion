#include "Envelope.h"
#include "Publication.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <orion/Project.h>
#include <orion/Simulation.h>
#include <orion/World.h>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>
#include <yaml-cpp/node/parse.h>
#include <yaml-cpp/yaml.h>

namespace orion {
namespace {
namespace fs = std::filesystem;

/// @brief Represent a YAML value during project transfer.
/// @details Only the persistence layer translates between these nodes and world components.
using Node = YAML::Node;

/// @brief Enforce a project file invariant.
/// @details Throws std::runtime_error with the supplied explanation when the condition fails.
/// @param ok Condition required to proceed.
/// @param reason Diagnostic identifying invalid data or an I/O failure.
void require(bool ok, const std::string& reason)
{
    if (!ok)
        throw std::runtime_error(reason);
}

/// @brief Test all components against inclusive limits.
/// @details Each coordinate must satisfy both comparisons, which also rejects NaNs.
/// @param value Three-component value to check.
/// @param lower Minimum permitted component.
/// @param upper Maximum permitted component.
/// @return True when all three coordinates are within bounds.
bool inRange(glm::vec3 value, float lower, float upper)
{
    return glm::all(glm::greaterThanEqual(value, glm::vec3(lower)))
        && glm::all(glm::lessThanEqual(value, glm::vec3(upper)));
}

}

/// @brief Validate entity surface.
/// @details Check mesh provenance and normalised material channels.
/// @param e Input e.
static void validateEntitySurface(const Entity& e)
{
    if (e.surface) {
        const Surface& s = *e.surface;
        require((s.mesh != nullptr) && (s.key.empty() != s.source.empty()), "Missing or ambiguous mesh on " + e.name);
        require(inRange(s.color, 0, 1) && (s.metallic >= 0) && (s.metallic <= 1) && (s.roughness >= 0)
                && (s.roughness <= 1),
            "Invalid material on " + e.name);
    }
}

/// @brief Validate entity optics.
/// @details Reject invalid light cones or camera fields of view.
/// @param e Input e.
static void validateEntityOptics(const Entity& e)
{
    if (e.light)
        require(inRange(e.light->color, 0, 1) && (e.light->intensity >= 0) && (e.light->intensity <= 1e6f)
                && LightCone::accepts(e.light->halfAngle),
            "Invalid light on " + e.name);
    if (e.camera)
        require((e.camera->verticalFov >= 5) && (e.camera->verticalFov <= 150), "Invalid camera on " + e.name);
}

void validateEntity(const Entity& e)
{
    const Transform& t = e.transform;
    require(!e.name.empty(), "Every entity needs a name");
    require(inRange(t.position, -1e7f, 1e7f) && inRange(t.rotation, -1e7f, 1e7f) && inRange(t.scale, .0001f, 1e5f),
        "Invalid transform on " + e.name);
    validateEntitySurface(e);
    validateEntityOptics(e);
    for (const Script& script : e.scripts) {
        require(!script.key.empty(), "Empty behaviour key");
        for (auto& [key, value] : script.parameters)
            require(!key.empty() && std::isfinite(value), "Invalid behaviour parameter");
    }
}

namespace {
/// @brief Encode three numeric components.
/// @details Uses a compact YAML flow sequence in X, Y, Z order.
/// @param v Vector or RGB triple to store.
/// @return Sequence node containing three scalars.
Node vectorNode(glm::vec3 v)
{
    Node node;
    node.SetStyle(YAML::EmitterStyle::Flow);
    for (float component : { v.x, v.y, v.z })
        node.push_back(component);
    return node;
}

/// @brief Read three numeric components.
/// @details Rejects a sequence of the wrong length and propagates scalar conversion errors.
/// @param node YAML sequence in component order.
/// @return Decoded three-component value.
glm::vec3 readVector(const Node& node)
{
    require(node.IsSequence() && (node.size() == 3), "Expected three coordinates");
    return { node[0].as<float>(), node[1].as<float>(), node[2].as<float>() };
}

/// @brief Serialise the components of one entity.
/// @details Validates the entity and records OBJ links relative to the destination directory.
/// @param e Entity whose components will be written.
/// @param directory Base directory for asset references.
/// @return YAML mapping before identity and parent fields are added.
Node encode(const Entity& e, const fs::path& directory)
{
    validateEntity(e);
    Node node;
    node["name"]     = e.name;
    node["enabled"]  = e.enabled;
    node["position"] = vectorNode(e.transform.position);
    node["rotation"] = vectorNode(e.transform.rotation);
    node["scale"]    = vectorNode(e.transform.scale);
    if (e.surface) {
        const Surface& s = *e.surface;
        Node material    = node["surface"];
        if (s.source.empty())
            material["mesh"] = s.key;
        else
            material["obj"] = fs::relative(s.source, directory).generic_string();
        material["color"]     = vectorNode(s.color);
        material["metallic"]  = s.metallic;
        material["roughness"] = s.roughness;
    }
    if (e.camera)
        node["verticalFov"] = e.camera->verticalFov;
    if (e.light) {
        node["light"]["color"]     = vectorNode(e.light->color);
        node["light"]["intensity"] = e.light->intensity;
        if (!orion::exactEqual(e.light->halfAngle, LightCone::omni)) {
            node["light"].force_insert(LightCone::key, e.light->halfAngle);
        }
    }
    for (const Script& script : e.scripts) {
        Node attachment;
        attachment["key"]        = script.key;
        attachment["parameters"] = script.parameters;
        node["scripts"].push_back(attachment);
    }
    return node;
}

/// @brief Reuse OBJ assets within one load.
/// @details Canonical paths allow equivalent relative links to share immutable vertex storage.
class AssetCache {
public:
    /// @brief Resolve a linked asset.
    /// @details Imports the OBJ on first use and propagates path and import errors.
    /// @param path Source file resolved against the project directory.
    /// @return Independent surface settings sharing the cached mesh.
    Surface resolve(const fs::path& path)
    {
        fs::path key        = fs::weakly_canonical(path);
        auto [it, inserted] = m_assets.try_emplace(key);
        if (inserted)
            it->second = importObj(key);
        return it->second;
    }

private:
    std::map<fs::path, Surface> m_assets; ///< Imported surfaces keyed by canonical OBJ path.
};

/// @brief Restore components from a project record.
/// @details Resolves named assets and behaviour defaults before applying persisted fields.
/// @param node Serialised entity mapping.
/// @param directory Base directory for relative links.
/// @param registry Available project definitions.
/// @param assets Mesh cache shared across this load.
/// @return Reconstructed entity without its hierarchy links.
Entity decode(const Node& node, const fs::path& directory, const Registry& registry, AssetCache& assets)
{
    Entity e;
    e.name      = node["name"].as<std::string>();
    e.enabled   = node["enabled"].as<bool>();
    e.transform = { readVector(node["position"]), readVector(node["rotation"]), readVector(node["scale"]) };
    Node s      = node["surface"];
    if (s) {
        require(s["obj"].IsDefined() != s["mesh"].IsDefined(), "Expected one mesh source");
        if (s["obj"])
            e.surface = assets.resolve(directory / s["obj"].as<std::string>());
        else
            e.surface = registry.surface(s["mesh"].as<std::string>());
        e.surface->color     = readVector(s["color"]);
        e.surface->metallic  = s["metallic"].as<float>();
        e.surface->roughness = s["roughness"].as<float>();
    }
    Node lens = node["verticalFov"];
    if (lens)
        e.camera = Lens { lens.as<float>() };
    Node lamp = node["light"];
    if (lamp) {
        const double angle = lamp[LightCone::key] ? lamp[LightCone::key].as<double>() : LightCone::omni;
        require(LightCone::accepts(angle), "Invalid light on " + e.name);
        e.light = Light { .color = readVector(lamp["color"]),
            .intensity           = lamp["intensity"].as<float>(),
            .halfAngle           = static_cast<float>(angle) };
    }
    Node scripts = node["scripts"];
    if (scripts) {
        require(scripts.IsSequence(), "Expected a list of behaviours");
        for (Node::iterator::value_type attachment : scripts) {
            Script script = registry.script(attachment["key"].as<std::string>());
            for (auto& [key, value] : attachment["parameters"].as<Parameters>())
                script.parameters.at(key) = value;
            e.scripts.push_back(std::move(script));
        }
    }
    validateEntity(e);
    return e;
}
}

void Registry::provide(std::string key)
{
    constexpr size_t prefixSize = std::string_view("module:").size();
    const size_t separator      = key.find('/');
    const bool kind             = key.starts_with("module:") || key.starts_with("schema:");
    require(kind && (separator > prefixSize) && (separator < key.size() - 1), "Invalid capability name");
    require(key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-_", prefixSize) == separator,
        "Invalid capability key");
    require((key.at(separator + 1) != '0') && (key.find_first_not_of("0123456789", separator + 1) == std::string::npos),
        "Invalid capability version");
    require(m_capabilities.insert(std::move(key)).second, "Duplicate installed capability");
}

bool Registry::supports(const std::string& key) const
{
    return m_capabilities.contains(key);
}

World World::admit(const Registry& registry, std::vector<std::string> keys)
{
    World result;
    std::set<std::string> seen;
    for (const std::string& key : keys) {
        require(seen.insert(key).second, "Duplicate capability " + key);
        require(registry.supports(key), "Read-only project. Missing installed capability " + key);
    }
    result.m_requirements = std::move(keys);
    return result;
}

const std::vector<std::string>& World::requirements() const
{
    return m_requirements;
}

namespace {
/// @brief Read the project header before any asset access.
/// @details Reject ambiguous capability declarations. Older projects need no explicit keys.
/// @param root Parsed project document.
/// @return Ordered unique capability names.
std::vector<std::string> requiredKeys(const Node& root)
{
    require(root.IsMap(), "Expected a project header");
    std::set<std::string> fields;
    for (const Node::iterator::value_type& field : root) {
        require(field.first.IsScalar() && fields.insert(field.first.Scalar()).second, "Ambiguous project header");
    }
    const int version = root["version"].as<int>();
    require((version == 1) || (version == 2), "Unsupported project version");
    const Node keys = root["requires"];
    if (!keys) {
        return { };
    }
    require(keys.IsSequence(), "Expected a capability list");
    std::vector<std::string> result;
    for (const Node& entry : keys) {
        require(entry.IsScalar(), "Expected a capability key");
        result.push_back(entry.Scalar());
    }
    return result;
}

/// @brief Build a supported document without changing the file.
/// @details Rebase mesh links to the target path.
/// @param path Intended location.
/// @param world Authored components.
/// @param legacy Emit only version 1 fields.
/// @return Complete document bytes.
std::string document(const fs::path& path, const World& world, bool legacy)
{
    Node root;
    root["version"] = 1;
    if (!world.requirements().empty()) {
        root.force_insert("requires", world.requirements());
    }
    root["entities"]   = Node(YAML::NodeType::Sequence);
    fs::path directory = fs::absolute(path).parent_path();
    for (auto& [id, entity] : world.entities()) {
        Node node      = encode(entity, directory);
        node["id"]     = id;
        node["parent"] = world.parent(id);
        root["entities"].push_back(node);
    }
    if (!legacy && (world.identities() != nullptr)) {
        Envelope::encode(world, root);
    }
    return YAML::Dump(root) + "\n";
}

/// @brief Check a candidate before installation.
/// @details Decode all assets from the new path and compare canonical content.
/// @param path Intended destination.
/// @param world Original world with the selected identity policy.
/// @param registry Installed definitions.
/// @param legacy True for an explicit downgrade.
void publishCopy(const fs::path& path, const World& world, const Registry& registry, bool legacy)
{
    const std::string bytes = document(path, world, legacy);
    const World candidate   = Envelope::decodeProject(path, bytes, registry);
    require(!candidate.readOnly() && (document(path, candidate, legacy) == bytes), "Migration comparison failed");
    for (const auto& [local, entity] : world.entities()) {
        if (entity.surface) {
            require(
                candidate.at(local).surface.value().source == entity.surface->source, "Migration changed a mesh link");
        }
    }
    publishFile(path, bytes, nullptr);
}
}

void saveProject(const std::filesystem::path& path, const World& world)
{
    require(
        !world.readOnly(), "Read-only project. Preserve the original and review unsupported fields or runtime state.");
    world.m_parentFile = publishFile(path, document(path, world, false), world.m_parentFile);
}

MigrationMap migrateProject(const std::filesystem::path& source, const std::filesystem::path& destination,
    const Registry& registry, const MigrationMap* retry)
{
    World world = loadProject(source, registry);
    Envelope::upgrade(world, retry);
    publishCopy(destination, world, registry, false);
    return world.identities()->origin;
}

std::string exportLegacy(
    const std::filesystem::path& source, const std::filesystem::path& destination, const Registry& registry)
{
    const World world = loadProject(source, registry);
    require(!world.readOnly() && (world.identities() != nullptr), "Expected a supported version 2 project");
    const ObjectTable& table = *world.identities();
    publishCopy(destination, world, registry, true);
    return "Removed namespace, source digest, component versions, legacy map and allocator. Objects: "
        + std::to_string(table.objects.size()) + ", retired: " + std::to_string(table.retired.size())
        + ", links: " + std::to_string(table.links.size()) + ", representations: " + std::to_string(table.forms.size());
}

World loadProject(const std::filesystem::path& path, const Registry& registry)
{
    const std::shared_ptr<const FileParent> parent = readParent(path);
    World world                                    = Envelope::decodeProject(path, parent->bytes, registry);
    world.m_parentFile                             = parent;
    return world;
}

World Envelope::decodeProject(const std::filesystem::path& path, const std::string& bytes, const Registry& registry)
{
    const std::vector<Node> documents = YAML::LoadAll(bytes);
    require(documents.size() == 1, "Expected one project document");
    const Node root    = documents.front();
    World result       = World::admit(registry, requiredKeys(root));
    result.m_protected = unknown(root);
    Node entities      = root["entities"];
    require(entities.IsSequence(), "Expected an entity list");
    AssetCache assets;
    fs::path directory = fs::absolute(path).parent_path();
    for (Node::iterator::value_type node : entities) {
        Id id         = result.create("", node["id"].as<Id>());
        result.at(id) = decode(node, directory, registry, assets);
    }
    // Resolve references only once forward-declared parents exist.
    for (Node::iterator::value_type node : entities)
        require(result.reparent(node["id"].as<Id>(), node["parent"].as<Id>()), "Cyclic or missing parent");
    if (root["version"].as<int>() == 2) {
        restore(result, root);
    }
    return result;
}
}
