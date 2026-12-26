#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <orion/Assurance.h>
#include <orion/Exchange.h>

namespace orion {
namespace {
/// @brief Validate an integrated port.
/// @details Exclude instantaneous rates and ambiguous directions.
/// @param port Declared physical contract.
/// @return True for an exact volume or energy total.
bool integrated(const ExchangePort& port)
{
    const bool energy = (port.kind == ExchangeKind::Energy) && (port.unit == ExchangeUnit::Joule);
    const bool volume = (port.kind == ExchangeKind::Volume) && (port.unit == ExchangeUnit::Microlitre);
    return (energy || volume) && (port.support == ExchangeSupport::Interval) && (port.rule == ExchangeRule::Integrated)
        && (port.sign == ExchangeSign::Forward) && (port.tolerance == 0) && (port.missing == ExchangeMissing::Reject);
}

/// @brief Bound the arithmetic.
/// @details At most three positive terms can accumulate.
/// @param amount One stock or transfer.
/// @return True for a nonnegative value in range.
bool admissible(std::int64_t amount)
{
    constexpr std::int64_t positiveTerms = 3;
    return (amount >= 0) && (amount <= std::numeric_limits<std::int64_t>::max() / positiveTerms);
}
}

std::optional<std::int64_t> residual(const Account& account)
{
    if (account.boundary.empty() || !integrated(account.port) || (account.begin >= account.end)
        || (account.begin < account.port.from) || (account.end > account.port.until)) {
        return std::nullopt;
    }
    const std::array terms { account.opening, account.closing, account.inflow, account.outflow, account.loss };
    if (!std::ranges::all_of(terms, admissible)) {
        return std::nullopt;
    }
    return account.closing - account.opening - account.inflow + account.outflow + account.loss;
}

bool composes(const Account& source, const Account& receiver)
{
    return (source.boundary == receiver.boundary) && (source.port == receiver.port) && (source.begin == receiver.begin)
        && (source.end == receiver.end) && (residual(source) == 0) && (residual(receiver) == 0)
        && (source.outflow == receiver.inflow);
}
}
