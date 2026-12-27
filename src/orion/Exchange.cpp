#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <orion/Exchange.h>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace orion {
namespace {
constexpr unsigned maximumIterations = 64; ///< Hard limit for one interval.
/// @brief Reject an invalid declaration.
/// @details No script can run during admission.
/// @param valid Required invariant.
void admit(bool valid)
{
    if (!valid) {
        throw std::invalid_argument("Invalid exchange declaration");
    }
}

/// @brief Validate a producer contract.
/// @details The trial supports one exact scale per kind.
/// @param port Declared output.
void checkPort(const ExchangePort& port)
{
    admit((port.from < port.until) && (port.tolerance == 0));
    admit(port.missing == ExchangeMissing::Reject);
    admit((port.sign == ExchangeSign::Forward) || (port.sign == ExchangeSign::Reverse));
    if (port.kind == ExchangeKind::Power) {
        admit((port.support == ExchangeSupport::Instant) && (port.rule == ExchangeRule::Hold));
        admit(port.unit == ExchangeUnit::Watt);
        return;
    }
    admit((port.support == ExchangeSupport::Interval) && (port.rule == ExchangeRule::Integrated));
    const bool energy = (port.kind == ExchangeKind::Energy) && (port.unit == ExchangeUnit::Joule);
    const bool volume = (port.kind == ExchangeKind::Volume) && (port.unit == ExchangeUnit::Microlitre);
    admit(energy || volume);
}

/// @brief Validate a local stock movement.
/// @details A private stock uses the declared output scale.
/// @param member Stock owner.
/// @param key Optional debit or credit field.
void checkStock(const Participant& member, const std::string& key)
{
    if (!key.empty()) {
        admit(member.writes.contains(key));
        admit(member.writes.at(key).support == ExchangeSupport::Interval);
    }
}

/// @brief Collect the unique writers.
/// @details Reject duplicate phases and missing scripts.
/// @param plan Group under review.
/// @param state Initial private and published values.
/// @return Output contracts.
ExchangePorts collect(const ExchangePlan& plan, ExchangeState& state)
{
    ExchangePorts ports;
    std::set<unsigned> phases;
    for (const Participant& member : plan.members) {
        admit(!member.name.empty() && (member.respond != nullptr));
        admit(phases.insert(member.phase).second && !member.writes.empty());
        admit((member.initial >= 0) && state.values.emplace(member.name, member.initial).second);
        admit(member.debit.empty() || member.credit.empty());
        checkStock(member, member.debit);
        checkStock(member, member.credit);
        state.streams.try_emplace(member.name, member.stream.value_or(member.phase));
        for (const auto& [key, port] : member.writes) {
            admit(!key.empty() && ports.emplace(key, port).second);
            checkPort(port);
            state.fields.emplace(key, 0);
        }
    }
    return ports;
}

/// @brief Validate reads and locate feedback.
/// @details A later producer supplies its previous estimate.
/// @param plan Participants in phase order.
/// @param ports Checked outputs.
/// @return Feedback fields to compare.
std::vector<std::string> connections(const ExchangePlan& plan, const ExchangePorts& ports)
{
    std::set<std::string> ready;
    std::vector<std::string> result;
    for (const Participant& member : plan.members) {
        for (const auto& [key, port] : member.reads) {
            admit(ports.contains(key) && (ports.at(key) == port));
            if (!ready.contains(key)) {
                admit(plan.limit > 0);
                result.push_back(key);
            }
        }
        for (const auto& [key, port] : member.writes) {
            ready.insert(key);
        }
    }
    return result;
}

/// @brief Require compatible integrated entries.
/// @details Each field occurs at most once per equation.
/// @param account Balance equation.
/// @param ports Declared fields.
void checkBalance(const ExchangeBalance& account, const ExchangePorts& ports)
{
    admit(!account.supplied.empty() && !account.used.empty());
    std::set<std::string> seen;
    std::vector<std::string> entries = account.supplied;
    entries.insert(entries.end(), account.used.begin(), account.used.end());
    for (const std::string& key : entries) {
        admit(ports.contains(key) && seen.insert(key).second);
        admit(ports.at(key).support == ExchangeSupport::Interval);
        admit(ports.at(key) == ports.at(entries.front()));
    }
}

/// @brief Check a direct transfer between two private stocks.
/// @details Only a single matching debit and credit can describe this transfer.
/// @param account Typed equation with distinct field keys.
/// @param debits Declared source fields.
/// @param credits Destination fields and their input contracts.
void checkTransfer(const ExchangeBalance& account, const std::set<std::string>& debits,
    const std::map<std::string, ExchangePorts>& credits)
{
    for (const std::string& key : account.supplied) {
        admit(!credits.contains(key));
        if (debits.contains(key)) {
            admit((account.supplied.size() == 1) && (account.used.size() == 1));
            admit(credits.contains(account.used.front()));
            admit(credits.at(account.used.front()).contains(key));
        }
    }
    for (const std::string& key : account.used) {
        admit(!debits.contains(key));
        if (credits.contains(key)) {
            admit((account.supplied.size() == 1) && debits.contains(account.supplied.front()));
        }
    }
}

/// @brief Require a complete set of directed legs.
/// @details A conversion output can supply the next account once. Instant samples carry no stock.
/// @param plan Candidate participant contracts.
/// @param ports Unique output declarations.
void checkCoverage(const ExchangePlan& plan, const ExchangePorts& ports)
{
    std::set<std::string> debits;
    std::map<std::string, ExchangePorts> credits;
    for (const Participant& member : plan.members) {
        if (!member.debit.empty()) {
            debits.insert(member.debit);
        }
        if (!member.credit.empty()) {
            credits.emplace(member.credit, member.reads);
        }
    }
    std::set<std::string> supplied;
    std::set<std::string> used;
    for (const ExchangeBalance& account : plan.balances) {
        checkBalance(account, ports);
        checkTransfer(account, debits, credits);
        for (const std::string& key : account.supplied) {
            admit(supplied.insert(key).second);
        }
        for (const std::string& key : account.used) {
            admit(used.insert(key).second);
        }
    }
    for (const auto& [key, port] : ports) {
        admit((port.support == ExchangeSupport::Instant) || supplied.contains(key) || used.contains(key));
    }
}

/// @brief Check interval coverage.
/// @details A producer and all its readers have identical validity.
/// @param port Output contract.
/// @param input Requested span.
/// @return True when the entire span is available.
bool covers(const ExchangePort& port, const ExchangeInput& input)
{
    return (port.from <= input.begin) && (input.end <= port.until);
}

/// @brief Validate a private closing stock.
/// @details Subtraction of ordered nonnegative values cannot overflow.
/// @param member Local accounting rule.
/// @param input Opening state.
/// @param reply Proposed closing state.
/// @return True when the local account closes.
bool balanced(const Participant& member, const ExchangeInput& input, const ExchangeReply& reply)
{
    if (!member.debit.empty()) {
        return (input.opening - reply.next) == reply.outputs.at(member.debit);
    }
    if (!member.credit.empty()) {
        return (reply.next - input.opening) == reply.outputs.at(member.credit);
    }
    return true;
}

/// @brief Check a stored first interval against one owner.
/// @details Require full port coverage and exact movement from the initial stock.
/// @param member Installed owner and initial conditions.
/// @param saved Candidate exchange.
void validateSnapshot(const Participant& member, const ExchangeState& saved)
{
    admit(saved.values.contains(member.name));
    const std::int64_t next = saved.values.at(member.name);
    admit(next >= 0);
    ExchangeInput input;
    input.end     = saved.clock;
    input.opening = member.initial;
    for (const auto& [key, port] : member.writes) {
        admit(saved.fields.contains(key) && (saved.fields.at(key) >= 0) && covers(port, input));
    }
    const ExchangeReply reply { .outputs = saved.fields, .next = next, .effect = { } };
    admit(balanced(member, input, reply));
}

/// @brief Check a response before it enters the candidate.
/// @details Validate all field keys and the local balance.
/// @param member Admitted owner.
/// @param candidate Staged values.
/// @param input Opening data.
/// @param reply Script result.
/// @return Local result before group reconciliation.
ExchangeStatus applyReply(
    const Participant& member, ExchangeState& candidate, const ExchangeInput& input, const ExchangeReply& reply)
{
    if ((reply.outputs.size() != member.writes.size()) || (reply.next < 0)) {
        return ExchangeStatus::Invalid;
    }
    for (const auto& [key, value] : reply.outputs) {
        if (!member.writes.contains(key) || (value < 0)) {
            return ExchangeStatus::Invalid;
        }
        candidate.fields.at(key) = value;
    }
    if (!balanced(member, input, reply)) {
        return ExchangeStatus::Imbalance;
    }
    candidate.values.at(member.name) = reply.next;
    if (!reply.effect.empty()) {
        candidate.effects.push_back(reply.effect);
    }
    return ExchangeStatus::Published;
}

/// @brief Evaluate a role in private storage.
/// @details Each iteration consumes one speculative random draw per role.
/// @param member Admitted role.
/// @param candidate Unpublished state.
/// @param input Interval and event subset.
/// @param scripts Optional replacements.
/// @return Invalid, unavailable, imbalance or a successful local stage.
ExchangeStatus stage(
    const Participant& member, ExchangeState& candidate, ExchangeInput input, const ExchangeScripts& scripts)
{
    const ExchangeScript script = scripts.contains(member.name) ? scripts.at(member.name) : member.respond;
    if (script == nullptr) {
        return ExchangeStatus::Unavailable;
    }
    for (const auto& [key, port] : member.writes) {
        if (!covers(port, input)) {
            return ExchangeStatus::Unavailable;
        }
    }
    for (const auto& [key, port] : member.reads) {
        input.reads.emplace(key, candidate.fields.at(key));
    }
    input.opening             = candidate.values.at(member.name);
    input.draw                = candidate.streams.at(member.name)();
    const ExchangeReply reply = script(input);
    return applyReply(member, candidate, input, reply);
}

/// @brief Add one side of an account.
/// @details All entries are nonnegative. Overflow rejects the candidate.
/// @param keys Declared terms.
/// @param values Checked amounts.
/// @return Total or a negative error code.
std::int64_t total(const std::vector<std::string>& keys, const ExchangeValues& values)
{
    std::int64_t sum = 0;
    for (const std::string& key : keys) {
        const std::int64_t value = values.at(key);
        if (value > (std::numeric_limits<std::int64_t>::max() - sum)) {
            return -1;
        }
        sum += value;
    }
    return sum;
}

/// @brief Stage all roles and reconcile exact accounts.
/// @details Events at the closing boundary belong to the next interval.
/// @param plan Admitted group.
/// @param candidate Independent baseline copy.
/// @param end Proposed end in milliseconds.
/// @param scripts Optional replacements.
/// @return Result before the feedback check.
ExchangeStatus runTrial(
    const ExchangePlan& plan, ExchangeState& candidate, std::uint64_t end, const ExchangeScripts& scripts)
{
    ExchangeInput input;
    input.begin     = candidate.clock;
    input.end       = end;
    candidate.clock = end;
    ++candidate.revision;
    for (const auto& [key, instant] : candidate.pending) {
        if (instant < end) {
            input.events.emplace(key, instant);
        }
    }
    for (const auto& [key, instant] : input.events) {
        candidate.pending.erase(key);
        candidate.events.emplace(key, instant);
    }
    for (const Participant& member : plan.members) {
        const ExchangeStatus result = stage(member, candidate, input, scripts);
        if (result != ExchangeStatus::Published) {
            return result;
        }
    }
    for (const ExchangeBalance& account : plan.balances) {
        const std::int64_t supplied = total(account.supplied, candidate.fields);
        if ((supplied < 0) || (supplied != total(account.used, candidate.fields))) {
            return ExchangeStatus::Imbalance;
        }
    }
    return ExchangeStatus::Published;
}
}

