#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <limits>
#include <orion/Tissue.h>
#include <orion/World.h>
#include <span>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
constexpr std::size_t corners = 3; ///< Number of material points on a triangle.

/// @brief Check the physical values before allocation.
/// @details Permit dry contact with zero friction.
/// @param material Elastic properties of the layer.
void checkMaterial(SkinMaterial material)
{
    for (const float value : { material.thickness, material.compression, material.shear }) {
        if (!std::isfinite(value) || (value <= 0)) {
            throw std::invalid_argument("Invalid skin layer stiffness or thickness");
        }
    }
    if (!std::isfinite(material.friction) || (material.friction < 0)) {
        throw std::invalid_argument("Invalid skin friction coefficient");
    }
}

/// @brief Check the grid and the mesh for one step.
/// @details The frame must give a rigid change of basis. The mesh must keep the same corner count.
/// @param plane Posed grid.
/// @param skin Surface with both sides of the interface.
/// @param previous Surface on the previous step or a null pointer.
void checkStep(const SkinPlane& plane, const Mesh& skin, const Mesh& previous)
{
    constexpr float tolerance = .00001F;
    if (!std::isfinite(glm::length(plane.centre)) || !(std::abs(glm::length(plane.along) - 1) < tolerance)
        || !(std::abs(glm::length(plane.lateral) - 1) < tolerance)
        || !(std::abs(glm::dot(plane.along, plane.lateral)) < tolerance)) {
        throw std::invalid_argument("Invalid skin plane");
    }
    if (!skin || skin->empty() || (skin->size() % corners != 0)
        || ((previous != nullptr) && (skin->size() != previous->size()))) {
        throw std::invalid_argument("Invalid skin topology");
    }
}

/// @brief Express one point in the grid frame.
/// @details Use double precision for the face tests at small separations.
/// @param point Material point in model coordinates.
/// @param plane Frame on the same step.
/// @return Two tangential distances and a signed normal distance in metres.
glm::dvec3 project(glm::vec3 point, const SkinPlane& plane)
{
    const glm::dvec3 offset = glm::dvec3(point) - glm::dvec3(plane.centre);
    if (!std::isfinite(glm::dot(offset, offset))) {
        throw std::invalid_argument("Invalid skin point");
    }
    const glm::dvec3 column(plane.along);
    const glm::dvec3 row(plane.lateral);
    return { glm::dot(offset, column), glm::dot(offset, row), glm::dot(offset, glm::cross(column, row)) };
}

/// @brief Describe one corner of a projected triangle.
/// @details Travel refers to the same material point in consecutive frames.
struct Corner final {
    glm::dvec2 point; ///< Position in the tangent plane in metres.
    double height; ///< Signed distance to the plane in metres.
    std::size_t start; ///< First mesh corner of this face.
    glm::dvec2 travel; ///< In-plane movement in metres.
};

/// @brief Keep the triangle winding in grid coordinates.
/// @details The sign of the projected area determines which side a face can support.
using Face = std::array<Corner, corners>;

/// @brief Pick the closest facing surface on one side.
/// @details An infinite distance indicates a missing partner.
struct Hit final {
    double gap        = std::numeric_limits<double>::infinity(); ///< Distance to the plane in metres.
    std::size_t start = 0; ///< First mesh corner of the nearest face.
    glm::dvec2 travel { 0 }; ///< Motion of the material at this hit in metres.
};

/// @brief Pair two outward surfaces at one grid site.
/// @details Both measurements use the same normal line.
struct Pair final {
    Hit positive; ///< Surface on the positive side.
    Hit negative; ///< Surface on the negative side.
};

/// @brief Calculate a signed area.
/// @details Parallel directions give zero.
/// @param first First edge in metres.
/// @param second Second edge in metres.
/// @return Twice the triangle area in square metres with winding sign.
double wedge(glm::dvec2 first, glm::dvec2 second)
{
    return (glm::dot(first, glm::dvec2(1, 0)) * glm::dot(second, glm::dvec2(0, 1)))
        - (glm::dot(first, glm::dvec2(0, 1)) * glm::dot(second, glm::dvec2(1, 0)));
}

