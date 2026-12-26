#include <cstdint>
#include <gtest/gtest.h>
#include <limits>
#include <orion/Assurance.h>
#include <orion/Exchange.h>

namespace orion {
constexpr std::uint64_t duration = 10; ///< Test interval in milliseconds.
constexpr std::int64_t delivered = 5; ///< Reference energy in joules.
/// @brief Compare two closed accounts.
/// @details A loss changes the stock but does not cross the interface.
TEST(AccountComposition, Interface)
{
    const Account left { .boundary = "pipe", .end = duration, .opening = 9, .closing = 3, .outflow = 5, .loss = 1 };
    Account right { .boundary = "pipe", .end = duration, .closing = delivered - 1, .inflow = delivered - 1 };
    EXPECT_EQ(residual(left), 0);
    EXPECT_EQ(residual(right), 0);
    EXPECT_FALSE(composes(left, right));
    right.inflow = delivered;
    EXPECT_FALSE(composes(left, right));
    right.closing = delivered;
    EXPECT_TRUE(composes(left, right));
}

/// @brief Require consistent support.
/// @details Reject incompatible ports even for zero transfers.
TEST(AccountComposition, Support)
{
    const Account left { .boundary = "pipe", .end = duration };

    Account right = left;
    right.begin   = 1;
    EXPECT_FALSE(composes(left, right));
    right          = left;
    right.boundary = "gate";
    EXPECT_FALSE(composes(left, right));
    right           = left;
    right.port.unit = ExchangeUnit::Watt;
    EXPECT_FALSE(composes(left, right));
    right            = left;
    right.port.until = duration - 1;
    EXPECT_FALSE(residual(right));
    right           = left;
    right.port.sign = ExchangeSign::Reverse;
    EXPECT_FALSE(composes(left, right));
}

/// @brief Reject invalid input before arithmetic.
/// @details Check both extremes and a nonzero local residual.
TEST(AccountComposition, Bounds)
{
    Account account { .boundary = "pipe", .end = 1, .loss = 1 };
    EXPECT_EQ(residual(account), 1);
    account.inflow = -1;
    EXPECT_FALSE(residual(account));
    account.inflow = std::numeric_limits<std::int64_t>::max();
    EXPECT_FALSE(residual(account));
    account.inflow = 1;
    EXPECT_EQ(residual(account), 0);
}
}
