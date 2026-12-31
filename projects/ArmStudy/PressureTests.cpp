#include "Anatomy.h"
#include "Forearm.h"
#include "Panel.h"
#include "Study.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <orion/Collision.h>
#include <orion/Project.h>
#include <orion/Simulation.h>
#include <orion/Tissue.h>
#include <orion/World.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ArmStudy {
namespace {
/// @brief Separate the closed surfaces in the submitted triangle list.
/// @details Each muscle has the same number of rings and cap faces.
/// @param geometry Display mesh.
/// @return One intersection query per muscle.
std::vector<orion::CollisionSurface> surfaces(const orion::Mesh& geometry)
{
    std::vector<orion::CollisionSurface> result;
    const auto count = static_cast<Corners::difference_type>(geometry->size() / muscleCount);
    for (Corners::const_iterator first = geometry->begin(); first != geometry->end(); first += count) {
        result.emplace_back(std::make_shared<Corners>(first, first + count));
    }
    return result;
}

/// @brief Count all crossing pairs independently of the solver.
/// @details The collision query tests the submitted triangle positions.
/// @param shapes One triangle set per muscle.
/// @return Number of pairs that intersect.
std::size_t intersections(const std::vector<orion::CollisionSurface>& shapes)
{
    std::size_t count = 0;
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            if (shapes.at(i).crosses(shapes.at(j))) {
                ++count;
            }
        }
    }
    return count;
}

/// @brief Check one pose for interference.
/// @details The mesh must contain one closed surface per body.
/// @param frame Solved arm at the requested angle.
void checkSurfaces(const Sample& frame)
{
    const orion::Mesh geometry = muscleMesh(frame.tissueState, false);
    ASSERT_GT(geometry->size(), 0U);
    ASSERT_EQ(geometry->size() % muscleCount, 0U);
    const std::vector<orion::CollisionSurface> shapes = surfaces(geometry);
    EXPECT_EQ(intersections(shapes), 0U) << frame.bend;
}

}

/// @brief Check each pair of displayed muscle surfaces.
/// @details This test uses the rendered triangles independently of the contact solver.
TEST(Standalone, ArmStudyInternalContact)
{
    const Arm arm;
    constexpr float middle = 70;
    for (const Pose pose : { Pose { .bend = 0, .twist = 0 }, Pose { .bend = middle, .twist = -maxTwist },
             Pose { .bend = maxBend, .twist = maxTwist }, Pose { } }) {
        checkSurfaces(arm.sample(pose));
    }
}

namespace {
/// @brief Find the largest shift of a section centre during a small turn.
/// @details Measure every station on each muscle in model space.
/// @param first Before the turn.
/// @param second After the turn.
/// @return Maximum translation in metres.
float change(const orion::TissueSolution& first, const orion::TissueSolution& second)
{
    float worst = 0;
    for (std::size_t i = 0; i < first.bodies.size(); ++i) {
        const orion::Tissue& body = first.bodies.at(i);
        for (std::size_t j = 0; j < body.sections.size(); ++j) {
            worst
                = std::max(worst, glm::distance(body.sections.at(j).centre, second.bodies.at(i).sections.at(j).centre));
        }
    }
    return worst;
}
}

/// @brief Prevent sudden changes of side under rotation.
/// @details A one degree turn must move every centre by less than three millimetres.
TEST(Standalone, ArmStudyPressureMotion)
{
    const Arm arm;
    orion::Skeleton pose = arm.bind;
    const Point axis     = glm::normalize(ulnarHead - radialHead);
    orion::TissueSolution previous;
    float largest = 0;
    for (int angle = -static_cast<int>(maxTwist); angle <= static_cast<int>(maxTwist); ++angle) {
        pose.rotate(radius, glm::angleAxis(glm::radians(static_cast<float>(angle)), axis));
        Sample frame;
        articulate(arm, pose, frame);
        orion::TissueSolution next = settleMuscles(frame.tissues);
        if (!previous.bodies.empty()) {
            largest = std::max(largest, change(previous, next));
        }
        previous = std::move(next);
    }
    constexpr float limit = .003F;
    EXPECT_LT(largest, limit);
}

