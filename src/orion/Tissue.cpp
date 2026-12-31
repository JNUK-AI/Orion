#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>
#include <orion/Muscle.h>
#include <orion/Tissue.h>
#include <span>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
/// @brief Bound the convex hull of two sections.
/// @details Each box encloses the two full ellipses.
struct Span final {
    MuscleSection begin; ///< First transverse section.
    MuscleSection end; ///< Last transverse section.
    glm::vec3 low; ///< Minimum coordinates in metres.
    glm::vec3 high; ///< Maximum coordinates in metres.
};

/// @brief Compute the supports along the three coordinate axes.
/// @details The section is an affine image of a unit disc.
/// @param ring Source ellipse.
/// @return Half extent of the box in metres.
glm::vec3 extent(const MuscleSection& ring)
{
    return glm::sqrt(ring.first * ring.first + ring.second * ring.second);
}

/// @brief Cache the broad phase for a single body.
/// @details Rebuild the bounds on each pass because the centres can move.
/// @param body Sequence of neighbouring sections.
/// @return One box per span.
std::vector<Span> bounds(const Tissue& body)
{
    std::vector<Span> result;
    result.reserve(body.sections.size() - 1);
    for (std::size_t i = 1; i < body.sections.size(); ++i) {
        const MuscleSection& start  = body.sections.at(i - 1);
        const MuscleSection& finish = body.sections.at(i);
        const glm::vec3 first       = extent(start);
        const glm::vec3 last        = extent(finish);
        result.push_back({ .begin = start,
            .end                  = finish,
            .low                  = glm::min(start.centre - first, finish.centre - last),
            .high                 = glm::max(start.centre + first, finish.centre + last) });
    }
    return result;
}

/// @brief Locate a closest point on each of two finite axes.
/// @details Minimise squared distance on the unit square. Clamp the second parameter
/// and solve again on the corresponding boundary when the line solution lies outside.
/// @param left First span.
/// @param right Second span.
/// @return Unit vector from left to right. Intersecting axes use a common perpendicular.
glm::vec3 separatingAxis(const Span& left, const Span& right)
{
    const glm::dvec3 delta     = glm::dvec3(right.begin.centre) - glm::dvec3(left.begin.centre);
    const glm::dvec3 first     = glm::dvec3(left.end.centre) - glm::dvec3(left.begin.centre);
    const glm::dvec3 second    = glm::dvec3(right.end.centre) - glm::dvec3(right.begin.centre);
    const glm::dvec3 cross     = glm::cross(first, second);
    const double det           = glm::dot(cross, cross);
    const double coupling      = glm::dot(first, second);
    const double firstSquare   = glm::dot(first, first);
    const double secondSquare  = glm::dot(second, second);
    const double alongFirst    = glm::dot(first, delta);
    const double alongSecond   = glm::dot(second, delta);
    const double line          = det > 0 ? std::clamp(glm::dot(glm::cross(delta, second), cross) / det, 0., 1.) : 0.;
    const double other         = std::clamp(((line * coupling) - alongSecond) / secondSquare, 0., 1.);
    const double station       = std::clamp((alongFirst + (other * coupling)) / firstSquare, 0., 1.);
    const glm::dvec3 distance  = delta + other * second - station * first;
    constexpr double precision = 1.e-24;
    if (glm::dot(distance, distance) > precision * std::max(firstSquare, secondSquare)) {
        return { glm::normalize(distance) };
    }
    return det > 0 ? glm::vec3(glm::normalize(cross)) : glm::normalize(left.begin.first);
}

/// @brief Test an entire span against a separating plane.
/// @details Every triangle of the connecting surface lies within the convex hull of the end discs.
/// @param span Section pair.
/// @param normal Outward direction.
/// @param origin Local reference for projection.
/// @return Maximum coordinate in this direction in metres.
float support(const Span& span, glm::vec3 normal, glm::vec3 origin)
{
    return std::max(glm::dot(span.begin.centre - origin, normal) + span.begin.support(normal),
        glm::dot(span.end.centre - origin, normal) + span.end.support(normal));
}