/// @brief Test one projected triangle at a grid point.
/// @details Use barycentric weights for both distance and motion. Reject back faces and duplicate hits.
/// @param pair Nearest entries at this site.
/// @param face Current triangle and material travel.
/// @param point Site in the tangent plane in metres.
/// @param area Signed double area in square metres.
void sample(Pair& pair, const Face& face, glm::dvec2 point, double area)
{
    const auto& [first, second, third] = face;
    const double left                  = wedge(point - first.point, third.point - first.point) / area;
    const double right                 = wedge(second.point - first.point, point - first.point) / area;
    const double baseWeight            = 1 - left - right;
    if ((left < 0) || (right < 0) || (baseWeight < 0)) {
        return;
    }
    const double height = (baseWeight * first.height) + (left * second.height) + (right * third.height);
    const bool positive = area < 0;
    const Hit& hit      = positive ? pair.positive : pair.negative;
    const double gap    = positive ? height : -height;
    if ((gap >= 0) && (gap < hit.gap)) {
        const Hit next { .gap = gap,
            .start            = first.start,
            .travel           = (baseWeight * first.travel) + (left * second.travel) + (right * third.travel) };
        if (positive) {
            pair.positive = next;
        } else {
            pair.negative = next;
        }
    }
}

/// @brief Cover the projected bounds of a face with grid sites.
/// @details Skip triangles parallel to the rays and those outside the elastic layer.
/// @param pairs Two nearest entries per site.
/// @param face Projected face and motion.
/// @param pitch Grid spacing in metres.
/// @param side Number of cells per axis.
/// @param thickness Maximum gap for contact in metres.
void rasterise(std::vector<Pair>& pairs, const Face& face, double pitch, std::size_t side, double thickness)
{
    const auto& [first, second, third] = face;
    const double area                  = wedge(second.point - first.point, third.point - first.point);
    if ((std::abs(area) <= 0) || (std::min({ first.height, second.height, third.height }) > thickness)
        || (std::max({ first.height, second.height, third.height }) < -thickness)) {
        return;
    }
    constexpr double half = .5;
    const double centre   = half * static_cast<double>(side - 1);
    const glm::dvec2 low  = glm::min(first.point, glm::min(second.point, third.point)) / pitch + centre;
    const glm::dvec2 high = glm::max(first.point, glm::max(second.point, third.point)) / pitch + centre;
    const auto start      = [side](double value) {
        return static_cast<std::size_t>(std::clamp(std::ceil(value), 0., static_cast<double>(side)));
    };
    const auto stop = [side](double value) {
        return static_cast<std::size_t>(std::clamp(std::floor(value) + 1, 0., static_cast<double>(side)));
    };
    const std::size_t rows    = stop(glm::dot(high, glm::dvec2(0, 1)));
    const std::size_t columns = stop(glm::dot(high, glm::dvec2(1, 0)));
    for (std::size_t row = start(glm::dot(low, glm::dvec2(0, 1))); row < rows; ++row) {
        for (std::size_t column = start(glm::dot(low, glm::dvec2(1, 0))); column < columns; ++column) {
            const glm::dvec2 point = (glm::dvec2(column, row) - centre) * pitch;
            sample(pairs.at((row * side) + column), face, point, area);
        }
    }
}

/// @brief Narrow a result to the public stress or force type.
/// @details Reject unrepresentable output before the step changes the saved state.
/// @param value Physical result in SI units.
/// @return Finite single precision result.
float finiteValue(double value)
{
    if (!(std::abs(value) <= std::numeric_limits<float>::max())) {
        throw std::overflow_error("Skin contact out of range");
    }
    return static_cast<float>(value);
}

/// @brief Convert a resultant to model precision.
/// @details Report overflow before a new step replaces the old state.
/// @param value Force or moment in SI units.
/// @return Three finite components.
glm::vec3 resultant(glm::dvec3 value)
{
    return { finiteValue(glm::dot(value, glm::dvec3(1, 0, 0))), finiteValue(glm::dot(value, glm::dvec3(0, 1, 0))),
        finiteValue(glm::dot(value, glm::dvec3(0, 0, 1))) };
}

