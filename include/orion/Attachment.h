#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/vec3.hpp>
#include <memory>
#include <optional>
#include <orion/Muscle.h>
#include <orion/World.h>
#include <span>
#include <vector>

namespace orion {
class PoseDevice;
struct DistanceTree;
/// @brief Constrain a deformed surface point to a moving attachment.
/// @details Throw std::invalid_argument for invalid data or std::out_of_range for an unknown joint.
/// @param pose Current skeleton.
/// @param site Target in the local bone frame.
/// @param freePoint Unconstrained position in model metres.
/// @param weight Influence from zero to one.
/// @return Constrained point in model metres.
glm::vec3 attach(const Skeleton& pose, MuscleSite site, glm::vec3 freePoint, float weight);

/// @brief Define a spherical tendon guide.
/// @details The side selects the bend for a path through the centre.
struct TendonGuide final {
    glm::vec3 centre; ///< Centre in model metres.
    float radius; ///< Positive effective radius in metres.
    glm::vec3 side; ///< Preferred outward direction for a diameter.
};

/// @brief Route a taut tendon around a guide with exterior tangent segments.
/// @details Return the original endpoints for a clear path. Throw std::invalid_argument for
/// non-finite or degenerate input and endpoints inside the guide.
/// @param start First endpoint in metres.
/// @param end Second endpoint in metres.
/// @param guide Spherical obstacle in the same frame.
/// @return Ordered path including both endpoints.
std::vector<glm::vec3> wrapTendon(glm::vec3 start, glm::vec3 end, TendonGuide guide);

/// @brief Describe the nearest point on a rigid surface.
/// @details Negative clearance indicates penetration.
struct BoneContact final {
    glm::vec3 point; ///< Surface position in metres.
    glm::vec3 normal; ///< Unit outward direction.
    float gap; ///< Signed clearance in metres.
};

/// @brief Detect and resolve muscle contact with a bone.
/// @details Supply a closed triangle mesh with outward winding. All queries use its reference frame.
/// Copies share immutable geometry. Construct once for each bone.
class BoneSurface final {
public:
    /// @brief Index the bone triangles.
    /// @details Throw std::invalid_argument for absent, incomplete, non-finite or degenerate triangles.
    /// @param bone Reference mesh. The caller can release the mesh after construction.
    explicit BoneSurface(const Mesh& bone);

    /// @brief Warm the distance cache for a set of material points.
    /// @details An unchanged sample in this bone frame retains its result. Reject non-finite inputs.
    /// @param points Sample positions in metres.
    /// @param device Optional compute device borrowed for this call.
    /// @return Number of new queries after conservative separation tests.
    std::size_t prepare(std::span<const glm::vec3> points, PoseDevice* device);

    /// @brief Find the nearest position and signed distance.
    /// @details Throw std::invalid_argument for a non-finite position.
    /// @param point Position in bone metres.
    /// @return Surface contact in the same frame.
    [[nodiscard]] BoneContact sample(glm::vec3 point) const;

    /// @brief Test a deformed muscle for transverse crossings.
    /// @details Use the spatial index to test complete triangles. Tangency and containment require separate
    /// gap checks. Throw std::invalid_argument for malformed input.
    /// @param points Shared vertices in bone metres.
    /// @param indices Three indices per triangle.
    /// @return True for a transverse crossing.
    [[nodiscard]] bool crosses(const std::vector<glm::vec3>& points, std::span<const std::size_t> indices) const;

    /// @brief Project penetrating muscle samples and crossing faces out of the bone.
    /// @details Apply a bounded iterative correction to shared vertices. This discrete solver does not
    /// guarantee convergence for trapped or folded triangles. Reject malformed inputs with std::invalid_argument.
    /// @param points Mutable surface points in bone metres.
    /// @param indices Three indices per triangle.
    /// @param margin Non-negative target clearance in metres at contact.
    /// @param active Optional byte per vertex. A non-zero flag marks a changed point and its incident faces.
    void separate(std::vector<glm::vec3>& points, std::span<const std::size_t> indices, float margin,
        std::span<const std::uint8_t> active = { }) const;

    /// @brief Resolve contact and retain the coordinates of clear faces.
    /// @details Use one surface per solver. A change to any corner requires another test.
    /// The correction, input validation and convergence limits are the same as for separate.
    /// @param points Mutable surface points in bone metres.
    /// @param indices Three indices per triangle.
    /// @param margin Non-negative target clearance in metres.
    /// @param active Optional byte per vertex to select changed material points.
    void track(std::vector<glm::vec3>& points, std::span<const std::size_t> indices, float margin,
        std::span<const std::uint8_t> active = { });

private:
    /// @brief Retain the three corners of a clear triangle.
    /// @details An empty record needs a full test.
    using Certificate = std::optional<std::array<glm::vec3, 3>>;

    /// @brief Project individual points before testing faces.
    /// @details Check all indices before the first correction.
    /// @param points Mutable points in bone coordinates.
    /// @param indices Corner indices.
    /// @param margin Contact clearance in metres.
    /// @param active Changed point mask.
    /// @return Initial face correction mask.
    [[nodiscard]] std::vector<std::uint8_t> project(std::vector<glm::vec3>& points,
        std::span<const std::size_t> indices, float margin, std::span<const std::uint8_t> active) const;
    std::vector<Certificate> m_clear; ///< Last clear positions for each face on this bone.
    /// @brief Store the spatial index for closest point and triangle queries.
    /// @details Each leaf owns a range of the triangle list.
    struct Index;
    /// @brief Retain one nearest surface point in the immutable bone frame.
    /// @details An empty entry carries no distance certificate.
    struct Probe final {
        glm::vec3 input { }; ///< Local query coordinates.
        glm::vec3 hit { }; ///< Closest point in bone coordinates.
        float gap  = 0; ///< Signed distance in metres.
        bool valid = false; ///< True after the first query.
    };
    /// @brief Bound the movement of an exterior point.
    /// @details The distance to a closed surface can decrease by at most the length of the motion.
    /// @param index Shared sample index.
    /// @param point New position in bone coordinates.
    /// @param margin Required separation in metres.
    /// @return True when the point stays outside the contact margin.
    [[nodiscard]] bool distant(std::size_t index, glm::vec3 point, float margin) const;
    /// @brief Calculate the distance for each new sample.
    /// @details Use the scalar search for a small batch or a deep tree.
    /// @param queries Positions in bone coordinates.
    /// @param device Optional device on the calling thread.
    /// @return Closest points and signed distances in metres.
    [[nodiscard]] std::vector<glm::vec4> distances(std::span<const glm::vec3> queries, PoseDevice* device) const;
    /// @brief Find a reusable correction or perform an exact search.
    /// @details Recompute the normal for a sample on the boundary.
    /// @param index Material index.
    /// @param point Current point.
    /// @return Signed contact.
    [[nodiscard]] BoneContact cached(std::size_t index, glm::vec3 point) const;
    std::vector<Probe> m_probes; ///< Session-local results.
    std::shared_ptr<const Index> m_index; ///< Immutable bone geometry.
};
}
