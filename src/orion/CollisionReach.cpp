#include <cmath>
#include <cstddef>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <numbers>
#include <optional>
#include <orion/Collision.h>
#include <orion/Skeleton.h>
#include <span>
#include <stdexcept>
#include <utility>

namespace orion {
namespace {
constexpr float epsilon = 1.e-6F; ///< Reject an unstable direction below this length.

/// @brief Validate the request before evaluating candidates.
/// @details Reject invalid tolerances or end cones with std::invalid_argument.
/// @param goal Requested position and optional approach.
void validateGoal(const ReachGoal& goal)
{
    if (!std::isfinite(goal.tolerance) || (goal.tolerance < 0)) {
        throw std::invalid_argument("Invalid reach tolerance");
    }
    if (goal.approach) {
        const float length = glm::length(goal.approach->direction);
        const float angle  = goal.approach->angle;
        if (!std::isfinite(length) || (length <= epsilon) || !std::isfinite(angle) || (angle < 0)
            || (angle > std::numbers::pi_v<float>)) {
            throw std::invalid_argument("Invalid approach cone");
        }
    }
}

/// @brief Require one ancestor in a two-link chain.
/// @details Throw std::invalid_argument for a root joint.
/// @param pose Current pose.
/// @param joint Child index.
/// @return Parent joint.
std::size_t ancestor(const Skeleton& pose, std::size_t joint)
{
    const std::optional<std::size_t> parent = pose.parent(joint);
    if (!parent) {
        throw std::invalid_argument("Expected two ancestors");
    }
    return *parent;
}

/// @brief Check the link direction at the end of the chain.
/// @details The cone constrains motion independently of twist.
/// @param pose Candidate pose.
/// @param goal End direction and angular allowance.
/// @return True for an admissible direction.
bool admits(const Skeleton& pose, const ReachGoal& goal)
{
    if (!goal.approach) {
        return true;
    }
    const glm::vec3 link = pose.position(goal.joint) - pose.position(ancestor(pose, goal.joint));
    const float cosine   = glm::dot(glm::normalize(link), glm::normalize(goal.approach->direction));
    return (cosine + epsilon) >= std::cos(goal.approach->angle);
}

/// @brief Store a perpendicular guide around the reach axis.
/// @details The guide moves in a unit circle about the proximal joint.
struct Guide final {
    glm::vec3 start; ///< Proximal joint position.
    glm::vec3 axis; ///< Normalised target line.
    glm::vec3 side; ///< Initial bend direction.
};

/// @brief Sample a rotated guide.
/// @details Preserve the distance from the pivot.
/// @param circle Prepared bend directions.
/// @param angle Signed swivel in radians.
/// @return A model-space point on the circle.
glm::vec3 sample(const Guide& circle, float angle)
{
    return circle.start + (glm::angleAxis(angle, circle.axis) * circle.side);
}

/// @brief Set up the circle of bend directions.
/// @details Use a perpendicular guide for a collinear request.
/// @param pose Skeleton with a valid two-link chain.
/// @param goal Requested target and guide.
/// @return Circle for this reach.
Guide guideCircle(const Skeleton& pose, const ReachGoal& goal)
{
    const glm::vec3 start  = pose.position(ancestor(pose, ancestor(pose, goal.joint)));
    const glm::vec3 delta  = goal.target - start;
    const glm::vec3 axis   = glm::length(delta) > epsilon ? glm::normalize(delta) : glm::vec3(1, 0, 0);
    const glm::vec3 offset = goal.guide - start;
    glm::vec3 bend         = offset - (axis * glm::dot(offset, axis));
    if (glm::length(bend) <= epsilon) {
        const glm::vec3 lateral(1, 0, 0);
        const glm::vec3 vertical(0, 1, 0);
        constexpr float alignment = .8F;
        bend = glm::cross(axis, std::abs(glm::dot(axis, lateral)) < alignment ? lateral : vertical);
    }
    return { .start = start, .axis = axis, .side = glm::normalize(bend) };
}

/// @brief Test a guide on a disposable pose.
/// @details Each reach recomputes the affected links from their bind frames.
/// @param candidate Temporary pose with the same root and ancestors.
/// @param goal Requested end pose.
/// @param pairs Clearance constraints.
/// @param guide Bend point in metres.
/// @return True when every requirement holds.
bool accepts(Skeleton& candidate, const ReachGoal& goal, std::span<const CollisionPair> pairs, glm::vec3 guide)
{
    const float residual = candidate.reach(goal.joint, goal.target, guide);
    if (goal.orientation) {
        candidate.orient(goal.joint, *goal.orientation);
    }
    const double clearance = poseClearance(candidate, pairs);
    return (residual <= goal.tolerance) && (clearance >= 0) && admits(candidate, goal);
}

constexpr int steps       = 36; ///< Number of samples on each half circle.
constexpr float increment = std::numbers::pi_v<float> / steps; ///< Swivel interval in radians.

/// @brief Reduce swivel between the clear sample and its blocked neighbour.
/// @details Retain the last admissible pose at every step.
/// @param best Clear pose at the sampled angle.
/// @param goal Requested end pose.
/// @param pairs Required clearances.
/// @param guide Bend circle.
/// @param angle Initial clear angle in radians.
void refine(
    Skeleton& best, const ReachGoal& goal, std::span<const CollisionPair> pairs, const Guide& guide, float angle)
{
    Skeleton trial            = best;
    float step                = std::copysign(increment, angle);
    constexpr int refinements = 6;
    for (int count = 0; count < refinements; ++count) {
        step /= 2;
        if (accepts(trial, goal, pairs, sample(guide, angle - step))) {
            angle -= step;
            best = trial;
        }
    }
}
}

bool reachAvoiding(Skeleton& pose, const ReachGoal& goal, std::span<const CollisionPair> pairs)
{
    validateGoal(goal);
    Skeleton candidate = pose;
    if (accepts(candidate, goal, pairs, goal.guide)) {
        pose = std::move(candidate);
        return true;
    }
    const Guide guide = guideCircle(pose, goal);
    for (int index = 1; index <= steps; ++index) {
        for (float sign : { 1.F, -1.F }) {
            const float angle = sign * increment * static_cast<float>(index);
            if (accepts(candidate, goal, pairs, sample(guide, angle))) {
                refine(candidate, goal, pairs, guide, angle);
                pose = std::move(candidate);
                return true;
            }
        }
    }
    return false;
}
}
