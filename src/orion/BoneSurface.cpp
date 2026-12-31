#include "orion/Attachment.h"
#include "orion/Collision.h"
#include "orion/Deformation.h"
#include "orion/World.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/ext/vector_uint3.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
constexpr std::size_t corners = 3; ///< Triangle size.
/// @brief Store the three positions of a face.
/// @details Coordinates are in bone metres.
using Triangle = std::array<glm::vec3, corners>;

/// @brief Compute squared length.
/// @details Compare squared distances until the last query.
/// @param value Displacement.
/// @return Squared length in square metres.
float squared(glm::vec3 value)
{
    return glm::dot(value, value);
}

/// @brief Bound one triangle or a group of faces.
/// @details Start with an empty interval in each direction.
struct Bounds final {
    glm::vec3 low { std::numeric_limits<float>::max() }; ///< Minimum corner.
    glm::vec3 high { std::numeric_limits<float>::lowest() }; ///< Maximum corner.
};

/// @brief Bound one triangle.
/// @details Each dimension includes both extreme positions.
/// @param triangle Triangle in bone space.
/// @return Smallest aligned box.
Bounds limits(const Triangle& triangle)
{
    const auto& [first, second, third] = triangle;
    return { .low = glm::min(glm::min(first, second), third), .high = glm::max(glm::max(first, second), third) };
}

/// @brief Test two bounding volumes.
/// @details Include tangent boxes so the narrow phase can reject them.
/// @param left First interval.
/// @param right Second interval.
/// @return True if each pair of axis intervals overlaps.
bool overlap(const Bounds& left, const Bounds& right)
{
    return glm::all(glm::lessThanEqual(left.low, right.high)) && glm::all(glm::lessThanEqual(right.low, left.high));
}

/// @brief Measure proximity to a group of faces.
/// @details Gives a lower bound on the distance to any contained point.
/// @param box Bounds of the group.
/// @param point Query location.
/// @return Squared distance in square metres.
float distanceBound(const Bounds& box, glm::vec3 point)
{
    return squared(point - glm::clamp(point, box.low, box.high));
}

/// @brief Cache a reference triangle.
/// @details Use the outward face normal to determine the side of the bone.
struct Facet final {
    Triangle points; ///< Three corners.
    glm::vec3 normal; ///< Unit normal.
    Bounds box; ///< Extent of the triangle.
};

/// @brief Accelerate small surface triangles with local candidate lists.
/// @details Each list covers one cell and the seven cells on its positive side.
/// Large or distant triangles retain the hierarchy as the general fallback.
class ContactGrid final {
    static constexpr std::size_t count = 32; ///< Cells along each reference axis.
    /// @brief Store triangle numbers in spatial hierarchy order.
    /// @details Cell indices saturate at the bounds of the surface.
    using Cell = std::vector<std::size_t>;

public:
    /// @brief Populate conservative neighbourhoods.
    /// @details Use the tree for large triangles that exceed the memory limit.
    /// @param bounds Complete bone extent.
    /// @param faces Ordered bone facets.
    void build(const Bounds& bounds, const std::vector<Facet>& faces)
    {
        constexpr std::size_t minimum = 128;
        if (faces.size() < minimum) {
            return;
        }
        m_origin               = bounds.low;
        const glm::vec3 extent = bounds.high - bounds.low;
        const float shortest   = std::ranges::max(std::bit_cast<std::array<float, corners>>(extent)) * .25F;
        m_scale                = static_cast<float>(count) / glm::max(extent, glm::vec3(shortest));
        if (!std::isfinite(squared(m_scale))) {
            return;
        }
        m_cells.resize(count * count * count);
        std::size_t total = 0;
        for (std::size_t i = 0; i < faces.size(); ++i) {
            total += insert(faces.at(i).box, i);
            constexpr std::size_t limit = 1000000;
            if (total > limit) {
                m_cells.clear();
                return;
            }
        }
    }

