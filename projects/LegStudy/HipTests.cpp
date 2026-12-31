#include "Geometry.h"
#include "Hip.h"
#include "Leg.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>
#include <map>
#include <memory>
#include <orion/Collision.h>
#include <orion/Deformation.h>
#include <orion/Desktop.h>
#include <orion/Project.h>
#include <orion/Renderer.h>
#include <orion/Simulation.h>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <ranges>
#include <string_view>
#include <vector>

namespace LegStudy {
namespace {
constexpr Angles reported { 39, -15, 22, 12, -8, 0 }; ///< Player pose from the medial view.

/// @brief Read an independent reference mesh.
/// @details Use the authored triangles in the bind frame.
/// @param name Name of the atlas file.
/// @return Rest mesh in metres.
orion::Mesh reference(std::string_view name)
{
    std::ifstream input(std::filesystem::path(__FILE__).parent_path() / "atlas" / name);
    return orion::readObj(input);
}

/// @brief Find one source surface in the rest geometry.
/// @details Match vertex positions in source order. A partial match cannot identify an attachment.
/// @param layer Full rest mesh.
/// @param source Individual surface.
/// @return Offset of the first corner or the mesh size on failure.
std::size_t locate(const orion::Mesh& layer, const orion::Mesh& source)
{
    const std::ranges::subrange<Corners::const_iterator> found = std::ranges::search(
        *layer, *source, std::ranges::equal_to { }, &orion::Vertex::position, &orion::Vertex::position);
    return static_cast<std::size_t>(found.begin() - layer->begin());
}

/// @brief Measure the closest sample in the hamstring group.
/// @details The reference marker is a path endpoint, independent of the skin weights.
/// @param rest Reference layer.
/// @param mesh Rendered muscles.
/// @param origin Pelvic attachment in metres.
/// @return Nearest distance in metres.
float distanceToOrigin(const orion::Mesh& rest, const orion::Mesh& mesh, Point origin)
{
    const orion::Mesh hamstrings = reference("Hamstrings.obj");
    const std::size_t start      = locate(rest, hamstrings);
    float nearest                = 1;
    for (std::size_t i = 0; i < hamstrings->size(); ++i) {
        nearest = std::min(nearest, glm::distance(mesh->at(start + i).position, origin));
    }
    return nearest;
}
}

/// @brief Check the visible proximal attachment under combined rotations.
/// @details Keep the nearest hamstring sample within the footprint of the origin.
TEST(HipAttachments, StableOrigin)
{
    const orion::Skeleton bind = bindRig();
    const Layer muscles(bind, View::Muscles);
    const Paths paths  = attachments(bind);
    const Point origin = measure(paths, bind).at(1).points.front();
    constexpr std::array poses { Angles { }, reported, Angles { 30, 10, -12, 30, 0, 0 }, Angles { 0, 0, 0, 90, 0, 0 } };
    constexpr float footprint = .006F;
    for (const Angles& angles : poses) {
        const orion::Skeleton pose = articulate(bind, angles);
        EXPECT_LT(distanceToOrigin(muscles.rest(), muscles.render(pose, measure(paths, pose)), origin), footprint);
    }
}

namespace {
/// @brief Move the reference femur without using the muscle bindings.
/// @details Apply the rigid bone rotation about the hip centre.
/// @param pose Articulated skeleton.
/// @return Independent contact surface.
orion::CollisionSurface movedFemur(const orion::Skeleton& pose)
{
    auto mesh = std::make_shared<Corners>(*reference("Femur.obj"));
    for (orion::Vertex& vertex : *mesh) {
        vertex.position = pose.position(Hip) + pose.orientation(Hip) * (vertex.position - hipCentre);
    }
    return orion::CollisionSurface(mesh);
}

/// @brief Check the triangular surface for a clearance failure.
/// @details Use the expanded mesh that reaches the player.
/// @param layer Posed layer source.
/// @param bind Neutral pose.
/// @param angles Angles in degrees.
void checkContact(const Layer& layer, const orion::Skeleton& bind, const Angles& angles)
{
    const orion::Skeleton pose = articulate(bind, angles);
    const orion::Mesh mesh     = layer.render(pose, measure(attachments(bind), pose));
    const orion::CollisionSurface tissue(mesh);
    const orion::CollisionSurface pelvis(reference("Pelvis.obj"));
    EXPECT_FALSE(pelvis.crosses(tissue));
    EXPECT_FALSE(movedFemur(pose).crosses(tissue));
}

/// @brief Measure the longest edge in the supplied triangle list.
/// @details Surface reduction can otherwise produce a spike longer than an entire rotator.
/// @param mesh Rotator surface in metres.
/// @return Longest edge in metres.
float longest(const orion::Mesh& mesh)
{
    constexpr std::size_t corners = 3;
    float length                  = 0;
    for (std::size_t i = 0; i < mesh->size(); i += corners) {
        for (std::size_t j = 0; j < corners; ++j) {
            const Point point = mesh->at(i + j).position;
            length            = std::max(length, glm::distance(point, mesh->at(i + ((j + 1) % corners)).position));
        }
    }
    return length;
}
}

/// @brief Verify clearance of the articular surfaces.
/// @details Test the neutral and reported poses with independently transformed triangles.
TEST(HipAttachments, Socket)
{
    const orion::CollisionSurface pelvis(reference("Pelvis.obj"));
    const orion::Skeleton bind = bindRig();
    EXPECT_FALSE(pelvis.crosses(movedFemur(bind)));
    EXPECT_FALSE(pelvis.crosses(movedFemur(articulate(bind, reported))));
}

/// @brief Reject a combined rotation even when all bone surfaces are hidden.
/// @details A subsequent clear request must resume hip motion.
TEST(HipAttachments, BonyStop)
{
    const HipJoint joint;
    const orion::Skeleton bind = bindRig();
    Settings state;
    state.layers.setVisible(View::Bones, false);
    const Angles previous = state.angles;
    state.angles          = low;
    EXPECT_FALSE(joint.accept(articulate(bind, state.angles), state, previous));
    EXPECT_EQ(state.angles, previous);
    EXPECT_TRUE(state.blocked);
    state.angles = reported;
    EXPECT_TRUE(joint.accept(articulate(bind, state.angles), state, previous));
    EXPECT_FALSE(state.blocked);
    EXPECT_EQ(state.angles, reported);
}

namespace {
/// @brief Check a layer with independent collision meshes after a device pass.
/// @details Require a complete pose before building the collision surface.
/// @param mesh Material points expanded into triangles.
/// @param pelvis Reference pelvis.
/// @param femur Rigid femur in the measured pose.
void checkTissue(const orion::Mesh& mesh, const orion::CollisionSurface& pelvis, const orion::CollisionSurface& femur)
{
    ASSERT_TRUE(mesh);
    const orion::CollisionSurface tissue(mesh);
    EXPECT_FALSE(pelvis.crosses(tissue));
    EXPECT_FALSE(femur.crosses(tissue));
}

/// @brief Check rejection before the same binding receives a clear pose.
/// @details The pose traps deep tissue between the pelvis and the femur.
/// @param layer Bound rotators.
/// @param bind Neutral skeleton.
/// @param work Scratch space for this layer.
/// @param device Optional compute device.
void checkTrapped(const Layer& layer, const orion::Skeleton& bind, Work& work, orion::PoseDevice* device)
{
    constexpr Angles compressed { 100, 45, -35, 48, -8, 0 };
    const orion::Skeleton trap = articulate(bind, compressed);
    layer.prepare(trap, measure(attachments(bind), trap), work, device);
    layer.solve(trap, work);
    EXPECT_FALSE(work.accepted);
}
}

/// @brief Check an accelerated contact solve against independent bone surfaces.
/// @details Include the reported medial view and a rejection before recovery on the same binding.
TEST(PoseCompute, ContactClearance)
{
    orion::Desktop desktop("Hip clearance", true);
    orion::Renderer renderer;
    orion::PoseDevice* device  = renderer.poseDevice();
    const orion::Skeleton bind = bindRig();
    const orion::CollisionSurface pelvis(reference("Pelvis.obj"));
    const orion::Skeleton pose          = articulate(bind, reported);
    const orion::CollisionSurface femur = movedFemur(pose);
    for (const View view : { View::Muscles, View::DeepMuscles, View::Tendons }) {
        Work work;
        const Layer layer(bind, view);
        if (view == View::DeepMuscles) {
            checkTrapped(layer, bind, work, device);
        }
        layer.prepare(pose, measure(attachments(bind), pose), work, device);
        layer.solve(pose, work);
        if (work.accepted && (device != nullptr)) {
            layer.normals(work, *device);
        }
        checkTissue(layer.expand(work), pelvis, femur);
    }
}

/// @brief Check the actual triangles at the reported angles and two control poses.
/// @details The independent intersection test permits tangency and rejects transverse faces.
TEST(HipAttachments, PelvicClearance)
{
    const orion::Skeleton bind = bindRig();
    constexpr std::array poses { Angles { }, reported, Angles { 30, 10, -12, 30, 0, 0 } };
    for (const View view : { View::Muscles, View::DeepMuscles, View::Tendons }) {
        const Layer layer(bind, view);
        for (const Angles& angles : poses) {
            checkContact(layer, bind, angles);
        }
    }
}

namespace {
/// @brief Confirm one atlas part belongs to the deep layer.
/// @details Check both membership and maximum edge length.
/// @param name File name.
/// @param deep Deep rest surface.
/// @param superficial Outer rest surface.
void checkRotator(std::string_view name, const orion::Mesh& deep, const orion::Mesh& superficial)
{
    constexpr float resolution = .020F;
    const orion::Mesh source   = reference(name);
    EXPECT_LT(locate(deep, source), deep->size()) << name;
    EXPECT_EQ(locate(superficial, source), superficial->size()) << name;
    EXPECT_LT(longest(source), resolution) << name;
}
}

/// @brief Resolve compression by the moving femur at high flexion.
/// @details The superficial surface must remain available and clear of both bones.
TEST(HipAttachments, CompressedSites)
{
    const orion::Skeleton bind = bindRig();
    const Layer layer(bind, View::Muscles);
    constexpr Angles compressed { 75, 0, 40, 48, -8, 0 };
    checkContact(layer, bind, compressed);
}

/// @brief Refuse to publish a trapped deep muscle.
/// @details The rigid surfaces alone permit this pose. A subsequent valid pose must still succeed.
TEST(HipAttachments, TrappedSurface)
{
    constexpr Angles compressed { 100, 45, -35, 48, -8, 0 };
    const orion::Skeleton bind = bindRig();
    const Layer layer(bind, View::DeepMuscles);
    const Paths paths          = attachments(bind);
    const orion::Skeleton pose = articulate(bind, compressed);
    const orion::CollisionSurface pelvis(reference("Pelvis.obj"));
    ASSERT_FALSE(pelvis.crosses(movedFemur(pose)));
    EXPECT_FALSE(layer.render(pose, measure(paths, pose)));
    checkContact(layer, bind, reported);
}

/// @brief Check each deep rotator against the atlas.
/// @details The named surfaces must occur only in the deep layer.
TEST(HipDissection, SixRotators)
{
    const orion::Skeleton bind    = bindRig();
    const orion::Mesh superficial = Layer(bind, View::Muscles).rest();
    const orion::Mesh deep        = Layer(bind, View::DeepMuscles).rest();
    constexpr std::array names { "Piriformis.obj", "GemellusSuperior.obj", "GemellusInferior.obj",
        "ObturatorExternus.obj", "ObturatorInternus.obj", "QuadratusFemoris.obj" };
    for (const char* name : names) {
        checkRotator(name, deep, superficial);
    }
}

/// @brief Check the reflected tendon route.
/// @details Keep the pelvic entry fixed and move the insertion with the femur.
TEST(HipAttachments, WrappedInsertion)
{
    const orion::Skeleton bind     = bindRig();
    const orion::Skeleton pose     = articulate(bind, reported);
    const std::vector<Point> rest  = obturatorPath(bind);
    const std::vector<Point> moved = obturatorPath(pose);
    const Point tip                = pose.position(Hip) + pose.orientation(Hip) * (rest.back() - bind.position(Hip));

    constexpr std::size_t straightWithGuide = 3;
    constexpr float tolerance               = 1.e-6F;
    ASSERT_GT(rest.size(), straightWithGuide);
    EXPECT_EQ(rest.front(), moved.front());
    EXPECT_GT(glm::distance(rest.back(), moved.back()), tolerance);
    EXPECT_LT(glm::distance(tip, moved.back()), tolerance);
}

namespace {
constexpr std::size_t dimensions = 3; ///< Cartesian coordinates per point.
/// @brief Identify points by the three coordinates in the source file.
/// @details The two pieces share identical vertices along the cut.
using Samples = std::map<std::array<float, dimensions>, Point>;

/// @brief Associate the original samples with current material points.
/// @details Each source must occur in the appropriate layer.
/// @param view Surface to render.
/// @param file Atlas part of interest.
/// @return Map of reference coordinates to deformed positions in metres.
Samples material(View view, std::string_view file)
{
    const orion::Skeleton bind = bindRig();
    const orion::Skeleton pose = articulate(bind, reported);
    const Layer layer(bind, view);
    const orion::Mesh source = reference(file);
    const orion::Mesh posed  = layer.render(pose, measure(attachments(bind), pose));
    const std::size_t start  = locate(layer.rest(), source);
    Samples samples;
    for (std::size_t i = 0; i < source->size(); ++i) {
        const Point point = source->at(i).position;
        samples.emplace(std::array { glm::dot(point, lateral), glm::dot(point, vertical), glm::dot(point, posterior) },
            posed->at(start + i).position);
    }
    return samples;
}
}

/// @brief Keep the tendon attached across independent dissection layers.
/// @details Every common rest sample must agree after flexion and rotation.
TEST(HipDissection, ContinuousTendon)
{
    const Samples body        = material(View::DeepMuscles, "ObturatorInternus.obj");
    const Samples tendon      = material(View::Tendons, "ObturatorTendon.obj");
    constexpr float tolerance = 1.e-5F;
    float gap                 = 0;
    std::size_t matches       = 0;
    for (const auto& [key, position] : tendon) {
        if (body.contains(key)) {
            ++matches;
            gap = std::max(gap, glm::distance(position, body.at(key)));
        }
    }
    EXPECT_GT(matches, 2U);
    EXPECT_LT(gap, tolerance);
}

/// @brief Request a separate deep layer without changing the pose.
/// @details The sixth modified number selects a layer. Repetition hides its surface.
TEST(HipDissection, SeparateDepths)
{
    Settings state;
    constexpr unsigned deep = 32;
    const orion::Step key { .input = { }, .time = 0, .controls = { .fast = true, .actions = deep } };
    update(state, key);
    ASSERT_EQ(state.selected, View::DeepMuscles);
    update(state, key);
    EXPECT_FALSE(state.layers.at(View::DeepMuscles).visible);
    EXPECT_TRUE(state.layers.at(View::Muscles).visible);
}
}
