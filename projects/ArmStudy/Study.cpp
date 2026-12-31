#include "Study.h"
#include "Anatomy.h"
#include "Forearm.h"
#include "Panel.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_access.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <memory>
#include <orion/Simulation.h>
#include <orion/Tissue.h>
#include <orion/World.h>
#include <stdexcept>
#include <string>
#include <utility>

namespace ArmStudy {
namespace {
constexpr const char* key   = "ArmStudy"; ///< Study camera behaviour name.
constexpr unsigned resetKey = 64; ///< Reset action bit.
constexpr float incline     = -31; ///< Upper arm slope in degrees.
constexpr float fov         = 25; ///< Vertical field of view in degrees.
constexpr float half        = .5F; ///< Factor for a half angle or midpoint.
constexpr float screen      = 1000; ///< Layout units per viewport height.

/// @brief Find the opt-in camera.
/// @details Other projects keep the original empty player behaviour.
/// @param world Current simulation.
/// @return Visible root camera or zero.
orion::Id findCamera(const orion::World& world)
{
    for (const auto& [identifier, entity] : world.entities()) {
        if (!entity.camera || (world.parent(identifier) != 0) || !world.visible(identifier)) {
            continue;
        }
        if (std::ranges::any_of(entity.scripts, [](const orion::Script& script) { return script.key == key; })) {
            return identifier;
        }
    }
    return 0;
}

/// @brief Create a stable draw slot.
/// @details Assign the surface after the camera starts the study.
/// @param world Disposable Play world.
/// @param name Draw key.
/// @return Runtime identifier.
orion::Id slot(orion::World& world, const std::string& name)
{
    const orion::Id identifier   = world.create(name);
    constexpr float finish       = .68F;
    world.at(identifier).surface = orion::Surface {
        .mesh = { }, .key = name, .source = { }, .color = Point(1), .roughness = finish, .whitewater = { }
    };
    return identifier;
}

/// @brief Access a draw slot after any world insertion.
/// @details Missing slots indicate an invalid study instance.
/// @param world Play copy.
/// @param identifier Stable slot.
/// @return Mutable surface until the next structural change.
orion::Surface& draw(orion::World& world, orion::Id identifier)
{
    orion::Entity& entity = world.at(identifier);
    if (!entity.surface) {
        throw std::logic_error("Missing arm surface");
    }
    return *entity.surface;
}

/// @brief Cycle between skin, anatomy, weights and topology.
/// @details The garment is hidden in the inspection views.
/// @param current Present display.
/// @return Next display.
Display nextDisplay(Display current)
{
    constexpr std::array sequence { Display::Skin, Display::Bones, Display::Muscles, Display::Overlay, Display::Weights,
        Display::Cage };
    const Display* const item = std::ranges::find(sequence, current);
    return sequence.at((static_cast<std::size_t>(item - sequence.begin()) + 1) % sequence.size());
}

constexpr std::array boneKeys { "armHumerus", "armUlna", "armRadius", "armHand" }; ///< Stable bone slots.

/// @brief Convert an anatomical displacement to a draw transform.
/// @details The stage inclination applies to all structures, including the skin.
/// @param displacement Rigid change from the neutral pose.
/// @return World placement in metres and degrees.
orion::Transform boneTransform(const glm::mat4& displacement)
{
    constexpr int translation = 3;
    const glm::quat rotation  = glm::angleAxis(glm::radians(incline), hinge);
    const glm::quat basis     = rotation * glm::quat_cast(displacement);
    return { .position = rotation * Point(glm::column(displacement, translation)),
        .rotation      = glm::degrees(glm::eulerAngles(basis)) };
}

/// @brief Apply the seven player action keys.
/// @details Return to the initial pose on reset.
/// @param settings Mutable player state.
/// @param actions Presses on this tick.
void buttons(Settings& settings, unsigned actions)
{
    constexpr unsigned play    = 1;
    constexpr unsigned fabric  = 2;
    constexpr unsigned view    = 4;
    constexpr unsigned method  = 8;
    constexpr unsigned contact = 16;
    constexpr unsigned overlay = 32;

    if ((actions & play) != 0) {
        settings.moving = !settings.moving;
    }
    if ((actions & fabric) != 0) {
        settings.sleeve = !settings.sleeve;
    }
    if ((actions & view) != 0) {
        settings.display = nextDisplay(settings.display);
    }
    if ((actions & method) != 0) {
        settings.pose.preserve = !settings.pose.preserve;
    }
    if ((actions & contact) != 0) {
        settings.moving    = false;
        settings.pose.bend = settings.pose.bend >= maxBend ? 0 : maxBend;
    }
    if ((actions & overlay) != 0) {
        settings.panel = !settings.panel;
    }
    if ((actions & resetKey) != 0) {
        settings = Settings { };
    }
}

/// @brief Reduce manual speed under opposing torque.
/// @details The preceding step supplies the moment. Reversal can unload the skin at full speed.
/// @param input Signed control demand.
/// @param moment Signed torque about the forearm axis in newton metres.
/// @return Fraction of rated speed with the original sign.
float resisted(float input, float moment)
{
    constexpr float halfSpeed = .45F; // Illustrative torque for half speed in newton metres.
    const float resistance    = std::max(0.F, input < 0 ? moment : -moment);
    return input / (1 + (resistance / halfSpeed));
}

/// @brief Evaluate movement and camera input.
/// @details Manual changes leave automatic playback. Reverse motion acts immediately at contact.
/// @param settings Current requests.
/// @param step One fixed tick.
/// @param frame Last accepted pose and friction load.
void manual(Settings& settings, const orion::Step& step, const Sample& frame)
{
    constexpr float speed    = 1.4F;
    constexpr float boost    = 2;
    constexpr float zoomRate = .018F;
    constexpr float nearZoom = .48F;
    constexpr float farZoom  = 2;
    constexpr float limit    = 86;
    constexpr float turn     = 360;
    const float flex         = glm::dot(step.input, longitudinal);
    const float moment       = (frame.corrected == settings.pose.preserve) ? frame.twistMoment : 0;
    const float twist        = resisted(glm::dot(step.input, vertical), moment);
    const float rate         = step.controls.fast ? boost * speed : speed;
    if ((std::abs(flex) > 0) || (std::abs(twist) > 0)) {
        settings.moving     = false;
        const float bend    = frame.body ? frame.bend : Pose { }.bend;
        const float start   = flex < 0 ? bend : settings.pose.bend;
        settings.pose.bend  = std::clamp(start + (flex * rate), 0.F, maxBend);
        settings.pose.twist = std::clamp(settings.pose.twist + (twist * rate), -maxTwist, maxTwist);
    }
    const Point orbit(step.controls.look, 0);
    settings.yaw   = std::remainder(settings.yaw + glm::dot(orbit, longitudinal), turn);
    settings.pitch = std::clamp(settings.pitch + glm::dot(orbit, vertical), -limit, limit);
    settings.zoom  = std::clamp(settings.zoom + (zoomRate * glm::dot(step.input, hinge)), nearZoom, farZoom);
}

/// @brief Aim at the middle of the silhouette.
/// @details Keep the scale stable during orbit. Fit both fully extended and folded poses.
/// @param sample Deformed surface.
/// @return Target point and vertical span in metres.
std::pair<Point, float> framing(const Sample& sample)
{
    const glm::quat rotation = glm::angleAxis(glm::radians(incline), hinge);
    Point low(0);
    Point high(0);
    for (const orion::Vertex& corner : *sample.body) {
        const Point point = rotation * corner.position;
        low               = glm::min(low, point);
        high              = glm::max(high, point);
    }
    constexpr float height  = .62F;
    constexpr float width   = 1.12F;
    constexpr float minimum = .55F;
    const Point extent      = high - low;
    const float span
        = std::max({ minimum, glm::dot(extent, longitudinal) / width, glm::dot(extent, vertical) / height });
    return { (high + low) * half, span };
}

/// @brief Position a screen plane in front of the camera.
/// @details Its dimensions track the vertical field of view.
/// @param camera Camera transform and lens.
/// @param angles Euler angles in degrees.
/// @param distance Depth in metres.
/// @return World pose of a plane that uses thousandths of screen height.
orion::Transform plane(const orion::Entity& camera, Point angles, float distance)
{
    const float scale = 2 * distance * std::tan(glm::radians(fov * half)) / screen;
    const Point eye   = camera.transform.position;
    return { .position = eye - glm::mat3_cast(glm::quat(glm::radians(angles))) * hinge * distance,
        .rotation      = angles,
        .scale         = Point(scale) };
}

/// @brief Drive one study in the editor or player.
/// @details Immutable assets are shared. The simulation copies controls and draw identifiers at Play.
class Study final {
public:
    /// @brief Obtain the rest meshes for registration.
    /// @details The instance owns the shared assets.
    /// @return Read-only arm.
    [[nodiscard]] const Arm& arm() const
    {
        return *m_arm;
    }

