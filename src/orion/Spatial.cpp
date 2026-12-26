#include <cmath>
#include <limits>
#include <orion/Spatial.h>
#include <stdexcept>

namespace orion {
namespace {
/// @brief Reject invalid coordinates and arithmetic overflow.
/// @details All three components must be finite.
/// @param value Candidate vector.
/// @return Unchanged components.
glm::dvec3 checkedVector(glm::dvec3 value)
{
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
        throw std::invalid_argument("Invalid spatial vector");
    return value;
}

/// @brief Check the norm of a rigid rotation or direction.
/// @details Allow rounding in normalised binary64 input.
/// @param norm Euclidean norm.
void requireUnit(double norm)
{
    if (!std::isfinite(norm) || (std::abs(norm - 1) > 1e-12))
        throw std::invalid_argument("Expected a unit rotation or direction");
}
}

FrameGraph::FrameGraph(const std::string& root, std::int64_t instant, const std::vector<FrameLink>& links)
{
    if (root.empty())
        throw std::invalid_argument("Missing frame root");
    poses.emplace(root, Pose { });
    std::map<std::string, const FrameLink*> pending;
    for (const FrameLink& link : links) {
        if (link.child.empty() || (link.child == root) || !pending.emplace(link.child, &link).second)
            throw std::invalid_argument("Invalid frame identity");
    }
    while (!pending.empty()) {
        std::vector<const FrameLink*> path;
        std::string current = pending.begin()->first;
        while (!poses.contains(current)) {
            const std::map<std::string, const FrameLink*>::iterator found = pending.find(current);
            if (found == pending.end())
                throw std::invalid_argument("Unknown parent or frame cycle");
            path.push_back(found->second);
            current = found->second->parent;
            pending.erase(found);
        }
        while (!path.empty()) {
            attach(*path.back(), instant);
            path.pop_back();
        }
    }
}

void FrameGraph::attach(const FrameLink& link, std::int64_t instant)
{
    if ((instant < link.start) || (instant >= link.end))
        throw std::invalid_argument("Expired frame");
    requireUnit(glm::length(link.rotation));
    const Pose& parent   = pose(link.parent);
    const glm::dvec3 arm = parent.rotation * link.origin;
    Pose child;
    child.origin   = checkedVector(parent.origin + arm);
    child.rotation = glm::normalize(parent.rotation * link.rotation);
    child.linear   = parent.linear + glm::cross(parent.angular, arm);
    child.angular  = parent.angular;
    if (link.motion) {
        const FrameMotion& motion = *link.motion;
        if ((motion.instant != instant) || !motion.linear || !motion.angular)
            throw std::invalid_argument("Missing frame rates at this instant");
        child.linear += parent.rotation * (*motion.linear);
        child.angular += parent.rotation * (*motion.angular);
    }
    checkedVector(child.linear);
    checkedVector(child.angular);
    poses.emplace(link.child, child);
}

const FrameGraph::Pose& FrameGraph::pose(const std::string& name) const
{
    const std::map<std::string, Pose>::const_iterator found = poses.find(name);
    if (found == poses.end())
        throw std::invalid_argument("Unknown frame");
    return found->second;
}

SpatialPoint FrameGraph::point(const SpatialPoint& source, const std::string& target) const
{
    const Pose& from       = pose(source.frame);
    const Pose& to         = pose(target);
    const glm::dvec3 delta = (from.origin - to.origin) + from.rotation * source.value;
    return { target, checkedVector(glm::conjugate(to.rotation) * delta) };
}

SpatialShift FrameGraph::shift(const SpatialShift& source, const std::string& target) const
{
    const glm::dquat rotation = glm::conjugate(pose(target).rotation) * pose(source.frame).rotation;
    return { target, checkedVector(rotation * source.value) };
}

SpatialDirection FrameGraph::direction(const SpatialDirection& source, const std::string& target) const
{
    requireUnit(glm::length(source.value));
    return { target, shift({ source.frame, source.value }, target).value };
}

SpatialVelocity FrameGraph::velocity(const SpatialVelocity& source, const std::string& target) const
{
    const Pose& from               = pose(source.at.frame);
    const Pose& to                 = pose(target);
    const SpatialPoint destination = point(source.at, target);
    const glm::dvec3 absolute
        = from.linear + from.rotation * source.value + glm::cross(from.angular, from.rotation * source.at.value);
    const glm::dvec3 relative = absolute - to.linear - glm::cross(to.angular, to.rotation * destination.value);
    return { destination, checkedVector(glm::conjugate(to.rotation) * relative) };
}

glm::vec3 FrameGraph::render(const SpatialPoint& source, const SpatialPoint& camera) const
{
    const glm::dvec3 delta = checkedVector(point(source, camera.frame).value - camera.value);
    if (glm::any(glm::greaterThan(glm::abs(delta), glm::dvec3(std::numeric_limits<float>::max()))))
        throw std::invalid_argument("Camera offset out of range");
    return glm::vec3(delta);
}
}
