#include <algorithm>
#include <array>
#include <cmath>
#include <orion/PhysicsEvidence.h>
#include <orion/Quantity.h>
#include <set>
#include <span>
#include <string>
#include <string_view>

namespace orion {
/// @satisfies R511
bool physicsEvidenceObjective(std::span<const ProofBinding> records)
{
    std::set<std::string_view> requirements;
    std::set<std::string_view> suites;
    for (const ProofBinding& record : records) {
        const std::string& identifier = record.requirement;
        if (!identifier.starts_with('R') || (identifier.size() < 2)
            || (identifier.find_first_not_of("0123456789", 1) != std::string::npos)
            || (record.proof != "verification/smt/" + identifier + ".py") || record.objective.empty()
            || !requirements.insert(identifier).second || !suites.insert(record.objective).second) {
            return false;
        }
    }
    return !records.empty();
}

/// @satisfies R512
bool physicsEvidenceTypeSafety(const Dimensions& expected, const Dimensions& actual)
{
    return expected == actual;
}

/// @satisfies R513
bool physicsEvidenceTransferProof(const Measurement& debit, const Measurement& credit)
{
    return physicsEvidenceTypeSafety(debit.powers, credit.powers) && std::isfinite(debit.value) && (debit.value <= 0)
        && (credit.value >= 0) && (std::abs(debit.value + credit.value) <= 0);
}

/// @satisfies R514
bool physicsEvidenceAssumptions(const SolverScope& scope)
{
    const std::array descriptions { scope.assumptions, scope.approximation, scope.boundary };
    return std::ranges::all_of(descriptions,
        [](std::string_view text) { return text.find_first_not_of(" \t\n\r") != std::string_view::npos; });
}
}
