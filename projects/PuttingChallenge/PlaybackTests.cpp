#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>
#include <orion/Frame.h>
#include <orion/Project.h>
#include <orion/Simulation.h>
#include <orion/World.h>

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
}