namespace {
/// @brief Check the attachment sites and admissible stress range.
/// @details Each section has exactly one finite measurement below its elastic modulus.
/// @param frame Geometry and unloaded attachments in one frame.
/// @param index Body in profile order.
void verifyBody(const Sample& frame, std::size_t index)
{
    const orion::Tissue& body = frame.tissueState.bodies.at(index);
    EXPECT_EQ(body.sections.front().centre, frame.tissues.at(index).points.front());
    EXPECT_EQ(body.sections.back().centre, frame.tissues.at(index).points.back());
    ASSERT_EQ(body.sections.size(), frame.tissueState.pressure.at(index).size());
}

/// @brief Measure the smallest and largest pressure across all sections.
/// @details The expected range excludes a complete collapse.
/// @param frame Posed geometry with pressure for each section.
/// @return Lower and upper pressure in pascals.
std::pair<float, float> pressureBounds(const Sample& frame)
{
    float peak    = 0;
    float minimum = frame.tissueState.peak;
    for (std::size_t i = 0; i < muscleCount; ++i) {
        verifyBody(frame, i);
        const std::vector<float>& row = frame.tissueState.pressure.at(i);
        const auto valid
            = [&](float value) { return (value >= 0) && (value < frame.tissueState.bodies.at(i).modulus); };
        EXPECT_TRUE(std::ranges::all_of(row, valid));
        const auto [low, high] = std::ranges::minmax(row);
        peak                   = std::max(peak, high);
        minimum                = std::min(minimum, low);
    }
    return { minimum, peak };
}
}

/// @brief Check the number of muscles and contact clearance.
/// @details Verify the conservative solver result as well as the triangle checks.
TEST(Standalone, ArmStudyPressureClearance)
{
    const Arm arm;
    const Sample frame = arm.sample({ });
    ASSERT_EQ(frame.tissueState.bodies.size(), muscleCount);
    EXPECT_TRUE(orion::tissueContacts(frame.tissueState.bodies).empty());
    EXPECT_NE(frame.tissueState.peak, arm.sample({ .bend = 0, .twist = maxTwist }).tissueState.peak);
}

/// @brief Check the pressure distribution and tendon positions.
/// @details Confirm that pressure varies across the muscle and responds to movement.
TEST(Standalone, ArmStudyPressure)
{
    const Arm arm;
    const Sample frame                 = arm.sample({ });
    const orion::TissueSolution& state = frame.tissueState;
    const auto [minimum, peak]         = pressureBounds(frame);
    EXPECT_EQ(minimum, 0);
    EXPECT_GT(peak, 0);
    EXPECT_FLOAT_EQ(state.peak, peak);
}
namespace {
/// @brief Compare the geometry of the two views.
/// @details Pressure colour must preserve all original skin and muscle positions.
/// @param loaded Pressure view.
/// @param plain Anatomical view.
/// @param unloaded Pressure view with zero load.
void compareViews(const orion::Mesh& loaded, const orion::Mesh& plain, const orion::Mesh& unloaded)
{
    const auto same
        = [](const orion::Vertex& first, const orion::Vertex& second) { return first.position == second.position; };
    const auto pigment
        = [](const orion::Vertex& first, const orion::Vertex& second) { return first.tint == second.tint; };
    EXPECT_TRUE(std::ranges::equal(*loaded, *unloaded, same));
    EXPECT_TRUE(std::ranges::equal(*loaded, *plain, same));
    EXPECT_FALSE(std::ranges::equal(*loaded, *unloaded, pigment));
}
}

/// @brief Confirm that the pressure view uses the solved sections.
/// @details Removing stress from a copy must change the colours and the readout only.
TEST(Standalone, ArmStudyPressureView)
{
    const Arm arm;
    Sample frame = arm.sample({ });

    const Settings settings { .pose = { }, .display = Display::Overlay };

    const orion::Mesh loaded  = muscleMesh(frame.tissueState, true);
    const orion::Mesh display = panel(settings, frame);
    const orion::Mesh plain   = muscleMesh(frame.tissueState, false);
    for (std::vector<float>& row : frame.tissueState.pressure) {
        std::ranges::fill(row, 0.F);
    }
    frame.tissueState.peak     = 0;
    const orion::Mesh unloaded = muscleMesh(frame.tissueState, true);
    compareViews(loaded, plain, unloaded);
    const auto same
        = [](const orion::Vertex& first, const orion::Vertex& second) { return first.position == second.position; };
    EXPECT_FALSE(std::ranges::equal(*display, *panel(settings, frame), same));
}

