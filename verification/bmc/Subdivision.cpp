// @esbmc-extra-flags: --unwind 4 --memlimit 2048m
#include "../../src/orion/Subdivision.h"
#include <cassert>
/// @brief Select a symbolic unsigned value.
/// @details The model checker explores all values in the type range.
/// @return One unsigned value for the proof.
extern "C" unsigned nondet_uint();

/// @brief Check the partition guard for each supported refinement level.
/// @details Include zero, unstable and stable partitions.
/// @return Zero if the interval comparison agrees with the production predicate.
int main()
{
    const unsigned count      = nondet_uint();
    constexpr unsigned levels = 3U;
    for (unsigned level = 0; level < levels; ++level) {
        const unsigned minimum    = 4U << level;
        const bool accepted       = orion::stableSubdivision(count, minimum);
        const unsigned partitions = (count == 0U) ? 0U : (minimum / count) + ((minimum % count != 0U) ? 1U : 0U);
        assert(accepted == (partitions == 1U));
#ifdef BMC_VACUITY_PROBE
        __ESBMC_assert(accepted, "VANGUARD_VACUITY_PROBE");
#endif
    }
    return 0;
}
