#include <algorithm>
#include <array>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <orion/Muscle.h>
#include <orion/Tissue.h>
#include <orion/World.h>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
constexpr glm::vec3 across { 0, 1, 0 }; ///< Axis of compression.
constexpr glm::vec3 depth { 0, 0, 1 }; ///< Free transverse axis.
constexpr float small  = .00001F; ///< Absolute tolerance in metres.
constexpr float width  = .01F; ///< Section radius in metres.
constexpr float offset = .016F; ///< Unloaded separation in metres.
/// @brief Construct parallel fibres away from the model origin.
/// @details Equal axes make the undeformed contact depth independent of angle.
/// @param height Position above the reference axis in metres.
/// @return Three samples of one straight fibre.
Tissue fibre(float height)
{
    Tissue body;
    constexpr float base   = .37F;
    constexpr float length = .09F;
    for (const float x : { -length, 0.F, length }) {
        body.sections.push_back(
            { .centre = { x, height + base, base }, .first = width * across, .second = width * depth });
    }
    return body;
}

/// @brief Make two spans with a crossing between their fixed ends.
/// @details Each section plane is perpendicular to its own axis.
/// @return Perpendicular cylinders with their axes in the same plane.
std::array<Tissue, 2> crossing()
{
    Tissue first = fibre(0);
    first.sections.erase(first.sections.begin() + 1);
    Tissue second = first;
    for (MuscleSection& section : second.sections) {
        constexpr glm::vec3 axis(1, 0, 0);
        section.centre += glm::dot(section.centre, axis) * (across - axis);
        section.first = { width, 0, 0 };
    }
    return { first, second };
}

/// @brief Make a fibre with a small radius along the vertical axis.
/// @details The other radius still overlaps the neighbouring sphere bounds.
/// @return Thin fibre in the second position.
Tissue thinFibre()
{
    Tissue body          = fibre(offset);
    constexpr float thin = .25F;
    for (MuscleSection& section : body.sections) {
        section.first *= thin;
    }
    return body;
}

}

/// @brief Detect a crossing between distant stations.
/// @details The axes meet at their midpoints. All endpoint pairs have clearance.
TEST(TissueContacts, Spans)
{
    const std::vector<TissueContact> hits = tissueContacts(crossing());
    ASSERT_EQ(hits.size(), 1U);
    EXPECT_NEAR(hits.front().depth, 2 * width, small);
    EXPECT_NEAR(glm::length(hits.front().normal), 1, small);
}

/// @brief Reject a crossing when no centre can move.
/// @details A change of radius cannot undo intersecting fixed axes.
TEST(SoftTissue, Locked)
{
    EXPECT_THROW(settleTissues(crossing()), std::domain_error);
}

/// @brief Detect containment and distinguish thin sections.
/// @details The enclosing spheres overlap in the clear case.
TEST(TissueContacts, Orientation)
{
    Tissue one = fibre(0);
    Tissue two = fibre(offset);
    EXPECT_GT(tissueContacts(std::array { one, two }).size(), 0U);
    EXPECT_EQ(tissueContacts(std::array { one, thinFibre() }).size(), 0U);
    EXPECT_GT(tissueContacts(std::array { one, fibre(0) }).size(), 0U);
}

/// @brief Prevent invalid material or geometry from entering the solver.
/// @details Reject bad moduli, non-finite axes and collapsed spans.
TEST(TissueContacts, Invalid)
{
    std::array bodies { fibre(0) };
    bodies.front().modulus = 0;
    EXPECT_THROW(settleTissues(bodies), std::invalid_argument);
    bodies.front()                        = fibre(0);
    bodies.front().sections.front().first = glm::vec3(std::numeric_limits<float>::infinity());
    EXPECT_THROW(tissueContacts(bodies), std::invalid_argument);
    bodies.front() = fibre(0);
    bodies.front().sections.resize(1);
    EXPECT_THROW(tissueContacts(bodies), std::invalid_argument);
    bodies.front()                  = fibre(0);
    bodies.front().sections.front() = bodies.front().sections.at(1);
    EXPECT_THROW(settleTissues(bodies), std::invalid_argument);
}

