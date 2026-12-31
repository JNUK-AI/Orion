#include "Geometry.h"
#include "Leg.h"
#include "orion/Muscle.h"
#include "orion/Simulation.h"
#include "orion/Skeleton.h"
#include "orion/World.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <orion/Collision.h>
#include <orion/Project.h>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace LegStudy {
namespace {
constexpr std::size_t corners = 3; ///< Triangle edge count.
constexpr unsigned kneeKey    = 8; ///< Action for knee flexion.
/// @brief Hold an action until the joint reaches its limit.
/// @details Run the same fixed step for 1.5 seconds.
/// @param state Settings under test.
/// @param tick Input to repeat.
void hold(Settings& state, const orion::Step& tick)
{
    constexpr int ticks = 90;
    for (int tickIndex = 0; tickIndex < ticks; ++tickIndex) {
        update(state, tick);
    }
}

/// @brief Sweep a single axis in both directions.
/// @details Send a long press at each limit.
/// @param state Settings under test.
/// @param i Selected axis.
void sweep(Settings& state, std::size_t i)
{
    Angles expected = state.angles;

    // Select the axis on a separate tick before accelerating the motion.
    update(state, { .input = { }, .time = 0, .controls = { .actions = 1U << i } });
    orion::Step tick { .input = Point(1, 0, 0), .time = 0, .controls = { .fast = true } };
    hold(state, tick);
    EXPECT_EQ(state.axis, i);
    expected.at(i) = high.at(i);
    EXPECT_EQ(state.angles, expected);
    tick.input = Point(-1, 0, 0);
    hold(state, tick);

    expected.at(i) = low.at(i);
    EXPECT_EQ(state.angles, expected);
}

/// @brief Inspect the path of a point on the patella.
/// @details Compare its path with that of a point fixed on the shin.
/// @param bind Neutral rig.
/// @param bent Rig with a flexed knee.
void checkPatella(const orion::Skeleton& bind, const orion::Skeleton& bent)
{
    const Point cap(0, .005F, -.037F);
    const Point before = bind.position(Patella) + cap;
    const Point after  = bent.position(Patella) + bent.orientation(Patella) * cap;
    EXPECT_LT(glm::dot(after, vertical), glm::dot(before, vertical) - .015F);
    EXPECT_GT(glm::distance(after, bent.position(Knee) + bent.orientation(Knee) * cap), .005F);
}

/// @brief Compare the distance from one joint to its parent.
/// @details Use the same parent in both skeletons.
/// @param bind Neutral rig.
/// @param pose Posed rig.
/// @param index Distal joint.
void checkLength(const orion::Skeleton& bind, const orion::Skeleton& pose, std::size_t index)
{
    const std::optional<std::size_t> parent = bind.parent(index);
    if (!parent) {
        FAIL() << "Missing parent";
    }
    EXPECT_NEAR(glm::distance(pose.position(index), pose.position(*parent)),
        glm::distance(bind.position(index), bind.position(*parent)), 1.e-5F);
}

/// @brief Check opposing changes in radius.
/// @details Check both current radii against their neutral values.
/// @param flex Flexed leg measurements.
/// @param rest Reference measurements.
void checkRadius(const Tissues& flex, const Tissues& rest)
{
    EXPECT_GT(flex.at(1).radialScale, rest.at(1).radialScale);
    EXPECT_LT(flex.at(0).radialScale, rest.at(0).radialScale);
}

/// @brief Check a muscle against its own reference path.
/// @details Compare volume, origin and insertion after knee flexion.
/// @param bind Reference rig.
/// @param bent Flexed rig.
/// @param rest Rest measurements.
/// @param flex Current measurements.
/// @param i Path to inspect.
void checkPath(
    const orion::Skeleton& bind, const orion::Skeleton& bent, const Tissues& rest, const Tissues& flex, std::size_t i)
{
    const orion::MusclePose& muscle = flex.at(i);
    EXPECT_NEAR(muscle.length * muscle.radialScale * muscle.radialScale, rest.at(i).length, 1.e-5F);
    constexpr std::array origins { Pelvis, Pelvis, Hip, Knee };
    const Joint origin = origins.at(i);
    const Point local  = rest.at(i).points.front() - bind.position(origin);
    EXPECT_NEAR(
        glm::distance(muscle.points.front(), bent.position(origin) + bent.orientation(origin) * local), 0, 1.e-5F);
    EXPECT_GT(glm::distance(muscle.points.back(), rest.at(i).points.back()), .01F);
}

/// @brief Measure a local hinge angle about the lateral axis.
/// @details Cancel all ancestor rotations before measuring elevation.
/// @param pose Leg at the requested pose.
/// @param joint Hinge to inspect.
/// @return Change from the bind angle in degrees, positive for extension.
float bend(const orion::Skeleton& pose, std::size_t joint)
{
    const std::optional<std::size_t> parent = pose.parent(joint);
    if (!parent) {
        throw std::logic_error("A hinge needs a parent");
    }
    const Point ray     = pose.orientation(joint) * (-posterior);
    const Point upwards = pose.orientation(*parent) * vertical;
    const Point front   = pose.orientation(*parent) * (-posterior);
    return glm::degrees(std::atan2(glm::dot(ray, upwards), glm::dot(ray, front)));
}

/// @brief Check anatomical angles independently of the control bounds.
/// @details The reference offsets come from the long axes of the atlas bones in the sagittal plane.
/// @param pose Posed leg.
/// @param first Expected hallux angle in degrees.
/// @param lesser Expected angle for the four smaller toes in degrees.
void checkBases(const orion::Skeleton& pose, float first, float lesser)
{
    constexpr std::array reference { 21.2F, 17.F, 18.1F, 11.4F, 12.6F };
    for (std::size_t i = Hallux; i <= Fifth; ++i) {
        EXPECT_NEAR(reference.at(i - Hallux) + bend(pose, i), (i == Hallux ? first : lesser), .1F) << i;
    }
}
}

