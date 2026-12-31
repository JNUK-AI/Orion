#pragma once
#include "Anatomy.h"
#include <orion/World.h>

namespace ArmStudy {
/// @brief Control one player session.
/// @details Pose and camera angles use degrees. Zoom is a distance factor.
struct Settings final {
    Pose pose; ///< Requested joint angles and method.
    Display display = Display::Skin; ///< Current inspection view.
    float yaw       = -8; ///< Horizontal orbit angle in degrees.
    float pitch     = 7; ///< Camera elevation in degrees.
    float zoom      = 1; ///< Distance relative to the initial framing.
    bool moving     = false; ///< Advance the automatic cycle.
    bool sleeve     = true; ///< Show the garment in the shaded view.
    bool panel      = true; ///< Show measurements and controls.
    /// @brief Detect a change of view or pose.
    /// @details An unchanged frame reuses all surface buffers.
    /// @param other Next settings.
    /// @return True if all settings agree.
    bool operator==(const Settings& other) const;
};

/// @brief Create a subdued reference field.
/// @details Positions use thousandths of the viewport height.
/// @return Shared backdrop.
orion::Mesh backdrop();

/// @brief Draw measurements and controls.
/// @details Keep these triangles in the camera plane.
/// @param settings Current display settings.
/// @param sample Articulated pose and measurements.
/// @return Unlit foreground.
orion::Mesh panel(const Settings& settings, const Sample& sample);
}
