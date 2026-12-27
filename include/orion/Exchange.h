#pragma once
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <orion/Namespace.h>
#include <random>
#include <string>
#include <vector>

namespace orion {
/// @brief Identify the physical quantity.
/// @details The trial accepts exact integer values.
enum class ExchangeKind {
    Energy, ///< Accumulated energy.
    Power, ///< Instantaneous power.
    Volume, ///< Transferred volume.
};
/// @brief Specify the integer scale.
/// @details Each supported kind has one unit.
enum class ExchangeUnit {
    Joule, ///< SI energy unit.
    Watt, ///< SI power unit.
    Microlitre, ///< One billionth of a cubic metre.
};
/// @brief Specify the time support.
/// @details The end of each interval is exclusive.
enum class ExchangeSupport {
    Interval, ///< Whole interval.
    Instant, ///< Opening instant.
};
/// @brief Specify how to interpret a value.
/// @details A held sample requires explicit integration by the consumer.
enum class ExchangeRule {
    Integrated, ///< Total over the interval.
    Hold, ///< Constant until the next change.
};
/// @brief Specify the positive direction.
/// @details Both endpoints must use the same reference.
enum class ExchangeSign {
    Forward, ///< Along the reference direction.
    Reverse, ///< Against the reference direction.
};
/// @brief Specify the missing input policy.
/// @details This trial rejects substitutes.
enum class ExchangeMissing {
    Reject, ///< Require full coverage.
};
/// @brief Report an attempt.
/// @details Only Published changes the committed state.
enum class ExchangeStatus {
    Published, ///< Accepted step.
    Stale, ///< Incorrect opening or duration.
    Unavailable, ///< Missing participant or coverage.
    Invalid, ///< Undeclared field or invalid value.
    Imbalance, ///< Account mismatch.
    Unconverged, ///< Iteration limit reached.
};

/// @brief Describe both ends of an exchange.
/// @details Validity limits are in elapsed milliseconds. Exact comparisons require zero tolerance.
struct ExchangePort final {
    ExchangeKind kind       = ExchangeKind::Energy; ///< Physical kind.
    ExchangeUnit unit       = ExchangeUnit::Joule; ///< Quantity scale.
    ExchangeSupport support = ExchangeSupport::Interval; ///< Time domain.
    ExchangeRule rule       = ExchangeRule::Integrated; ///< Sampling rule.
    ExchangeSign sign       = ExchangeSign::Forward; ///< Reference direction.
    ExchangeMissing missing = ExchangeMissing::Reject; ///< Coverage rule.
    std::uint64_t from      = 0; ///< First valid instant.
    std::uint64_t until     = std::numeric_limits<std::uint64_t>::max(); ///< First invalid instant.
    std::int64_t tolerance  = 0; ///< Maximum absolute residual.
    /// @brief Compare endpoint contracts.
    /// @details Include the complete validity interval.
    /// @param other Consumer declaration.
    /// @return True for an exact match.
    bool operator==(const ExchangePort& other) const;
};

/// @brief Store exact quantities by field name.
/// @details The declaration determines units.
using ExchangeValues = std::map<std::string, std::int64_t>;
/// @brief Identify each event and its exact instant.
/// @details Times use elapsed milliseconds.
using ExchangeEvents = std::map<std::string, std::uint64_t>;

/// @brief Supply a participant with its declared inputs.
/// @details Feedback uses the previous iteration. The first estimate uses committed values.
struct ExchangeInput final {
    std::uint64_t begin = 0; ///< Opening instant in milliseconds.
    std::uint64_t end   = 0; ///< Closing instant in milliseconds.
    ExchangeValues reads; ///< Admitted fields only.
    ExchangeEvents events; ///< Events inside the interval.
    std::int64_t opening = 0; ///< Private opening stock.
    std::uint64_t draw   = 0; ///< One draw from the private stream.
};

/// @brief Propose one response.
/// @details The coordinator checks output keys before publication.
struct ExchangeReply final {
    ExchangeValues outputs; ///< Declared fields.
    std::int64_t next = 0; ///< Closing private value.
    std::string effect; ///< Optional deferred effect.
};

/// @brief Bind a pure trial script.
/// @details Do not mutate external state or retain input references.
using ExchangeScript = ExchangeReply (*)(const ExchangeInput&);
/// @brief Select alternative scripts for one attempt.
/// @details A null script indicates absent coverage.
using ExchangeScripts = std::map<std::string, ExchangeScript>;
/// @brief Declare field contracts by key.
/// @details Each key has one owner in the group.
using ExchangePorts = std::map<std::string, ExchangePort>;

/// @brief Describe one role for the entire group lifetime.
/// @details A stock role declares at most one local debit or credit against an output.
struct Participant final {
    std::string name; ///< Stable role identity.
    unsigned phase = 0; ///< Unique execution phase.
    ExchangePorts writes; ///< Owned fields.
    ExchangePorts reads; ///< Required fields.
    ExchangeScript respond = nullptr; ///< Default script.
    std::int64_t initial   = 0; ///< Private initial value.
    std::string debit; ///< Output to subtract from stock.
    std::string credit; ///< Output to add to stock.
    std::optional<std::uint32_t> stream; ///< Optional seed. Absence retains the phase seed.
};

/// @brief Declare an exact account.
/// @details Both lists hold integrated quantities of the same kind.
struct ExchangeBalance final {
    std::vector<std::string> supplied; ///< Incoming amounts.
    std::vector<std::string> used; ///< Outgoing amounts and storage.
};

/// @brief Declare one synchronous trial group.
/// @details Any read from a later or equal phase requires a positive bound.
struct ExchangePlan final {
    std::vector<Participant> members; ///< Scripted roles.
    std::vector<ExchangeBalance> balances; ///< Interface and resource accounts.
    ExchangeEvents events; ///< Pending events.
    unsigned limit = 0; ///< Zero allows only a forward pass.
};

/// @brief Keep the complete published group together.
/// @details A value copy retains queues, stocks and random streams.
struct ExchangeState final {
    std::uint64_t clock    = 0; ///< Elapsed milliseconds.
    std::uint64_t revision = 0; ///< Publication count.
    ExchangeValues fields; ///< Last interval outputs.
    ExchangeValues values; ///< Private state by role.
    ExchangeEvents pending; ///< Future events.
    ExchangeEvents events; ///< Committed event history.
    std::map<std::string, std::minstd_rand> streams; ///< Private random states.
    std::vector<std::string> effects; ///< Committed effect log.
    /// @brief Compare complete snapshots.
    /// @details Include all deferred effects and stream positions.
    /// @param other Reference snapshot.
    /// @return True for exact replay.
    bool operator==(const ExchangeState& other) const;
};

/// @brief Coordinate one group on a single thread.
/// @details Only the final swap publishes a candidate. Script exceptions leave the baseline intact.
class Exchange final {
public:
    /// @brief Validate and bind the group.
    /// @details Throw invalid_argument before calling any script on an invalid plan.
    /// @param plan Owned roles, accounts and events.
    explicit Exchange(ExchangePlan plan);
    /// @brief Restore the first published interval without running scripts.
    /// @details Reject inconsistent keys, balances, event queues or streams. The host authenticates the snapshot and
    /// plan.
    /// @param plan Original validated role declarations.
    /// @param saved Complete first revision in declared units.
    Exchange(ExchangePlan plan, ExchangeState saved);
    /// @brief Attempt one complete interval.
    /// @details Stage each iteration from the same baseline. A rejected step has no published effects.
    /// @param begin Expected opening in milliseconds.
    /// @param end Requested boundary in milliseconds.
    /// @param scripts Optional script replacements for this attempt.
    /// @return Publication outcome.
    ExchangeStatus advance(std::uint64_t begin, std::uint64_t end, const ExchangeScripts& scripts = { });
    /// @brief Inspect the last good revision.
    /// @details References refer to the live group.
    /// @return Committed state.
    const ExchangeState& state() const;
    /// @brief Measure the gap to the last requested boundary.
    /// @details A successful publication clears the gap.
    /// @return Age in milliseconds.
    std::uint64_t age() const;

private:
    ExchangePlan contract; ///< Validated roles in phase order.
    ExchangeState baseline; ///< Last published group.
    std::vector<std::string> feedback; ///< Fields that require convergence.
    std::uint64_t gap = 0; ///< Unpublished duration.
};
}