namespace {
/// @brief Measure a ray from the crease to an inward face.
/// @details Use the triangle winding to reject the far wall of the arm.
/// @param body Expanded skin triangles.
/// @param origin Point on the joint bisector in metres.
/// @param direction Unit vector towards one limb.
/// @return Distance to the nearest entry in metres or infinity for a miss.
float entry(const Corners& body, Point origin, Point direction)
{
    float closest                 = std::numeric_limits<float>::infinity();
    constexpr std::size_t corners = 3;
    for (std::size_t i = 0; i < body.size(); i += corners) {
        const Point base        = body.at(i).position;
        const Point first       = body.at(i + 1).position - base;
        const Point second      = body.at(i + 2).position - base;
        const Point across      = glm::cross(direction, second);
        const float determinant = glm::dot(first, across);
        if (determinant <= 0) {
            continue;
        }
        const Point delta    = origin - base;
        const Point normal   = glm::cross(delta, first);
        const float left     = glm::dot(delta, across);
        const float right    = glm::dot(direction, normal);
        const float distance = glm::dot(second, normal) / determinant;
        if ((left >= 0) && (right >= 0) && (left + right <= determinant) && (distance > 0)) {
            closest = std::min(closest, distance);
        }
    }
    return closest;
}

/// @brief Sample the two distinct sides of a skin fold.
/// @details Use the final triangles after volume correction, independently of the motion guards.
/// @param frame Posed arm.
/// @param reach Distance from the hinge along the inside of the fold in metres.
/// @param offset Distance along the hinge in metres.
/// @return Skin separation in metres or infinity for an absent surface.
float foldGap(const Sample& frame, float reach, float offset)
{
    const float half = glm::radians(frame.bend) * .5F;
    const Point side(glm::cos(half), glm::sin(half), 0);
    const Point origin = reach * glm::cross(hinge, side) + offset * hinge;
    return entry(*frame.body, origin, side) + entry(*frame.body, origin, -side);
}
/// @brief Require a patch of contact across the inner elbow.
/// @details Keep the sides distinct at the centre and at each side of the crease.
/// @param frame Posed arm with final skin positions.
void checkFold(const Sample& frame)
{
    constexpr float tolerance = .0003F;
    constexpr float span      = .004F;
    constexpr std::array stations { .065F, .075F, .085F };
    ASSERT_TRUE(frame.contact);
    float widest = 0;
    for (const float reach : stations) {
        for (const float offset : { -span, 0.F, span }) {
            widest = std::max(widest, foldGap(frame, reach, offset));
        }
    }
    EXPECT_LT(widest, tolerance);
}
}

/// @brief Check contact in both skinning modes.
/// @details Compare the two rotation limits with neutral and partial pronation.
TEST(Standalone, ArmStudyFold)
{
    const Arm arm;
    constexpr float pronation = -60;
    for (const float twist : { -maxTwist, pronation, 0.F, maxTwist }) {
        checkFold(arm.sample({ .bend = maxBend, .twist = twist }));
        checkFold(arm.sample({ .bend = maxBend, .twist = twist, .preserve = false }));
    }
}

/// @brief Keep muscle surfaces within the skin as the elbow closes.
/// @details Check the corrected skin against the solved muscle mesh before contact.
TEST(Standalone, ArmStudyFoldClearance)
{
    const Arm arm;
    constexpr std::array bends { 100.F, 105.F, 110.F };
    for (const float bend : bends) {
        const Sample frame = arm.sample({ .bend = bend, .twist = maxTwist });
        const orion::CollisionSurface body(frame.body);
        EXPECT_FALSE(body.crosses(orion::CollisionSurface(muscleMesh(frame.tissueState, false)))) << bend;
    }
}

