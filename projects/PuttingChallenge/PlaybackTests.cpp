#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_access.hpp>
#include <gtest/gtest.h>
#include <orion/Frame.h>
#include <orion/Project.h>
#include <orion/Simulation.h>
#include <orion/World.h>
#include <vector>

namespace PuttingChallenge {
namespace {
constexpr glm::vec3 depthAxis { 0, 0, 1 }; ///< Positive world Z direction.

/// @brief Check the recording at the start of playback.
/// @details The first tick must supply one complete mono recording at 48 kHz.
/// @param world Runtime state after the first tick.
void expectRecording(const orion::World& world)
{
    ASSERT_EQ(world.sounds.size(), 1U);
    ASSERT_NE(world.sounds.front().samples, nullptr);
    EXPECT_GT(world.sounds.front().samples->size(), 39U * 48000U);
}

/// @brief Advance the demo past the end of the recording.
/// @details Check each tick for a duplicate sound cue.
/// @param session Running player after the opening tick.
void playToEnd(orion::Simulation& session)
{
    constexpr double duration   = 40.0;
    constexpr int playbackTicks = static_cast<int>(duration / orion::Step::seconds);
    for (int tick = 0; tick < playbackTicks; ++tick) {
        session.advance(orion::Step::seconds, { });
        ASSERT_TRUE(session.world().sounds.empty()) << tick;
    }
}

/// @brief Check the course view.
/// @details Check the scene size and the distance of the camera from the green.
/// @param opening Frame after the first tick.
void expectOpening(const orion::Frame& opening)
{
    EXPECT_GT(opening.draws.size(), 30U);
    EXPECT_TRUE(std::ranges::any_of(opening.draws,
        [](const orion::Draw& draw) { return (draw.surface.celShade > 0) && (draw.surface.outline > 0); }));
    EXPECT_NEAR(glm::dot(opening.view.eye, depthAxis), 4.6F, .001F);
}

/// @brief Check the car park view.
/// @details The camera must follow the ball and retain the scene after the last cue.
/// @param closing Frame after the recording ends.
void expectClosing(const orion::Frame& closing)
{
    EXPECT_LT(glm::dot(closing.view.eye, depthAxis), -50.F);
    EXPECT_GT(closing.draws.size(), 30U);
}
}

/// @brief Check the complete automatic sequence in the standalone host.
/// @details Verify one audio cue, two camera positions, the final hold and a fresh session.
TEST(Standalone, PuttingChallengePlayback)
{
    orion::Registry registry;
    orion::registerProject(registry);
    const orion::World source
        = orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "PuttingChallenge.world", registry);
    orion::Simulation session;
    session.play(source, registry);
    session.advance(orion::Step::seconds, { });
    expectRecording(session.world());
    const orion::Frame opening = orion::extract(session.world(), { });
    expectOpening(opening);
    playToEnd(session);
    expectClosing(orion::extract(session.world(), { }));
    EXPECT_EQ(source.entities().size(), 1U);
    session.stop();
    session.play(source, registry);
    session.advance(orion::Step::seconds, { });
    EXPECT_EQ(session.world().sounds.size(), 1U);
    EXPECT_EQ(orion::extract(session.world(), { }).view.eye, opening.view.eye);
}

/// @brief Leave unrelated projects empty.
/// @details The registered system must wait for the putting camera.
TEST(Standalone, PuttingChallengeRequiresCamera)
{
    orion::Registry registry;
    orion::registerProject(registry);
    orion::Simulation session;
    session.play({ }, registry);
    session.advance(orion::Step::seconds, { });
    EXPECT_TRUE(session.world().entities().empty());
    EXPECT_TRUE(session.world().sounds.empty());
}

