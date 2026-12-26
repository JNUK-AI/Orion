#pragma once
#include <cstdint>
#include <optional>
#include <orion/Exchange.h>
#include <string>

namespace orion {
/// @brief Record one store over a half-open interval.
/// @details All amounts use the same port unit. The interface has one positive direction.
struct Account final {
    std::string boundary; ///< Shared physical interface.
    ExchangePort port { }; ///< Integrated quantity and validity.
    std::uint64_t begin  = 0; ///< Opening in milliseconds.
    std::uint64_t end    = 0; ///< Exclusive end in milliseconds.
    std::int64_t opening = 0; ///< Initial stock.
    std::int64_t closing = 0; ///< Final stock.
    std::int64_t inflow  = 0; ///< Integrated input.
    std::int64_t outflow = 0; ///< Integrated output.
    std::int64_t loss    = 0; ///< Accounted loss.
};

/// @brief Calculate the signed local discrepancy.
/// @details Limit each nonnegative term to one third of the maximum signed value.
/// @param account Store and port declaration.
/// @return Exact discrepancy or no value for invalid support or amounts.
std::optional<std::int64_t> residual(const Account& account);

/// @brief Check a single transfer with zero tolerance.
/// @details Compare both local accounts and all interface conditions.
/// @param source Store with one outgoing transfer.
/// @param receiver Store with one incoming transfer.
/// @return True if both accounts close and the transfer agrees.
bool composes(const Account& source, const Account& receiver);
}
