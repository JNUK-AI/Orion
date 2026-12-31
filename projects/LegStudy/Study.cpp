#include "Geometry.h"
#include "Hip.h"
#include "Leg.h"
#include "orion/Anatomy.h"
#include "orion/Deformation.h"
#include "orion/Simulation.h"
#include "orion/Skeleton.h"
#include "orion/World.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace LegStudy {
namespace {
constexpr const char* key = "LegStudy"; ///< Camera behaviour.
constexpr std::array names { "legBones", "legMuscles", "legTendons", "legFascia", "legSkin",
    "legDeepMuscles" }; ///< Anatomical layer keys.
constexpr float fov = 28; ///< Vertical field of view in degrees.

/// @brief Locate the study camera.
/// @details Ignore cameras in other projects and disabled or nested cameras.
/// @param world Play copy.
/// @return Stable identifier or zero when the study is inactive.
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

/// @brief Reserve a persistent draw slot.
/// @details Create one surface in the disposable play world.
/// @param world Simulation copy.
/// @param name Surface key.
/// @return Stable entity identifier.
orion::Id slot(orion::World& world, const std::string& name)
{
    const orion::Id identifier   = world.create(name);
    constexpr float finish       = .68F;
    world.at(identifier).surface = orion::Surface {
        .mesh = { }, .key = name, .source = { }, .color = Point(1), .roughness = finish, .whitewater = { }
    };
    return identifier;
}

/// @brief Get the surface of a draw slot.
/// @details A missing surface indicates an invalid play instance.
/// @param entity Entity with a surface.
/// @return Surface until the next structural change.
orion::Surface& draw(orion::Entity& entity)
{
    if (!entity.surface) {
        throw std::logic_error("Missing leg surface");
    }
    return *entity.surface;
}

/// @brief Hold the shared reference data.
/// @details The bind identity is common to all the display layers.
struct Atlas final {
    orion::Skeleton bind = bindRig(); ///< Neutral frame hierarchy.
    HipJoint joint; ///< Combined rotation limit.
    Paths paths = attachments(bind); ///< Origin, guide and insertion sites.
    std::array<Layer, names.size()> layers { Layer(bind, View::Bones), Layer(bind, View::Muscles),
        Layer(bind, View::Tendons), Layer(bind, View::Fascia), Layer(bind, View::Skin),
        Layer(bind, View::DeepMuscles) }; ///< Mesh bindings.
};

/// @brief Collect pose data for one set of joint angles.
/// @details Compute the bone frames and muscle lengths once per pose.
struct Frame final {
    orion::Skeleton pose; ///< Joint frames in metres.
    Tissues tissues; ///< Measurements for the pose.
    Settings settings; ///< State at the time of submission.
    orion::Mesh instruments = nullptr; ///< Panel for this accepted pose.
    std::array<orion::Mesh, names.size()> cache { }; ///< Posed source meshes before opacity changes.
};

/// @brief Hold references until every contact worker has returned.
/// @details Frames contain no graphics handles. The session owns one pending frame.
struct Candidate final {
    std::shared_ptr<Frame> frame; ///< Proposed surface set.
    std::vector<std::size_t> selected; ///< Layers to reconstruct.
    orion::PoseBatch tasks; ///< Independent contact and panel jobs.
};

/// @brief Check panel inputs that are independent of articulation.
/// @details Layer fades and camera motion can continue while a new pose is pending.
/// @param first Displayed settings.
/// @param second New controls.
/// @return True when the same panel can show these controls.
bool samePanel(const Settings& first, const Settings& second)
{
    return (first.layers == second.layers) && (first.axis == second.axis) && (first.selected == second.selected)
        && (first.blocked == second.blocked) && (first.preset == second.preset);
}

/// @brief Centre the limb between the two instrument columns.
/// @details Project the extremities and keep space around the knee and hip in each view.
/// @param pose Joint positions and orientations.
/// @param basis Camera orientation in the world.
/// @return View centre and vertical span in metres.
std::pair<Point, float> frameSize(const orion::Skeleton& pose, const glm::mat3& basis)
{
    const Point toe  = pose.position(SecondTip) + pose.orientation(SecondTip) * Point(0, 0, -.021F);
    const Point heel = pose.position(Ankle) + pose.orientation(Ankle) * Point(0, -.07F, .05F);
    const std::array landmarks { Point(.09F, 1.02F, .025F), pose.position(Hip), pose.position(Knee),
        pose.position(Ankle), toe, heel };
    Point lower = landmarks.front() * basis;
    Point upper = lower;
    for (const Point landmark : landmarks) {
        lower = glm::min(lower, landmark * basis);
        upper = glm::max(upper, landmark * basis);
    }
    const Point span        = upper - lower;
    constexpr float fill    = .76F;
    constexpr float border  = .125F;
    constexpr float minimum = .86F;
    constexpr float half    = .5F;
    const float height
        = std::max({ minimum, (glm::dot(span, lateral) + border) / fill, (glm::dot(span, vertical) + border) / fill });
    constexpr float margin = .022F;
    return { basis * (((lower + upper) * half) - Point(0, margin * height, 0)), height };
}

/// @brief Place an unlit plane in the camera frame.
/// @details Scale each thousand layout units to one viewport height.
/// @param eye Camera centre in metres.
/// @param angles Camera orientation in degrees.
/// @param depth Distance from the camera in metres.
/// @return World transform of the plane.
orion::Transform plane(Point eye, Point angles, float depth)
{
    constexpr float units = 1000;
    const float scale     = 2 * depth * std::tan(glm::radians(fov / 2)) / units;
    return { .position = eye - glm::quat(glm::radians(angles)) * Point(0, 0, depth),
        .rotation      = angles,
        .scale         = Point(scale) };
}

/// @brief Drive one interactive leg.
/// @details Play copies the settings and slots. Only the immutable references are shared.
class Study final {
public:
    /// @brief Register neutral geometry.
    /// @details Supply keys for the disposable surfaces.
    /// @param registry Host project registry.
    void meshes(orion::Registry& registry) const
    {
        for (std::size_t i = 0; i < names.size(); ++i) {
            registry.addMesh(names.at(i), m_atlas->layers.at(i).rest());
        }
    }

