#include "orion/Hydraulics.h"
#include "orion/Sewer.h"
#include "orion/World.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/gtc/type_ptr.hpp>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <orion/Collection.h>
#include <orion/Utility.h>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace orion::wastewater {
namespace {
/// @brief Check one declaration before publication.
/// @details Throws invalid_argument on violation.
/// @param valid Required condition.
/// @param message Diagnostic.
void require(bool valid, const char* message)
{
    if (!valid) {
        throw std::invalid_argument(message);
    }
}
/// @brief Test a sanitary class.
/// @details Surface-only routes cannot receive sewage.
/// @param classes Project keys.
/// @param fluid Requested class.
/// @return Whether the class is sanitary.
bool sanitary(const SewerClasses& classes, const std::string& fluid)
{
    return (fluid == classes.foul) || (fluid == classes.combined);
}
/// @brief Check and index all alternatives.
/// @details Reject bad costs even on disabled reaches.
/// @param network Source map, which must outlive the index.
/// @return Stable link order with borrowed records.
std::map<Id, const CollectorArc*> indexArcs(const CollectorMap& network)
{
    network.classes.validate();
    std::map<Id, const CollectorArc*> arcs;
    for (const CollectorArc& arc : network.arcs) {
        require((arc.from != arc.to) && std::isfinite(arc.cost) && (arc.cost >= 0) && arcs.emplace(arc.id, &arc).second,
            "Invalid collector arc");
        require(
            sanitary(network.classes, arc.fluid) || (arc.fluid == network.classes.surface), "Unknown corridor class");
    }
    for (const auto& [identifier, fluid] : network.terminals) {
        require(sanitary(network.classes, fluid) || (fluid == network.classes.surface), "Unknown terminal class");
    }
    return arcs;
}

/// @brief Eligible arcs.
/// @details Keep permitted downstream links of the requested class.
/// @param network Network under evaluation.
/// @param fluid Input fluid.
/// @param upstream Input upstream.
/// @return Outgoing arcs borrowing the collector network.
std::map<Id, std::vector<const CollectorArc*>> eligibleArcs(
    const CollectorMap& network, const std::string& fluid, const std::set<Id>& upstream)
{
    std::map<Id, std::vector<const CollectorArc*>> outgoing;
    for (const auto& [identifier, arc] : indexArcs(network)) {
        if (arc->permitted && (arc->fluid == fluid) && !upstream.contains(arc->to)) {
            outgoing[arc->from].push_back(arc);
        }
    }
    return outgoing;
}

/// @brief Relax the outgoing arcs of a settled node.
/// @details Replace longer routes and reject nonfinite costs before publication.
/// @param arcs Eligible arcs from this node.
/// @param cost Settled path cost.
/// @param frontier Pending visits in cost order.
/// @param best Lowest cost for each visited node.
/// @param previous Arc that supplied each lowest cost.
void relaxArcs(const std::vector<const CollectorArc*>& arcs, double cost, std::set<std::pair<double, Id>>& frontier,
    std::map<Id, double>& best, std::map<Id, const CollectorArc*>& previous)
{
    for (const CollectorArc* arc : arcs) {
        double candidate = cost + arc->cost;
        if (!std::isfinite(candidate)) {
            throw std::overflow_error("Collector cost overflow");
        }
        decltype(best.begin()) found = best.find(arc->to);
        if (found != best.end()) {
            if (found->second <= candidate) {
                continue;
            }
            frontier.erase({ found->second, arc->to });
        }
        best[arc->to]     = candidate;
        previous[arc->to] = arc;
        frontier.emplace(candidate, arc->to);
    }
}
}
}

