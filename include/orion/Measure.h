#pragma once
#include <optional>
#include <orion/Namespace.h>
#include <orion/Quantity.h>

namespace orion {
/// @brief Use the common powers for work and moment.
/// @details Each boundary requires its own kind.
using WorkUnits = Quantity<Dimensions { 2, 1, -2, 0, 0, 0, 0 }>;

/// @brief Exchange energy.
/// @details Torque requires a separate type.
struct Energy final {
    WorkUnits joules; ///< Energy in joules.
};

/// @brief Exchange a signed axial moment.
/// @details Use the right hand rule about the declared axis.
struct Torque final {
    WorkUnits moment; ///< Moment in newton metres.
};

/// @brief Measure pressure relative to an observed reference.
/// @details Negative differences are valid.
struct GaugePressure final {
    Quantity<Dimensions { -1, 1, -2, 0, 0, 0, 0 }> difference; ///< Signed pascals.
};

/// @brief Convert a gauge reading to absolute pressure.
/// @details Throw invalid_argument for a missing reference or invalid pressure.
/// @param gauge Signed pressure difference.
/// @param reference Absolute pressure at the observation.
/// @return Absolute pressure in pascals.
AbsolutePressure absoluteReading(GaugePressure gauge, std::optional<AbsolutePressure> reference);
}