/// @brief Check release and a partial flexion.
/// @details The open arm must retain measurable separation between distinct facing surfaces.
TEST(Standalone, ArmStudyFoldRelease)
{
    const Arm arm;
    constexpr float reach   = .075F;
    constexpr float freeGap = .02F;
    const Sample flexed     = arm.sample({ .bend = maxBend });
    const Sample open       = arm.sample({ });
    const float gap         = foldGap(open, reach, 0);
    EXPECT_TRUE(std::isfinite(gap));
    EXPECT_GT(gap, freeGap);
    EXPECT_LT(foldGap(flexed, reach, 0), gap);
}

namespace {
/// @brief Compare the contact patch with the unloaded pose.
/// @details Both poses use the same twist and skinning method.
/// @param arm Reference arm.
/// @param twist Rotation in degrees.
/// @param preserve Select the volume correction.
void checkLoad(const Arm& arm, float twist, bool preserve)
{
    const Sample closed                = arm.sample({ .bend = maxBend, .twist = twist, .preserve = preserve });
    const orion::SkinReaction reaction = closed.skin.reaction();
    constexpr float area               = .020F * .008F;
    EXPECT_TRUE((reaction.area > area) && (reaction.peak > 0));
    const Sample open = arm.sample({ .bend = 0, .twist = twist, .preserve = preserve }, &closed);
    EXPECT_EQ(open.skin.reaction().force, Point(0));
    EXPECT_EQ(open.skin.reaction().area, 0);
}
}

/// @brief Require pressure on the opposed skin at both rotation limits.
/// @details Check the accepted geometry in both deformation modes and unload on extension.
TEST(Standalone, ArmStudySkinPressure)
{
    const Arm arm;
    for (const bool preserve : { true, false }) {
        for (const float twist : { -maxTwist, 0.F, maxTwist }) {
            checkLoad(arm, twist, preserve);
        }
    }
}

/// @brief Compare a loaded grid cell with independent ray measurements.
/// @details Use the final skin triangles. The capsule margin does not enter the pressure calculation.
TEST(Standalone, ArmStudySkinGap)
{
    const Arm arm;
    const Sample frame           = arm.sample({ .bend = maxBend, .twist = 0 });
    constexpr std::size_t column = 24;
    constexpr std::size_t row    = (sites / 2) - 1;
    constexpr float reach        = (column + .5F) * spacing;
    constexpr float offset       = -.5F * spacing;
    const float gap              = foldGap(frame, reach, offset);
    ASSERT_LT(gap, layer.thickness);
    const orion::SkinStress& stress = frame.skin.cells().subspan((row * sites) + column).front();
    constexpr float tolerance       = 1; // One pascal for single precision ray arithmetic.
    EXPECT_NEAR(stress.pressure, layer.compression * (layer.thickness - gap), tolerance);
    constexpr float partial = 110;
    EXPECT_EQ(arm.sample({ .bend = partial, .twist = 0 }).skin.reaction().area, 0);
}

/// @brief Exercise stick and slip between the biceps and the rotating forearm.
/// @details A new contact starts without stored traction. A method change drops the old material history.
TEST(Standalone, ArmStudySkinFriction)
{
    const Arm arm;
    const Sample start = arm.sample({ .bend = maxBend, .twist = 0 });
    EXPECT_EQ(start.skin.reaction().shear, glm::vec2(0));
    constexpr float turn = 40;
    const Pose rotated { .bend = maxBend, .twist = turn };

    const Sample moved = arm.sample(rotated, &start);
    EXPECT_GT(glm::length(moved.skin.reaction().shear), 0);
    EXPECT_GT(moved.skin.reaction().slidingArea, 0);
    const Sample steady = arm.sample(rotated, &moved);
    EXPECT_EQ(steady.skin.reaction().slidingArea, 0);
    EXPECT_EQ(steady.skin.reaction().shear, moved.skin.reaction().shear);
    const Sample back = arm.sample({ .bend = maxBend, .twist = 0 }, &moved);
    EXPECT_LT(glm::dot(moved.skin.reaction().shear, back.skin.reaction().shear), 0);
    const Sample changed = arm.sample({ .bend = maxBend, .twist = 0, .preserve = false }, &moved);
    EXPECT_EQ(changed.skin.reaction().shear, glm::vec2(0));
}