/// @brief Drive the toe control past both limits.
/// @details The angle starts at the atlas value. The ankle and hip orientations must have no effect on the limits.
TEST(LegControls, ToeBaseAngles)
{
    constexpr float firstDown = -45;
    constexpr float firstUp   = 70;
    constexpr float others    = 40;
    constexpr unsigned toeKey = 32;
    Settings state;
    const orion::Skeleton bind = bindRig();
    update(state, { .input = { }, .time = 0, .controls = { .actions = toeKey } });
    orion::Step tick { .input = -lateral, .time = 0, .controls = { .fast = true } };
    hold(state, tick);
    checkBases(articulate(bind, state.angles), firstDown, -others);
    tick.input = lateral;
    hold(state, tick);
    checkBases(articulate(bind, state.angles), firstUp, others);
}

/// @brief Verify the number of articulated toe segments.
/// @details Two phalanges on the hallux and three on each lesser toe require fourteen bone frames.
TEST(LegBones, ToePhalanges)
{
    const orion::Skeleton bind = bindRig();
    for (const Joint tip : { SecondTip, ThirdTip, FourthTip, FifthTip }) {
        EXPECT_EQ(bind.parent(tip), SecondMiddle + (tip - SecondTip));
    }
    constexpr std::size_t phalanges = 14;
    EXPECT_EQ(Count - Hallux, phalanges);
}

/// @brief Sweep all six axes in both directions.
/// @details Check isolation, clamping, release and simultaneous reset.
TEST(LegControls, IndependentAxesAndReset)
{
    Settings state;
    for (std::size_t i = 0; i < high.size(); ++i) {
        sweep(state, i);
    }
    constexpr unsigned resetKey = 64;
    update(state, { .input = Point(1), .time = 0, .controls = { .actions = resetKey } });
    EXPECT_EQ(state.angles, Settings { }.angles);
}

