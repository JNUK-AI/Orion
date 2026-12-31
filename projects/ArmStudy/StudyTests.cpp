#include "Anatomy.h"
#include "Forearm.h"
#include "Study.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>
#include <map>
#include <memory>
#include <orion/Collision.h>
#include <orion/Frame.h>
#include <orion/Muscle.h>
#include <orion/Project.h>
#include <orion/Simulation.h>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ArmStudy {
namespace {
/// @brief Read one submitted part.
/// @details Hidden parts count as absent.
/// @param world Current player snapshot.
/// @param key Runtime mesh key.
/// @return Shared geometry or an empty pointer.
orion::Mesh part(const orion::World& world, const std::string& key)
{
    for (const auto& [identifier, entity] : world.entities()) {
        if (entity.surface.has_value() && (entity.surface->key == key) && world.visible(identifier)) {
            return entity.surface->mesh;
        }
    }
    return { };
}

/// @brief Load the demonstration into an isolated player.
/// @details Start a fresh simulation at the first displayed pose.
/// @param registry Installed demo.
/// @param session Disposable player.
void openStudy(const orion::Registry& registry, orion::Simulation& session)
{
    session.play(
        orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "ArmStudy.world", registry), registry);
    session.advance(orion::Step::seconds, { });
}
}

/// @brief Remove the clothing independently.
/// @details Keep the full arm even when the garment is invisible.
TEST(Standalone, ArmStudySeparateSleeve)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    openStudy(registry, session);
    const orion::Mesh body = part(session.world(), "armSkin");
    ASSERT_TRUE(body);
    ASSERT_TRUE(part(session.world(), "armSleeve"));
    session.advance(orion::Step::seconds, { }, { .actions = 2 });
    EXPECT_FALSE(part(session.world(), "armSleeve"));
    EXPECT_EQ(body, part(session.world(), "armSkin"));
}