/// @brief Measure a face direction from its corners.
/// @details Use the area vector to avoid division by small lengths.
/// @param skin Posed triangles.
/// @param i First triangle corner.
/// @return Oriented area vector in square metres.
glm::dvec3 areaVector(const Mesh& skin, std::size_t i)
{
    const glm::dvec3 first(skin->at(i).position);
    const glm::dvec3 second(skin->at(i + 1).position);
    const glm::dvec3 third(skin->at(i + 2).position);
    return glm::cross(second - first, third - first);
}

/// @brief Distinguish opposing patches from the bend of one sheet.
/// @details The expanded mesh repeats the same position at each shared corner.
/// @param skin Posed triangles.
/// @param pair Two face hits.
/// @return True for opposing faces without a shared corner.
bool opposed(const Mesh& skin, const Pair& pair)
{
    const std::size_t first  = pair.positive.start;
    const std::size_t second = pair.negative.start;
    for (std::size_t i = 0; i < corners; ++i) {
        for (std::size_t j = 0; j < corners; ++j) {
            if (skin->at(first + i).position == skin->at(second + j).position) {
                return false;
            }
        }
    }
    return glm::dot(areaVector(skin, first), areaVector(skin, second)) < 0;
}

/// @brief Apply the elastic law and Coulomb bound.
/// @details Use relative material travel only across continuous contact. A fresh pair starts with zero shear.
/// @param skin Current posed mesh.
/// @param pair Closest opposed surfaces.
/// @param old Stress at the same grid site on the previous step.
/// @param material Layer properties.
/// @return Reaction on the positive sheet in pascals.
SkinStress resolve(const Mesh& skin, const Pair& pair, const SkinStress& old, SkinMaterial material)
{
    const double compression = material.thickness - (pair.positive.gap + pair.negative.gap);
    if ((compression <= 0) || !opposed(skin, pair)) {
        return { };
    }
    SkinStress result;
    result.pressure = finiteValue(compression * material.compression);
    if (old.pressure > 0) {
        const glm::dvec2 travel = pair.positive.travel - pair.negative.travel;
        // Conversion to float can round a saturated vector just outside the friction circle.
        // Without movement or unloading there is no new slip.
        if ((travel == glm::dvec2(0)) && (result.pressure >= old.pressure)) {
            result.traction = old.traction;
            return result;
        }
        glm::dvec2 trial       = glm::dvec2(old.traction) - (static_cast<double>(material.shear) * travel);
        const double limit     = static_cast<double>(result.pressure) * material.friction;
        const double magnitude = glm::length(trial);
        if (magnitude > limit) {
            trial *= limit / magnitude;
            result.sliding = true;
        }
        result.traction
            = { finiteValue(glm::dot(trial, glm::dvec2(1, 0))), finiteValue(glm::dot(trial, glm::dvec2(0, 1))) };
    }
    return result;
}

/// @brief Integrate the applied load over the grid.
/// @details Count each facing pair once. The other side receives the opposite force.
/// @param cells Solved contact stresses.
/// @param plane Current grid in model space.
/// @param pitch Distance between grid points in metres.
/// @return Contact areas and resultant forces.
SkinReaction integrate(std::span<const SkinStress> cells, const SkinPlane& plane, double pitch)
{
    SkinReaction result;
    glm::dvec3 sum(0);
    std::size_t loaded  = 0;
    std::size_t sliding = 0;
    for (const SkinStress& cell : cells) {
        if (cell.pressure > 0) {
            ++loaded;
            if (cell.sliding) {
                ++sliding;
            }
            sum += glm::dvec3(cell.traction, cell.pressure);
            result.peak = std::max(result.peak, cell.pressure);
        }
    }
    const double area = pitch * pitch;
    sum *= area;
    const glm::dvec3 column(plane.along);
    const glm::dvec3 row(plane.lateral);
    const glm::dvec3 force = (glm::dot(sum, glm::dvec3(1, 0, 0)) * column) + (glm::dot(sum, glm::dvec3(0, 1, 0)) * row)
        + (glm::dot(sum, glm::dvec3(0, 0, 1)) * glm::cross(column, row));
    result.force = resultant(force);
    result.shear = { finiteValue(glm::dot(sum, glm::dvec3(1, 0, 0))), finiteValue(glm::dot(sum, glm::dvec3(0, 1, 0))) };

    result.area        = finiteValue(area * static_cast<double>(loaded));
    result.slidingArea = finiteValue(area * static_cast<double>(sliding));
    return result;
}
}

