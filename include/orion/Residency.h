#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <orion/World.h>
#include <string>
#include <vector>

namespace orion {
/// @brief Identify a regional lookup outcome.
/// @details Visibility and authority are independent of this result.
enum class Residency {
    Resident, ///< Representation available locally.
    Unloaded, ///< Persistent object outside memory.
    Retired, ///< Known deletion.
    Absent, ///< Missing from complete coverage.
    Unknown, ///< Missing from partial coverage.
    Unavailable ///< Storage failure.
};

/// @brief Identify one immutable coverage snapshot.
/// @details The data supplier must change the revision for each new result set.
struct RegionScope final {
    std::string region; ///< Spatial query key.
    std::string form; ///< Requested representation.
    std::uint64_t revision = 0; ///< Positive snapshot ordinal.
    bool complete          = false; ///< True for exhaustive coverage.
    /// @brief Compare the entire scope.
    /// @details A form change invalidates a cursor.
    /// @param other Requested scope.
    /// @return True for identical scopes.
    bool operator==(const RegionScope& other) const;
};

/// @brief Resume after a persistent object.
/// @details Valid only in the original scope.
struct RegionCursor final {
    RegionScope scope; ///< Origin of the page.
    std::string after; ///< Exclusive lower bound.
};

/// @brief Hold a bounded enumeration.
/// @details An unavailable page supplies no absence evidence.
struct RegionPage final {
    RegionScope scope; ///< Coverage and revision.
    bool available = false; ///< Storage status.
    std::map<std::string, Residency> entries; ///< Ordered records.
    std::optional<RegionCursor> next; ///< Present only for more records.
};

/// @brief Represent one published regional data set.
/// @details Store only known records. Missing keys depend on coverage.
struct RegionIndex final {
    RegionScope scope; ///< Provider declaration.
    bool available = true; ///< Current storage status.
    std::map<std::string, Residency> entries; ///< Persistent object states.
    /// @brief Publish a report and invalidate cursors from the previous revision.
    /// @details Reject invalid reports or revision overflow before changing any record.
    /// @param object Persistent object in this region.
    /// @param status New state or an explicit storage failure.
    /// @param complete True for complete regional coverage.
    void publish(const std::string& object, Residency status, bool complete);
    /// @brief Resolve one persistent object.
    /// @details Reject invalid declarations with invalid_argument.
    /// @param object Canonical object identifier.
    /// @return Explicit lookup outcome.
    Residency lookup(const std::string& object) const;
    /// @brief Enumerate in persistent key order.
    /// @details Reject a zero limit or a foreign cursor with invalid_argument.
    /// @param limit Maximum record count.
    /// @param cursor Optional continuation.
    /// @return Page with the original scope.
    RegionPage page(std::size_t limit, const std::optional<RegionCursor>& cursor = { }) const;
};

/// @brief Describe the complete local scene.
/// @details Preserve compact handle order for editor clients.
struct LocalPage final {
    std::vector<Id> ids; ///< Ordered handles.
    bool more     = false; ///< Additional resident handles.
    bool complete = true; ///< Full local scope.
};

/// @brief Enumerate the local world.
/// @details The caller retains the world until it consumes the handles.
/// @param world Editor document or Play snapshot.
/// @param after Exclusive lower bound.
/// @param limit Positive page size.
/// @return Local handles and continuation status.
LocalPage localPage(const World& world, Id after, std::size_t limit);

/// @brief Keep state and pending events under one authority.
/// @details Boundaries use elapsed milliseconds.
struct OwnedRecord final {
    std::string object; ///< Persistent subject.
    std::string owner; ///< Current partition.
    std::uint64_t epoch    = 1; ///< Writer generation.
    std::uint64_t revision = 1; ///< State generation.
    std::uint64_t boundary = 0; ///< Last committed instant.
    std::int64_t value     = 0; ///< Opaque application state.
    std::map<std::string, std::uint64_t> pending; ///< Unique events and due times.
    /// @brief Compare two transfer records.
    /// @details Include the pending queue.
    /// @param other Candidate record.
    /// @return True for an exact match.
    bool operator==(const OwnedRecord& other) const;
};

/// @brief Expose a detached read copy.
/// @details No write capability accompanies this snapshot.
struct Replica final {
    const OwnedRecord snapshot; ///< Immutable revision.
    const std::uint64_t until; ///< Exclusive expiry in milliseconds.
    /// @brief Check the observation window.
    /// @details The caller supplies the required revision.
    /// @param revision Required ordinal.
    /// @param instant Elapsed milliseconds.
    /// @return True within the labelled validity.
    bool valid(std::uint64_t revision, std::uint64_t instant) const;
};

/// @brief Serialise one persistent object's changes.
/// @details One coordinator owns this record. Discard a proposal to abort.
class Authority final {
public:
    /// @brief Admit a complete ownership record.
    /// @details Throw invalid_argument on missing or overdue data.
    /// @param initial Opening state.
    explicit Authority(OwnedRecord initial);
    /// @brief Read the committed state.
    /// @details References track later changes.
    /// @return Borrowed record.
    const OwnedRecord& record() const;
    /// @brief Make an immutable read copy.
    /// @details Reject empty intervals.
    /// @param until Exclusive end in milliseconds.
    /// @return Labelled replica.
    Replica replica(std::uint64_t until) const;
    /// @brief Prepare a transfer without publication.
    /// @details Reject stale times, skipped arrivals and exhausted counters.
    /// @param target New partition.
    /// @param boundary Transfer instant in milliseconds.
    /// @return Independent candidate.
    OwnedRecord prepare(const std::string& target, std::uint64_t boundary) const;
    /// @brief Publish a validated candidate.
    /// @details Reconstruct the expected transfer from the current revision.
    /// @param candidate Proposed ownership and queue.
    /// @return False for an invalid or stale proposal.
    bool commit(OwnedRecord candidate);
    /// @brief Transfer to a resident service.
    /// @details The owner key identifies the destination service. Retain the queue on failure.
    /// @param candidate Proposed transfer with the expected epoch.
    /// @param index Current destination inventory.
    /// @param selected Scope selected for this attempt.
    /// @return True for one complete transfer to the selected service.
    bool commitResident(OwnedRecord candidate, const RegionIndex& index, const RegionScope& selected);
    /// @brief Update the owner's payload at the current boundary.
    /// @details Increment the state revision only on success.
    /// @param owner Writer partition.
    /// @param epoch Expected generation.
    /// @param value Replacement payload.
    /// @return True for a committed write.
    bool write(const std::string& owner, std::uint64_t epoch, std::int64_t value);
    /// @brief Consume events through a boundary.
    /// @details Order events by instant and key. Late writers cannot consume events.
    /// @param owner Writer partition.
    /// @param epoch Expected generation.
    /// @param boundary Inclusive end in milliseconds.
    /// @return Newly delivered events only.
    std::vector<std::string> deliver(const std::string& owner, std::uint64_t epoch, std::uint64_t boundary);

private:
    OwnedRecord active; ///< Sole committed state.
};
}