bool ExchangePort::operator==(const ExchangePort& other) const
{
    return std::tie(kind, unit, support, rule, sign, missing, from, until, tolerance)
        == std::tie(other.kind, other.unit, other.support, other.rule, other.sign, other.missing, other.from,
            other.until, other.tolerance);
}

bool ExchangeState::operator==(const ExchangeState& other) const
{
    return std::tie(clock, revision, fields, values, pending, events, streams, effects)
        == std::tie(other.clock, other.revision, other.fields, other.values, other.pending, other.events, other.streams,
            other.effects);
}

Exchange::Exchange(ExchangePlan plan)
    : contract(std::move(plan))
{
    admit(!contract.members.empty() && (contract.limit <= maximumIterations));
    std::ranges::sort(contract.members, { }, &Participant::phase);
    const ExchangePorts ports = collect(contract, baseline);
    feedback                  = connections(contract, ports);
    checkCoverage(contract, ports);
    for (const auto& [key, instant] : contract.events) {
        admit(!key.empty());
    }
    baseline.pending = contract.events;
}

Exchange::Exchange(ExchangePlan plan, ExchangeState saved)
    : Exchange(std::move(plan))
{
    admit((saved.revision == 1) && (saved.clock > 0));
    admit((saved.fields.size() == baseline.fields.size()) && (saved.values.size() == baseline.values.size()));
    ExchangeEvents consumed;
    ExchangeEvents pending;
    for (const auto& [key, instant] : contract.events) {
        (instant < saved.clock ? consumed : pending).emplace(key, instant);
    }
    admit((saved.events == consumed) && (saved.pending == pending));
    for (const Participant& member : contract.members) {
        validateSnapshot(member, saved);
        baseline.streams.at(member.name).discard(1);
    }
    admit(baseline.streams == saved.streams);
    for (const ExchangeBalance& account : contract.balances) {
        const std::int64_t supplied = total(account.supplied, saved.fields);
        admit((supplied >= 0) && (supplied == total(account.used, saved.fields)));
    }
    baseline = std::move(saved);
}