    /// @brief Advance one interactive pose.
    /// @details Reuse geometry on idle ticks and camera changes.
    /// @param world Play copy.
    /// @param step Input snapshot.
    void operator()(orion::World& world, const orion::Step& step)
    {
        const orion::Id camera = findCamera(world);
        if (camera == 0) {
            return;
        }
        const Settings previous = m_settings;
        update(step);
        if (!refresh(previous)) {
            return;
        }
        if (!m_frame.body) {
            create(world);
        }
        const bool changed = !m_frame.body || (previous.pose != m_settings.pose);
        if (changed) {
            m_frame                    = m_arm->sample(m_settings.pose, &m_frame);
            draw(world, m_sleeve).mesh = m_frame.sleeve;
        }
        if (changed || (previous.display != m_settings.display)) {
            display(world);
        }
        world.at(m_sleeve).enabled = m_settings.sleeve && (m_settings.display == Display::Skin);
        world.at(m_panel).enabled  = m_settings.panel;
        if (m_settings.panel) {
            draw(world, m_panel).mesh = panel(m_settings, m_frame);
        }
        aim(world, camera);
    }

private:
    /// @brief Decide when the scene needs a new frame.
    /// @details Keep the last static traction on the first tick without motion.
    /// @param previous Settings before the input update.
    /// @return True for a new pose, a display change or the end of slip.
    bool refresh(const Settings& previous)
    {
        if ((previous.pose == m_settings.pose) && (m_frame.skin.reaction().slidingArea > 0)) {
            m_frame.skin.hold();
            return true;
        }
        return !m_frame.body || (previous != m_settings);
    }

