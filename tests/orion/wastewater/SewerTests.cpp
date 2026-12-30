#include "orion/Generation.h"
#include "orion/Utility.h"
#include "orion/World.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <gtest/gtest.h>
#include <limits>
#include <map>
#include <orion/Hydraulics.h>
#include <orion/Sewer.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace orion::wastewater {
namespace {
constexpr Id liftLink              = 10; ///< Pumped link identifier.
constexpr Id gravityLink           = 11; ///< Gravity link identifier.
constexpr Id wasteLink             = 10; ///< Waste pipe at the crossing.
constexpr Id rainLink              = 20; ///< Surface drain identifier.
constexpr Id overflowPort          = 8; ///< Overflow device identifier.
constexpr int startVolume          = 8; ///< Start threshold in microlitres.
constexpr std::size_t surfaceIndex = 3; ///< Last node index in the crossing.
constexpr int crossingStock        = 10; ///< Initial stock in microlitres.

/// @brief Define project-specific fluid keys for a synthetic sewer.
/// @details None of the keys carries engine-specific geographic meaning.
/// @return Independent fluid declarations.
SewerClasses classes()
{
    return { .foul = "waste", .combined = "mixed", .surface = "rain" };
}

constexpr int pipeResistance   = 10000; ///< Test resistance coefficient.
constexpr double ratedFlow     = 0.0003; ///< Rated pipe flow in litres per second.
constexpr int designGain       = 7; ///< Design head in metres.
constexpr Id powerSignal       = 42; ///< Pump power channel.
constexpr double designFlow    = 0.0002; ///< Lift flow in litres per second.
constexpr int maximumGain      = 8; ///< Maximum gain in metres.
constexpr int receiverCapacity = 100; ///< Downstream storage in microlitres.
constexpr int wellCapacity     = 20; ///< Well storage in microlitres.
constexpr int outletElevation  = 5; ///< Outlet elevation in metres.
constexpr Id thirdNode         = 3; ///< First node on the second branch.
constexpr Id fourthNode        = 4; ///< Second node on the second branch.
constexpr int crossingVolume   = 10; ///< Crossing capacity in microlitres.
constexpr int branchOffset     = 4; ///< Branch offset in metres.
/// @brief Create a five-metre directed lift with hysteresis.
/// @details The design rate is 0.0002 litres per second, requiring two metres of resistance loss.
/// @return Profile requiring signal 42.
PipeProfile lift()
{
    PipeProfile pipe { .resistance = pipeResistance, .rated = ratedFlow, .opening = 1, .gain = designGain };
    pipe.power  = powerSignal;
    pipe.rising = RisingMain {
        .classes = classes(), .stop = 2, .start = startVolume, .designFlow = designFlow, .maximumGain = maximumGain
    };
    return pipe;
}

/// @brief Build a wet well beside an independent gravity branch.
/// @details The receiver has an overflow to expose any unintended diversion.
/// @param pipe Lift settings.
/// @param stock Initial wet-well microlitres.
/// @param space Receiver space in microlitres.
/// @param reversible Test invalid reverse permission.
/// @param fluid Project fluid key.
/// @return A fresh network.
HydraulicNetwork well(PipeProfile pipe, Microlitres stock = startVolume, Microlitres space = receiverCapacity,
    bool reversible = false, const std::string& fluid = "waste")
{
    UtilityGraph graph { .nodes
        = { { .id = 1, .position = { 0, 0, 0 }, .service = fluid, .initial = stock, .capacity = wellCapacity },
            { .id = 2, .position = { 1, outletElevation, 0 }, .service = fluid, .initial = 0, .capacity = space },
            { .id         = thirdNode,
                .position = { branchOffset, 2, 0 },
                .service  = "mixed",
                .initial  = receiverCapacity,
                .capacity = receiverCapacity },
            { .id         = fourthNode,
                .position = { branchOffset, 1, 0 },
                .service  = "mixed",
                .initial  = 0,
                .capacity = receiverCapacity } },
        .links = { { .id = liftLink, .from = 1, .to = 2, .bends = { }, .reversible = reversible },
            { .id = gravityLink, .from = thirdNode, .to = fourthNode, .bends = { } } } };
    WaterProcesses devices;
    devices.outlets[overflowPort] = { .node = 2, .fluid = fluid, .rated = 1, .overflow = true };
    return HydraulicNetwork(graph,
        { { 1, { .base = 0 } }, { 2, { .base = outletElevation } }, { thirdNode, { .base = 2 } },
            { fourthNode, { .base = 1 } } },
        { { liftLink, pipe }, { gravityLink, { .resistance = pipeResistance, .rated = 1 } } }, devices);
}

/// @brief Declare a powered step.
/// @details No other device state changes.
/// @return Commands for one tick.
HydraulicCommands powered()
{
    HydraulicCommands commands;
    commands.power[powerSignal] = true;
    return commands;
}

/// @brief Cross two separate pipes at a specified elevation difference.
/// @details Both have the same service but explicitly distinct fluids.
/// @param height Second centreline elevation in metres.
/// @return Foul and surface paths without a shared node.
UtilityGraph crossing(double height)
{
    return { .nodes = { { .id         = 1,
                            .position = { -2, 0, 0 },
                            .service  = "sewer",
                            .initial  = crossingVolume,
                            .capacity = crossingVolume,
                            .fluid    = "waste" },
                 { .id         = 2,
                     .position = { 2, 0, 0 },
                     .service  = "sewer",
                     .initial  = 0,
                     .capacity = crossingVolume,
                     .fluid    = "waste" },
                 { .id         = thirdNode,
                     .position = { 0, height, -2 },
                     .service  = "sewer",
                     .initial  = 0,
                     .capacity = crossingVolume,
                     .fluid    = "rain" },
                 { .id         = fourthNode,
                     .position = { 0, height, 2 },
                     .service  = "sewer",
                     .initial  = 0,
                     .capacity = crossingVolume,
                     .fluid    = "rain" } },
        .links      = { { .id = wasteLink, .from = 1, .to = 2, .bends = { } },
            { .id = rainLink, .from = thirdNode, .to = fourthNode, .bends = { } } } };
}
}