namespace {
constexpr std::size_t triangle = 3; ///< Corners per triangle.
constexpr double tolerance     = 2e-6; ///< Maximum absolute error for the ratio or gap in metres.

/// @brief Record shared corners and edge directions.
/// @details Neighbours give the traversal graph for the connected surface check.
using Graph = std::map<std::size_t, std::set<std::size_t>>;

/// @brief Count the vertices in the first connected component.
/// @details Follow directed edges after checking edge pairs.
/// @param graph Surface adjacency.
/// @return Number of reachable points.
std::size_t connected(const Graph& graph)
{
    std::vector<std::size_t> pending { graph.begin()->first };
    std::set<std::size_t> visited;
    while (!pending.empty()) {
        const std::size_t index = pending.back();
        pending.pop_back();
        if (visited.insert(index).second) {
            const std::set<std::size_t>& next = graph.at(index);
            pending.insert(pending.end(), next.begin(), next.end());
        }
    }
    return visited.size();
}

/// @brief Check that every source weld survives skinning.
/// @details Reject duplicate directed edges, cracks and degenerate triangles.
/// @param form Bind topology.
/// @param mesh Submitted geometry.
/// @return True for a continuous triangle list.
bool welded(const Form& form, const orion::Mesh& mesh)
{
    if (mesh->size() != form.indices.size()) {
        return false;
    }
    std::map<std::size_t, Point> positions;
    for (std::size_t i = 0; i < mesh->size(); ++i) {
        const orion::Vertex& vertex = mesh->at(i);
        const auto [point, added]   = positions.try_emplace(form.indices.at(i), vertex.position);
        if (!added && (point->second != vertex.position)) {
            return false;
        }
        if (std::abs(glm::length(vertex.normal) - 1) > tolerance) {
            return false;
        }
    }
    for (std::size_t i = 0; i < mesh->size(); i += triangle) {
        const Point base = mesh->at(i).position;
        const Point area = glm::cross(mesh->at(i + 1).position - base, mesh->at(i + 2).position - base);
        if (!(glm::length(area) > 0)) {
            return false;
        }
    }
    return true;
}

/// @brief Check closed topology.
/// @details Require paired edges and one connected component with the specified Euler characteristic.
/// @param form Indexed bind geometry.
/// @param euler Two for a closed arm and zero for a sleeve with two open cuffs.
/// @return True when the surface has the specified topology.
bool closed(const Form& form, std::size_t euler)
{
    Graph graph;
    for (std::size_t i = 0; i < form.indices.size(); ++i) {
        const std::size_t next   = i - (i % triangle) + ((i + 1) % triangle);
        const auto [edge, added] = graph[form.indices.at(i)].insert(form.indices.at(next));
        if (!added) {
            return false;
        }
    }
    for (const auto& [start, ends] : graph) {
        for (const std::size_t end : ends) {
            if (!graph.at(end).contains(start)) {
                return false;
            }
        }
    }
    const std::size_t faces = form.indices.size() / triangle;
    return (connected(graph) == graph.size()) && (graph.size() + faces == (form.indices.size() / 2) + euler);
}

/// @brief Separate the two arm regions outside the common elbow.
/// @details Use the bind surface to identify the same triangles at every pose.
/// @param rest Original arm.
/// @param current Deformed arm.
/// @return True for a transverse collision outside the hinge.
bool crosses(const orion::Mesh& rest, const orion::Mesh& current)
{
    constexpr float hingeBand = .02F;
    auto upper                = std::make_shared<Corners>();
    auto lower                = std::make_shared<Corners>();
    for (std::size_t i = 0; i < rest->size(); i += triangle) {
        const float along = glm::dot(rest->at(i).position, longitudinal);
        if (std::abs(along) < hingeBand) {
            continue;
        }
        Corners& region = along < 0 ? *upper : *lower;
        for (std::size_t j = 0; j < triangle; ++j) {
            region.push_back(current->at(i + j));
        }
    }
    return orion::CollisionSurface(upper).crosses(orion::CollisionSurface(lower));
}

/// @brief Check the displayed triangles against the sleeve.
/// @details Group consecutive triangles so that distant blocks are rejected in one bounds check.
/// @param sample Submitted surfaces.
/// @return True for a penetration of either fabric layer.
bool clips(const Sample& sample)
{
    constexpr std::size_t block = triangle * 48;
    const orion::CollisionSurface body(sample.body);
    for (std::size_t i = 0; i < sample.sleeve->size(); i += block) {
        auto partition          = std::make_shared<Corners>();
        const std::size_t limit = std::min(i + block, sample.sleeve->size());
        for (std::size_t j = i; j < limit; ++j) {
            partition->push_back(sample.sleeve->at(j));
        }
        if (body.crosses(orion::CollisionSurface(partition))) {
            return true;
        }
    }
    return false;
}

/// @brief Verify the body and garment in one pose.
/// @details Keep the volume comparison independent of the on-screen measurement.
/// @param skin Bind topology.
/// @param cloth Garment topology.
/// @param sample Posed triangles.
/// @param reference Volume in cubic metres.
void checkWelds(const Form& skin, const Form& cloth, const Sample& sample, double reference)
{
    EXPECT_TRUE(welded(skin, sample.body));
    EXPECT_TRUE(welded(cloth, sample.sleeve));
    EXPECT_NEAR(orion::enclosedVolume(sample.body) / reference, 1, tolerance);
}

/// @brief Check for penetrations in one pose.
/// @details Both queries use the rendered triangle positions.
/// @param rest Skin in bind space.
/// @param sample Posed surfaces.
void checkClear(const orion::Mesh& rest, const Sample& sample)
{
    EXPECT_FALSE(crosses(rest, sample.body));
    EXPECT_FALSE(clips(sample));
}
}

/// @brief Keep one complete arm inside a hollow garment.
/// @details Each surface must preserve its own topology across flexion and twist.
TEST(Standalone, ArmStudyContinuity)
{
    const Form skin  = anatomy();
    const Form cloth = garment();
    ASSERT_TRUE(closed(skin, 2));
    ASSERT_TRUE(closed(cloth, 0));
    const Arm arm;
    constexpr std::array poses { Pose { .bend = 0, .twist = 0 }, Pose { }, Pose { .bend = maxBend, .twist = -maxTwist },
        Pose { .bend = maxBend, .twist = maxTwist } };
    for (const Pose pose : poses) {
        const Sample sample = arm.sample(pose);
        checkWelds(skin, cloth, sample, arm.volume);
    }
}

