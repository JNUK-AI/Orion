#include <array>
#include <cmath>
#include <cstddef>
#include <glm/ext/matrix_transform.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>
#include <initializer_list>
#include <limits>
#include <memory>
#include <orion/Collision.h>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
constexpr glm::vec3 east { 1, 0, 0 }; ///< Initial link axis.
constexpr glm::vec3 north { 0, 1, 0 }; ///< Preferred elbow side.
constexpr glm::vec3 front { 0, 0, 1 }; ///< Alternate guide.
constexpr float radius    = .125F; ///< Test body radius in metres.
constexpr float tolerance = .0001F; ///< Test error in metres.
constexpr float spacing   = 2 * radius; ///< Centre distance at contact.

constexpr Capsule horizontal { .start = -east, .end = east, .radius = radius }; ///< Finite bar.

/// @brief Check signed capsule clearance in metres.
/// @details Include point axes, crossed links, parallel axes and endpoint contact.
TEST(CapsuleContact, FiniteSegments)
{
    const Capsule vertical { .start = -north, .end = north, .radius = radius };
    EXPECT_NEAR(capsuleGap(horizontal, vertical), -spacing, tolerance);
    const Capsule tangent { .start = east + (north * spacing), .end = -east + (north * spacing), .radius = radius };
    EXPECT_NEAR(capsuleGap(tangent, horizontal), 0, tolerance);
    const Capsule point { .start = 2.F * east, .end = 2.F * east, .radius = radius };
    EXPECT_NEAR(capsuleGap(horizontal, point), 1 - spacing, tolerance);
    EXPECT_NEAR(capsuleGap(point, horizontal), 1 - spacing, tolerance);
    EXPECT_NEAR(capsuleGap(point, point), -spacing, tolerance);
}

/// @brief Check a short skew segment against a long bar.
/// @details Retain a separated control with overlapping axis projections.
TEST(CapsuleContact, InteriorClosestPoints)
{
    constexpr float offset = .4F;
    const Capsule skew { .start = front * offset - north, .end = front * offset + north, .radius = radius };
    EXPECT_NEAR(capsuleGap(horizontal, skew), offset - spacing, tolerance);
    EXPECT_NEAR(capsuleGap(skew, horizontal), offset - spacing, tolerance);
}

/// @brief Reject invalid shapes.
/// @details Non-finite geometry must never pass a separation check.
TEST(CapsuleContact, InvalidInput)
{
    Capsule invalid = horizontal;
    invalid.radius  = -radius;
    EXPECT_THROW(capsuleGap(invalid, horizontal), std::invalid_argument);
    invalid.radius = std::numeric_limits<float>::infinity();
    EXPECT_THROW(capsuleGap(horizontal, invalid), std::invalid_argument);
    invalid     = horizontal;
    invalid.end = glm::vec3(std::numeric_limits<float>::quiet_NaN());
    EXPECT_THROW(capsuleGap(horizontal, invalid), std::invalid_argument);
}

/// @brief Make a triangle in a selected vertical plane.
/// @details The base spans the X axis.
/// @param peak Direction of the opposite vertex.
/// @return A triangle with three distinct positions.
Mesh sheet(glm::vec3 peak)
{
    return std::make_shared<std::vector<Vertex>>(
        std::initializer_list<Vertex> { Vertex { .position = -east - peak, .normal = front },
            Vertex { .position = east - peak, .normal = front }, Vertex { .position = peak, .normal = front } });
}

/// @brief Exercise triangle intersections in model space.
/// @details A coplanar sheet or a sheet translated through the full height stays clear.
TEST(SurfaceCrossing, RigidTransforms)
{
    const CollisionSurface ground(sheet(north));
    const CollisionSurface blade(sheet(front));
    EXPECT_TRUE(ground.crosses(blade));
    EXPECT_TRUE(blade.crosses(ground));
    EXPECT_FALSE(ground.crosses(ground));
    EXPECT_FALSE(ground.crosses(CollisionSurface(sheet(front), glm::translate(glm::mat4(1), 2.F * east))));
    EXPECT_FALSE(ground.crosses(CollisionSurface(sheet(front), glm::translate(glm::mat4(1), front))));
}

