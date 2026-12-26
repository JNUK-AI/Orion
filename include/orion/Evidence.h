#pragma once
#include <orion/Generation.h>

namespace orion {
/// @brief Address one property assertion and its source.
/// @details A scenario identifies a prediction even after another import.
struct EvidenceReference final {
    FieldKey property; ///< Subject and property.
    std::string source; ///< Source record identifier.
    std::string locator; ///< Feature or row within the source.
    std::string revision; ///< Immutable source version.
    std::optional<std::string> scenario; ///< Prediction branch if present.
    /// @brief Check referential metadata.
    /// @details Throw invalid_argument for an incomplete reference.
    void validate() const;
};

/// @brief Record the ordered inputs to one calculation.
/// @details Use an explicit stream declaration even for deterministic calculations.
struct DerivationReference final {
    std::string generator; ///< Generator revision.
    std::string parameters; ///< Declared settings.
    std::string stream; ///< Random stream or explicit none.
    std::vector<std::string> inputs; ///< Ordered assertion identifiers.
    /// @brief Check the recipe.
    /// @details Throw invalid_argument on missing metadata or identifiers.
    void validate() const;
};
}