/// @brief Check the local patella path and the five toe pivots.
/// @details Hip movement must preserve segment lengths and cannot translate the pelvis.
TEST(LegBones, KneeTrackingAndLengths)
{
    const orion::Skeleton bind = bindRig();
    const orion::Skeleton bent = articulate(bind, { 0, 0, 0, 90, 0, 0 });
    const orion::Skeleton pose = articulate(bind, high);
    checkPatella(bind, bent);
    EXPECT_LT(glm::distance(pose.position(Hip), bind.position(Hip)), 1.e-6F);
    for (const std::size_t index : { Knee, Ankle, Hallux, Second, Third, Fourth, Fifth }) {
        checkLength(bind, pose, index);
    }
}
/// @brief Check the orientation of the toes and hip.
/// @details Separate sideways movement from rotation and forward motion.
TEST(LegBones, IndependentHipAxesAndToes)
{
    const orion::Skeleton bind    = bindRig();
    const orion::Skeleton side    = articulate(bind, { 0, 30, 0, 0, 0, 0 });
    const orion::Skeleton turn    = articulate(bind, { 0, 0, 30, 0, 0, 0 });
    const orion::Skeleton forward = articulate(bind, { 30, 0, 0, 0, 0, 0 });
    EXPECT_GT(glm::dot(side.position(Knee) - bind.position(Knee), lateral), .18F);
    EXPECT_LT(glm::dot(forward.position(Knee) - bind.position(Knee), posterior), -.18F);
    EXPECT_LT(glm::dot(turn.orientation(Ankle) * (-posterior), lateral), -.4F);
    const orion::Skeleton toes = articulate(bind, { 0, 0, 0, 0, 0, 35 });
    EXPECT_NEAR(glm::distance(toes.position(Ankle), bind.position(Ankle)), 0, 1.e-6F);
    EXPECT_GT(glm::dot((toes.orientation(Hallux) * Point(0, 0, -1)), vertical), .4F);
    EXPECT_GT(glm::dot((toes.orientation(Fifth) * Point(0, 0, -1)), vertical), .4F);
}

/// @brief Compare opposing muscle paths across a knee bend.
/// @details Check both attachments and the cylindrical volume estimate.
TEST(LegMuscles, OpposingDeformation)
{
    const orion::Skeleton bind = bindRig();
    const Paths paths          = attachments(bind);
    const Tissues rest         = measure(paths, bind);
    const orion::Skeleton bent = articulate(bind, { 0, 0, 0, 80, 0, 0 });
    const Tissues flex         = measure(paths, bent);
    EXPECT_GT(flex.at(0).length, rest.at(0).length);
    EXPECT_LT(flex.at(1).length, rest.at(1).length);
    checkRadius(flex, rest);
    for (std::size_t i = 0; i < flex.size(); ++i) {
        checkPath(bind, bent, rest, flex, i);
    }
}
/// @brief Reject a non-finite joint command.
/// @details The neutral rig stays usable.
TEST(LegControls, RejectInvalidCommand)
{
    const orion::Skeleton bind = bindRig();
    Angles invalid             = high;
    invalid.front()            = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(articulate(bind, invalid), std::invalid_argument);
    EXPECT_NO_THROW(articulate(bind, low));
}