/// @brief Append the possible contacts for a pair of bodies.
/// @details Intersect the boxes before evaluating the support intervals.
/// @param hits Output list for this iteration.
/// @param first First body spans.
/// @param second Second body spans.
/// @param pair Body indices.
void detect(std::vector<TissueContact>& hits, const std::vector<Span>& first, const std::vector<Span>& second,
    std::array<std::size_t, 2> pair)
{
    for (std::size_t i = 0; i < first.size(); ++i) {
        const Span& left = first.at(i);
        for (std::size_t j = 0; j < second.size(); ++j) {
            const Span& right = second.at(j);
            if (glm::any(glm::lessThan(left.high, right.low)) || glm::any(glm::lessThan(right.high, left.low))) {
                continue;
            }
            const glm::vec3 direction = separatingAxis(left, right);
            const float overlap
                = support(left, direction, left.begin.centre) + support(right, -direction, left.begin.centre);
            if (overlap > 0) {
                hits.push_back({ .first = pair.front(),
                    .second             = pair.back(),
                    .start              = i,
                    .other              = j,
                    .normal             = direction,
                    .depth              = overlap });
            }
        }
    }
}

/// @brief Gather contacts in deterministic body order.
/// @details The boxes contain the current section positions.
/// @param bodies Current sections in model space.
/// @return Conservative contacts between distinct bodies.
std::vector<TissueContact> contacts(std::span<const Tissue> bodies)
{
    std::vector<std::vector<Span>> boxes;
    boxes.reserve(bodies.size());
    for (const Tissue& body : bodies) {
        boxes.push_back(bounds(body));
    }
    std::vector<TissueContact> result;
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        for (std::size_t j = i + 1; j < boxes.size(); ++j) {
            detect(result, boxes.at(i), boxes.at(j), { i, j });
        }
    }
    return result;
}

/// @brief Reject invalid material parameters and degenerate geometry.
/// @details Check each ellipse before calculating a span direction.
/// @param body Unloaded sections in model space.
void validate(const Tissue& body)
{
    if (!(body.modulus > 0) || !std::isfinite(body.modulus) || (body.sections.size() < 2)) {
        throw std::invalid_argument("Invalid tissue material or path");
    }
    body.sections.front().validate();
    for (std::size_t i = 1; i < body.sections.size(); ++i) {
        body.sections.at(i).validate();
        const float length = glm::distance(body.sections.at(i).centre, body.sections.at(i - 1).centre);
        if (!(length > 0) || !std::isfinite(length)) {
            throw std::invalid_argument("Invalid tissue span");
        }
    }
}

/// @brief Accumulate local motion and limits on transverse dimensions.
/// @details Motion is in metres. Each scale is relative to the unloaded state.
struct Node final {
    glm::vec3 sum { 0 }; ///< Weighted corrections from all contacts.
    float weight  = 0; ///< Total weight of the corrections.
    float modulus = 0; ///< Positive material modulus in pascals.
    glm::vec2 scale { 1 }; ///< Remaining fraction of each transverse radius.
};

/// @brief Retain one work array for each body.
/// @details Indices correspond to the input sections.
using Work = std::vector<std::vector<Node>>;

/// @brief Collect the displacement requests for both ends of a span.
/// @details Weight by penetration so that shallow contacts cannot dominate a deep one.
/// @param nodes Corrections for one body.
/// @param first Index of the initial section.
/// @param movement Outward movement in metres.
/// @param depth Projected penetration in metres.
void load(std::vector<Node>& nodes, std::size_t first, glm::vec3 movement, float depth)
{
    for (std::size_t i = first; i <= first + 1; ++i) {
        nodes.at(i).sum += depth * movement;
        nodes.at(i).weight += depth;
    }
}

/// @brief Update the interior centres from the current contact forces.
/// @details Neighbour springs resist bends. A restoring spring limits drift from the unloaded path.
/// The two attachment centres never enter the update.
/// @param body Current body to update.
/// @param reference Unloaded configuration.
/// @param nodes Accumulated corrections for this body.
void displace(Tissue& body, const Tissue& reference, const std::vector<Node>& nodes)
{
    constexpr float neighbour  = .24F;
    constexpr float anchor     = .12F;
    constexpr float relaxation = .63F;
    glm::vec3 prior(0);
    for (std::size_t i = 1; i + 1 < nodes.size(); ++i) {
        const Node& node           = nodes.at(i);
        const glm::vec3 rest       = reference.sections.at(i).centre;
        const glm::vec3 offset     = body.sections.at(i).centre - rest;
        const glm::vec3 next       = body.sections.at(i + 1).centre - reference.sections.at(i + 1).centre;
        const glm::vec3 step       = node.weight > 0 ? node.sum / node.weight : glm::vec3(0);
        const glm::vec3 smooth     = neighbour * (prior + next - 2.F * offset);
        body.sections.at(i).centre = rest + (1 - anchor) * offset + smooth + relaxation * step;
        prior                      = offset;
    }
}

