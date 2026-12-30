#include "Stage.h"
#include <functional>
#include <glm/geometric.hpp>
#include <map>
#include <orion/MeshBuilder.h>
#include <orion/Skeleton.h>
#include <orion/World.h>
#include <string>
#include <utility>
#include <vector>

namespace PuttingChallenge {
Point rgb(Colour value)
{
    constexpr unsigned int levels     = 256;
    constexpr unsigned int redDivisor = levels * levels;
    return Point(value / redDivisor, value / levels % levels, value % levels) / static_cast<float>(levels - 1);
}

Matrix pose(Point offset, Point angle, Point scale)
{
    return orion::Transform { .position = offset, .rotation = angle, .scale = scale }.matrix();
}

void oval(Model& model, Colour colour, Point centre, Point radii)
{
    constexpr Point lateral(1, 0, 0);
    constexpr Point vertical(0, 1, 0);
    constexpr Point depth(0, 0, 1);
    // Rounded samples of the unit circle at 22.5 degree intervals.
    constexpr float cosine   = .924F;
    constexpr float sine     = .383F;
    constexpr float diagonal = .707F;
    constexpr float pole     = .02F;
    constexpr int divisions  = 20;
    const auto ring          = [=](float height, float width) {
        return orion::LoftSection { .y = glm::dot(centre, vertical) + (height * glm::dot(radii, vertical)),
            .width                     = glm::dot(radii, lateral) * width,
            .depth                     = glm::dot(radii, depth) * width,
            .z                         = glm::dot(centre, depth),
            .x                         = glm::dot(centre, lateral) };
    };
    model.loft(rgb(colour),
        { ring(-1, pole), ring(-cosine, sine), ring(-diagonal, diagonal), ring(-sine, cosine), ring(0, 1),
            ring(sine, cosine), ring(diagonal, diagonal), ring(cosine, sine), ring(1, pole) },
        divisions);
}

orion::Mesh Model::finish(bool fixed)
{
    if (fixed) {
        for (orion::Vertex& vertex : m_vertices) {
            vertex.unlit = 1;
        }
    }
    return release();
}

void Stage::add(const std::string& key, Model& model, float strength, float outline)
{
    m_registry.addMesh(key, model.finish(strength <= 0));
    orion::Surface part = m_registry.surface(key);
    part.color          = Point(1);
    part.celShade       = strength;
    part.outline        = outline;
    m_materials.emplace(key, std::move(part));
}

void Stage::bind(const std::string& key, const std::function<orion::Weights(Point)>& weights)
{
    const orion::Mesh& mesh = m_materials.at(key).mesh;
    std::vector<orion::Weights> groups;
    groups.reserve(mesh->size());
    for (const orion::Vertex& vertex : *mesh) {
        groups.push_back(weights(vertex.position));
    }
    m_skins.try_emplace(key, rig, mesh, std::move(groups));
}

void Stage::put(const std::string& key, const Matrix& transform)
{
    frame.draws.push_back(
        { .id = static_cast<orion::Id>(frame.draws.size() + 1), .model = transform, .surface = m_materials.at(key) });
    const std::map<std::string, orion::Skin>::const_iterator found = m_skins.find(key);
    if (found != m_skins.end()) {
        frame.draws.back().surface.mesh = found->second.deform(rig);
    }
}
}