    /// @brief Apply one fixed input step.
    /// @details A camera change leaves all of the posed geometry intact.
    /// @param world Play copy.
    /// @param step Current player input.
    void operator()(orion::World& world, const orion::Step& step)
    {
        const orion::Id camera = findCamera(world);
        if (camera == 0) {
            return;
        }
        collect(step);
        update(m_state, step);
        if (step.present) {
            present(world, camera, step.device);
        }
    }

private:
    /// @brief Accept the last completed pose before reading input.
    /// @details Orbit input can reuse the last visible frame while contact jobs run.
    /// @param step Current input and optional device.
    void collect(const orion::Step& step)
    {
        const bool orbiting
            = (step.controls.look != glm::vec2(0)) || !orion::exactEqual(glm::dot(step.input, posterior), 0);
        if ((m_pending != nullptr) && (!orbiting || step.manual || m_pending->tasks.ready())) {
            complete(step.device);
        }
    }

    /// @brief Submit the final pose for this batch of input ticks.
    /// @details The first frame and the software path publish synchronously.
    /// @param world Mutable play copy.
    /// @param camera Active camera.
    /// @param device Borrowed graphics device for the current step.
    void present(orion::World& world, orion::Id camera, orion::PoseDevice* device)
    {
        if (!m_frame) {
            create(world);
        }
        if (!m_pending && (!m_frame || (m_frame->settings.angles != m_state.angles))) {
            submit(device);
        }
        if ((m_pending != nullptr) && (!m_frame || (device == nullptr))) {
            complete(device);
        }
        publish(world, camera);
    }

    /// @brief Expose one complete frame and current inspection controls.
    /// @details Keep joint values and measurements together even when the next candidate is in flight.
    /// @param world Play copy.
    /// @param camera Active camera.
    void publish(orion::World& world, orion::Id camera)
    {
        Settings visible = m_state;
        visible.angles   = m_frame->settings.angles;
        const bool moved = !m_shown || (m_displayed.angles != visible.angles);
        if (moved || (m_displayed.layers != visible.layers)) {
            display(world, m_displayed.layers, moved);
        }
        if (moved || !samePanel(visible, m_displayed)) {
            draw(world.at(m_panel)).mesh
                = samePanel(visible, m_frame->settings) ? m_frame->instruments : panel(visible, m_frame->tissues);
        }
        aim(world, camera);
        m_displayed = visible;
        m_shown     = true;
    }