    /// @brief Retrieve every facet that can overlap a small query.
    /// @details The cell map puts overlapping intervals in at least one common cell.
    /// @param box Full query bounds.
    /// @return Borrowed candidates or null for a wider search.
    [[nodiscard]] const Cell* candidates(const Bounds& box) const
    {
        if (m_cells.empty()) {
            return nullptr;
        }
        const glm::uvec3 low  = cell(box.low);
        const glm::uvec3 high = cell(box.high);
        if (glm::any(glm::greaterThan(high - low, glm::uvec3(1)))) {
            return nullptr;
        }
        return &m_cells.at(offset(low));
    }

private:
    /// @brief Convert a position to a saturated cell.
    /// @details Positions outside the box share the nearest edge cell.
    /// @param point Position in bone metres.
    /// @return Three bounded indices.
    [[nodiscard]] glm::uvec3 cell(glm::vec3 point) const
    {
        return static_cast<glm::uvec3>(glm::clamp((point - m_origin) * m_scale, 0.F, static_cast<float>(count - 1)));
    }

    /// @brief Pack three grid coordinates.
    /// @details Each coordinate is below the grid resolution.
    /// @param index Cell coordinates.
    /// @return Linear cell index.
    static std::size_t offset(glm::uvec3 index)
    {
        const auto [column, row, plane] = std::bit_cast<std::array<unsigned, corners>>(index);
        return (((plane * count) + row) * count) + column;
    }

    /// @brief Add one triangle to all overlapping neighbourhoods.
    /// @details Include the adjacent cell below the minimum on each axis.
    /// @param box Bone face bounds.
    /// @param face Index in the triangle array.
    /// @return Number of entries inserted.
    std::size_t insert(const Bounds& box, std::size_t face)
    {
        const glm::uvec3 low            = glm::max(cell(box.low), glm::uvec3(1)) - 1U;
        const glm::uvec3 high           = cell(box.high);
        const auto [left, bottom, near] = std::bit_cast<std::array<unsigned, corners>>(low);
        const auto [right, top, far]    = std::bit_cast<std::array<unsigned, corners>>(high);
        std::size_t inserted            = 0;
        for (unsigned plane = near; plane <= far; ++plane) {
            for (unsigned row = bottom; row <= top; ++row) {
                for (unsigned column = left; column <= right; ++column) {
                    m_cells.at(offset({ column, row, plane })).push_back(face);
                    ++inserted;
                }
            }
        }
        return inserted;
    }
    std::vector<Cell> m_cells; ///< Lower-corner neighbourhoods.
    glm::vec3 m_origin { }; ///< Lower bound in metres.
    glm::vec3 m_scale { }; ///< Cell counts per metre.
};

/// @brief Compute the nearest point on a closed triangle.
/// @details Clamp projections outside the face to the closest boundary segment.
/// @param face Bone triangle.
/// @param point Query location.
/// @return Nearest point in bone coordinates.
glm::vec3 closest(const Facet& face, glm::vec3 point)
{
    float best = std::numeric_limits<float>::max();
    glm::vec3 result { };
    bool interior = true;
    for (std::size_t i = 0; i < corners; ++i) {
        const glm::vec3 start = face.points.at(i);
        const glm::vec3 edge  = face.points.at((i + 1) % corners) - start;
        const glm::vec3 delta = point - start;
        if (glm::dot(glm::cross(edge, delta), face.normal) < 0) {
            interior = false;
        }
        const float fraction      = std::clamp(glm::dot(delta, edge) / squared(edge), 0.F, 1.F);
        const glm::vec3 candidate = start + edge * fraction;
        const float distance      = squared(point - candidate);
        if (distance < best) {
            result = candidate;
            best   = distance;
        }
    }
    if (interior) {
        return point - face.normal * glm::dot(point - face.points.front(), face.normal);
    }
    return result;
}

/// @brief Store a binary partition of the reference surface.
/// @details Both children occupy adjacent slots. A zero child denotes a leaf.
struct Branch final {
    Bounds box; ///< Bounds of all descendants.
    std::size_t first; ///< First facet.
    std::size_t end; ///< Past the last facet.
    std::size_t child = 0; ///< First child index.
};

