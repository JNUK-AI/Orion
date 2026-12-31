#include "Geometry.h"
#include "Leg.h"
#include "orion/Anatomy.h"
#include "orion/Skeleton.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <glm/ext/vector_uint4_sized.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>
#include <orion/Desktop.h>
#include <orion/Frame.h>
#include <orion/Project.h>
#include <orion/Renderer.h>
#include <orion/Simulation.h>
#include <orion/World.h>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace LegStudy {
namespace {
constexpr std::array keys { "legBones", "legMuscles", "legTendons", "legFascia", "legSkin",
    "legDeepMuscles" }; ///< Shortcut order.
constexpr unsigned fasciaKey = 8; ///< Fourth selection key.
constexpr unsigned resetKey  = 64; ///< Seventh selection key.

/// @brief Start a disposable play session.
/// @details The registry outlives the simulation. Each test starts with the reference camera and pose.
class Session final {
    orion::Registry m_registry; ///< Study assets.
    orion::Simulation m_sim; ///< Isolated live pose.

public:
    /// @brief Load the study and run its first tick.
    /// @details Load the world from the directory of this test.
    Session()
    {
        install(m_registry);
        m_sim.play(orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "LegStudy.world", m_registry),
            m_registry);
        step();
    }

    /// @brief Read the current play world.
    /// @details The session owns the returned reference.
    /// @return Live play copy.
    const orion::World& world() const
    {
        return m_sim.world();
    }

    /// @brief Apply one sample of keyboard input.
    /// @details Action bits are one-shot key presses.
    /// @param action Number key mask.
    /// @param shift Modifier state.
    /// @param motion Movement of the controls.
    void step(unsigned action = 0, bool shift = false, Point motion = { })
    {
        m_sim.advance(orion::Step::seconds, motion, { .fast = shift, .actions = action });
    }

    /// @brief Hold the opacity key with the speed modifier.
    /// @details Apply each movement through the normal player input.
    /// @param ticks Number of fixed ticks.
    void brighten(int ticks)
    {
        for (int i = 0; i < ticks; ++i) {
            step(0, true, lateral);
        }
    }

    /// @brief Look up an enabled tissue by its registry key.
    /// @details Zero indicates a hidden or absent surface.
    /// @param name Registry key.
    /// @return Stable live identifier or zero.
    orion::Id visible(std::string_view name) const
    {
        for (const auto& [identifier, entity] : m_sim.world().entities()) {
            if (entity.surface.has_value() && (entity.surface->key == name) && m_sim.world().visible(identifier)) {
                return identifier;
            }
        }
        return 0;
    }

    /// @brief Read the visible mesh.
    /// @details Return an empty handle when the layer is absent.
    /// @param name Registry key.
    /// @return Immutable mesh snapshot.
    orion::Mesh mesh(std::string_view name) const
    {
        const orion::Id identifier = visible(name);
        if (identifier == 0) {
            return { };
        }
        const orion::Entity& entity = m_sim.world().at(identifier);
        if (!entity.surface) {
            throw std::logic_error("Missing tissue");
        }
        return entity.surface->mesh;
    }
};
}

/// @brief Verify the six independent anatomical surfaces.
/// @details Hide the iliotibial tract while retaining the lower leg tendons and the muscles underneath.
TEST(LegDissection, SeparateFascia)
{
    Session leg;
    const orion::Mesh muscles = leg.mesh("legMuscles");
    const orion::Mesh tendons = leg.mesh("legTendons");
    const orion::Id fascia    = leg.visible("legFascia");
    ASSERT_TRUE(tendons);
    ASSERT_NE(fascia, 0U);
    leg.step(fasciaKey, true);
    EXPECT_EQ(leg.visible("legFascia"), fascia);
    leg.step(fasciaKey, true);
    EXPECT_FALSE(leg.mesh("legFascia"));
    EXPECT_EQ(leg.mesh("legTendons"), tendons);
    EXPECT_EQ(leg.mesh("legMuscles"), muscles);
    leg.step(fasciaKey, true);
    EXPECT_EQ(leg.visible("legFascia"), fascia);
}