/// @brief Couple transverse pressure to material stiffness.
/// @details The softer body compresses further under the same end load. Both anchors stay fixed.
TEST(SoftTissue, Pressure)
{
    std::array bodies { fibre(0), fibre(offset) };
    bodies.back().modulus *= 2;
    const TissueSolution frame = settleTissues(bodies);
    EXPECT_TRUE(tissueContacts(frame.bodies).empty());
    const MuscleSection& first  = frame.bodies.front().sections.front();
    const MuscleSection& second = frame.bodies.back().sections.front();
    EXPECT_EQ(first.centre, bodies.front().sections.front().centre);
    EXPECT_EQ(second.centre, bodies.back().sections.front().centre);
    EXPECT_LT(glm::length(first.first), glm::length(second.first));
    EXPECT_NEAR(glm::length(first.second), width, small);
    constexpr float tolerance = 1;
    const float stress        = bodies.front().modulus * (1 - (glm::length(first.first) / width));
    EXPECT_GT(stress, 0);
    EXPECT_NEAR(frame.pressure.front().front(), stress, tolerance);
    EXPECT_NEAR(frame.pressure.back().front(), stress, tolerance);
    EXPECT_GE(frame.peak, frame.pressure.front().front());
}

/// @brief Release the load without moving a distant control.
/// @details The result has no history. Check input ownership and the interior response.
TEST(SoftTissue, Recovery)
{
    constexpr float remote = .25F;
    std::array bodies { fibre(0), fibre(offset), fibre(remote) };
    const TissueSolution frame = settleTissues(bodies);
    EXPECT_NE(frame.bodies.front().sections.at(1).centre, bodies.front().sections.at(1).centre);
    EXPECT_EQ(frame.bodies.back().sections.at(1).centre, bodies.back().sections.at(1).centre);
    EXPECT_EQ(frame.bodies.back().sections.at(1).first, width * across);
    EXPECT_EQ(frame.pressure.back().at(1), 0);
    EXPECT_GT(frame.peak, 0);
    bodies.at(1)                  = fibre(-remote);
    const TissueSolution released = settleTissues(bodies);
    EXPECT_EQ(released.peak, 0);
    EXPECT_EQ(released.bodies.front().sections.front().first, width * across);
    EXPECT_TRUE(tissueContacts(released.bodies).empty());
}

namespace {
constexpr glm::vec3 centre { .57F, -.82F, .34F }; ///< Joint centre in a translated frame in metres.
constexpr float reach = .025F; ///< Tissue radius in metres.
constexpr glm::vec3 firstLink { 0, 1, 1 }; ///< Positive side of the test hinge.
constexpr glm::vec3 secondLink { 0, -1, 1 }; ///< Negative side of the test hinge.

/// @brief Check the intermediate position under half the load.
/// @details The point must move halfway towards the final contact patch.
/// @param point Skin position without contact.
/// @param result Skin position after full contact.
void checkPartial(glm::vec3 point, glm::vec3 result)
{
    constexpr float half = .5F;
    const TissueFold partial(centre, firstLink, secondLink, reach, half);
    EXPECT_LT(glm::length(partial.deform(point) - half * (point + result)), small);
}

/// @brief Bring one face into contact without a change of side.
/// @details Compare the change at half load with the full compression.
/// @param side Sign of the initial offset from the bisector.
void checkSide(float side)
{
    const TissueFold full(centre, firstLink, secondLink, reach, 1);
    const glm::vec3 origin    = centre + reach * depth;
    constexpr float clearance = .00015F;
    const glm::vec3 point     = origin + side * width * across;
    const glm::vec3 result    = full.deform(point);
    const float distance      = side * glm::dot(result - origin, across);
    EXPECT_GT(distance, 0);
    EXPECT_LT(distance, clearance);
    checkPartial(point, result);
    EXPECT_LT(glm::length(result - origin), clearance);
}
}

