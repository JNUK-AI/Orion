#pragma once
namespace orion {
/// @brief Check the partition against the minimum stable resolution.
/// @details Compare counts to avoid division by zero.
/// @param count Proposed number of equal intervals.
/// @param minimum Smallest stable count.
/// @return True for a defined bound and sufficient resolution.
constexpr bool stableSubdivision(unsigned count, unsigned minimum)
{
    return (minimum > 0U) && (count >= minimum);
}
}
