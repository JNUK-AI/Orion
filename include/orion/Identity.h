#pragma once
#include <cstdint>
#include <map>
#include <orion/Namespace.h>
#include <set>
#include <string>
#include <vector>

namespace orion {
/// @brief Identify a compact entity in one generation.
/// @details The object key also guards against handle reuse after undo.
struct ObjectHandle final {
    std::string generation; ///< Load or Play generation.
    std::uint32_t local; ///< Compact identifier.
    std::string object; ///< Persistent key.
};

/// @brief Separate logical links from transform inheritance.
/// @details Cycles are legal in these independent graphs.
enum class Relation {
    Network, ///< Directed flow.
    Service, ///< Service area.
    Ownership ///< Owner to asset.
};

/// @brief Reference objects independently of their loaded state.
/// @details Both endpoints use canonical persistent keys.
struct ObjectLink final {
    Relation kind; ///< Meaning of the link.
    std::string from; ///< Source object.
    std::string to; ///< Destination object.
    /// @brief Compare link values.
    /// @details Compare both endpoints and their role.
    /// @param other Candidate link.
    /// @return True for equal links.
    bool operator==(const ObjectLink& other) const;
};

/// @brief Record a version of a representation.
/// @details Multiple records can refer to the same object.
struct Representation final {
    std::string object; ///< Object identity.
    std::string key; ///< Representation identity.
    std::string revision; ///< Revision identity.
    /// @brief Compare records.
    /// @details Include all three identity domains.
    /// @param other Candidate record.
    /// @return True for identical records.
    bool operator==(const Representation& other) const;
};

/// @brief Preserve the original allocation decision.
/// @details Retry only against the exact source bytes.
struct MigrationMap final {
    std::string space; ///< Project namespace.
    std::string source; ///< Digest of the legacy document.
    std::map<std::uint32_t, std::string> legacy; ///< Original assignments.
    /// @brief Compare maps.
    /// @details Include source and namespace.
    /// @param other Candidate map.
    /// @return True for matching decisions.
    bool operator==(const MigrationMap& other) const;
};

/// @brief Store version 2 object history.
/// @details Only the world can change its installed table.
struct ObjectTable final {
    MigrationMap origin; ///< Immutable baseline.
    std::map<std::uint32_t, std::string> objects; ///< Resident objects.
    std::set<std::string> retired; ///< Permanent exclusions.
    std::vector<ObjectLink> links; ///< Independent connections.
    std::vector<Representation> forms; ///< Revision history.
    /// @brief Compare persistent state.
    /// @details Exclude the session generation.
    /// @param other Candidate table.
    /// @return True for matching content.
    bool operator==(const ObjectTable& other) const;
};

/// @brief Check the interchange encoding.
/// @details Reject zero and any alternative spelling.
/// @param value Candidate key.
/// @return True for 32 lower case hexadecimal digits with a nonzero value.
bool validObject(const std::string& value);

/// @brief Allocate an independent key.
/// @details Throw on failure of the system random generator.
/// @return Nonzero 128-bit identity.
std::string newObject();
}
