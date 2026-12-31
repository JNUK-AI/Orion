#pragma once
#include "Anatomy.h"
#include <orion/Skeleton.h>
#include <orion/World.h>

namespace ArmStudy {
/// @brief Fit the elbow and radioulnar joints.
/// @details The distal hand frame inherits both rotations.
/// @return Skeleton in the neutral position.
orion::Skeleton forearm();

/// @brief Bind the two ends and guide points of each muscle.
/// @details Local offsets use the neutral atlas registration.
/// @param rig Reference arm.
/// @return Ordered set of attachments.
Paths attachments(const orion::Skeleton& rig);

/// @brief Publish rigid bone transforms and moving attachment sites.
/// @details Retain the humerus as the common reference for the skin and the garment.
/// @param arm Study assets.
/// @param rig Accepted pose.
/// @param sample Output frame.
void articulate(const Arm& arm, const orion::Skeleton& rig, Sample& sample);

/// @brief Resolve the elastic response of the eleven muscle paths.
/// @details The sections in the result feed the skin, sleeve and muscle mesh.
/// @param tissues Unloaded paths after articulation.
/// @return Geometry and compressive stress in pascals.
orion::TissueSolution settleMuscles(const Tissues& tissues);

/// @brief Prepare the skin response from the accepted geometry.
/// @details Reuse the pressure solution for all layers.
/// @param state Solved tissue state.
/// @return Influence regions in model space.
orion::MuscleEnvelope muscleEnvelope(const orion::TissueSolution& state);

/// @brief Draw the deformed tissue with optional pressure colours.
/// @details Use the same pressure scale as the panel. Keep the same positions in both views.
/// @param state Solved tissue state.
/// @param pressure Show pressure in the overlay.
/// @return Triangle list for all muscles in path order.
orion::Mesh muscleMesh(const orion::TissueSolution& state, bool pressure);

/// @brief Prepare the posed muscle sections for the skin and sleeve.
/// @details Use the same centres, radii and orientation as the muscle view.
/// @param tissues Accepted muscle paths.
/// @return Local influence regions in model space.
orion::MuscleEnvelope muscleEnvelope(const Tissues& tissues);

/// @brief Retain the individual atlas meshes.
/// @details The radius and hand have separate reference frames.
using Bones = std::array<orion::Mesh, boneCount>;

/// @brief Read the fitted bone surfaces.
/// @details Each mesh uses model space in the neutral pose. Throw on invalid data.
/// @return Immutable meshes shared across sessions.
Bones boneMeshes();

/// @brief Render muscle bellies and their tendons.
/// @details The endpoints coincide with the sampled attachments.
/// @param tissues Accepted paths.
/// @return New triangle mesh in model space.
orion::Mesh muscleMesh(const Tissues& tissues);
}
