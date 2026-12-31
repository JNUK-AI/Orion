#include "orion/Cadence.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>
namespace orion {
Cadence cadence(std::span<const double> milliseconds, std::size_t window)
{
    if ((window == 0) || (milliseconds.size() < window)) {
        throw std::invalid_argument("Incomplete timing series");
    }
    double total    = 0;
    double duration = 0;
    double maximum  = 0;
    for (std::size_t i = 0; i < milliseconds.size(); ++i) {
        const double sample = milliseconds.subspan(i).front();
        if (!std::isfinite(sample) || (sample <= 0)) {
            throw std::invalid_argument("Invalid frame time");
        }
        total += sample;
        duration += sample;
        if (i >= window) {
            duration -= milliseconds.subspan(i - window).front();
        }
        maximum = std::max(maximum, duration);
    }
    std::vector<double> times(milliseconds.begin(), milliseconds.end());
    std::ranges::sort(times);
    constexpr std::size_t groups = 20;
    constexpr double scale       = 1000;
    return { .meanHz  = scale * static_cast<double>(times.size()) / total,
        .minimumHz    = scale * static_cast<double>(window) / maximum,
        .percentile95 = times.at(times.size() - 1 - (times.size() / groups)),
        .maximum      = times.back() };
}
}
