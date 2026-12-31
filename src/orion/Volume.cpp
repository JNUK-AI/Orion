#include <cmath>
#include <cstddef>
#include <glm/ext/vector_double3.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <stdexcept>
#include <vector>

namespace orion {
double enclosedVolume(const Mesh& mesh)
{
    constexpr std::size_t triangle = 3;
    constexpr double divisor       = 6;
    if (!mesh || mesh->empty() || ((mesh->size() % triangle) != 0)) {
        throw std::invalid_argument("Expected complete surface triangles");
    }
    // A common nearby origin reduces cancellation for translated geometry.
    const glm::dvec3 origin(mesh->front().position);
    double sum = 0;
    for (std::size_t index = 0; index < mesh->size(); index += triangle) {
        const glm::dvec3 first  = glm::dvec3(mesh->at(index).position) - origin;
        const glm::dvec3 second = glm::dvec3(mesh->at(index + 1).position) - origin;
        const glm::dvec3 third  = glm::dvec3(mesh->at(index + 2).position) - origin;
        sum += glm::dot(first, glm::cross(second, third));
    }
    if (!std::isfinite(sum)) {
        throw std::invalid_argument("Non-finite surface volume");
    }
    return std::abs(sum) / divisor;
}

Mesh restoreVolume(const Mesh& mesh, double target, glm::vec3 direction, glm::vec3 origin)
{
    const double volume = enclosedVolume(mesh);
    const float length  = glm::length(direction);
    if (!(volume > 0) || !(length > 0) || !std::isfinite(length) || !std::isfinite(glm::length(origin))) {
        throw std::invalid_argument("Expected a solid and a finite reference plane");
    }
    const float scale = static_cast<float>(target / volume);
    if (!(scale > 0) || !std::isfinite(scale) || !std::isfinite(1.F / scale)) {
        throw std::invalid_argument("Invalid axial scale");
    }
    const glm::vec3 axis = direction / length;
    auto result          = std::make_shared<std::vector<Vertex>>(*mesh);
    for (Vertex& corner : *result) {
        corner.position += axis * glm::dot(axis, corner.position - origin) * (scale - 1);
        const glm::vec3 normal = corner.normal + (axis * glm::dot(axis, corner.normal) * ((1.F / scale) - 1));
        corner.normal          = glm::normalize(normal);
        if (!std::isfinite(glm::length(corner.position)) || !std::isfinite(glm::length(corner.normal))) {
            throw std::invalid_argument("Unrepresentable volume correction");
        }
    }
    return result;
}
}
