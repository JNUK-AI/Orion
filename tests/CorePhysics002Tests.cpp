#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <limits>
#include <orion/PhysicsEvidence.h>
#include <orion/Quantity.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

/// @file
/// @brief Independent tests of numerical evidence and publication limits.
namespace orion::Tests {
namespace {
constexpr Benchmark constantCase = Benchmark::Constant; ///< Two metres at rest.
constexpr Benchmark zeroCase     = Benchmark::Zero; ///< Zero displacement.
constexpr double infinity        = std::numeric_limits<double>::infinity(); ///< Invalid reading.
constexpr double invalid         = std::numeric_limits<double>::quiet_NaN(); ///< Missing reading.
constexpr unsigned coarse        = 4; ///< First supported partition.
constexpr unsigned fine          = 16; ///< Last supported partition.

/// @brief Read the quoted content of a model attribute.
/// @details A missing value gives an empty string.
/// @param line Single attribute declaration.
/// @return Text between the first and last quotes.
std::string attribute(const std::string& line)
{
    const std::size_t start = line.find('"');
    const std::size_t end   = line.rfind('"');
    if (start >= end) {
        return { };
    }
    return line.substr(start + 1, end - start - 1);
}

/// @brief Search for an active compiled suite.
/// @details Disabled tests cannot establish evidence.
/// @param name Verification definition from the model.
/// @return True if a matching suite has an active test.
bool activeSuite(const std::string& name)
{
    const testing::UnitTest* registry = testing::UnitTest::GetInstance();
    for (int i = 0; i < registry->total_test_suite_count(); ++i) {
        const testing::TestSuite* group = registry->GetTestSuite(i);
        if (name == group->name()) {
            return group->total_test_count() > group->disabled_test_count();
        }
    }
    return false;
}

/// @brief Read the registered verification objectives.
/// @details Require compiled suites and matching proof files for every core physics test.
/// @return Physical objectives from the model.
std::vector<ProofBinding> bindings()
{
    constexpr std::string_view prefix = "    verification def ";
    const std::filesystem::path root  = std::filesystem::absolute(__FILE__).parent_path().parent_path();
    std::ifstream model(root / "model/Orion.sysml");
    std::vector<ProofBinding> records;
    std::string line;
    ProofBinding entry;
    while (std::getline(model, line)) {
        if (line.starts_with(prefix)) {
            entry           = { };
            entry.objective = line.substr(prefix.size(), line.find(' ', prefix.size()) - prefix.size());
        } else if (line.contains("requirementId =")) {
            entry.requirement = attribute(line);
        } else if (line.contains("smtProof =")) {
            entry.proof = attribute(line);
        } else if (line.contains("runtimeTest = \"tests/CorePhysics")) {
            records.push_back(entry);
        } else {
            continue;
        }
    }
    return records;
}

/// @brief Check each proof against the compiled registry and checkout.
/// @details Missing files must fail independently of their naming convention.
/// @param record Binding read from the model.
void checkBinding(const ProofBinding& record)
{
    const std::filesystem::path root = std::filesystem::absolute(__FILE__).parent_path().parent_path();
    EXPECT_TRUE(activeSuite(record.objective)) << record.objective;
    EXPECT_TRUE(std::filesystem::is_regular_file(root / record.proof)) << record.proof;
}

/// @brief Try colliding objectives and missing mathematical evidence.
/// @details The input is a private copy of the verified records.
/// @param records A complete nonempty list of bindings.
void rejectBindings(std::vector<ProofBinding> records)
{
    const std::string original = records.front().objective;
    records.front().objective  = records.back().objective;
    EXPECT_FALSE(physicsEvidenceObjective(records));
    records.front().objective = original;
    records.back().proof.clear();
    EXPECT_FALSE(physicsEvidenceObjective(records));
}

/// @brief Approximate the time integral or spatial mean.
/// @details Use left endpoints in time and cell centres in space. Never call the reference library.
/// @param count Equal partitions of the unit interval.
/// @param spatial Select the quadratic spatial field.
/// @return Approximate length in metres.
Length integrate(unsigned count, bool spatial)
{
    double total = 0;
    for (unsigned i = 0; i < count; ++i) {
        const double position = (i + (spatial ? .5 : 0.)) / count;
        total += spatial ? position * position : 2 * position;
    }
    return { total / count };
}
}

/// @brief Check distinct compiled objectives.
/// @details Reject both a duplicate suite and an absent proof.
TEST(PhysicsEvidenceObjective, ActiveProofs)
{
    constexpr std::size_t expected    = 21;
    std::vector<ProofBinding> records = bindings();
    ASSERT_EQ(records.size(), expected);
    for (const ProofBinding& entry : records) {
        checkBinding(entry);
    }
    EXPECT_TRUE(physicsEvidenceObjective(records));
    rejectBindings(records);
}

/// @brief Compare dimensions at a measurement boundary.
/// @details Reject an interval in seconds for a length in metres.
TEST(PhysicsEvidenceTypeSafety, SupportedOperations)
{
    const Dimensions length = quantityDimensions(Length { 1 });
    EXPECT_FALSE(physicsEvidenceTypeSafety(length, quantityDimensions(Duration { 1 })));
    EXPECT_TRUE(
        physicsEvidenceTypeSafety(length, quantityDimensions(Acceleration { 1 } * Duration { 1 } * Duration { 1 })));
}

/// @brief Check an isolated internal transfer.
/// @details Reject missing credit and a mismatched dimension before recovery.
TEST(PhysicsEvidenceTransferProof, Participants)
{
    const Measurement debit { .value = -1, .powers = quantityDimensions(Length { 1 }) };
    Measurement credit { .value = 0, .powers = debit.powers };
    EXPECT_FALSE(physicsEvidenceTransferProof(debit, credit));
    credit.value = 1;
    EXPECT_TRUE(physicsEvidenceTransferProof(debit, credit));
    credit.powers = quantityDimensions(Duration { 1 });
    EXPECT_FALSE(physicsEvidenceTransferProof(debit, credit));
}

/// @brief Require a declared scope for each approximation.
/// @details Reject a blank boundary.
TEST(PhysicsEvidenceAssumptions, Scope)
{
    SolverScope scope = physicsReferenceOracle(constantCase).scope;
    EXPECT_TRUE(physicsEvidenceAssumptions(scope));
    scope.boundary = " ";
    EXPECT_FALSE(physicsEvidenceAssumptions(scope));
}

/// @brief Keep the expected answer independent of trial results.
/// @details Reject an unknown reference and a constant bias.
TEST(PhysicsReferenceOracle, Independent)
{
    EXPECT_THROW(physicsReferenceOracle(Benchmark::Missing), std::invalid_argument);
    EXPECT_FALSE(physicsReferenceThreshold(constantCase, Length { 3 }));
    EXPECT_DOUBLE_EQ(physicsReferenceOracle(constantCase).expected.value, 2);
    EXPECT_TRUE(physicsReferenceThreshold(constantCase, Length { 2 }));
}

/// @brief Measure signed bias and absolute error.
/// @details The zero reference must not cause a division.
TEST(PhysicsReferenceError, Zero)
{
    const ScalarError result = physicsReferenceError(zeroCase, Length { -1 });
    EXPECT_DOUBLE_EQ(result.bias.value, -1);
    EXPECT_DOUBLE_EQ(result.magnitude.value, 1);
    EXPECT_THROW(physicsReferenceError(zeroCase, Length { invalid }), std::invalid_argument);
    EXPECT_DOUBLE_EQ(physicsReferenceError(zeroCase, Length { 0 }).magnitude.value, 0);
}

namespace {
constexpr std::size_t levels = 3; ///< Number of refinement levels.
/// @brief Evaluate three trial grids.
/// @details Each grid divides one metre or one second.
/// @param key Independent reference.
/// @return The computed trials in coarse to fine order.
std::array<Trial, levels> trialGrids(Benchmark key)
{
    const TrialSolver solver       = key == Benchmark::Mean ? +[](unsigned count) { return integrate(count, true); }
                                                            : +[](unsigned count) { return integrate(count, false); };
    const ReferenceCase& reference = physicsReferenceOracle(key);
    std::array<Trial, levels> trials { };
    for (std::size_t i = 0; i < trials.size(); ++i) {
        const unsigned count = reference.partitions.at(i);
        trials.at(i)         = evaluateTrial(key, count, solver);
    }
    return trials;
}

/// @brief Exercise one sequence of three grids.
/// @details Reject a flat nonzero error and an incorrect level independently.
/// @param key Temporal or spatial case.
void checkRefinement(Benchmark key)
{
    std::array<Trial, levels> trials = trialGrids(key);
    const bool converged             = physicsReferenceRefinement(key, trials);
    trials.back().count              = trials.front().count;
    const bool repeated              = physicsReferenceRefinement(key, trials);
    trials.back().count              = fine;
    trials.front().result            = trials.back().result;
    EXPECT_TRUE(converged);
    EXPECT_FALSE(repeated);
    EXPECT_FALSE(physicsReferenceRefinement(key, trials));
}

}
/// @brief Test two successive halvings of each spacing.
/// @details Permit zero error for an exact constant.
TEST(PhysicsReferenceRefinement, TimeAndSpace)
{
    checkRefinement(Benchmark::Ramp);
    checkRefinement(Benchmark::Mean);
    constexpr unsigned middle = 8;
    const std::array exact { Trial { .count = coarse, .result = { 2 } }, Trial { .count = middle, .result = { 2 } },
        Trial { .count = fine, .result = { 2 } } };
    EXPECT_TRUE(physicsReferenceRefinement(constantCase, exact));
    EXPECT_FALSE(physicsReferenceRefinement(constantCase, { }));
}

/// @brief Compare the boundary and the next larger reading.
/// @details A combined tolerance includes equality.
TEST(PhysicsReferenceThreshold, Inclusive)
{
    constexpr double edge = 2 + 0.0625;
    EXPECT_TRUE(physicsReferenceThreshold(constantCase, Length { edge }));
    EXPECT_FALSE(physicsReferenceThreshold(constantCase, Length { std::nextafter(edge, infinity) }));
    EXPECT_FALSE(physicsReferenceThreshold(zeroCase, Length { infinity }));
    EXPECT_TRUE(physicsReferenceThreshold(zeroCase, Length { 0 }));
}

/// @brief Validate tolerance declarations.
/// @details Require a positive floor and a finite nonnegative ratio.
TEST(SolverLimitsTolerances, Declaration)
{
    EXPECT_FALSE(solverLimitsTolerances({ }));
    EXPECT_FALSE(solverLimitsTolerances({ .floor = Length { 1 }, .relative = -1 }));
    EXPECT_FALSE(solverLimitsTolerances({ .floor = Length { 1 }, .relative = invalid }));
    EXPECT_TRUE(solverLimitsTolerances({ .floor = Length { 1 }, .relative = 0 }));
}

namespace {
/// @brief Check one non-finite candidate and recover.
/// @details A late failure leaves the first component intact.
/// @param value Invalid second component.
void rejectCandidate(double value)
{
    constexpr double second = 2;
    std::array state { 1., second };
    const std::array original = state;
    const std::array bad { 0., value };
    EXPECT_FALSE(solverLimitsFiniteState(bad));
    EXPECT_FALSE(publishCandidate(state, bad, coarse));
    EXPECT_EQ(state, original);
}

}
/// @brief Exercise candidate validation and recovery.
/// @details Try both signs of infinity and an undefined result.
TEST(SolverLimitsFiniteState, Atomic)
{
    rejectCandidate(infinity);
    rejectCandidate(-infinity);
    rejectCandidate(invalid);
    std::array state { 1., -1. };
    const std::array good { 0., 1. };
    EXPECT_TRUE(publishCandidate(state, good, fine));
    EXPECT_EQ(state, good);
}

namespace {
/// @brief Require an informative rejection before a trial becomes available.
/// @details Verify the requirement identifier attached to the error.
/// @param key Benchmark to attempt.
/// @param count Requested number of intervals.
/// @param solver Trial implementation.
/// @param code Expected requirement identifier.
void rejectTrial(Benchmark key, unsigned count, TrialSolver solver, std::string_view code)
{
    try {
        const Trial unexpected = evaluateTrial(key, count, solver);
        ADD_FAILURE() << "Invalid trial admitted at count " << unexpected.count;
    } catch (const std::invalid_argument& error) {
        EXPECT_TRUE(std::string_view(error.what()).starts_with(code)) << error.what();
    }
}

/// @brief Confirm an invalid step never invokes the integrator.
/// @details A wrong exception reveals an evaluation before validation.
void checkAdmission()
{
    const TrialSolver forbidden = [](unsigned) -> Length { throw std::logic_error("Solver ran before admission"); };
    rejectTrial(Benchmark::Ramp, coarse - 1, forbidden, "R521");
    rejectTrial(Benchmark::Missing, fine, forbidden, "R515");
    rejectTrial(Benchmark::Ramp, fine, nullptr, "R514");
    rejectTrial(Benchmark::Mean, fine, [](unsigned) { return Length { invalid }; }, "R520");
}
}

/// @brief Check the step size before publication.
/// @details Reject zero, oversized steps and incompatible state sizes.
TEST(SolverLimitsStability, Recovery)
{
    checkAdmission();
    std::array state { 1. };
    const std::array update { 2. };
    EXPECT_FALSE(solverLimitsStability(0));
    EXPECT_FALSE(publishCandidate(state, update, coarse - 1));
    EXPECT_FALSE(publishCandidate(state, { }, fine));
    EXPECT_EQ(state.front(), 1);
    EXPECT_TRUE(publishCandidate(state, update, coarse));
    EXPECT_EQ(state, update);
}
}