    /// @brief Start one pose after the last input update in this batch.
    /// @details Only the context thread dispatches shader work. Capture session storage by value.
    /// @param device Current compute backend or null for software.
    void submit(orion::PoseDevice* device)
    {
        const orion::Skeleton pose = articulate(m_atlas->bind, m_state.angles);
        if ((m_frame != nullptr) && !m_atlas->joint.accept(pose, m_state, m_frame->settings.angles)) {
            return;
        }
        if (!m_work) {
            m_work = std::make_shared<std::array<Work, names.size()>>();
        }
        Settings proposed = m_state;
        proposed.blocked  = false;
        auto frame        = std::make_shared<Frame>(
            Frame { .pose = pose, .tissues = measure(m_atlas->paths, pose), .settings = proposed });
        auto next      = std::make_shared<Candidate>();
        next->frame    = frame;
        next->selected = dirty(*frame);
        next->tasks.submit([frame] { frame->instruments = panel(frame->settings, frame->tissues); });
        for (const std::size_t index : next->selected) {
            m_atlas->layers.at(index).prepare(frame->pose, frame->tissues, m_work->at(index), device);
            if (m_work->at(index).contact) {
                next->tasks.submit([atlas = m_atlas, work = m_work, frame, index] {
                    atlas->layers.at(index).solve(frame->pose, work->at(index));
                });
            }
        }
        m_pending = std::move(next);
    }

    /// @brief Select the surfaces that need new material coordinates.
    /// @details Retain hidden contact checks and unchanged immutable snapshots.
    /// @param frame Candidate frame.
    /// @return Indices of invalidated active or contact layers.
    std::vector<std::size_t> dirty(Frame& frame) const
    {
        std::vector<std::size_t> selected;
        constexpr std::array order { View::Muscles, View::DeepMuscles, View::Tendons, View::Bones, View::Fascia,
            View::Skin };
        for (const View view : order) {
            const std::size_t index = static_cast<std::size_t>(view);
            const Layer& layer      = m_atlas->layers.at(index);
            if ((m_frame != nullptr) && !layer.changed(m_frame->pose, frame.pose, m_frame->tissues, frame.tissues)) {
                frame.cache.at(index) = m_frame->cache.at(index);
            }
            const bool contact = (view == View::Muscles) || (view == View::DeepMuscles) || (view == View::Tendons);
            if (!frame.cache.at(index) && (contact || m_state.layers.at(view).active())) {
                selected.push_back(index);
            }
        }
        return selected;
    }

    /// @brief Validate contact and finish the previous frame.
    /// @details Revert unresolved poses before sampling more input. No worker writes to the world.
    /// @param device Optional current backend for normals.
    void complete(orion::PoseDevice* device)
    {
        const std::shared_ptr<Candidate> next = std::move(m_pending);
        next->tasks.join();
        for (const std::size_t index : next->selected) {
            if (!m_work->at(index).accepted) {
                if (!m_frame) {
                    throw std::runtime_error("Initial leg pose intersects a bone");
                }
                m_state.angles  = m_frame->settings.angles;
                m_state.blocked = true;
                return;
            }
            if (device != nullptr) {
                m_atlas->layers.at(index).normals(m_work->at(index), *device);
            }
        }
        orion::parallelPose(next->selected.size(), [&](std::size_t slotIndex) {
            const std::size_t index      = next->selected.at(slotIndex);
            next->frame->cache.at(index) = m_atlas->layers.at(index).expand(m_work->at(index));
        });
        if (device != nullptr) {
            for (const std::size_t index : next->selected) {
                m_atlas->layers.at(index).associate(*device, next->frame->cache.at(index));
            }
        }
        m_state.blocked = false;
        m_frame         = next->frame;
    }

