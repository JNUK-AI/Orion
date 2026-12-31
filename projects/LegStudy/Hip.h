#pragma once
#include "Leg.h"
#include <cstddef>
#include <cstdint>
#include <orion/Attachment.h>
#include <orion/Collision.h>
#include <vector>

namespace LegStudy {
/// @brief Identify the attachment model of a source surface.
/// @details A wrapped muscle and its tendon use the same material coordinates.
enum class Root { Free, Pelvic, Rotator, Wrapped };

/// @brief Route the obturator internus around the lesser sciatic notch.
/// @details Use pelvic landmarks and the moving femoral insertion.
/// @param pose Current leg skeleton.
/// @return Tendon centre line in model metres.
std::vector<Point> obturatorPath(const orion::Skeleton& pose);

/// @brief Test a proposed hip pose against the rigid atlas.
/// @details Bone contact does not depend on the selected display layers.
class HipJoint final {
public:
    /// @brief Capture the two rigid surfaces.
    /// @details Load the same assets as the visible skeleton.
    HipJoint();

    /// @brief Reject a combined rotation that would cause bone penetration.
    /// @details Retain the previous angles on rejection. Other settings remain independent.
    /// @param pose Candidate skeletal pose.
    /// @param candidate Controls to update.
    /// @param previous Last accepted pose in degrees.
    /// @return True when the player can use the proposed frame.
    bool accept(const orion::Skeleton& pose, Settings& candidate, const Angles& previous) const;

private:
    orion::CollisionSurface m_socket; ///< Pelvis in the model frame.
    orion::Mesh m_femur; ///< Rigid femur in the bind pose.
};

/// @brief Bind visible muscle points to the pelvic and femoral surfaces.
/// @details Store reference geometry and material coordinates separately from the current frame.
class HipBinding final {
public:
    /// @brief Prepare the two contact surfaces.
    /// @details The atlas and the bind pose use the same model frame.
    /// @param bind Neutral skeleton.
    /// @param pelvis Reference pelvis mesh.
    /// @param femur Reference femur mesh.
    HipBinding(const orion::Skeleton& bind, const orion::Mesh& pelvis, const orion::Mesh& femur);

    /// @brief Capture one shared surface sample.
    /// @details Preserve the local offset of each attachment footprint.
    /// @param root Source tissue role.
    /// @param point Bind position in metres.
    /// @param index Sample index.
    void add(Root root, Point point, std::size_t index);

    /// @brief Prepare material points before contact.
    /// @details Apply pelvic and femoral support once. Warm queries in both bone frames.
    /// @param pose Candidate joint transforms.
    /// @param positions Skinned points to adjust.
    /// @param device Optional compute device for this frame.
    void prepare(const orion::Skeleton& pose, std::vector<Point>& positions, orion::PoseDevice* device);

    /// @brief Apply contact to the current surface.
    /// @details Work on shared points before the construction of normals.
    /// @param pose Current joint frames.
    /// @param positions Skinned samples in model metres.
    /// @param indices Triangle corner indices.
    /// @return False when both contact sweeps leave a crossing.
    [[nodiscard]] bool constrain(
        const orion::Skeleton& pose, std::vector<Point>& positions, const std::vector<std::size_t>& indices);

private:
    /// @brief Alternate femoral and pelvic contact in their own reference frames.
    /// @details Stop when no sample moves or the iteration budget expires.
    /// @param pose Current skeletal pose.
    /// @param positions Surface to correct in model metres.
    /// @param indices Shared triangle indices.
    /// @param margin Requested separation in metres.
    void resolve(const orion::Skeleton& pose, std::vector<Point>& positions, const std::vector<std::size_t>& indices,
        float margin);

    /// @brief Check both bones after the last correction.
    /// @details A correction against one bone can move a face into another.
    /// @param pose Current frames.
    /// @param positions Surface points in model metres.
    /// @param indices Triangle corners.
    /// @return True for a transverse crossing.
    [[nodiscard]] bool crosses(const orion::Skeleton& pose, const std::vector<Point>& positions,
        const std::vector<std::size_t>& indices) const;

    /// @brief Resolve contacts on the moving bone.
    /// @details Transform only corrected samples back to model space.
    /// @param pose Current femoral frame.
    /// @param positions Surface in model metres.
    /// @param indices Triangle corners.
    /// @param active Candidate points on entry and corrected points on return.
    /// @param margin Requested separation in metres.
    /// @return True if a sample moved.
    [[nodiscard]] bool femoralContact(const orion::Skeleton& pose, std::vector<Point>& positions,
        const std::vector<std::size_t>& indices, std::vector<std::uint8_t>& active, float margin);

    /// @brief Retain the local coordinates for one surface sample.
    /// @details The source role distinguishes fixed and routed material points.
    struct Anchor final {
        std::size_t index; ///< Shared point.
        Point rest; ///< Reference point or offset from the tendon.
        float weight; ///< Pelvic influence.
        Root role; ///< Attachment rule.
        float fraction = 0; ///< Material location on the route.
        orion::BoneContact base { }; ///< Pelvic support.
        orion::BoneContact end { }; ///< Femoral support.
    };
    orion::BoneSurface m_pelvis; ///< Fixed pelvis.
    orion::BoneSurface m_femur; ///< Moving femur in the neutral frame.
    Point m_pivot; ///< Femoral head in metres.
    std::vector<Point> m_route; ///< Reference path.
    std::vector<Anchor> m_anchors; ///< Constrained surface positions.
};
}
