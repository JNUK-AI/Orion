#include "orion/Attachment.h"
#include "orion/Muscle.h"
#include "orion/Skeleton.h"
#include <algorithm>
#include <cmath>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
/// @brief Check that a vector has a finite squared length.
/// @details Reject values that overflow the geometric operations.
/// @param value Vector in the query frame.
/// @return True for a usable vector.
bool finite(glm::vec3 value)
{
    return std::isfinite(glm::dot(value, value));
}

/// @brief Choose the side of the shortest detour.
/// @details A diameter has no unique plane. Use the author supplied side in that case.
/// @param first First radial unit vector.
/// @param last Last radial unit vector.
/// @param side Preferred direction.
/// @return Unit tangent at the first radial vector.
glm::vec3 tangent(glm::vec3 first, glm::vec3 last, glm::vec3 side)
{
    constexpr float tolerance = 1.e-6F;
    glm::vec3 direction       = last - glm::dot(first, last) * first;
    if (glm::length(direction) < tolerance) {
        direction = side - glm::dot(first, side) * first;
    }
    if (glm::length(direction) < tolerance) {
        throw std::invalid_argument("The guide needs a transverse direction");
    }
    return glm::normalize(direction);
}

/// @brief Check that the endpoints are accessible.
/// @details Neither endpoint can start inside the guide.
/// @param start First endpoint relative to the centre.
/// @param end Last endpoint relative to the centre.
/// @param guide Wrapping parameters.
void validate(glm::vec3 start, glm::vec3 end, TendonGuide guide)
{
    if (!finite(start) || !finite(end) || !finite(guide.side) || !finite(end - start) || !std::isfinite(guide.radius)
        || (guide.radius <= 0) || (glm::length(start) < guide.radius) || (glm::length(end) < guide.radius)
        || (glm::length(end - start) <= 0)) {
        throw std::invalid_argument("Invalid tendon or wrapping guide");
    }
}
}

glm::vec3 attach(const Skeleton& pose, MuscleSite site, glm::vec3 freePoint, float weight)
{
    if (!finite(freePoint) || !finite(site.offset) || !std::isfinite(weight) || (weight < 0) || (weight > 1)) {
        throw std::invalid_argument("Invalid muscle attachment");
    }
    const glm::vec3 target = pose.position(site.joint) + pose.orientation(site.joint) * site.offset;
    return (1 - weight) * freePoint + weight * target;
}

std::vector<glm::vec3> wrapTendon(glm::vec3 start, glm::vec3 end, TendonGuide guide)
{
    const glm::vec3 from      = start - guide.centre;
    const glm::vec3 lastPoint = end - guide.centre;
    validate(from, lastPoint, guide);
    const glm::vec3 chord = lastPoint - from;
    const float closest   = std::clamp(-glm::dot(from, chord) / glm::dot(chord, chord), 0.F, 1.F);
    if (glm::length(from + closest * chord) >= guide.radius) {
        return { start, end };
    }
    const glm::vec3 first     = glm::normalize(from);
    const glm::vec3 last      = glm::normalize(lastPoint);
    const glm::vec3 side      = tangent(first, last, guide.side);
    const float angle         = std::acos(std::clamp(glm::dot(first, last), -1.F, 1.F));
    const float entry         = std::acos(guide.radius / glm::length(from));
    const float exitAngle     = angle - std::acos(guide.radius / glm::length(lastPoint));
    constexpr float stepLimit = .15F;
    const int count           = std::max(1, static_cast<int>(std::ceil((exitAngle - entry) / stepLimit)));
    const float step          = (exitAngle - entry) / static_cast<float>(count);
    constexpr float half      = .5F;
    // Intersect adjacent tangents. Chords between points on the sphere would cut through it.
    const float extent = guide.radius / std::cos(step * half);
    std::vector<glm::vec3> path { start };
    for (int i = 0; i < count; ++i) {
        const float theta = entry + ((static_cast<float>(i) + half) * step);
        path.push_back(guide.centre + extent * (std::cos(theta) * first + std::sin(theta) * side));
    }
    path.push_back(end);
    return path;
}
}
