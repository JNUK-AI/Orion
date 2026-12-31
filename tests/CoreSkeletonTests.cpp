#include <array>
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
#include <orion/Muscle.h>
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

/// @brief Set the hinge interval from a non-zero reference angle.
/// @details The segment has a positive slope at rest. Check both absolute limits and a zero reference.
TEST(JointConstraints, CalibratedHinge)
{
    constexpr float rest   = .5F;
    const JointLimit limit = JointLimit::calibratedHinge(axis, rest, -quarter, quarter);
    Skeleton pose({ Joint { }, Joint { .parent = 0, .rest = glm::angleAxis(rest, axis), .limit = limit },
        Joint { .parent = 1, .offset = along } });
    pose.rotate(1, glm::angleAxis(quarter, axis));
    EXPECT_LT(glm::distance(pose.position(2), upward), tolerance);
    pose.rotate(1, glm::angleAxis(-testTurn - rest, axis));
    EXPECT_LT(glm::distance(pose.position(2), -upward), tolerance);
    const JointLimit neutral = JointLimit::calibratedHinge(axis, 0, -quarter, quarter);
    EXPECT_FLOAT_EQ(neutral.minimum, -quarter);
    EXPECT_FLOAT_EQ(neutral.maximum, quarter);
}

/// @brief Reject invalid reference angles.
/// @details A bind angle must be finite and lie inside the interval.
TEST(JointConstraints, InvalidCalibration)
{
    EXPECT_THROW(JointLimit::calibratedHinge(axis, testTurn, -quarter, quarter), std::invalid_argument);
    EXPECT_THROW(JointLimit::calibratedHinge(axis, std::numeric_limits<float>::quiet_NaN(), -quarter, quarter),
        std::invalid_argument);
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

/// @brief Join two triangles along the axis of a bend.
/// @details Adjacent faces store independent copies of the shared edge.
/// @param edge Start of the shared edge in model metres.
/// @return Rest geometry.
Mesh hingedStrip(glm::vec3 edge)
{
    auto vertices = std::make_shared<std::vector<Vertex>>();
    for (const glm::vec3 point : { along, edge, edge + axis, edge + axis, edge, edge + along }) {
        vertices->push_back({ .position = point, .normal = upward });
    }
    return vertices;
}

/// @brief Keep the shared edge of two triangles closed during a bend.
/// @details Both copies of each corner use the same influences. The fixed
/// corner must stay in place and the blended edge must move.
TEST(WeightedSkinning, SharedEdge)
{
    Skeleton pose        = limb();
    const glm::vec3 edge = testOffset * along;

    const Weights base { Influence { .joint = 0, .weight = 1 } };
    const Weights seam { Influence { .joint = 0, .weight = 1 }, Influence { .joint = 1, .weight = 1 } };
    const Weights last { Influence { .joint = 1, .weight = 1 } };
    const Skin skin(pose, hingedStrip(edge), { base, seam, seam, seam, seam, last });
    pose.rotate(1, glm::angleAxis(quarter, axis));
    const Mesh mesh                  = skin.deform(pose);
    constexpr std::size_t otherStart = 3;
    EXPECT_EQ(mesh->front().position, along);
    EXPECT_GT(glm::distance(mesh->at(1).position, edge), tolerance);
    const std::array first { mesh->at(1).position, mesh->at(2).position };
    const std::array second { mesh->at(otherStart + 1).position, mesh->at(otherStart).position };
    EXPECT_EQ(first, second);
}

/// @brief Build an offset tetrahedron for the volume test.
/// @details The common test normal checks the inverse scale independently of the faces.
/// @return Closed outward triangles in metres.
Mesh tetrahedron()
{
    const glm::vec3 origin = upward + axis;
    const glm::vec3 first  = origin + along;
    const glm::vec3 second = origin + upward;
    const glm::vec3 third  = origin + axis;
    auto vertices          = std::make_shared<std::vector<Vertex>>();
    for (glm::vec3 point :
        { origin, second, first, origin, first, third, origin, third, second, first, second, third }) {
        vertices->push_back({ .position = point, .normal = glm::normalize(along + axis) });
    }
    return vertices;
}

/// @brief Check the target and the fixed plane on a translated mesh.
/// @details The two tangent directions keep their original scale.
TEST(VolumeCorrection, AxialScale)
{
    const Mesh source         = tetrahedron();
    constexpr double original = 1.0 / 6.0;
    const Mesh result         = restoreVolume(source, 2 * original, axis, source->front().position);
    EXPECT_NEAR(enclosedVolume(source), original, tolerance);
    EXPECT_NEAR(enclosedVolume(result), 2 * original, tolerance);
    EXPECT_EQ(result->front().position, source->front().position);
}

/// @brief Check normal transformation and a unit correction.
/// @details The original mesh stays immutable and a unit correction keeps all positions.
TEST(VolumeCorrection, Normals)
{
    const Mesh source = tetrahedron();
    const Mesh result = restoreVolume(source, 2 * enclosedVolume(source), axis);
    EXPECT_LT(glm::distance(result->front().normal, glm::normalize(2.F * along + axis)), tolerance);
    const Mesh same = restoreVolume(source, enclosedVolume(source), upward);
    EXPECT_EQ(same->back().position, source->back().position);
}

/// @brief Reject zero axes, empty triangles and flat geometry.
/// @details No correction exists for a surface without volume.
TEST(VolumeCorrection, InvalidRequest)
{
    EXPECT_THROW(restoreVolume(tetrahedron(), 1, { }), std::invalid_argument);
    EXPECT_THROW(enclosedVolume({ }), std::invalid_argument);
    EXPECT_THROW(restoreVolume(triangleSkin(), 1, along), std::invalid_argument);
}

/// @brief Retain the radius of a ring between two twisting bones.
/// @details The middle of a linear blend contracts. The rigid blend must keep the radius.
TEST(WeightedSkinning, TwistRadius)
{
    Skeleton pose = limb();

    const Weights mix { Influence { .joint = 0, .weight = 1 }, Influence { .joint = 1, .weight = 1 } };

    const Mesh mesh = triangleSkin();
    const Skin skin(pose, mesh, std::vector<Weights>(mesh->size(), mix));
    pose.rotate(1, glm::angleAxis(quarter, along));
    const Mesh linear = skin.deform(pose);
    EXPECT_LT(glm::distance(linear->front().position, linear->back().position), 1.F);
    const Mesh result = skin.deformDualQuaternion(pose);
    EXPECT_NEAR(glm::distance(result->front().position, result->back().position), 1.F, tolerance);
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

/// @brief Move the insertion independently of the origin.
/// @details A shorter path must have a larger transverse section at constant volume.
TEST(MusclePaths, Attachments)
{
    Skeleton pose = limb();
    const MusclePath muscle(pose, { { .joint = 0, .offset = upward }, { .joint = 2 } });
    const MusclePose rest = muscle.sample(pose);
    EXPECT_FLOAT_EQ(rest.radialScale, 1);
    pose.rotate(1, glm::angleAxis(quarter, axis));
    const MusclePose flex = muscle.sample(pose);
    EXPECT_EQ(flex.points.front(), upward);
    EXPECT_LT(glm::distance(flex.points.back(), along + upward), tolerance);
    EXPECT_GT(flex.radialScale, 1);
    EXPECT_NEAR(flex.length * flex.radialScale * flex.radialScale, rest.length, tolerance);
}

/// @brief Preserve a routed muscle under a rigid transform.
/// @details The intermediate site lengthens the path beyond the direct chord.
TEST(MusclePaths, Guide)
{
    Skeleton pose = limb();
    const MusclePath muscle(pose, { { .joint = 0 }, { .joint = 1, .offset = upward }, { .joint = 2 } });
    pose.rotate(0, glm::angleAxis(quarter, axis));
    const MusclePose result = muscle.sample(pose);
    EXPECT_GT(result.length, 2);
    EXPECT_NEAR(result.radialScale, 1, tolerance);
    EXPECT_LT(glm::distance(result.points.at(1), upward - along), tolerance);
}

/// @brief Reject malformed paths and unrelated rigs.
/// @details The same joint count does not establish a shared skeleton.
TEST(MusclePaths, Invalid)
{
    const Skeleton pose = limb();
    EXPECT_THROW(MusclePath(pose, { { .joint = 0 } }), std::invalid_argument);
    EXPECT_THROW(MusclePath(pose, { { .joint = 1 }, { .joint = 1 } }), std::invalid_argument);
    const MusclePath muscle(pose, { { .joint = 0 }, { .joint = 1 } });
    EXPECT_THROW(muscle.sample(limb()), std::invalid_argument);
}

/// @brief Reject a path that collapses after binding.
/// @details A failed sample leaves the reference pose intact.
TEST(MusclePaths, Collapse)
{
    Skeleton pose = limb();
    const MusclePath muscle(pose, { { .joint = 0 }, { .joint = 2 } });
    pose.rotate(1, glm::angleAxis(2 * quarter, axis));
    EXPECT_THROW(muscle.sample(pose), std::invalid_argument);
    pose.reset();
    EXPECT_FLOAT_EQ(muscle.sample(pose).length, 2);
}

/// @brief Check the support of a moving ellipse away from the arm fixture.
/// @details Exchange the radii and translate both the section and the surface together.
TEST(MuscleEnvelopes, DirectionalSupport)
{
    constexpr glm::vec3 origin(-2, 3, 1);
    constexpr std::array sections { MuscleSection { .centre = origin, .first = along, .second = 2.F * upward } };

    constexpr float reach    = 2;
    constexpr float distance = 2.5F;
    const MuscleEnvelope envelope(sections, reach);
    constexpr float narrow = .0625F;
    constexpr float broad  = .5625F;
    EXPECT_NEAR(envelope.lift(origin + distance * along, along), narrow, tolerance);
    EXPECT_NEAR(envelope.lift(origin + distance * upward, upward), broad, tolerance);
    constexpr std::array turned { MuscleSection { .centre = upward, .first = upward, .second = -2.F * along } };
    const MuscleEnvelope rotated(turned, reach);
    EXPECT_NEAR(rotated.lift(upward - distance * along, -along), broad, tolerance);
}

/// @brief Reject influence on the far side or outside the range.
/// @details Repeating a section must leave the surface unchanged.
TEST(MuscleEnvelopes, Locality)
{
    constexpr MuscleSection section { .centre = along, .first = upward, .second = along };
    constexpr std::array sections { section, section };
    constexpr float reach = 1;
    const MuscleEnvelope envelope(sections, reach);
    constexpr float boundary = 3;
    constexpr float lift     = .5F;
    EXPECT_NEAR(envelope.lift(2.F * along, along), lift, tolerance);
    EXPECT_FLOAT_EQ(envelope.lift(2.F * along, -along), 0);
    EXPECT_FLOAT_EQ(envelope.lift(boundary * along, along), 0);
    EXPECT_FLOAT_EQ(envelope.lift((boundary + reach) * along, along), 0);
}

/// @brief Reject non-physical inputs before surface sampling.
/// @details An empty set of muscles still permits valid queries.
TEST(MuscleEnvelopes, Invalid)
{
    constexpr std::array skew { MuscleSection { .centre = along, .first = along, .second = along + upward } };
    EXPECT_THROW(MuscleEnvelope(skew, 1), std::invalid_argument);
    EXPECT_THROW(MuscleEnvelope({ }, 0), std::invalid_argument);
    const MuscleEnvelope empty({ }, 1);
    EXPECT_THROW(empty.lift(along, glm::vec3(0)), std::invalid_argument);
    EXPECT_FLOAT_EQ(empty.lift(along, upward), 0);
}
}
}
