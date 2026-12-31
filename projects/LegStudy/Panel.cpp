#include "Geometry.h"
#include "Leg.h"
#include "orion/Anatomy.h"
#include "orion/Muscle.h"
#include "orion/World.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <orion/lettering/Glyph.h>
#include <string>
#include <string_view>
namespace LegStudy {
namespace {
constexpr Point ice { .91F, .96F, 1 }; ///< Main lettering colour.
constexpr Point mint { .29F, .93F, .78F }; ///< Active control colour.
constexpr Point soft { .59F, .72F, .79F }; ///< Secondary label colour.
constexpr Point rule { .20F, .31F, .38F }; ///< Divider colour.
constexpr Point amber { 1, .68F, .27F }; ///< Measurement colour.

/// @brief Specify a centred rectangle.
/// @details Use the same scale on both screen axes.
struct Rect final {
    float x; ///< Horizontal centre.
    float y; ///< Vertical centre.
    float width; ///< Horizontal span.
    float height; ///< Vertical span.
};

/// @brief Offset a layout box.
/// @details Keep the text size independent of the row and column.
/// @param area Reference rectangle.
/// @param x Column offset.
/// @param y Row offset.
/// @return Positioned rectangle.
Rect shift(Rect area, float x, float y)
{
    area.x += x;
    area.y += y;
    return area;
}

/// @brief Emit one unlit triangle corner.
/// @details Zero depth is the reference plane.
/// @param vertices Destination.
/// @param point Local position.
/// @param colour Display colour.
void plot(Corners& vertices, Point point, Point colour)
{
    vertices.push_back({ .position = point, .normal = Point(0, 0, 1), .tint = colour, .unlit = 1 });
}

/// @brief Add a rule or a solid rectangle.
/// @details Draw slightly behind the text plane.
/// @param vertices Destination.
/// @param area Local extent.
/// @param colour Display colour.
/// @param depth Local depth relative to the lettering.
void bar(Corners& vertices, Rect area, Point colour, float depth = -1)
{
    constexpr float half = .5F;
    const float left     = area.x - (half * area.width);
    const float right    = area.x + (half * area.width);
    const float low      = area.y - (half * area.height);
    const float high     = area.y + (half * area.height);
    plot(vertices, { left, low, depth }, colour);
    plot(vertices, { right, low, depth }, colour);
    plot(vertices, { right, high, depth }, colour);
    plot(vertices, { right, high, depth }, colour);
    plot(vertices, { left, high, depth }, colour);
    plot(vertices, { left, low, depth }, colour);
}

/// @brief Centre a label in a box.
/// @details Use Orion lettering without an external font.
/// @param vertices Destination.
/// @param area Local extent.
/// @param text Uppercase text.
/// @param colour Display colour.
void label(Corners& vertices, Rect area, std::string_view text, Point colour)
{
    constexpr std::size_t triangle = 3;
    for (const std::array<glm::vec2, triangle>& face : orion::lettering::fitLine(text, area.width, area.height)) {
        for (const glm::vec2 point : face) {
            plot(vertices, Point(area.x, area.y, 0) + Point(point, 0), colour);
        }
    }
}

/// @brief Shade a grid vertex.
/// @details A low contrast radial falloff keeps the centre of the field visible.
/// @param vertices Destination.
/// @param x Horizontal coordinate.
/// @param y Vertical coordinate.
void field(Corners& vertices, int x, int y)
{
    constexpr Point centre(.138F, .219F, .279F);
    constexpr Point edge(.037F, .076F, .116F);
    constexpr float range = 770;
    const Point point(static_cast<float>(x), static_cast<float>(y), 0);
    plot(vertices, point, glm::mix(centre, edge, glm::smoothstep(0.F, range, glm::length(point))));
}

/// @brief Draw one tissue selector and its opacity scale.
/// @details The colour swatch identifies the tissue even when the visibility switch is off.
/// @param vertices Dynamic instrument mesh.
/// @param state Current controls.
/// @param i Layer number in shortcut order.
void tissueRow(Corners& vertices, const Settings& state, std::size_t i)
{
    constexpr std::array labels { "BONES", "SUPERFICIAL", "TENDONS", "FASCIA", "SKIN", "DEEP" };
    constexpr std::array swatches { Point(.98F, .87F, .67F), Point(.96F, .34F, .23F), Point(.98F, .72F, .32F),
        Point(.51F, .85F, .92F), Point(.91F, .64F, .46F), Point(.95F, .43F, .55F) };
    const View layer                    = orion::anatomicalLayers.at(i);
    const orion::LayerAppearance tissue = state.layers.at(layer);
    const bool selected                 = state.selected == layer;
    constexpr float top                 = 252;
    constexpr float step                = 48;
    const float y                       = top - (step * static_cast<float>(i));
    constexpr Point dark(.03F, .07F, .1F);
    constexpr float percent  = 100;
    const std::string amount = std::to_string(std::lround(tissue.opacity * percent));
    const Point ink          = selected ? mint : ice;

    constexpr Rect keyBox { .x = 373, .y = 0, .width = 26, .height = 26 };
    constexpr Rect number { .x = 373, .y = 0, .width = 17, .height = 15 };

    constexpr Rect name { .x = 456, .y = 0, .width = 96, .height = 16 };
    constexpr Rect status { .x = 543, .y = 0, .width = 34, .height = 12 };

    constexpr Rect value { .x = 600, .y = 0, .width = 42, .height = 16 };
    bar(vertices, shift(keyBox, 0, y), selected ? mint : rule);
    label(vertices, shift(number, 0, y), std::to_string(i + 1), selected ? dark : ice);
    label(vertices, shift(name, 0, y), labels.at(i), ink);
    label(vertices, shift(status, 0, y), tissue.visible ? "ON" : "OFF", tissue.visible ? mint : soft);
    label(vertices, shift(value, 0, y), amount, tissue.visible ? ink : soft);
    constexpr Rect rail { .x = 510, .y = -18, .width = 216, .height = 3 };

    constexpr float origin = rail.x - (rail.width / 2);
    const float width      = rail.width * tissue.opacity;
    bar(vertices, shift(rail, 0, y), rule, -2);
    if (tissue.active()) {
        bar(vertices, { .x = origin + (width / 2), .y = y + rail.y, .width = width, .height = rail.height },
            swatches.at(i));
    }
    if (selected) {
        constexpr Rect pointer { .x = origin, .y = rail.y, .width = 4, .height = 11 };
        bar(vertices, shift(pointer, width, y), mint, 0);
    }
}

/// @brief Display the active preset and the six independent layer states.
/// @details Show the editing shortcut beside the controls instead of covering the hip.
/// @param vertices Dynamic instrument mesh.
/// @param state Live controls.
void header(Corners& vertices, const Settings& state)
{
    constexpr std::array titles { "MUSCLES", "BONES", "SKIN" };
    constexpr Rect preset { .x = 493, .y = 401, .width = 214, .height = 23 };
    label(vertices, preset, !matchesPreset(state) ? "CUSTOM" : titles.at(static_cast<std::size_t>(state.preset)), ice);
    for (std::size_t i = 0; i < orion::anatomicalLayers.size(); ++i) {
        tissueRow(vertices, state, i);
    }
    constexpr Rect hint { .x = 489, .y = -44, .width = 263, .height = 14 };
    if (state.blocked) {
        label(vertices, hint, "HIP CONTACT LIMIT", amber);
        return;
    }
    label(vertices, hint, state.selected ? "A D  OPACITY    1-6  POSE" : "REPEAT SHORTCUT TO TOGGLE",
        state.selected ? mint : soft);
}

/// @brief Draw a joint angle on the permitted interval.
/// @details The position of the tick gives the angle relative to both limits.
/// @param vertices Destination.
/// @param settings Current controls.
/// @param i Joint index.
void joint(Corners& vertices, const Settings& settings, std::size_t i)
{
    constexpr std::array labels { "HIP FLEX", "HIP SIDE", "HIP TURN", "KNEE", "ANKLE", "TOE BASE" };
    const bool active       = !settings.selected && (i == settings.axis);
    const Point ink         = active ? mint : ice;
    constexpr float top     = 234;
    constexpr float pitch   = 88;
    const float y           = top - (pitch * static_cast<float>(i));
    const float angle       = settings.angles.at(i);
    const float fraction    = (angle - low.at(i)) / (high.at(i) - low.at(i));
    const float display     = i == settings.angles.size() - 1 ? angle + digits.front().elevation : angle;
    const std::string value = std::to_string(std::lround(display));
    constexpr Point dark(.03F, .07F, .1F);
    constexpr Rect keyBox { .x = -595, .y = 0, .width = 30, .height = 30 };
    bar(vertices, shift(keyBox, 0, y), active ? mint : rule);
    constexpr Rect keyNumber { .x = -595, .y = 0, .width = 20, .height = 16 };
    label(vertices, shift(keyNumber, 0, y), std::to_string(i + 1), active ? dark : ice);
    constexpr Rect jointName { .x = -510, .y = 0, .width = 106, .height = 16 };
    label(vertices, shift(jointName, 0, y), labels.at(i), ink);
    constexpr Rect angleBox { .x = -397, .y = 0, .width = 62, .height = 21 };
    label(vertices, shift(angleBox, 0, y), value, ink);
    constexpr float beginning = -566;
    constexpr float extent    = 190;
    const float marker        = beginning + (extent * fraction);

    constexpr Rect rail { .x = -471, .y = -26, .width = 200, .height = 2 };
    bar(vertices, shift(rail, 0, y), rule, -2);
    constexpr Rect pointer { .x = 0, .y = -26, .width = 5, .height = 13 };
    bar(vertices, shift(pointer, marker, y), active ? mint : soft);
}

/// @brief Locate a path and its values.
/// @details Use the same spacing for the titles and the live panel.
/// @param i Path index.
/// @return Row offset.
float pathRow(std::size_t i)
{
    constexpr float top   = -193;
    constexpr float pitch = 41;
    return top - (pitch * static_cast<float>(i));
}

/// @brief Draw muscle measurements.
/// @details Length is the path length. Radius is a percentage of the neutral radius.
/// @param vertices Destination.
/// @param tissues Measured paths.
void instruments(Corners& vertices, const Tissues& tissues)
{
    for (std::size_t i = 0; i < tissues.size(); ++i) {
        const float y                   = pathRow(i);
        const orion::MusclePose& tissue = tissues.at(i);
        constexpr int milli             = 1000;
        constexpr int decimal           = 10;
        const int millimetres           = static_cast<int>(std::lround(tissue.length * milli));
        const int tenths                = static_cast<int>(std::lround(tissue.radialScale * milli));
        const std::string ratio         = std::to_string(tenths / decimal) + "." + std::to_string(tenths % decimal);

        constexpr Rect lengthBox { .x = 519, .y = 0, .width = 49, .height = 16 };
        label(vertices, shift(lengthBox, 0, y), std::to_string(millimetres), soft);
        constexpr Rect radiusBox { .x = 589, .y = 0, .width = 62, .height = 16 };
        label(vertices, shift(radiusBox, 0, y), ratio, tissue.radialScale > 1 ? amber : mint);
    }
}

/// @brief Display keyboard and mouse controls.
/// @details Keep each key next to its action.
/// @param vertices Destination.
void footer(Corners& vertices)
{
    constexpr Rect baseline { .x = 0, .y = -368, .width = 1220, .height = 1 };
    bar(vertices, baseline, rule);
    constexpr std::array keys { "A D", "SHIFT", "Q E", "W S", "ARROWS OR RIGHT DRAG", "7" };
    constexpr std::array actions { "ADJUST", "FAST", "PRESET", "ZOOM", "ORBIT", "RESET" };
    constexpr std::array positions { -548, -381, -211, -39, 247, 555 };
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const float x = static_cast<float>(positions.at(i));
        constexpr Rect shortcut { .x = 0, .y = -415, .width = 280, .height = 17 };
        label(vertices, shift(shortcut, x, 0), keys.at(i), mint);
        constexpr Rect caption { .x = 0, .y = -450, .width = 126, .height = 14 };
        label(vertices, shift(caption, x, 0), actions.at(i), ice);
    }
}
}
orion::Mesh backdrop()
{
    auto vertices        = std::make_shared<Corners>();
    constexpr int step   = 64;
    constexpr int width  = 2048;
    constexpr int height = 576;
    for (int column = -width; column < width; column += step) {
        for (int row = -height; row < height; row += step) {
            field(*vertices, column, row);
            field(*vertices, column + step, row);
            field(*vertices, column + step, row + step);
            field(*vertices, column, row);
            field(*vertices, column + step, row + step);
            field(*vertices, column, row + step);
        }
    }
    return vertices;
}

