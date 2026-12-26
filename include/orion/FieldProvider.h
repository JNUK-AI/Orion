#pragma once
#include <map>
#include <optional>
#include <orion/Schedule.h>
#include <orion/Spatial.h>
#include <string>
#include <vector>

namespace orion {
/// @brief Request one sample from a versioned state.
/// @details An omitted point or instant is unavailable.
struct FieldQuery final {
    std::optional<SpatialPoint> point; ///< Position in metres.
    std::optional<ScenarioTime> instant; ///< Elapsed rational seconds.
    std::string snapshot; ///< Required state revision.
};

/// @brief Limit a sample in scenario seconds.
/// @details Include the start and exclude the end.
struct FieldWindow final {
    std::uint64_t start = 0; ///< First supported second.
    std::optional<std::uint64_t> end; ///< Unbounded if absent.
};

/// @brief Retain the evidence behind an absolute pressure.
/// @details A source can also identify a declared assumption.
struct PressureReading final {
    AbsolutePressure pressure; ///< Absolute pascals.
    std::string source; ///< Evidence identifier.
    std::string uncertainty; ///< Declared precision or explicit unknown.
};

/// @brief Declare a constant cell in a named Cartesian field.
/// @details Include the lower corner and exclude each upper face.
struct PressureCell final {
    glm::dvec3 lower; ///< Minimum coordinates in metres.
    glm::dvec3 upper; ///< Maximum coordinates in metres.
    FieldWindow window; ///< Temporal coverage.
    PressureReading reading; ///< Checked pressure.
};

/// @brief Configure independent snapshots of a pressure field.
/// @details Unsupported frames and snapshots cannot use the fallback.
struct PressureField final {
    std::string provider; ///< Provider and version.
    std::string configuration; ///< Immutable configuration revision.
    std::string frame; ///< Coordinate system.
    std::map<std::string, std::vector<PressureCell>> states; ///< Cells per input revision.
    std::optional<PressureReading> fallback; ///< Explicit coverage assumption.
};

/// @brief Distinguish unsupported queries and explicit assumptions.
/// @details No numeric sentinel represents an unavailable value.
enum class FieldStatus {
    Unavailable, ///< Unsupported query or no coverage.
    Available, ///< Provider result.
    Assumed ///< Declared fallback.
};

/// @brief Describe one field result.
/// @details An assumption applies only to the requested point and instant.
struct FieldSample final {
    std::string provider; ///< Provider and version.
    std::string configuration; ///< Bound revision.
    FieldQuery query; ///< Exact request and snapshot.
    FieldStatus status = FieldStatus::Unavailable; ///< Selection outcome.
    FieldWindow window { }; ///< Validity of a covered reading.
    std::optional<PressureReading> reading = { }; ///< Absent on failure.
    std::optional<PhysicalProfile> profile = { }; ///< Full constant profile for legacy sessions.
};

/// @brief Evaluate the configuration captured by Play.
/// @details No live registry or mutable external callback participates in a read.
class EnvironmentField final {
public:
    /// @brief Validate and copy a field.
    /// @details Throw invalid_argument for invalid or overlapping cells.
    /// @param field Configuration for a future Play session.
    explicit EnvironmentField(const PressureField& field);
    /// @brief Bind the existing local profile.
    /// @details The constant snapshot has the key constant/1.
    /// @param profile Validated local conditions.
    /// @param legacy True for implicit legacy settings.
    EnvironmentField(PhysicalProfile profile, bool legacy);
    /// @brief Read the same immutable state for each request.
    /// @details A spatial miss needs an explicit fallback.
    /// @param query Position, instant and state key.
    /// @return Checked reading or an unavailable result.
    FieldSample sample(const FieldQuery& query) const;

private:
    PressureField settings; ///< Private copy of all state revisions.
    std::optional<PhysicalProfile> constant; ///< Local provider only.
};
}
