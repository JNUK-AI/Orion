#pragma once
#include <istream>
#include <orion/Simulation.h>

namespace orion {
/// @brief Parse a Wavefront OBJ triangle mesh.
/// @details Accepts planar convex faces in either winding, ignores normal and UV channels and throws
/// std::runtime_error for invalid geometry.
/// @param stream OBJ text consumed from the current position.
/// @return Shared triangle list with generated flat unit normals.
Mesh readObj(std::istream& stream);

/// @brief Link an OBJ file to a surface.
/// @details Resolution errors include the offending path. The returned link uses an absolute path.
/// @param path Mesh file to open.
/// @return Surface with loaded geometry and a persistent source link.
Surface importObj(const std::filesystem::path& path);

/// @brief Check persisted component invariants.
/// @details Throws std::runtime_error for invalid numeric values or inconsistent component data.
/// @param e Entity to validate without modification.
void validateEntity(const Entity& e);

/// @brief Migrate a legacy document into a fresh destination.
/// @details Validate a complete round trip before publication. Unknown fields require review.
/// @param source Existing version 1 file.
/// @param destination New version 2 file.
/// @param registry Installed capabilities.
/// @param retry Optional prior assignment for the same source.
/// @return Persistent migration decision for future attempts.
MigrationMap migrateProject(const std::filesystem::path& source, const std::filesystem::path& destination,
    const Registry& registry, const MigrationMap* retry = nullptr);

/// @brief Export a lossy legacy copy.
/// @details Require a fresh path and a supported version 2 source.
/// @param source Version 2 project.
/// @param destination Fresh version 1 path.
/// @param registry Available components.
/// @return List of omitted identity and relationship data.
std::string exportLegacy(
    const std::filesystem::path& source, const std::filesystem::path& destination, const Registry& registry);

/// @brief Save a project atomically on Linux.
/// @details Create a fresh path or replace the exact loaded parent. Advance the private parent on success.
/// A conflict preserves the draft. Inspect the root after a durability warning. Serialise calls per draft.
/// @param path Destination project file.
/// @param world Authored state to serialise.
void saveProject(const std::filesystem::path& path, const World& world);

/// @brief Load a complete project.
/// @details Check installed capabilities before assets and parent links. Errors leave the
/// caller’s world untouched.
/// @param path Project file used as the base for relative assets.
/// @param registry Available mesh and behaviour definitions.
/// @return New world with restored identities and shared assets.
World loadProject(const std::filesystem::path& path, const Registry& registry);
}
