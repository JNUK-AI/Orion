#pragma once
#include <cstddef>
#include <glm/vec3.hpp>
#include <memory>
#include <orion/Skeleton.h>
#include <span>
#include <vector>

namespace orion {
/// @brief Attach one point of a muscle to a joint.
/// @details Origins, guide points and insertions use the same bone-local frame.
struct MuscleSite final {
    std::size_t joint; ///< Index in the bind hierarchy.
    glm::vec3 offset { 0 }; ///< Position in metres relative to the joint.
};

/// @brief Measure a muscle at a given pose.
/// @details The scale preserves cylindrical volume for uniform longitudinal strain.
struct MusclePose final {
    std::vector<glm::vec3> points; ///< Ordered sites in model metres.
    float length      = 0; ///< Total length of the path in metres.
    float radialScale = 1; ///< Radius relative to the bind value.
};

/// @brief Track the origin, guide points and insertion of one muscle.
/// @details This is a geometric model. It does not compute forces or activation.
class MusclePath final {
public:
    /// @brief Record the path in the supplied reference pose.
    /// @details Throw std::invalid_argument for fewer than two sites, non-finite geometry or collapsed segments.
    /// @param bind Reference pose. Copies retain the hierarchy.
    /// @param sites Bone-local points in path order. Invalid indices throw std::out_of_range.
    MusclePath(const Skeleton& bind, std::vector<MuscleSite> sites);

    /// @brief Resolve a path against the current joint transforms.
    /// @details Reject unrelated hierarchies or degenerate geometry with std::invalid_argument.
    /// @param pose Current pose on the original skeleton.
    /// @return Model positions, path length and transverse scale.
    MusclePose sample(const Skeleton& pose) const;

private:
    std::vector<MuscleSite> m_sites; ///< Joint offsets in metres.
    std::shared_ptr<const std::vector<Joint>> m_joints; ///< Shared bind identity.
    float m_rest; ///< Length in the reference pose, in metres.
};

/// @brief Describe one posed muscle section.
/// @details The two perpendicular radius vectors include the current scale and taper.
struct MuscleSection final {
    glm::vec3 centre; ///< Centre on the muscle path in metres.
    glm::vec3 first; ///< First radius vector in metres.
    glm::vec3 second; ///< Second radius vector in metres.

    /// @brief Check the geometry of the ellipse.
    /// @details Throw std::invalid_argument for collapsed, skew or non-finite sections.
    void validate() const;

    /// @brief Project the full ellipse towards a surface or a contact plane.
    /// @details Both radius vectors contribute to the limiting distance.
    /// @param direction Unit vector in model space.
    /// @return Support distance in metres from the centre.
    float support(glm::vec3 direction) const;
};

/// @brief Transfer the support of moving elliptical sections to a surface.
/// @details Sample the outer envelope once per shared vertex in the same frame as the muscle.
class MuscleEnvelope final {
public:
    /// @brief Prepare a local influence region around each section.
    /// @details Copy the sections. Throw std::invalid_argument for invalid geometry or reach.
    /// @param sections Finite orthogonal sections with positive radii in metres.
    /// @param reach Maximum gap in metres. Each section limits this value to its larger diameter.
    MuscleEnvelope(std::span<const MuscleSection> sections, float reach);

    /// @brief Measure the outward displacement at a surface point.
    /// @details The strongest nearby section sets the lift. Duplicate samples have no cumulative effect.
    /// Throw std::invalid_argument for a non-finite point or invalid direction.
    /// @param point Surface position in metres.
    /// @param outward Non-zero outward direction in the same frame.
    /// @return Non-negative lift in metres. Empty envelopes give zero.
    float lift(glm::vec3 point, glm::vec3 outward) const;

private:
    /// @brief Cache the extent of one section.
    /// @details The enclosing sphere permits early rejection of distant points.
    struct Region final {
        MuscleSection section; ///< Geometry in the current pose.
        float reach; ///< Local range in metres.
        float extentSquared; ///< Squared sphere radius in square metres.
    };
    /// @brief Reject consecutive path sections together.
    /// @details The bound encloses each individual region, including its influence distance.
    struct Block final {
        glm::vec3 centre; ///< Sample used as the local origin.
        float extentSquared; ///< Squared maximum distance in square metres.
        std::size_t start; ///< First section in the block.
        std::size_t count; ///< Number of consecutive sections.
    };

    /// @brief Query the strongest section in a candidate block.
    /// @details Test each section against its own influence radius.
    /// @param block Contiguous range of sections.
    /// @param point Surface point in metres.
    /// @param normal Unit outward direction.
    /// @return Maximum displacement in metres.
    float blockLift(const Block& block, glm::vec3 point, glm::vec3 normal) const;

    std::vector<Block> m_blocks; ///< Coarse bounds for spatial rejection.
    std::vector<Region> m_regions; ///< Owned regions for this pose.
};
}
