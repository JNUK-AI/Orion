#pragma once
#include <array>
#include <cstddef>
#include <glm/gtc/quaternion.hpp>
#include <optional>
#include <orion/World.h>
#include <span>
#include <vector>

namespace orion {
class Skeleton;

/// @brief Describe the solid within a radius of a segment.
/// @details All dimensions are in metres. Equal endpoints describe a sphere.
struct Capsule final {
    glm::vec3 start { 0 }; ///< First centre.
    glm::vec3 end { 0 }; ///< Last centre.
    float radius = 0; ///< Non-negative radius.
};

/// @brief Measure the signed surface gap between two capsules.
/// @details Throw std::invalid_argument for non-finite inputs or negative radii.
/// @param first First solid.
/// @param second Second solid in the same frame.
/// @return Clearance in metres. A negative result denotes penetration.
double capsuleGap(const Capsule& first, const Capsule& second);

/// @brief Attach a collision shape to a joint or to the model.
/// @details The shape follows the full rigid pose of its optional joint.
struct Collider final {
    std::optional<std::size_t> joint { }; ///< Empty for a fixed model-space obstacle.
    Capsule shape { }; ///< Local segment and radius.
};

/// @brief Specify a pair of solids that must stay apart.
/// @details List the required pairs explicitly so connected links can share a pivot.
struct CollisionPair final {
    Collider first; ///< First attachment.
    Collider second; ///< Second attachment.
    float margin = 0; ///< Additional non-negative clearance in metres.
};

/// @brief Measure the smallest remaining clearance in a pose.
/// @details Throw std::out_of_range for missing joints and std::invalid_argument for invalid geometry or margins.
/// @param pose Joint transforms in model space.
/// @param pairs Borrowed self-collision and obstacle pairs.
/// @return Minimum signed gap less the margin in metres, or positive infinity for an empty list.
double poseClearance(const Skeleton& pose, std::span<const CollisionPair> pairs);

/// @brief Limit the angle between the distal link and an attachment direction.
/// @details The approach cone constrains bending without locking axial twist.
struct Approach final {
    glm::vec3 direction; ///< Nonzero forward direction in model space.
    float angle; ///< Half-angle from zero to pi in radians.
};

/// @brief Describe a collision-aware two-link request.
/// @details Joint positions and rotations use the model frame.
struct ReachGoal final {
    std::size_t joint; ///< End joint with two ancestors.
    glm::vec3 target; ///< Desired pivot in metres.
    glm::vec3 guide; ///< Preferred bend side in metres.
    float tolerance = .0001F; ///< Maximum permitted position error in metres.
    std::optional<Approach> approach { }; ///< Optional bend limit at the end.
    std::optional<glm::quat> orientation { }; ///< Desired end orientation subject to the joint limit.
};

/// @brief Solve a constrained reach without penetrating any selected pair.
/// @details Try the preferred guide first. Search a finite circle of alternative guides.
/// Preserve the initial pose on failure or exception. Invalid input throws std::invalid_argument
/// or std::out_of_range. A failed search does not prove infeasibility.
/// @param pose Skeleton to update on success.
/// @param goal Two-link target and limits.
/// @param pairs Required separations after the pose change.
/// @return True when the accepted pose meets every separation and the requested tolerance.
bool reachAvoiding(Skeleton& pose, const ReachGoal& goal, std::span<const CollisionPair> pairs);

/// @brief Represent a triangle in a common frame.
/// @details Each corner uses Cartesian coordinates in metres.
using CollisionTriangle = std::array<glm::vec3, 3>;

/// @brief Test a pair of triangles for a transverse crossing.
/// @details Exclude coplanar contact and common edges.
/// @param first First triangle in metres.
/// @param second Second triangle in the same frame.
/// @return True for a common interior segment.
bool trianglesCross(const CollisionTriangle& first, const CollisionTriangle& second);

/// @brief Capture transformed triangles for surface intersection queries.
/// @details The snapshot owns its triangles. Queries detect transverse crossings.
/// Coplanar contact and complete containment are outside this surface test.
class CollisionSurface final {
public:
    /// @brief Transform the corners and cache the bounds.
    /// @details Throw std::invalid_argument for missing triangles or non-finite positions.
    /// @param mesh Non-empty triangle list, borrowed during construction.
    /// @param model Affine transform into the common query frame.
    explicit CollisionSurface(const Mesh& mesh, const glm::mat4& model = glm::mat4(1));

    /// @brief Test for penetration across a pair of triangles.
    /// @details Reject disjoint bounds before intersecting the two triangle planes.
    /// @param other Snapshot in the same frame.
    /// @return True for an overlapping interior segment across both faces.
    bool crosses(const CollisionSurface& other) const;

private:
    /// @brief Store one closed interval on each coordinate axis.
    /// @details A zero extent permits planar triangles.
    struct Bounds final {
        glm::vec3 low; ///< Minimum corner.
        glm::vec3 high; ///< Maximum corner.
        /// @brief Test the projected intervals.
        /// @details Retain touching bounds for the triangle check.
        /// @param other Second box.
        /// @return True for overlapping bounds.
        bool overlaps(const Bounds& other) const;
    };
    /// @brief Cache one facet and its spatial bounds.
    /// @details Corners use the common frame in metres.
    struct Face final {
        CollisionTriangle points; ///< Triangle corners.
        Bounds bounds; ///< Conservative bounds.
    };
    /// @brief Group adjacent triangles for conservative rejection.
    /// @details The half-open index range remains valid when the surface is copied.
    struct Group final {
        Bounds bounds; ///< Combined extent.
        std::size_t first; ///< First face.
        std::size_t end; ///< Past the last face.
    };
    /// @brief Check the faces in two overlapping groups.
    /// @details Retain the exact crossing predicate for every candidate pair.
    /// @param group Face range in this surface.
    /// @param other Opposing surface.
    /// @param range Face range in the opposing surface.
    /// @return True for a transverse crossing.
    [[nodiscard]] bool intersects(const Group& group, const CollisionSurface& other, const Group& range) const;
    std::vector<Group> m_groups; ///< Bounds of consecutive face groups.
    Bounds m_bounds { }; ///< Bounds of the full surface.
    std::vector<Face> m_faces; ///< Transformed triangles in source order.
};
}
