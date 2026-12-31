#include "Anatomy.h"
#include "Forearm.h"
#include "orion/Collision.h"
#include "orion/Skeleton.h"
#include "orion/World.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <memory>
#include <numeric>
#include <orion/Muscle.h>
#include <orion/Tissue.h>
#include <stdexcept>
#include <vector>

namespace ArmStudy {
namespace {
constexpr std::size_t triangle = 3; ///< Corners per triangle.

/// @brief Reconstruct smooth normals from final positions.
/// @details Use each face area as the weight at shared points.
/// @param vertices Expanded triangles.
/// @param groups Point index for each corner.
/// @param count Number of distinct points.
void smooth(Corners& vertices, const std::vector<std::size_t>& groups, std::size_t count)
{
    std::vector<Point> normals(count, Point(0));
    for (std::size_t i = 0; i < vertices.size(); i += triangle) {
        const Point base = vertices.at(i).position;
        const Point face = glm::cross(vertices.at(i + 1).position - base, vertices.at(i + 2).position - base);
        for (std::size_t j = i; j < i + triangle; ++j) {
            normals.at(groups.at(j)) += face;
        }
    }
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        vertices.at(i).normal = glm::normalize(normals.at(groups.at(i)));
    }
}

/// @brief Expand indexed contours for Orion.
/// @details Repeated corners share the same position and normal.
/// @param form Bind geometry.
/// @return Immutable triangle list.
orion::Mesh expand(const Form& form)
{
    auto mesh = std::make_shared<Corners>();
    mesh->reserve(form.indices.size());
    for (const std::size_t index : form.indices) {
        constexpr float fill = .045F;
        mesh->push_back({ .position = form.points.at(index),
            .normal                 = hinge,
            .tint                   = form.colours.at(mesh->size()),
            .unlit                  = fill });
    }
    smooth(*mesh, form.indices, form.points.size());
    return mesh;
}

/// @brief Blend the elbow and distribute pronation along the forearm.
/// @details Only the wrist and palm receive the full twist.
/// @param mesh Rest geometry.
/// @return Normalised contributions for each corner.
std::vector<orion::Weights> bindWeights(const orion::Mesh& mesh)
{
    constexpr float halfWidth      = .116F;
    constexpr float transfer       = .04F;
    constexpr float bias           = .14F;
    constexpr float diameterFactor = 4;
    constexpr float carpal         = .235F;
    std::vector<orion::Weights> result;
    result.reserve(mesh->size());
    for (const orion::Vertex& vertex : *mesh) {
        const float x    = glm::dot(vertex.position, longitudinal);
        const float flex = glm::smoothstep(-halfWidth, halfWidth, x);
        // The radial side follows the moving shaft earlier than the ulnar side.
        // Both converge continuously to the carpal frame across the wrist.
        const float side     = glm::clamp(glm::dot(vertex.position, vertical + hinge) / transfer, -1.F, 1.F);
        const float fraction = glm::clamp(x / wrist, 0.F, 1.F);
        const float blend    = fraction + (side * bias * diameterFactor * fraction * (1 - fraction));
        const float turn     = flex * blend;
        const float palm     = glm::smoothstep(carpal, wrist, x);
        result.push_back({ orion::Influence { .joint = humerus, .weight = 1 - flex },
            orion::Influence { .joint = ulna, .weight = flex - turn },
            orion::Influence { .joint = radius, .weight = turn * (1 - palm) },
            orion::Influence { .joint = hand, .weight = turn * palm } });
    }
    return result;
}

/// @brief Carry the elbow pad towards the inside of the bend.
/// @details Muscle strain is evaluated independently in the bone frames.
/// @param rest Local point in metres.
/// @param amount Fraction of full flexion.
/// @param inward Interior angle bisector.
/// @return Displacement in model metres.
Point cushion(Point rest, float amount, Point inward)
{
    constexpr float creaseWidth = .098F;
    constexpr float inner       = .018F;
    constexpr float outer       = -.032F;
    constexpr float lift        = .019F;
    const float crease          = 1 - glm::smoothstep(0.F, creaseWidth, std::abs(glm::dot(rest, longitudinal)));
    return inward * (amount * lift * crease * glm::smoothstep(outer, inner, glm::dot(rest, vertical)));
}

/// @brief Trace the actual deformed edges.
/// @details Inset each triangle to form an opaque border without overlapping the fill.
/// @param vertices Skin to show as a technical drawing.
/// @return Triangle borders and infill.
orion::Mesh cage(const Corners& vertices)
{
    constexpr float inset       = .064F;
    constexpr std::size_t parts = 7;
    constexpr Point line(.34F, .87F, .91F);
    constexpr Point shade(.03F, .19F, .26F);
    auto result = std::make_shared<Corners>();
    result->reserve(vertices.size() * parts);
    for (std::size_t i = 0; i < vertices.size(); i += triangle) {
        const Point centre = (vertices.at(i).position + vertices.at(i + 1).position + vertices.at(i + 2).position)
            / static_cast<float>(triangle);
        std::array<orion::Vertex, triangle> outside;
        std::array<orion::Vertex, triangle> inside;
        for (std::size_t j = 0; j < triangle; ++j) {
            outside.at(j)         = vertices.at(i + j);
            outside.at(j).tint    = line;
            inside.at(j)          = outside.at(j);
            inside.at(j).position = glm::mix(outside.at(j).position, centre, inset);
        }
        for (std::size_t j = 0; j < triangle; ++j) {
            const std::size_t next = (j + 1) % triangle;
            result->insert(result->end(),
                { outside.at(j), outside.at(next), inside.at(next), inside.at(next), inside.at(j), outside.at(j) });
        }
        for (orion::Vertex& point : inside) {
            point.tint = shade;
            result->push_back(point);
        }
    }
    return result;
}

/// @brief Measure the signed separation at an elbow target.
/// @details Forward kinematics moves the guards with the bones.
/// @param rig Local pose to update.
/// @param bend Flexion in degrees.
/// @return Clearance after the contact margin in metres.
double testBend(orion::Skeleton& rig, float bend)
{
    const std::array pairs { guards() };
    rig.rotate(ulna, glm::angleAxis(glm::radians(bend), hinge));
    return orion::poseClearance(rig, pairs);
}

/// @brief Limit an attempted flexion to the first contact.
/// @details Separation decreases monotonically for these collinear bone guards.
/// @param rig Working skeleton.
/// @param target Requested flexion in degrees.
/// @return Accepted angle with signed separation and contact flag.
Sample constrain(orion::Skeleton& rig, float target)
{
    Sample result;
    result.bend      = target;
    result.clearance = testBend(rig, target);
    if (result.clearance < 0) {
        result.contact           = true;
        constexpr int iterations = 20;
        float low                = 0;
        float high               = target;
        for (int i = 0; i < iterations; ++i) {
            const float trial = std::midpoint(low, high);
            if (testBend(rig, trial) < 0) {
                high = trial;
            } else {
                low = trial;
            }
        }
        result.bend      = low;
        result.clearance = testBend(rig, low);
    }
    return result;
}
}

