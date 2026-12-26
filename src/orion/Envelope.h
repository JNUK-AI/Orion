#pragma once
#include <orion/World.h>
#include <yaml-cpp/yaml.h>

namespace orion {
/// @brief Validate and translate the project envelope.
/// @details Never derive identity from object names or coordinates.
struct Envelope final {
    /// @brief Identify unknown data before a save.
    /// @details Reject ambiguous fields and protect unknown extensions.
    /// @param document Parsed document.
    /// @return True for an unsupported optional field.
    static bool unknown(const YAML::Node& document);

    /// @brief Restore a candidate identity table.
    /// @details Verify local and persistent uniqueness before use.
    /// @param world Decoded components.
    /// @param root Document envelope.
    static void restore(World& world, const YAML::Node& root);

    /// @brief Write the complete table.
    /// @details The generation is local to the running process.
    /// @param world Versioned world.
    /// @param root Output document.
    static void encode(const World& world, YAML::Node& root);

    /// @brief Allocate a legacy crosswalk.
    /// @details A retry must match all previously allocated keys.
    /// @param world Original loaded project.
    /// @param retry Optional retained mapping.
    static void upgrade(World& world, const MigrationMap* retry);

    /// @brief Decode a candidate at its destination.
    /// @details Resolve relative links against the new directory.
    /// @param path Intended project location.
    /// @param bytes Complete file contents.
    /// @param registry Installed definitions.
    /// @return Fully restored world.
    static World decodeProject(const std::filesystem::path& path, const std::string& bytes, const Registry& registry);
};
}
