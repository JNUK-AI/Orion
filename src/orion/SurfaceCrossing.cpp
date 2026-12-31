#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>
#include <limits>
#include <orion/Collision.h>
#include <orion/World.h>
#include <stdexcept>

namespace orion {
namespace {
constexpr std::size_t corners = 3; ///< Number of triangle corners.
/// @brief Identify a facet by three vertices.
/// @details Points use the common query frame.
using Triangle = std::array<glm::vec3, corners>;
/// @brief Represent the common line cut by a triangle.
/// @details A reversed interval represents an empty set.
struct Interval final {
    double low  = std::numeric_limits<double>::infinity(); ///< First coordinate.
    double high = -std::numeric_limits<double>::infinity(); ///< Last coordinate.
};

/// @brief Compute the oriented plane normal.
/// @details A degenerate triangle returns zero.
/// @param triangle Three transformed points.
/// @return Unscaled normal.
glm::dvec3 normal(const Triangle& triangle)
{
    const glm::dvec3 origin(triangle.front());
    return glm::cross(glm::dvec3(triangle.at(1)) - origin, glm::dvec3(triangle.back()) - origin);
}

/// @brief Intersect one triangle with the opposing plane.
/// @details Require corners on both sides of the plane to exclude contact along a face or edge.
/// @param triangle Facet to clip.
/// @param origin Point in the opposing plane.
/// @param plane Unit normal of that plane.
/// @param line Direction of the plane intersection.
/// @return Projected interval along the common line.
Interval slice(const Triangle& triangle, glm::dvec3 origin, glm::dvec3 plane, glm::dvec3 line)
{
    constexpr double epsilon = 1.e-8;
    std::array<double, corners> distances { };
    std::ranges::transform(
        triangle, distances.begin(), [&](glm::vec3 point) { return glm::dot(glm::dvec3(point) - origin, plane); });
    const auto [low, high] = std::ranges::minmax(distances);
    if ((low >= -epsilon) || (high <= epsilon)) {
        return { };
    }
    Interval result;
    for (std::size_t index = 0; index < corners; ++index) {
        const std::size_t next = (index + 1) % corners;
        const double start     = distances.at(index);
        const double end       = distances.at(next);
        // Visit a vertex on the plane only as the start of its outgoing edge.
        // Interpolation on the incoming edge can turn a shared point into a short interval.
        const bool atStart  = std::abs(start) < epsilon;
        const bool interior = (std::abs(end) >= epsilon) && ((start * end) < 0);
        if (atStart || interior) {
            const glm::dvec3 from(triangle.at(index));
            const glm::dvec3 edge = glm::dvec3(triangle.at(next)) - from;
            const double fraction = atStart ? 0 : start / (start - end);
            const double position = glm::dot(from + edge * fraction, line);
            result.low            = std::min(result.low, position);
            result.high           = std::max(result.high, position);
        }
    }
    return result;
}

}

bool trianglesCross(const CollisionTriangle& first, const CollisionTriangle& second)
{
    const glm::dvec3 left  = normal(first);
    const glm::dvec3 right = normal(second);
    const glm::dvec3 axis  = glm::cross(left, right);
    if (glm::dot(axis, axis) <= 0) {
        return false;
    }
    const glm::dvec3 line = glm::normalize(axis);
    const Interval one    = slice(first, second.front(), glm::normalize(right), line);
    if (one.high <= one.low) {
        return false;
    }
    const Interval two = slice(second, first.front(), glm::normalize(left), line);
    return std::max(one.low, two.low) < std::min(one.high, two.high);
}

bool CollisionSurface::Bounds::overlaps(const Bounds& other) const
{
    return glm::all(glm::lessThanEqual(low, other.high)) && glm::all(glm::lessThanEqual(other.low, high));
}

CollisionSurface::CollisionSurface(const Mesh& mesh, const glm::mat4& model)
{
    if (!mesh || mesh->empty() || ((mesh->size() % corners) != 0)) {
        throw std::invalid_argument("Incomplete collision triangles");
    }
    constexpr float limit = std::numeric_limits<float>::max();
    m_bounds              = { .low = glm::vec3(limit), .high = glm::vec3(-limit) };
    m_faces.reserve(mesh->size() / corners);
    for (std::size_t index = 0; index < mesh->size(); index += corners) {
        Face face { };
        for (std::size_t corner = 0; corner < corners; ++corner) {
            const glm::vec4 point = model * glm::vec4(mesh->at(index + corner).position, 1);
            if (!std::isfinite(glm::length(glm::dvec4(point)))) {
                throw std::invalid_argument("Non-finite collision triangle");
            }
            face.points.at(corner) = glm::vec3(point);
        }
        const auto& [one, two, three] = face.points;

        face.bounds   = { .low = glm::min(one, glm::min(two, three)), .high = glm::max(one, glm::max(two, three)) };
        m_bounds.low  = glm::min(m_bounds.low, face.bounds.low);
        m_bounds.high = glm::max(m_bounds.high, face.bounds.high);

        constexpr std::size_t batch = 16;
        if ((m_faces.size() % batch) == 0) {
            m_groups.push_back({ .bounds = face.bounds, .first = m_faces.size(), .end = m_faces.size() });
        }
        Group& group      = m_groups.back();
        group.bounds.low  = glm::min(group.bounds.low, face.bounds.low);
        group.bounds.high = glm::max(group.bounds.high, face.bounds.high);
        ++group.end;
        m_faces.push_back(face);
    }
}

bool CollisionSurface::crosses(const CollisionSurface& other) const
{
    if (!m_bounds.overlaps(other.m_bounds)) {
        return false;
    }
    for (const Group& group : m_groups) {
        if (!group.bounds.overlaps(other.m_bounds)) {
            continue;
        }
        for (const Group& range : other.m_groups) {
            if (group.bounds.overlaps(range.bounds) && intersects(group, other, range)) {
                return true;
            }
        }
    }
    return false;
}

bool CollisionSurface::intersects(const Group& group, const CollisionSurface& other, const Group& range) const
{
    for (std::size_t i = group.first; i < group.end; ++i) {
        const Face& face = m_faces.at(i);
        if (!face.bounds.overlaps(range.bounds)) {
            continue;
        }
        for (std::size_t j = range.first; j < range.end; ++j) {
            const Face& candidate = other.m_faces.at(j);
            if (face.bounds.overlaps(candidate.bounds) && trianglesCross(face.points, candidate.points)) {
                return true;
            }
        }
    }
    return false;
}
}