namespace {
/// @brief Find a visible anatomical surface.
/// @details Return an empty handle when the layer is hidden.
/// @param world Live simulation.
/// @param name Surface key.
/// @return Shared mesh or an empty handle.
orion::Mesh layer(const orion::World& world, const std::string& name)
{
    for (const auto& [identifier, entity] : world.entities()) {
        if ((entity.surface.has_value()) && (world.visible(identifier))) {
            if (entity.surface->key == name) {
                return entity.surface->mesh;
            }
        }
    }
    return { };
}
/// @brief Compare a shared skin vertex.
/// @details Exact shared position.
using Key = std::array<float, corners>;
/// @brief Collect all neighbours from the triangle edges.
/// @details Each directed edge must occur once.
using Graph = std::map<Key, std::set<Key>>;

/// @brief Check that the surface has a single component.
/// @details Visit each vertex through the edges that start there.
/// @param graph Surface adjacency.
/// @return Number of reachable points.
std::size_t reachable(const Graph& graph)
{
    std::vector<Key> queue { graph.begin()->first };
    std::set<Key> seen;
    while (!queue.empty()) {
        const Key point = queue.back();
        queue.pop_back();
        if (seen.insert(point).second) {
            const std::set<Key>& links = graph.at(point);
            queue.insert(queue.end(), links.begin(), links.end());
        }
    }
    return seen.size();
}

/// @brief Check the winding and multiplicity of each edge.
/// @details Every directed edge has a reverse edge and two distinct endpoints.
/// @param graph Surface adjacency.
/// @return True for a closed surface with consistent orientation.
bool paired(const Graph& graph)
{
    for (const auto& [point, links] : graph) {
        for (const Key& neighbour : links) {
            if ((point == neighbour) || !graph.at(neighbour).contains(point)) {
                return false;
            }
        }
    }
    return true;
}

/// @brief Get an exact position key.
/// @details Preserve the original single precision coordinates.
/// @param point Position in metres.
/// @return Comparable key.
Key key(Point point)
{
    return { glm::dot(point, lateral), glm::dot(point, vertical), glm::dot(point, posterior) };
}

/// @brief Verify the topology of the shell.
/// @details Each edge occurs in both directions. The Euler characteristic is two.
/// @param graph Edge neighbours.
/// @param count Total corner count.
void checkTopology(const Graph& graph, std::size_t count)
{
    EXPECT_TRUE(paired(graph));
    EXPECT_EQ(reachable(graph), graph.size());
    EXPECT_EQ(graph.size() + (count / corners), (count / 2) + 2);
}

/// @brief Check a closed and connected skin.
/// @details Verify edge pairing, connectedness and the Euler characteristic.
/// @param mesh Skin surface.
void checkShell(const Corners& mesh)
{
    ASSERT_FALSE(mesh.empty());
    Graph graph;
    std::size_t repeats = 0;
    for (std::size_t i = 0; i < mesh.size(); ++i) {
        const std::size_t next = i - (i % corners) + ((i + 1) % corners);
        if (!graph[key(mesh.at(i).position)].insert(key(mesh.at(next).position)).second) {
            ++repeats;
        }
    }
    EXPECT_EQ(repeats, 0U);
    checkTopology(graph, mesh.size());
}

/// @brief Measure muscle displacement on a rendered layer.
/// @details Keep all transforms fixed while disabling only the radial response.
/// @param surface Atlas layer.
/// @param pose Bent rig.
/// @param tissues Posed paths.
/// @return Peak displacement in metres.
float movement(const Layer& surface, const orion::Skeleton& pose, Tissues tissues)
{
    const orion::Mesh active = surface.render(pose, tissues);
    for (orion::MusclePose& muscle : tissues) {
        muscle.radialScale = 1;
    }
    const orion::Mesh passive = surface.render(pose, tissues);
    float peak                = 0;
    for (std::size_t i = 0; i < active->size(); ++i) {
        peak = std::max(peak, glm::distance(active->at(i).position, passive->at(i).position));
    }
    return peak;
}

/// @brief Transform one atlas point by the motion of its bone.
/// @details The reference frames have identity orientation.
/// @param bind Neutral rig.
/// @param pose Posed rig.
/// @param joint Bone index.
/// @param point Reference point in metres.
/// @return Expected point in the posed rig.
Point follow(const orion::Skeleton& bind, const orion::Skeleton& pose, Joint joint, Point point)
{
    return pose.position(joint) + pose.orientation(joint) * (point - bind.position(joint));
}

/// @brief Check one hinge throughout the curl.
/// @details Confirm segment length and recovery from flexion.
/// @param bind Neutral skeleton.
/// @param joint Hinge to inspect.
void checkCurl(const orion::Skeleton& bind, Joint joint)
{
    const orion::Skeleton curled  = articulate(bind, low);
    const orion::Skeleton lifted  = articulate(bind, high);
    const orion::Skeleton partial = articulate(bind, { 0, 0, 0, 0, 0, -30 });
    checkLength(bind, curled, joint);
    checkLength(bind, lifted, joint);
    EXPECT_LT(bend(curled, joint), bend(partial, joint));
    EXPECT_LT(bend(partial, joint), 0);
    EXPECT_GE(bend(lifted, joint), -.001F);
}

/// @brief Check the smaller toe hinges against their anatomical parents.
/// @details Test the hallux and each three-part chain separately.
/// @param bind Neutral rig.
/// @param toe Digit to inspect.
void checkDigit(const orion::Skeleton& bind, const Digit& toe)
{
    EXPECT_EQ(bind.parent(toe.base), Ankle);
    EXPECT_EQ(bind.parent(toe.next), toe.base);
    checkLength(bind, articulate(bind, low), toe.base);
    checkCurl(bind, toe.next);
    if (toe.next != toe.tip) {
        checkCurl(bind, toe.tip);
    }
}

/// @brief Look up the posed location of each bone vertex.
/// @details Use exact atlas positions as the common key.
using Positions = std::map<Key, Point>;

/// @brief Locate each bone corner on the rendered layer.
/// @details Preserve the correspondence with the original atlas surfaces.
/// @param layer Bone layer.
/// @param pose Skeleton to inspect.
/// @return Map from reference to posed positions.
Positions bonePoints(const Layer& layer, const orion::Skeleton& pose)
{
    const orion::Mesh mesh = layer.render(pose, { });
    Positions points;
    for (std::size_t i = 0; i < mesh->size(); ++i) {
        points.emplace(key(layer.rest()->at(i).position), mesh->at(i).position);
    }
    return points;
}

/// @brief Measure a shaft between two atlas landmarks.
/// @details The landmark pairs follow the principal axes of the two bones in the sagittal plane.
/// @param points Posed surface vertices.
/// @param start Proximal landmark in metres.
/// @param end Distal landmark in metres.
/// @return Elevation in degrees.
float elevation(const Positions& points, Key start, Key end)
{
    const Point ray = points.at(end) - points.at(start);
    return glm::degrees(std::atan2(glm::dot(ray, vertical), -glm::dot(ray, posterior)));
}

/// @brief Measure the hallux relative to the first metatarsal on the visible mesh.
/// @details The landmarks approximate the principal axes to within half a degree.
/// @param points Posed surface vertices.
/// @return Angle at the toe base in degrees.
float halluxAngle(const Positions& points)
{
    const float foot = elevation(points, { .0623768F, .0434962F, -.0369581F }, { .0604579F, .0208559F, -.0794547F });
    const float toe  = elevation(points, { .063267F, .0253629F, -.0838367F }, { .0753524F, .02181F, -.112269F });
    return toe - foot;
}

/// @brief Read one phalanx from the source atlas.
/// @details A missing asset fails the test.
/// @param name File stem.
/// @return Triangle corners.
orion::Mesh phalanx(const std::string& name)
{
    const std::filesystem::path atlas = std::filesystem::path(__FILE__).parent_path() / "atlas";
    std::ifstream file(atlas / (name + ".obj"));
    const orion::Mesh part = orion::readObj(file);
    EXPECT_FALSE(part->empty());
    return part;
}

/// @brief Check the rigid placement of every phalanx.
/// @details Read the source triangles independently of the display layer bindings.
/// @param bind Reference rig.
/// @param pose Current rig.
/// @param points Visible vertices.
void checkPhalanges(const orion::Skeleton& bind, const orion::Skeleton& pose, const Positions& points)
{
    constexpr std::array names { "First", "Second", "Third", "Fourth", "Fifth", "SecondMiddle", "ThirdMiddle",
        "FourthMiddle", "FifthMiddle", "FirstTip", "SecondTip", "ThirdTip", "FourthTip", "FifthTip" };
    for (std::size_t i = 0; i < names.size(); ++i) {
        const orion::Mesh part = phalanx(names.at(i));
        float error            = 0;
        for (const orion::Vertex& vertex : *part) {
            const Point expected = follow(bind, pose, static_cast<Joint>(Hallux + i), vertex.position);
            error                = std::max(error, glm::distance(expected, points.at(key(vertex.position))));
        }
        EXPECT_LT(error, 1.e-5F) << names.at(i);
    }
}

/// @brief Partition a surface into local groups of triangles.
/// @details Each triangle belongs to a single group. The collision query still compares every pair of groups.
using Patches = std::vector<orion::CollisionSurface>;

/// @brief Isolate the forefoot triangles in the rest frame.
/// @details Use the most posterior toe base and the ankle height. Include the full transition into the foot.
/// @param bind Atlas rig.
/// @param surface Surface in the bind pose.
/// @param posed Corresponding surface after articulation.
/// @return Triangle groups in the current pose.
Patches forefoot(const orion::Skeleton& bind, const Corners& surface, const Corners& posed)
{
    std::map<std::pair<int, int>, Corners> groups;
    constexpr float pitch = .012F;
    const float height    = glm::dot(bind.position(Ankle), vertical);
    const float back      = glm::dot(bind.position(Fifth), posterior) + .025F;
    for (std::size_t i = 0; i < surface.size(); i += corners) {
        const Point point = surface.at(i).position;
        const float depth = glm::dot(point, posterior);
        if ((depth < back) && (glm::dot(point, vertical) < height)) {
            const int column = static_cast<int>(glm::dot(point, lateral) / pitch);
            const int row    = static_cast<int>(depth / pitch);
            Corners& patch   = groups[{ column, row }];
            for (std::size_t j = 0; j < corners; ++j) {
                patch.push_back(posed.at(i + j));
            }
        }
    }
    Patches result;
    for (auto& [cell, triangles] : groups) {
        result.emplace_back(std::make_shared<Corners>(std::move(triangles)));
    }
    return result;
}

/// @brief Test every pair of triangle groups.
/// @details An empty surface indicates that the test setup is invalid.
/// @param left First surface.
/// @param right Second surface or the first surface again.
/// @return True for a transverse crossing.
bool crosses(const Patches& left, const Patches& right)
{
    if (left.empty() || right.empty()) {
        throw std::logic_error("Missing forefoot surface");
    }
    for (const orion::CollisionSurface& patch : left) {
        for (const orion::CollisionSurface& other : right) {
            if (patch.crosses(other)) {
                return true;
            }
        }
    }
    return false;
}

/// @brief Compare each toe pad with the transform of its distal phalanx.
/// @details Sample the free end of the pad beyond the distal joint.
/// @param bind Atlas rig.
/// @param pose Current rig.
/// @param rest Reference surface.
/// @param posed Surface after articulation.
void checkPads(const orion::Skeleton& bind, const orion::Skeleton& pose, const Corners& rest, const Corners& posed)
{
    for (const Digit& toe : digits) {
        constexpr float length               = 2.6F;
        const Point end                      = bind.position(toe.tip) - (length * toe.radius * posterior);
        const Corners::const_iterator sample = std::ranges::min_element(
            rest, { }, [end](const orion::Vertex& vertex) { return glm::distance(vertex.position, end); });
        const std::size_t index = static_cast<std::size_t>(sample - rest.begin());
        const Point expected    = follow(bind, pose, toe.tip, sample->position);
        EXPECT_LT(glm::distance(expected, posed.at(index).position), .002F) << toe.tip;
    }
}
}

