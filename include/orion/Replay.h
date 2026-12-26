#pragma once
#include <cstdint>
#include <orion/Namespace.h>
#include <set>
#include <string>
#include <vector>

namespace orion {
/// @brief Declare all modules required for a restart.
/// @details A capture covers the state of the named version.
using ModuleSet = std::set<std::string>;

/// @brief Pin the numerical and ordering contract.
/// @details The worker setting applies to input ordering. Publication remains serial.
struct ExecutionProfile final {
    std::string engine = "orion/exchange/1"; ///< Engine contract.
    std::string extension; ///< Project module revision.
    std::string schedule = "phase-order/1"; ///< Deterministic phase order.
    std::string numeric  = "exact-integers/1"; ///< Zero residual tolerance.
    std::string streams  = "seed-seq-minstd/1"; ///< Key encoding and generator.
    unsigned workers     = 1; ///< Supported sorting workers.
    ModuleSet captured; ///< Modules with complete state.
};

/// @brief Record an effective input.
/// @details Time, phase, system, persistent subject and sequence form a unique key.
struct EffectiveInput final {
    std::uint64_t boundary = 0; ///< Elapsed milliseconds.
    unsigned phase         = 0; ///< Communication phase.
    std::string system; ///< Stable process.
    std::string subject; ///< Persistent key.
    std::uint64_t sequence = 0; ///< Final ordering key.
    std::int64_t value     = 0; ///< Exact input code.
    /// @brief Compare the key and payload.
    /// @details Equal keys with different payloads are conflicts.
    /// @param other Reference event.
    /// @return True on exact agreement.
    bool operator==(const EffectiveInput& other) const;
};

/// @brief Check engine profile availability.
/// @details The project validates its own extension revision.
/// @param profile Requested execution settings.
/// @return True for a supported profile.
bool supportsExecution(const ExecutionProfile& profile);

/// @brief Check complete state capture.
/// @details Empty and mismatched sets do not permit restart.
/// @param required All participants.
/// @param captured Actual state providers.
/// @return True on full coverage.
bool canRestart(const ModuleSet& required, const ModuleSet& captured);

/// @brief Canonicalise an input batch.
/// @details Reject duplicate event keys, invalid subjects and unsupported worker counts.
/// @param events Owned unordered inputs.
/// @param workers One or two sorting workers.
/// @return Inputs in effective order.
std::vector<EffectiveInput> orderInputs(std::vector<EffectiveInput> events, unsigned workers);

/// @brief Derive an independent stream seed.
/// @details Use a length prefix per string and the standard seed sequence algorithm.
/// @param scenario Scenario key.
/// @param process Stable process name.
/// @param object Persistent subject.
/// @return Deterministic seed independent of worker assignment.
std::uint32_t streamSeed(const std::string& scenario, const std::string& process, const std::string& object);
}