/// @brief Retain the nearest face found during a search.
/// @details Keep squared distances for comparison with branch bounds.
struct Nearest final {
    glm::vec3 point { }; ///< Candidate surface point.
    glm::vec3 normal { }; ///< Outward normal.
    float distance = std::numeric_limits<float>::max(); ///< Squared separation.
};

/// @brief Inspect one candidate face.
/// @details At a shared feature use the normal most aligned with the displacement.
/// @param result Best candidate so far.
/// @param face Triangle to inspect.
/// @param point Query in bone space.
void consider(Nearest& result, const Facet& face, glm::vec3 point)
{
    if (distanceBound(face.box, point) > result.distance) {
        return;
    }
    const glm::vec3 hit   = closest(face, point);
    const float distance  = squared(point - hit);
    const float alignment = std::abs(glm::dot(point - hit, face.normal));
    if ((distance < result.distance)
        || ((distance <= result.distance) && (alignment > std::abs(glm::dot(point - hit, result.normal))))) {
        result = { .point = hit, .normal = face.normal, .distance = distance };
    }
}

/// @brief Validate a mutable mesh before the first correction.
/// @details Reject invalid inputs before changing any shared position.
/// @param points Indexed points.
/// @param indices Triangle indices.
/// @param margin Desired gap in metres.
void validate(std::span<const glm::vec3> points, std::span<const std::size_t> indices, float margin)
{
    const auto invalid        = [](glm::vec3 point) { return !std::isfinite(squared(point)); };
    const auto beyond         = [&](std::size_t index) { return index >= points.size(); };
    const bool malformed      = (indices.size() % corners) != 0;
    const bool invalidPoints  = std::ranges::any_of(points, invalid);
    const bool invalidIndices = std::ranges::any_of(indices, beyond);
    if (!std::isfinite(margin) || (margin < 0) || malformed || invalidPoints || invalidIndices) {
        throw std::invalid_argument("Invalid muscle contact geometry");
    }
}
}

/// @brief Index bone facets by a median split along their longest extent.
/// @details Keep all geometry in the reference frame for reuse across poses.
struct BoneSurface::Index final {
private:
    std::vector<Facet> faces; ///< Reordered triangles.
    ContactGrid grid; ///< Conservative candidate lists.
    std::vector<Branch> tree; ///< Contiguous spatial hierarchy.

public:
    /// @brief Build the immutable hierarchy.
    /// @details Reject invalid winding normals before normalisation.
    /// @param bone Expanded triangles.
    explicit Index(const Mesh& bone)
    {
        if (!bone || bone->empty() || ((bone->size() % corners) != 0)) {
            throw std::invalid_argument("Incomplete bone surface");
        }
        faces.reserve(bone->size() / corners);
        for (std::size_t i = 0; i < bone->size(); i += corners) {
            const Triangle points { bone->at(i).position, bone->at(i + 1).position, bone->at(i + 2).position };
            const auto& [first, second, third] = points;
            const glm::vec3 normal             = glm::cross(second - first, third - first);
            if (!std::isfinite(squared(normal)) || (squared(normal) <= 0)) {
                throw std::invalid_argument("Invalid bone face");
            }
            faces.push_back({ .points = points, .normal = glm::normalize(normal), .box = limits(points) });
        }
        append(0, faces.size());
        for (std::size_t i = 0; i < tree.size(); ++i) {
            split(i);
        }
        grid.build(tree.front().box, faces);
        packed = pack();
    }

private:
    friend class BoneSurface;
    std::shared_ptr<const DistanceTree> packed; ///< Device representation of this index.