/// @brief Inspect the motion of the phalanges beneath the skin.
/// @details Compare the proximal and distal chains in a composed leg pose.
TEST(LegBones, ToeChains)
{
    const orion::Skeleton bind = bindRig();
    for (const Digit& toe : digits) {
        checkDigit(bind, toe);
    }
}

/// @brief Measure the curl on both types of digit.
/// @details The smaller toes divide the curl between two hinges.
TEST(LegBones, ToeCurl)
{
    const orion::Skeleton curled = articulate(bindRig(), low);
    EXPECT_NEAR(bend(curled, HalluxTip), -42, .01F);
    EXPECT_NEAR(bend(curled, SecondMiddle), -29, .01F);
    EXPECT_NEAR(bend(curled, SecondTip), -20, .01F);
}

/// @brief Check independent stops on the distal hinge.
/// @details The small lift used by the pose control must stay inside the full hinge limits.
TEST(LegBones, ToeHingeStops)
{
    orion::Skeleton pose = bindRig();
    EXPECT_NEAR(bend(articulate(pose, high), FifthTip), 5, .01F);
    constexpr float excess = 2;
    pose.rotate(FifthTip, glm::angleAxis(excess, lateral));
    EXPECT_NEAR(bend(pose, FifthTip), 10, .01F);
    pose.rotate(FifthTip, glm::angleAxis(-excess, lateral));
    EXPECT_NEAR(bend(pose, FifthTip), -60, .01F);
}

