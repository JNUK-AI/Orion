#include <algorithm>
#include <array>
#include <gtest/gtest.h>
#include <initializer_list>
#include <limits>
#include <memory>
#include <orion/Anatomy.h>
#include <orion/World.h>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
constexpr float half    = .5F; ///< Partial coverage.
constexpr float quarter = half * half; ///< Product of two equal opacities.

/// @brief Bind a triangle with non-uniform coverage.
/// @details The first corner starts at half coverage. The last corner is transparent.
/// @return Immutable reference surface.
Mesh paintedTriangle()
{
    return std::make_shared<std::vector<Vertex>>(
        std::initializer_list<Vertex> { { .position = { 0, 0, 0 }, .normal = { 0, 0, 1 }, .opacity = half },
            { .position = { 1, 0, 0 }, .normal = { 0, 0, 1 } },
            { .position = { 0, 1, 0 }, .normal = { 0, 0, 1 }, .opacity = 0 } });
}

/// @brief Check a hide and reveal cycle on a copy.
/// @details The opacity must survive both visibility changes.
/// @param layer Tissue to inspect.
/// @param original Unmodified reference settings.
void exerciseLayer(AnatomicalLayer layer, const AnatomicalLayers& original)
{
    AnatomicalLayers edited = original;
    edited.setOpacity(layer, quarter);
    edited.setVisible(layer, false);
    const LayerAppearance hidden { .visible = false, .opacity = quarter };
    EXPECT_EQ(edited.at(layer), hidden);
    edited.setVisible(layer, true);
    const LayerAppearance restored { .opacity = quarter };
    EXPECT_EQ(edited.at(layer), restored);
    edited.setOpacity(layer, 1);
    EXPECT_EQ(edited, original);
}
/// @brief Confirm that each layer owns its visibility and opacity.
/// @details A change in one session must leave the other session unchanged.
TEST(AnatomyLayers, IndependentControls)
{
    const AnatomicalLayers original;
    for (const AnatomicalLayer layer : anatomicalLayers) {
        exerciseLayer(layer, original);
    }
}

/// @brief Compose opacity with the source vertex coverage.
/// @details Repeated edits must use the original mesh and preserve snapshots.
TEST(AnatomyLayers, ImmutableCoverage)
{
    AnatomicalLayers layers;
    constexpr AnatomicalLayer selected = AnatomicalLayer::Fascia;
    const Mesh source                  = paintedTriangle();
    layers.setOpacity(selected, half);
    const Mesh faded = layers.apply(selected, source);
    ASSERT_TRUE(faded);
    EXPECT_FLOAT_EQ(faded->front().opacity, quarter);
    EXPECT_FLOAT_EQ(faded->at(1).opacity, half);
    EXPECT_FLOAT_EQ(faded->back().opacity, 0);
    EXPECT_EQ(layers.apply(AnatomicalLayer::Muscles, source), source);
    EXPECT_FLOAT_EQ(source->front().opacity, half);
}

/// @brief Check both limits and hidden state.
/// @details A hidden layer retains its opacity. Full opacity reuses the source.
TEST(AnatomyLayers, VisibilityAndEndpoints)
{
    AnatomicalLayers layers;
    constexpr AnatomicalLayer selected = AnatomicalLayer::Skin;
    const Mesh source                  = paintedTriangle();
    layers.setVisible(selected, false);
    EXPECT_FALSE(layers.apply(selected, source));
    layers.setOpacity(selected, 0);
    layers.setVisible(selected, true);
    EXPECT_FALSE(layers.apply(selected, source));
    EXPECT_TRUE(layers.at(selected).visible);
    layers.setOpacity(selected, 1);
    EXPECT_EQ(layers.apply(selected, source), source);
    EXPECT_FALSE(layers.apply(selected, { }));
}

/// @brief Check rejection of an invalid opacity.
/// @details Let exceptions of the wrong type fail the test.
/// @param layers Controls under test.
/// @param value Invalid opacity.
/// @return True if the setter reported an invalid argument.
bool invalidOpacity(AnatomicalLayers& layers, float value)
{
    try {
        layers.setOpacity(AnatomicalLayer::Bones, value);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

/// @brief Check the category bound.
/// @details Use the first index outside the set of supported layers.
/// @param layers Controls under test.
/// @return True if the selector was out of range.
bool invalidLayer(AnatomicalLayers& layers)
{
    constexpr AnatomicalLayer missing = static_cast<AnatomicalLayer>(anatomicalLayers.size());
    try {
        layers.setVisible(missing, false);
    } catch (const std::out_of_range&) {
        return true;
    }
    return false;
}

/// @brief Reject invalid layer selectors and opacity values.
/// @details Rejected edits must preserve all layers.
TEST(AnatomyLayers, RejectInvalidSettings)
{
    AnatomicalLayers layers;
    const AnatomicalLayers before = layers;
    constexpr std::array invalid { -.1F, 1.1F, std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::quiet_NaN() };
    const auto rejected = [&](float value) { return invalidOpacity(layers, value); };
    EXPECT_TRUE(std::ranges::all_of(invalid, rejected));
    EXPECT_TRUE(invalidLayer(layers));
    EXPECT_EQ(layers, before);
}
}
}
