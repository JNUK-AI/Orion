#include <cstddef>
#include <glm/exponential.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
constexpr glm::vec3 along { 1, 0, 0 }; ///< Bind direction for a test limb.
constexpr glm::vec3 upward { 0, 1, 0 }; ///< Bend guide.
constexpr glm::vec3 axis { 0, 0, 1 }; ///< Rotation axis perpendicular to the limb.
constexpr float tolerance  = .0001F; ///< Position tolerance in metres.
constexpr float testTurn   = 2.F; ///< Rotation outside a right angle in radians.
constexpr float testOffset = 2.F; ///< Vertex coordinate along the test limb in metres.
constexpr float quarter    = glm::half_pi<float>(); ///< Quarter of a turn in radians.

/// @brief Make a rigid two-link limb.
/// @details The second link can have a different length and a constrained joint.
/// @param length Distal length in metres.
/// @param limit Elbow constraint.
/// @return Independent pose with its base at the origin.
Skeleton limb(float length = 1, JointLimit limit = { })
{
    return Skeleton({ Joint { }, Joint { .parent = 0, .offset = along, .limit = limit },
        Joint { .parent = 1, .offset = length * along } });
}

/// @brief Check joint composition and independence between poses.
/// @details The root has a translation and its first child has a bind rotation.
TEST(ForwardKinematics, Hierarchy)
{
    Skeleton pose(
        { Joint { .offset = upward }, Joint { .parent = 0, .offset = along, .rest = glm::angleAxis(quarter, axis) },
            Joint { .parent = 1, .offset = along } });
    const Skeleton initial = pose;
    pose.rotate(0, glm::angleAxis(quarter, axis));
    EXPECT_LT(glm::distance(pose.position(2), 2.F * upward - along), tolerance);
    pose.orient(1, glm::angleAxis(-quarter, axis));
    EXPECT_LT(glm::distance(pose.position(2), upward), tolerance);
    pose.reset();
    EXPECT_LT(glm::distance(initial.position(2), 2.F * upward + along), tolerance);
    EXPECT_EQ(initial.position(2), pose.position(2));
}

/// @brief Reject invalid hierarchy and rotation input.
/// @details An invalid update must preserve the last pose.
TEST(ForwardKinematics, InvalidInput)
{
    EXPECT_THROW(Skeleton({ Joint { .parent = 0 } }), std::invalid_argument);
    EXPECT_THROW(Skeleton({ Joint { }, Joint { .parent = 2 } }), std::invalid_argument);
    Skeleton pose = limb();
    EXPECT_THROW(pose.rotate(1, glm::quat(0, 0, 0, 0)), std::invalid_argument);
    EXPECT_THROW(pose.rotate(4, glm::quat(1, 0, 0, 0)), std::out_of_range);
    EXPECT_EQ(pose.position(2), 2.F * along);
}

/// @brief Test hinge projection and spherical joint limits.
/// @details Reject an interval that excludes the rest pose.
TEST(JointConstraints, LocalBounds)
{
    Skeleton pose = limb(1, { .axis = axis, .minimum = -quarter, .maximum = quarter });
    pose.rotate(1, glm::angleAxis(quarter, upward));
    EXPECT_EQ(pose.position(2), 2.F * along);
    pose.rotate(1, glm::angleAxis(testTurn, axis));
    EXPECT_LT(glm::distance(pose.position(2), along + upward), tolerance);
    pose.rotate(1, glm::angleAxis(-testTurn, axis));
    EXPECT_LT(glm::distance(pose.position(2), along - upward), tolerance);
    Skeleton cone = limb(1, { .maximum = quarter });
    cone.rotate(1, glm::angleAxis(testTurn, upward));
    EXPECT_LT(glm::distance(cone.position(2), along - axis), tolerance);
    EXPECT_THROW(limb(1, { .maximum = std::numeric_limits<float>::quiet_NaN() }), std::invalid_argument);
    EXPECT_THROW(limb(1, { .axis = axis, .minimum = 1 }), std::invalid_argument);
    EXPECT_THROW(limb(1, { .axis = glm::vec3(0) }), std::invalid_argument);
}

/// @brief Place an elbow on either side of the target axis.
/// @details Check an extended, folded and unreachable pose without changing lengths.
TEST(InverseKinematics, RigidReach)
{
    Skeleton pose = limb();
    EXPECT_LT(pose.reach(2, along, upward), tolerance);
    EXPECT_GT(glm::dot(pose.position(1), upward), .8F);
    EXPECT_LT(pose.reach(2, along, -upward), tolerance);
    EXPECT_LT(glm::dot(pose.position(1), upward), -.8F);
    EXPECT_NEAR(glm::distance(pose.position(0), pose.position(1)), 1, tolerance);
    EXPECT_NEAR(glm::distance(pose.position(1), pose.position(2)), 1, tolerance);
    EXPECT_NEAR(pose.reach(2, 3.F * along, along), 1, tolerance);
    EXPECT_LT(pose.reach(2, { }, { }), tolerance);
    EXPECT_NEAR(limb(2).reach(2, { }, { }), 1, tolerance);
    EXPECT_THROW(pose.reach(1, { }, { }), std::invalid_argument);
    EXPECT_THROW(limb(0).reach(2, along, axis), std::invalid_argument);
    EXPECT_THROW(pose.reach(2, glm::vec3(std::numeric_limits<float>::infinity()), axis), std::invalid_argument);
}