bool Pose::operator==(const Pose& other) const
{
    return (std::abs(bend - other.bend) <= 0) && (std::abs(twist - other.twist) <= 0) && (preserve == other.preserve);
}

Layer::Layer(const orion::Skeleton& rig, const Form& form, const Paths& paths)
    : m_groups(form.indices)
    , m_ease(form.ease)
    , m_base(expand(form))
    , m_weights(bindWeights(m_base))
    , m_skin(rig, m_base, m_weights)
{
    Tissues neutral;
    for (std::size_t i = 0; i < paths.size(); ++i) {
        neutral.at(i) = paths.at(i).sample(rig);
    }
    m_rest = deform(rig, { .bend = 0, .twist = 0 }, muscleEnvelope(neutral));
}

orion::Mesh Layer::rest() const
{
    return m_rest;
}

namespace {
/// @brief Measure the radius of the shared soft tissue region.
/// @details The narrower link limits contact. The skin also fills the guard margin.
/// @param pair Guard radii and margin in metres.
/// @return Effective radius in metres.
float foldRadius(const orion::CollisionPair& pair)
{
    return std::min(pair.first.shape.radius, pair.second.shape.radius) + pair.margin;
}

/// @brief Derive the inner skin contact from the moving guards.
/// @details Begin compression within one tissue radius of the motion limit.
/// @param rig Posed bones in model space.
/// @return Constraint shared by skin and garment.
orion::TissueFold elbowFold(const orion::Skeleton& rig)
{
    const std::array pairs { guards() };
    const orion::CollisionPair& pair = pairs.front();
    const float reach                = foldRadius(pair);
    const float gap                  = static_cast<float>(orion::poseClearance(rig, pairs));
    const float compression          = 1 - glm::smoothstep(0.F, reach, gap);
    return { rig.position(ulna), -longitudinal, rig.orientation(ulna) * longitudinal, reach, compression };
}

/// @brief Carry the outward direction through the weighted joint frames.
/// @details Use the same direction for the inside and outside of the garment.
/// @param rest Position on the neutral scaffold.
/// @param weights Joint contributions at this point.
/// @param rig Current joint frames.
/// @return Unit outward direction or zero at an axial pole.
Point radial(Point rest, const orion::Weights& weights, const orion::Skeleton& rig)
{
    const Point axis = rest - glm::dot(rest, longitudinal) * longitudinal;
    Point normal(0);
    for (const orion::Influence& part : weights) {
        normal += part.weight * (rig.orientation(part.joint) * axis);
    }
    return glm::length(normal) > 0 ? glm::normalize(normal) : Point(0);
}
}