/// @brief Check that layer controls leave the active joint intact.
/// @details Select the first layer, then use the decrease key.
TEST(LegDissection, PoseIsolation)
{
    Settings state;
    const Angles original = state.angles;
    update(state, { .input = { }, .time = 0, .controls = { .fast = true, .actions = 1 } });
    update(state, { .input = -lateral, .time = 0 });
    EXPECT_EQ(state.angles, original);
}

namespace {
/// @brief Check the first two uses of a layer shortcut.
/// @details Selection leaves the switches intact. The second use reverses one switch.
/// @param state Current controls.
/// @param layer Expected target.
/// @param shortcut Modified number key.
void selectAndToggle(Settings& state, View layer, const orion::Step& shortcut)
{
    orion::AnatomicalLayers expected = state.layers;
    update(state, shortcut);
    EXPECT_EQ(state.selected, layer);
    EXPECT_EQ(state.layers, expected);
    update(state, shortcut);
    expected.setVisible(layer, !expected.at(layer).visible);
    EXPECT_EQ(state.layers, expected);
}

/// @brief Send layer edits through the fixed tick.
/// @details A shortcut first selects, then toggles. Hidden tissues retain edits.
/// @param index Shortcut offset in the anatomical layer list.
void editLayer(std::size_t index)
{
    Settings state;
    const orion::Step shortcut { .input = { }, .time = 0, .controls = { .fast = true, .actions = 1U << index } };

    const View layer        = orion::anatomicalLayers.at(index);
    const Settings original = state;
    selectAndToggle(state, layer, shortcut);
    const bool custom = !matchesPreset(state);
    update(state, { .input = -lateral, .time = 0 });
    const float opacity = state.layers.at(layer).opacity;
    EXPECT_LT(opacity, original.layers.at(layer).opacity);
    orion::AnatomicalLayers expected = original.layers;
    expected.setOpacity(layer, opacity);
    update(state, shortcut);
    EXPECT_EQ(state.layers, expected);
    EXPECT_TRUE(custom && matchesPreset(state) && (state.angles == original.angles));
}

/// @brief Compare posed vertices without relying on mesh storage.
/// @details Compare geometry, normals and coverage at every corner.
/// @param left Posed surface.
/// @param right Reference surface.
/// @return True for matching visible surfaces.
bool sameSurface(const orion::Mesh& left, const orion::Mesh& right)
{
    if (!left || !right) {
        return false;
    }
    return std::ranges::equal(*left, *right, [](const orion::Vertex& first, const orion::Vertex& second) {
        constexpr float tolerance = 1.e-6F;
        return (first.position == second.position) && (first.normal == second.normal)
            && (std::abs(first.opacity - second.opacity) <= tolerance);
    });
}

constexpr int width  = 400; ///< Test viewport width in pixels.
constexpr int height = 250; ///< Test viewport height in pixels.

/// @brief Store a detected sample of the iliotibial tract.
/// @details Keep its colour for comparison after a change of opacity.
struct Sample final {
    int x; ///< Horizontal pixel.
    int y; ///< Vertical pixel.
    glm::u8vec4 faded; ///< Colour with partial coverage.
    glm::u8vec4 muscle { }; ///< Colour of the tissue behind the tract.
};

/// @brief Locate the tract in the rendered frame.
/// @details Use the picking buffer so the check is independent of the camera angles.
/// @param renderer Completed frame.
/// @param fascia Visible tract identifier.
/// @return Samples from the front surface.
std::vector<Sample> tract(const orion::Renderer& renderer, orion::Id fascia)
{
    std::vector<Sample> points;
    constexpr int stride = 5;
    for (int row = 0; row < height; row += stride) {
        for (int column = 0; column < width; column += stride) {
            if (renderer.pick(column, row) == fascia) {
                points.push_back({ .x = column, .y = row, .faded = renderer.pixel(column, row) });
            }
        }
    }
    return points;
}

/// @brief Find pixels where the tract covers muscle.
/// @details Use a second frame with the fascia switched off.
/// @param renderer Completed frame.
/// @param muscle Visible muscle identifier.
/// @param points Samples of the tract. Remove samples without muscle behind them.
void underlying(const orion::Renderer& renderer, orion::Id muscle, std::vector<Sample>& points)
{
    std::erase_if(points, [&](const Sample& sample) { return renderer.pick(sample.x, sample.y) != muscle; });
    for (Sample& sample : points) {
        sample.muscle = renderer.pixel(sample.x, sample.y);
    }
}

/// @brief Test for colour changes in the overlap area.
/// @details Compare the same pixels with partial, zero and full coverage.
/// @param renderer Frame with opaque fascia.
/// @param points Samples above the muscle.
/// @return Number of pixels with three distinct colours.
std::size_t changedPixels(const orion::Renderer& renderer, const std::vector<Sample>& points)
{
    std::size_t count = 0;
    for (const Sample& sample : points) {
        const glm::u8vec4 full = renderer.pixel(sample.x, sample.y);
        if ((full != sample.faded) && (full != sample.muscle) && (sample.muscle != sample.faded)) {
            ++count;
        }
    }
    return count;
}
}