namespace {
constexpr float tolerance  = .0001F; ///< Maximum error in metres for live joint placement.
constexpr int originColumn = 3; ///< Homogeneous translation column.

/// @brief Read the live character attachments.
/// @details Preserve the order of the two sides from the registered project.
struct PoseSample final {
    std::vector<glm::mat4> sleeves; ///< Shoulder to elbow transforms.
    std::vector<glm::mat4> arms; ///< Elbow to wrist transforms.
    std::vector<glm::vec3> feet; ///< Shoe origins in metres.
    orion::Mesh shirt; ///< Current deformation.
    glm::mat4 shaft { 1 }; ///< Grip frame.
};

/// @brief Locate the parts of the animated golfer.
/// @details The render submission contains the final player transforms.
/// @param frame One extracted frame.
/// @return Samples from that frame.
PoseSample sample(const orion::Frame& frame)
{
    PoseSample result;
    for (const orion::Draw& draw : frame.draws) {
        if (draw.surface.key == "sleeve") {
            result.sleeves.push_back(draw.model);
        } else if (draw.surface.key == "arm") {
            result.arms.push_back(draw.model);
        } else if (draw.surface.key == "shoe") {
            result.feet.emplace_back(glm::column(draw.model, originColumn));
        } else if (draw.surface.key == "polo") {
            result.shirt = draw.surface.mesh;
        } else if (draw.surface.key == "shaft") {
            result.shaft = draw.model;
        } else {
            // Other meshes do not define any of the attachment points under test.
            continue;
        }
    }
    return result;
}

/// @brief Find the end of a rigid attachment.
/// @details The local positive Y axis spans one model unit.
/// @param model Link transform.
/// @return End position in world metres.
glm::vec3 endpoint(const glm::mat4& model)
{
    const glm::vec3 point(model * glm::vec4(0, 1, 0, 1));
    return point;
}

/// @brief Check that a hand is on the grip.
/// @details The wrist centre must be on the axis within the handle.
/// @param pose Current attachments.
/// @param side Index in the pair.
void checkGrip(const PoseSample& pose, std::size_t side)
{

    const glm::vec3 offset = endpoint(pose.arms.at(side)) - glm::vec3(glm::column(pose.shaft, originColumn));
    const glm::vec3 axis(glm::column(pose.shaft, 1));
    EXPECT_LT(glm::length(glm::cross(offset, axis)), tolerance);
    constexpr float halfGrip = .115F;
    EXPECT_LT(glm::length(offset), halfGrip);
}

/// @brief Check segment lengths and attachment to the grip.
/// @details One hand stays on the club throughout the greeting. Both hands hold it during the swing.
/// @param pose Current attachments.
/// @param side Index in the pair.
void checkChain(const PoseSample& pose, std::size_t side)
{
    constexpr float expectedLength = .312F;

    const glm::mat4& sleeve = pose.sleeves.at(side);
    const glm::mat4& arm    = pose.arms.at(side);
    EXPECT_NEAR(glm::length(glm::column(sleeve, 1)), expectedLength, tolerance);
    EXPECT_NEAR(glm::length(glm::column(arm, 1)), expectedLength, tolerance);
    EXPECT_LT(glm::distance(endpoint(sleeve), glm::vec3(glm::column(arm, originColumn))), tolerance);
}

/// @brief Check both complete arms and the active grips.
/// @details Require the second hand on the club from the final address.
/// @param pose Published attachments.
/// @param tick Simulation tick from the start of the shot.
void checkArms(const PoseSample& pose, int tick)
{
    constexpr int swingSetup = 720;
    SCOPED_TRACE(tick);
    ASSERT_EQ(pose.arms.size(), 2U);
    ASSERT_EQ(pose.sleeves.size(), 2U);
    checkChain(pose, 0);
    checkChain(pose, 1);
    checkGrip(pose, 1);
    if (tick >= swingSetup) {
        checkGrip(pose, 0);
    }
}

/// @brief Verify live skin publication.
/// @details Keep the initial snapshot alive and check a vertex after the turn.
/// @param initial Bind-time submission.
/// @param pose Later submission.
void checkSkin(const PoseSample& initial, const PoseSample& pose)
{
    ASSERT_TRUE(pose.shirt);
    EXPECT_NE(initial.shirt, pose.shirt);
    EXPECT_GT(glm::distance(initial.shirt->back().position, pose.shirt->back().position), tolerance);
}

/// @brief Compare both shoe positions.
/// @details Keep the same origin for the complete greeting.
/// @param pose Current attachments.
/// @param initial Opening attachments.
void checkFeet(const PoseSample& pose, const PoseSample& initial)
{
    ASSERT_EQ(pose.feet.size(), 2U);
    EXPECT_LT(glm::distance(pose.feet.front(), initial.feet.front()), tolerance);
    EXPECT_LT(glm::distance(pose.feet.back(), initial.feet.back()), tolerance);
}
}

/// @brief Check rigid arm segments across the complete golf shot.
/// @details Include the wave, the change of grip, the backswing and the follow through.
TEST(Standalone, PuttingChallengeLimbLengths)
{
    orion::Registry registry;
    orion::registerProject(registry);
    orion::Simulation session;
    session.play(orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "PuttingChallenge.world", registry),
        registry);
    constexpr int lastTick = 1640;
    for (int tick = 0; tick <= lastTick; ++tick) {
        session.advance(orion::Step::seconds, { });
        const PoseSample pose = sample(orion::extract(session.world(), { }));
        checkArms(pose, tick);
    }
}

/// @brief Check ground contact and live skin updates during the opening.
/// @details The opening gesture can move the shirt, but the shoes must stay in place.
TEST(Standalone, PuttingChallengeStance)
{
    orion::Registry registry;
    orion::registerProject(registry);
    orion::Simulation session;
    session.play(orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "PuttingChallenge.world", registry),
        registry);
    session.advance(orion::Step::seconds, { });
    const PoseSample initial = sample(orion::extract(session.world(), { }));
    ASSERT_EQ(initial.feet.size(), 2U);
    ASSERT_TRUE(initial.shirt);
    constexpr int greetingTicks = 360;
    PoseSample pose;
    for (int tick = 1; tick <= greetingTicks; ++tick) {
        session.advance(orion::Step::seconds, { });
        pose = sample(orion::extract(session.world(), { }));
        checkFeet(pose, initial);
    }
    checkSkin(initial, pose);
}
}