/// @brief Distinguish a contact limit from a fixed hinge stop.
/// @details The unrestrained pose violates the same guards. An open pose is unchanged.
TEST(Standalone, ArmStudyContact)
{
    const Arm arm;
    orion::Skeleton rig = arm.bind;
    const std::array pairs { guards() };
    rig.rotate(1, glm::angleAxis(glm::radians(maxBend), hinge));
    EXPECT_LT(orion::poseClearance(rig, pairs), 0);
    const Sample blocked = arm.sample({ .bend = maxBend });
    ASSERT_TRUE(blocked.contact);
    rig.rotate(1, glm::angleAxis(glm::radians(blocked.bend), hinge));
    EXPECT_GE(orion::poseClearance(rig, pairs), 0);
    EXPECT_LE(blocked.clearance, tolerance);
    const Sample recovered = arm.sample({ });
    EXPECT_FALSE(recovered.contact);
    EXPECT_FLOAT_EQ(recovered.bend, Pose { }.bend);
}

/// @brief Exercise both deformation paths at the contact boundary.
/// @details Check the rendered triangles independently of the collision capsules.
TEST(Standalone, ArmStudyClipping)
{
    const Arm arm;
    constexpr std::array poses { Pose { }, Pose { .bend = maxBend, .twist = maxTwist },
        Pose { .bend = maxBend, .twist = -maxTwist, .preserve = false } };
    for (const Pose pose : poses) {
        const Sample sample = arm.sample(pose);
        checkClear(arm.body.rest(), sample);
    }
}

/// @brief Exercise the native comparison and reset keys.
/// @details Use actual volume measurements from the player world.
TEST(Standalone, ArmStudyMethods)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    openStudy(registry, session);
    const double rest          = orion::enclosedVolume(registry.mesh("armSkin"));
    constexpr unsigned contact = 16;
    constexpr unsigned method  = 8;
    constexpr unsigned reset   = 64;
    session.advance(orion::Step::seconds, { }, { .actions = contact });
    EXPECT_NEAR(orion::enclosedVolume(part(session.world(), "armSkin")) / rest, 1, tolerance);
    session.advance(orion::Step::seconds, { }, { .actions = method });
    EXPECT_LT(orion::enclosedVolume(part(session.world(), "armSkin")), rest);
    session.advance(orion::Step::seconds, { }, { .actions = reset });
    EXPECT_NEAR(orion::enclosedVolume(part(session.world(), "armSkin")) / rest, 1, tolerance);
}

/// @brief Exercise manual angles and the camera.
/// @details Camera motion must keep the current skin and the authored project.
TEST(Standalone, ArmStudyControls)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    openStudy(registry, session);
    const orion::Mesh start = part(session.world(), "armSkin");
    session.advance(orion::Step::seconds, longitudinal);
    const orion::Mesh flexed = part(session.world(), "armSkin");
    EXPECT_NE(start->back().position, flexed->back().position);
    session.advance(orion::Step::seconds, vertical);
    const orion::Mesh twisted = part(session.world(), "armSkin");
    EXPECT_NE(twisted->back().position, flexed->back().position);
    const orion::View view = orion::extract(session.world(), { }).view;
    session.advance(orion::Step::seconds, hinge, { .look = { 1, 1 } });
    EXPECT_NE(view.eye, orion::extract(session.world(), { }).view.eye);
    EXPECT_EQ(twisted, part(session.world(), "armSkin"));
}

/// @brief Confirm that other worlds remain empty.
/// @details The registered system needs its own camera marker.
TEST(Standalone, ArmStudyOptIn)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    session.play(orion::World { }, registry);
    session.advance(orion::Step::seconds, { });
    EXPECT_TRUE(session.world().entities().empty());
}

