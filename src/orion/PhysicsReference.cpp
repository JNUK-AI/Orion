#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <orion/PhysicsEvidence.h>
#include <orion/Quantity.h>
#include <span>
#include <stdexcept>

namespace orion {
namespace {
constexpr std::array levels { 4U, 8U, 16U }; ///< Halve each unit interval twice.
constexpr double fraction = 0.015625; ///< One part in 64.
constexpr double third    = 1. / 3.; ///< Mean square on the unit interval.
/// @brief Fixed inputs and accuracy budget for the analytical solution.
/// @details Each record uses equal subdivisions of one second or one metre.
constexpr ReferenceCase constantCase { .scope = { .assumptions = "Position fixed at two metres for one second",
                                           .approximation      = "Copy the initial state",
                                           .boundary           = "No external motion" },
    .expected                                 = { 2 },
    .limits                                   = { .floor = { 0.03125 }, .relative = fraction },
    .partitions                               = levels };
/// @brief Fixed inputs and accuracy budget for the analytical solution.
/// @details Each record uses equal subdivisions of one second or one metre.
constexpr ReferenceCase zeroCase { .scope = { .assumptions = "Displacement at rest for one second",
                                       .approximation      = "Sum zero increments",
                                       .boundary           = "No drift or external motion" },
    .expected                             = { 0 },
    .limits                               = { .floor = { 0.001 }, .relative = 0 },
    .partitions                           = levels };
/// @brief Fixed inputs and accuracy budget for the analytical solution.
/// @details Each record uses equal subdivisions of one second or one metre.
constexpr ReferenceCase rampCase { .scope = { .assumptions = "Velocity twice elapsed time on the first second",
                                       .approximation      = "Left endpoint quadrature",
                                       .boundary           = "Linear velocity only" },
    .expected                             = { 1 },
    .limits                               = { .floor = { 0.0625 }, .relative = 0 },
    .partitions                           = levels };
/// @brief Fixed inputs and accuracy budget for the analytical solution.
/// @details Each record uses equal subdivisions of one second or one metre.
constexpr ReferenceCase meanCase { .scope = { .assumptions = "Squared position on the first metre",
                                       .approximation      = "Cell midpoint average",
                                       .boundary           = "Quadratic field on equal cells" },
    .expected                             = { third },
    .limits                               = { .floor = { 0.0004 }, .relative = 0 },
    .partitions                           = levels };
}
/// @satisfies R515
const ReferenceCase& physicsReferenceOracle(Benchmark key)
{
    switch (key) {
    case Benchmark::Constant:
        return constantCase;
    case Benchmark::Zero:
        return zeroCase;
    case Benchmark::Ramp:
        return rampCase;
    case Benchmark::Mean:
        return meanCase;
    case Benchmark::Missing:
        throw std::invalid_argument("R515: missing independent length reference in metres");
    default:
        throw std::invalid_argument("R515: unknown length benchmark in metres");
    }
}

/// @satisfies R516
ScalarError physicsReferenceError(Benchmark key, Length value)
{
    const Length bias = value - physicsReferenceOracle(key).expected;
    if (!std::isfinite(bias.value)) {
        throw std::invalid_argument("R516: non-finite length error in metres");
    }
    return { .bias = bias, .magnitude = { std::abs(bias.value) } };
}

/// @satisfies R518
bool physicsReferenceThreshold(Benchmark key, Length value)
{
    try {
        const ReferenceCase& reference = physicsReferenceOracle(key);
        const Tolerances limits        = reference.limits;
        const double bound             = limits.floor.value + (limits.relative * std::abs(reference.expected.value));
        return solverLimitsTolerances(limits) && std::isfinite(bound)
            && (physicsReferenceError(key, value).magnitude.value <= bound);
    } catch (const std::invalid_argument&) {
        return false;
    }
}

Trial evaluateTrial(Benchmark key, unsigned count, TrialSolver solver)
{
    const ReferenceCase& reference = physicsReferenceOracle(key);
    if ((solver == nullptr) || !physicsEvidenceAssumptions(reference.scope)) {
        throw std::invalid_argument("R514: missing solver or domain declaration");
    }
    if (!solverLimitsTolerances(reference.limits)) {
        throw std::invalid_argument("R519: invalid metre floor or relative tolerance");
    }
    if (!solverLimitsStability(count) || !std::ranges::contains(reference.partitions, count)) {
        throw std::invalid_argument("R521: expected 4, 8 or 16 intervals per second or metre");
    }
    const Length result = solver(count);
    if (!std::isfinite(result.value)) {
        throw std::invalid_argument("R520: non-finite trial length in metres");
    }
    return { .count = count, .result = result };
}

/// @satisfies R517
bool physicsReferenceRefinement(Benchmark key, std::span<const Trial> trials)
{
    if ((trials.size() != levels.size()) || !physicsReferenceThreshold(key, trials.back().result)) {
        return false;
    }
    const ReferenceCase& reference = physicsReferenceOracle(key);
    double previous                = 0;
    for (std::size_t i = 0; i < trials.size(); ++i) {
        const Trial& trial = trials.subspan(i).front();
        if ((trial.count != reference.partitions.at(i)) || !solverLimitsStability(trial.count)
            || !std::isfinite(trial.result.value)) {
            return false;
        }
        const double error = physicsReferenceError(key, trial.result).magnitude.value;
        if ((i > 0) && (error >= previous) && (error > 0)) {
            return false;
        }
        previous = error;
    }
    return physicsEvidenceAssumptions(reference.scope);
}
}