/// @brief Make an oblique triangle with a shared corner.
/// @details Use the same normal for the paint on all three vertices.
/// @param first First vertex in metres.
/// @param second Second vertex in metres.
/// @param third Third vertex in metres.
/// @return Triangle in model coordinates.
Mesh facet(glm::vec3 first, glm::vec3 second, glm::vec3 third)
{
    return std::make_shared<std::vector<Vertex>>(
        std::initializer_list<Vertex> { Vertex { .position = first, .normal = front },
            Vertex { .position = second, .normal = front }, Vertex { .position = third, .normal = front } });
}

/// @brief Separate a shared vertex from an interior crossing.
/// @details The two plane cuts extend in opposite directions from the vertex.
/// A reflected triangle overlaps the original cut in its interior.
TEST(SurfaceCrossing, SharedVertex)
{
    constexpr glm::vec3 corner(1, 2, 3);
    constexpr glm::vec3 left(-2, -3, 0);
    constexpr glm::vec3 right(2, 1, -3);
    constexpr glm::vec3 low(-1, 1, -2);
    constexpr glm::vec3 high(1, 2, 1);
    const CollisionSurface first(facet(corner + left, corner + right, corner));
    const CollisionSurface contact(facet(corner + low, corner, corner + high));
    const CollisionSurface crossing(facet(corner - low, corner, corner - high));
    EXPECT_FALSE(first.crosses(contact));
    EXPECT_FALSE(contact.crosses(first));
    EXPECT_TRUE(first.crosses(crossing));
}

/// @brief Check that a triangle soup is complete.
/// @details Invalid transforms and missing corners must fail before a query.
TEST(SurfaceCrossing, InvalidInput)
{
    EXPECT_THROW(CollisionSurface { Mesh { } }, std::invalid_argument);
    EXPECT_THROW(CollisionSurface { std::make_shared<std::vector<Vertex>>(2) }, std::invalid_argument);
    EXPECT_THROW(
        CollisionSurface(sheet(north), glm::mat4(std::numeric_limits<float>::infinity())), std::invalid_argument);
}

/// @brief Create a two-link chain with a sibling branch.
/// @details The sibling occupies the preferred elbow position.
/// @return A synthetic character that can avoid its other limb.
Skeleton branches()
{
    return Skeleton({ Joint { }, Joint { .parent = 0 }, Joint { .parent = 1, .offset = east },
        Joint { .parent = 2, .offset = east }, Joint { .parent = 0, .offset = north } });
}

constexpr std::size_t hand    = 3; ///< Tip of the test arm.
constexpr std::size_t sibling = 4; ///< Other limb on the same body.

constexpr CollisionPair elbows { .first = { .joint = 2, .shape = { .radius = radius } },
    .second                             = { .joint = sibling, .shape = { .radius = radius } },
    .margin                             = radius }; ///< Keep both elbows apart.
constexpr ReachGoal goal { .joint = hand, .target = east + north, .guide = north }; ///< Upper bend hits the sibling.

/// @brief Check joint attachments and fixed obstacles.
/// @details Only the requested pairs participate. A positive margin reduces the gap.
TEST(PoseClearance, MovingBranches)
{
    Skeleton pose = branches();
    EXPECT_GT(poseClearance(pose, std::array { elbows }), 0);
    pose.reach(hand, goal.target, goal.guide);
    EXPECT_NEAR(poseClearance(pose, std::array { elbows }), -spacing - radius, tolerance);
    CollisionPair obstacle = elbows;
    obstacle.second        = { .shape = horizontal };
    EXPECT_GT(poseClearance(pose, std::array { obstacle }), 0);
    EXPECT_LT(poseClearance(pose, std::array { obstacle, elbows }), 0);
}

