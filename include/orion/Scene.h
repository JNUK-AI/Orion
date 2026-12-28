#pragma once

namespace orion {
/// @brief Integer camera in canvas pixels.
/// @details Translation applies after a positive integral scale.
struct SceneCamera final {
    int x { }; ///< Horizontal offset in pixels.
    int y { }; ///< Vertical offset in pixels.
    int zoom { 1 }; ///< Pixels per scene unit.
    /// @brief Compare all camera coordinates.
    /// @details No rounding applies.
    /// @param other Second camera.
    /// @return True if all fields match.
    bool operator==(const SceneCamera& other) const
    {
        return (x == other.x) && (y == other.y) && (zoom == other.zoom);
    }
};
/// @brief Individual scene grants.
/// @details Each action uses one bit of the authority mask.
enum class SceneAction : unsigned {
    Select    = 1, ///< Replace selection.
    Filter    = 2, ///< Limit visible categories.
    Highlight = 4 ///< Mark an identifier.
};
/// @brief Portable interaction state for three levels of detail.
/// @details Positive identifiers are stable across view and camera changes.
class Scene final {
public:
    /// @brief Register an object.
    /// @details Reject duplicate identifiers or empty membership.
    /// @param id Identifier from one to 4096.
    /// @param mask View membership bits.
    /// @return True on insertion.
    bool add(unsigned id, unsigned mask) noexcept;
    /// @brief Change the active view.
    /// @details Save the old camera and reset the new camera.
    /// @param view One of 1, 2 or 4.
    /// @return False for an invalid view or a full history.
    bool enter(unsigned view) noexcept;
    /// @brief Restore a previous view.
    /// @details Preserve selection and highlight.
    /// @return False at the initial view.
    bool back() noexcept;
    /// @brief Set the current camera.
    /// @details Limit zoom to 16 and offsets to ten million pixels.
    /// @param value Requested camera.
    /// @return False for invalid settings.
    bool camera(SceneCamera value) noexcept;
    /// @brief Read the current camera.
    /// @details The copy remains valid after navigation.
    /// @return Camera snapshot.
    SceneCamera camera() const noexcept;
    /// @brief Execute one authorised command.
    /// @details Validate the operation and operand before mutation.
    /// @param action Requested change.
    /// @param value Identifier or filter mask.
    /// @param grants Allowed action bits.
    /// @return True on acceptance.
    bool apply(SceneAction action, unsigned value, unsigned grants) noexcept;
    /// @brief Test membership in the filtered view.
    /// @details Absent identifiers are invisible.
    /// @param id Object identifier.
    /// @return True for a visible object.
    bool visible(unsigned id) const noexcept;
    /// @brief Read selection.
    /// @details Independent of visibility.
    /// @return Selected identifier or zero.
    unsigned selection() const noexcept;
    /// @brief Read the highlight.
    /// @details Independent of visibility.
    /// @return Highlighted identifier or zero.
    unsigned highlight() const noexcept;
    /// @brief Project one coordinate.
    /// @details Clamp input to ten million scene units in either direction.
    /// @param coordinate Scene coordinate.
    /// @param axis Zero for horizontal or one for vertical.
    /// @return Canvas coordinate in pixels.
    int project(int coordinate, unsigned axis) const noexcept;

private:
    unsigned m_members[4097] { }; ///< Category bits by identifier.
    SceneCamera m_cameras[3] { }; ///< Camera at each history level.
    unsigned m_views[3] { 1, 0, 0 }; ///< View at each history level.
    unsigned m_depth { }; ///< Active history level.
    unsigned m_filter { 7 }; ///< Enabled categories.
    unsigned m_selected { }; ///< Persistent selection.
    unsigned m_mark { }; ///< Persistent highlight.
};
}