/// @brief Measure anatomical limits on the rendered phalanges.
/// @details Isolate the toes and compare visible shaft angles at both stops and at rest.
TEST(LegBones, ToeSurfaces)
{
    const orion::Skeleton bind = bindRig();
    const Layer bones(bind, View::Bones);
    EXPECT_NEAR(halluxAngle(bonePoints(bones, bind)), 21.2F, .5F);
    for (const float travel : { low.back(), high.back() }) {
        const orion::Skeleton pose = articulate(bind, { 0, 0, 0, 0, 0, travel });
        const Positions points     = bonePoints(bones, pose);
        EXPECT_NEAR(halluxAngle(points), (travel < 0 ? -45 : 70), .5F);
        checkPhalanges(bind, pose, points);
    }
}

namespace {
/// @brief Check a skin snapshot for surface crossings.
/// @details Compare both the skin against itself and the bones against the skin.
/// @param cover Skin triangles.
/// @param inside Bone triangles.
/// @param angle Toe travel from rest in degrees.
void checkClearance(const Patches& cover, const Patches& inside, float angle)
{
    EXPECT_FALSE(crosses(cover, cover)) << angle;
    EXPECT_FALSE(crosses(cover, inside)) << angle;
}
}

/// @brief Inspect the skin between the toes through a full curl and lift.
/// @details Detect transverse crossings within the skin and against the bone triangles.
TEST(LegLayers, ToeClearance)
{
    const orion::Skeleton bind = bindRig();
    const Layer bones(bind, View::Bones);
    const Layer skin(bind, View::Skin);
    const Paths paths = attachments(bind);
    constexpr std::array travel { low.back(), -57.F, -43.F, -25.F, 0.F, 20.F, 24.F, 35.F, 42.F, high.back() };
    for (const float angle : travel) {
        const orion::Skeleton pose = articulate(bind, { 0, 0, 0, 0, 0, angle });
        const Tissues tissues      = measure(paths, pose);
        const orion::Mesh surface  = skin.render(pose, tissues);
        const Patches cover        = forefoot(bind, *skin.rest(), *surface);
        const Patches inside       = forefoot(bind, *bones.rest(), *bones.render(pose, tissues));
        checkClearance(cover, inside, angle);
        checkPads(bind, pose, *skin.rest(), *surface);
    }
}