/// @brief Check all layer shortcuts.
/// @details Restore the preset after each pair of toggles.
TEST(LegDissection, AllShortcuts)
{
    for (std::size_t i = 0; i < keys.size(); ++i) {
        editLayer(i);
    }
}

/// @brief Verify the location of the two fibrous layers.
/// @details The tract crosses the knee. Check the lower and upper tendon groups.
TEST(LegDissection, AtlasRoles)
{
    const orion::Skeleton bind = bindRig();
    const orion::Mesh fascia   = Layer(bind, View::Fascia).rest();
    const orion::Mesh tendons  = Layer(bind, View::Tendons).rest();
    const float knee           = glm::dot(bind.position(Knee), vertical);

    const auto below     = [knee](const orion::Vertex& corner) { return glm::dot(corner.position, vertical) < knee; };
    const auto spansKnee = [&](const orion::Mesh& mesh) {
        const bool extendsBelow = std::ranges::any_of(*mesh, below);
        return extendsBelow && !std::ranges::all_of(*mesh, below);
    };
    EXPECT_TRUE(spansKnee(tendons));
    EXPECT_TRUE(spansKnee(fascia));
}

/// @brief Check both endpoints of a keyboard fade.
/// @details The zero reading must suppress the mesh even when the visibility switch stays on.
TEST(LegDissection, FadeEndpoints)
{
    Settings state;
    update(state, { .input = { }, .time = 0, .controls = { .fast = true, .actions = fasciaKey } });
    constexpr int initialPercent = 30;
    for (int i = 0; i < initialPercent; ++i) {
        update(state, { .input = -lateral, .time = 0 });
    }
    const orion::LayerAppearance clear { .opacity = 0 };
    EXPECT_EQ(state.layers.at(View::Fascia), clear);
    constexpr int fastSteps = 36;
    for (int i = 0; i < fastSteps; ++i) {
        update(state, { .input = lateral, .time = 0, .controls = { .fast = true } });
    }
    EXPECT_EQ(state.layers.at(View::Fascia).opacity, 1.F);
}

/// @brief Check that a full fade removes an opaque tissue.
/// @details One hundred keyboard steps must give zero coverage with no residual pick surface.
TEST(LegDissection, FadeFromFull)
{
    Settings state;
    update(state, { .input = { }, .time = 0, .controls = { .fast = true, .actions = 1 } });
    constexpr int fullPercent = 100;
    for (int i = 0; i < fullPercent; ++i) {
        update(state, { .input = -lateral, .time = 0 });
    }
    EXPECT_EQ(state.layers.at(View::Bones).opacity, 0.F);
    for (int i = 0; i < fullPercent; ++i) {
        update(state, { .input = lateral, .time = 0 });
    }
    EXPECT_EQ(state.layers.at(View::Bones).opacity, 1.F);
}