    /// @brief Pack the validated search tree for storage buffers.
    /// @details The balanced binary split bounds the stack by the bit width of the face count.
    /// @return Read-only bounds and triangle records.
    [[nodiscard]] std::shared_ptr<const DistanceTree> pack() const
    {
        auto result   = std::make_shared<DistanceTree>();
        result->depth = static_cast<std::size_t>(std::bit_width(faces.size())) + 1;
        for (const Branch& node : tree) {
            result->nodes.emplace_back(node.box.low, 0);
            result->nodes.emplace_back(node.box.high, 0);
            result->nodes.emplace_back(node.first, node.end, node.child, 0);
        }
        for (const Facet& face : faces) {
            for (const glm::vec3 point : face.points) {
                result->faces.emplace_back(point, 0);
            }
            result->faces.emplace_back(face.normal, 0);
        }
        return result;
    }

    /// @brief Exclude triangles within a known empty ball.
    /// @details A ball is convex. All three corners must be strictly inside the same ball.
    /// Shrink its radius for rounding error in single precision, including device distances.
    /// @param face Candidate triangle.
    /// @param probe Previously measured centre and signed distance.
    /// @return True for a triangle that cannot touch the surface.
    [[nodiscard]] static bool clear(const Triangle& face, const Probe& probe)
    {
        constexpr float guard = 128 * std::numeric_limits<float>::epsilon();
        const float radius    = std::abs(probe.gap) - (guard * (1 + glm::length(probe.input) + std::abs(probe.gap)));
        if (!probe.valid || (radius <= 0)) {
            return false;
        }
        return std::ranges::all_of(
            face, [&](glm::vec3 point) { return squared(point - probe.input) < radius * radius; });
    }

public:
    /// @brief Check an indexed face after any point corrections.
    /// @details Fall back to the full hierarchy outside a certified region.
    /// @param face Corrected triangle.
    /// @param index First material point.
    /// @param probes Reference samples in this bone frame.
    /// @return First crossing facet, or null.
    [[nodiscard]] const Facet* inspect(const Triangle& face, std::size_t index, std::span<const Probe> probes) const
    {
        if ((index < probes.size()) && clear(face, probes.subspan(index).front())) {
            return nullptr;
        }
        return crossing(face);
    }

private:
    /// @brief Record the bounds for one group.
    /// @details Keep offsets valid across vector reallocations.
    /// @param first First facet.
    /// @param end Exclusive end of range.
    void append(std::size_t first, std::size_t end)
    {
        Bounds box;
        for (std::size_t i = first; i < end; ++i) {
            box.low  = glm::min(box.low, faces.at(i).box.low);
            box.high = glm::max(box.high, faces.at(i).box.high);
        }
        tree.push_back({ .box = box, .first = first, .end = end });
    }

    /// @brief Split a large group along its longest axis.
    /// @details The median bounds the stack depth by the bit width of the facet count.
    /// @param index Parent offset.
    void split(std::size_t index)
    {
        const Branch branch        = tree.at(index);
        const std::size_t size     = branch.end - branch.first;
        constexpr std::size_t leaf = 6;
        if (size <= leaf) {
            return;
        }
        constexpr std::array axes { glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1) };
        const auto length        = [&](glm::vec3 axis) { return glm::dot(branch.box.high - branch.box.low, axis); };
        const glm::vec3 axis     = std::ranges::max(axes, { }, length);
        const auto centre        = [&](const Facet& face) { return glm::dot(face.box.low + face.box.high, axis); };
        const std::size_t middle = branch.first + (size / 2);
        std::span<Facet> range   = std::span(faces).subspan(branch.first, size);
        std::ranges::nth_element(range, range.begin() + static_cast<std::ptrdiff_t>(size / 2), { }, centre);
        tree.at(index).child = tree.size();
        append(branch.first, middle);
        append(middle, branch.end);
    }