/// @brief Confirm that attachment changes reach the visible surfaces.
/// @details Both soft layers must respond. The bones must stay rigid.
TEST(LegMuscles, RadialResponseReachesSkin)
{
    const orion::Skeleton bind = bindRig();
    const orion::Skeleton bent = articulate(bind, { 0, 0, 0, 110, -30, 0 });
    const Tissues flex         = measure(attachments(bind), bent);
    EXPECT_GT(movement(Layer(bind, View::Muscles), bent, flex), .001F);
    EXPECT_GT(movement(Layer(bind, View::Skin), bent, flex), .001F);
    EXPECT_FLOAT_EQ(movement(Layer(bind, View::Bones), bent, flex), 0);
}

/// @brief Check the skin at both sets of joint limits.
/// @details Inspect the actual triangles at full flexion and extension.
TEST(LegLayers, ClosedAtLimits)
{
    const orion::Skeleton bind = bindRig();
    const Paths paths          = attachments(bind);
    const Layer skin(bind, View::Skin);
    for (const Angles& angles : { low, high }) {
        const orion::Skeleton pose = articulate(bind, angles);
        checkShell(*skin.render(pose, measure(paths, pose)));
    }
}

/// @brief Inspect the same pose through all display layers.
/// @details Compare immutable mesh handles and check the bent skin topology after an edit.
TEST(LegLayers, FreePoseAndContinuity)
{
    orion::Registry registry;
    install(registry);
    orion::Simulation sim;
    sim.play(orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "LegStudy.world", registry), registry);
    sim.advance(orion::Step::seconds, { });
    const orion::Mesh muscles = layer(sim.world(), "legMuscles");
    const orion::Mesh labels  = layer(sim.world(), "legLabels");
    ASSERT_TRUE(labels);
    ASSERT_TRUE(muscles);
    const orion::Mesh bones = layer(sim.world(), "legBones");
    ASSERT_TRUE(bones);
    sim.advance(orion::Step::seconds, { 0, 1, 0 });
    EXPECT_FALSE(layer(sim.world(), "legMuscles"));
    EXPECT_EQ(bones, layer(sim.world(), "legBones"));
    sim.advance(orion::Step::seconds, { 0, 1, 0 });
    EXPECT_EQ(bones, layer(sim.world(), "legBones"));
    sim.advance(orion::Step::seconds, { });
    sim.advance(orion::Step::seconds, { 0, 1, 0 });
    const orion::Mesh skin = layer(sim.world(), "legSkin");
    ASSERT_TRUE(skin);
    sim.advance(orion::Step::seconds, { });
    sim.advance(orion::Step::seconds, { 0, -1, 0 });
    EXPECT_EQ(bones, layer(sim.world(), "legBones"));
    sim.advance(orion::Step::seconds, { });
    sim.advance(orion::Step::seconds, { 0, 1, 0 });
    EXPECT_EQ(skin, layer(sim.world(), "legSkin"));
    checkShell(*skin);
    sim.advance(orion::Step::seconds, { 1, 0, 0 }, { .actions = kneeKey });
    const orion::Mesh changed = layer(sim.world(), "legSkin");
    ASSERT_TRUE(changed);
    EXPECT_NE(skin, changed);
    EXPECT_EQ(labels, layer(sim.world(), "legLabels"));
    checkShell(*changed);
    sim.advance(orion::Step::seconds, { 0, 1, 0 });
    ASSERT_TRUE(layer(sim.world(), "legMuscles"));
    EXPECT_NE(muscles, layer(sim.world(), "legMuscles"));
}
}
