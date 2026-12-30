#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <orion/Frame.h>
#include <orion/MeshBuilder.h>
#include <orion/Motion.h>
#include <orion/Simulation.h>
#include <span>

namespace PuttingChallenge {
/// @brief World position in metres.
/// @details Use this type for the putting demonstration.
using Point = glm::vec3;
/// @brief Pose in the parent frame.
/// @details Use this type for the putting demonstration.
using Matrix = glm::mat4;
/// @brief Triangle assembly.
/// @details Use this type for the putting demonstration.
using Model = orion::MeshBuilder<>;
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
/// @param p Centre in metres.
/// @param r Radii in metres.
void oval(Model& model, Colour colour, Point p, Point r);

/// @brief Bake two bands of shade into a painted surface.
/// @details Use the original mesh normals. Keep full brightness on the lit side.
/// @param model Assembly to consume.
/// @param strength Shade intensity.
/// @return Coloured mesh.
orion::Mesh paint(Model& model, float strength);

/// @brief Keep shared models alive between frames.
/// @details The registry validates each model before the first draw.
class Stage final {
public:
    /// @brief Register a scene part.
    /// @details Consume the builder and retain the result for all shots.
    /// @param key Unique name.
    /// @param model Completed model.
    /// @param strength Shade intensity.
    void add(const std::string& key, Model& model, float strength = 1);

    /// @brief Place a registered part.
    /// @details Each draw shares geometry across instances.
    /// @param key Model name.
    /// @param transform Placement in world space.
    void put(const std::string& key, const Matrix& transform = Matrix(1));

    orion::Frame frame; ///< Current submission to the Orion renderer.
private:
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
/// @details Keep the limbs separate for the swing.
/// @param stage Model library.
void costume(Stage& stage);
/// @brief Pose the golfer.
/// @details Drive the mouth from the original recording.
/// @param stage Current submission.
/// @param time Elapsed seconds.
/// @param speech Mouth opening from zero to one.
void golfer(Stage& stage, float time, float speech);
}