/// @brief Check the diagnostic displays and their return to the shaded pose.
/// @details The diagnostic views hide clothing without removing the sleeve.
TEST(Standalone, ArmStudyInspection)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    openStudy(registry, session);
    const orion::Mesh body  = part(session.world(), "armSkin");
    constexpr unsigned view = 4;
    session.advance(orion::Step::seconds, { }, { .actions = view });
    session.advance(orion::Step::seconds, { }, { .actions = view });
    session.advance(orion::Step::seconds, { }, { .actions = view });
    session.advance(orion::Step::seconds, { }, { .actions = view });
    EXPECT_NE(body->front().tint, part(session.world(), "armSkin")->front().tint);
    EXPECT_FALSE(part(session.world(), "armSleeve"));
    session.advance(orion::Step::seconds, { }, { .actions = view });
    EXPECT_GT(part(session.world(), "armSkin")->size(), body->size());
    session.advance(orion::Step::seconds, { }, { .actions = view });
    EXPECT_EQ(part(session.world(), "armSkin"), body);
    EXPECT_TRUE(part(session.world(), "armSleeve"));
}

/// @brief Check motion, an idle frame and the display switch.
/// @details Stopping playback keeps the current arm.
TEST(Standalone, ArmStudyMotion)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    openStudy(registry, session);
    constexpr unsigned play  = 1;
    constexpr unsigned panel = 32;
    session.advance(orion::Step::seconds, { }, { .actions = play | panel });
    const orion::Mesh body = part(session.world(), "armSkin");
    EXPECT_FALSE(part(session.world(), "armPanel"));
    session.advance(orion::Step::seconds, { });
    const orion::Mesh next = part(session.world(), "armSkin");
    EXPECT_NE(body->back().position, next->back().position);
    session.advance(orion::Step::seconds, { }, { .actions = play });
    EXPECT_EQ(next, part(session.world(), "armSkin"));
}

/// @brief Detect a stationary proximal forearm during rotation.
/// @details Compare material points in the proximal third with the elbow fixed.
/// A global correction along the hinge cannot produce this transverse excursion.
TEST(Standalone, ArmStudyProximalMotion)
{
    const Arm arm;
    const Sample down       = arm.sample({ .bend = 0, .twist = -maxTwist });
    const Sample supine     = arm.sample({ .bend = 0, .twist = maxTwist });
    constexpr float third   = wrist / 3;
    constexpr float minimum = .005F;
    float excursion         = 0;
    for (std::size_t i = 0; i < arm.body.rest()->size(); ++i) {
        const float station = glm::dot(arm.body.rest()->at(i).position, longitudinal);
        if ((station > third / 2) && (station < third)) {
            const Point delta = supine.body->at(i).position - down.body->at(i).position;
            excursion         = std::max(excursion, std::abs(glm::dot(delta, vertical)));
        }
    }
    EXPECT_GT(excursion, minimum);
}

namespace {
/// @brief Follow a landmark on a rigid bone.
/// @details Apply the displacement from the common neutral registration.
/// @param frame Measured pose.
/// @param joint Bone that owns the point.
/// @param rest Neutral position in metres.
/// @return Posed point in metres.
Point follow(const Sample& frame, std::size_t joint, Point rest)
{
    return { frame.displacement.at(joint) * glm::vec4(rest, 1) };
}

/// @brief Measure the radial side of the wrist relative to the ulna.
/// @details The positive side of the elbow axis faces the thumb in supination.
/// @param frame Pose at a fixed elbow angle.
/// @return Signed displacement in metres.
float crossing(const Sample& frame)
{
    const Point styloid = frame.tissues.at(static_cast<std::size_t>(Belly::Brachioradialis)).points.back();
    return glm::dot(styloid - follow(frame, ulna, ulnarHead), hinge);
}

/// @brief Compare both ends of the turn against the ulnar frame.
/// @details Both endpoints must remain on the rotation axis.
/// @param first First sample.
/// @param second Second sample.
/// @return Largest position error in metres.
float pivotError(const Sample& first, const Sample& second)
{
    float worst = 0;
    for (const Point pivot : { radialHead, ulnarHead }) {
        const Point reference = follow(first, ulna, pivot);
        worst                 = std::max({ worst, glm::distance(follow(second, ulna, pivot), reference),
            glm::distance(follow(first, radius, pivot), reference),
            glm::distance(follow(second, radius, pivot), reference) });
    }
    return worst;
}

/// @brief Measure motion of a carpal landmark relative to the radius.
/// @details Check a point away from the long axis.
/// @param frame Articulated skeleton.
/// @return Displacement in metres.
float carpalError(const Sample& frame)
{
    constexpr Point thumb(.333F, .05F, 0);
    return glm::distance(follow(frame, hand, thumb), follow(frame, radius, thumb));
}
}