    /// @brief Process movement and action keys.
    /// @details Reset both the controls and the animation clock.
    /// @param step Current player input.
    void update(const orion::Step& step)
    {
        buttons(m_settings, step.controls.actions);
        manual(m_settings, step, m_frame);
        if ((step.controls.actions & resetKey) != 0) {
            m_phase = 0;
        }
        if (m_settings.moving) {
            cycle();
        }
    }

    /// @brief Show the selected anatomical layer.
    /// @details Reuse the rigid bone meshes during motion. Publish the skin and the muscle shell independently.
    /// @param world Disposable scene.
    void display(orion::World& world) const
    {
        const bool overlay = m_settings.display == Display::Overlay;
        const bool muscles = overlay || (m_settings.display == Display::Muscles);
        const bool bones   = muscles || (m_settings.display == Display::Bones);
        for (std::size_t i = 0; i < boneCount; ++i) {
            orion::Entity& part = world.at(m_bones.at(i));
            part.enabled        = bones;
            part.transform      = boneTransform(m_frame.displacement.at(i));
        }
        const bool skin             = !bones || overlay;
        world.at(m_body).enabled    = skin;
        world.at(m_muscles).enabled = muscles;
        if (muscles) {
            draw(world, m_muscles).mesh = muscleMesh(m_frame.tissueState, overlay);
        }
        if (skin) {
            draw(world, m_body).mesh = m_arm->body.inspect(m_frame.body, m_settings.display);
        }
    }

