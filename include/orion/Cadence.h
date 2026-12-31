#pragma once
#include <cstddef>
#include <span>

namespace orion {
/// @brief Measure completed frames.
/// @details Measure the full run and every contiguous interval of the specified length.
struct Cadence final {
    double meanHz; ///< Mean number of frames per second.
    double minimumHz; ///< Lowest rate in a complete window.
    double percentile95; ///< Upper 95th percentile of frame times in milliseconds.
    double maximum; ///< Longest completion time in milliseconds.
};

/// @brief Evaluate sustained performance for a series of completed frames.
/// @details Reject empty, incomplete, non-finite or non-positive durations with std::invalid_argument.
/// @param milliseconds Intervals between consecutive completions, in milliseconds.
/// @param window Number of frames in each sliding window.
/// @return Throughput and latency statistics for the run.
[[nodiscard]] Cadence cadence(std::span<const double> milliseconds, std::size_t window);
}
