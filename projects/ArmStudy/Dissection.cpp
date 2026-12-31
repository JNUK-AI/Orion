#include "Anatomy.h"
#include "Forearm.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <numbers>
#include <orion/Muscle.h>
#include <orion/Project.h>
#include <orion/Tissue.h>
#include <orion/World.h>
#include <stdexcept>
#include <vector>

namespace ArmStudy {
namespace {
constexpr std::size_t steps = 40; ///< Segments along each muscle.
constexpr std::size_t sides = 20; ///< Samples around a muscle.
constexpr float halfTurn    = std::numbers::pi_v<float>; ///< Half turn in radians.
/// @brief Define the transverse dimensions of a muscle.
/// @details The peak is a fraction of the path from origin to insertion.
struct Profile final {
    float width; ///< Radius at rest in metres.
    float peak; ///< Relative location of the muscle belly.
    float depth; ///< Second radius divided by the first radius.
    Point colour; ///< Fibre colour.
};

/// Fitted profiles in attachment order.
constexpr std::array profiles { Profile { .width = .023F, .peak = .42F, .depth = .92F, .colour = { .91F, .28F, .21F } },
    Profile { .width = .022F, .peak = .48F, .depth = .92F, .colour = { .81F, .21F, .17F } },
    Profile { .width = .012F, .peak = .38F, .depth = .78F, .colour = { .73F, .14F, .13F } },
    Profile { .width = .014F, .peak = .48F, .depth = .86F, .colour = { .99F, .40F, .24F } },
    Profile { .width = .009F, .peak = .45F, .depth = .83F, .colour = { .89F, .24F, .21F } },
    Profile { .width = .007F, .peak = .52F, .depth = .65F, .colour = { .94F, .34F, .28F } },
    Profile { .width = .010F, .peak = .54F, .depth = .84F, .colour = { .69F, .16F, .17F } },
    Profile { .width = .011F, .peak = .36F, .depth = .80F, .colour = { .80F, .23F, .18F } },
    Profile { .width = .011F, .peak = .38F, .depth = .76F, .colour = { .97F, .36F, .23F } },
    Profile { .width = .012F, .peak = .36F, .depth = .74F, .colour = { .77F, .19F, .15F } },
    Profile { .width = .010F, .peak = .39F, .depth = .81F, .colour = { .95F, .28F, .19F } } };

/// @brief Locate one station along a routed path.
/// @details Use cumulative arc length so that guide sites can move with their bones.
/// @param path Sampled muscle.
/// @param fraction Normalised length from origin to insertion.
/// @return Point in model metres.
Point station(const orion::MusclePose& path, float fraction)
{
    if (fraction <= 0) {
        return path.points.front();
    }
    float distance = fraction * path.length;
    for (std::size_t i = 1; i < path.points.size(); ++i) {
        const Point start = path.points.at(i - 1);
        const Point end   = path.points.at(i);
        const float span  = glm::distance(start, end);
        if (distance < span) {
            return glm::mix(start, end, distance / span);
        }
        distance -= span;
    }
    return path.points.back();
}

/// @brief Measure the fraction of the full muscle radius.
/// @details Taper each profile from the belly to both tendons.
/// @param profile Unloaded proportions.
/// @param fraction Relative station from origin to insertion.
/// @return Fraction in the closed unit interval.
float taper(const Profile& profile, float fraction)
{
    constexpr float power = 2.12F;
    const float side      = fraction < profile.peak ? fraction / profile.peak : (1 - fraction) / (1 - profile.peak);
    return std::pow(std::sin(side * halfTurn / 2), power);
}

/// @brief Form a tapered muscle with a tendon at each end.
/// @details The change in path length drives both transverse axes.
/// @param path Attachment points.
/// @param profile Tissue dimensions.
/// @param fraction Fractional path coordinate.
/// @param previous Orientation of the preceding section.
/// @return Current cross section.
orion::MuscleSection section(const orion::MusclePose& path, const Profile& profile, float fraction, Point previous)
{
    constexpr float delta      = .045F;
    constexpr float hingeLimit = .001F;
    constexpr float limit      = .67F;
    constexpr float tendon     = .105F;
    const Point tangent        = glm::normalize(station(path, fraction + delta) - station(path, fraction - delta));
    Point across               = glm::cross(tangent, previous);
    if (glm::length(across) < hingeLimit) {
        across = glm::cross(tangent, std::abs(glm::dot(tangent, vertical)) < limit ? vertical : longitudinal);
    }
    const Point other = glm::normalize(across);
    const float size  = profile.width * path.radialScale * glm::mix(tendon, 1.F, taper(profile, fraction));
    return { .centre = station(path, fraction),
        .first       = size * glm::cross(other, tangent),
        .second      = size * profile.depth * other };
}

/// @brief Select the surface properties of a section.
/// @details A negative stress selects anatomical colours. The overlay uses a fixed pressure scale.
/// @param profile Unloaded shape and fibre colour.
/// @param index Section on the path.
/// @param stress Pressure in pascals or a negative value for anatomical colours.
/// @return Base colour for this ring.
Point shade(const Profile& profile, std::size_t index, float stress)
{
    constexpr Point tendon(.99F, .88F, .72F);
    constexpr float start = .15F;
    constexpr float end   = .67F;
    if (stress < 0) {
        const float shape = taper(profile, static_cast<float>(index) / steps);
        return glm::mix(tendon, profile.colour, glm::smoothstep(start, end, shape));
    }
    return pressureColour(stress);
}

/// @brief Sample the surface of one section.
/// @details Shade longitudinal fascicles along the direction of the fibres.
/// @param ellipse Solved section.
/// @param colour Fibre or pressure colour.
/// @param index Circumferential sample.
/// @return Triangle corner.
orion::Vertex corner(const orion::MuscleSection& ellipse, Point colour, std::size_t index)
{
    constexpr float dark  = .82F;
    constexpr float light = .98F;
    const float angle     = 2 * halfTurn * static_cast<float>(index) / sides;
    const Point first     = ellipse.first * std::cos(angle);
    const Point second    = ellipse.second * std::sin(angle);
    const Point gradient
        = first / glm::dot(ellipse.first, ellipse.first) + second / glm::dot(ellipse.second, ellipse.second);
    return { .position = ellipse.centre + first + second,
        .normal        = glm::normalize(gradient),
        .tint          = colour * ((index % 2) == 0 ? light : dark) };
}

/// @brief Sweep one muscle between its attachment sites.
/// @details Close each end at the exact bone-local attachment.
/// @param target Expanded triangles.
/// @param state Accepted pose.
/// @param index Muscle in path order.
/// @param pressure Select the pressure display.
void sweep(Corners& target, const orion::TissueSolution& state, std::size_t index, bool pressure)
{
    const std::vector<orion::MuscleSection>& rings = state.bodies.at(index).sections;
    const auto colour
        = [&](std::size_t i) { return shade(profiles.at(index), i, pressure ? state.pressure.at(index).at(i) : -1.F); };
    for (std::size_t i = 1; i <= steps; ++i) {
        const orion::MuscleSection& last = rings.at(i - 1);
        const orion::MuscleSection& next = rings.at(i);
        const Point from                 = colour(i - 1);
        const Point destination          = colour(i);
        for (std::size_t j = 0; j < sides; ++j) {
            const std::size_t neighbour = (j + 1) % sides;
            const orion::Vertex start   = corner(last, from, j);
            const orion::Vertex left    = corner(last, from, neighbour);
            const orion::Vertex right   = corner(next, destination, neighbour);
            const orion::Vertex end     = corner(next, destination, j);
            target.insert(target.end(), { start, left, right, start, right, end });
            if (i == 1) {
                orion::Vertex pole = start;
                pole.position      = last.centre;
                target.insert(target.end(), { pole, left, start });
            }
            if (i == steps) {
                orion::Vertex pole = end;
                pole.position      = next.centre;
                target.insert(target.end(), { pole, end, right });
            }
        }
    }
}
}

Point pressureColour(float pressure)
{
    constexpr Point low(.21F, .32F, .74F);
    constexpr Point middle(1.F, .22F, .19F);
    constexpr Point high(1.F, .94F, .28F);
    constexpr float warm = .3F * tissueModulus;
    return glm::mix(glm::mix(low, middle, glm::smoothstep(0.F, warm, pressure)), high,
        glm::smoothstep(warm, tissueModulus, pressure));
}

orion::TissueSolution settleMuscles(const Tissues& tissues)
{
    std::array<orion::Tissue, muscleCount> bodies;
    for (std::size_t i = 0; i < tissues.size(); ++i) {
        orion::Tissue& body = bodies.at(i);
        body.modulus        = tissueModulus;
        body.sections.reserve(steps + 1);
        Point previous = hinge;
        for (std::size_t j = 0; j <= steps; ++j) {
            const float stationRatio = static_cast<float>(j) / steps;
            body.sections.push_back(section(tissues.at(i), profiles.at(i), stationRatio, previous));
            previous = glm::normalize(body.sections.back().first);
        }
        body.sections.back().centre = tissues.at(i).points.back();
    }
    return orion::settleTissues(bodies);
}

orion::MuscleEnvelope muscleEnvelope(const orion::TissueSolution& state)
{
    constexpr float reach = .030F;
    std::vector<orion::MuscleSection> ellipses;
    ellipses.reserve(muscleCount * (steps + 1));
    for (const orion::Tissue& body : state.bodies) {
        ellipses.insert(ellipses.end(), body.sections.begin(), body.sections.end());
    }
    return { ellipses, reach };
}

orion::MuscleEnvelope muscleEnvelope(const Tissues& tissues)
{
    return muscleEnvelope(settleMuscles(tissues));
}

Bones boneMeshes()
{
    const std::filesystem::path directory = std::filesystem::read_symlink("/proc/self/exe").parent_path() / "ArmStudy";
    constexpr std::array files { "Humerus.obj", "Ulna.obj", "Radius.obj", "Hand.obj" };
    constexpr std::array colours { Point(.97F, .87F, .70F), Point(1, .67F, .24F), Point(.23F, .88F, .82F),
        Point(.96F, .88F, .73F) };
    Bones bones;
    for (std::size_t i = 0; i < boneCount; ++i) {
        std::ifstream input(directory / files.at(i));
        if (!input) {
            throw std::runtime_error("Missing Arm Study atlas file: " + (directory / files.at(i)).string());
        }
        auto mesh = std::make_shared<Corners>(*orion::readObj(input));
        for (orion::Vertex& point : *mesh) {
            point.tint = colours.at(i);
        }
        bones.at(i) = mesh;
    }
    return bones;
}

orion::Mesh muscleMesh(const orion::TissueSolution& state, bool pressure)
{
    auto result                          = std::make_shared<Corners>();
    constexpr std::size_t cornersPerQuad = 6;
    result->reserve(muscleCount * (steps + 1) * sides * cornersPerQuad);
    for (std::size_t i = 0; i < muscleCount; ++i) {
        sweep(*result, state, i, pressure);
    }
    return result;
}

orion::Mesh muscleMesh(const Tissues& tissues)
{
    return muscleMesh(settleMuscles(tissues), false);
}
}