/// @brief Preserve surveyed inverts and label fitted values.
/// @details A failed local constraint returns no partial geometry.
TEST(GravityProfiles, Observations)
{
    constexpr double diameter     = 0.5;
    constexpr int maximumCover    = 3;
    constexpr double grade        = 0.1;
    constexpr int startHeight     = 10;
    constexpr int observedInvert  = 8;
    constexpr int middleHeight    = 11;
    constexpr int middleZ         = 4;
    constexpr int endHeight       = 9;
    constexpr int endZ            = 9;
    constexpr int deepInvert      = 6;
    constexpr double middleInvert = 7.5;
    constexpr int endInvert       = 7;
    constexpr int middleX         = 3;

    std::vector<InvertSample> sites { { .terrain = { 0, startHeight, 0 }, .observed = observedInvert },
        { .terrain = { middleX, middleHeight, middleZ } }, { .terrain = { middleX, endHeight, endZ } } };

    GravityDesign fit = fitGravity(sites, diameter, 1, maximumCover, grade);
    ASSERT_EQ(fit.inverts.size(), 3U);
    EXPECT_EQ(fit.inverts, (std::vector<double> { observedInvert, middleInvert, endInvert }));
    EXPECT_EQ(fit.bases.at(0), EvidenceClass::Surveyed);
    EXPECT_EQ(fit.bases.at(1), EvidenceClass::Derived);
    EXPECT_EQ(fit.centreline.at(1), glm::dvec3(middleX, 7.75, middleZ));
    sites.at(1).observed = deepInvert;
    fit                  = fitGravity(sites, diameter, 1, maximumCover, grade);
    EXPECT_EQ(fit.failedSample, 1U);
    EXPECT_TRUE(fit.inverts.empty());
    EXPECT_EQ(sites.at(1).observed, deepInvert);
    sites.at(1).observed = middleInvert;
    EXPECT_EQ(fitGravity(sites, diameter, 1, maximumCover, grade).bases.at(1), EvidenceClass::Surveyed);
}