/// @brief Bring both faces into contact without a change of side.
/// @details Place the joint away from the origin with the hinge in the first coordinate direction.
TEST(TissueFolds, Compression)
{
    checkSide(-1);
    checkSide(1);
}

/// @brief Preserve the outer side, distant tissue and an open joint.
/// @details A straight pair and zero compression must leave the skin unchanged.
TEST(TissueFolds, Release)
{
    const glm::vec3 point = centre + reach * depth + width * across;
    const TissueFold full(centre, firstLink, secondLink, reach, 1);
    const TissueFold open(centre, firstLink, -firstLink, reach, 1);
    const TissueFold released(centre, firstLink, secondLink, reach, 0);
    const glm::vec3 outer   = point - 2 * reach * depth;
    const glm::vec3 remote  = point + depth;
    const glm::vec3 distant = point + 4 * reach * firstLink;
    EXPECT_EQ(full.deform(outer), outer);
    EXPECT_EQ(full.deform(remote), remote);
    EXPECT_EQ(full.deform(distant), distant);
    EXPECT_EQ(open.deform(point), point);
    EXPECT_EQ(released.deform(point), point);
}

/// @brief Reject invalid hinge geometry and load.
/// @details A non-finite point must fail even when the fold is inactive.
TEST(TissueFolds, Invalid)
{
    EXPECT_THROW(TissueFold(centre, firstLink, firstLink, reach, 1), std::invalid_argument);
    EXPECT_THROW(TissueFold(centre, firstLink, glm::vec3(0), reach, 1), std::invalid_argument);
    EXPECT_THROW(TissueFold(centre, firstLink, secondLink, 0, 1), std::invalid_argument);
    EXPECT_THROW(TissueFold(centre, firstLink, secondLink, reach, -1), std::invalid_argument);
    const TissueFold open(centre, firstLink, -firstLink, reach, 0);
    EXPECT_THROW(open.deform(glm::vec3(std::numeric_limits<float>::infinity())), std::invalid_argument);
}

namespace {
/// @brief Supply a reference material with exact binary coefficients.
/// @details Use the same elastic response for both axes of the test grid.
constexpr SkinMaterial material { .thickness = .25F, .compression = 128, .shear = 64, .friction = .5F };

constexpr float pitch       = .25F; ///< Distance between test rays in metres.
constexpr float halfGap     = .0625F; ///< Surface distance from the interface in metres.
constexpr float load        = 16; ///< Pressure at the reference gap in pascals.
constexpr float elastic     = material.shear * halfGap; ///< Static stress in pascals.
constexpr float limitStress = material.friction * load; ///< Coulomb bound in pascals.

/// @brief Place the sheets in a translated frame.
/// @details The grid normal points along the positive first model axis.
constexpr SkinPlane plane { .centre = { 4, -2, 8 }, .along = across, .lateral = depth };
constexpr glm::vec3 outward { 1, 0, 0 }; ///< Normal to the two test sheets.

/// @brief Make a pair of oppositely wound sheets.
/// @details Each sheet has two triangles with a shared diagonal through two grid points.
/// @param frame Local contact frame.
/// @param shift Material travel of the positive sheet in metres.
/// @param gap Half the gap in metres.
/// @return One mesh with stable triangle order.
Mesh sheets(const SkinPlane& frame, glm::vec2 shift, float gap = halfGap)
{
    auto result            = std::make_shared<std::vector<Vertex>>();
    const glm::vec3 normal = glm::cross(frame.along, frame.lateral);
    for (const float sign : { -1.F, 1.F }) {
        const glm::vec2 translation = sign > 0 ? shift : glm::vec2(0);
        const glm::vec3 origin      = frame.centre + (gap * sign * normal)
            + (glm::dot(translation, glm::vec2(1, 0)) * frame.along)
            + (glm::dot(translation, glm::vec2(0, 1)) * frame.lateral);
        const glm::vec3 x = frame.along;
        const glm::vec3 y = -sign * frame.lateral;
        for (const glm::vec3 point :
            { origin - x - y, origin + x - y, origin + x + y, origin + x + y, origin - x + y, origin - x - y }) {
            result->push_back({ .position = point, .normal = -sign * normal });
        }
    }
    return result;
}

/// @brief Check elastic response along a single axis.
/// @details Use a uniform pressure for a direct comparison of force and traction.
/// @param contact Current contact patch.
/// @param expected Expected shear stress in pascals.
/// @param sliding Expected slip state.
void checkShear(const SkinContact& contact, float expected, bool sliding)
{
    ASSERT_EQ(contact.cells().size(), 4U);
    const auto match = [expected, sliding](const SkinStress& cell) {
        return (cell.traction == glm::vec2(expected, 0)) && (cell.sliding == sliding);
    };
    EXPECT_TRUE(std::ranges::all_of(contact.cells(), match));
}
}

