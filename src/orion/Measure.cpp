#include <cmath>
#include <orion/Measure.h>
#include <stdexcept>

namespace orion {
AbsolutePressure absoluteReading(GaugePressure gauge, std::optional<AbsolutePressure> reference)
{
    if (!reference || !std::isfinite(reference->value) || (reference->value < 0))
        throw std::invalid_argument("Invalid pressure reference");
    const double result = gauge.difference.value + reference->value;
    if (!std::isfinite(result) || (result < 0))
        throw std::invalid_argument("Invalid absolute pressure");
    return { result };
}
}
