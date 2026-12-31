#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <orion/Muscle.h>
#include <orion/Skeleton.h>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace orion {
namespace {
/// @brief Resolve a polyline in the current joint frames.
/// @details Coincident sites have no tangent. Reject them before computing strain.
/// @param pose Current skeleton.
/// @param sites Origin, optional guide sites and insertion.
/// @return Resolved path with unit scale.
MusclePose resolve(const Skeleton& pose, const std::vector<MuscleSite>& sites)
{
    constexpr float minimum = 1e-6F;
    MusclePose result;
    result.points.reserve(sites.size());
    for (const MuscleSite& site : sites) {
        const glm::vec3 point = pose.position(site.joint) + pose.orientation(site.joint) * site.offset;
        if (!result.points.empty()) {
            const float span = glm::distance(result.points.back(), point);
            if (!(span > minimum)) {
                throw std::invalid_argument("Degenerate muscle segment");
            }
            result.length += span;
        }
        result.points.push_back(point);
    }
    if (!(result.length > 0) || !std::isfinite(result.length)) {
        throw std::invalid_argument("Expected a finite path with at least two sites");
    }
    return result;
}
}

MusclePath::MusclePath(const Skeleton& bind, std::vector<MuscleSite> sites)
    : m_sites(std::move(sites))
    , m_joints(bind.m_joints)
    , m_rest(resolve(bind, m_sites).length)
{
}
MusclePose MusclePath::sample(const Skeleton& pose) const
{
    if (m_joints != pose.m_joints) {
        throw std::invalid_argument("Muscle and pose must share a skeleton");
    }
    MusclePose state  = resolve(pose, m_sites);
    state.radialScale = std::sqrt(m_rest / state.length);
    return state;
}

void MuscleSection::validate() const
{
    constexpr float tolerance = 1e-5F;
    const float major         = glm::length(first);
    const float minor         = glm::length(second);
    if (!(major > 0) || !(minor > 0) || !std::isfinite(major) || !std::isfinite(minor)
        || !std::isfinite(glm::dot(centre, centre))) {
        throw std::invalid_argument("Invalid muscle section");
    }
    if (std::abs(glm::dot(first / major, second / minor)) > tolerance) {
        throw std::invalid_argument("Muscle axes must be perpendicular");
    }
}

float MuscleSection::support(glm::vec3 direction) const
{
    const float along  = glm::dot(first, direction);
    const float across = glm::dot(second, direction);
    return std::sqrt((along * along) + (across * across));
}

MuscleEnvelope::MuscleEnvelope(std::span<const MuscleSection> sections, float reach)
{
    if (!(reach > 0) || !std::isfinite(reach)) {
        throw std::invalid_argument("Invalid muscle influence range");
    }
    m_regions.reserve(sections.size());
    for (const MuscleSection& section : sections) {
        section.validate();
        const float radius = std::max(glm::length(section.first), glm::length(section.second));
        const float range  = std::min(reach, 2 * radius);
        const float extent = range + radius;
        m_regions.push_back({ .section = section, .reach = range, .extentSquared = extent * extent });
    }
    constexpr std::size_t stride = 8;
    for (std::size_t start = 0; start < m_regions.size(); start += stride) {
        const std::size_t count = std::min(stride, m_regions.size() - start);
        const glm::vec3 centre  = m_regions.at(start + (count / 2)).section.centre;
        float extent            = 0;
        for (std::size_t i = start; i < start + count; ++i) {
            const Region& region = m_regions.at(i);
            extent = std::max(extent, glm::distance(centre, region.section.centre) + std::sqrt(region.extentSquared));
        }
        m_blocks.push_back({ .centre = centre, .extentSquared = extent * extent, .start = start, .count = count });
    }
}

float MuscleEnvelope::lift(glm::vec3 point, glm::vec3 outward) const
{
    const float length = glm::length(outward);
    if (!(length > 0) || !std::isfinite(length) || !std::isfinite(glm::dot(point, point))) {
        throw std::invalid_argument("Invalid muscle surface sample");
    }
    const glm::vec3 normal = outward / length;
    float height           = 0;
    for (const Block& block : m_blocks) {
        const glm::vec3 offset = point - block.centre;
        if (glm::dot(offset, offset) < block.extentSquared) {
            height = std::max(height, blockLift(block, point, normal));
        }
    }
    return height;
}

float MuscleEnvelope::blockLift(const Block& block, glm::vec3 point, glm::vec3 normal) const
{
    float height = 0;
    for (std::size_t i = block.start; i < block.start + block.count; ++i) {
        const Region& region   = m_regions.at(i);
        const glm::vec3 offset = point - region.section.centre;
        const float squared    = glm::dot(offset, offset);
        if (squared >= region.extentSquared) {
            continue;
        }
        const float distance      = std::sqrt(squared);
        const glm::vec3 direction = distance > 0 ? offset / distance : normal;
        const float facing        = std::max(0.F, glm::dot(direction, normal));
        const float gap           = distance - region.section.support(direction);
        const float overlap       = std::max(0.F, region.reach - gap);
        height                    = std::max(height, facing * overlap * overlap / (2 * region.reach));
    }
    return height;
}
}
