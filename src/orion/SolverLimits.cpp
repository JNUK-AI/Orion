#include "Subdivision.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <orion/PhysicsEvidence.h>
#include <span>

namespace orion {
/// @satisfies R519
bool solverLimitsTolerances(Tolerances limits)
{
    return std::isfinite(limits.floor.value) && (limits.floor.value > 0) && std::isfinite(limits.relative)
        && (limits.relative >= 0);
}

/// @satisfies R520
bool solverLimitsFiniteState(std::span<const double> values)
{
    if (values.empty()) {
        return false;
    }
    return std::ranges::all_of(values, [](double value) { return std::isfinite(value); });
}

/// @satisfies R521
bool solverLimitsStability(unsigned count)
{
    constexpr unsigned minimum = 4;
    return stableSubdivision(count, minimum);
}

bool publishCandidate(std::span<double> state, std::span<const double> candidate, unsigned count)
{
    if (!solverLimitsStability(count) || (state.size() != candidate.size()) || !solverLimitsFiniteState(candidate)) {
        return false;
    }
    std::memmove(state.data(), candidate.data(), candidate.size_bytes());
    return true;
}
}
