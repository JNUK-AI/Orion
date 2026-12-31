#include <algorithm>
#include <cmath>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <limits>
#include <orion/Collision.h>
#include <orion/Skeleton.h>
#include <span>
#include <stdexcept>

namespace orion {
namespace {
/// @brief Validate a solid before computing distances.
/// @details Double precision preserves finite squared lengths for float coordinates.
/// @param solid Shape to validate.
void validate(const Capsule& solid)
{
    if (!std::isfinite(solid.radius) || (solid.radius < 0) || !std::isfinite(glm::length(glm::dvec3(solid.start)))
        || !std::isfinite(glm::length(glm::dvec3(solid.end)))) {
        throw std::invalid_argument("Invalid capsule");
    }
}

/// @brief Measure one point against a closed segment.
/// @details A collapsed segment has its sole endpoint as the closest point.
/// @param offset Point relative to the first endpoint.
/// @param axis Second endpoint relative to the first.
/// @return Distance in metres.
double pointGap(glm::dvec3 offset, glm::dvec3 axis)
{
    const double square   = glm::dot(axis, axis);
    const double fraction = square > 0 ? std::clamp(glm::dot(offset, axis) / square, 0., 1.) : 0.;
    return glm::length(offset - axis * fraction);
}

/// @brief Place one optional joint attachment in the model.
/// @details The frame transform does not change the radius.
/// @param pose Current rigid transforms.
/// @param body Shape and frame index.
/// @return Solid in model coordinates.
Capsule placed(const Skeleton& pose, const Collider& body)
{
    if (!body.joint) {
        return body.shape;
    }
    const glm::vec3 pivot    = pose.position(*body.joint);
    const glm::quat rotation = pose.orientation(*body.joint);
    return { .start = pivot + (rotation * body.shape.start),
        .end        = pivot + (rotation * body.shape.end),
        .radius     = body.shape.radius };
}
}

double capsuleGap(const Capsule& first, const Capsule& second)
{
    validate(first);
    validate(second);
    const glm::dvec3 offset = glm::dvec3(second.start) - glm::dvec3(first.start);
    const glm::dvec3 one    = glm::dvec3(first.end) - glm::dvec3(first.start);
    const glm::dvec3 two    = glm::dvec3(second.end) - glm::dvec3(second.start);
    const glm::dvec3 normal = glm::cross(one, two);
    const double square     = glm::dot(normal, normal);
    // Endpoint projections also cover parallel segments and spheres.
    double distance = std::min(
        { pointGap(offset, one), pointGap(offset + two, one), pointGap(-offset, two), pointGap(one - offset, two) });
    if (square > 0) {
        const double alongOne = glm::dot(glm::cross(offset, two), normal) / square;
        const double alongTwo = glm::dot(glm::cross(offset, one), normal) / square;
        if ((alongOne >= 0) && (alongOne <= 1) && (alongTwo >= 0) && (alongTwo <= 1)) {
            distance = std::min(distance, std::abs(glm::dot(offset, normal)) / std::sqrt(square));
        }
    }
    return distance - first.radius - second.radius;
}

double poseClearance(const Skeleton& pose, std::span<const CollisionPair> pairs)
{
    double minimum = std::numeric_limits<double>::infinity();
    for (const CollisionPair& pair : pairs) {
        if (!std::isfinite(pair.margin) || (pair.margin < 0)) {
            throw std::invalid_argument("Invalid clearance margin");
        }
        const double gap = capsuleGap(placed(pose, pair.first), placed(pose, pair.second));
        minimum          = std::min(minimum, gap - pair.margin);
    }
    return minimum;
}
}