public:
    /// @brief Test spatial candidates in hierarchy order.
    /// @details Preserve the original transverse intersection predicate.
    /// @param candidates Ordered facet indices.
    /// @param triangle Muscle triangle in bone coordinates.
    /// @param box Muscle bounds.
    /// @return First crossing or null.
    [[nodiscard]] const Facet* scan(
        const std::vector<std::size_t>& candidates, const Triangle& triangle, const Bounds& box) const
    {
        for (const std::size_t index : candidates) {
            const Facet& face = faces.at(index);
            if (overlap(box, face.box) && trianglesCross(triangle, face.points)) {
                return &face;
            }
        }
        return nullptr;
    }

    /// @brief Find a bone face pierced by the muscle triangle.
    /// @details A triangle with three exterior vertices can still cross an edge.
    /// @param triangle Muscle face.
    /// @return Borrowed bone face or null for no crossing.
    [[nodiscard]] const Facet* crossing(const Triangle& triangle) const
    {
        const Bounds box = limits(triangle);
        if (!overlap(box, tree.front().box)) {
            return nullptr;
        }
        const std::vector<std::size_t>* candidates = grid.candidates(box);
        if (candidates != nullptr) {
            return scan(*candidates, triangle, box);
        }
        return traverse(triangle, box);
    }

    /// @brief Search every branch that overlaps a large triangle.
    /// @details Visit the left subtree first to preserve the candidate order of the grid.
    /// @param triangle Muscle face.
    /// @param box Bounds of the face.
    /// @return First crossing bone face or null.
    [[nodiscard]] const Facet* traverse(const Triangle& triangle, const Bounds& box) const
    {
        std::array<std::size_t, static_cast<std::size_t>(std::numeric_limits<std::size_t>::digits)> stack { };
        std::size_t count = 1;
        while (count > 0) {
            const Branch& node = tree.at(stack.at(--count));
            if (!overlap(node.box, box)) {
                continue;
            }
            if (node.child != 0) {
                stack.at(count++) = node.child + 1;
                stack.at(count++) = node.child;
                continue;
            }
            for (std::size_t i = node.first; i < node.end; ++i) {
                const Facet& face = faces.at(i);
                if (overlap(box, face.box) && trianglesCross(triangle, face.points)) {
                    return &face;
                }
            }
        }
        return nullptr;
    }

    /// @brief Reject points outside the contact region.
    /// @details Include the requested distance in the bound.
    /// @param point Sample position.
    /// @param margin Contact distance.
    /// @return True if the point needs a detailed query.
    [[nodiscard]] bool near(glm::vec3 point, float margin) const
    {
        return distanceBound(tree.front().box, point) <= margin * margin;
    }

    /// @brief Search the closer child before the farther one.
    /// @details Prune a group when the query already has a closer candidate.
    /// @param point Sample position.
    /// @return Nearest surface point.
    [[nodiscard]] Nearest search(glm::vec3 point) const
    {
        Nearest result;
        std::array<std::size_t, static_cast<std::size_t>(std::numeric_limits<std::size_t>::digits)> stack { };
        std::size_t count = 1;
        while (count > 0) {
            const Branch& node = tree.at(stack.at(--count));
            if (distanceBound(node.box, point) > result.distance) {
                continue;
            }
            if (node.child != 0) {
                const bool left
                    = distanceBound(tree.at(node.child).box, point) < distanceBound(tree.at(node.child + 1).box, point);
                stack.at(count++) = node.child + static_cast<std::size_t>(left);
                stack.at(count++) = node.child + static_cast<std::size_t>(!left);
                continue;
            }
            for (std::size_t i = node.first; i < node.end; ++i) {
                consider(result, faces.at(i), point);
            }
        }
        return result;
    }

    /// @brief Group the cached samples for a correction pass.
    /// @details The caller owns both arrays. A read-only solve has no face records.
    struct History final {
        std::span<const Probe> probes; ///< Exact material samples.
        std::span<Certificate> cleared; ///< Mutable records in triangle order.
    };

    /// @brief Move a crossing triangle to the exterior half space.
    /// @details Change shared corners only on the interior side of the offset plane.
    /// @param points Muscle positions.
    /// @param face Shared corner indices.
    /// @param margin Required gap.
    /// @param probes Prior results for rejection of distant faces.
    /// @param record Optional certificate for this face on this bone.
    /// @return True if the triangle crossed a bone face.
    [[nodiscard]] bool correct(std::vector<glm::vec3>& points, const std::array<std::size_t, corners>& face,
        float margin, std::span<const Probe> probes, Certificate* record) const
    {
        const Triangle triangle { points.at(face.front()), points.at(face.at(1)), points.at(face.back()) };
        if ((record != nullptr) && (*record == triangle)) {
            return false;
        }
        const Facet* hit = inspect(triangle, face.front(), probes);
        if (hit == nullptr) {
            if (record != nullptr) {
                *record = triangle;
            }
            return false;
        }
        for (const std::size_t index : face) {
            glm::vec3& point = points.at(index);
            const float gap  = glm::dot(point - hit->points.front(), hit->normal);
            point += hit->normal * std::max(0.F, margin - gap);
        }
        return true;
    }

    /// @brief Recheck only incident faces after each contact sweep.
    /// @details Bound the iteration count for folded or trapped triangles.
    /// @param points Shared positions in bone space.
    /// @param indices Triangle corner indices.
    /// @param margin Minimum target gap in metres.
    /// @param dirty Active vertex mask. Contents change after each sweep.
    /// @param history Cached points and optional face records.
    void resolve(std::vector<glm::vec3>& points, std::span<const std::size_t> indices, float margin,
        std::vector<std::uint8_t>& dirty, History history) const
    {
        constexpr int passes = 8;
        std::vector<std::uint8_t> next(points.size());
        for (int pass = 0; pass < passes; ++pass) {
            bool changed = false;
            std::ranges::fill(next, 0);
            for (std::size_t i = 0; i < indices.size(); i += corners) {
                std::array<std::size_t, corners> face { };
                std::ranges::copy(indices.subspan(i, corners), face.begin());
                const auto moved    = [&](std::size_t index) { return dirty.at(index) != 0; };
                const bool affected = std::ranges::any_of(face, moved);
                Certificate* record = history.cleared.empty() ? nullptr : &history.cleared.subspan(i / corners).front();
                if (affected && correct(points, face, margin, history.probes, record)) {
                    changed               = true;
                    next.at(face.front()) = 1;
                    next.at(face.at(1))   = 1;
                    next.at(face.back())  = 1;
                }
            }
            if (!changed) {
                break;
            }
            next.swap(dirty);
        }
    }
};