/// @brief Apply elbow limits during inverse kinematics.
/// @details A right-angle bend leaves a nonzero residual for an inner target.
TEST(InverseKinematics, ConstrainedReach)
{
    Skeleton pose = limb(1, { .axis = axis, .minimum = 0, .maximum = quarter });
    EXPECT_LT(pose.reach(2, along + upward, along), tolerance);
    EXPECT_NEAR(pose.reach(2, along, -axis), glm::sqrt(2.F) - 1, tolerance);
    EXPECT_LT(glm::distance(pose.position(2), glm::sqrt(2.F) * along), tolerance);
}

/// @brief Make a painted triangle in skeleton coordinates.
/// @details The normal starts along the positive X axis.
/// @return Shared bind mesh.
Mesh triangleSkin()
{
    auto vertices = std::make_shared<std::vector<Vertex>>();
    for (glm::vec3 offset : { glm::vec3(0), upward, axis }) {
        vertices->push_back({ .position = testOffset * along + offset, .normal = along, .tint = upward });
    }
    return vertices;
}

/// @brief Verify inverse bind offsets and normalised influences.
/// @details Keep the bind mesh and the earlier frame immutable.
TEST(WeightedSkinning, BlendedPose)
{
    Skeleton pose     = limb();
    const Mesh source = triangleSkin();

    const Weights mix { Influence { .joint = 0, .weight = 1 }, Influence { .joint = 1, .weight = 3 } };
    const Skin skin(pose, source,
        { mix, Weights { Influence { .joint = 0, .weight = 1 } }, Weights { Influence { .joint = 1, .weight = 1 } } });
    pose.rotate(1, glm::angleAxis(quarter, axis));
    const Mesh mesh = skin.deform(pose);
    pose.reset();
    EXPECT_EQ(skin.deform(pose)->front().position, source->front().position);
    EXPECT_LT(glm::distance(mesh->front().position, 1.25F * along + .75F * upward), tolerance);
    EXPECT_LT(glm::distance(mesh->front().normal, glm::normalize(along + 3.F * upward)), tolerance);
    EXPECT_EQ(mesh->front().tint, upward);
    EXPECT_EQ(mesh->at(1).position, source->at(1).position);
    EXPECT_LT(glm::distance(mesh->back().position, along + axis + upward), tolerance);
}

/// @brief Reject invalid bindings and incompatible skeletons.
/// @details An unrelated skeleton can have the same number of joints.
TEST(WeightedSkinning, InvalidBinding)
{
    const Skeleton pose = limb();
    const Mesh mesh     = triangleSkin();
    EXPECT_THROW(Skin(pose, mesh, { }), std::invalid_argument);
    for (Influence value : { Influence { .joint = 0, .weight = -1 }, Influence { .joint = 0, .weight = 0 },
             Influence { .joint = 3, .weight = 1 },
             Influence { .joint = 0, .weight = std::numeric_limits<float>::quiet_NaN() } }) {
        EXPECT_THROW(Skin(pose, mesh, std::vector<Weights>(3, Weights { value })), std::invalid_argument);
    }
    const Skin skin(pose, mesh, std::vector<Weights>(3, Weights { Influence { .joint = 1, .weight = 1 } }));
    EXPECT_THROW(skin.deform(limb()), std::invalid_argument);
}

/// @brief Check full flexion with a one-sided hinge.
/// @details Coincident endpoints leave the hinge plane underdetermined.
TEST(InverseKinematics, FoldedHinge)
{
    Skeleton pose = limb(1, { .axis = axis, .minimum = 0 });
    EXPECT_LT(pose.reach(2, { }, upward), tolerance);
    EXPECT_LT(glm::distance(pose.position(1), upward), tolerance);
    pose.rotate(1, glm::angleAxis(glm::pi<float>(), axis));
    EXPECT_LT(glm::length(pose.position(2)), tolerance);
}

/// @brief Verify four active weights and a cancelling normal.
/// @details Test the fallback normal and the inverse bind transform on a posed skeleton.
TEST(WeightedSkinning, FourWayBlend)
{
    Skeleton pose({ Joint { }, Joint { .parent = 0 }, Joint { .parent = 0 }, Joint { .parent = 0 } });
    pose.rotate(1, glm::angleAxis(2 * quarter, axis));
    constexpr std::size_t lastJoint = 3;
    pose.rotate(lastJoint, glm::angleAxis(2 * quarter, axis));
    const Weights weights { Influence { .joint = 0, .weight = 1 }, Influence { .joint = 1, .weight = 1 },
        Influence { .joint = 2, .weight = 1 }, Influence { .joint = 3, .weight = 1 } };
    const Skin skin(pose, triangleSkin(), std::vector<Weights>(3, weights));
    const Mesh result = skin.deform(pose);
    EXPECT_LT(glm::length(result->front().position), tolerance);
    EXPECT_EQ(result->front().normal, along);
    EXPECT_EQ(result->back().tint, upward);
}
}
}