orion::Mesh Layer::deform(const orion::Skeleton& rig, Pose pose, const orion::MuscleEnvelope& envelope) const
{
    const orion::Mesh current    = pose.preserve ? m_skin.deformDualQuaternion(rig) : m_skin.deform(rig);
    auto vertices                = std::make_shared<Corners>(*current);
    const orion::TissueFold fold = elbowFold(rig);
    const Point inward           = glm::normalize(vertical + rig.orientation(ulna) * vertical);
    constexpr float peak         = 120;
    const float amount           = glm::smoothstep(0.F, peak, pose.bend);
    std::vector<Point> positions(m_ease.size());
    std::vector<bool> sampled(m_ease.size(), false);
    for (std::size_t i = 0; i < vertices->size(); ++i) {
        const std::size_t index = m_groups.at(i);
        if (!sampled.at(index)) {
            const Point rest   = m_base->at(i).position;
            const Point normal = radial(rest, m_weights.at(i), rig);
            Point point        = current->at(i).position + cushion(rest, amount, inward);
            if (glm::length(normal) > 0) {
                const Point skin = point - m_ease.at(index) * normal;
                point += normal * envelope.lift(skin, normal);
            }
            positions.at(index) = fold.deform(point);
            sampled.at(index)   = true;
        }
        vertices->at(i).position = positions.at(index);
    }
    smooth(*vertices, m_groups, m_ease.size());
    return vertices;
}

double Layer::correctVolume(Sample& frame, double target) const
{
    const double original = orion::enclosedVolume(frame.body);
    auto vertices         = std::make_shared<Corners>(*frame.body);
    // Distribute the correction by relative section area. The thinner forearm
    // has less room for compression between its tendons and the skin.
    const orion::CollisionPair pair = guards();
    const float ratio               = pair.second.shape.radius / pair.first.shape.radius;
    const float forearmShare        = ratio * ratio;
    // Each position changes along the same axis. All products that contain two
    // parallel changes vanish in a tetrahedron determinant. Volume is therefore
    // affine in the adjustment even when the individual vertex weights differ.
    const auto adjust = [&](float change) {
        for (std::size_t i = 0; i < vertices->size(); ++i) {
            const Point position          = frame.body->at(i).position;
            const orion::Weights& weights = m_weights.at(i);
            const float compliance
                = (1 - weights.at(hand).weight) * glm::mix(forearmShare, 1.F, weights.at(humerus).weight);
            vertices->at(i).position = position + (hinge * (change * compliance * glm::dot(position, hinge)));
        }
    };
    adjust(1);
    const double slope = orion::enclosedVolume(vertices) - original;
    if (!(slope > 0)) {
        throw std::logic_error("No deformable arm volume");
    }
    const double change = (target - original) / slope;
    adjust(static_cast<float>(change));
    smooth(*vertices, m_groups, m_ease.size());
    frame.body = vertices;
    return 1 + change;
}

