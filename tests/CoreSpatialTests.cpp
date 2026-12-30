#include <gtest/gtest.h>
#include <limits>
#include <orion/Measure.h>
#include <orion/Spatial.h>
#include <stdexcept>
#include <type_traits>

namespace orion::Tests {
/// @brief Check the local separation after a distant translation.
/// @details Use a synthetic offset independent of survey accuracy.
TEST(RigidFrames, Precision)
{
    const FrameLink site { "site", "earth", 0, 5, { 6400000, 0, 0 } };
    const FrameGraph graph("earth", 1, { site });
    const SpatialPoint first  = graph.point({ "site", { 0, 0, 0 } }, "earth");
    const SpatialPoint second = graph.point({ "site", { 1e-2, 0, 0 } }, "earth");
    EXPECT_NEAR(graph.point(second, "site").value.x - graph.point(first, "site").value.x, 1e-2, 1e-4);
    EXPECT_NEAR(graph.render(second, first).x, 1e-2, 1e-4);
    EXPECT_EQ(graph.shift({ "site", { 2, 3, 4 } }, "earth").value, glm::dvec3(2, 3, 4));
    EXPECT_THROW(graph.direction({ "site", { 2, 0, 0 } }, "earth"), std::invalid_argument);
}

/// @brief Combine a ship and a rising lift at one instant.
/// @details Check the angular term independently of the inverse.
TEST(RigidFrames, Lift)
{
    FrameLink ship { "ship", "earth", 0, 10, { 100, 0, 0 } };
    ship.rotation = glm::angleAxis(glm::radians(90.0), glm::dvec3(0, 1, 0));
    ship.motion   = FrameMotion { 2, glm::dvec3 { 3, 0, 0 }, glm::dvec3 { 0, 1, 0 } };
    FrameLink lift { "lift", "ship", 0, 10, { 2, 4, 0 } };
    lift.motion = FrameMotion { 2, glm::dvec3 { 0, 2, 0 }, glm::dvec3 { 0, 0, 0 } };
    const FrameGraph graph("earth", 2, { lift, ship });
    const SpatialVelocity rider { { "lift", { 1, 1, 0 } }, { 0, 0, 0 } };
    const SpatialVelocity global = graph.velocity(rider, "earth");
    EXPECT_NEAR(glm::distance(global.at.value, glm::dvec3(100, 5, -3)), 0, 1e-10);
    EXPECT_NEAR(glm::distance(global.value, glm::dvec3(0, 2, 0)), 0, 1e-10);
    EXPECT_NEAR(graph.direction({ "ship", { 1, 0, 0 } }, "earth").value.z, -1, 1e-10);
    EXPECT_NE(graph.render(global.at, { "earth", { 0, 0, 0 } }), graph.render(global.at, { "ship", { 0, 0, 0 } }));
    const SpatialVelocity local = graph.velocity(global, "ship");
    EXPECT_NEAR(glm::distance(local.at.value, glm::dvec3(3, 5, 0)), 0, 1e-10);
    EXPECT_NEAR(glm::distance(local.value, glm::dvec3(0, 2, 0)), 0, 1e-10);
    EXPECT_THROW(FrameGraph("earth", 3, { ship }), std::invalid_argument);
    ship.motion->angular.reset();
    EXPECT_THROW(FrameGraph("earth", 2, { ship }), std::invalid_argument);
}

/// @brief Reject broken chains and stale states.
/// @details Check recovery with a new sample and the same identifier.
TEST(RigidFrames, Admission)
{
    FrameLink link { "a", "root", 0, 1 };
    EXPECT_THROW(FrameGraph("root", 1, { link }), std::invalid_argument);
    EXPECT_THROW(FrameGraph("root", 0, { link, link }), std::invalid_argument);
    link.parent = "b";
    EXPECT_THROW(FrameGraph("root", 0, { link }), std::invalid_argument);
    EXPECT_THROW(FrameGraph("root", 0, { link, { "b", "a", 0, 1 } }), std::invalid_argument);
    link.parent     = "root";
    link.rotation.w = 2;
    EXPECT_THROW(FrameGraph("root", 0, { link }), std::invalid_argument);
    link.rotation.w = 1;
    const FrameGraph graph("root", 0, { link });
    EXPECT_THROW(graph.point({ "a", { 0, 0, 0 } }, "unknown"), std::invalid_argument);
    EXPECT_EQ(graph.point({ "a", { 0, 0, 0 } }, "root").frame, "root");
    EXPECT_EQ(SpatialPoint { }.frame, "local/unlocated");
}

/// @brief Check whether the two quantity kinds permit addition.
/// @details Inspect the expression without evaluation.
/// @tparam Left First operand.
/// @tparam Right Second operand.
template <typename Left, typename Right>
concept KindSum = requires(Left first, Right second) { first + second; };

/// @brief Check incompatible kinds and reference conversion.
/// @details Use an independent absolute pressure control.
TEST(QuantityKinds, Reference)
{
    static_assert(!std::is_convertible_v<Torque, Energy>);
    static_assert(!KindSum<Energy, Torque>);
    static_assert(!KindSum<Temperature, Temperature>);
    static_assert(!std::is_convertible_v<GaugePressure, AbsolutePressure>);
    EXPECT_EQ(absoluteReading({ { 10000 } }, AbsolutePressure { 95000 }).value, 105000);
    EXPECT_THROW(absoluteReading({ { 10000 } }, std::nullopt), std::invalid_argument);
    EXPECT_THROW(absoluteReading({ { -100000 } }, AbsolutePressure { 95000 }), std::invalid_argument);
    EXPECT_THROW(absoluteReading({ { 0 } }, AbsolutePressure { std::numeric_limits<double>::infinity() }),
        std::invalid_argument);
    EXPECT_EQ(absoluteReading({ { -95000 } }, AbsolutePressure { 95000 }).value, 0);
}
}