namespace orion {
using wastewater::eligibleArcs;
using wastewater::indexArcs;
using wastewater::relaxArcs;
using wastewater::require;
using wastewater::sanitary;

CollectorExtension extendCollector(
    const CollectorMap& network, Id start, const std::string& fluid, size_t limit, const std::set<Id>& upstream)
{
    require(static_cast<bool>(limit) && sanitary(network.classes, fluid) && !upstream.contains(start),
        "Invalid collector search");
    std::map<Id, std::vector<const CollectorArc*>> outgoing = eligibleArcs(network, fluid, upstream);
    CollectorExtension result;
    std::set<std::pair<double, Id>> frontier { { 0, start } };
    std::map<Id, double> best { { start, 0 } };
    std::map<Id, const CollectorArc*> previous;
    while (!frontier.empty()) {
        if (result.settled == limit) {
            result.status = ExtensionStatus::Exhausted;
            return result;
        }
        auto [cost, node] = *frontier.begin();
        frontier.erase(frontier.begin());
        ++result.settled;
        if (network.terminals.contains(node)) {
            if (network.terminals.at(node) != fluid) {
                continue;
            }
            result.status   = ExtensionStatus::Complete;
            result.terminal = node;
            result.cost     = cost;
            while (node != start) {
                const CollectorArc& arc = *previous.at(node);
                result.path.push_back(arc.id);
                node = arc.from;
            }
            std::ranges::reverse(result.path);
            return result;
        }
        relaxArcs(outgoing[node], cost, frontier, best, previous);
    }
    return result;
}
namespace {
/// @brief Construct an isolated rising-main trial.
/// @details Hydraulic validation enforces level, design head, rating, class and power constraints. Only committed
/// admissions later debit the real well.
/// @param origin Validated path with a proposed station.
/// @param receiver Immediate downstream junction.
/// @param opening Current stock in microlitres.
/// @param latch Previously dispatched level command, when present.
/// @param duty Permit operation this tick.
/// @return Disposable two-port hydraulic network.
HydraulicNetwork liftTrial(
    const CollectionOrigin& origin, Id receiver, Microlitres opening, std::optional<bool> latch, bool duty)
{
    if (!origin.lift) {
        throw std::invalid_argument("Missing transfer station");
    }
    const TransferStation& lift = *origin.lift;
    UtilityNode well            = origin.store;
    well.initial                = opening;

    UtilityNode sink { .id = receiver,
        .position          = lift.outlet,
        .service           = well.service,
        .initial           = 0,
        .capacity          = std::numeric_limits<Microlitres>::max(),
        .fluid             = well.fluid };
    Id link          = origin.path.front();
    PipeProfile pipe = lift.pipe;
    if (latch) {
        if (!pipe.rising) {
            throw std::invalid_argument("Missing rising main");
        }
        pipe.rising->running = *latch;
    }
    pipe.pump.enabled = pipe.pump.enabled && duty;
    return HydraulicNetwork(
        { .nodes = { well, sink }, .links = { { .id = link, .from = well.id, .to = receiver, .bends = { } } } },
        { { well.id, { .base = *std::next(glm::value_ptr(well.position)) } },
            { receiver, { .base = *std::next(glm::value_ptr(sink.position)) } } },
        { { link, pipe } });
}

/// @brief Validate collector lift.
/// @details Exercise the configured station against the receiving network.
/// @param origin Reference origin.
/// @param network Network under evaluation.
/// @param arcs Input arcs.
void validateCollectorLift(
    const CollectionOrigin& origin, const CollectorMap& network, const std::map<Id, const CollectorArc*>& arcs)
{
    if (origin.lift) {
        const TransferStation& lift = origin.lift.value();
        if (!lift.pipe.rising) {
            throw std::invalid_argument("Ineligible transfer station");
        }
        require(
            lift.site && lift.receiver && !origin.path.empty() && (orion::exactEqual(lift.pipe.condition.leakRate, 0)),
            "Ineligible transfer station");
        const SewerClasses& classes = lift.pipe.rising->classes;
        require((classes.foul == network.classes.foul) && (classes.combined == network.classes.combined)
                && (classes.surface == network.classes.surface),
            "Inconsistent transfer classes");
        const HydraulicNetwork trial
            = liftTrial(origin, arcs.at(origin.path.front())->to, origin.store.initial, { }, true);
        require(trial.stock(origin.store.id) == origin.store.initial, "Incorrect lift stock");
    }
}

/// @brief Resolve a complete path in the declared class.
/// @details Intermediate terminals, cycles and unpermitted links are invalid.
/// @param plan Shared graph and equipment.
/// @param origin One store with a fixed route.
/// @param arcs Index borrowed from the plan.
/// @return Admitted terminal identity.
Id destination(
    const CollectionPlan& plan, const CollectionOrigin& origin, const std::map<Id, const CollectorArc*>& arcs)
{
    const CollectorMap& network = plan.network;
    const std::string& fluid    = origin.store.fluidClass();
    require(sanitary(network.classes, fluid), "Non-sanitary collection origin");
    const UtilityNetwork source({ .nodes = { origin.store }, .links = { } });
    Id node = source.node(origin.store.id).id;
    std::set<Id> visited { node };
    for (Id link : origin.path) {
        require(arcs.contains(link) && !network.terminals.contains(node), "Incomplete collector route");
        const CollectorArc& arc = *arcs.at(link);
        require(arc.permitted && (arc.from == node) && (arc.fluid == fluid) && visited.insert(arc.to).second,
            "Invalid collector route");
        node = arc.to;
    }
    require(network.terminals.contains(node) && (network.terminals.at(node) == fluid), "Ineligible collector terminal");
    if (origin.relief) {
        require(plan.outlets.contains(*origin.relief) && (plan.outlets.at(*origin.relief).fluid == fluid),
            "Incompatible sewer surcharge");
    }
    validateCollectorLift(origin, network, arcs);
    return node;
}
}

CollectionSession::CollectionSession(CollectionPlan plan)
    : m_plan(std::move(plan))
{
    std::map<Id, const CollectorArc*> arcs = indexArcs(m_plan.network);
    for (const auto& [identifier, outlet] : m_plan.outlets) {
        require(sanitary(m_plan.network.classes, outlet.fluid) && (outlet.amount >= 0), "Invalid collection relief");
    }
    std::map<Id, size_t> uses;
    for (const auto& [identifier, origin] : m_plan.origins) {
        for (Id link : origin.path) {
            ++uses[link];
        }
    }
    for (const auto& [identifier, origin] : m_plan.origins) {
        m_terminals[identifier] = destination(m_plan, origin, arcs);
        if (origin.lift) {
            require(uses.at(origin.path.front()) == 1, "Shared path bypasses rising main controls");
            m_receivers[identifier] = arcs.at(origin.path.front())->to;
        }
    }
    for (const auto& [identifier, arc] : arcs) {
        m_links.insert(identifier);
    }
}
namespace {
/// @brief Check collection budgets.
/// @details Reject unknown or negative allowances and initialise receiver totals.
/// @param input Values supplied for the current operation.
/// @param links Input links.
/// @param plan Configuration and topology for this operation.
/// @param next Updated next.
void checkCollectionBudgets(
    const CollectionInput& input, const std::set<Id>& links, const CollectionPlan& plan, CollectionSlot& next)
{
    for (const auto& [identifier, amount] : input.links) {
        require(links.contains(identifier) && (amount >= 0), "Invalid collector link budget");
    }
    for (const auto& [identifier, amount] : input.terminals) {
        require(plan.network.terminals.contains(identifier) && (amount >= 0), "Invalid collection receiver budget");
        next.received[identifier] = 0;
    }
}

/// @brief Check collection inflows.
/// @details Validate fluid classes, overflow space and duty identifiers.
/// @param input Values supplied for the current operation.
/// @param plan Configuration and topology for this operation.
/// @param receivers Input receivers.
/// @param next Updated next.
void checkCollectionInflows(
    const CollectionInput& input, const CollectionPlan& plan, const std::map<Id, Id>& receivers, CollectionSlot& next)
{
    for (const auto& [identifier, volume] : input.incoming) {
        require(plan.origins.contains(identifier) && (volume.amount >= 0)
                && (volume.fluid == plan.origins.at(identifier).store.fluidClass()),
            "Invalid incoming sewage");
    }
    for (const auto& [identifier, room] : input.outletRoom) {
        require(plan.outlets.contains(identifier) && (room >= 0), "Invalid relief room");
    }
    for (Id identifier : input.offDuty) {
        require(receivers.contains(identifier), "Unknown transfer duty");
    }
    for (const auto& [identifier, outlet] : plan.outlets) {
        next.surcharge[identifier] = 0;
    }
}

/// @brief Reserve collection path.
/// @details Only deduct the volume admitted at every link and terminal.
/// @param input Values supplied for the current operation.
/// @param balance Second operand.
/// @param next Updated next.
/// @param offer Input offer.
/// @param origin Reference origin.
void reserveCollectionPath(const CollectionInput& input, CollectionBalance& balance, CollectionSlot& next,
    const Microlitres& offer, const CollectionOrigin& origin)
{
    require(input.terminals.contains(balance.terminal), "Missing receiver limit");
    Microlitres& remaining = next.remainingTerminals.at(balance.terminal);
    balance.admitted       = std::min(offer, remaining);
    for (Id link : origin.path) {
        require(input.links.contains(link), "Missing collector limit");
        balance.admitted = std::min(balance.admitted, next.remainingLinks.at(link));
    }
    // Reserve only the end-to-end grant. A later bottleneck cannot consume earlier capacity.
    for (Id link : origin.path) {
        next.remainingLinks.at(link) -= balance.admitted;
    }
    remaining -= balance.admitted;
    next.received.at(balance.terminal) += balance.admitted;
    balance.excess = offer - balance.admitted;
}

/// @brief Store incoming flow and route permitted relief.
/// @details Update only the pending slot and respect each shared outlet limit.
/// @param origin Storage and relief configuration.
/// @param input Tick inflows and available outlet space.
/// @param next Pending balances and outlet allocations.
/// @param plan Validated network limits.
/// @param identifier Collection key for the inflow.
void storeInflows(Id identifier, const CollectionOrigin& origin, const CollectionInput& input, CollectionSlot& next,
    const CollectionPlan& plan)
{
    CollectionBalance& balance = next.balances.at(identifier);
    balance.closing            = balance.opening - balance.admitted;
    if (input.incoming.contains(identifier)) {
        balance.incoming = input.incoming.at(identifier).amount;
    }
    Microlitres stored = std::min(balance.incoming, origin.store.capacity - balance.closing);
    balance.closing += stored;
    balance.rejected = balance.incoming - stored;
    if (origin.relief) {
        Microlitres& routed = next.surcharge.at(*origin.relief);
        Microlitres limit   = plan.outlets.at(*origin.relief).amount;
        if (input.outletRoom.contains(*origin.relief)) {
            limit = std::min(limit, input.outletRoom.at(*origin.relief));
        }
        balance.surcharged = std::min(balance.rejected, limit - routed);
        routed += balance.surcharged;
        balance.rejected -= balance.surcharged;
    }
}
}
const CollectionSlot& CollectionSession::step(const CollectionInput& input)
{
    if (m_last.tick == std::numeric_limits<std::uint64_t>::max()) {
        throw std::overflow_error("Collection tick overflow");
    }
    CollectionSlot next;
    next.tick               = m_last.tick + 1;
    next.remainingLinks     = input.links;
    next.remainingTerminals = input.terminals;
    checkCollectionBudgets(input, m_links, m_plan, next);
    checkCollectionInflows(input, m_plan, m_receivers, next);
    for (const auto& [identifier, origin] : m_plan.origins) {
        CollectionBalance& balance = next.balances[identifier];
        balance.fluid              = origin.store.fluidClass();
        balance.terminal           = m_terminals.at(identifier);
        balance.opening
            = static_cast<bool>(m_last.tick) ? m_last.balances.at(identifier).closing : origin.store.initial;
        Microlitres offer = balance.opening;
        if (origin.lift) {
            std::optional<bool> latch
                = static_cast<bool>(m_last.tick) ? m_last.balances.at(identifier).levelCall : std::nullopt;
            HydraulicNetwork trial = liftTrial(
                origin, m_receivers.at(identifier), balance.opening, latch, !input.offDuty.contains(identifier));
            HydraulicCommands commands;
            commands.power                = input.power;
            const HydraulicResult& result = trial.step(commands);
            Id link                       = origin.path.front();
            balance.levelCall             = result.liftRunning.at(link);
            offer                         = result.flow.at(link).accepted;
        }
        balance.blocked = balance.opening - offer;
        reserveCollectionPath(input, balance, next, offer, origin);
        storeInflows(identifier, origin, input, next, m_plan);
    }
    m_last = std::move(next);
    return m_last;
}
}
