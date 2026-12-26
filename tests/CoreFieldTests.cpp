#include "orion/PhysicalProfile.h"
#include "orion/Schedule.h"
#include "orion/Spatial.h"
#include <cstdint>
#include <gtest/gtest.h>
#include <optional>
#include <orion/Evidence.h>
#include <orion/FieldProvider.h>
#include <orion/Simulation.h>
#include <stdexcept>

namespace orion::Tests {
namespace {
constexpr std::uint64_t expiry = 3; ///< End of coverage in seconds.
/// @brief Require an available result.
/// @details Missing results fail the test before dereference.
/// @tparam Value Payload type.
/// @param item Optional result.
/// @return Checked copy.
template <class Value> Value requireField(const std::optional<Value>& item)
{
    if (!item) {
        throw std::logic_error("Missing field result");
    }
    return *item;
}
constexpr double assumption    = 99000; ///< Fixture pressure in pascals.
constexpr double replacement   = 91000; ///< Fixture pressure in pascals.
constexpr double rightPressure = 96000; ///< Fixture pressure in pascals.
constexpr double leftPressure  = 95000; ///< Fixture pressure in pascals.
/// @brief Build one field with two adjacent cells.
/// @details The cells share a time window and use different sources.
/// @return Independent pressure configuration.
PressureField sampleCells()
{
    PressureField field {
        .provider = "test/1", .configuration = "sample-A", .frame = "basin", .states = { }, .fallback = { }
    };
    field.states["run/1"]
        = { { .lower     = { 0, 0, 0 },
                .upper   = { 1, 1, 1 },
                .window  = { .start = 0, .end = expiry },
                .reading = { .pressure = { leftPressure }, .source = "station/1", .uncertainty = "10 Pa" } },
              { .lower     = { 1, 0, 0 },
                  .upper   = { 2, 1, 1 },
                  .window  = { .start = 0, .end = expiry },
                  .reading = { .pressure = { rightPressure }, .source = "station/2", .uncertainty = "20 Pa" } } };
    return field;
}

/// @brief Request pressure in a named frame.
/// @details Sample at half a second.
/// @param east Position in metres.
/// @return Complete query.
FieldQuery requestAt(double east)
{
    return { .point = SpatialPoint { .frame = "basin", .value = { east, 0, 0 } },
        .instant    = ScenarioTime { .numerator = 1, .denominator = 2 },
        .snapshot   = "run/1" };
}
}

/// @brief Sample both cells before and after registry replacement.
/// @details The binding survives pause and resume.
TEST(PinnedFields, Boundary)
{
    Registry registry;
    PressureField field = sampleCells();
    registry.selectFields(field);
    Simulation play;
    play.play(World { }, registry);
    field.configuration                                     = "sample-B";
    field.states.at("run/1").front().reading.pressure.value = replacement;
    registry.selectFields(field);
    play.pause(true);
    play.play(World { }, registry);
    const FieldSample left  = play.environment().sample(requestAt(0));
    const FieldSample right = play.environment().sample(requestAt(1));
    EXPECT_EQ(requireField(left.reading).pressure.value, leftPressure);
    EXPECT_EQ(requireField(right.reading).pressure.value, rightPressure);
    EXPECT_EQ(requireField(right.reading).source, "station/2");
    EXPECT_EQ(right.configuration, "sample-A");
    EXPECT_EQ(requireField(left.window.end), 3U);
    EXPECT_EQ(play.environment().sample(requestAt(2)).status, FieldStatus::Unavailable);
    EXPECT_EQ(play.physics().pressure.value, physicalProfileDefaultGravity().pressure.value);
    play.stop();
    EXPECT_THROW(play.environment(), std::bad_optional_access);
    play.play(World { }, registry);
    EXPECT_EQ(requireField(play.environment().sample(requestAt(0)).reading).pressure.value, replacement);
}

/// @brief Preserve the local constant profile.
/// @details No geographic coverage follows from a local default.
TEST(PinnedFields, Constant)
{
    Registry registry;
    registry.selectEnvironment({ { .name = "pressure", .value = leftPressure, .unit = "Pa" } });
    Simulation play;
    play.play(World { }, registry);
    registry.selectEnvironment({ { .name = "pressure", .value = rightPressure, .unit = "Pa" } });
    const FieldQuery query { .point = SpatialPoint { }, .instant = ScenarioTime { }, .snapshot = "constant/1" };
    const FieldSample result = play.environment().sample(query);
    EXPECT_EQ(requireField(result.profile).pressure.value, leftPressure);
    EXPECT_EQ(requireField(result.reading).pressure.value, leftPressure);
    EXPECT_EQ(result.status, FieldStatus::Available);
    EXPECT_FALSE(play.environment().sample(requestAt(0)).reading);
}

/// @brief Restrict assumptions to supported requests.
/// @details Missing inputs and invalid geometry never select a default.
TEST(PinnedFields, Fallback)
{
    Registry registry;
    PressureField field = sampleCells();
    field.fallback = PressureReading { .pressure = { assumption }, .source = "assumption/1", .uncertainty = "unknown" };
    registry.selectFields(field);
    field.states.at("run/1").back().lower = { 0, 0, 0 };
    EXPECT_THROW(registry.selectFields(field), std::invalid_argument);
    Simulation play;
    play.play(World { }, registry);
    const EnvironmentField& provider = play.environment();
    FieldQuery query                 = requestAt(0);
    query.instant                    = ScenarioTime { .numerator = 2 * expiry, .denominator = 2 };
    EXPECT_EQ(provider.sample(query).status, FieldStatus::Assumed);
    EXPECT_EQ(requireField(provider.sample(requestAt(2)).reading).source, "assumption/1");
    query.snapshot = "missing";
    EXPECT_FALSE(provider.sample(query).reading);
    query.snapshot = "run/1";
    query.instant.reset();
    EXPECT_FALSE(provider.sample(query).reading);
    query.instant = ScenarioTime { .numerator = 1, .denominator = 0 };
    EXPECT_FALSE(provider.sample(query).reading);
    query = requestAt(0);
    query.point.reset();
    EXPECT_FALSE(provider.sample(query).reading);
}

/// @brief Require stable identifiers and complete processing references.
/// @details A prediction cannot lose its branch on reimport.
TEST(EvidenceLinks, Integrity)
{
    EvidenceReference ref { .property = { .asset = "station", .field = "flow" },
        .source                       = "gauge",
        .locator                      = "entry-1",
        .revision                     = "digest-1",
        .scenario                     = { } };
    ref.validate();
    ref.scenario = "";
    EXPECT_THROW(ref.validate(), std::invalid_argument);
    ref.scenario = "branch";
    ref.validate();
    ref.revision.clear();
    EXPECT_THROW(ref.validate(), std::invalid_argument);
    DerivationReference recipe {
        .generator = "calc/1", .parameters = "offset=0", .stream = "none", .inputs = { "sample" }
    };
    recipe.validate();
    recipe.inputs.clear();
    EXPECT_THROW(recipe.validate(), std::invalid_argument);
}
}
