#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <orion/PhysicsEvidence.h>
#include <orion/Quantity.h>
#include <span>

/// @file
/// @brief Check numerical rejection and publication with arbitrary floating point inputs.

namespace fuzz {
namespace {
/// @brief Check a stable partition with two finite scalar inputs.
/// @details The fixture covers one second.
/// @param count Number of equal intervals.
/// @param candidate Proposed component values.
/// @return True for a stable finite update.
bool admissible(unsigned count, const std::array<double, 2>& candidate)
{
    constexpr unsigned minimum = 4;
    return (count >= minimum) && std::isfinite(candidate.front()) && std::isfinite(candidate.back());
}
}

}
/// @brief Probe a two-component candidate and the zero reference.
/// @details Compare with a direct finite check. Reject partial publication and invalid accuracy reports.
/// @param data Fuzzer bytes with a partition count and up to two scalar readings.
/// @param size Number of bytes available.
/// @return Zero after the complete state agrees with the expected outcome.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    if (size == 0) {
        return 0;
    }
    constexpr double floor = 0.001;
    const std::span<const std::uint8_t> bytes(data, size);
    const unsigned count                        = bytes.front();
    const std::span<const std::uint8_t> payload = bytes.subspan(1);
    std::array<double, 2> candidate { };
    std::memcpy(candidate.data(), payload.data(), std::min(payload.size(), sizeof(candidate)));
    std::array state { 1., -1. };
    const std::array original = state;

    const bool valid   = fuzz::admissible(count, candidate);
    const bool changed = orion::publishCandidate(state, candidate, count);
    if ((changed != valid) || (state != (valid ? candidate : original))) {
        std::abort();
    }
    const bool within = std::abs(candidate.front()) <= floor;
    if (orion::physicsReferenceThreshold(orion::Benchmark::Zero, orion::Length { candidate.front() }) != within) {
        std::abort();
    }
    return 0;
}
