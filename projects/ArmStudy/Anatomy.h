#pragma once
#include <array>
#include <cstddef>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <orion/Collision.h>
#include <orion/Muscle.h>
#include <orion/Skeleton.h>
#include <orion/Tissue.h>
#include <orion/World.h>
#include <vector>

namespace ArmStudy {
/// @brief Express an arm position or direction.
/// @details Three components use the local bone frame.
using Point = glm::vec3;
/// @brief Store expanded triangles.
/// @details Each triple represents one face.
using Corners = std::vector<orion::Vertex>;
constexpr Point longitudinal { 1, 0, 0 }; ///< Arm direction at rest.
constexpr Point vertical { 0, 1, 0 }; ///< Flexor direction at rest.
constexpr Point hinge { 0, 0, 1 }; ///< Elbow axis.
constexpr float shoulder = -.31F; ///< Shoulder position in metres.
constexpr float wrist    = .266F; ///< Wrist position in metres.
constexpr float maxBend  = 155; ///< Elbow target limit in degrees.
constexpr float maxTwist = 85; ///< Forearm rotation limit in degrees.

/// @brief Select the surface display.
/// @details The weight map uses the actual contributions at each vertex.
enum class Display { Skin, Weights, Cage, Bones, Muscles, Overlay };

constexpr std::size_t humerus   = 0; ///< Fixed upper arm.
constexpr std::size_t ulna      = 1; ///< Elbow hinge.
constexpr std::size_t radius    = 2; ///< Radioulnar axis.
constexpr std::size_t hand      = 3; ///< Carpal frame carried by the radius.
constexpr std::size_t boneCount = 4; ///< Number of bone frames.
constexpr Point radialHead { .020F, -.003F, .014F }; ///< Proximal pivot in bind metres.
constexpr Point ulnarHead { .256F, -.016F, -.001F }; ///< Distal pivot in bind metres.

/// @brief Index the fitted muscle paths.
/// @details Each path connects named bone frames in the study.
enum class Belly : std::size_t {
    Biceps,
    Triceps,
    Brachialis,
    Brachioradialis,
    Teres,
    Quadratus,
    Supinator,
    ExtensorRadialis,
    FlexorRadialis,
    FlexorUlnaris,
    ExtensorUlnaris,
    Count
};
constexpr std::size_t muscleCount = static_cast<std::size_t>(Belly::Count); ///< Number of muscles.
/// @brief Retain the muscle paths in the reference pose.
/// @details The joints belong to the arm bind hierarchy.
using Paths = std::array<orion::MusclePath, muscleCount>;
/// @brief Record the current paths.
/// @details Each pose contains an origin, insertion and optional guide sites.
using Tissues = std::array<orion::MusclePose, muscleCount>;

constexpr float tissueModulus = 20000; ///< Illustrative transverse modulus in pascals.

/// @brief Map compressive stress to the common pressure scale.
/// @details Use a fixed scale for comparison across poses.
/// @param pressure Compressive stress in pascals.
/// @return Display colour with each channel in the closed unit interval.
Point pressureColour(float pressure);

/// @brief Specify the two joint targets.
/// @details Both angles use degrees. The linear reference disables volume correction.
struct Pose final {
    float bend    = 82; ///< Requested elbow flexion in degrees.
    float twist   = 12; ///< Requested forearm twist in degrees.
    bool preserve = true; ///< Apply the rigid blend and volume correction.
    /// @brief Compare two pose requests.
    /// @details Identical requests reuse the last frame.
    /// @param other New request.
    /// @return True for identical angles and method.
    bool operator==(const Pose& other) const;
};

constexpr std::size_t sites = 40; ///< Skin contact samples along each tangent.
constexpr float spacing     = .003F; ///< Distance between samples in metres.
constexpr orion::SkinMaterial layer {
    .thickness = .0006F, .compression = 20000000, .shear = 2000000, .friction = .45F
}; ///< Illustrative properties of the two skin layers.

/// @brief Retain the permitted motion and the visible geometry.
/// @details The volume ratio refers to the complete arm without clothing.
struct Sample final {
    orion::SkinContact skin { layer, sites, spacing }; ///< Skin contact history.
    float twistMoment = 0; ///< Skin friction about the forearm axis in newton metres.
    bool corrected    = true; ///< Current skinning method.
    orion::TissueSolution tissueState; ///< Shared pressure and geometry after contact.
    Tissues tissues; ///< Muscle paths in the accepted pose.
    std::array<glm::mat4, boneCount> displacement { }; ///< Bind to posed bone frames.
    orion::Mesh body; ///< Complete skin after deformation.
    orion::Mesh sleeve; ///< Hollow garment after deformation.
    float bend       = 0; ///< Accepted elbow flexion in degrees.
    double ratio     = 1; ///< Current volume divided by rest volume.
    double clearance = 0; ///< Minimum gap after the margin in metres.
    bool contact     = false; ///< True if contact limited the request.
};

/// @brief Preserve shared vertices when Orion expands the triangles.
/// @details Each corner retains an index for smooth normal reconstruction.
struct Form final {
    std::vector<Point> points; ///< Bind positions in metres.
    std::vector<std::size_t> indices; ///< Point index at each triangle corner.
    std::vector<float> ease; ///< Distance from the underlying skin per point in metres.
    std::vector<Point> colours; ///< Display colour at each corner.
};

/// @brief Construct the continuous shoulder, arm and hand.
/// @details Share vertices at each finger web.
/// @return Indexed bind geometry in metres.
Form anatomy();

/// @brief Construct a separate garment.
/// @details Join both fabric layers around each aperture.
/// @return Indexed garment geometry in metres.
Form garment();

/// @brief Attach each surface to the same skeleton.
/// @details Reconstruct smooth normals after articulation and muscle displacement.
class Layer final {
public:
    /// @brief Prepare one triangle list for skinning.
    /// @details Keep one normal group per source point.
    /// @param rig Common bind pose.
    /// @param form Triangle indices and colours.
    /// @param paths Muscle sites in the neutral skeleton.
    Layer(const orion::Skeleton& rig, const Form& form, const Paths& paths);