/// @brief Require downstream fall at every bend.
/// @details A feasible end-to-end fall cannot hide a constrained middle span.
TEST(GravitySpans, Hump)
{
    constexpr int startHeight      = 10;
    constexpr int startInvert      = 8;
    constexpr int midpoint         = 5;
    constexpr int span             = 10;
    constexpr int crestHeight      = 12;
    constexpr int endHeight        = 9;
    constexpr int endInvert        = 7;
    constexpr int maximumCover     = 3;
    constexpr double grade         = 0.1;
    constexpr double middleInvert  = 7.5;
    constexpr double minimumInvert = 7.1;

    std::vector<InvertSample> sites { { .terrain = { 0, startHeight, 0 }, .observed = startInvert },
        { .terrain = { midpoint, crestHeight, 0 } }, { .terrain = { span, endHeight, 0 }, .observed = endInvert } };
    EXPECT_EQ(fitGravity(sites, 1, 1, maximumCover, grade).failedSpan, 0U);
    sites.at(1).terrain  = { midpoint, startHeight, 0 };
    sites.at(1).observed = startInvert;
    EXPECT_EQ(fitGravity(sites, 1, 1, maximumCover, grade).failedSpan, 0U);
    sites.at(1).observed = middleInvert;
    sites.at(1).terrain  = { 0, startHeight, 0 };
    EXPECT_THROW(fitGravity(sites, 1, 1, maximumCover, grade), std::invalid_argument);
    sites.at(1).terrain = { midpoint, startHeight, 0 };
    EXPECT_EQ(fitGravity(sites, 1, 1, maximumCover, grade).inverts.size(), 3U);
    sites.at(2).minimum = minimumInvert;
    EXPECT_EQ(fitGravity(sites, 1, 1, maximumCover, grade).failedSample, 2U);
}

/// @brief Count each canonical service once.
/// @details Validate disconnected components and reject ambiguous routes before returning totals.
TEST(CollectorLoads, Merge)
{
    constexpr int secondFlow      = 3;
    constexpr int branchCapacity  = 10;
    constexpr int trunkCapacity   = 6;
    constexpr int conflictingFlow = 4;

    std::vector<CollectorService> sites { { .key = "one", .access = "a", .flow = 2 },
        { .key = "two", .access = "b", .flow = secondFlow }, { .key = "one", .access = "a", .flow = 2 } };

    std::vector<CollectorLink> pipes { { .key = "p", .from = "a", .to = "c", .capacity = branchCapacity },
        { .key = "q", .from = "b", .to = "c", .capacity = branchCapacity },
        { .key = "t", .from = "c", .to = "works", .capacity = trunkCapacity } };
    EXPECT_EQ(collectLoads(sites, pipes, { "works" }).reaches.at("t").peak, 5);
    sites.back().flow = conflictingFlow;
    EXPECT_THROW(collectLoads(sites, pipes, { "works" }), std::invalid_argument);
    sites.pop_back();
    pipes.push_back({ .key = "s", .from = "c", .to = "other", .capacity = 1 });
    EXPECT_THROW(collectLoads(sites, pipes, { "works" }), std::invalid_argument);
    pipes.back() = { .key = "s", .from = "x", .to = "y", .capacity = 1 };
    pipes.push_back({ .key = "r", .from = "y", .to = "x", .capacity = 1 });
    EXPECT_THROW(collectLoads(sites, pipes, { "works" }), std::invalid_argument);
    pipes.pop_back();
    std::ranges::reverse(pipes);
    EXPECT_EQ(collectLoads(sites, pipes, { "works" }).received.at("works"), 5);
}

/// @brief Propagate design peaks separately from admitted flow.
/// @details Charge each overload exactly where it first occurs.
TEST(CollectorBalance, Bottlenecks)
{
    constexpr int firstFlow      = 5;
    constexpr int secondFlow     = 3;
    constexpr int firstCapacity  = 4;
    constexpr int secondCapacity = 6;

    CollectorStudy study = collectLoads(
        { { .key = "a", .access = "a", .flow = firstFlow }, { .key = "b", .access = "b", .flow = secondFlow },
            { .key = "off", .access = "", .flow = 2 }, { .key = "dead", .access = "x", .flow = 1 } },
        { { .key = "one", .from = "a", .to = "b", .capacity = firstCapacity },
            { .key = "two", .from = "b", .to = "end", .capacity = secondCapacity },
            { .key = "three", .from = "x", .to = "z", .capacity = 2 } },
        { "end" });
    EXPECT_EQ(study.reaches.at("two").peak, 8);
    EXPECT_EQ(study.reaches.at("one").excess, 1);
    EXPECT_EQ(study.reaches.at("two").excess, 1);
    EXPECT_EQ(study.received.at("end"), secondCapacity);
    EXPECT_EQ(study.disconnected, 3);
    EXPECT_EQ(study.unmatched, 5);
    EXPECT_EQ(study.total, 11);
}

namespace {
/// @brief Change the start threshold of a test lift.
/// @details If the main is missing, fail the fixture before the network rejection check.
/// @param pipe Lift profile to modify.
/// @param start Start threshold in microlitres.
void setStart(PipeProfile& pipe, Microlitres start)
{
    if (!pipe.rising) {
        throw std::logic_error("Missing rising main in lift fixture");
    }
    pipe.rising->start = start;
}
}

