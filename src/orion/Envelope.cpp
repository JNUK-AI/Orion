#include "Envelope.h"
#include "Publication.h"
#include <algorithm>
#include <limits>
#include <orion/Generation.h>
#include <stdexcept>

namespace orion {
namespace {
using YAML::Node;
/// @brief Declare supported component schemas.
/// @details The envelope can evolve independently of payload types.
const std::map<std::string, int> schemas { { "orion.transform", 1 }, { "orion.surface", 1 }, { "orion.camera", 1 },
    { "orion.light", 1 }, { "orion.script", 1 } };
const std::map<Relation, std::string> roles { { Relation::Network, "network" }, { Relation::Service, "service" },
    { Relation::Ownership, "ownership" } }; ///< Logical link types.

/// @brief Stop an invalid migration.
/// @details Check the candidate before publication.
/// @param valid Required predicate.
void verify(bool valid)
{
    if (!valid) {
        throw std::runtime_error("Invalid project identity or component schema");
    }
}

/// @brief Check a mapping against known names.
/// @details Unknown entries require read only access. Duplicate entries are invalid.
/// @param node Present mapping.
/// @param keys Supported names or null for dynamic keys.
/// @return True for an unknown field.
bool extra(const Node& node, const std::set<std::string>& keys = { })
{
    verify(node.IsMap());
    bool unknown = false;
    std::set<std::string> seen;
    for (const Node::iterator::value_type& field : node) {
        verify(field.first.IsScalar() && seen.insert(field.first.Scalar()).second);
        if (!keys.empty() && !keys.contains(field.first.Scalar())) {
            unknown = true;
        }
    }
    return unknown;
}

/// @brief Check component fields.
/// @details Explicit null components fail decoding instead of taking defaults.
/// @param entity Entity mapping.
/// @return True for unsupported fields.
bool unknownEntity(const Node& entity)
{
    bool found = extra(entity,
        { "name", "enabled", "position", "rotation", "scale", "surface", "light", "verticalFov", "scripts", "id",
            "parent" });
    if (entity["light"]) {
        found = extra(entity["light"], { "color", "intensity", "halfAngle" }) || found;
    }
    if (entity["surface"]) {
        found = extra(entity["surface"], { "mesh", "obj", "color", "metallic", "roughness" }) || found;
    }
    if (entity["scripts"]) {
        for (const Node& script : entity["scripts"]) {
            found = extra(script, { "key", "parameters" }) || found;
            extra(script["parameters"]);
        }
    }
    return found;
}

/// @brief Derive a legacy assignment in the selected namespace.
/// @details Only the migration uses the original numeric key.
/// @param map Source and namespace.
/// @param local Original identifier.
/// @return Canonical 128-bit object key.
std::string legacyKey(const MigrationMap& map, Id local)
{
    constexpr size_t length = 32;
    return generationDigest(map.space + "/" + map.source + "/" + std::to_string(local)).substr(0, length);
}

/// @brief Read an exact numeric mapping.
/// @details Reject equivalent integer spellings and invalid local identifiers.
/// @param node Allocation mapping.
/// @return Numeric to object assignments.
std::map<Id, std::string> allocation(const Node& node)
{
    extra(node);
    std::map<Id, std::string> result;
    for (const Node::iterator::value_type& field : node) {
        const Id local = field.first.as<Id>();
        verify((local != 0) && (std::to_string(local) == field.first.Scalar()));
        const std::string key = field.second.as<std::string>();
        verify(validObject(key) && result.emplace(local, key).second);
    }
    return result;
}

/// @brief Restore the project namespace.
/// @details Check the original map independently of later deletions.
/// @param node Persistent table.
/// @param next First unissued local handle.
/// @return Original binding.
MigrationMap origin(const Node& node, Id next)
{
    MigrationMap result { node["namespace"].as<std::string>(), node["source"].as<std::string>(),
        allocation(node["legacy"]) };
    constexpr size_t digestSize = 64;
    verify(validObject(result.space) && (result.source.size() == digestSize));
    verify(result.source.find_first_not_of("0123456789abcdef") == std::string::npos);
    std::set<std::string> seen;
    for (const auto& [local, key] : result.legacy) {
        verify((local < next) && (key == legacyKey(result, local)) && seen.insert(key).second);
    }
    return result;
}

/// @brief Decode typed connections and representations.
/// @details Reject duplicate links and unsupported graph types.
/// @param world Loaded objects.
/// @param node Persistent table.
void records(World& world, const Node& node)
{
    verify(node["links"].IsSequence() && node["forms"].IsSequence());
    for (const Node& link : node["links"]) {
        verify(link.IsSequence() && (link.size() == 3));
        const std::string kind                                     = link[0].as<std::string>();
        const std::map<Relation, std::string>::const_iterator role = std::ranges::find_if(
            roles, [&](const std::pair<const Relation, std::string>& item) { return item.second == kind; });
        verify(role != roles.end());
        world.connect({ role->first, link[1].as<std::string>(), link[2].as<std::string>() });
    }
    verify(world.identities()->links.size() == node["links"].size());
    for (const Node& form : node["forms"]) {
        verify(form.IsSequence() && (form.size() == 3));
        world.represent({ form[0].as<std::string>(), form[1].as<std::string>(), form[2].as<std::string>() });
    }
}
}

bool Envelope::unknown(const YAML::Node& document)
{
    std::set<std::string> keys { "version", "entities", "requires" };
    if (document["version"].as<int>() == 2) {
        keys.insert("identity");
        keys.insert("schemas");
        extra(document["schemas"]);
        verify((document["schemas"].as<std::map<std::string, int>>() == schemas));
    }
    bool unknown = extra(document, keys);
    for (const Node& entity : document["entities"]) {
        unknown = unknownEntity(entity) || unknown;
    }
    return unknown;
}

void Envelope::upgrade(World& world, const MigrationMap* retry)
{
    if (world.m_table.has_value() || world.readOnly()) {
        throw std::runtime_error("Migration requires a supported version 1 file. Review unknown fields.");
    }
    ObjectTable& table  = world.m_table.emplace();
    table.origin.space  = retry != nullptr ? retry->space : newObject();
    table.origin.source = generationDigest(world.m_parentFile->bytes);
    for (const auto& [local, entity] : world.entities()) {
        table.objects.emplace(local, legacyKey(table.origin, local));
    }
    table.origin.legacy = table.objects;
    if ((retry != nullptr) && (*retry != table.origin)) {
        throw std::runtime_error("Migration source or legacy map changed");
    }
    world.m_generation = newObject();
}

void Envelope::restore(World& world, const YAML::Node& root)
{
    const Node node   = root["identity"];
    world.m_protected = extra(node, { "namespace", "source", "legacy", "next", "objects", "retired", "links", "forms" })
        || world.m_protected;
    const Id next = node["next"].as<Id>();
    verify(next >= world.m_next);
    ObjectTable& table = world.m_table.emplace();
    table.origin       = origin(node, next);
    table.objects      = allocation(node["objects"]);
    verify(table.objects.size() == world.entities().size());
    std::set<std::string> seen { table.origin.space };
    for (const auto& [local, key] : table.objects) {
        verify(world.contains(local) && seen.insert(key).second);
        verify(!table.origin.legacy.contains(local) || (table.origin.legacy.at(local) == key));
    }
    verify(node["retired"].IsSequence());
    for (const Node& item : node["retired"]) {
        const std::string key = item.as<std::string>();
        verify(validObject(key) && seen.insert(key).second);
        table.retired.insert(key);
    }
    records(world, node);
    world.m_next       = next;
    world.m_generation = newObject();
}

void Envelope::encode(const World& world, YAML::Node& root)
{
    const ObjectTable& table = world.m_table.value();
    root["version"]          = 2;
    root["schemas"]          = schemas;
    Node node                = root["identity"];
    node["namespace"]        = table.origin.space;
    node["source"]           = table.origin.source;
    node["legacy"]           = table.origin.legacy;
    node["next"]             = world.m_next;
    node["objects"]          = table.objects;
    node["retired"]          = std::vector<std::string>(table.retired.begin(), table.retired.end());
    node["links"]            = Node(YAML::NodeType::Sequence);
    node["forms"]            = Node(YAML::NodeType::Sequence);
    for (const ObjectLink& link : table.links) {
        node["links"].push_back(std::vector<std::string> { roles.at(link.kind), link.from, link.to });
    }
    for (const Representation& form : table.forms) {
        node["forms"].push_back(std::vector<std::string> { form.object, form.key, form.revision });
    }
}
}