/// @brief Share the contact motion in proportion to compliance.
/// @details Compute all loads before moving any section to avoid order bias.
/// @param bodies Mutable bodies.
/// @param rest Input geometry.
/// @param work Work space for all nodes.
/// @param hits Candidate overlaps before this pass.
void relax(
    std::vector<Tissue>& bodies, std::span<const Tissue> rest, Work& work, const std::vector<TissueContact>& hits)
{
    for (std::vector<Node>& nodes : work) {
        std::ranges::fill(nodes, Node { .modulus = nodes.front().modulus });
    }
    for (const TissueContact& hit : hits) {
        const double first   = bodies.at(hit.first).modulus;
        const double second  = bodies.at(hit.second).modulus;
        const float fraction = static_cast<float>(second / (first + second));
        const glm::vec3 move = hit.depth * hit.normal;
        load(work.at(hit.first), hit.start, -fraction * move, hit.depth);
        load(work.at(hit.second), hit.other, (1 - fraction) * move, hit.depth);
    }
    std::size_t index = 0;
    for (const Tissue& reference : rest) {
        displace(bodies.at(index), reference, work.at(index));
        ++index;
    }
}

/// @brief Limit the directional support of one ellipse.
/// @details Prefer compression along the loaded axis. Normalise the result to the available width.
/// Each reduction preserves the half spaces that previous contacts imposed.
/// @param node Accumulated upper bounds on scale.
/// @param section Uncompressed radii.
/// @param normal Contact direction.
/// @param ratio Permitted fraction of the projected support.
void flatten(Node& node, const MuscleSection& section, glm::vec3 normal, float ratio)
{
    if (ratio >= 1) {
        return;
    }
    const glm::vec2 projected(glm::dot(section.first, normal), glm::dot(section.second, normal));
    const glm::vec2 unit  = glm::normalize(projected);
    const glm::vec2 shape = glm::max(glm::vec2(ratio), glm::vec2(1) - (1 - ratio) * unit * unit);
    const glm::vec2 scale = shape * (ratio / glm::length(shape * unit));
    node.scale            = glm::min(node.scale, scale);
}

/// @brief Distribute one penetration across the two section widths.
/// @details Equal contact pressure gives the linear elastic split. In a severe pinch
/// reserve part of the available space for each side before complete collapse.
/// @param left First section.
/// @param right Second section.
/// @param normal Contact direction.
/// @param firstNode First deformation bound.
/// @param secondNode Second deformation bound.
void compress(
    const MuscleSection& left, const MuscleSection& right, glm::vec3 normal, Node& firstNode, Node& secondNode)
{
    const float space = glm::dot(right.centre - left.centre, normal);
    const float one   = left.support(normal);
    const float two   = right.support(normal);
    if (space >= one + two) {
        return;
    }
    if (!(space > 0)) {
        throw std::domain_error("Tissue axes cannot be separated");
    }
    constexpr float safety   = .998F;
    constexpr double reserve = .25;
    const double budget      = safety * space;
    const double loadA       = static_cast<double>(one) / firstNode.modulus;
    const double loadB       = static_cast<double>(two) / secondNode.modulus;
    const double pressure    = (one + two - budget) / (loadA + loadB);
    const double width       = std::clamp(one - (loadA * pressure), reserve * budget * one / (one + two),
        budget - (reserve * budget * two / (one + two)));
    if (one > 0) {
        flatten(firstNode, left, normal, static_cast<float>(width / one));
    }
    if (two > 0) {
        flatten(secondNode, right, normal, static_cast<float>((budget - width) / two));
    }
}

/// @brief Enforce common support planes between all four pairs of end sections.
/// @details The convex span between the sections then lies on its own side of the plane.
/// @param bodies Posed geometry.
/// @param work Per-section compression bounds.
/// @param hit Contact between the two spans.
void constrain(const std::vector<Tissue>& bodies, Work& work, const TissueContact& hit)
{
    for (std::size_t i = hit.start; i <= hit.start + 1; ++i) {
        for (std::size_t j = hit.other; j <= hit.other + 1; ++j) {
            compress(bodies.at(hit.first).sections.at(i), bodies.at(hit.second).sections.at(j), hit.normal,
                work.at(hit.first).at(i), work.at(hit.second).at(j));
        }
    }
}

/// @brief Apply transverse strain and determine the maximum compressive stress.
/// @details The linear material model uses pascals. It does not integrate active fibre forces.
/// @param result Output geometry and pressure.
/// @param work Accumulated scale limits.
void applyStrain(TissueSolution& result, const Work& work)
{
    for (std::size_t i = 0; i < work.size(); ++i) {
        Tissue& body = result.bodies.at(i);
        for (std::size_t j = 0; j < work.at(i).size(); ++j) {
            const glm::vec2 scale  = work.at(i).at(j).scale;
            MuscleSection& section = body.sections.at(j);
            const float first      = glm::dot(scale, glm::vec2(1, 0));
            const float second     = glm::dot(scale, glm::vec2(0, 1));
            section.first *= first;
            section.second *= second;
            const float pressure        = body.modulus * (1 - std::min(first, second));
            result.pressure.at(i).at(j) = pressure;
            result.peak                 = std::max(result.peak, pressure);
        }
        validate(body);
    }
}
}