/// @brief Start and stop a lift at inclusive thresholds.
/// @details The opening level governs dispatch and copies retain independent state.
TEST(LiftControl, Levels)
{
    constexpr int excessStart  = 21;
    constexpr int refillVolume = 6;

    PipeProfile pipe = lift();
    setStart(pipe, 2);
    EXPECT_THROW(well(pipe), std::invalid_argument);
    setStart(pipe, excessStart);
    EXPECT_THROW(well(pipe), std::invalid_argument);

    HydraulicNetwork network = well(lift());
    EXPECT_TRUE(network.step(powered()).liftRunning.at(liftLink));
    EXPECT_EQ(network.stock(1), 5);

    HydraulicNetwork copy = network;
    EXPECT_TRUE(network.step(powered()).liftRunning.at(liftLink));
    EXPECT_EQ(network.stock(1), 2);
    EXPECT_FALSE(network.step(powered()).liftRunning.at(liftLink));
    EXPECT_EQ(copy.stock(1), 5);
    HydraulicCommands refill = powered();
    refill.input[1]          = refillVolume;
    EXPECT_FALSE(network.step(refill).liftRunning.at(liftLink));
    EXPECT_TRUE(network.step(powered()).liftRunning.at(liftLink));
}

/// @brief Separate power and manual permission from the level command.
/// @details Failed dispatch rolls back a pending threshold change.
TEST(LiftPermissions, Interrupted)
{
    HydraulicNetwork network = well(lift());
    network.step(powered());
    EXPECT_TRUE(network.step().liftRunning.at(liftLink));
    EXPECT_EQ(network.stock(1), 5);
    HydraulicCommands command = powered();
    command.pumps[liftLink]   = { .enabled = false, .available = true };
    EXPECT_EQ(network.step(command).flow.at(liftLink).accepted, 0);
    command.pumps[liftLink] = { .enabled = true, .available = true };
    EXPECT_EQ(network.step(command).flow.at(liftLink).accepted, 3);
    command.input[1] = -1;
    EXPECT_THROW(network.step(command), std::invalid_argument);
    EXPECT_TRUE(network.last().liftRunning.at(liftLink));
    EXPECT_FALSE(network.step(powered()).liftRunning.at(liftLink));
    EXPECT_EQ(well(lift(), 0).step(powered()).flow.at(liftLink).accepted, 0);
}

/// @brief Validate the directed lift and project service declarations.
/// @details The rating must cover the five-metre rise and design loss.
TEST(RisingMains, Design)
{
    constexpr double insufficientGain = 6.99;
    constexpr int excessGain          = 9;
    constexpr int room                = 10;

    PipeProfile pipe = lift();
    pipe.gain        = insufficientGain;
    EXPECT_THROW(well(pipe), std::invalid_argument);
    pipe.gain = excessGain;
    EXPECT_THROW(well(pipe), std::invalid_argument);
    pipe = lift();
    pipe.power.reset();
    EXPECT_THROW(well(pipe), std::invalid_argument);
    EXPECT_THROW(well(lift(), startVolume, room, true), std::invalid_argument);
    EXPECT_THROW(well(lift(), startVolume, room, false, "rain"), std::invalid_argument);
    EXPECT_THROW(well(lift(), startVolume, room, false, "potable"), std::invalid_argument);
    EXPECT_EQ(well(lift(), startVolume, room, false, "mixed").step(powered()).flow.at(liftLink).accepted, 3);
}

/// @brief Keep rising-main rejections in the wet well.
/// @details The downstream overflow cannot bypass space and other gravity pipes still operate.
TEST(LiftGrants, Receiver)
{
    constexpr int highHead        = 12;
    constexpr int suctionHead     = 5;
    constexpr double expectedRate = 0.0002;

    HydraulicNetwork network      = well(lift(), startVolume, 1);
    const HydraulicResult& report = network.step(powered());
    EXPECT_EQ(report.flow.at(liftLink).accepted, 1);
    EXPECT_EQ(report.flow.at(liftLink).diverted, 0);
    EXPECT_EQ(report.discharge.at(overflowPort).volume, 0);
    EXPECT_EQ(network.stock(1), 7);
    EXPECT_GT(report.flow.at(gravityLink).accepted, 0);
    HydraulicCommands command = powered();
    command.heads[2]          = highHead;
    EXPECT_EQ(network.step(command).rates.at(liftLink), 0);
    command.heads[2] = -suctionHead;
    EXPECT_DOUBLE_EQ(network.step(command).rates.at(liftLink), expectedRate);
}

