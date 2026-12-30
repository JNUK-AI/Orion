#include "Stage.h"
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <orion/World.h>
#include <string>
#include <utility>
#include <vector>

namespace PuttingChallenge {
Point rgb(Colour value)
{
    return Point(value / 65536U, value / 256U % 256U, value % 256U) / 255.F;
}

Matrix pose(Point offset, Point angle, Point scale)
{
    return orion::Transform { .position = offset, .rotation = angle, .scale = scale }.matrix();
}

void oval(Model& model, Colour colour, Point p, Point r)
{
    const auto ring
        = [=](float h, float w) { return orion::LoftSection { p.y + h * r.y, r.x * w, r.z * w, p.z, p.x }; };
    model.loft(rgb(colour),
        { ring(-1, .02F), ring(-.924F, .383F), ring(-.707F, .707F), ring(-.383F, .924F), ring(0, 1), ring(.383F, .924F),
            ring(.707F, .707F), ring(.924F, .383F), ring(1, .02F) },
        20);
}

orion::Mesh paint(Model& model, float strength)
{
    const orion::Mesh source = model.release();
    auto result              = std::make_shared<std::vector<orion::Vertex>>(*source);
    for (orion::Vertex& vertex : *result) {
        const float sun = glm::dot(vertex.normal, Point(-.52F, .78F, .34F));
        const float shade
            = (1 - glm::smoothstep(-.07F, .07F, sun)) * .75F + (1 - glm::smoothstep(-.65F, -.55F, sun)) * .25F;
        vertex.tint *= Point(1) - Point(.28F, .31F, .18F) * shade * strength;
        vertex.unlit = 1;
    }
    return result;
}

void Stage::add(const std::string& key, Model& model, float strength)
{
    m_registry.addMesh(key, paint(model, strength));
}

void Stage::put(const std::string& key, const Matrix& transform)
{
    orion::Surface part = m_registry.surface(key);
    part.color          = Point(1);
    frame.draws.push_back(
        { .id = static_cast<orion::Id>(frame.draws.size() + 1), .model = transform, .surface = std::move(part) });
}

}