    /// @brief Allocate all project surfaces.
    /// @details Keep the bind geometry separate from the garment.
    /// @param world Play copy.
    void create(orion::World& world)
    {
        m_body            = slot(world, "armSkin");
        m_sleeve          = slot(world, "armSleeve");
        m_back            = slot(world, "armBackground");
        m_panel           = slot(world, "armPanel");
        const Bones bones = boneMeshes();
        for (std::size_t i = 0; i < boneCount; ++i) {
            m_bones.at(i)                   = slot(world, boneKeys.at(i));
            draw(world, m_bones.at(i)).mesh = bones.at(i);
        }
        m_muscles                              = slot(world, "armMuscles");
        world.at(m_muscles).transform.rotation = { 0, 0, incline };
        draw(world, m_sleeve).roughness        = 1;
        world.at(m_body).transform.rotation    = { 0, 0, incline };
        world.at(m_sleeve).transform.rotation  = { 0, 0, incline };
        draw(world, m_back).mesh               = backdrop();
    }

    /// @brief Sweep flexion and twist over different periods.
    /// @details The requested bend goes beyond contact on each cycle.
    void cycle()
    {
        constexpr float rate      = .016F;
        constexpr float middle    = 70;
        constexpr float amplitude = 67;
        constexpr float frequency = 1.5F;
        m_phase += rate;
        m_settings.pose.bend  = middle + (amplitude * std::sin(m_phase));
        m_settings.pose.twist = maxTwist * std::sin(frequency * m_phase);
    }

    /// @brief Orbit with a fixed world up axis.
    /// @details Keep the foreground and field aligned with the lens.
    /// @param world Play copy.
    /// @param identifier Root study camera.
    void aim(orion::World& world, orion::Id identifier) const
    {
        const auto [target, span] = framing(m_frame);
        const float distance      = span * m_settings.zoom / (2 * std::tan(glm::radians(fov * half)));
        const Point angles(-m_settings.pitch, m_settings.yaw, 0);
        const glm::mat3 basis = glm::mat3_cast(glm::quat(glm::radians(angles)));
        orion::Entity& camera = world.at(identifier);
        if (!camera.camera) {
            throw std::logic_error("Missing arm camera");
        }
        camera.transform.position   = target + basis * hinge * distance;
        camera.camera->viewRotation = basis;
        camera.camera->verticalFov  = fov;
        constexpr float background  = 6;
        constexpr float foreground  = .12F;
        world.at(m_back).transform  = plane(camera, angles, background);
        world.at(m_panel).transform = plane(camera, angles, foreground);
    }

    std::shared_ptr<const Arm> m_arm = std::make_shared<Arm>(); ///< Shared bind geometry and skeleton.
    Settings m_settings; ///< Controls for this Play instance.
    Sample m_frame; ///< Last accepted pose and measurements.
    std::array<orion::Id, boneCount> m_bones { }; ///< Bone entities.
    orion::Id m_muscles = 0; ///< Muscle bellies and tendons.
    float m_phase       = 0; ///< Automatic cycle phase in radians.
    orion::Id m_body    = 0; ///< Skin entity.
    orion::Id m_sleeve  = 0; ///< Fabric entity.
    orion::Id m_back    = 0; ///< Background entity.
    orion::Id m_panel   = 0; ///< Display entity.
};
}

void install(orion::Registry& registry)
{
    const Study study;
    registry.addMesh("armSkin", study.arm().body.rest());
    registry.addMesh("armSleeve", study.arm().sleeve.rest());
    registry.addBehaviour(key, { }, [](orion::Entity&, const orion::Parameters&, const orion::Step&) { });
    registry.addSystem(key, study);
}
}

#ifdef ORION_HAS_EXTENSION
void orion::extendProject(Registry& registry)
{
    ArmStudy::install(registry);
}
#endif
