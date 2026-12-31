#include "Anatomy.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <numbers>
#include <vector>

namespace ArmStudy {
namespace {
/// @brief Identify an ordered contour.
/// @details Indices refer to shared points.
using Ring                       = std::vector<std::size_t>;
constexpr float metre            = .001F; ///< Metres per millimetre in the profile tables.
constexpr std::size_t socketSize = 3; ///< Number of contours around the thumb.
constexpr std::size_t sides      = 20; ///< Points per arm contour.
constexpr std::size_t across     = sides / 2; ///< Index opposite the first point.
constexpr std::size_t digitSides = 8; ///< Points per finger contour.
constexpr float turn             = 2 * std::numbers::pi_v<float>; ///< One revolution in radians.
constexpr Point skin { .96F, .67F, .49F }; ///< Base skin colour.
constexpr Point flush { .91F, .54F, .40F }; ///< Colour at the fingertips.

/// @brief Append a shared position.
/// @details Profile dimensions are in millimetres.
/// @param form Destination topology.
/// @param point Position in millimetres.
/// @param ease Radial separation from the skin in millimetres.
/// @return New point index.
std::size_t insert(Form& form, Point point, float ease = 0)
{
    form.points.push_back(point * metre);
    form.ease.push_back(ease * metre);
    return form.points.size() - 1;
}

/// @brief Sweep two equal contours.
/// @details Skip the two sectors at the thumb root when specified.
/// @param form Output topology.
/// @param rings Start and end contours.
/// @param colour Albedo of this band.
/// @param opening Reserve the thumb socket.
void bridge(Form& form, const std::array<Ring, 2>& rings, Point colour, bool opening = false)
{
    const Ring& start = rings.front();
    const Ring& end   = rings.back();
    for (std::size_t i = 0; i < start.size(); ++i) {
        const std::size_t next = (i + 1) % start.size();
        if (opening && ((i == 0) || (next == 0))) {
            continue;
        }
        form.indices.insert(
            form.indices.end(), { start.at(i), start.at(next), end.at(next), start.at(i), end.at(next), end.at(i) });
        constexpr std::size_t corners = 6;
        form.colours.insert(form.colours.end(), corners, colour);
    }
}

/// @brief Close a rounded end.
/// @details Orient the fan outwards.
/// @param form Output topology.
/// @param ring Last contour.
/// @param tip Pole position in millimetres.
/// @param start True at the shoulder.
/// @param colour Albedo at the pole.
void closeEnd(Form& form, const Ring& ring, Point tip, bool start, Point colour)
{
    constexpr std::size_t triangle = 3;
    const std::size_t pole         = insert(form, tip);
    for (std::size_t i = 0; i < ring.size(); ++i) {
        const std::size_t next = (i + 1) % ring.size();
        form.indices.insert(form.indices.end(), { pole, ring.at(start ? next : i), ring.at(start ? i : next) });
        form.colours.insert(form.colours.end(), triangle, colour);
    }
}

/// @brief Define an asymmetric section perpendicular to the arm.
/// @details The offset moves the centre towards the flexor side. All sizes use millimetres.
struct Section final {
    float x; ///< Axial position.
    float height; ///< Vertical radius.
    float depth; ///< Transverse radius.
    float offset; ///< Vertical shift from the bone.
};

/// Scaffolding around the bone shafts. The posed muscle envelope supplies the surface relief.
constexpr std::array profile { Section { .x = -354, .height = 10, .depth = 10, .offset = 4 },
    Section { .x = -350, .height = 22, .depth = 21, .offset = 4 },
    Section { .x = -342, .height = 34, .depth = 33, .offset = 4 },
    Section { .x = -332, .height = 44, .depth = 42, .offset = 4 },
    Section { .x = -316, .height = 52, .depth = 51, .offset = 5 },
    Section { .x = -300, .height = 56, .depth = 54, .offset = 6 },
    Section { .x = -280, .height = 57, .depth = 55, .offset = 6 },
    Section { .x = -260, .height = 55, .depth = 53, .offset = 4 },
    Section { .x = -240, .height = 51, .depth = 50, .offset = 2 },
    Section { .x = -220, .height = 49, .depth = 47, .offset = 1 },
    Section { .x = -200, .height = 50, .depth = 46, .offset = 1 },
    Section { .x = -180, .height = 52, .depth = 45, .offset = 2 },
    Section { .x = -160, .height = 53, .depth = 44, .offset = 3 },
    Section { .x = -140, .height = 52, .depth = 42, .offset = 4 },
    Section { .x = -120, .height = 49, .depth = 40, .offset = 4 },
    Section { .x = -100, .height = 45, .depth = 38, .offset = 3 },
    Section { .x = -80, .height = 41, .depth = 36, .offset = 2 },
    Section { .x = -60, .height = 38, .depth = 36, .offset = 0 },
    Section { .x = -45, .height = 36, .depth = 37, .offset = -1 },
    Section { .x = -30, .height = 35, .depth = 38, .offset = -2 },
    Section { .x = -20, .height = 34, .depth = 39, .offset = -3 },
    Section { .x = -10, .height = 34, .depth = 39, .offset = -4 },
    Section { .x = 0, .height = 35, .depth = 39, .offset = -4 },
    Section { .x = 10, .height = 35, .depth = 38, .offset = -3 },
    Section { .x = 20, .height = 36, .depth = 38, .offset = -2 },
    Section { .x = 30, .height = 37, .depth = 38, .offset = -1 },
    Section { .x = 45, .height = 38, .depth = 38, .offset = 0 },
    Section { .x = 60, .height = 38, .depth = 38, .offset = 0 },
    Section { .x = 80, .height = 38, .depth = 38, .offset = 0 },
    Section { .x = 100, .height = 38, .depth = 38, .offset = 0 },
    Section { .x = 120, .height = 37, .depth = 37, .offset = -1 },
    Section { .x = 140, .height = 36, .depth = 36, .offset = -2 },
    Section { .x = 160, .height = 35, .depth = 34, .offset = -3 },
    Section { .x = 180, .height = 34, .depth = 32, .offset = -3 },
    Section { .x = 200, .height = 32, .depth = 30, .offset = -3 },
    Section { .x = 220, .height = 30, .depth = 27, .offset = -3 },
    Section { .x = 240, .height = 29, .depth = 25, .offset = -2 },
    Section { .x = 254, .height = 28, .depth = 22, .offset = -1 },
    Section { .x = 266, .height = 28, .depth = 21, .offset = 0 },
    Section { .x = 273, .height = 30, .depth = 20, .offset = 0 } };

/// @brief Sample the same anatomical landmarks for both surfaces.
/// @details The elbow has a bony tip and the forearm has a radial ridge.
/// @param section Local profile.
/// @param angle Azimuth in radians.
/// @param ease Additional garment radius in millimetres.
/// @return Position in millimetres.
Point contour(Section section, float angle, float ease)
{
    return { section.x, section.offset + ((section.height + ease) * std::cos(angle)),
        (section.depth + ease) * std::sin(angle) };
}

/// @brief Sample one arm ring.
/// @details The first point lies on the inner bend.
/// @param form Destination topology.
/// @param section Local profile.
/// @return Ordered ring.
Ring armRing(Form& form, Section section)
{
    Ring ring;
    for (std::size_t i = 0; i < sides; ++i) {
        ring.push_back(insert(form, contour(section, turn * static_cast<float>(i) / sides, 0)));
    }
    return ring;
}

/// @brief Define a cross section of a digit.
/// @details The centre line and transverse radius use millimetres.
struct JointRing final {
    Point centre; ///< Section midpoint.
    float radius; ///< Section radius.
};

/// @brief Sweep a thumb or finger segment.
/// @details Use two transverse directions to follow the curve of the digit.
/// @param form Destination.
/// @param joint Local section.
/// @param axes Transverse directions.
/// @return Eight ordered shared positions.
Ring knuckle(Form& form, JointRing joint, const std::array<Point, 2>& axes)
{
    Ring ring;
    for (std::size_t i = 0; i < digitSides; ++i) {
        const float angle = turn * static_cast<float>(i) / digitSides;
        ring.push_back(insert(
            form, joint.centre + joint.radius * (std::cos(angle) * axes.front() + std::sin(angle) * axes.back())));
    }
    return ring;
}

/// @brief Grow the thumb from its open socket.
/// @details Sweep from the palm plane into opposition.
/// @param form Destination.
/// @param palm Three contours around the socket.
void thumb(Form& form, const std::array<Ring, socketSize>& palm)
{
    const Ring& low    = palm.front();
    const Ring& middle = palm.at(1);
    const Ring& high   = palm.back();
    Ring last { middle.back(), low.back(), low.front(), low.at(1), middle.at(1), high.at(1), high.front(),
        high.back() };
    constexpr std::array sections { JointRing { .centre = { 306, 45, -4 }, .radius = 14 },
        JointRing { .centre = { 311, 52, -7 }, .radius = 12.6F },
        JointRing { .centre = { 318, 59, -10 }, .radius = 11.6F },
        JointRing { .centre = { 325, 65, -13 }, .radius = 11.4F },
        JointRing { .centre = { 333, 71, -16 }, .radius = 10 },
        JointRing { .centre = { 340, 75, -19 }, .radius = 10.1F },
        JointRing { .centre = { 350, 80, -22 }, .radius = 9 }, JointRing { .centre = { 355, 82, -23 }, .radius = 7 },
        JointRing { .centre = { 358, 83, -24 }, .radius = 4 } };
    constexpr Point tip(360, 84, -24);
    for (const JointRing& section : sections) {
        const Point axis
            = glm::normalize(Point(-1, glm::smoothstep(40.F, 80.F, glm::dot(section.centre, vertical)), 0));
        const Ring next = knuckle(form, section, { -hinge, axis });
        bridge(form, { last, next }, skin);
        last = next;
    }
    closeEnd(form, last, tip, false, flush);
}

/// @brief Flatten the metacarpal section towards the knuckles.
/// @details Keep the front and back webs aligned at the finger roots.
/// @param form Destination.
/// @param section Palm half widths.
/// @param blend Fraction of the flattened section.
/// @return Shared boundary points.
Ring palmRing(Form& form, Section section, float blend)
{
    constexpr float pitch    = 10;
    constexpr float edge     = 40;
    constexpr float webDepth = 8;
    Ring ring;
    for (std::size_t i = 0; i < sides; ++i) {
        const std::size_t column = i <= across ? i : sides - i;
        const float height       = glm::clamp((5.F - static_cast<float>(column)) * pitch, -edge, edge);
        const float face         = i < across ? webDepth : -webDepth;
        const float depth        = ((i == 0) || (i == across)) ? 0 : face;
        const Point rounded      = contour(section, turn * static_cast<float>(i) / sides, 0);
        ring.push_back(insert(form, glm::mix(rounded, Point(section.x, height, depth), blend)));
    }
    return ring;
}

/// @brief Define the four finger lengths and spread.
/// @details Length includes the tip. Spread is the transverse offset in millimetres.
struct Digit final {
    float length; ///< Length from web to tip.
    float spread; ///< Lateral offset at the tip.
    float radius; ///< Radius at the first joint.
};

/// @brief Continue the shared finger web into one relaxed digit.
/// @details Taper through two knuckles and curve the tip towards the palm.
/// @param form Destination.
/// @param base Common root.
/// @param digit Length and spread.
/// @param lateral Finger centre at the web in millimetres.
void finger(Form& form, const Ring& base, Digit digit, float lateral)
{
    constexpr Point web(349, 0, 0);
    constexpr float curl = 24;
    constexpr std::array stations { .09F, .2F, .35F, .44F, .53F, .67F, .73F, .82F, .92F, .97F };
    constexpr std::array radii { 1.F, .98F, .93F, .98F, .90F, .83F, .86F, .78F, .69F, .48F };
    const auto centre = [&](float fraction) {
        return web + Point(digit.length * fraction, lateral + (digit.spread * fraction), -curl * fraction * fraction);
    };
    Ring last = base;
    for (std::size_t i = 0; i < stations.size(); ++i) {
        const float fraction = stations.at(i);
        const Point axis     = glm::normalize(Point(2 * curl * fraction / digit.length, 0, 1));
        const Ring next
            = knuckle(form, { .centre = centre(fraction), .radius = digit.radius * radii.at(i) }, { vertical, axis });
        bridge(form, { last, next }, glm::mix(skin, flush, fraction * fraction));
        last = next;
    }
    closeEnd(form, last, centre(1), false, flush);
}

/// @brief Divide the palm end into four connected loops.
/// @details Adjacent digits share the two edges on either side of each web.
/// @param form Destination.
/// @param root Final palm rim.
void fingers(Form& form, const Ring& root)
{
    constexpr std::array digits { Digit { .length = 83, .spread = 12, .radius = 9.6F },
        Digit { .length = 91, .spread = 3, .radius = 9.7F }, Digit { .length = 84, .spread = -6, .radius = 9.1F },
        Digit { .length = 66, .spread = -15, .radius = 8.2F } };
    constexpr std::array<float, 5> dividers { 40, 20, 0, -20, -40 };
    constexpr float end  = 349;
    constexpr float half = 10;
    std::size_t start    = root.front();
    for (std::size_t i = 0; i < digits.size(); ++i) {
        const std::size_t j    = 1 + (2 * i);
        const std::size_t back = sides - j;
        const std::size_t next
            = i + 1 == digits.size() ? root.at(across) : insert(form, { end, dividers.at(i + 1), 0 });
        finger(form,
            { start, root.at(j), root.at(j + 1), root.at(j + 2), next, root.at(back - 2), root.at(back - 1),
                root.at(back) },
            digits.at(i), dividers.at(i) - half);
        start = next;
    }
}
}

Form anatomy()
{
    Form form;
    Ring last = armRing(form, profile.front());
    constexpr Point pole(-355, 4, 0);
    closeEnd(form, last, pole, true, skin);
    for (std::size_t i = 1; i < profile.size(); ++i) {
        const Ring next = armRing(form, profile.at(i));
        bridge(form, { last, next }, skin);
        last = next;
    }
    constexpr std::array palm { Section { .x = 282, .height = 34, .depth = 20, .offset = 1 },
        Section { .x = 303, .height = 40, .depth = 21, .offset = 2 },
        Section { .x = 325, .height = 42, .depth = 17, .offset = 1 },
        Section { .x = 339, .height = 42, .depth = 14, .offset = 0 },
        Section { .x = 349, .height = 40, .depth = 10, .offset = 0 } };
    constexpr std::array flat { 0.F, 0.F, .10F, .42F, 1.F };
    std::array<Ring, socketSize> socket;
    for (std::size_t i = 0; i < palm.size(); ++i) {
        const Ring next = palmRing(form, palm.at(i), flat.at(i));
        bridge(form, { last, next }, skin, (i == 1) || (i == 2));
        if (i < socket.size()) {
            socket.at(i) = next;
        }
        last = next;
    }
    thumb(form, socket);
    fingers(form, last);
    return form;
}
namespace {
constexpr Point cloth { .055F, .315F, .395F }; ///< Main fabric colour.
constexpr Point binding { .032F, .194F, .266F }; ///< Colour inside the hems.
constexpr Point thread { .39F, .92F, .81F }; ///< Accent thread colour.
constexpr int startHem = -300; ///< First hem position in millimetres.
constexpr int endHem   = -120; ///< Second hem position in millimetres.

/// @brief Interpolate a garment section on the upper arm.
/// @details The two hems coincide with measured profile stations.
/// @param form Output topology.
/// @param x Axial position in millimetres.
/// @param ease Radial allowance in millimetres.
/// @return Thread loop that follows the deltoid and biceps.
Ring clothRing(Form& form, float x, float ease)
{
    constexpr std::size_t segments = 60;
    constexpr float frequency      = .13F;
    constexpr float amplitude      = 1.15F;
    constexpr float folds          = 6;
    std::size_t index              = 1;
    while (profile.at(index).x < x) {
        ++index;
    }
    const Section left  = profile.at(index - 1);
    const Section right = profile.at(index);
    const float weight  = (x - left.x) / (right.x - left.x);
    Ring ring;
    for (std::size_t i = 0; i < segments; ++i) {
        const float angle  = turn * static_cast<float>(i) / segments;
        const float wave   = amplitude * std::sin((folds * angle) + (frequency * x));
        const float radius = ease + wave;
        ring.push_back(
            insert(form, glm::mix(contour(left, angle, radius), contour(right, angle, radius), weight), radius));
    }
    return ring;
}

/// @brief Select ribbing and woven stripes.
/// @details Use the distance from the nearer opening.
/// @param edge Distance from the cuff in millimetres.
/// @return Textile albedo.
Point stripe(int edge)
{
    constexpr int seam   = 4;
    constexpr int border = 16;
    constexpr int accent = 22;
    if ((edge <= seam) || (edge == border)) {
        return binding;
    }
    return (edge == accent) || ((edge > seam) && (edge <= seam * 2)) ? thread : cloth;
}
}

Form garment()
{
    constexpr int step        = 2;
    constexpr float allowance = 5;
    constexpr float thickness = 2;
    constexpr int border      = 16;
    constexpr float rib       = 1.5F;
    Form form;
    const Ring first = clothRing(form, startHem, allowance);
    Ring last        = first;
    for (int axial = startHem; axial <= endHem; axial += step) {
        const int edge  = std::min(axial - startHem, endHem - axial);
        const Ring next = clothRing(form, static_cast<float>(axial), allowance + thickness + (edge < border ? rib : 0));
        bridge(form, { last, next }, stripe(edge));
        last = next;
    }
    constexpr int station = 20;
    for (int axial = endHem; axial > startHem; axial -= station) {
        const Ring next = clothRing(form, static_cast<float>(axial), allowance);
        bridge(form, { last, next }, binding);
        last = next;
    }
    bridge(form, { last, first }, binding);
    return form;
}
}