    /// @brief Articulate the layer.
    /// @details Use the accepted pose for the muscle paths and elbow fold.
    /// @param rig Constrained skeleton.
    /// @param pose Accepted angles and deformation method.
    /// @param envelope Muscle sections in the accepted pose.
    /// @return Updated surface with unit normals.
    orion::Mesh deform(const orion::Skeleton& rig, Pose pose, const orion::MuscleEnvelope& envelope) const;

    /// @brief Restore arm volume without distorting the rigid hand.
    /// @details Scale depth in proportion to the sum of the soft tissue weights.
    /// @param frame Replace the skin with the corrected surface.
    /// @param target Rest volume in cubic metres.
    /// @return Depth factor for fully deformable regions such as the sleeve.
    double correctVolume(Sample& frame, double target) const;

    /// @brief Select a diagnostic view.
    /// @details Use the same vertex positions and topology as the shaded surface.
    /// @param mesh Current skin.
    /// @param mode Selected diagnostic.
    /// @return Display mesh.
    orion::Mesh inspect(const orion::Mesh& mesh, Display mode) const;

    /// @brief Inspect the rest mesh.
    /// @details The pointer shares the immutable rest data.
    /// @return Triangle list in bind space.
    orion::Mesh rest() const;

private:
    std::vector<std::size_t> m_groups; ///< Shared point for each triangle corner.
    std::vector<float> m_ease; ///< Separation of each garment point from the bare skin.
    orion::Mesh m_base; ///< Undeformed scaffold for the skin or sleeve.
    std::vector<orion::Weights> m_weights; ///< Bone contributions per corner.
    orion::Skin m_skin; ///< Binding to the shared skeleton.
    orion::Mesh m_rest; ///< Neutral surface including muscle relief.
};

/// @brief Define the separated upper and lower arm contact regions.
/// @details Leave the shared hinge region free to bend.
/// @return Bone-local capsules in metres.
orion::CollisionPair guards();

/// @brief Provide the arm assets for all instances of this project.
/// @details Only a local copy of the joint state changes during sampling.
class Arm final {
public:
    /// @brief Bind the skin and sleeve.
    /// @details Record the reference volume once.
    Arm();

    /// @brief Sample one interactive pose.
    /// @details Limit the bend before deforming either layer.
    /// @param request Target angles and deformation mode.
    /// @param previous Optional preceding frame with the same material points. Borrow for this call.
    /// @return Current geometry and measurements.
    Sample sample(Pose request, const Sample* previous = nullptr) const;

    const orion::Skeleton bind; ///< Reference joint hierarchy.
    const Paths paths; ///< Anatomical attachments in joint coordinates.
    const Layer body; ///< Complete arm from shoulder to fingertips.
    const Layer sleeve; ///< Independent fabric surface.
    const double volume; ///< Rest volume of the arm in cubic metres.
};
}