/// @brief Check both radioulnar pivots and the carpal frame.
/// @details Pronation must carry the thumb across the ulna without spinning the elbow.
TEST(Standalone, ArmStudyRadioulnarAxis)
{
    const Arm arm;
    constexpr float flexion = 77;
    constexpr float offset  = .020F;
    const Sample down       = arm.sample({ .bend = flexion, .twist = -maxTwist });
    const Sample supine     = arm.sample({ .bend = flexion, .twist = maxTwist });
    EXPECT_LT(crossing(down), -offset);
    EXPECT_GT(crossing(supine), offset);
    EXPECT_LT(pivotError(down, supine), tolerance);
    EXPECT_LT(std::max(carpalError(down), carpalError(supine)), tolerance);
}

namespace {
/// @brief Compare the individual surfaces under their actual rigid transforms.
/// @details Check the skin and each pair of bones at the accepted pose.
/// @param frame Pose after the contact limit.
/// @param meshes Four separate bone meshes.
/// @return True if no two surfaces intersect.
bool clearBones(const Sample& frame, const Bones& meshes)
{
    const orion::CollisionSurface surface(frame.body);
    std::vector<orion::CollisionSurface> posed;
    for (std::size_t i = 0; i < meshes.size(); ++i) {
        posed.emplace_back(meshes.at(i), frame.displacement.at(i));
        if (surface.crosses(posed.back())) {
            return false;
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (posed.at(j).crosses(posed.back())) {
                return false;
            }
        }
    }
    return true;
}
}

/// @brief Check bone clearance with actual atlas triangles.
/// @details Test the two ends of the rotation and a neutral intermediate pose.
TEST(Standalone, ArmStudyBoneClearance)
{
    const Arm arm;
    const Bones meshes         = boneMeshes();
    constexpr float rightAngle = 90;
    EXPECT_TRUE(clearBones(arm.sample({ .bend = 0, .twist = -maxTwist }), meshes));
    EXPECT_TRUE(clearBones(arm.sample({ .bend = rightAngle, .twist = 0 }), meshes));
    EXPECT_TRUE(clearBones(arm.sample({ .bend = maxBend, .twist = maxTwist }), meshes));
}

/// @brief Check the outer envelope of the displayed muscle fibres.
/// @details Apply the same pose to the skin and tendons at extension and at the contact limit.
TEST(Standalone, ArmStudyMuscleClearance)
{
    const Arm arm;
    for (const Pose pose : { Pose { .bend = 0, .twist = maxTwist }, Pose { .bend = maxBend, .twist = -maxTwist },
             Pose { .bend = maxBend, .twist = maxTwist } }) {
        const Sample frame = arm.sample(pose);
        const orion::CollisionSurface body(frame.body);
        EXPECT_FALSE(body.crosses(orion::CollisionSurface(muscleMesh(frame.tissues))));
    }
}

