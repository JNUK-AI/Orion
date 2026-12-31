#pragma once
#include <array>
#include <cstddef>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <orion/World.h>
#include <vector>

namespace orion {
/// @brief Limit rotation from a joint's bind orientation.
/// @details With an axis, retain only twist about that local hinge. Without one,
/// bound the shortest three-dimensional rotation by the maximum angle.
struct JointLimit final {
    std::optional<glm::vec3> axis { }; ///< Local hinge direction, normalised on construction.
    float minimum = -std::numbers::pi_v<float>; ///< Minimum hinge angle in radians.
    float maximum = std::numbers::pi_v<float>; ///< Upper angle in radians.
};

/// @brief Define one joint of a parent-first skeleton.
/// @details Offsets are in the parent frame. The single root uses model coordinates.
struct Joint final {
    std::optional<std::size_t> parent { }; ///< Index of an earlier joint, absent for the root.
    glm::vec3 offset { 0 }; ///< Pivot offset in metres.
    glm::quat rest { 1, 0, 0, 0 }; ///< Local orientation at bind time.
    JointLimit limit { }; ///< Permitted rotations relative to rest.
};

/// @brief Pose a hierarchy of rigid joints in model coordinates.
/// @details Copies share immutable bind data and have independent rotations.
/// Joint access outside the hierarchy throws std::out_of_range.
class Skeleton final {
public:
    /// @brief Build a skeleton in its bind pose.
    /// @details Reject invalid ancestry, non-finite input, zero rotations and invalid limits with
    /// std::invalid_argument.
    /// @param joints Parent-first definitions with one root.
    explicit Skeleton(std::vector<Joint> joints);

    /// @brief Restore the bind pose.
    /// @details Set all rotation deltas to the identity.
    void reset();

    /// @brief Read the parent of a joint.
    /// @details Return no index for the root. Throw std::out_of_range for an unknown joint.
    /// @param index Joint to inspect.
    /// @return Parent index or an empty optional.
    std::optional<std::size_t> parent(std::size_t index) const;

    /// @brief Set a local rotation relative to rest.
    /// @details Enforce the joint limit and propagate the result. Reject an invalid quaternion with
    /// std::invalid_argument.
    /// @param index Joint to update.
    /// @param delta Local rotation after the bind orientation.
    void rotate(std::size_t index, glm::quat delta);

    /// @brief Request a rotation in model space.
    /// @details Apply the local limit. Reject an invalid quaternion with std::invalid_argument.
    /// @param index Joint to update.
    /// @param desired Absolute orientation.
    void orient(std::size_t index, glm::quat desired);

    /// @brief Aim the two links that lead to an end joint.
    /// @details Use the nearest reachable radius and the guide side of the target line.
    /// For a straight chain the middle hinge must be perpendicular to the links.
    /// Other limits can leave a residual. Reject missing links, zero lengths or invalid points with
    /// std::invalid_argument.
    /// @param end Index of the hand, ankle or other end joint.
    /// @param target Requested end position in model metres.
    /// @param guide Point on the desired side of the bend in model metres.
    /// @return Distance to the target after applying limits, in metres.
    float reach(std::size_t end, glm::vec3 target, glm::vec3 guide);

    /// @brief Get a pivot position.
    /// @details Include the complete parent chain.
    /// @param index Joint index.
    /// @return Position in model metres.
    glm::vec3 position(std::size_t index) const;

    /// @brief Get a joint orientation.
    /// @details Include the complete parent chain.
    /// @param index Joint index.
    /// @return Unit quaternion in model space.
    glm::quat orientation(std::size_t index) const;

    /// @brief Get a rigid attachment transform.
    /// @details Map a joint-local object into model space.
    /// @param index Joint index.
    /// @return Homogeneous transform with translation in metres.
    glm::mat4 matrix(std::size_t index) const;

private:
    friend class Skin;
    /// @brief Compose the parent and bind rotations.
    /// @details Exclude the local delta.
    /// @param index Joint index.
    /// @return Model orientation at zero local rotation.
    glm::quat basis(std::size_t index) const;

    /// @brief Update the forward pose from an edited joint.
    /// @details Parent indices precede children. Recompute the suffix in a single pass.
    /// @param first First index to update.
    void propagate(std::size_t first);

    std::shared_ptr<const std::vector<Joint>> m_joints; ///< Shared bind hierarchy.
    std::vector<glm::quat> m_local; ///< Constrained local deltas.
    std::vector<glm::quat> m_global; ///< Model orientations.
    std::vector<glm::vec3> m_positions; ///< Model pivots in metres.
};

/// @brief Assign a joint to a vertex.
/// @details Zero weight disables this entry.
struct Influence final {
    std::size_t joint = 0; ///< Joint index.
    float weight      = 0; ///< Non-negative linear blend contribution.
};

/// @brief Supply up to four contributions per triangle corner.
/// @details At least one contribution must be positive.
using Weights = std::array<Influence, 4>;

/// @brief Bind an immutable triangle mesh to a skeleton.
/// @details Store inverse bind transforms once. A pose copy can deform this skin independently.
class Skin final {
public:
    /// @brief Bind geometry in the skeleton's rest coordinates.
    /// @details Normalise per-vertex weights. Throw std::invalid_argument for missing triangles,
    /// mismatched counts, invalid indices or invalid weights.
    /// @param skeleton Source of the bind hierarchy. The current pose has no effect.
    /// @param mesh Shared rest mesh in model metres.
    /// @param weights One group of influences for each corner.
    Skin(const Skeleton& skeleton, Mesh mesh, std::vector<Weights> weights);

    /// @brief Blend joint transforms and restore unit normals.
    /// @details Retain other vertex attributes and previous snapshots. Use the strongest
    /// influence for cancelling normals. Throw std::invalid_argument for unrelated hierarchies.
    /// @param pose Current skeleton or one of its copies.
    /// @return New immutable mesh in model coordinates for all render passes.
    Mesh deform(const Skeleton& pose) const;

private:
    std::shared_ptr<const std::vector<Joint>> m_joints; ///< Identity of the bind hierarchy.
    Mesh m_mesh; ///< Shared rest geometry.
    std::vector<Weights> m_weights; ///< Normalised contributions.
    std::vector<glm::mat4> m_inverse; ///< Model-to-bind transforms.
};
}
