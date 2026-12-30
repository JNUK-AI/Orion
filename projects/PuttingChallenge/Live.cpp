#define GLM_ENABLE_EXPERIMENTAL
#include "Stage.h"
#include <cstddef>
#include <filesystem>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_access.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <map>
#include <memory>
#include <orion/Frame.h>
#include <orion/Simulation.h>
#include <orion/World.h>
#include <string>
#include <vector>

namespace PuttingChallenge {
namespace {
constexpr const char* sequenceKey = "PuttingChallenge"; ///< Opt-in camera behaviour.

/// @brief Convert a rigid part and its positive axis scales to an Orion pose.
/// @details The authored models use no shear. Remove scale before extracting angles in degrees.
/// @param model World transform of the part.
/// @return Root entity pose.
orion::Transform placement(const Matrix& model)
{
    constexpr int translationColumn = 3;
    const Point right(glm::column(model, 0));
    const Point vertical(glm::column(model, 1));
    const Point forward(glm::column(model, 2));
    const float width  = glm::length(right);
    const float height = glm::length(vertical);
    const float depth  = glm::length(forward);
    const Matrix basis(glm::mat3(right / width, vertical / height, forward / depth));
    float angleX = 0;
    float angleY = 0;
    float angleZ = 0;
    glm::extractEulerAngleZYX(basis, angleZ, angleY, angleX);
    return { .position = Point(glm::column(model, translationColumn)),
        .rotation      = glm::degrees(Point(angleX, angleY, angleZ)),
        .scale         = Point(width, height, depth) };
}

/// @brief Aim the root camera during Play.
/// @details Keep the view axes in the lens so the authored pose stays intact.
/// @param entity Runtime camera.
/// @param parameters Unused behaviour fields.
/// @param step Simulation time.
void aim(orion::Entity& entity, [[maybe_unused]] const orion::Parameters& parameters, const orion::Step& step)
{
    if (entity.camera) {
        const orion::View view      = viewpoint(static_cast<float>(step.time));
        entity.transform            = { .position = view.eye };
        entity.camera->verticalFov  = view.verticalFov;
        entity.camera->viewRotation = glm::transpose(glm::mat3(view.view()));
    }
}

/// @brief Find a visible controller in the authored project.
/// @details A project without this behaviour does not start the demonstration.
/// @param world Runtime world.
/// @return True for a visible root camera with the registered behaviour.
bool requested(const orion::World& world)
{
    for (const auto& [entityId, entity] : world.entities()) {
        if (!entity.camera || (world.parent(entityId) != 0) || !world.visible(entityId)) {
            continue;
        }
        for (const orion::Script& script : entity.scripts) {
            if (script.key == sequenceKey) {
                return true;
            }
        }
    }
    return false;
}

/// @brief Own the scene parts for a single Play session.
/// @details The registry copies this system when Play starts. Each mesh instance keeps its entity across frames.
class Playback final {
public:
    /// @brief Publish the current shot into the standard player world.
    /// @details Start the recording once and leave the last frame on screen after the camera stops.
    /// @param world Disposable world.
    /// @param step Fixed simulation tick.
    void operator()(orion::World& world, const orion::Step& step)
    {
        if (!m_audio) {
            if (!requested(world)) {
                return;
            }
            const std::filesystem::path folder = std::filesystem::read_symlink("/proc/self/exe").parent_path();
            m_audio                            = recording(folder / "PuttingChallenge.f32");
            landscape(m_stage);
            costume(m_stage);
            world.sounds.push_back({ .time = step.time, .samples = m_audio });
        }
        constexpr double hold = 37;
        if (step.time > hold) {
            return;
        }
        compose(m_stage, static_cast<float>(step.time), *m_audio);
        publish(world);
    }

private:
    /// @brief Reuse entities in order of appearance for each mesh.
    /// @details Hide unused instances when the shot changes. Reacquire the entity after each insertion.
    /// @param world Disposable world.
    void publish(orion::World& world)
    {
        for (const auto& [key, instances] : m_parts) {
            for (orion::Id partId : instances) {
                world.at(partId).enabled = false;
            }
        }
        std::map<std::string, std::size_t> used;
        for (const orion::Draw& draw : m_stage.frame.draws) {
            const std::string& key            = draw.surface.key;
            const std::size_t index           = used[key]++;
            std::vector<orion::Id>& instances = m_parts[key];
            if (index == instances.size()) {
                const orion::Id partId   = world.create(key);
                world.at(partId).surface = draw.surface;
                instances.push_back(partId);
            }
            orion::Entity& part = world.at(instances.at(index));
            part.enabled        = true;
            part.transform      = placement(draw.model);
        }
    }
    Stage m_stage; ///< Geometry and shot state.
    std::shared_ptr<const std::vector<float>> m_audio; ///< One recording per session.
    std::map<std::string, std::vector<orion::Id>> m_parts; ///< Stable identities grouped by mesh.
};
}
}
void orion::extendProject(Registry& registry)
{
    registry.addBehaviour(PuttingChallenge::sequenceKey, { }, PuttingChallenge::aim);
    registry.addSystem(PuttingChallenge::sequenceKey, PuttingChallenge::Playback { });
}