orion::Mesh Layer::inspect(const orion::Mesh& mesh, Display mode) const
{
    if (mode == Display::Skin) {
        return mesh;
    }
    if (mode == Display::Overlay) {
        constexpr float opacity = .22F;
        constexpr Point tissue(.69F, .86F, .92F);
        auto shell = std::make_shared<Corners>(*mesh);
        for (orion::Vertex& vertex : *shell) {
            vertex.tint    = tissue;
            vertex.opacity = opacity;
        }
        return shell;
    }
    if (mode == Display::Cage) {
        return cage(*mesh);
    }
    constexpr std::array hues { Point(.22F, .4F, 1), Point(.10F, .88F, .68F), Point(1, .43F, .12F),
        Point(1, .78F, .32F) };
    auto vertices = std::make_shared<Corners>(*mesh);
    for (std::size_t i = 0; i < mesh->size(); ++i) {
        Point colour(0);
        for (const orion::Influence& influence : m_weights.at(i)) {
            colour += influence.weight * hues.at(influence.joint);
        }
        vertices->at(i).tint = colour;
    }
    return vertices;
}

orion::CollisionPair guards()
{
    constexpr orion::Capsule upper { .start = { .04F, 0, 0 }, .end = { .19F, 0, 0 }, .radius = .067F };
    constexpr orion::Capsule lower { .start = { .12F, 0, 0 }, .end = { .241F, 0, 0 }, .radius = .05F };

    constexpr float margin = .003F;
    return { .first = { .joint = 0, .shape = upper }, .second = { .joint = ulna, .shape = lower }, .margin = margin };
}

Arm::Arm()
    : bind(forearm())
    , paths(attachments(bind))
    , body(bind, anatomy(), paths)
    , sleeve(bind, garment(), paths)
    , volume(orion::enclosedVolume(body.rest()))
{
}

Sample Arm::sample(Pose request, const Sample* previous) const
{
    orion::Skeleton rig = bind;
    Sample result       = constrain(rig, std::clamp(request.bend, 0.F, maxBend));
    request.bend        = result.bend;
    rig.rotate(radius, glm::angleAxis(glm::radians(request.twist), glm::normalize(ulnarHead - radialHead)));
    articulate(*this, rig, result);
    result.tissueState                   = settleMuscles(result.tissues);
    const orion::MuscleEnvelope envelope = muscleEnvelope(result.tissueState);
    result.body                          = body.deform(rig, request, envelope);
    result.sleeve                        = sleeve.deform(rig, request, envelope);
    if (request.preserve) {
        const double scale = body.correctVolume(result, volume);
        result.sleeve      = orion::restoreVolume(result.sleeve, scale * orion::enclosedVolume(result.sleeve), hinge);
    }
    result.ratio     = orion::enclosedVolume(result.body) / volume;
    result.corrected = request.preserve;
    if ((previous != nullptr) && (previous->corrected == request.preserve)) {
        result.skin = previous->skin;
    }
    // Place the first row of rays just inside the elbow. The positive side faces the forearm.
    constexpr float halfSpan = .5F * sites * spacing;
    const Point inward       = glm::normalize(vertical + rig.orientation(ulna) * vertical);
    const Point centre       = rig.position(ulna) + halfSpan * inward;
    result.skin.step(result.body, { .centre = centre, .along = inward, .lateral = hinge });
    const Point axis   = rig.orientation(ulna) * glm::normalize(ulnarHead - radialHead);
    result.twistMoment = glm::dot(axis, result.skin.frictionMoment(rig.position(radius)));
    return result;
}
}
