#include <algorithm>
#include <array>
#include <cstddef>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <orion/Attachment.h>
#include <orion/Collision.h>
#include <orion/Muscle.h>
#include <orion/Simulation.h>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
constexpr glm::vec3 east { 1, 0, 0 }; ///< Reference axis.
constexpr glm::vec3 north { 0, 1, 0 }; ///< Route side.
constexpr float half      = .5F; ///< Intermediate weight.
constexpr float tolerance = 1.e-5F; ///< Geometric tolerance in metres.

/// @brief Check an invalid input without masking other exceptions.
/// @details Propagate any failure unrelated to the argument.
/// @tparam Operation Callable type.
/// @param operation Action to attempt.
/// @return True for an argument rejection.
template <class Operation> bool rejected(const Operation& operation)
{
    try {
        operation();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

/// @brief Compute the smallest distance along a polyline.
/// @details Use segment interiors as well as the endpoints.
/// @param points Ordered path in metres.
/// @param centre Centre of the wrapping guide.
/// @return Minimum distance in metres.
float clearance(const std::vector<glm::vec3>& points, glm::vec3 centre)
{
    float nearest = std::numeric_limits<float>::infinity();
    for (std::size_t i = 1; i < points.size(); ++i) {
        const glm::vec3 start = points.at(i - 1) - centre;
        const glm::vec3 edge  = points.at(i) - points.at(i - 1);
        const float fraction  = std::clamp(-glm::dot(start, edge) / glm::dot(edge, edge), 0.F, 1.F);
        nearest               = std::min(nearest, glm::length(start + edge * fraction));
    }
    return nearest;
}
}

/// @brief A surface sample follows the joint around its own pivot.
/// @details A partial constraint interpolates between the target and the free sample.
TEST(MuscleAttachments, MovingSite)
{
    Skeleton pose({ Joint { }, Joint { .parent = 0, .offset = north } });
    const glm::vec3 pivot = pose.position(1);
    constexpr float turn  = 1.5707963F;
    pose.rotate(1, glm::angleAxis(turn, glm::vec3(0, 0, 1)));
    const MuscleSite site { .joint = 1, .offset = east };
    const glm::vec3 target = pivot + north;
    EXPECT_LT(glm::distance(attach(pose, site, east, 1), target), tolerance);
    EXPECT_LT(glm::distance(attach(pose, site, east, half), half * (target + east)), tolerance);
    EXPECT_EQ(attach(pose, site, east, 0), east);
}

/// @brief Reject invalid weights.
/// @details Never extrapolate through the attachment.
TEST(MuscleAttachments, InvalidWeight)
{
    const Skeleton pose({ Joint { } });
    const auto invalid = [&]() { return attach(pose, { .joint = 0 }, east, 2); };
    EXPECT_TRUE(rejected(invalid));
}

/// @brief Check both sides of the same bone face.
/// @details A separated triangle must remain unchanged after contact resolution.
TEST(BoneContact, SignedGap)
{
    const BoneSurface bone(Registry().mesh("Cube"));
    const glm::vec3 inside = half * half * east;
    EXPECT_LT(bone.sample(inside).gap, 0);
    EXPECT_GT(bone.sample(east).gap, 0);
    std::vector<glm::vec3> vertices { east, east + north, east + glm::vec3(0, 0, 1) };
    const std::vector<glm::vec3> before = vertices;
    constexpr std::array<std::size_t, 3> face { 0, 1, 2 };
    bone.separate(vertices, face, 0);
    EXPECT_EQ(vertices, before);
}

/// @brief Project a penetrating triangle and preserve its shared indices.
/// @details A second pass on the same bone must keep all points outside.
TEST(BoneContact, ProjectInside)
{
    const BoneSurface bone(Registry().mesh("Cube"));
    constexpr float margin = .01F;
    std::vector<glm::vec3> vertices { half * half * east, east + north, east + glm::vec3(0, 0, 1) };
    constexpr std::array<std::size_t, 3> face { 0, 1, 2 };
    bone.separate(vertices, face, margin);
    EXPECT_GE(bone.sample(vertices.front()).gap, margin - tolerance);
    EXPECT_EQ(vertices.back(), east + glm::vec3(0, 0, 1));
}

namespace {
/// @brief Make a collision surface from an expanded list of positions.
/// @details Copy every sample into a temporary mesh.
/// @param points Triangle positions in metres.
/// @return Surface in the original frame.
CollisionSurface triangleSurface(const std::vector<glm::vec3>& points)
{
    auto mesh = std::make_shared<std::vector<Vertex>>();
    for (const glm::vec3 point : points) {
        mesh->push_back({ .position = point, .normal = east });
    }
    return CollisionSurface(mesh);
}
}

/// @brief Resolve a crossing with all three samples outside the bone.
/// @details A test of signed vertex gaps alone would miss this face.
TEST(BoneContact, CrossingEdges)
{
    const Mesh cube = Registry().mesh("Cube");
    const BoneSurface bone(cube);
    const CollisionSurface surface(cube);
    std::vector<glm::vec3> points { -east, east, north };
    const auto outside = [&](const glm::vec3& point) { return bone.sample(point).gap > 0; };
    ASSERT_TRUE(std::ranges::all_of(points, outside));
    ASSERT_TRUE(surface.crosses(triangleSurface(points)));
    constexpr std::array<std::size_t, 3> indices { 0, 1, 2 };
    bone.separate(points, indices, tolerance);
    EXPECT_FALSE(surface.crosses(triangleSurface(points)));
}

/// @brief Check that the indexed crossing query detects an unresolved face.
/// @details Reverse the winding and retain an independent clear control.
TEST(BoneContact, Residual)
{
    const BoneSurface bone(Registry().mesh("Cube"));
    const std::vector<glm::vec3> points { -east, east, north, east + north };
    constexpr std::array<std::size_t, 3> across { 2, 1, 0 };
    constexpr std::array<std::size_t, 3> clear { 1, 3, 2 };
    EXPECT_TRUE(bone.crosses(points, across));
    EXPECT_FALSE(bone.crosses(points, clear));
}

/// @brief Validate the whole input before applying contact.
/// @details Out of range triangle indices must not change even an interior sample.
TEST(BoneContact, InvalidTopology)
{
    const BoneSurface bone(Registry().mesh("Cube"));
    std::vector<glm::vec3> points { half * half * east, east, north };
    const std::vector<glm::vec3> before = points;
    constexpr std::array<std::size_t, 3> beyond { 0, 1, 3 };
    const auto invalid = [&]() { bone.separate(points, beyond, 0); };
    EXPECT_TRUE(rejected(invalid));
    EXPECT_EQ(points, before);
}

/// @brief Reject an absent surface.
/// @details A contact query requires a reference exterior.
TEST(BoneContact, RejectMissing)
{
    const auto invalid = []() { return BoneSurface({ }); };
    EXPECT_TRUE(rejected(invalid));
}

/// @brief Check tangent routing with an ambiguous diameter.
/// @details Preserve the endpoints and use the specified side.
TEST(TendonWrapping, Diameter)
{
    constexpr glm::vec3 centre(3, 2, 1);
    const glm::vec3 start             = centre - 2.F * east;
    const glm::vec3 end               = centre + 2.F * east;
    const std::vector<glm::vec3> path = wrapTendon(start, end, { .centre = centre, .radius = 1, .side = north });
    ASSERT_GT(path.size(), 2U);
    EXPECT_EQ(path.front(), start);
    EXPECT_EQ(path.back(), end);
    EXPECT_GE(clearance(path, centre), 1.F - tolerance);
    EXPECT_GT(glm::dot(path.at(1) - centre, north), 0);
}

/// @brief Keep a clear tendon straight and reject internal endpoints.
/// @details Touching a guide does not require a detour.
TEST(TendonWrapping, ClearAndInvalid)
{
    const TendonGuide guide { .centre = { }, .radius = 1, .side = north };
    const std::vector<glm::vec3> straight { north - east, north + east };
    EXPECT_EQ(wrapTendon(straight.front(), straight.back(), guide), straight);
    const auto invalid = [&]() { return wrapTendon({ }, east + east, guide); };
    EXPECT_TRUE(rejected(invalid));
}

/// @brief Check the clearances of an oblique wrap.
/// @details Both tangent segments must remain outside the obstacle.
TEST(TendonWrapping, Offset)
{
    const TendonGuide guide { .centre = { }, .radius = 1, .side = north };
    const std::vector<glm::vec3> around = wrapTendon(half * north - east, half * north + east, guide);
    EXPECT_GT(around.size(), 2U);
    EXPECT_GE(clearance(around, { }), 1.F - tolerance);
    const auto invalid = [&]() { return wrapTendon(-east, east, { .centre = { }, .radius = 0, .side = north }); };
    EXPECT_TRUE(rejected(invalid));
}
}