SkinContact::SkinContact(SkinMaterial material, std::size_t side, float pitch)
    : m_material(material)
    , m_side(side)
    , m_pitch(pitch)
{
    checkMaterial(material);
    if (!std::isfinite(pitch) || (pitch <= 0) || (side == 0) || (side > m_cells.max_size() / side)) {
        throw std::invalid_argument("Invalid skin grid");
    }
    m_cells.resize(side * side);
}

void SkinContact::step(const Mesh& skin, const SkinPlane& plane)
{
    checkStep(plane, skin, m_previous);
    std::vector<Pair> pairs(m_cells.size());
    for (std::size_t i = 0; i < skin->size(); i += corners) {
        Face face { };
        for (std::size_t j = 0; j < corners; ++j) {
            const glm::dvec3 point = project(skin->at(i + j).position, plane);
            const glm::dvec3 old   = m_previous ? project(m_previous->at(i + j).position, m_frame) : point;
            face.at(j)             = { .point = glm::dvec2(point),
                .height           = glm::dot(point, glm::dvec3(0, 0, 1)),
                .start            = i,
                .travel           = glm::dvec2(point - old) };
        }
        rasterise(pairs, face, m_pitch, m_side, m_material.thickness);
    }
    std::vector<SkinStress> next(m_cells.size());
    for (std::size_t i = 0; i < next.size(); ++i) {
        next.at(i) = resolve(skin, pairs.at(i), m_cells.at(i), m_material);
    }
    m_reaction = integrate(next, plane, m_pitch);
    m_cells.swap(next);
    m_previous = skin;
    m_frame    = plane;
}

void SkinContact::hold()
{
    for (SkinStress& cell : m_cells) {
        cell.sliding = false;
    }
    m_reaction.slidingArea = 0;
}

std::span<const SkinStress> SkinContact::cells() const
{
    return m_cells;
}

glm::vec3 SkinContact::frictionMoment(glm::vec3 pivot) const
{
    const glm::dvec3 arm = glm::dvec3(m_frame.centre) - glm::dvec3(pivot);
    if (!std::isfinite(glm::dot(arm, arm))) {
        throw std::invalid_argument("Invalid skin torque pivot");
    }
    constexpr double half = .5;
    const double centre   = half * static_cast<double>(m_side - 1);
    const glm::dvec3 along(m_frame.along);
    const glm::dvec3 lateral(m_frame.lateral);
    glm::dvec3 moment(0);
    for (std::size_t i = 0; i < m_cells.size(); ++i) {
        const SkinStress& cell = m_cells.at(i);
        if (cell.pressure > 0) {
            const std::size_t row  = i / m_side;
            const double distance  = (static_cast<double>(i % m_side) - centre) * m_pitch;
            const double offset    = (static_cast<double>(row) - centre) * m_pitch;
            const glm::dvec3 lever = arm + (distance * along) + (offset * lateral);
            const glm::dvec2 stress(cell.traction);
            const glm::dvec3 traction
                = (glm::dot(stress, glm::dvec2(1, 0)) * along) + (glm::dot(stress, glm::dvec2(0, 1)) * lateral);
            moment += glm::cross(lever, traction);
        }
    }
    return resultant(moment * static_cast<double>(m_pitch) * static_cast<double>(m_pitch));
}

SkinReaction SkinContact::reaction() const
{
    return m_reaction;
}
}