/// @brief Check origins and insertions independently of the path solver.
/// @details Measure the movement of all tendons from neutral to combined flexion and pronation.
TEST(Standalone, ArmStudyMuscleAttachments)
{
    constexpr std::array origins { humerus, humerus, humerus, humerus, humerus, ulna, ulna, humerus, humerus, humerus,
        humerus };
    constexpr std::array insertions { radius, ulna, ulna, radius, radius, radius, radius, hand, hand, hand, hand };
    const Arm arm;
    const Sample start = arm.sample({ .bend = 0, .twist = 0 });
    const Sample end   = arm.sample({ .bend = maxBend, .twist = -maxTwist });
    static_assert(muscleCount == origins.size());
    float error = 0;
    for (std::size_t i = 0; i < origins.size(); ++i) {
        const std::vector<Point>& rest  = start.tissues.at(i).points;
        const std::vector<Point>& moved = end.tissues.at(i).points;

        error = std::max({ error, glm::distance(follow(end, origins.at(i), rest.front()), moved.front()),
            glm::distance(follow(end, insertions.at(i), rest.back()), moved.back()) });
    }
    EXPECT_LT(error, tolerance);
}

/// @brief Check opposing muscle action and surface deformation.
/// @details Flexion increases the biceps section and stretches the triceps.
TEST(Standalone, ArmStudyAntagonists)
{
    const Arm arm;
    const Sample end               = arm.sample({ .bend = maxBend, .twist = 0 });
    constexpr std::size_t extensor = static_cast<std::size_t>(Belly::Triceps);
    EXPECT_GT(end.tissues.at(static_cast<std::size_t>(Belly::Biceps)).radialScale, 1);
    EXPECT_LT(end.tissues.at(extensor).radialScale, 1);
    const Sample straight              = arm.sample({ .bend = 0, .twist = 0 });
    const orion::MuscleEnvelope before = muscleEnvelope(straight.tissues);
    const orion::MuscleEnvelope after  = muscleEnvelope(end.tissues);
    constexpr Point anterior(-.15F, .048F, 0);
    constexpr Point posterior(-.15F, -.048F, 0);
    constexpr float minimum = .001F;
    EXPECT_GT(after.lift(anterior, vertical) - before.lift(anterior, vertical), minimum);
    EXPECT_GT(before.lift(posterior, -vertical) - after.lift(posterior, -vertical), minimum);
}

/// @brief Check pronator and supinator responses.
/// @details The triceps inserts on the ulna. Its length must stay constant during pure twist.
TEST(Standalone, ArmStudyRotators)
{
    const Arm arm;
    const Sample down              = arm.sample({ .bend = 0, .twist = -maxTwist });
    const Sample supine            = arm.sample({ .bend = 0, .twist = maxTwist });
    constexpr std::size_t extensor = static_cast<std::size_t>(Belly::Triceps);
    constexpr std::size_t rotator  = static_cast<std::size_t>(Belly::Supinator);
    EXPECT_NEAR(down.tissues.at(extensor).length, supine.tissues.at(extensor).length, tolerance);
    EXPECT_LT(supine.tissues.at(rotator).length, down.tissues.at(rotator).length);
    constexpr std::size_t teres     = static_cast<std::size_t>(Belly::Teres);
    constexpr std::size_t quadratus = static_cast<std::size_t>(Belly::Quadratus);
    EXPECT_LT(down.tissues.at(teres).length, supine.tissues.at(teres).length);
    EXPECT_LT(down.tissues.at(quadratus).length, supine.tissues.at(quadratus).length);
}

/// @brief Inspect the layers that the player actually submits.
/// @details Bones replace the shaded material and clothing.
TEST(Standalone, ArmStudyDissection)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    openStudy(registry, session);
    constexpr unsigned view = 4;
    session.advance(orion::Step::seconds, { }, { .actions = view });
    EXPECT_FALSE(part(session.world(), "armSkin"));
    EXPECT_FALSE(part(session.world(), "armSleeve"));
    EXPECT_FALSE(part(session.world(), "armMuscles"));
    constexpr std::array keys { "armHumerus", "armUlna", "armRadius", "armHand" };
    EXPECT_TRUE(
        std::ranges::all_of(keys, [&session](const char* key) { return part(session.world(), key) != nullptr; }));
}

