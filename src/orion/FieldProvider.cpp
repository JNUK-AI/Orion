#include "orion/PhysicalProfile.h"
#include "orion/Spatial.h"
#include <cmath>
#include <cstdint>
#include <format>
#include <glm/common.hpp>
#include <glm/ext/vector_double3.hpp>
#include <glm/vector_relational.hpp>
#include <memory>
#include <orion/FieldProvider.h>
#include <orion/Schedule.h>
#include <orion/Simulation.h>
#include <stdexcept>
#include <vector>

namespace orion {
namespace {
/// @brief Check a pressure and its provenance.
/// @details Invalid data cannot become a coverage fallback.
/// @param reading Candidate in pascals.
void checkReading(const PressureReading& reading)
{
    if (!std::isfinite(reading.pressure.value) || (reading.pressure.value < 0) || reading.source.empty()
        || reading.uncertainty.empty()) {
        throw std::invalid_argument("Invalid pressure reading");
    }
}

/// @brief Check all coordinates.
/// @details Reject nonfinite positions before fallback selection.
/// @param point Cartesian metres.
/// @return True for finite coordinates.
bool finitePoint(glm::dvec3 point)
{
    return !glm::any(glm::isnan(point)) && !glm::any(glm::isinf(point));
}

/// @brief Test the exclusive upper time limit.
/// @details Missing end means unbounded coverage.
/// @param window Provider interval.
/// @param second Whole second containing the instant.
/// @return True before the upper limit.
bool beforeEnd(const FieldWindow& window, std::uint64_t second)
{
    return !window.end || (second < *window.end);
}

/// @brief Check for ambiguous coverage.
/// @details Touching faces and adjacent intervals are separate.
/// @param first One cell.
/// @param second Another cell.
/// @return True for a shared point and instant.
bool intersects(const PressureCell& first, const PressureCell& second)
{
    return beforeEnd(first.window, second.window.start) && beforeEnd(second.window, first.window.start)
        && glm::all(glm::lessThan(first.lower, second.upper)) && glm::all(glm::lessThan(second.lower, first.upper));
}

/// @brief Check all cells in one immutable state.
/// @details Reject an ambiguous provider before the registry changes.
/// @param cells Candidate cells.
void checkCells(const std::vector<PressureCell>& cells)
{
    for (const PressureCell& cell : cells) {
        checkReading(cell.reading);
        if (!finitePoint(cell.lower) || !finitePoint(cell.upper) || !glm::all(glm::lessThan(cell.lower, cell.upper))
            || !beforeEnd(cell.window, cell.window.start)) {
            throw std::invalid_argument("Invalid field coverage");
        }
        for (const PressureCell& prior : cells) {
            if (&prior == &cell) {
                break;
            }
            if (intersects(cell, prior)) {
                throw std::invalid_argument("Overlapping field coverage");
            }
        }
    }
}

/// @brief Check mandatory inputs.
/// @details Do not infer a frame or time.
/// @param point Supplied position.
/// @param instant Exact scenario time.
/// @param frame Bound frame.
/// @return True for a well formed request in this frame.
bool supported(const SpatialPoint& point, ScenarioTime instant, const std::string& frame)
{
    return (point.frame == frame) && finitePoint(point.value) && (instant.denominator != 0);
}
}

EnvironmentField::EnvironmentField(const PressureField& field)
    : settings(field)
{
    if (field.provider.empty() || field.configuration.empty() || field.frame.empty() || field.states.empty()) {
        throw std::invalid_argument("Missing field binding");
    }
    if (field.fallback) {
        checkReading(*field.fallback);
    }
    for (const auto& [key, cells] : field.states) {
        if (key.empty()) {
            throw std::invalid_argument("Missing snapshot key");
        }
        checkCells(cells);
    }
}

EnvironmentField::EnvironmentField(PhysicalProfile profile, bool legacy)
    : constant(profile)
{
    settings.provider      = legacy ? "legacy-local/1" : "local/1";
    settings.configuration = std::format(
        "{}/{}/{}/{}", profile.gravityY.value, profile.temperature.kelvin, profile.pressure.value, profile.humidity);
    settings.frame = localFrame;
    settings.states.try_emplace("constant/1");
}

FieldSample EnvironmentField::sample(const FieldQuery& query) const
{
    FieldSample result { .provider = settings.provider, .configuration = settings.configuration, .query = query };
    if (!query.point || !query.instant || !supported(*query.point, *query.instant, settings.frame)
        || !settings.states.contains(query.snapshot)) {
        return result;
    }
    if (constant) {
        result.profile = constant;
        result.reading = PressureReading {
            .pressure = constant->pressure, .source = settings.provider, .uncertainty = "unspecified"
        };
        result.status = FieldStatus::Available;
        return result;
    }
    const glm::dvec3 point     = query.point.value().value;
    const ScenarioTime instant = query.instant.value();
    const std::uint64_t second = instant.numerator / instant.denominator;
    for (const PressureCell& cell : settings.states.at(query.snapshot)) {
        if ((second >= cell.window.start) && beforeEnd(cell.window, second)
            && glm::all(glm::greaterThanEqual(point, cell.lower)) && glm::all(glm::lessThan(point, cell.upper))) {
            result.window  = cell.window;
            result.reading = cell.reading;
            result.status  = FieldStatus::Available;
            return result;
        }
    }
    if (settings.fallback) {
        result.reading = settings.fallback;
        result.status  = FieldStatus::Assumed;
    }
    return result;
}

void Registry::selectFields(const PressureField& field)
{
    m_environment = std::make_shared<const EnvironmentField>(field);
}

std::shared_ptr<const EnvironmentField> Registry::sessionFields() const
{
    if (m_environment) {
        return m_environment;
    }
    return std::make_shared<const EnvironmentField>(sessionProfile(), !m_selection);
}

const EnvironmentField& Simulation::environment() const
{
    if (!m_environment) {
        throw std::bad_optional_access();
    }
    return *m_environment;
}
}