std::vector<TissueContact> tissueContacts(std::span<const Tissue> bodies)
{
    for (const Tissue& body : bodies) {
        validate(body);
    }
    return contacts(bodies);
}

TissueSolution settleTissues(std::span<const Tissue> bodies)
{
    TissueSolution result;
    result.bodies.assign(bodies.begin(), bodies.end());
    Work work;
    for (const Tissue& body : bodies) {
        validate(body);
        result.pressure.emplace_back(body.sections.size());
        work.emplace_back(body.sections.size(), Node { .modulus = body.modulus });
    }
    constexpr unsigned passes = 8;
    for (unsigned pass = 0; pass < passes; ++pass) {
        const std::vector<TissueContact> hits = contacts(result.bodies);
        if (hits.empty()) {
            return result;
        }
        relax(result.bodies, bodies, work, hits);
    }
    for (const TissueContact& hit : contacts(result.bodies)) {
        constrain(result.bodies, work, hit);
    }
    applyStrain(result, work);
    if (!contacts(result.bodies).empty()) {
        throw std::domain_error("Unresolved tissue contact");
    }
    return result;
}

namespace {
/// @brief Validate a direction and convert it to unit length.
/// @details Reject zero length and non-finite components before they affect the fold frame.
/// @param direction Vector along a limb.
/// @return Unit vector in the original direction.
glm::vec3 unitLink(glm::vec3 direction)
{
    const float length = glm::length(direction);
    if (!(length > 0) || !std::isfinite(length)) {
        throw std::invalid_argument("Invalid fold direction");
    }
    return direction / length;
}

/// @brief Check the components of one point.
/// @details Reject non-finite positions for both active and inactive contact.
/// @param point Position in metres.
void checkPoint(glm::vec3 point)
{
    if (!std::isfinite(glm::length(point))) {
        throw std::invalid_argument("Invalid fold position");
    }
}
}

TissueFold::TissueFold(glm::vec3 pivot, glm::vec3 first, glm::vec3 second, float radius, float compression)
    : m_pivot(pivot)
    , m_radius(radius)
    , m_compression(compression)
{
    checkPoint(pivot);
    if (!std::isfinite(radius) || !(radius > 0) || !std::isfinite(compression) || (compression < 0)
        || (compression > 1)) {
        throw std::invalid_argument("Invalid fold radius or compression");
    }
    const glm::vec3 left  = unitLink(first);
    const glm::vec3 right = unitLink(second);
    m_normal              = unitLink(right - left);
    constexpr float half  = .5F;
    m_sine                = half * glm::length(right - left);
    m_cosine              = half * glm::length(right + left);
    if (m_cosine > 0) {
        m_axis   = unitLink(glm::cross(left, right));
        m_inward = glm::cross(m_normal, m_axis);
    }
}

glm::vec3 TissueFold::deform(glm::vec3 point) const
{
    checkPoint(point);
    if ((m_compression <= 0) || (m_cosine <= 0)) {
        return point;
    }
    const glm::vec3 local = point - m_pivot;
    const float side      = glm::dot(local, m_normal);
    const float distance  = std::abs(side);
    const float reach     = glm::dot(local, m_inward);
    const float depth     = glm::dot(local, m_axis);
    // Distance from the nearer shaft towards the opposing limb.
    const float facing = (reach * m_sine) - (distance * m_cosine);
    if ((facing <= 0) || (std::abs(depth) >= m_radius)) {
        return point;
    }
    // Intersect a line normal to the bisector with the circular tissue section.
    // Keep a small fraction of the original spacing to retain distinct skin triangles.
    constexpr float residual   = .003F;
    constexpr float transition = .30F;
    constexpr float release    = .5F;
    const float support        = std::sqrt((m_radius * m_radius) - (depth * depth));
    const float gap            = ((reach * m_sine) - support) / m_cosine;
    const float goal           = std::clamp(gap, residual * distance, distance);
    // Once the two projected sections part, release the contact on both sides.
    const float load  = m_compression * (1 - glm::smoothstep(0.F, release * m_radius, gap));
    const float blend = load * glm::smoothstep(0.F, transition * m_radius, facing);
    return point - std::copysign(blend * (distance - goal), side) * m_normal;
}
}