/// @brief Check the live muscle layer.
/// @details Turning the arm must update the tendons and retain the bones.
TEST(Standalone, ArmStudyLiveMuscles)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    openStudy(registry, session);
    constexpr unsigned view = 4;
    session.advance(orion::Step::seconds, { }, { .actions = view });
    session.advance(orion::Step::seconds, { }, { .actions = view });
    const orion::Mesh path = part(session.world(), "armMuscles");
    ASSERT_TRUE(path);
    EXPECT_TRUE(part(session.world(), "armRadius"));
    session.advance(orion::Step::seconds, vertical);
    EXPECT_NE(path->back().position, part(session.world(), "armMuscles")->back().position);
}

namespace {
/// @brief Move a forearm belly with no change of length, thickness or skeletal pose.
/// @details Sample the actual skin triangles at the two sides of a straight arm.
/// @param arm Neutral study.
/// @param side Unit direction from the shaft towards the muscle.
/// @return Skin after the local change.
orion::Mesh moveBelly(const Arm& arm, Point side)
{
    constexpr Pose neutral { .bend = 0, .twist = 0 };

    Sample frame                 = arm.sample(neutral);
    constexpr float length       = .16F;
    constexpr float start        = .023F;
    constexpr float eccentricity = .025F;
    const Point origin           = start * longitudinal + eccentricity * side;
    frame.tissues.at(static_cast<std::size_t>(Belly::Brachioradialis))
        = { .points = { origin, origin + length * longitudinal }, .length = length };
    return arm.body.deform(arm.bind, neutral, muscleEnvelope(frame.tissues));
}

/// @brief Measure the change on one side of the forearm.
/// @details Use the range around the broadest part of the test muscle.
/// @param first Surface before the change.
/// @param second Surface after the change.
/// @param side Direction of the new belly.
/// @return Outward travel in metres.
float excursion(const orion::Mesh& first, const orion::Mesh& second, Point side)
{
    constexpr float start = .08F;
    constexpr float end   = .12F;
    float travel          = 0;
    for (std::size_t i = 0; i < first->size(); ++i) {
        const Point from    = first->at(i).position;
        const float station = glm::dot(from, longitudinal);
        if ((station > start) && (station < end) && (glm::dot(from, side) > 0)) {
            travel = std::max(travel, glm::dot(second->at(i).position - from, side));
        }
    }
    return travel;
}
}

/// @brief Detect fixed bulges even when the underlying path translates at constant length.
/// @details Require a local response on both sides and an unchanged shoulder.
TEST(Standalone, ArmStudyBellyTransfer)
{
    const Arm arm;
    const orion::Mesh near  = moveBelly(arm, hinge);
    const orion::Mesh far   = moveBelly(arm, -hinge);
    constexpr float minimum = .004F;
    EXPECT_GT(excursion(near, far, -hinge), minimum);
    EXPECT_GT(excursion(far, near, hinge), minimum);
    EXPECT_EQ(near->front().position, far->front().position);
}

/// @brief Locate the two wrist flexor and two wrist extensor insertions.
/// @details Their distal sites must reach the carpus or a metacarpal.
TEST(Standalone, ArmStudyWristMuscles)
{
    const Arm arm;
    const Sample frame       = arm.sample({ .bend = 0, .twist = 0 });
    const auto insertsOnHand = [](const orion::MusclePose& path) {
        constexpr float carpus = .28F;
        return glm::dot(path.points.back(), longitudinal) > carpus;
    };
    constexpr std::size_t expected = 4;
    EXPECT_EQ(std::ranges::count_if(frame.tissues, insertsOnHand), expected);
}

namespace {
/// @brief Compare material variants of a skin vertex.
/// @details Require the same position and a translucent overlay.
/// @param first Opaque surface vertex.
/// @param second Overlay vertex.
/// @return True if the shell follows the original point.
bool coincides(const orion::Vertex& first, const orion::Vertex& second)
{
    return (first.position == second.position) && (second.opacity > 0) && (second.opacity < 1);
}
}

