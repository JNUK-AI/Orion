#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <glm/gtc/matrix_transform.hpp>
#include <map>
#include <orion/Frame.h>
#include <orion/MeshBuilder.h>
#include <orion/Motion.h>
#include <orion/Simulation.h>
#include <orion/Skeleton.h>
#include <span>
#include <string>

namespace PuttingChallenge {
/// @brief World position in metres.
/// @details Use this type for the putting demonstration.
using Point = glm::vec3;
/// @brief Pose in the parent frame.
/// @details Use this type for the putting demonstration.
using Matrix = glm::mat4;
/// @brief Prepare project geometry for the shared renderer.
/// @details Fixed paint retains the original vertex colours under all lights.
class Model final : public orion::MeshBuilder<> {
public:
    /// @brief Transfer the vertices and clear the builder.
    /// @details Set the lighting bypass only for fixed paint.
    /// @param fixed True for surfaces with no shading.
    /// @return Immutable triangles for the registry.
    orion::Mesh finish(bool fixed);
};
/// @brief Display colour in hexadecimal.
/// @details Use this type for the putting demonstration.
using Colour           = unsigned int;
constexpr Colour ink   = 0x19192e; ///< Outline colour.
constexpr Colour white = 0xfffcf1; ///< Warm white.
constexpr Colour gold  = 0xffce34; ///< Sunlit yellow.

/// @brief Decode display colours.
/// @details Keep the range of each channel within the mesh contract.
/// @param value Packed colour.
/// @return Normalised channels.
Point rgb(Colour value);

/// @brief Place an object in its parent frame.
/// @details Use the Orion rotation order.
/// @param offset Translation in metres.
/// @param angle Angles in degrees.
/// @param scale Local scale factors.
/// @return Local transform.
Matrix pose(Point offset, Point angle = { }, Point scale = Point(1));

/// @brief Add an oval solid.
/// @details Use an elliptical loft with a rounded profile.
/// @param model Destination.
/// @param colour Display colour.
/// @param centre Centre in metres.
/// @param radii Radii in metres.
void oval(Model& model, Colour colour, Point centre, Point radii);

/// @brief Create the golfer's bind pose.
/// @details Place the root at the belt. Use the same limb lengths on both sides.
/// @return One independent skeleton for a playback session.
orion::Skeleton figure();

/// @brief Keep shared models alive between frames.
/// @details The registry validates each model before the first draw.
class Stage final {
public:
    /// @brief Register a scene part.
    /// @details Consume the builder and retain the result for all shots.
    /// @param key Unique name.
    /// @param model Completed model.
    /// @param strength Shade intensity.
    /// @param outline Contour opacity from zero to one.
    void add(const std::string& key, Model& model, float strength = .26F, float outline = .96F);

    /// @brief Place a registered part.
    /// @details Each draw shares geometry across instances.
    /// @param key Model name.
    /// @param transform Placement in world space.
    void put(const std::string& key, const Matrix& transform = Matrix(1));

    /// @brief Bind an existing garment to the golfer.
    /// @details Evaluate weights once for each corner in the bind pose.
    /// @param key Registered garment key.
    /// @param weights Local assignment of joint influences.
    void bind(const std::string& key, const std::function<orion::Weights(Point)>& weights);

    orion::Skeleton rig { figure() }; ///< Model pose relative to the belt.
    orion::Frame frame; ///< Current submission to the Orion renderer.
private:
    std::map<std::string, orion::Surface> m_materials; ///< Runtime styles with shared geometry.
    std::map<std::string, orion::Skin> m_skins; ///< Garments in the common bind frame.
    orion::Registry m_registry; ///< Validated models.
};

/// @brief Load the mono recording for both presentation paths.
/// @details Require a complete 48 kHz float track. Reject missing or truncated files.
/// @param path Local recording produced by FFmpeg.
/// @return Immutable samples for one session.
std::shared_ptr<const std::vector<float>> recording(const std::filesystem::path& path);

/// @brief Pose the scene at one tick.
/// @details Reuse the registered models and select the active shot.
/// @param stage Current stage.
/// @param time Time from the start in seconds.
/// @param audio Mono samples for the speech envelope.
void compose(Stage& stage, float time, std::span<const float> audio);

/// @brief Get the view for the current shot.
/// @details The player camera and film camera follow the same path.
/// @param time Time from the start in seconds.
/// @return World view.
orion::View viewpoint(float time);

/// @brief Build the scenery.
/// @details Include the green and car park.
/// @param stage Model library.
void landscape(Stage& stage);
/// @brief Compose one shot.
/// @details Set the lens, scenery and animated ball.
/// @param stage Current submission.
/// @param time Seconds from the first cue.
void shot(Stage& stage, float time);
/// @brief Build the golfer.
/// @details Bind the clothing and register the rigid attachments.
/// @param stage Model library.
void costume(Stage& stage);
/// @brief Pose the golfer.
/// @details Drive the mouth from the original recording.
/// @param stage Current submission.
/// @param time Elapsed seconds.
/// @param speech Mouth opening from zero to one.
void golfer(Stage& stage, float time, float speech);
}
