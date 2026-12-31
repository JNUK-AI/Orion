#include "Leg.h"
#include "orion/Anatomy.h"
#include "orion/Simulation.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/geometric.hpp>

namespace LegStudy {
namespace {
constexpr std::array presets { Preset::Muscles, Preset::Bones, Preset::Skin }; ///< Previous and next view order.

/// @brief Determine which layers a preset shows.
/// @details Keep the skin separate from the muscle view.
/// @param preset Starting view.
/// @param layer Tissue to check.
/// @return True for a visible tissue.
bool included(Preset preset, View layer)
{
    const bool muscle = (preset == Preset::Muscles) && (layer != View::Skin);
    const bool bone   = (preset == Preset::Bones) && (layer == View::Bones);
    const bool skin   = (preset == Preset::Skin) && (layer == View::Skin);
    return muscle || bone || skin;
}

/// @brief Change the visibility mask without replacing the layer opacities.
/// @details The muscle preset includes the deeper bones, fascia and tendons.
/// @param state Live controls.
/// @param preset Requested view.
void activate(Settings& state, Preset preset)
{
    state.preset = preset;
    state.selected.reset();
    for (const View layer : orion::anatomicalLayers) {
        state.layers.setVisible(layer, included(preset, layer));
    }
}

/// @brief Select a preset on the first tick of a key press.
/// @details Release either key before requesting another change.
/// @param state Live session controls.
/// @param direction Signed preset input.
void selectView(Settings& state, float direction)
{
    const bool pressed = std::abs(direction) > 0.F;
    if (pressed && !state.held) {
        const std::size_t index   = static_cast<std::size_t>(state.preset);
        const std::size_t advance = direction > 0 ? 1 : presets.size() - 1;
        activate(state, presets.at((index + advance) % presets.size()));
    }
    state.held = pressed;
}

/// @brief Select a tissue or a joint.
/// @details Repeating the same layer shortcut toggles visibility. A plain number restores joint editing.
/// @param state Live session controls.
/// @param controls One-shot number keys with the speed modifier.
void selectTarget(Settings& state, const orion::Controls& controls)
{
    for (std::size_t i = 0; i < state.angles.size(); ++i) {
        if ((controls.actions & (1U << i)) == 0) {
            continue;
        }
        if (!controls.fast || (i >= orion::anatomicalLayers.size())) {
            state.selected.reset();
            state.axis = i;
            return;
        }
        const View layer = orion::anatomicalLayers.at(i);
        if (state.selected == layer) {
            state.layers.setVisible(layer, !state.layers.at(layer).visible);
        }
        state.selected = layer;
        return;
    }
}

/// @brief Clamp an interactive fade to exact endpoints.
/// @details Account for rounding across a hundred key ticks. A residual opacity would keep a clear mesh pickable.
/// @param value Result of one keyboard step.
/// @return Opacity in the closed unit interval.
float fade(float value)
{
    constexpr float tolerance = 1.e-6F;
    if (value <= tolerance) {
        return 0;
    }
    return value >= 1.F - tolerance ? 1.F : value;
}

/// @brief Drive the selected control within its own limits.
/// @details A hidden tissue retains its visibility switch when the opacity changes.
/// @param state Live controls.
/// @param step Current input sample.
void adjust(Settings& state, const orion::Step& step)
{
    const float travel = glm::dot(step.input, lateral) * static_cast<float>(orion::Step::seconds);
    if (state.selected) {
        constexpr float normalFade = .6F;
        constexpr float fastFade   = 1.8F;
        const View layer           = *state.selected;
        const float rate           = step.controls.fast ? fastFade : normalFade;
        const float opacity        = state.layers.at(layer).opacity;
        state.layers.setOpacity(layer, fade(opacity + (travel * rate)));
        return;
    }
    constexpr float normalRate = 52.F;
    constexpr float fastRate   = 136.F;
    const float rate           = step.controls.fast ? fastRate : normalRate;
    float& angle               = state.angles.at(state.axis);
    angle                      = std::clamp(angle + (travel * rate), low.at(state.axis), high.at(state.axis));
}
}

bool matchesPreset(const Settings& state)
{
    return std::ranges::all_of(orion::anatomicalLayers,
        [&](View layer) { return state.layers.at(layer).visible == included(state.preset, layer); });
}

orion::AnatomicalLayers initialLayers()
{
    orion::AnatomicalLayers layers;
    constexpr float fasciaOpacity = .30F;
    layers.setOpacity(View::Fascia, fasciaOpacity);
    layers.setVisible(View::Skin, false);
    return layers;
}

void update(Settings& state, const orion::Step& step)
{
    constexpr unsigned reset = 64;
    if ((step.controls.actions & reset) != 0) {
        state = Settings { };
        return;
    }
    selectView(state, glm::dot(step.input, vertical));
    selectTarget(state, step.controls);
    adjust(state, step);
    constexpr float turn      = 360;
    constexpr float elevation = 84;
    constexpr float zoomRate  = .022F;

    state.yaw   = std::remainder(state.yaw + glm::dot(step.controls.look, glm::vec2(1, 0)), turn);
    state.pitch = std::clamp(state.pitch + glm::dot(step.controls.look, glm::vec2(0, 1)), -elevation, elevation);

    constexpr float minimumZoom = .7F;
    constexpr float maximumZoom = 3.5F;

    state.zoom = std::clamp(state.zoom - (glm::dot(step.input, posterior) * zoomRate), minimumZoom, maximumZoom);
}
}
