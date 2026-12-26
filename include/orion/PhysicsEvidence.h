#pragma once
#include <array>
#include <orion/Quantity.h>
#include <span>
#include <string>
#include <string_view>

namespace orion {
/// @brief Link one physical requirement to executable evidence.
/// @details Store the model identifier, compiled suite name and relative proof path.
struct ProofBinding final {
    std::string requirement; ///< Local requirement identifier.
    std::string objective; ///< Verification definition and test suite.
    std::string proof; ///< Repository path to the mathematical obligation.
};

/// @brief Validate the identity of physical verification objectives.
/// @details Reject empty, duplicate or mismatched records. The harness checks files and compiled suites.
/// @param records Model bindings to inspect.
/// @return True for a nonempty one-to-one mapping.
bool physicsEvidenceObjective(std::span<const ProofBinding> records);

/// @brief Declare a physical measurement at a dynamic boundary.
/// @details Compare powers before using the coherent magnitude.
struct Measurement final {
    double value; ///< Signed value in coherent units.
    Dimensions powers; ///< Seven base exponents.
};

/// @brief Check dimensional compatibility.
/// @details Compare each signed base exponent.
/// @param expected Required dimension.
/// @param actual Reported dimension.
/// @return True if the units are compatible.
bool physicsEvidenceTypeSafety(const Dimensions& expected, const Dimensions& actual);

/// @brief Check a paired internal transfer.
/// @details Require equal and opposite finite entries with matching dimensions.
/// @param debit Nonpositive source change.
/// @param credit Nonnegative destination change.
/// @return True if the two entries cancel exactly.
bool physicsEvidenceTransferProof(const Measurement& debit, const Measurement& credit);

/// @brief Describe the scope of a numerical fixture.
/// @details The caller owns the text for the lifetime of the record.
struct SolverScope final {
    std::string_view assumptions; ///< Domain and input assumptions.
    std::string_view approximation; ///< Numerical method under test.
    std::string_view boundary; ///< Limit of the proof.
};

/// @brief Check that a solver documents its mathematical scope.
/// @details Reject missing and blank fields.
/// @param scope Solver declaration.
/// @return True for three nonempty descriptions.
bool physicsEvidenceAssumptions(const SolverScope& scope);

/// @brief Select a fixed diagnostic solution.
/// @details Unknown keys have no fallback to a trial value.
enum class Benchmark {
    Missing, ///< No registered reference.
    Constant, ///< Fixed position.
    Zero, ///< Zero displacement.
    Ramp, ///< Linear velocity over one second.
    Mean ///< Quadratic field over one metre.
};

/// @brief Define scalar accuracy limits.
/// @details Combine the dimensional floor and the relative contribution.
struct Tolerances final {
    Length floor; ///< Positive absolute allowance in metres.
    double relative; ///< Nonnegative fraction of the reference magnitude.
};

/// @brief Store an analytical benchmark declaration.
/// @details The catalogue owns each record and its text for the process lifetime.
struct ReferenceCase final {
    SolverScope scope; ///< Assumptions, method and boundary.
    Length expected; ///< Analytical length in metres.
    Tolerances limits; ///< Approved error budget.
    std::array<unsigned, 3> partitions; ///< Counts for two step halvings.
};

/// @brief Read an immutable analytical solution.
/// @details Throw std::invalid_argument for an unknown key. No solver code supplies the answer.
/// @param key Registered benchmark.
/// @return Reference with static lifetime.
const ReferenceCase& physicsReferenceOracle(Benchmark key);

/// @brief Report scalar error against the independent solution.
/// @details Use the absolute norm even when the reference is zero.
struct ScalarError final {
    Length bias; ///< Trial minus reference in metres.
    Length magnitude; ///< Absolute error in metres.
};

/// @brief Measure the deviation of a trial.
/// @details Throw std::invalid_argument for missing references or non-finite results.
/// @param key Registered benchmark.
/// @param value Trial length in metres.
/// @return Signed and absolute errors.
ScalarError physicsReferenceError(Benchmark key, Length value);

/// @brief Compare a result with the approved accuracy budget.
/// @details Reject unknown references and non-finite values.
/// @param key Registered benchmark.
/// @param value Trial length in metres.
/// @return True at or below the combined limit.
bool physicsReferenceThreshold(Benchmark key, Length value);

/// @brief Record one level of temporal or spatial refinement.
/// @details The corresponding reference defines the independent variable.
struct Trial final {
    unsigned count; ///< Equal subdivisions of the unit interval.
    Length result; ///< Trial value in metres.
};

/// @brief Compute a length from a partition count.
/// @details The callback receives no reference solution or accuracy limit.
using TrialSolver = Length (*)(unsigned);

/// @brief Run one trial after checking its domain and resolution.
/// @details Throw std::invalid_argument for absent evidence, unstable steps or non-finite output.
/// @param key Registered benchmark.
/// @param count Requested number of equal intervals.
/// @param solver Function that computes the numerical result.
/// @return One sample for the subsequent refinement check.
Trial evaluateTrial(Benchmark key, unsigned count, TrialSolver solver);

/// @brief Check the declared refinement sequence and final accuracy.
/// @details Require a strict decrease until exact and reject any later increase.
/// @param key Registered benchmark.
/// @param trials Three successive resolutions in increasing order.
/// @return True for a converging series within the final budget.
bool physicsReferenceRefinement(Benchmark key, std::span<const Trial> trials);

/// @brief Validate the numerical error budget.
/// @details Require finite limits and a positive absolute allowance.
/// @param limits Proposed tolerances.
/// @return True if the limits are admissible.
bool solverLimitsTolerances(Tolerances limits);

/// @brief Validate a complete candidate before publication.
/// @details Reject missing and non-finite components.
/// @param values Scalar state in coherent units.
/// @return True for a nonempty finite state.
bool solverLimitsFiniteState(std::span<const double> values);

/// @brief Enforce the stability bound for the unit interval fixtures.
/// @details A step must not exceed one quarter second or one quarter metre.
/// @param count Number of equal subdivisions.
/// @return True if the partition is stable.
bool solverLimitsStability(unsigned count);

/// @brief Publish a complete stable candidate to a caller-owned state.
/// @details Validate first and support overlapping input and output buffers.
/// @param state Current committed state. Remains unchanged on rejection.
/// @param candidate Proposed state in the same units and order.
/// @param count Number of equal subdivisions of the unit interval.
/// @return True after publication.
bool publishCandidate(std::span<double> state, std::span<const double> candidate, unsigned count);
}