/// @brief Integrate each area element once.
/// @details Increase the load on approach and lose all contact across a wider gap.
TEST(SkinPressure, AreaAndCompression)
{
    SkinContact contact(material, 2, pitch);
    contact.step(sheets(plane, { }), plane);
    const SkinReaction first = contact.reaction();
    EXPECT_FLOAT_EQ(first.peak, load);
    EXPECT_FLOAT_EQ(first.area, 4 * pitch * pitch);
    EXPECT_EQ(first.force, first.area * load * outward);
    contact.step(sheets(plane, { }, halfGap / 2), plane);
    EXPECT_FLOAT_EQ(contact.reaction().peak, load + (load / 2));
    contact.step(sheets(plane, { }, pitch), plane);
    EXPECT_EQ(contact.reaction().area, 0);
    EXPECT_EQ(contact.reaction().force, glm::vec3(0));
}

/// @brief Require two distinct facing sheets.
/// @details A lone surface cannot generate a reaction.
TEST(SkinPressure, MissingPartner)
{
    auto lone = std::make_shared<std::vector<Vertex>>(*sheets(plane, { }));
    lone->resize(lone->size() / 2);
    SkinContact contact(material, 2, pitch);
    contact.step(lone, plane);
    EXPECT_EQ(contact.reaction().area, 0);
}

/// @brief Reject invalid physical data and sampling rules.
/// @details A zero friction coefficient remains valid.
TEST(SkinPressure, InvalidData)
{
    SkinMaterial invalid = material;
    invalid.friction     = -1;
    EXPECT_THROW(SkinContact(invalid, 2, pitch), std::invalid_argument);
    invalid.friction = 0;
    invalid.shear    = std::numeric_limits<float>::infinity();
    EXPECT_THROW(SkinContact(invalid, 2, pitch), std::invalid_argument);
    EXPECT_THROW(SkinContact(material, 0, pitch), std::invalid_argument);
    EXPECT_THROW(SkinContact(material, 2, 0), std::invalid_argument);
}

/// @brief Preserve the last accepted state on failure.
/// @details Reject invalid frames, incomplete triangles and non-finite positions.
TEST(SkinPressure, InvalidStep)
{
    SkinContact contact(material, 2, pitch);
    const Mesh mesh = sheets(plane, { });
    contact.step(mesh, plane);
    SkinPlane invalid = plane;
    invalid.along     = plane.lateral;
    EXPECT_THROW(contact.step(mesh, invalid), std::invalid_argument);
    auto bad              = std::make_shared<std::vector<Vertex>>(*mesh);
    bad->front().position = glm::vec3(std::numeric_limits<float>::quiet_NaN());
    EXPECT_THROW(contact.step(bad, plane), std::invalid_argument);
    bad->pop_back();
    EXPECT_THROW(contact.step(bad, plane), std::invalid_argument);
    EXPECT_EQ(contact.reaction().peak, load);
}

/// @brief Check elastic memory, gross sliding and reversal.
/// @details A stationary contact retains shear. A full release removes it.
TEST(SkinFriction, StickSlideAndRelease)
{
    SkinContact contact(material, 2, pitch);
    const auto travel = [&](float x) { contact.step(sheets(plane, { x, 0 }), plane); };
    travel(0);
    travel(halfGap);
    checkShear(contact, -elastic, false);
    travel(halfGap);
    checkShear(contact, -elastic, false);
    travel(pitch);
    checkShear(contact, -limitStress, true);
    travel(-pitch);
    checkShear(contact, limitStress, true);
    contact.step(sheets(plane, { }, pitch), plane);
    travel(-pitch);
    checkShear(contact, 0, false);
}

