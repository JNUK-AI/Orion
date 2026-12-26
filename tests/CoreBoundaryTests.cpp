#include <gtest/gtest.h>
#include <orion/Boundary.h>
#include <orion/Identity.h>
#include <utility>

namespace orion {
/// @brief Reject a change to the network direction.
/// @details Compare both halves of one directed crossing.
TEST(BoundaryAgreement, Direction)
{
    const ObjectLink link {
        .kind = Relation::Network, .from = "10000000000000000000000000000001", .to = "10000000000000000000000000000002"
    };
    ObjectLink adjacent = link;
    EXPECT_TRUE(agreesAcross(link, adjacent));
    std::swap(adjacent.from, adjacent.to);
    EXPECT_FALSE(agreesAcross(link, adjacent));
    adjacent      = link;
    adjacent.kind = Relation::Service;
    EXPECT_FALSE(agreesAcross(link, adjacent));
    EXPECT_FALSE(agreesAcross(adjacent, adjacent));
}

/// @brief Require two distinct persistent endpoints.
/// @details An invalid key cannot agree with itself.
TEST(BoundaryAgreement, Endpoints)
{
    ObjectLink link { .kind = Relation::Network, .from = "10000000000000000000000000000001", .to = "42" };
    EXPECT_FALSE(agreesAcross(link, link));
    link.to = link.from;
    EXPECT_FALSE(agreesAcross(link, link));
    link.to = "10000000000000000000000000000002";
    EXPECT_TRUE(agreesAcross(link, link));
}
}