/// @brief Do not infer transfers from crossings.
/// @details A conversion explicitly names both endpoint classes.
TEST(SewerSeparation, Conversion)
{
    constexpr Id rainOutlet = 4;
    constexpr Id crossLink  = 30;

    UtilityGraph graph = crossing(0);
    EXPECT_FALSE(UtilityNetwork(graph).reachable(1, rainOutlet));
    graph.links.push_back({ .id = crossLink, .from = 1, .to = rainOutlet, .bends = { } });
    EXPECT_THROW(UtilityNetwork { graph }, std::invalid_argument);
    graph.links.pop_back();

    std::map<Id, HeadProfile> heads { { 1, { .base = 0 } }, { 2, { .base = 0 } }, { thirdNode, { .base = 0 } },
        { rainOutlet, { .base = 0 } } };

    std::map<Id, PipeProfile> pipes { { wasteLink, { .resistance = 1, .rated = 0 } },
        { rainLink, { .resistance = 1, .rated = 0 } } };
    WaterProcesses devices;
    devices.stages[1] = { .from = 1, .to = rainOutlet, .feed = "mixed", .product = "rain", .rated = 1 };
    EXPECT_THROW(HydraulicNetwork(graph, heads, pipes, devices), std::invalid_argument);
    devices.stages.at(1).feed = "waste";

    HydraulicNetwork network(graph, heads, pipes, devices);
    EXPECT_EQ(network.step().treatment.at(1).accepted, crossingStock);
    EXPECT_THROW(sewerConflicts(graph, { "same", "same", "rain" }, { { wasteLink, 1 }, { rainLink, 1 } }, 0),
        std::invalid_argument);
}

/// @brief Compare wall gaps in three dimensions.
/// @details Equality passes and a bend can introduce two independent conflicts.
TEST(SewerClearance, Geometry)
{
    constexpr double separation = 1.5;
    constexpr int raisedHeight  = 3;

    std::map<Id, double> diameters { { wasteLink, 1 }, { rainLink, 1 } };
    EXPECT_TRUE(sewerConflicts(crossing(2), classes(), diameters, 1).empty());

    UtilityGraph graph = crossing(separation);

    std::vector<ClearanceConflict> conflicts = sewerConflicts(graph, classes(), diameters, 1);
    ASSERT_EQ(conflicts.size(), 1U);
    EXPECT_DOUBLE_EQ(conflicts.front().gap, 0.5);
    graph = crossing(raisedHeight);
    graph.links.back().bends.emplace_back(0, 1, 0);
    EXPECT_EQ(sewerConflicts(graph, classes(), diameters, 1).size(), 2U);
    EXPECT_THROW(sewerConflicts(graph, classes(), { { wasteLink, 1 } }, 1), std::invalid_argument);
    graph                                 = crossing(0);
    graph.nodes.at(2).position            = { -1, 0, 1 };
    graph.nodes.at(surfaceIndex).position = { 1, 0, 1 };
    EXPECT_EQ(sewerConflicts(graph, classes(), diameters, 1).size(), 1U);
}

/// @brief Prevent a rounded invert from losing a required fraction of fall.
/// @details A two-metre representable step cannot satisfy a 2.5 metre requirement.
TEST(GravitySpans, RepresentableFall)
{
    constexpr double datum   = 1e16;
    constexpr int span       = 10;
    constexpr int cover      = 10;
    constexpr int coverLimit = 20;
    constexpr double grade   = 0.25;

    double high = datum;

    std::vector<InvertSample> samples { { .terrain = { 0, high + cover, 0 }, .observed = high },
        { .terrain = { span, high + cover, 0 }, .observed = high - 2 } };
    EXPECT_EQ(fitGravity(samples, 2, 0, coverLimit, grade).failedSpan, 0U);
    samples.back().observed.reset();

    GravityDesign result = fitGravity(samples, 2, 0, coverLimit, grade);
    ASSERT_EQ(result.inverts.size(), 2U);
    EXPECT_GE(result.inverts.front() - result.inverts.back(), 2.5);
}

