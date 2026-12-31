#pragma once
#include <array>
#include <cstddef>
#include <orion/World.h>

namespace orion {
/// @brief Identify the tissue shown by an anatomical surface.
/// @details Multiple surfaces can share the same layer. The control order preserves the original five shortcuts.
enum class AnatomicalLayer : std::size_t {
    Bones, ///< Rigid skeleton.
    Muscles, ///< Contractile tissue.
    Tendons, ///< Tendons that connect muscle to bone.
    Fascia, ///< Sheets and bands of connective tissue.
    Skin, ///< Outer surface.
    DeepMuscles ///< Muscles beneath the superficial group.
};

/// @brief List the layers in control order.
/// @details Each index matches the corresponding AnatomicalLayer value in the selector.
constexpr std::array anatomicalLayers { AnatomicalLayer::Bones, AnatomicalLayer::Muscles, AnatomicalLayer::Tendons,
    AnatomicalLayer::Fascia, AnatomicalLayer::Skin, AnatomicalLayer::DeepMuscles };

/// @brief Describe the appearance of one layer.
/// @details Hiding a layer retains its opacity for later use.
struct LayerAppearance final {
    bool visible  = true; ///< Visibility switch.
    float opacity = 1; ///< Multiplier for the original vertex coverage.

    /// @brief Check whether a surface can contribute to the frame.
    /// @details Zero opacity suppresses submission without changing the visibility switch.
    /// @return True for a visible layer with positive opacity.
    [[nodiscard]] bool active() const;

    /// @brief Compare two display settings.
    /// @details Include opacity while hidden.
    /// @param other Settings to compare.
    /// @return True for identical settings.
    bool operator==(const LayerAppearance& other) const;
};

/// @brief Control anatomical surfaces independently of their geometry.
/// @details Each copy has independent settings. Initially all layers have full opacity and are visible.
/// An invalid layer throws std::out_of_range. The caller owns the pose and the source meshes.
class AnatomicalLayers final {
public:
    /// @brief Read the settings for one layer.
    /// @details Return a snapshot unaffected by later edits.
    /// @param layer Tissue to inspect.
    /// @return Current appearance.
    [[nodiscard]] LayerAppearance at(AnatomicalLayer layer) const;

    /// @brief Show or hide one tissue.
    /// @details Keep the opacity and all other layers unchanged.
    /// @param layer Tissue to change.
    /// @param visible Requested switch state.
    void setVisible(AnatomicalLayer layer, bool visible);

    /// @brief Set a layer opacity.
    /// @details Reject a non-finite value or a value outside the unit interval with std::invalid_argument before
    /// editing.
    /// @param layer Tissue to change.
    /// @param opacity Fraction of the source opacity to retain.
    void setOpacity(AnatomicalLayer layer, float opacity);

    /// @brief Apply a layer to an immutable posed mesh.
    /// @details Scale the original vertex coverage. Supply the unmodified source on each call.
    /// @param layer Tissue of the surface.
    /// @param source Posed mesh or an empty handle.
    /// @return Empty if absent or inactive, the source at full opacity, or a new shaded snapshot.
    [[nodiscard]] Mesh apply(AnatomicalLayer layer, const Mesh& source) const;

    /// @brief Compare two complete layer selections.
    /// @details Changes to any layer invalidate the selection.
    /// @param other Selection to compare.
    /// @return True if all settings match.
    bool operator==(const AnatomicalLayers& other) const = default;

private:
    std::array<LayerAppearance, anatomicalLayers.size()> m_settings { }; ///< One independent appearance per tissue.
};
}
