#pragma once
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <map>
#include <optional>
#include <orion/Namespace.h>
#include <string>
#include <vector>

namespace orion {
/// @brief Identify local coordinates without a geographic anchor.
/// @details Legacy project and control positions use this context.
inline constexpr char localFrame[] = "local/unlocated";

/// @brief Locate a point in a right-handed frame.
/// @details Use XYZ metres with positive Y up.
struct SpatialPoint final {
    std::string frame = localFrame; ///< Coordinate context.
    glm::dvec3 value { 0 }; ///< Position from the origin.
};

/// @brief Describe a displacement.
/// @details Positive components follow the named axes.
struct SpatialShift final {
    std::string frame; ///< Coordinate context.
    glm::dvec3 value; ///< Signed metres.
};

/// @brief Describe a unit direction.
/// @details Rotation preserves its length.
struct SpatialDirection final {
    std::string frame; ///< Coordinate context.
    glm::dvec3 value; ///< Unit vector along positive axes.
};

/// @brief Measure the motion of a point.
/// @details The position fixes the lever arm for angular motion.
struct SpatialVelocity final {
    SpatialPoint at; ///< Point and frame.
    glm::dvec3 value; ///< Signed metres per second in the same axes.
};

/// @brief Supply motion for a moving link.
/// @details Express both rates in parent axes at the same instant.
struct FrameMotion final {
    std::int64_t instant; ///< Sample time in nanoseconds from the graph epoch.
    std::optional<glm::dvec3> linear; ///< Origin velocity in metres per second.
    std::optional<glm::dvec3> angular; ///< Right hand rotation in radians per second.
};

/// @brief Define a rigid child pose in parent axes.
/// @details All frames have unit scale. Static links have no motion record.
struct FrameLink final {
    std::string child; ///< Unique child name.
    std::string parent; ///< Immediate parent name.
    std::int64_t start; ///< Inclusive start in nanoseconds.
    std::int64_t end; ///< Exclusive end in nanoseconds.
    glm::dvec3 origin { 0 }; ///< Child origin in metres.
    glm::dquat rotation { 1, 0, 0, 0 }; ///< Unit rotation from child to parent.
    std::optional<FrameMotion> motion = { }; ///< Required for moving frames.
};

/// @brief Resolve one immutable revision at one instant.
/// @details A new revision or instant requires a new graph. Invalid inputs throw invalid_argument.
class FrameGraph final {
public:
    /// @brief Check and compose the links.
    /// @details Reject cycles, missing parents, expired poses and incomplete rates.
    /// @param root Fixed reference frame.
    /// @param instant Nanoseconds from a common epoch.
    /// @param links Complete set of active links.
    FrameGraph(const std::string& root, std::int64_t instant, const std::vector<FrameLink>& links);
    /// @brief Transform a point.
    /// @details Apply rotation and translation.
    /// @param source Framed point.
    /// @param target Destination name.
    /// @return Position in destination metres.
    SpatialPoint point(const SpatialPoint& source, const std::string& target) const;
    /// @brief Transform a displacement.
    /// @details Do not apply translation.
    /// @param source Framed displacement.
    /// @param target Destination name.
    /// @return Displacement in destination metres.
    SpatialShift shift(const SpatialShift& source, const std::string& target) const;
    /// @brief Transform a unit direction.
    /// @details Check the length before rotation.
    /// @param source Framed unit vector.
    /// @param target Destination name.
    /// @return Direction in destination axes.
    SpatialDirection direction(const SpatialDirection& source, const std::string& target) const;
    /// @brief Transform the motion of a point.
    /// @details Include the angular contribution at the point in both frames.
    /// @param source Point and relative velocity.
    /// @param target Destination name.
    /// @return Destination point and velocity.
    SpatialVelocity velocity(const SpatialVelocity& source, const std::string& target) const;
    /// @brief Produce a camera offset.
    /// @details Narrow only the difference. Reject overflow.
    /// @param source Framed position.
    /// @param camera Framed optical centre.
    /// @return Local metres in camera frame axes.
    glm::vec3 render(const SpatialPoint& source, const SpatialPoint& camera) const;

private:
    /// @brief Cache one pose in root axes.
    /// @details Rates refer to the frame origin and orientation.
    struct Pose final {
        glm::dvec3 origin { 0 }; ///< Metres.
        glm::dquat rotation { 1, 0, 0, 0 }; ///< Rotation into root axes.
        glm::dvec3 linear { 0 }; ///< Metres per second.
        glm::dvec3 angular { 0 }; ///< Radians per second.
    };
    /// @brief Locate a checked pose.
    /// @details Reject unknown names.
    /// @param name Frame identifier.
    /// @return Pose owned by this graph.
    const Pose& pose(const std::string& name) const;
    /// @brief Add one pose to the current revision.
    /// @details The parent must already have a pose.
    /// @param link Validated parent relation.
    /// @param instant Requested time in nanoseconds.
    void attach(const FrameLink& link, std::int64_t instant);
    std::map<std::string, Pose> poses; ///< Poses at the current instant.
};
}