/// @brief Check that an incident exemption applies only at the connected spans.
/// @details A later bend returns across the first pipe without a junction.
TEST(SewerClearance, IncidentAndReturn)
{
    constexpr int span         = 4;
    constexpr Id firstPipe     = 8;
    constexpr Id secondPipe    = 9;
    constexpr double diameter  = 0.5;
    constexpr double clearance = 0.2;

    UtilityGraph graph { .nodes = { { .id = 1, .position = { 0, 0, 0 }, .service = "waste" },
                             { .id = 2, .position = { span, 0, 0 }, .service = "waste" },
                             { .id = thirdNode, .position = { 2, 0, -2 }, .service = "waste" } },
        .links                  = { { .id = firstPipe, .from = 1, .to = 2, .bends = { } },
            { .id = secondPipe, .from = 2, .to = thirdNode, .bends = { { 2, 0, 2 } } } } };

    std::map<Id, double> diameters { { firstPipe, diameter }, { secondPipe, diameter } };

    std::vector<ClearanceConflict> conflicts = sewerConflicts(graph, classes(), diameters, clearance);
    ASSERT_EQ(conflicts.size(), 1U);
    EXPECT_EQ(conflicts.front().secondSpan, 1U);
    EXPECT_DOUBLE_EQ(conflicts.front().gap, -diameter);
    graph.links.back().bends.clear();
    EXPECT_TRUE(sewerConflicts(graph, classes(), diameters, clearance).empty());
}

/// @brief Compare a skew crossing against an independent perpendicular distance.
/// @details At z zero the second pipe is two metres above the first, with unit slope along Z.
TEST(SewerClearance, Skew)
{
    constexpr int rise             = 4;
    constexpr double requiredGap   = 0.5;
    constexpr double smallDiameter = 0.5;
    constexpr double largeDiameter = 1.5;

    UtilityGraph graph                    = crossing(2);
    graph.nodes.at(2).position            = { -1, 0, -2 };
    graph.nodes.at(surfaceIndex).position = { 1, rise, 2 };
    std::ranges::reverse(graph.links);

    std::vector<ClearanceConflict> conflicts
        = sewerConflicts(graph, classes(), { { wasteLink, smallDiameter }, { rainLink, largeDiameter } }, requiredGap);
    ASSERT_EQ(conflicts.size(), 1U);
    EXPECT_EQ(conflicts.front().first, 10U);
    EXPECT_NEAR(conflicts.front().gap, std::sqrt(2.) - 1, 1e-12);
}

/// @brief Limit an enabled main by valve opening, damage and unreserved stock.
/// @details Existing withdrawals have priority and no opening volume can be spent twice.
TEST(LiftGrants, Limits)
{
    constexpr double opening = 0.25;
    constexpr int withdrawal = 6;

    HydraulicNetwork network    = well(lift());
    HydraulicCommands commands  = powered();
    commands.openings[liftLink] = opening;
    EXPECT_EQ(network.step(commands).flow.at(liftLink).accepted, 1);
    commands.conditions[liftLink] = { .leakRate = 0, .failed = true };
    EXPECT_EQ(network.step(commands).flow.at(liftLink).block, UtilityBlock::Failed);
    commands.conditions[liftLink] = { };
    commands.openings[liftLink]   = 1;
    commands.demand[1]            = withdrawal;
    EXPECT_EQ(network.step(commands).flow.at(liftLink).accepted, 1);
    EXPECT_EQ(network.stock(1), 0);
    EXPECT_FALSE(network.step(powered()).liftRunning.at(liftLink));
}

/// @brief Require malformed or overflowing collector inputs to fail explicitly.
/// @details Restoring the rate permits a direct terminal load and a stranded service.
TEST(CollectorBalance, InputLimits)
{
    constexpr int unmatchedFlow = 4;
    constexpr double maximum    = std::numeric_limits<double>::max();
    EXPECT_THROW(collectLoads({ { "a", "x", maximum }, { "b", "y", maximum } }, { }, { "x" }), std::overflow_error);
    EXPECT_THROW(collectLoads({ { "a", "x", -1 } }, { }, { "x" }), std::invalid_argument);
    EXPECT_THROW(collectLoads({ }, { { "p", "a", "b", 1 }, { "p", "b", "x", 2 } }, { "x" }), std::invalid_argument);

    CollectorStudy result = collectLoads(
        { { .key = "a", .access = "x", .flow = 2 }, { .key = "b", .access = "y", .flow = unmatchedFlow } }, { },
        { "x" });
    EXPECT_EQ(result.received.at("x"), 2);
    EXPECT_EQ(result.unmatched, unmatchedFlow);
}

}