ExchangeStatus Exchange::advance(std::uint64_t begin, std::uint64_t end, const ExchangeScripts& scripts)
{
    gap = end > baseline.clock ? end - baseline.clock : 0;
    if ((begin != baseline.clock) || (end <= begin)) {
        return ExchangeStatus::Stale;
    }
    for (const auto& [key, script] : scripts) {
        if (!baseline.values.contains(key)) {
            return ExchangeStatus::Invalid;
        }
    }
    ExchangeValues estimate = baseline.fields;
    const unsigned limit    = std::max(1U, contract.limit);
    for (unsigned iteration = 0; iteration < limit; ++iteration) {
        ExchangeState candidate     = baseline;
        candidate.fields            = estimate;
        const ExchangeStatus result = runTrial(contract, candidate, end, scripts);
        if (result != ExchangeStatus::Published) {
            return result;
        }
        const auto stable
            = [&candidate, &estimate](const std::string& key) { return estimate.at(key) == candidate.fields.at(key); };
        if (std::ranges::all_of(feedback, stable)) {
            std::swap(baseline, candidate);
            gap = 0;
            return ExchangeStatus::Published;
        }
        estimate = std::move(candidate.fields);
    }
    return ExchangeStatus::Unconverged;
}

const ExchangeState& Exchange::state() const
{
    return baseline;
}

std::uint64_t Exchange::age() const
{
    return gap;
}
}