BoneSurface::BoneSurface(const Mesh& bone)
    : m_index(std::make_shared<Index>(bone))
{
}

BoneContact BoneSurface::sample(glm::vec3 point) const
{
    if (!std::isfinite(squared(point))) {
        throw std::invalid_argument("Invalid muscle sample");
    }
    const Nearest result  = m_index->search(point);
    const glm::vec3 delta = point - result.point;
    const float gap       = std::copysign(std::sqrt(result.distance), glm::dot(delta, result.normal));
    constexpr float small = 1.e-7F;
    return { .point = result.point, .normal = std::abs(gap) > small ? delta / gap : result.normal, .gap = gap };
}

bool BoneSurface::distant(std::size_t index, glm::vec3 point, float margin) const
{
    if (index >= m_probes.size()) {
        return false;
    }
    const Probe& probe = m_probes.at(index);
    // Refresh the bound well before a point can reach the surface. This also keeps
    // the previous empty ball useful for the triangles that share the point.
    constexpr float fraction = .5F;
    constexpr float guard    = 128 * std::numeric_limits<float>::epsilon();
    const float limit        = (probe.gap * fraction) - margin - (guard * (1 + glm::length(probe.input)));
    return probe.valid && (limit > 0) && (squared(point - probe.input) < limit * limit);
}

std::size_t BoneSurface::prepare(std::span<const glm::vec3> points, PoseDevice* device)
{
    validate(points, { }, 0);
    m_probes.resize(points.size());
    std::vector<glm::vec3> queries;
    std::vector<std::size_t> slots;
    constexpr float neighbourhood = .002F;
    for (std::size_t i = 0; i < points.size(); ++i) {
        const Probe& probe    = m_probes.at(i);
        const glm::vec3 point = points.subspan(i).front();
        if ((probe.valid && (probe.input == point)) || !m_index->near(point, neighbourhood)
            || distant(i, point, neighbourhood)) {
            continue;
        }
        queries.push_back(point);
        slots.push_back(i);
    }
    const std::vector<glm::vec4> results = distances(queries, device);
    for (std::size_t i = 0; i < slots.size(); ++i) {
        const glm::vec4 hit = results.at(i);
        if (!std::isfinite(glm::dot(hit, hit))) {
            throw std::runtime_error("Invalid bone query result");
        }
        m_probes.at(slots.at(i)) = {
            .input = queries.at(i), .hit = glm::vec3(hit), .gap = glm::dot(hit, glm::vec4(0, 0, 0, 1)), .valid = true
        };
    }
    return slots.size();
}