    /// @brief Create the display once.
    /// @details Reserve all slots before attaching the background.
    /// @param world Play copy.
    void create(orion::World& world)
    {
        for (std::size_t i = 0; i < names.size(); ++i) {
            m_slots.at(i) = slot(world, names.at(i));
        }
        m_panel    = slot(world, "legPanel");
        m_back     = slot(world, "legBackground");
        m_captions = slot(world, "legLabels");

        draw(world.at(m_panel)).alignOverlay    = true;
        draw(world.at(m_captions)).alignOverlay = true;
        draw(world.at(m_back)).mesh             = backdrop();
        draw(world.at(m_captions)).mesh         = captions();
    }

    /// @brief Publish changes to individual tissues.
    /// @details Deform each source at most once per pose. Always apply opacity to the original posed mesh.
    /// @param world Play copy.
    /// @param previous Settings at the previous tick.
    /// @param moved True when the reference to the posed frame changed.
    void display(orion::World& world, const orion::AnatomicalLayers& previous, bool moved)
    {
        for (const View layer : orion::anatomicalLayers) {
            const orion::LayerAppearance appearance = m_state.layers.at(layer);
            if (!moved && (appearance == previous.at(layer))) {
                continue;
            }
            const std::size_t index = static_cast<std::size_t>(layer);
            orion::Entity& entity   = world.at(m_slots.at(index));
            entity.enabled          = appearance.active();
            orion::Mesh& source     = m_frame->cache.at(index);
            if (entity.enabled && !source) {
                source = m_atlas->layers.at(index).render(m_frame->pose, m_frame->tissues);
            }
            draw(entity).mesh = m_state.layers.apply(layer, source);
        }
    }

    /// @brief Orbit the camera around the posed limb.
    /// @details Zoom changes the inspection distance. Foreground text follows the camera.
    /// @param world Play copy.
    /// @param identifier Root camera.
    void aim(orion::World& world, orion::Id identifier) const
    {
        const Point angles(-m_state.pitch, m_state.yaw, 0);
        const glm::mat3 basis     = glm::mat3_cast(glm::quat(glm::radians(angles)));
        const auto [centre, span] = frameSize(m_frame->pose, basis);
        const float distance      = span / (2 * m_state.zoom * std::tan(glm::radians(fov / 2)));
        constexpr std::array focus { Hip, Hip, Hip, Knee, Ankle, Second };
        constexpr float detail    = 2.25F;
        const Point pivot         = m_frame->pose.position(focus.at(m_state.axis));
        const Point target        = glm::mix(centre, pivot, glm::smoothstep(1.F, detail, m_state.zoom));
        const Point eye           = target + basis * Point(0, 0, distance);
        orion::Entity& camera     = world.at(identifier);
        camera.transform.position = eye;
        if (!camera.camera) {
            throw std::logic_error("Missing study camera");
        }
        camera.camera->viewRotation    = basis;
        camera.camera->verticalFov     = fov;
        constexpr float background     = 6;
        constexpr float foreground     = .12F;
        world.at(m_back).transform     = plane(eye, angles, background);
        world.at(m_panel).transform    = plane(eye, angles, foreground);
        world.at(m_captions).transform = world.at(m_panel).transform;
    }

    std::shared_ptr<const Atlas> m_atlas = std::make_shared<Atlas>(); ///< Neutral assets.
    bool m_shown                         = false; ///< True after the first publication.
    std::shared_ptr<Candidate> m_pending; ///< At most one independent contact solve.
    std::shared_ptr<std::array<Work, names.size()>> m_work; ///< Session-local contact caches.
    Settings m_displayed; ///< Last complete pose and controls.
    Settings m_state; ///< Interactive controls.
    std::shared_ptr<Frame> m_frame; ///< Pose after the first tick.
    std::array<orion::Id, names.size()> m_slots { }; ///< Anatomy surfaces.
    orion::Id m_captions = 0; ///< Fixed lettering.
    orion::Id m_panel    = 0; ///< Instrument display.
    orion::Id m_back     = 0; ///< Background.
};
}

void install(orion::Registry& registry)
{
    const Study study;
    study.meshes(registry);
    registry.addBehaviour(key, { }, [](orion::Entity&, const orion::Parameters&, const orion::Step&) { });
    registry.addSystem(key, study);
}
}

#ifdef ORION_HAS_EXTENSION
void orion::extendProject(Registry& registry)
{
    LegStudy::install(registry);
}
#endif