/// @brief Limit the magnitude across both tangent axes.
/// @details Reproject the stored stress as the load falls without further travel.
TEST(SkinFriction, CircularLimit)
{
    SkinContact contact(material, 2, pitch);
    contact.step(sheets(plane, { }), plane);
    const glm::vec2 travel(pitch, pitch);
    contact.step(sheets(plane, travel), plane);
    const glm::vec2 stress = contact.cells().front().traction;
    EXPECT_LT(glm::dot(stress, travel), 0);
    EXPECT_FLOAT_EQ(glm::dot(stress, glm::vec2(1, 0)), glm::dot(stress, glm::vec2(0, 1)));
    EXPECT_FLOAT_EQ(glm::length(stress), load * material.friction);
    constexpr float reducedGap = halfGap * 1.5F;
    contact.step(sheets(plane, travel, reducedGap), plane);
    EXPECT_FLOAT_EQ(glm::length(contact.cells().front().traction), load * material.friction / 2);
}

/// @brief Transport friction in the moving tangent frame.
/// @details A rigid change of frame carries the reaction without additional slip.
TEST(SkinFriction, MotionOfBothSheets)
{
    SkinContact contact(material, 2, pitch);
    contact.step(sheets(plane, { }), plane);
    const glm::vec2 translation(halfGap, 0);
    contact.step(sheets(plane, translation), plane);
    constexpr SkinPlane moved { .centre = { -4, 5, 2 }, .along = depth, .lateral = outward };
    contact.step(sheets(moved, translation), moved);
    checkShear(contact, -elastic, false);
    EXPECT_EQ(contact.reaction().force, contact.reaction().area * (load * across - elastic * depth));
}

/// @brief Permit frictionless contact.
/// @details Retain normal support when both sheets slide freely.
TEST(SkinFriction, FreeSlip)
{
    SkinMaterial smooth = material;
    smooth.friction     = 0;
    SkinContact contact(smooth, 2, pitch);
    contact.step(sheets(plane, { }), plane);
    contact.step(sheets(plane, { pitch, 0 }), plane);
    EXPECT_EQ(contact.reaction().force, contact.reaction().area * load * outward);
    EXPECT_GT(contact.reaction().peak, 0);
}

/// @brief Reject two faces joined along a fold.
/// @details The same edge bounds both triangles. They are neighbours on one skin.
TEST(SkinPressure, SharedCrease)
{
    const glm::vec3 base  = plane.centre - plane.along;
    const glm::vec3 tip   = plane.centre + plane.along;
    const glm::vec3 left  = base - plane.lateral;
    const glm::vec3 right = base + plane.lateral;
    auto crease           = std::make_shared<std::vector<Vertex>>();
    for (const glm::vec3 point : { left, tip - halfGap * outward, right, right, tip + halfGap * outward, left }) {
        crease->push_back({ .position = point, .normal = plane.along });
    }
    SkinContact contact(material, 2, pitch);
    contact.step(crease, plane);
    EXPECT_EQ(contact.reaction().area, 0);
}

/// @brief Integrate friction about a displaced axis.
/// @details Symmetric stresses cancel at the centre. The lever arm produces a moment at the second pivot.
TEST(SkinFriction, Moment)
{
    SkinContact contact(material, 2, pitch);
    contact.step(sheets(plane, { }), plane);
    contact.step(sheets(plane, { halfGap, 0 }), plane);
    EXPECT_EQ(contact.frictionMoment(plane.centre), glm::vec3(0));
    EXPECT_EQ(contact.frictionMoment(plane.centre - outward), -elastic * contact.reaction().area * depth);
    EXPECT_THROW(contact.frictionMoment(glm::vec3(std::numeric_limits<float>::infinity())), std::invalid_argument);
}
}