/// @brief Inspect the actual skin and muscle geometry in the same frame.
/// @details The overlay must preserve every position of the opaque skin.
TEST(Standalone, ArmStudyOverlay)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation session;
    openStudy(registry, session);
    const orion::Mesh skin  = part(session.world(), "armSkin");
    constexpr unsigned view = 4;
    session.advance(orion::Step::seconds, { }, { .actions = view });
    session.advance(orion::Step::seconds, { }, { .actions = view });
    session.advance(orion::Step::seconds, { }, { .actions = view });
    const orion::Mesh shell = part(session.world(), "armSkin");
    ASSERT_TRUE(shell);
    EXPECT_TRUE(part(session.world(), "armMuscles"));
    EXPECT_TRUE(std::ranges::equal(*skin, *shell, coincides));
}

/// @brief Keep the hand fixed to its frame when the arm restores volume.
/// @details Compare the distal finger vertices with their rigidly transformed bind positions.
TEST(Standalone, ArmStudyRigidFingers)
{
    const Arm arm;
    const Sample flex       = arm.sample({ .bend = maxBend, .twist = -maxTwist });
    constexpr float palmEnd = .349F;
    float error             = 0;
    std::size_t checked     = 0;
    for (std::size_t i = 0; i < flex.body->size(); ++i) {
        const Point rest = arm.body.rest()->at(i).position;
        if (glm::dot(rest, longitudinal) > palmEnd) {
            error = std::max(error, glm::distance(follow(flex, hand, rest), flex.body->at(i).position));
            ++checked;
        }
    }
    EXPECT_GT(checked, 0U);
    EXPECT_LT(error, tolerance);
}

namespace {
/// @brief Compare the final skin with the independently tessellated muscle surface.
/// @details Remove the lift to get a reference contour. Group its points by distance
/// to the nearest rendered muscle vertex. Both groups must contain samples.
/// @param arm Neutral study.
/// @param angle Rotation in degrees with the elbow extended.
/// @return Mean outward lift near muscle less the mean in distant regions, in metres.
float surfaceContrast(const Arm& arm, float angle)
{
    constexpr float station  = .1F;
    constexpr float band     = .009F;
    constexpr float closeGap = .006F;
    constexpr float farGap   = .016F;

    const Pose pose { .bend = 0, .twist = angle };

    const Sample frame       = arm.sample(pose);
    const orion::Mesh muscle = muscleMesh(frame.tissues);
    orion::Skeleton rig      = arm.bind;
    rig.rotate(radius, glm::angleAxis(glm::radians(angle), glm::normalize(ulnarHead - radialHead)));
    const orion::Mesh base = arm.body.deform(rig, pose, orion::MuscleEnvelope({ }, farGap));
    float closeSum         = 0;
    float farSum           = 0;
    unsigned closeCount    = 0;
    unsigned farCount      = 0;
    for (std::size_t i = 0; i < base->size(); ++i) {
        const Point point = base->at(i).position;
        const float axial = glm::dot(point, longitudinal);
        if (std::abs(axial - station) > band) {
            continue;
        }
        float gap = wrist;
        for (const orion::Vertex& vertex : *muscle) {
            gap = std::min(gap, glm::distance(vertex.position, point));
        }
        const Point normal = glm::normalize(point - axial * longitudinal);
        const float travel = glm::dot(frame.body->at(i).position - point, normal);
        if (gap < closeGap) {
            closeSum += travel;
            ++closeCount;
        }
        if (gap > farGap) {
            farSum += travel;
            ++farCount;
        }
    }
    if ((closeCount == 0) || (farCount == 0)) {
        return 0;
    }
    return (closeSum / static_cast<float>(closeCount)) - (farSum / static_cast<float>(farCount));
}
}

/// @brief Check actual forearm relief throughout the turn.
/// @details The local difference must survive the final volume correction.
TEST(Standalone, ArmStudySurfaceContrast)
{
    const Arm arm;
    constexpr float minimum = .004F;
    EXPECT_GT(surfaceContrast(arm, -maxTwist), minimum);
    EXPECT_GT(surfaceContrast(arm, 0), minimum);
    EXPECT_GT(surfaceContrast(arm, maxTwist), minimum);
}
}
