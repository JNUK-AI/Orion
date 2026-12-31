#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <stdexcept>
#include <utility>
#include <vector>

namespace orion {
namespace {
constexpr float epsilon = 1.e-6F; ///< Threshold for a direction without a stable orientation.
constexpr glm::quat identity { 1, 0, 0, 0 }; ///< No rotation.

/// @brief Validate a finite nonzero orientation.
/// @details Throw std::invalid_argument before changing any pose.
/// @param rotation Input rotation.
/// @return Canonical unit quaternion on the shorter arc.
glm::quat unit(glm::quat rotation)
{
    const float magnitude = glm::length(rotation);
    if (!std::isfinite(magnitude) || (magnitude <= epsilon)) {
        throw std::invalid_argument("Invalid joint rotation");
    }
    return rotation / (glm::dot(rotation, identity) < 0 ? -magnitude : magnitude);
}

/// @brief Check the local rotation domain.
/// @details The domain must contain the bind pose. Reject invalid limits with std::invalid_argument.
/// @param limit Joint constraint to validate and normalise.
void validateLimit(JointLimit& limit)
{
    constexpr float halfTurn = std::numbers::pi_v<float>;
    if (!std::isfinite(limit.minimum) || !std::isfinite(limit.maximum)) {
        throw std::invalid_argument("Non-finite joint limits");
    }
    if ((limit.minimum < -halfTurn) || (limit.minimum > 0) || (limit.maximum < 0) || (limit.maximum > halfTurn)) {
        throw std::invalid_argument("Joint angles must include zero within a half-turn");
    }
    if (limit.axis) {
        const float magnitude = glm::length(*limit.axis);
        if (!std::isfinite(magnitude) || (magnitude <= epsilon)) {
            throw std::invalid_argument("Invalid hinge axis");
        }
        *limit.axis /= magnitude;
    }
}

/// @brief Constrain a normalised local rotation.
/// @details Project the quaternion onto the hinge for signed twist. A pure
/// perpendicular half-turn has no preferred twist and selects rest.
/// @param rotation Shortest local rotation.
/// @param limit Normalised joint constraint.
/// @return Delta relative to bind.
glm::quat bounded(glm::quat rotation, const JointLimit& limit)
{
    if (limit.axis) {
        const float twist = glm::dot(rotation, glm::quat(0, *limit.axis));
        const float real  = glm::dot(rotation, identity);
        if ((std::abs(twist) < epsilon) && (real < epsilon)) {
            return identity;
        }
        // Both signs represent the same half-turn. Resolve it towards the permitted arc.
        const float halfTurn = limit.maximum >= -limit.minimum ? std::numbers::pi_v<float> : -std::numbers::pi_v<float>;
        const float angle    = real < epsilon ? halfTurn : 2 * std::atan2(twist, real);
        return glm::angleAxis(std::clamp(angle, limit.minimum, limit.maximum), *limit.axis);
    }
    const float angle = glm::angle(rotation);
    if (angle <= limit.maximum) {
        return rotation;
    }
    return glm::slerp(identity, rotation, limit.maximum / angle);
}
}

JointLimit JointLimit::calibratedHinge(glm::vec3 direction, float bindAngle, float lower, float upper)
{
    JointLimit limit { .axis = direction, .minimum = lower - bindAngle, .maximum = upper - bindAngle };
    validateLimit(limit);
    return limit;
}

Skeleton::Skeleton(std::vector<Joint> joints)
    : m_local(joints.size(), identity)
    , m_global(joints.size())
    , m_positions(joints.size())
{
    if (joints.empty()) {
        throw std::invalid_argument("Missing skeleton root");
    }
    for (std::size_t index = 0; index < joints.size(); ++index) {
        Joint& joint = joints.at(index);
        if (joint.parent ? (*joint.parent >= index) : (index != 0)) {
            throw std::invalid_argument("Expected one root and parent-first joints");
        }
        if (!std::isfinite(glm::length(joint.offset))) {
            throw std::invalid_argument("Invalid joint offset");
        }
        joint.rest = unit(joint.rest);
        validateLimit(joint.limit);
    }
    m_joints = std::make_shared<const std::vector<Joint>>(std::move(joints));
    propagate(0);
}

glm::quat Skeleton::basis(std::size_t index) const
{
    const Joint& joint = m_joints->at(index);
    return joint.parent ? orientation(*joint.parent) * joint.rest : joint.rest;
}

void Skeleton::propagate(std::size_t first)
{
    for (std::size_t index = first; index < m_joints->size(); ++index) {
        const Joint& joint = m_joints->at(index);
        m_global.at(index) = glm::normalize(basis(index) * m_local.at(index));
        m_positions.at(index)
            = joint.parent ? position(*joint.parent) + orientation(*joint.parent) * joint.offset : joint.offset;
    }
}

std::optional<std::size_t> Skeleton::parent(std::size_t index) const
{
    return m_joints->at(index).parent;
}

void Skeleton::reset()
{
    std::ranges::fill(m_local, identity);
    propagate(0);
}

void Skeleton::rotate(std::size_t index, glm::quat delta)
{
    m_local.at(index) = bounded(unit(delta), m_joints->at(index).limit);
    propagate(index);
}

void Skeleton::orient(std::size_t index, glm::quat desired)
{
    rotate(index, glm::conjugate(basis(index)) * unit(desired));
}

glm::vec3 Skeleton::position(std::size_t index) const
{
    return m_positions.at(index);
}

glm::quat Skeleton::orientation(std::size_t index) const
{
    return m_global.at(index);
}

glm::mat4 Skeleton::matrix(std::size_t index) const
{
    return glm::translate(glm::mat4(1), position(index)) * glm::mat4_cast(orientation(index));
}

namespace {
/// @brief Choose a stable perpendicular to the target line.
/// @details Use the least aligned fallback plane for a collinear guide.
/// @param axis Unit target direction.
/// @param guide Offset of the bend guide.
/// @return Unit direction towards the side of the bend.
glm::vec3 perpendicular(glm::vec3 axis, glm::vec3 guide)
{
    const glm::vec3 plane = guide - axis * glm::dot(guide, axis);
    if (glm::length(plane) > epsilon) {
        return glm::normalize(plane);
    }
    const glm::vec3 fallback
        = std::abs(glm::dot(axis, glm::vec3(1, 0, 0))) < .8F ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
    return glm::normalize(glm::cross(axis, fallback));
}

/// @brief Describe the target plane of a two-link chain.
/// @details The model uses a positive bend towards the selected guide.
struct Bend final {
    glm::vec3 upper; ///< First link direction.
    glm::vec3 lower; ///< Second link direction.
    glm::vec3 normal; ///< Positive hinge direction.
};

/// @brief Solve the triangle in the plane of the guide.
/// @details Reduce the attainable range for a limited straight elbow.
/// A coincident target with equal lengths folds back along the guide.
/// @param joint Middle joint in its bind pose.
/// @param end Distal offset from the middle joint.
/// @param target Offset from the proximal joint in metres.
/// @param guide Offset from the proximal joint in metres.
/// @return Unit directions for the requested pose.
Bend triangle(const Joint& joint, glm::vec3 end, glm::vec3 target, glm::vec3 guide)
{
    const glm::vec3 first = glm::conjugate(joint.rest) * joint.offset;
    const float upper     = glm::length(first);
    const float lower     = glm::length(end);
    const float distance  = glm::length(target);
    if ((upper <= epsilon) || (lower <= epsilon) || !std::isfinite(distance) || !std::isfinite(glm::length(guide))) {
        throw std::invalid_argument("Invalid two-link chain or target");
    }
    const glm::vec3 axis = distance > epsilon ? target / distance : glm::vec3(1, 0, 0);
    const glm::vec3 pole = perpendicular(axis, guide);
    const float angle    = joint.limit.axis ? std::max(-joint.limit.minimum, joint.limit.maximum) : joint.limit.maximum;
    const float inner    = std::abs(upper - lower);
    const bool straight  = glm::dot(first / upper, end / lower) > 1 - epsilon;
    const float minimum  = straight ? std::sqrt((inner * inner) + (2 * upper * lower * (1 + std::cos(angle)))) : inner;
    const float radius   = std::clamp(distance, std::min(minimum, upper + lower), upper + lower);

    const float offset
        = radius > epsilon ? ((radius * radius) + ((upper - lower) * (upper + lower))) / (2 * radius) : 0.F;
    const float height = std::sqrt(std::max(0.F, (upper * upper) - (offset * offset)));

    const glm::vec3 bend = axis * offset + pole * height;
    return {
        .upper = glm::normalize(bend), .lower = glm::normalize(axis * radius - bend), .normal = glm::cross(pole, axis)
    };
}

/// @brief Orient a proximal link and align the hinge with the bend plane.
/// @details Rotation about the bone leaves the solved pivot unchanged.
/// @param base Initial model orientation.
/// @param joint Definition of the middle joint.
/// @param bend Solved directions.
/// @return Requested model orientation.
glm::quat proximal(glm::quat base, const Joint& joint, const Bend& bend)
{
    const glm::quat swing = glm::quat(glm::normalize(base * joint.offset), bend.upper) * base;
    if (!joint.limit.axis) {
        return swing;
    }
    const glm::vec3 hinge  = perpendicular(bend.upper, swing * joint.rest * (*joint.limit.axis));
    const glm::vec3 normal = joint.limit.maximum >= -joint.limit.minimum ? bend.normal : -bend.normal;
    const float twist      = std::atan2(glm::dot(bend.upper, glm::cross(hinge, normal)), glm::dot(hinge, normal));
    return glm::angleAxis(twist, bend.upper) * swing;
}
}

float Skeleton::reach(std::size_t end, glm::vec3 target, glm::vec3 guide)
{
    const Joint& tip = m_joints->at(end);
    if (!tip.parent) {
        throw std::invalid_argument("Two ancestors required for inverse kinematics");
    }
    const std::size_t middle = *tip.parent;
    const Joint& joint       = m_joints->at(middle);
    if (!joint.parent) {
        throw std::invalid_argument("Missing proximal link");
    }
    const std::size_t root = *joint.parent;
    const glm::vec3 start  = position(root);

    const Bend bend = triangle(joint, tip.offset, target - start, guide - start);
    orient(root, proximal(basis(root), joint, bend));
    const glm::quat frame     = basis(middle);
    const glm::vec3 direction = glm::normalize(frame * tip.offset);
    // At full flexion a shortest-arc rotation has no unique axis.
    // Use the authored hinge instead of an arbitrary perpendicular.
    const glm::vec3 cross = glm::cross(direction, bend.lower);
    if ((joint.limit.axis.has_value()) && (glm::length(cross) < epsilon) && (glm::dot(direction, bend.lower) < 0)) {
        rotate(middle, glm::quat(0, *joint.limit.axis));
    } else {
        orient(middle, glm::quat(direction, bend.lower) * frame);
    }
    return glm::distance(position(end), target);
}

namespace {
/// @brief Validate and normalise a set of contributions at bind time.
/// @details If the weights cannot form a convex blend, throw std::invalid_argument.
/// @param weights Corner contributions.
/// @param count Number of available joints.
/// @return Normalised contributions.
Weights normalise(Weights weights, std::size_t count)
{
    float sum = 0;
    for (const Influence& entry : weights) {
        if ((entry.weight < 0) || ((entry.weight > 0) && (entry.joint >= count))) {
            throw std::invalid_argument("Invalid joint influence");
        }
        sum += entry.weight;
    }
    if (!std::isfinite(sum) || (sum <= 0)) {
        throw std::invalid_argument("Missing or invalid total weight");
    }
    for (Influence& entry : weights) {
        entry.weight /= sum;
    }
    return weights;
}

/// @brief Apply a linear blend of rigid transforms to one corner.
/// @details Translate positions only. If the weighted directions cancel, use the strongest rotated normal.
/// @param vertex Copy of a bind corner to update.
/// @param weights Normalised contributions.
/// @param palette Bind-to-pose transforms for this snapshot.
void deformCorner(Vertex& vertex, const Weights& weights, const std::vector<glm::mat4>& palette)
{
    glm::vec3 point(0);
    glm::vec3 normal(0);
    glm::vec3 fallback(0);
    float strongest = 0;
    for (const Influence& entry : weights) {
        if (entry.weight <= 0) {
            continue;
        }
        const glm::mat4& change = palette.at(entry.joint);
        const glm::vec3 turned  = glm::mat3(change) * vertex.normal;
        point += entry.weight * glm::vec3(change * glm::vec4(vertex.position, 1));
        normal += entry.weight * turned;
        if (entry.weight > strongest) {
            strongest = entry.weight;
            fallback  = turned;
        }
    }
    vertex.position = point;
    vertex.normal   = glm::normalize(glm::length(normal) > epsilon ? normal : fallback);
}
}

Skin::Skin(const Skeleton& skeleton, Mesh mesh, std::vector<Weights> weights)
    : m_joints(skeleton.m_joints)
    , m_mesh(std::move(mesh))
    , m_weights(std::move(weights))
{
    constexpr std::size_t triangleCorners = 3;
    if (!m_mesh || m_mesh->empty() || ((m_mesh->size() % triangleCorners) != 0)
        || (m_mesh->size() != m_weights.size())) {
        throw std::invalid_argument("Expected one set of weights per triangle corner");
    }
    for (Weights& group : m_weights) {
        group = normalise(group, m_joints->size());
    }
    Skeleton bind = skeleton;
    bind.reset();
    m_inverse.reserve(m_joints->size());
    for (std::size_t index = 0; index < m_joints->size(); ++index) {
        m_inverse.push_back(glm::inverse(bind.matrix(index)));
    }
}

Mesh Skin::deform(const Skeleton& pose) const
{
    if (m_joints != pose.m_joints) {
        throw std::invalid_argument("Skin and pose must share a skeleton");
    }
    std::vector<glm::mat4> palette;
    palette.reserve(m_inverse.size());
    for (std::size_t index = 0; index < m_inverse.size(); ++index) {
        palette.push_back(pose.matrix(index) * m_inverse.at(index));
    }
    auto corners = std::make_shared<std::vector<Vertex>>(*m_mesh);
    for (std::size_t index = 0; index < corners->size(); ++index) {
        deformCorner(corners->at(index), m_weights.at(index), palette);
    }
    return corners;
}
namespace {
/// @brief Express a rigid bind displacement as a dual quaternion.
/// @details The real part is the rotation. The dual part carries half the translation.
struct Displacement final {
    glm::quat real; ///< Unit rotation of the bind displacement.
    glm::quat dual; ///< Translation times the rotation divided by two.
};

/// @brief Blend a single corner without shrinking a twisting cross section.
/// @details Align both parts to the strongest rotation before summing. Only the
/// vector part of the translation is used, so a parallel dual component cancels.
/// @param vertex Corner in the rest pose, updated in place.
/// @param weights Normalised joint influences.
/// @param palette Rigid bind displacements.
void rigidCorner(Vertex& vertex, const Weights& weights, const std::vector<Displacement>& palette)
{
    const Weights::const_iterator strongest = std::ranges::max_element(weights, { }, &Influence::weight);
    const glm::quat reference               = palette.at(strongest->joint).real;
    glm::quat rotation(0, 0, 0, 0);
    glm::quat offset(0, 0, 0, 0);
    for (const Influence& entry : weights) {
        if (entry.weight > 0) {
            const Displacement& part = palette.at(entry.joint);
            const float weight       = glm::dot(part.real, reference) < 0 ? -entry.weight : entry.weight;
            rotation += weight * part.real;
            offset += weight * part.dual;
        }
    }
    const float length = glm::length(rotation);
    rotation /= length;
    const glm::quat shift = (2.F / length) * offset * glm::conjugate(rotation);
    const glm::vec3 translation(glm::dot(shift, glm::quat(0, 1, 0, 0)), glm::dot(shift, glm::quat(0, 0, 1, 0)),
        glm::dot(shift, glm::quat(0, 0, 0, 1)));
    vertex.position = rotation * vertex.position + translation;
    vertex.normal   = glm::normalize(rotation * vertex.normal);
}
}

Mesh Skin::deformDualQuaternion(const Skeleton& pose) const
{
    if (m_joints != pose.m_joints) {
        throw std::invalid_argument("Skin and pose must share a skeleton");
    }
    constexpr float half = .5F;
    std::vector<Displacement> palette;
    palette.reserve(m_inverse.size());
    for (std::size_t index = 0; index < m_inverse.size(); ++index) {
        const glm::mat4 change = pose.matrix(index) * m_inverse.at(index);
        const glm::quat turn   = glm::normalize(glm::quat_cast(change));
        const glm::vec3 offset(change * glm::vec4(0, 0, 0, 1));
        palette.push_back({ .real = turn, .dual = half * glm::quat(0, offset) * turn });
    }
    auto corners = std::make_shared<std::vector<Vertex>>(*m_mesh);
    for (std::size_t index = 0; index < corners->size(); ++index) {
        rigidCorner(corners->at(index), m_weights.at(index), palette);
    }
    return corners;
}
}
