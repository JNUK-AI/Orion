#include "Hip.h"
#include "Leg.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <limits>
#include <orion/Attachment.h>
#include <orion/Collision.h>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <span>
#include <vector>

namespace LegStudy {
namespace {

/// @brief Measure a tendon path.
/// @details Sum the lengths of its tangent segments.
/// @param route Ordered route in metres.
/// @return Total length in metres.
float lengthOf(const std::vector<Point>& route)
{
    float length = 0;
    for (std::size_t i = 1; i < route.size(); ++i) {
        length += glm::distance(route.at(i), route.at(i - 1));
    }
    return length;
}

/// @brief Assign a material fraction along the reference route.
/// @details Project onto the nearest segment before normalisation.
/// @param route Neutral tendon path.
/// @param point Vertex in atlas metres.
/// @return Fraction measured from the pelvic end.
float project(const std::vector<Point>& route, Point point)
{
    float best   = std::numeric_limits<float>::max();
    float along  = 0;
    float length = 0;
    for (std::size_t i = 1; i < route.size(); ++i) {
        const Point start    = route.at(i - 1);
        const Point edge     = route.at(i) - start;
        const float span     = glm::length(edge);
        const float distance = std::clamp(glm::dot(point - start, edge) / span, 0.F, span);
        const float gap      = glm::distance(point, start + (distance / span) * edge);
        if (gap < best) {
            best  = gap;
            along = length + distance;
        }
        length += span;
    }
    return along / length;
}

/// @brief Sample the moving tendon at a material coordinate.
/// @details Walk successive segments to account for changes to the wrap angle.
/// @param route Current path in metres.
/// @param fraction Fraction of total arc length.
/// @return Location in model metres.
Point alongPath(const std::vector<Point>& route, float fraction)
{
    float remaining = lengthOf(route) * fraction;
    for (std::size_t i = 1; i < route.size(); ++i) {
        const Point start  = route.at(i - 1);
        const Point edge   = route.at(i) - start;
        const float length = glm::length(edge);
        if (remaining <= length) {
            return start + (remaining / length) * edge;
        }
        remaining -= length;
    }
    return route.back();
}
}

std::vector<Point> obturatorPath(const orion::Skeleton& pose)
{
    constexpr Point insertion { .115F, .846F, .018F };
    constexpr Point entry { .044F, .853F, .042F };
    constexpr Point exitSite { .081F, .852F, .047F };
    constexpr orion::TendonGuide guide { .centre = { .060F, .852F, .034F }, .radius = .016F, .side = posterior };
    const Point tip = orion::attach(pose, { .joint = Hip, .offset = insertion - hipCentre }, insertion, 1);
    // The reflected fibres lead into the mobile part of the common tendon.
    constexpr float compliance = .20F;
    const Point direction      = exitSite - guide.centre + compliance * (tip - insertion);
    const Point exitPoint      = guide.centre + glm::normalize(direction) * glm::distance(exitSite, guide.centre);
    std::vector<Point> path    = orion::wrapTendon(entry, exitPoint, guide);
    path.push_back(tip);
    return path;
}

bool HipJoint::accept(const orion::Skeleton& pose, Settings& candidate, const Angles& previous) const
{
    constexpr std::size_t axes = 3;
    const bool same = std::ranges::equal(std::span(previous).first(axes), std::span(candidate.angles).first(axes));
    if (same) {
        return true;
    }
    const glm::mat4 model = glm::translate(pose.matrix(Hip), -hipCentre);
    candidate.blocked     = m_socket.crosses(orion::CollisionSurface(m_femur, model));
    if (candidate.blocked) {
        candidate.angles = previous;
    }
    return !candidate.blocked;
}

HipBinding::HipBinding(const orion::Skeleton& bind, const orion::Mesh& pelvis, const orion::Mesh& femur)
    : m_pelvis(pelvis)
    , m_femur(femur)
    , m_pivot(bind.position(Hip))
    , m_route(obturatorPath(bind))
{
}

void HipBinding::add(Root root, Point point, std::size_t index)
{
    if (root == Root::Free) {
        return;
    }
    if (root == Root::Wrapped) {
        const float fraction = project(m_route, point);
        m_anchors.push_back({ .index = index,
            .rest                    = point - alongPath(m_route, fraction),
            .weight                  = 1 - fraction,
            .role                    = root,
            .fraction                = fraction });
        return;
    }
    constexpr float reach         = .085F;
    constexpr float footprint     = .009F;
    const orion::BoneContact base = m_pelvis.sample(point);
    const float pelvic            = std::abs(base.gap);
    if ((root == Root::Pelvic) && (pelvic >= reach)) {
        return;
    }
    const orion::BoneContact end = m_femur.sample(point);
    const float femoral          = std::abs(end.gap);
    const float proximal         = 1 - glm::smoothstep(footprint, reach, pelvic);
    const float distal           = glm::smoothstep(0.F, footprint, femoral);
    float weight                 = proximal * distal;
    if (root == Root::Rotator) {
        constexpr float width       = .062F;
        constexpr float regulariser = .00001F;
        weight                      = glm::smoothstep(0.F, width, femoral)
            / (glm::smoothstep(0.F, width, femoral) + glm::smoothstep(0.F, width, pelvic) + regulariser);
    }
    if ((weight > 0) || (root == Root::Rotator)) {
        m_anchors.push_back(
            { .index = index, .rest = point, .weight = weight, .role = root, .base = base, .end = end });
    }
}

namespace {
/// @brief Keep a near sample on the same side of the attachment.
/// @details Fade the tangent plane away from the reference footprint.
/// @param sample Proposed position.
/// @param contact Rest contact in the bone frame.
/// @return Position after the support constraint.
Point support(Point sample, const orion::BoneContact& contact)
{
    constexpr float reach = .033F;
    constexpr float gap   = .001F;
    const float height    = glm::dot(sample - contact.point, contact.normal);
    const float amount    = 1 - glm::smoothstep(0.F, reach, std::abs(contact.gap));
    return sample + amount * std::max(0.F, gap - height) * contact.normal;
}

/// @brief Resolve contacts with the two moving surfaces.
/// @details Only displaced vertices need another collision query against the opposing bone.
/// @param bone Collision surface in its reference frame.
/// @param points Positions in the same frame.
/// @param indices Shared triangles.
/// @param active Changed samples. An empty vector activates all points.
/// @param clearance Target gap in metres.
/// @return True if the surface moved.
bool solve(orion::BoneSurface& bone, std::vector<Point>& points, const std::vector<std::size_t>& indices,
    std::vector<std::uint8_t>& active, float clearance)
{
    constexpr float tolerance       = 1.e-6F;
    const std::vector<Point> before = points;
    bone.track(points, indices, clearance, active);
    active.resize(points.size());
    bool moved = false;
    for (std::size_t i = 0; i < points.size(); ++i) {
        const bool changed = glm::distance(points.at(i), before.at(i)) > tolerance;
        active.at(i)       = static_cast<std::uint8_t>(changed);
        moved              = moved || changed;
    }
    return moved;
}
}

void HipBinding::prepare(const orion::Skeleton& pose, std::vector<Point>& positions, orion::PoseDevice* device)
{
    const std::vector<Point> route = obturatorPath(pose);
    for (const Anchor& anchor : m_anchors) {
        Point& vertex = positions.at(anchor.index);
        if (anchor.role == Root::Wrapped) {
            const Point offset = glm::mix(pose.orientation(Hip) * anchor.rest, anchor.rest, anchor.weight);
            vertex             = alongPath(route, anchor.fraction) + offset;
            continue;
        }
        if (anchor.role == Root::Rotator) {
            vertex = orion::attach(pose, { .joint = Hip, .offset = anchor.rest - m_pivot }, vertex, 1);
        }
        vertex = orion::attach(pose, { .joint = Pelvis, .offset = anchor.rest }, vertex, anchor.weight);
    }
    for (const Anchor& anchor : m_anchors) {
        Point& point = positions.at(anchor.index);
        point        = support(point, anchor.base);
    }
    const glm::quat rotation = pose.orientation(Hip);
    const glm::quat inverse  = glm::conjugate(rotation);
    const Point centre       = pose.position(Hip);
    for (const Anchor& anchor : m_anchors) {
        Point& point       = positions.at(anchor.index);
        const Point sample = m_pivot + inverse * (point - centre);
        point += rotation * (support(sample, anchor.end) - sample);
    }
    std::vector<Point> local;
    local.reserve(positions.size());
    for (const Point point : positions) {
        local.push_back(m_pivot + inverse * (point - centre));
    }
    m_femur.prepare(local, device);
    m_pelvis.prepare(positions, device);
}

bool HipBinding::constrain(
    const orion::Skeleton& pose, std::vector<Point>& positions, const std::vector<std::size_t>& indices)
{
    constexpr float margin            = .0005F;
    const std::vector<Point> attached = positions;
    resolve(pose, positions, indices, margin);
    if (!crosses(pose, positions, indices)) {
        return true;
    }
    // Restore the uncompressed material points before the wider clearance sweep.
    positions = attached;
    resolve(pose, positions, indices, 2 * margin);
    return !crosses(pose, positions, indices);
}

bool HipBinding::crosses(
    const orion::Skeleton& pose, const std::vector<Point>& positions, const std::vector<std::size_t>& indices) const
{
    if (m_pelvis.crosses(positions, indices)) {
        return true;
    }
    const glm::quat inverse = glm::conjugate(pose.orientation(Hip));
    const Point centre      = pose.position(Hip);
    std::vector<Point> local;
    local.reserve(positions.size());
    for (const Point position : positions) {
        local.push_back(m_pivot + inverse * (position - centre));
    }
    return m_femur.crosses(local, indices);
}

void HipBinding::resolve(
    const orion::Skeleton& pose, std::vector<Point>& positions, const std::vector<std::size_t>& indices, float margin)
{
    std::vector<std::uint8_t> active;
    constexpr int passes = 3;
    for (int pass = 0; pass < passes; ++pass) {
        if (!femoralContact(pose, positions, indices, active, margin) && (pass > 0)) {
            break;
        }
        if (pass == 0) {
            active.clear();
        }
        if (!solve(m_pelvis, positions, indices, active, margin)) {
            break;
        }
    }
}

bool HipBinding::femoralContact(const orion::Skeleton& pose, std::vector<Point>& positions,
    const std::vector<std::size_t>& indices, std::vector<std::uint8_t>& active, float margin)
{
    const glm::quat rotation = pose.orientation(Hip);
    const glm::quat inverse  = glm::conjugate(rotation);
    const Point centre       = pose.position(Hip);
    std::vector<Point> local(positions.size());
    for (std::size_t i = 0; i < positions.size(); ++i) {
        local.at(i) = m_pivot + inverse * (positions.at(i) - centre);
    }
    const bool moved = solve(m_femur, local, indices, active, margin);

    for (std::size_t i = 0; i < positions.size(); ++i) {
        if (active.at(i) != 0) {
            positions.at(i) = centre + rotation * (local.at(i) - m_pivot);
        }
    }
    return moved;
}
}
