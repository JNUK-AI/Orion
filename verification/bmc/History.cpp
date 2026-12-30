#include "../../src/orion/History.h"
#include <cassert>

/// @brief Select a symbolic unsigned value.
/// @details The model checker explores all values in the type range.
/// @return One unsigned value for the proof.
extern "C" unsigned nondet_uint();
#ifndef __ESBMC__
/// @brief Restrict the symbolic inputs.
/// @details Reject paths that violate the proof assumptions.
/// @param condition Required predicate for this path.
extern "C" void __ESBMC_assume(bool condition);
#endif

/// @brief Check every reachable history depth after one commit.
/// @details Test the production eviction predicate up to and including overflow.
/// @return Zero if all assertions hold.
int main()
{
    unsigned depth = nondet_uint();
    __ESBMC_assume(depth <= 64u);
    unsigned size = depth + 1u;
    if (orion::evictOldest(size)) {
        --size;
    }
    assert(size == (depth == 64u ? 64u : depth + 1u));
#ifdef BMC_VACUITY_PROBE
    __ESBMC_assert(size < 64u, "VANGUARD_VACUITY_PROBE");
#endif
    return 0;
}