std::vector<glm::vec4> BoneSurface::distances(std::span<const glm::vec3> queries, PoseDevice* device) const
{
    constexpr std::size_t dispatch = 128;
    constexpr std::size_t capacity = 24;
    if ((device != nullptr) && (queries.size() >= dispatch) && (m_index->packed->depth <= capacity)) {
        return device->distances(m_index->packed, queries);
    }
    std::vector<glm::vec4> results;
    results.reserve(queries.size());
    for (const glm::vec3 point : queries) {
        const BoneContact hit = sample(point);
        results.emplace_back(hit.point, hit.gap);
    }
    return results;
}

BoneContact BoneSurface::cached(std::size_t index, glm::vec3 point) const
{
    if (index < m_probes.size()) {
        const Probe& probe      = m_probes.at(index);
        constexpr float epsilon = 1.e-7F;
        if (probe.valid && (probe.input == point) && (std::abs(probe.gap) > epsilon)) {
            const glm::vec3 hit(probe.hit);
            return { .point = hit, .normal = (point - hit) / probe.gap, .gap = probe.gap };
        }
    }
    return sample(point);
}

bool BoneSurface::crosses(const std::vector<glm::vec3>& points, std::span<const std::size_t> indices) const
{
    validate(points, indices, 0);
    for (std::size_t i = 0; i < indices.size(); i += corners) {
        std::array<std::size_t, corners> face { };
        std::ranges::copy(indices.subspan(i, corners), face.begin());
        const Triangle triangle { points.at(face.front()), points.at(face.at(1)), points.at(face.back()) };
        if (((i / corners) < m_clear.size()) && (m_clear.at(i / corners) == triangle)) {
            continue;
        }
        if (m_index->inspect(triangle, face.front(), m_probes) != nullptr) {
            return true;
        }
    }
    return false;
}

std::vector<std::uint8_t> BoneSurface::project(std::vector<glm::vec3>& points, std::span<const std::size_t> indices,
    float margin, std::span<const std::uint8_t> active) const
{
    validate(points, indices, margin);
    if (!active.empty() && (active.size() != points.size())) {
        throw std::invalid_argument("Invalid contact mask");
    }
    std::vector<std::uint8_t> dirty(points.size(), 1);
    std::ranges::copy(active, dirty.begin());
    for (std::size_t i = 0; i < points.size(); ++i) {
        glm::vec3& point = points.at(i);
        if ((dirty.at(i) == 0) || !m_index->near(point, margin) || distant(i, point, margin)) {
            continue;
        }
        const BoneContact hit = cached(i, point);
        if (hit.gap < margin) {
            point = hit.point + margin * hit.normal;
        }
    }
    return dirty;
}

void BoneSurface::separate(std::vector<glm::vec3>& points, std::span<const std::size_t> indices, float margin,
    std::span<const std::uint8_t> active) const
{
    std::vector<std::uint8_t> dirty = project(points, indices, margin, active);
    m_index->resolve(points, indices, margin, dirty, { .probes = m_probes, .cleared = { } });
}

void BoneSurface::track(std::vector<glm::vec3>& points, std::span<const std::size_t> indices, float margin,
    std::span<const std::uint8_t> active)
{
    std::vector<std::uint8_t> dirty = project(points, indices, margin, active);
    m_clear.resize(indices.size() / corners);
    m_index->resolve(points, indices, margin, dirty, { .probes = m_probes, .cleared = m_clear });
}
}
