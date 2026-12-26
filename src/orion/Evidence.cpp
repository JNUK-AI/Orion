#include <orion/Evidence.h>
#include <stdexcept>

namespace orion {
void EvidenceReference::validate() const
{
    const bool invalidBranch = scenario.has_value() && scenario.value().empty();
    if (property.asset.empty() || property.field.empty() || source.empty() || locator.empty() || revision.empty()
        || invalidBranch) {
        throw std::invalid_argument("Incomplete evidence reference");
    }
}
void DerivationReference::validate() const
{
    if (generator.empty() || parameters.empty() || stream.empty() || inputs.empty()) {
        throw std::invalid_argument("Incomplete derivation reference");
    }
    for (const std::string& input : inputs) {
        if (input.empty()) {
            throw std::invalid_argument("Missing assertion reference");
        }
    }
}
}