/// @brief Reject bad clearance parameters.
/// @details Validate the joint indices and margin before accepting a pose.
TEST(PoseClearance, InvalidInput)
{
    Skeleton pose         = branches();
    CollisionPair invalid = elbows;
    invalid.margin        = -radius;
    EXPECT_THROW(poseClearance(pose, std::array { invalid }), std::invalid_argument);
    invalid             = elbows;
    invalid.first.joint = std::numeric_limits<std::size_t>::max();
    EXPECT_THROW(poseClearance(pose, std::array { invalid }), std::out_of_range);
}

/// @brief Keep the end fixed while steering around another limb.
/// @details The original solution collides. The adjusted solution preserves both link lengths.
TEST(CollisionAwareReach, SelfAvoidance)
{
    Skeleton pose = branches();
    EXPECT_TRUE(reachAvoiding(pose, goal, std::array { elbows }));
    EXPECT_LT(glm::distance(pose.position(hand), goal.target), tolerance);
    EXPECT_GE(poseClearance(pose, std::array { elbows }), 0);
    EXPECT_NEAR(glm::length(pose.position(2)), 1, tolerance);
    EXPECT_NEAR(glm::distance(pose.position(2), pose.position(hand)), 1, tolerance);
}

/// @brief Preserve the exact free solution.
/// @details A distant obstacle does not move the preferred elbow.
TEST(CollisionAwareReach, FreePose)
{
    Skeleton pose   = branches();
    Skeleton direct = pose;
    direct.reach(hand, goal.target, goal.guide);
    CollisionPair obstacle = elbows;
    obstacle.second        = { .shape = horizontal };
    ASSERT_TRUE(reachAvoiding(pose, goal, std::array { obstacle }));
    EXPECT_EQ(pose.position(2), direct.position(2));
    obstacle.second = { .shape = { .start = north, .end = north, .radius = radius } };
    ASSERT_TRUE(reachAvoiding(pose, goal, std::array { obstacle }));
    EXPECT_GE(poseClearance(pose, std::array { obstacle }), 0);
}

/// @brief Limit wrist flexion independently of the target position.
/// @details The preferred forearm points east. Require a near vertical approach instead.
TEST(CollisionAwareReach, ApproachCone)
{
    Skeleton pose         = branches();
    ReachGoal upright     = goal;
    constexpr float angle = .2F;
    upright.approach      = Approach { .direction = north, .angle = angle };
    ASSERT_TRUE(reachAvoiding(pose, upright, { }));
    const glm::vec3 link = pose.position(hand) - pose.position(2);
    EXPECT_GE(glm::dot(link, north), std::cos(angle) - tolerance);
    EXPECT_LT(glm::distance(pose.position(hand), goal.target), tolerance);
    const glm::mat4 original    = pose.matrix(hand);
    upright.approach->direction = glm::vec3(0);
    EXPECT_THROW(reachAvoiding(pose, upright, { }), std::invalid_argument);
    EXPECT_EQ(pose.matrix(hand), original);
}

/// @brief Reject an impossible contact or a malformed target atomically.
/// @details A failed solve leaves the original pose available to the caller.
TEST(CollisionAwareReach, BlockedPose)
{
    Skeleton pose            = branches();
    const glm::mat4 original = pose.matrix(hand);
    CollisionPair obstacle   = elbows;
    obstacle.second          = { .shape = { .radius = 2 } };
    EXPECT_FALSE(reachAvoiding(pose, goal, std::array { obstacle }));
    EXPECT_EQ(pose.matrix(hand), original);
    ReachGoal invalid = goal;
    invalid.target    = glm::vec3(std::numeric_limits<float>::infinity());
    EXPECT_THROW(reachAvoiding(pose, invalid, { }), std::invalid_argument);
    EXPECT_EQ(pose.matrix(hand), original);
    constexpr float unreachable = 3.F;
    invalid.target              = front * unreachable;
    EXPECT_FALSE(reachAvoiding(pose, invalid, { }));
    EXPECT_EQ(pose.matrix(hand), original);
}
}
}