orion::Mesh captions()
{
    auto mesh         = std::make_shared<Corners>();
    Corners& vertices = *mesh;

    constexpr Rect brand { .x = -500, .y = 450, .width = 220, .height = 14 };
    label(vertices, brand, "ORION   MOTION LAB   02", mint);
    constexpr Rect title { .x = -499, .y = 401, .width = 222, .height = 33 };
    label(vertices, title, "RIGHT LEG", ice);
    constexpr Rect category { .x = 493, .y = 450, .width = 160, .height = 14 };
    label(vertices, category, "PRESET", soft);
    constexpr Rect axisTitle { .x = -490, .y = 310, .width = 232, .height = 15 };
    label(vertices, axisTitle, "JOINT ANGLES   DEG", soft);
    constexpr Rect axisRule { .x = -490, .y = 282, .width = 240, .height = 1 };
    bar(vertices, axisRule, rule);
    constexpr std::array labels { "QUADRICEPS", "HAMSTRINGS", "CALF", "TIBIALIS ANT" };
    constexpr Rect layerTitle { .x = 450, .y = 310, .width = 180, .height = 15 };
    label(vertices, layerTitle, "SHIFT  1-6   LAYERS", soft);
    constexpr Rect opacityTitle { .x = 592, .y = 310, .width = 48, .height = 15 };
    label(vertices, opacityTitle, "PCT", soft);
    constexpr Rect tissueRule { .x = 489, .y = 282, .width = 260, .height = 1 };
    bar(vertices, tissueRule, rule);
    constexpr Rect pathTitle { .x = 489, .y = -102, .width = 230, .height = 15 };
    label(vertices, pathTitle, "MUSCLE PATHS", soft);
    constexpr Rect pathRule { .x = 489, .y = -127, .width = 260, .height = 1 };
    bar(vertices, pathRule, rule);
    constexpr Rect lengthKey { .x = 519, .y = -154, .width = 48, .height = 12 };
    label(vertices, lengthKey, "MM", soft);
    constexpr Rect radiusKey { .x = 589, .y = -154, .width = 69, .height = 12 };
    label(vertices, radiusKey, "RAD PCT", soft);
    constexpr Rect pathName { .x = 415, .y = 0, .width = 114, .height = 14 };
    for (std::size_t i = 0; i < labels.size(); ++i) {
        label(vertices, shift(pathName, 0, pathRow(i)), labels.at(i), ice);
    }
    footer(vertices);
    return mesh;
}

orion::Mesh panel(const Settings& state, const Tissues& tissues)
{
    auto vertices                  = std::make_shared<Corners>();
    constexpr std::size_t capacity = 34000;
    vertices->reserve(capacity);
    header(*vertices, state);
    for (std::size_t i = 0; i < state.angles.size(); ++i) {
        joint(*vertices, state, i);
    }
    instruments(*vertices, tissues);

    return vertices;
}
}