/// @brief Show skin and all deeper layers in a single frame.
/// @details A skin opacity edit must preserve the original fascia coverage.
TEST(LegDissection, StackedLayers)
{
    Session leg;
    const orion::Mesh fascia   = leg.mesh("legFascia");
    constexpr unsigned skinKey = 16;
    leg.step(skinKey, true);
    leg.step(skinKey, true);
    leg.step(0, false, -lateral);
    const auto visible = [&](std::string_view name) { return leg.visible(name) != 0; };
    ASSERT_TRUE(std::ranges::all_of(keys, visible));
    EXPECT_LT(leg.mesh("legSkin")->front().opacity, 1.F);
    EXPECT_EQ(leg.mesh("legFascia"), fascia);
}

/// @brief Check preset changes, key release and reset.
/// @details The previous and next controls preserve opacity. Reset restores the original pose and display.
TEST(LegDissection, PresetsAndReset)
{
    Settings state;
    update(state, { .input = -lateral, .time = 0, .controls = { .fast = true, .actions = fasciaKey } });
    const orion::LayerAppearance faded = state.layers.at(View::Fascia);
    update(state, { .input = vertical, .time = 0 });
    update(state, { .input = vertical, .time = 0 });
    EXPECT_EQ(state.preset, Preset::Bones);
    EXPECT_FALSE(state.selected);
    EXPECT_FALSE(state.layers.at(View::Muscles).visible);
    update(state, { .input = { }, .time = 0 });
    update(state, { .input = -vertical, .time = 0 });
    EXPECT_EQ(state.layers.at(View::Fascia), faded);
    update(state, { .input = { }, .time = 0 });
    update(state, { .input = -vertical, .time = 0 });
    EXPECT_EQ(state.preset, Preset::Skin);
    EXPECT_TRUE(state.layers.at(View::Skin).visible);
    update(state, { .input = lateral, .time = 0, .controls = { .actions = resetKey } });
    EXPECT_EQ(state.layers, initialLayers());
    EXPECT_EQ(state.angles, Settings().angles);
}

/// @brief Compare a hidden layer with a continuously visible control.
/// @details Pose the knee while the tract is hidden. Reuse the new pose on the next reveal.
TEST(LegDissection, RevealAfterFlexion)
{
    Session control;
    Session leg;
    const orion::Mesh start = leg.mesh("legFascia");
    leg.step(fasciaKey, true);
    leg.step(fasciaKey, true);
    constexpr unsigned knee = 8;
    leg.step(knee, false, lateral);
    control.step(knee, false, lateral);
    leg.step(fasciaKey, true);
    EXPECT_FALSE(leg.mesh("legFascia"));
    leg.step(fasciaKey, true);
    EXPECT_FALSE(sameSurface(leg.mesh("legFascia"), start));
    EXPECT_TRUE(sameSurface(leg.mesh("legFascia"), control.mesh("legFascia")));
}

/// @brief Verify actual colour and picking for the lateral thigh.
/// @details Inspect the same pose with translucent, hidden and opaque fascia.
TEST(LegDissection, MuscleThroughFascia)
{
    orion::Desktop desktop("Leg dissection", true);
    orion::Renderer renderer;
    constexpr int samples = 4;
    renderer.setSamples(samples);
    Session leg;
    const auto render = [&]() { renderer.render(orion::extract(leg.world(), { }), width, height); };
    render();
    EXPECT_GT(renderer.translucentDraws(), 0U);
    std::vector<Sample> points = tract(renderer, leg.visible("legFascia"));
    leg.step(fasciaKey, true);
    leg.step(fasciaKey, true);
    render();
    underlying(renderer, leg.visible("legMuscles"), points);
    leg.step(fasciaKey, true);
    constexpr int fadeSteps = 24;
    leg.brighten(fadeSteps);
    render();
    EXPECT_EQ(renderer.translucentDraws(), 0U);
    constexpr std::size_t minimum = 5;
    EXPECT_GE(changedPixels(renderer, points), minimum);
}
}
