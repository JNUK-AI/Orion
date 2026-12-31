#include "Panel.h"
#include "Anatomy.h"
#include "orion/lettering/Glyph.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <orion/Tissue.h>
#include <orion/World.h>
#include <span>
#include <string>
#include <string_view>

namespace ArmStudy {
namespace {
constexpr Point ice { .91F, .96F, 1 }; ///< Main lettering colour.
constexpr Point mint { .29F, .93F, .78F }; ///< Active control colour.
constexpr Point soft { .59F, .72F, .79F }; ///< Secondary label colour.
constexpr Point rule { .20F, .31F, .38F }; ///< Divider colour.
constexpr Point amber { 1, .68F, .27F }; ///< Contact warning colour.

/// @brief Specify a centred rectangle.
/// @details Use the same scale on both screen axes.
struct Rect final {
    float x; ///< Horizontal centre.
    float y; ///< Vertical centre.
    float width; ///< Horizontal span.
    float height; ///< Vertical span.
};

/// @brief Emit one unlit triangle corner.
/// @details Zero depth is the reference plane.
/// @param vertices Destination.
/// @param point Local position.
/// @param colour Display colour.
void plot(Corners& vertices, Point point, Point colour)
{
    vertices.push_back({ .position = point, .normal = hinge, .tint = colour, .unlit = 1 });
}

/// @brief Add a rule or a solid rectangle.
/// @details Draw slightly behind the text plane.
/// @param vertices Destination.
/// @param area Local extent.
/// @param colour Display colour.
void bar(Corners& vertices, Rect area, Point colour)
{
    constexpr float half  = .5F;
    constexpr float depth = -1;
    const float left      = area.x - (half * area.width);
    const float right     = area.x + (half * area.width);
    const float low       = area.y - (half * area.height);
    const float high      = area.y + (half * area.height);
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

/// @brief Place the study title and active display.
/// @details Keep all marks above the moving silhouette.
/// @param vertices Destination.
/// @param settings Active deformation.
/// @param name Display name.
void titleBlock(Corners& vertices, const Settings& settings, std::string_view name)
{
    constexpr Rect firstPulse { .x = -607, .y = 453, .width = 5, .height = 14 };
    bar(vertices, firstPulse, mint);
    constexpr Rect secondPulse { .x = -597, .y = 453, .width = 5, .height = 22 };
    bar(vertices, secondPulse, mint);
    constexpr Rect thirdPulse { .x = -587, .y = 453, .width = 5, .height = 10 };
    bar(vertices, thirdPulse, mint);
    constexpr Rect brand { .x = -455, .y = 453, .width = 228, .height = 14 };
    label(vertices, brand, "ORION    MOTION LAB     01", mint);
    constexpr Rect title { .x = -453, .y = 403, .width = 315, .height = 30 };
    label(vertices, title, "ARTICULATED ARM", ice);
    constexpr Rect topRule { .x = 0, .y = 367, .width = 1220, .height = 1 };
    bar(vertices, topRule, rule);
    constexpr Rect viewName { .x = -557, .y = 331, .width = 108, .height = 13 };
    label(vertices, viewName, name, mint);
    constexpr Rect separator { .x = -482, .y = 331, .width = 2, .height = 16 };
    bar(vertices, separator, rule);
    if ((settings.display == Display::Bones) || (settings.display == Display::Muscles)
        || (settings.display == Display::Overlay)) {
        constexpr Rect radiusKey { .x = -409, .y = 331, .width = 106, .height = 13 };
        constexpr Rect ulnaKey { .x = -296, .y = 331, .width = 84, .height = 13 };
        label(vertices, radiusKey, "RADIUS", mint);
        label(vertices, ulnaKey, "ULNA", amber);
        return;
    }
    constexpr Rect methodName { .x = -360, .y = 331, .width = 202, .height = 13 };
    label(vertices, methodName, settings.pose.preserve ? "DUAL QUATERNION" : "LINEAR BLEND", ice);
}

/// @brief Draw a fixed pressure scale and the peak in this pose.
/// @details The colour ramp uses the same function as each displayed section.
/// @param vertices Destination in the camera plane.
/// @param peak Maximum stress in pascals.
void pressureKey(Corners& vertices, float peak)
{
    constexpr Rect title { .x = -100, .y = 331, .width = 135, .height = 13 };
    constexpr Rect zero { .x = 5, .y = 331, .width = 14, .height = 13 };

    constexpr Rect maximum { .x = 301, .y = 331, .width = 84, .height = 13 };
    constexpr Rect readout { .x = 503, .y = 331, .width = 209, .height = 16 };

    constexpr Rect strip { .x = 35, .y = 331, .width = 6, .height = 12 };

    constexpr int bands    = 36;
    constexpr float kilo   = 1000;
    constexpr float tenths = 100;
    label(vertices, title, "PRESSURE", soft);
    label(vertices, zero, "0", ice);
    for (int i = 0; i < bands; ++i) {
        Rect cell = strip;
        cell.x += static_cast<float>(i) * cell.width;
        const float pressure = tissueModulus * static_cast<float>(i) / (bands - 1);
        bar(vertices, cell, pressureColour(pressure));
    }
    label(vertices, maximum, std::to_string(std::lround(tissueModulus / kilo)) + " KPA", ice);
    const long value         = std::lround(peak / tenths);
    constexpr long decimal   = 10;
    const std::string digits = std::to_string(value / decimal) + "." + std::to_string(value % decimal);
    label(vertices, readout, "PEAK  " + digits + " KPA", ice);
}

constexpr float plotX = -496; ///< Horizontal centre of the skin map.
constexpr float plotY = 85; ///< Vertical centre of the skin map.
constexpr float unit  = 5; ///< Map units per skin sample.

/// @brief Draw the pressure field of the opposed skin.
/// @details Map the hinge direction upwards and the inner bisector to the right.
/// @param vertices Display geometry.
/// @param skin Current contact field.
void skinMap(Corners& vertices, const orion::SkinContact& skin)
{
    constexpr float width = unit * sites;
    constexpr float half  = .5F;
    constexpr float low   = half * (unit - width);
    constexpr Point empty { .12F, .20F, .26F };
    constexpr float dot                            = 1;
    constexpr float pad                            = .35F;
    constexpr float maximum                        = layer.thickness * layer.compression;
    const std::span<const orion::SkinStress> cells = skin.cells();
    std::size_t i                                  = 0;
    for (const orion::SkinStress& cell : cells) {
        const float pressure  = cell.pressure;
        const float x         = plotX + low + (unit * static_cast<float>(i % sites));
        const std::size_t row = i / sites;
        const float y         = plotY + low + (unit * static_cast<float>(row));
        ++i;
        const float size   = pressure > 0 ? unit - pad : dot;
        const Point colour = pressure > 0 ? pressureColour(tissueModulus * pressure / maximum) : empty;
        bar(vertices, { .x = x, .y = y, .width = size, .height = size }, colour);
    }
}

/// @brief Draw one layer of the friction arrow.
/// @details A pale border keeps the dark arrow visible over the empty part of the map.
/// @param vertices Display geometry.
/// @param start Centre of pressure.
/// @param vector Direction and length on the map.
/// @param inner Select the dark core above the border.
void arrow(Corners& vertices, glm::vec2 start, glm::vec2 vector, bool inner)
{
    const glm::vec2 axis = glm::normalize(vector);
    const glm::vec2 edge(-glm::dot(axis, glm::vec2(0, 1)), glm::dot(axis, glm::vec2(1, 0)));
    constexpr float head      = 9;
    constexpr float halfWidth = 1.8F;
    constexpr float tipWidth  = 6;
    constexpr float border    = 1.6F;
    constexpr Point ink { .04F, .08F, .13F };
    const float pad      = inner ? 0 : border;
    const glm::vec2 base = start + vector;
    const glm::vec2 side = (halfWidth + pad) * edge;
    const glm::vec2 tip  = base + (head + (2 * pad)) * axis;
    const glm::vec2 wing = (tipWidth + (2 * pad)) * edge;
    for (const glm::vec2 point : { start - side, base - side, base + side, base + side, start + side, start - side,
             base - wing, tip, base + wing }) {
        plot(vertices, Point(point, inner ? 1 : 0), inner ? ink : ice);
    }
}

/// @brief Draw the friction vector over the pressure map.
/// @details Anchor the vector at the centre of pressure. Its length gives the shear force.
/// @param vertices Display geometry.
/// @param skin Current contact field.
void shearArrow(Corners& vertices, const orion::SkinContact& skin)
{
    const glm::vec2 shear   = skin.reaction().shear;
    constexpr float scale   = 8;
    constexpr float minimum = .5F;
    if (glm::length(shear) < minimum) {
        return;
    }
    const std::span<const orion::SkinStress> cells = skin.cells();
    glm::vec2 sum(0);
    float total   = 0;
    std::size_t i = 0;
    for (const orion::SkinStress& cell : cells) {
        sum += cell.pressure * glm::vec2(i % sites, i / sites);
        total += cell.pressure;
        ++i;
    }
    constexpr float middle = .5F * (sites - 1);
    const glm::vec2 start  = glm::vec2(plotX, plotY) + unit * ((sum / total) - middle);
    arrow(vertices, start, scale * shear, false);
    arrow(vertices, start, scale * shear, true);
}

/// @brief Write one skin measurement.
/// @details Use tenths with a fixed unit to compare successive steps.
/// @param vertices Display geometry.
/// @param y Row centre.
/// @param text Quantity name.
/// @param value Non-negative measurement in display units.
/// @param suffix Unit symbol.
void skinRow(Corners& vertices, float y, std::string_view text, float value, const std::string& suffix)
{
    constexpr long decimal   = 10;
    constexpr float offset   = 57;
    constexpr float width    = 99;
    constexpr float height   = 14;
    const long ticks         = std::lround(decimal * value);
    const std::string number = std::to_string(ticks / decimal) + "." + std::to_string(ticks % decimal);
    label(vertices, { .x = plotX - offset, .y = y, .width = width, .height = height }, text, soft);
    label(vertices, { .x = plotX + offset, .y = y, .width = width, .height = height }, number + suffix, ice);
}

/// @brief Display the skin load separately from the internal muscle stresses.
/// @details Show the percentage of loaded area that slips during this step.
/// @param vertices Display geometry.
/// @param skin Measurements from the final body triangles.
void skinKey(Corners& vertices, const orion::SkinContact& skin)
{
    const orion::SkinReaction load = skin.reaction();
    if (load.area <= 0) {
        return;
    }
    constexpr Rect title { .x = plotX, .y = 233, .width = 215, .height = 16 };
    constexpr Rect line { .x = plotX, .y = 207, .width = 211, .height = 1 };

    constexpr float kilo       = 1000;
    constexpr float percentage = 100;
    constexpr float first      = -49;
    constexpr float stride     = 34;
    label(vertices, title, "SKIN CONTACT", mint);
    bar(vertices, line, rule);
    skinMap(vertices, skin);
    shearArrow(vertices, skin);
    skinRow(vertices, first, "PEAK", load.peak / kilo, " KPA");
    skinRow(vertices, first - stride, "SHEAR", glm::length(load.shear), " N");
    skinRow(vertices, first - (2 * stride), "SLIP", percentage * load.slidingArea / load.area, " PCT");
}

/// @brief Draw the current deformation mode.
/// @details Keep the measurement positions fixed as the values change.
/// @param vertices Destination.
/// @param settings Display settings.
/// @param sample Actual pose.
void header(Corners& vertices, const Settings& settings, const Sample& sample)
{
    constexpr std::array names { "SURFACE", "WEIGHTS", "TOPOLOGY", "BONES", "MUSCLES", "OVERLAY" };
    const std::string_view name = names.at(static_cast<std::size_t>(settings.display));
    titleBlock(vertices, settings, name);
    if (settings.display == Display::Overlay) {
        pressureKey(vertices, sample.tissueState.peak);
    }
    constexpr Rect bendTitle { .x = 113, .y = 453, .width = 116, .height = 13 };
    label(vertices, bendTitle, "FLEXION", soft);
    constexpr Rect twistTitle { .x = 274, .y = 453, .width = 116, .height = 13 };
    label(vertices, twistTitle, "ROTATION", soft);
    constexpr Rect volumeTitle { .x = 435, .y = 453, .width = 116, .height = 13 };
    label(vertices, volumeTitle, "VOLUME PCT", soft);
    constexpr Rect bendValue { .x = 113, .y = 416, .width = 122, .height = 22 };
    label(vertices, bendValue, std::to_string(std::lround(sample.bend)) + " DEG", ice);
    constexpr Rect twistValue { .x = 274, .y = 416, .width = 122, .height = 22 };

    const long degrees     = std::lround(std::abs(settings.pose.twist));
    const std::string turn = std::to_string(degrees) + (settings.pose.twist < 0 ? " PRO" : " SUP");
    label(vertices, twistValue, degrees == 0 ? "NEUTRAL" : turn, ice);

    constexpr double percentage = 100;
    constexpr double tenths     = 10;
    const long value            = std::lround(percentage * tenths * sample.ratio);

    const std::string digits = std::to_string(value);

    constexpr Rect volumeValue { .x = 435, .y = 416, .width = 116, .height = 22 };
    label(vertices, volumeValue, digits.substr(0, digits.size() - 1) + "." + digits.back(),
        settings.pose.preserve ? mint : amber);
    constexpr Rect contactTitle { .x = 574, .y = 453, .width = 120, .height = 13 };
    label(vertices, contactTitle, "ELBOW", soft);
    constexpr Rect contactValue { .x = 574, .y = 416, .width = 112, .height = 19 };
    label(vertices, contactValue, sample.contact ? "LIMIT" : "CLEAR", sample.contact ? amber : mint);
}

/// @brief Draw a keyboard hint.
/// @details A compact filled key precedes each action.
/// @param vertices Destination.
/// @param x Key centre.
/// @param key Shortcut.
/// @param name Action.
/// @param active Highlight enabled modes.
void keycap(Corners& vertices, float x, std::string_view key, std::string_view name, bool active)
{
    constexpr Point ink(.04F, .10F, .16F);
    constexpr float row         = -441;
    constexpr float shift       = 75;
    constexpr float size        = 32;
    constexpr float width       = 18;
    constexpr float height      = 16;
    constexpr float labelWidth  = 96;
    constexpr float labelHeight = 13;

    const Rect keyBox { .x = x, .y = row, .width = size, .height = size };
    bar(vertices, keyBox, active ? mint : soft);
    const Rect shortcut { .x = x, .y = row, .width = width, .height = height };
    label(vertices, shortcut, key, ink);
    const Rect action { .x = x + shift, .y = row, .width = labelWidth, .height = labelHeight };
    label(vertices, action, name, active ? mint : ice);
}

/// @brief Display the interactive bindings.
/// @details Place two lines below the study.
/// @param vertices Destination.
/// @param settings Current mode switches.
void footer(Corners& vertices, const Settings& settings)
{
    constexpr Rect bottomRule { .x = 0, .y = -339, .width = 1220, .height = 1 };
    bar(vertices, bottomRule, rule);
    constexpr Rect flexKey { .x = -520, .y = -382, .width = 184, .height = 15 };
    label(vertices, flexKey, "A  D    FLEX", ice);
    constexpr Rect twistKey { .x = -270, .y = -382, .width = 192, .height = 15 };
    label(vertices, twistKey, "Q  E    TWIST", ice);
    constexpr Rect zoomKey { .x = 0, .y = -382, .width = 215, .height = 15 };
    label(vertices, zoomKey, "W  S    ZOOM", ice);
    constexpr Rect orbitKey { .x = 390, .y = -382, .width = 432, .height = 15 };
    label(vertices, orbitKey, "ARROWS  OR  RIGHT DRAG    ORBIT", ice);
    constexpr float start = -593;
    constexpr float pitch = 182;
    float centre          = start;
    keycap(vertices, centre, "1", "MOTION", settings.moving);
    centre += pitch;
    keycap(vertices, centre, "2", "SLEEVE", settings.sleeve);
    centre += pitch;
    keycap(vertices, centre, "3", "VIEW", settings.display != Display::Skin);
    centre += pitch;
    keycap(vertices, centre, "4", "METHOD", settings.pose.preserve);
    centre += pitch;
    keycap(vertices, centre, "5", "CONTACT", false);
    centre += pitch;
    keycap(vertices, centre, "6", "HUD", false);
    centre += pitch;
    keycap(vertices, centre, "7", "RESET", false);
}
}

bool Settings::operator==(const Settings& other) const
{
    const bool fixed = (std::abs(yaw - other.yaw) <= 0) && (std::abs(pitch - other.pitch) <= 0)
        && (std::abs(zoom - other.zoom) <= 0);
    return fixed && (pose == other.pose) && (display == other.display) && (moving == other.moving)
        && (sleeve == other.sleeve) && (panel == other.panel);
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

orion::Mesh panel(const Settings& settings, const Sample& sample)
{
    auto vertices = std::make_shared<Corners>();
    header(*vertices, settings, sample);
    if (settings.display == Display::Skin) {
        skinKey(*vertices, sample.skin);
    }
    footer(*vertices, settings);
    return vertices;
}
}
