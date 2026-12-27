#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <orion/Identity.h>
#include <orion/Residency.h>
#include <orion/World.h>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace orion {
namespace {
constexpr std::uint64_t last = std::numeric_limits<std::uint64_t>::max(); ///< Final ordinal.
/// @brief Check a declaration.
/// @details Reject malformed records before publication.
/// @param condition Required property.
void requireRecord(bool condition)
{
    if (!condition) {
        throw std::invalid_argument("Invalid regional scope or ownership record");
    }
}

/// @brief Check snapshot metadata.
/// @details Local compact handles are outside this index.
/// @param scope Requested spatial coverage.
void checkScope(const RegionScope& scope)
{
    requireRecord(!scope.region.empty() && !scope.form.empty() && (scope.revision > 0));
}

/// @brief Check stored object data.
/// @details Absence and failure are query outcomes only.
/// @param key Persistent identity.
/// @param state Known status.
void checkEntry(const std::string& key, Residency state)
{
    requireRecord(validObject(key));
    requireRecord((state == Residency::Resident) || (state == Residency::Unloaded) || (state == Residency::Retired));
}
}

bool RegionScope::operator==(const RegionScope& other) const
{
    return std::tie(region, form, revision, complete)
        == std::tie(other.region, other.form, other.revision, other.complete);
}

void RegionIndex::publish(const std::string& object, Residency status, bool complete)
{
    checkScope(scope);
    requireRecord(validObject(object));
    if (scope.revision == last) {
        throw std::overflow_error("Partition revision exhausted");
    }
    if ((status == Residency::Absent) || (status == Residency::Unknown)) {
        requireRecord(complete == (status == Residency::Absent));
        entries.erase(object);
    } else if (status != Residency::Unavailable) {
        checkEntry(object, status);
        entries.insert_or_assign(object, status);
    } else {
        // A storage failure retains the last known records.
    }
    ++scope.revision;
    scope.complete = complete;
    available      = status != Residency::Unavailable;
}

Residency RegionIndex::lookup(const std::string& object) const
{
    checkScope(scope);
    requireRecord(validObject(object));
    if (!available) {
        return Residency::Unavailable;
    }
    if (!entries.contains(object)) {
        return scope.complete ? Residency::Absent : Residency::Unknown;
    }
    checkEntry(object, entries.at(object));
    return entries.at(object);
}

RegionPage RegionIndex::page(std::size_t limit, const std::optional<RegionCursor>& cursor) const
{
    checkScope(scope);
    requireRecord(limit > 0);
    RegionPage result;
    result.scope     = scope;
    result.available = available;
    if (cursor) {
        requireRecord(cursor->scope == scope);
    }
    if (!available) {
        return result;
    }
    decltype(entries.begin()) position = entries.begin();
    if (cursor) {
        requireRecord(entries.contains(cursor->after));
        position = entries.upper_bound(cursor->after);
    }
    while ((position != entries.end()) && (result.entries.size() < limit)) {
        checkEntry(position->first, position->second);
        result.entries.insert(*position);
        ++position;
    }
    if (position != entries.end()) {
        result.next = RegionCursor { .scope = scope, .after = result.entries.rbegin()->first };
    }
    return result;
}

LocalPage localPage(const World& world, Id after, std::size_t limit)
{
    requireRecord(limit > 0);
    LocalPage result;
    decltype(world.entities().begin()) position = world.entities().upper_bound(after);
    while ((position != world.entities().end()) && (result.ids.size() < limit)) {
        result.ids.push_back(position->first);
        ++position;
    }
    result.more = position != world.entities().end();
    return result;
}

bool OwnedRecord::operator==(const OwnedRecord& other) const
{
    return std::tie(object, owner, epoch, revision, boundary, value, pending)
        == std::tie(other.object, other.owner, other.epoch, other.revision, other.boundary, other.value, other.pending);
}

bool Replica::valid(std::uint64_t revision, std::uint64_t instant) const
{
    return (snapshot.revision == revision) && (snapshot.boundary <= instant) && (instant < until);
}

Authority::Authority(OwnedRecord initial)
    : active(std::move(initial))
{
    requireRecord(validObject(active.object) && !active.owner.empty());
    requireRecord((active.epoch > 0) && (active.revision > 0));
    for (const auto& [key, due] : active.pending) {
        requireRecord(!key.empty() && (due >= active.boundary));
    }
}

const OwnedRecord& Authority::record() const
{
    return active;
}

Replica Authority::replica(std::uint64_t until) const
{
    requireRecord(until > active.boundary);
    return { .snapshot = active, .until = until };
}

OwnedRecord Authority::prepare(const std::string& target, std::uint64_t boundary) const
{
    requireRecord(!target.empty() && (target != active.owner));
    requireRecord((boundary >= active.boundary) && (active.epoch < last) && (active.revision < last));
    for (const auto& [key, due] : active.pending) {
        requireRecord(due >= boundary);
    }
    OwnedRecord candidate = active;
    candidate.owner       = target;
    candidate.boundary    = boundary;
    ++candidate.epoch;
    ++candidate.revision;
    return candidate;
}

bool Authority::commit(OwnedRecord candidate)
{
    try {
        if (candidate == prepare(candidate.owner, candidate.boundary)) {
            std::swap(active, candidate);
            return true;
        }
    } catch (const std::invalid_argument&) {
        return false;
    }
    return false;
}

bool Authority::commitResident(OwnedRecord candidate, const RegionIndex& index, const RegionScope& selected)
{
    return (index.scope == selected) && validObject(candidate.owner)
        && (index.lookup(candidate.owner) == Residency::Resident) && commit(std::move(candidate));
}

bool Authority::write(const std::string& owner, std::uint64_t epoch, std::int64_t value)
{
    if ((owner != active.owner) || (epoch != active.epoch) || (active.revision == last)) {
        return false;
    }
    active.value = value;
    ++active.revision;
    return true;
}

std::vector<std::string> Authority::deliver(const std::string& owner, std::uint64_t epoch, std::uint64_t boundary)
{
    if ((owner != active.owner) || (epoch != active.epoch) || (boundary < active.boundary)
        || (active.revision == last)) {
        return { };
    }
    std::vector<std::pair<std::uint64_t, std::string>> due;
    for (const auto& [key, time] : active.pending) {
        if (time <= boundary) {
            due.emplace_back(time, key);
        }
    }
    if (due.empty() && (boundary == active.boundary)) {
        return { };
    }
    std::ranges::sort(due);
    OwnedRecord next = active;
    std::vector<std::string> result;
    for (const auto& [time, key] : due) {
        next.pending.erase(key);
        result.push_back(key);
    }
    next.boundary = boundary;
    ++next.revision;
    std::swap(active, next);
    return result;
}
}