namespace {
/// @brief Turn the forearm beyond static friction.
/// @details Hold the rotation control for consecutive ticks.
/// @param session Active player instance.
void twistStudy(orion::Simulation& session)
{
    constexpr int steps = 18;
    for (int i = 0; i < steps; ++i) {
        session.advance(orion::Step::seconds, vertical);
    }
}

/// @brief Read a visible mesh from a running study.
/// @details Use the same mesh as the player.
/// @param world Disposable playback scene.
/// @param name Key of the requested part.
/// @return Geometry or an empty pointer for a missing part.
orion::Mesh readout(const orion::World& world, const std::string& name = "armPanel")
{
    for (const auto& [identifier, entity] : world.entities()) {
        if (entity.surface.has_value() && (entity.surface->key == name) && world.visible(identifier)) {
            return entity.surface->mesh;
        }
    }
    return { };
}

/// @brief Compare the pressure map and lettering between two steps.
/// @details Camera orbit leaves the local panel coordinates unchanged.
/// @param first Earlier measurement.
/// @param second Later measurement.
/// @return True for equal triangles and colours.
bool samePanel(const orion::Mesh& first, const orion::Mesh& second)
{
    const auto equal = [](const orion::Vertex& left, const orion::Vertex& right) {
        return (left.position == right.position) && (left.tint == right.tint);
    };
    if (!first || !second) {
        return false;
    }
    return std::ranges::equal(*first, *second, equal);
}
}

/// @brief Check the friction display through the actual player controls.
/// @details Compare sliding, a static hold, camera motion and a fresh contact at the same angle.
TEST(Standalone, ArmStudySkinReadout)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    session.play(
        orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "ArmStudy.world", registry), registry);
    constexpr unsigned flex = 16;
    session.advance(orion::Step::seconds, { }, { .actions = flex });
    twistStudy(session);
    const orion::Mesh sliding = readout(session.world());
    session.advance(orion::Step::seconds, { });
    const orion::Mesh held = readout(session.world());
    EXPECT_FALSE(samePanel(sliding, held));
    session.advance(orion::Step::seconds, { }, { .look = { 1, 0 } });
    EXPECT_TRUE(samePanel(held, readout(session.world())));
    session.advance(orion::Step::seconds, { }, { .actions = flex });
    session.advance(orion::Step::seconds, { }, { .actions = flex });
    EXPECT_FALSE(samePanel(held, readout(session.world())));
}

namespace {
/// @brief Read the last hand vertex.
/// @details Report a missing or empty skin as a test failure.
/// @param world Current player scene.
/// @return Hand position in model coordinates in metres.
Point handPoint(const orion::World& world)
{
    const orion::Mesh mesh = readout(world, "armSkin");
    if (!mesh || mesh->empty()) {
        throw std::logic_error("Missing player skin");
    }
    return mesh->back().position;
}

/// @brief Measure the displacement of a point on the rigid hand.
/// @details Apply the same input before or after the arm comes into contact. Compare both at full flexion.
/// @param loaded Start rotation with the forearm against the upper arm.
/// @return Distance from the initial flexed pose in metres.
float handTravel(bool loaded)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    session.play(
        orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "ArmStudy.world", registry), registry);
    constexpr unsigned flex = 16;
    session.advance(orion::Step::seconds, { }, { .actions = flex });
    const Point start = handPoint(session.world());
    if (!loaded) {
        session.advance(orion::Step::seconds, { }, { .actions = flex });
    }
    twistStudy(session);
    if (!loaded) {
        session.advance(orion::Step::seconds, { }, { .actions = flex });
    }
    return glm::distance(start, handPoint(session.world()));
}
}

/// @brief Check manual motion against skin friction.
/// @details The loaded arm still turns with the same control input.
TEST(Standalone, ArmStudySkinResistance)
{
    const float unloaded  = handTravel(false);
    const float loaded    = handTravel(true);
    constexpr float ratio = .95F;
    EXPECT_GT(loaded, 0);
    EXPECT_LT(loaded, ratio * unloaded);
}
}
