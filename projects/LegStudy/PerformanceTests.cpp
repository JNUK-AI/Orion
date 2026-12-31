#include "Geometry.h"
#include "Leg.h"
#include "orion/Skeleton.h"
#include "orion/World.h"
#include <GL/gl.h>
#include <GL/glext.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <gtest/gtest.h>
#include <iostream>
#include <memory>
#include <orion/Attachment.h>
#include <orion/Cadence.h>
#include <orion/Deformation.h>
#include <orion/Desktop.h>
#include <orion/Frame.h>
#include <orion/Project.h>
#include <orion/Renderer.h>
#include <orion/Simulation.h>
#include <ratio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace LegStudy {
namespace {
constexpr unsigned targetHz       = 60; ///< Reference articulation rate.
constexpr int samplesPerPixel     = 4; ///< Hardware multisampling level.
constexpr int renderWidth         = 1440; ///< Player width in pixels.
constexpr int renderHeight        = 900; ///< Player height in pixels.
constexpr float clearance         = .001F; ///< Synthetic contact margin in metres.
constexpr float distanceTolerance = 1.e-5F; ///< Tolerance in metres.

/// @brief Read the rigid mesh in a captured pose.
/// @details Keep the snapshot alive until the next comparison.
/// @param world Simulation copy.
/// @return Immutable bone triangles.
orion::Mesh bones(const orion::World& world)
{
    for (const auto& [identifier, entity] : world.entities()) {
        if (entity.surface.has_value() && (entity.surface->key == "legBones") && world.visible(identifier)) {
            return entity.surface->mesh;
        }
    }
    throw std::logic_error("No published leg bones");
}

/// @brief Detect actual articulation.
/// @details Reject a new allocation with identical coordinates.
/// @param before Prior displayed mesh.
/// @param after Newly displayed mesh.
/// @return True for motion over one micrometre.
bool moving(const orion::Mesh& before, const orion::Mesh& after)
{
    if ((before == after) || (before->size() != after->size())) {
        return false;
    }
    constexpr float motion = 1.e-6F;
    for (std::size_t i = 0; i < after->size(); ++i) {
        if (glm::distance(before->at(i).position, after->at(i).position) > motion) {
            return true;
        }
    }
    return false;
}

/// @brief Exercise the same simulation and drawing paths as the player.
/// @details Complete all graphics commands before counting each sample.
class Trial final {
public:
    /// @brief Create an isolated test world.
    /// @details Warm up the presentation and shader caches before timing.
    Trial()
    {
        install(m_registry);
        m_sim.play(orion::loadProject(std::filesystem::path(__FILE__).parent_path() / "LegStudy.world", m_registry),
            m_registry);
        m_renderer.setSamples(samplesPerPixel);
        draw(0, 0);
    }

    /// @brief Update one fixed tick and finish a complete frame.
    /// @details Use the player resolution and include the final blit.
    /// @param direction Control input in the interval from minus one to one.
    /// @param keys Fresh number key mask.
    void draw(float direction, unsigned keys)
    {
        m_sim.advance(orion::Step::seconds, { direction, 0, 0 }, { .actions = keys }, m_renderer.poseDevice());
        m_renderer.render(orion::extract(m_sim.world(), { }), renderWidth, renderHeight);
        m_renderer.present(renderWidth, renderHeight);
        m_desktop.swap();
        glFinish();
    }

    /// @brief Exercise a separate set of thin triangles without skeletal animation.
    /// @details Require stable sample ownership after an independent renderer uploads the geometry.
    void compareCoverage()
    {
        constexpr int count           = 512;
        constexpr float width         = .001F;
        constexpr float pitch         = .0027F;
        constexpr float height        = .32F;
        auto mesh                     = std::make_shared<Corners>();
        constexpr std::size_t corners = 3;
        mesh->reserve(static_cast<std::size_t>(count) * corners);
        for (int i = 0; i < count; ++i) {
            const float start = (static_cast<float>(i) - (static_cast<float>(count) / 2.F)) * pitch;
            for (const Point point :
                { Point(start, -height, 0), Point(start + width, -height, 0), Point(start, height, 0) }) {
                mesh->push_back({ .position = point, .normal = posterior, .tint = Point(1), .unlit = 1 });
            }
        }
        orion::Frame frame;
        frame.view.eye = posterior;
        orion::Surface surface { };
        surface.mesh                  = mesh;
        const orion::Surface ordinary = surface;
        surface.alignOverlay          = true;
        EXPECT_FALSE(surface == ordinary);
        frame.draws.push_back({ .id = 1, .model = glm::mat4(1), .surface = surface });
        const std::vector<unsigned char> image = pixels(m_renderer, frame);
        orion::Frame empty;
        empty.view = frame.view;
        EXPECT_FALSE(image == pixels(m_renderer, empty));
        comparePixels(frame, image);
    }

    /// @brief Compare an immutable pose on both upload paths.
    /// @details A second renderer owns no device streams from the first renderer.
    void compare()
    {
        const orion::Frame frame               = orion::extract(m_sim.world(), { });
        const std::vector<unsigned char> first = pixels(m_renderer, frame);
        checkPixels("immediate redraw", first, pixels(m_renderer, frame));
        orion::Renderer cpu;
        cpu.setSamples(samplesPerPixel);
        checkPixels("immediate CPU", first, pixels(cpu, frame));
        checkPixels("after CPU", first, pixels(m_renderer, frame));
        const orion::Mesh saved    = bones(m_sim.world());
        const orion::Mesh original = std::make_shared<const Corners>(*saved);
        constexpr int warmFrames   = 5;
        for (int i = 0; i < warmFrames; ++i) {
            draw(1, 0);
        }
        EXPECT_TRUE(moving(saved, bones(m_sim.world())));
        EXPECT_FALSE(moving(saved, original));
        checkPixels("retained before new renderer", first, pixels(m_renderer, frame));
        comparePixels(frame, first);
    }

    /// @brief Compare two independent uploads and the retained snapshot.
    /// @details Require a non-uniform image and byte equality.
    /// @param frame Retained pose.
    /// @param first Original pixels.
    void comparePixels(const orion::Frame& frame, const std::vector<unsigned char>& first)
    {
        orion::Renderer reference;
        reference.setSamples(samplesPerPixel);
        checkPixels("fresh upload", first, pixels(reference, frame));
        checkPixels("retained stream", first, pixels(m_renderer, frame));
        EXPECT_NE(*std::ranges::max_element(first), *std::ranges::min_element(first));
        EXPECT_EQ(glGetError(), static_cast<unsigned>(GL_NO_ERROR));
    }

    /// @brief Measure one joint through repeated reversals.
    /// @details Reject unchanged poses, including blocked requests and limit clamps.
    /// @param axis Zero-based control index.
    /// @param timed True for the reference hardware test.
    void series(unsigned axis, bool timed)
    {
        if (timed && ((m_renderer.samples() != samplesPerPixel) || (m_renderer.poseDevice() == nullptr))) {
            throw std::runtime_error("The benchmark requires device computation and four samples per pixel");
        }
        constexpr unsigned reset = 1U << 6U;
        draw(0, reset);
        draw(0, 1U << axis);
        draw(1, 0);
        draw(-1, 0);
        orion::Mesh previous              = bones(m_sim.world());
        const std::vector<double> samples = measureFrames(previous, timed);
        draw(0, 0);
        const bool drained = (m_renderer.poseDevice() == nullptr) || moving(previous, bones(m_sim.world()));
        if (!drained) {
            throw std::runtime_error("Final pose was lost");
        }
        ASSERT_EQ(glGetError(), static_cast<unsigned>(GL_NO_ERROR));
        if (timed) {
            report(axis, samples);
        }
    }

private:
    /// @brief Record a continuous sequence with direction reversals.
    /// @details Reject a repeated frame immediately. Include the motion check in the duration.
    /// @param previous Last displayed mesh, updated after each completion.
    /// @param timed Request at least ten seconds and 600 frames.
    /// @return Individual frame times in milliseconds.
    std::vector<double> measureFrames(orion::Mesh& previous, bool timed)
    {
        constexpr std::size_t halfCycle = 16;
        constexpr std::size_t seconds   = 10;
        std::vector<double> samples;
        const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        std::chrono::steady_clock::time_point last        = start;
        const std::size_t minimum                         = timed ? seconds * targetHz : 1;
        const std::chrono::seconds duration(timed ? seconds : 0);
        while ((samples.size() < minimum) || (last - start < duration)) {
            draw(((samples.size() / halfCycle) % 2) == 0 ? 1.F : -1.F, 0);
            orion::Mesh current = bones(m_sim.world());
            if (!moving(previous, current)) {
                throw std::runtime_error("Repeated pose at frame " + std::to_string(samples.size()));
            }
            previous                                        = std::move(current);
            const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
            samples.push_back(std::chrono::duration<double, std::milli>(now - last).count());
            last = now;
        }
        return samples;
    }

    /// @brief Report the first byte that differs between two images.
    /// @details Compare every channel without a numerical tolerance.
    /// @param path Upload path under test.
    /// @param first Original pixels.
    /// @param next New pixels.
    static void checkPixels(
        const char* path, const std::vector<unsigned char>& first, const std::vector<unsigned char>& next)
    {
        ASSERT_EQ(first.size(), next.size());
        const auto [before, after] = std::ranges::mismatch(first, next);
        if (before != first.end()) {
            ADD_FAILURE() << path << " differs at byte " << (before - first.begin()) << " with values "
                          << static_cast<int>(*before) << " and " << static_cast<int>(*after);
        }
    }

    /// @brief Read resolved colour samples.
    /// @details Keep the frame size constant for the reference and device paths.
    /// @param renderer Current renderer.
    /// @param frame Immutable pose snapshot.
    /// @return Packed colour bytes.
    static std::vector<unsigned char> pixels(orion::Renderer& renderer, const orion::Frame& frame)
    {
        constexpr int width  = 576;
        constexpr int height = 360;
        renderer.render(frame, width, height);
        constexpr std::size_t channels = 4;
        std::vector<unsigned char> bytes(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * channels);
        glBindTexture(GL_TEXTURE_2D, renderer.texture());
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, bytes.data());
        return bytes;
    }

    /// @brief Check throughput and frame pacing.
    /// @details Each control has its own budget.
    /// @param axis Control index.
    /// @param samples Synchronous frame durations in milliseconds.
    static void report(unsigned axis, const std::vector<double>& samples)
    {
        constexpr unsigned target   = targetHz;
        const orion::Cadence timing = orion::cadence(samples, target);
        std::cout << "axis " << axis + 1 << " frames " << samples.size() << " seconds "
                  << static_cast<double>(samples.size()) / timing.meanHz << " fps " << timing.meanHz
                  << " min_60_frame_fps " << timing.minimumHz << " p95_ms " << timing.percentile95 << " max_ms "
                  << timing.maximum << '\n'
                  << std::flush;
        EXPECT_GE(timing.meanHz, target);
        EXPECT_GE(timing.minimumHz, target);
        EXPECT_LE(timing.percentile95, 1000. / target);
    }
    orion::Desktop m_desktop { "Orion articulation", true }; ///< Hidden context without vertical synchronisation.
    orion::Renderer m_renderer; ///< Real player renderer.
    orion::Registry m_registry; ///< Independent extension.
    orion::Simulation m_sim; ///< Test play session.
};

/// @brief Require a hardware renderer for the timed series.
/// @details A Release build must have a named device outside the software renderer list.
/// @return True for a named non-software renderer in a Release build.
bool hardware()
{
    const GLubyte* renderer = glGetString(GL_RENDERER);
    if (renderer == nullptr) {
        return false;
    }
    const std::basic_string_view<GLubyte> bytes(renderer);
    const std::string name(bytes.begin(), bytes.end());
    for (const std::string_view driver : { "llvmpipe", "softpipe", "Software Rasterizer", "SwiftShader" }) {
        if (name.contains(driver)) {
            return false;
        }
    }
#ifdef NDEBUG
    return !name.empty();
#else
    return false;
#endif
}

/// @brief Check the core compute version.
/// @details A context that provides compute commands must expose the device.
/// @return True with at least OpenGL 4.3.
bool supportsCompute()
{
    GLint major = 0;
    GLint minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    constexpr GLint firstMajor = 4;
    constexpr GLint firstMinor = 3;
    return (major > firstMajor) || ((major == firstMajor) && (minor >= firstMinor));
}
}

/// @brief Check the six independent controls on completed frames.
/// @details Run a short functional sweep on software drivers. The dedicated hardware target checks timing.
TEST(ArticulationRate, MovingFrames)
{
    Trial trial;
    const bool timed = std::getenv("ORION_ARTICULATION_BENCHMARK") != nullptr;
    ASSERT_TRUE(!timed || hardware()) << "Use a Release build with a hardware renderer";
    for (unsigned i = 0; i < Angles { }.size(); ++i) {
        SCOPED_TRACE(i);
        trial.series(i, timed);
    }
}

/// @brief Preserve all catch-up input while publishing once.
/// @details A manual paused step is also a publication boundary.
TEST(PosePublication, CatchUp)
{
    std::vector<bool> events;
    orion::Registry registry;
    registry.addSystem("events", [&](orion::World&, const orion::Step& step) { events.push_back(step.present); });
    orion::Simulation sim;
    sim.play({ }, registry);
    constexpr std::size_t ticks = 8;
    sim.advance(ticks * orion::Step::seconds, { });
    std::vector<bool> expected(ticks);
    expected.back() = true;
    EXPECT_EQ(events, expected);
    sim.pause(true);
    sim.step({ });
    expected.push_back(true);
    EXPECT_EQ(events, expected);
}

/// @brief Check reuse for an unrelated branch of a skeleton.
/// @details Change one contributor after rotating a different leaf.
TEST(PoseDependencies, IndependentBranch)
{
    orion::Skeleton first = bindRig();
    orion::Skeleton next  = first;
    orion::PoseDependencies dependencies;
    dependencies.include(Hip);
    constexpr float radians = .1F;
    next.rotate(Knee, glm::angleAxis(-radians, lateral));
    EXPECT_FALSE(dependencies.changed(first, next));
    next.rotate(Hip, glm::angleAxis(radians, lateral));
    EXPECT_TRUE(dependencies.changed(first, next));
}

/// @brief Check worker failure propagation and disjoint writes.
/// @details Each job releases its references before the join.
TEST(ParallelPose, Joined)
{
    std::array<int, 4> values { };
    orion::parallelPose(values.size(), [&](std::size_t index) { values.at(index) = 1; });
    EXPECT_EQ(std::ranges::count(values, 1), 4);
    const auto reject = [](std::size_t index) {
        if (index == 1) {
            throw std::runtime_error("rejected");
        }
    };
    bool rejected = false;
    try {
        orion::parallelPose(values.size(), reject);
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    EXPECT_TRUE(rejected);
}
}

namespace LegStudy {
/// @brief Exercise nested jobs and destruction with outstanding work.
/// @details The outer batch must wait for the inner group even without an explicit join.
TEST(ParallelPose, ScopedCompletion)
{
    constexpr std::size_t rows = 8;
    std::array<std::array<unsigned, rows>, rows> values { };
    const auto fill
        = [&](std::size_t i) { orion::parallelPose(rows, [&, i](std::size_t j) { values.at(i).at(j) = 1; }); };
    {
        orion::PoseBatch group;
        for (std::size_t i = 0; i < rows; ++i) {
            group.submit([&, i] { fill(i); });
        }
    }
    const auto complete
        = [](const std::array<unsigned, rows>& row) { return std::cmp_equal(std::ranges::count(row, 1U), rows); };
    EXPECT_TRUE(std::ranges::all_of(values, complete));
}

/// @brief Measure reuse of identical bone-local samples.
/// @details Move one sample and check the warm solve against an uncached reference.
TEST(ContactReuse, ChangedPoint)
{
    const orion::Mesh cube = orion::Registry().mesh("Cube");
    orion::BoneSurface warm(cube);
    const orion::BoneSurface cold(cube);
    constexpr float spacing = .05F;
    constexpr std::array offsets { Point(4, 1, 0), Point(6, 2, 2), Point(6, 3, 2) };
    std::vector<Point> points(offsets.size());
    std::ranges::transform(offsets, points.begin(), [](Point point) { return point * spacing; });
    constexpr std::array<std::size_t, 3> triangle { 0, 1, 2 };
    const std::size_t first     = warm.prepare(points, nullptr);
    const std::size_t unchanged = warm.prepare(points, nullptr);
    points.front()              = -points.front();
    const std::size_t changed   = warm.prepare(points, nullptr);
    const std::array counts { first, unchanged, changed };
    constexpr std::array<std::size_t, 3> expected { 3, 0, 1 };
    EXPECT_EQ(counts, expected);
    std::vector<Point> copy = points;
    warm.separate(points, triangle, clearance);
    cold.separate(copy, triangle, clearance);
    EXPECT_EQ(points, copy);
    EXPECT_EQ(warm.crosses(points, triangle), cold.crosses(copy, triangle));
}

/// @brief Move inside an empty ball and then into a rotated bone.
/// @details A conservative distance bound can reject small motion. Penetration needs a new query.
TEST(ContactReuse, BoundedMotion)
{
    auto cube                  = std::make_shared<Corners>(*orion::Registry().mesh("Cube"));
    constexpr float eighthTurn = .78539816F;
    for (orion::Vertex& vertex : *cube) {
        vertex.position = glm::angleAxis(eighthTurn, posterior) * vertex.position;
    }
    orion::BoneSurface bone(cube);
    constexpr float outer = .6F;
    std::vector<Point> points { outer * (vertical + lateral) };
    const std::size_t initial = bone.prepare(points, nullptr);
    points.front() -= clearance * vertical;
    const std::size_t distant = bone.prepare(points, nullptr);
    points.front()            = clearance * vertical;
    const std::size_t near    = bone.prepare(points, nullptr);
    const std::array counts { initial, distant, near };
    constexpr std::array<std::size_t, 3> expected { 1, 0, 1 };
    EXPECT_EQ(counts, expected);
    bone.track(points, { }, clearance);
    EXPECT_NEAR(bone.sample(points.front()).gap, clearance, distanceTolerance);
}

/// @brief Invalidate a clear face after one corner moves.
/// @details The same index triplet now crosses the cube with all corners outside.
TEST(ContactReuse, MovedCorner)
{
    orion::BoneSurface bone(orion::Registry().mesh("Cube"));
    constexpr std::array<std::size_t, 3> triangle { 0, 1, 2 };
    std::vector<Point> points { lateral + vertical, lateral, vertical + lateral + posterior };
    bone.track(points, triangle, clearance);
    EXPECT_FALSE(bone.crosses(points, triangle));
    points.front() = -lateral;
    EXPECT_TRUE(bone.crosses(points, triangle));
    bone.track(points, triangle, clearance);
    EXPECT_FALSE(bone.crosses(points, triangle));
}

/// @brief Check the device against a rigid translation and a radial displacement.
/// @details Verify shared normals and a signed contact with a cube on compute contexts.
TEST(PoseCompute, MaterialPoint)
{
    orion::Desktop desktop("Pose compute", true);
    orion::Renderer renderer;
    orion::PoseDevice* device = renderer.poseDevice();
    if (device == nullptr) {
        if (supportsCompute()) {
            throw std::runtime_error("Compute device missing");
        }
        return;
    }
    const orion::Skeleton bind = bindRig();
    const orion::Skeleton pose = articulate(bind, Settings { }.angles);
    auto source                = std::make_shared<orion::PoseSource>();
    source->indices            = { 0, 1, 2 };
    source->points             = { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 } };
    source->inverse.push_back(glm::inverse(bind.matrix(Hip)));
    source->weights.resize(source->points.size(), orion::Weights { orion::Influence { .joint = 0, .weight = 1 } });
    source->response.resize(source->points.size(), orion::RadialResponse { vertical });
    orion::RadialMotion radial { };
    radial.front()                   = glm::mat3(1);
    const std::vector<Point> points  = device->deform(source, pose, radial);
    const std::vector<Point> normals = device->normals(source, points);
    ASSERT_TRUE((points.size() == source->points.size()) && (normals.size() == points.size()));
    const Point expected = vertical + Point(source->inverse.front() * glm::vec4(0, 0, 0, 1));
    const float error    = std::max(glm::distance(points.front(), expected), glm::distance(normals.front(), posterior));
    EXPECT_LT(error, distanceTolerance);
}

/// @brief Verify signed clearance from an interior sample.
/// @details Supply enough points to dispatch the distance kernel.
TEST(PoseCompute, BoneDistance)
{
    orion::Desktop desktop("Distance", true);
    orion::Renderer renderer;
    orion::PoseDevice* device = renderer.poseDevice();
    orion::BoneSurface bone(orion::Registry().mesh("Cube"));
    constexpr Point sample(.4F, .05F, .1F);
    constexpr std::size_t count = 1024;
    std::vector<Point> probes(count, sample);
    EXPECT_EQ(bone.prepare(probes, device), probes.size());
    bone.separate(probes, { }, clearance);
    EXPECT_NEAR(glm::dot(probes.front(), lateral), .501F, distanceTolerance);
}
}

namespace LegStudy {
/// @brief Check a slow interval inside a fast sequence.
/// @details Reject incomplete samples and non-positive durations before comparing rates.
TEST(ArticulationRate, SlowWindow)
{
    constexpr double fast         = 5;
    constexpr double slow         = 20;
    constexpr std::size_t windows = 3;
    std::vector<double> samples(windows * targetHz, fast);
    std::fill_n(samples.begin() + targetHz, targetHz, slow);
    const orion::Cadence cadence = orion::cadence(samples, targetHz);
    EXPECT_GT(cadence.meanHz, 60);
    EXPECT_NEAR(cadence.minimumHz, 50, 1.e-7);
}

/// @brief Reject incomplete and invalid samples.
/// @details A partial series cannot establish the required frequency.
TEST(ArticulationRate, InvalidInput)
{
    std::vector<double> samples(targetHz, 1);
    const auto rejected = [&](std::size_t window) {
        try {
            const orion::Cadence result = orion::cadence(samples, window);
            ADD_FAILURE() << "Unexpected measured frequency " << result.meanHz;
            return false;
        } catch (const std::invalid_argument&) {
            return true;
        }
    };
    const bool incomplete = rejected(samples.size() + 1);
    samples.at(1)         = 0;
    EXPECT_TRUE(incomplete);
    EXPECT_TRUE(rejected(targetHz));
}
}

namespace LegStudy {
/// @brief Check thin unlit geometry with an unrelated camera and mesh.
/// @details Compare a repeated draw with an independent upload after an empty frame.
TEST(PoseCompute, StaticCoverage)
{
    Trial trial;
    trial.compareCoverage();
}

/// @brief Compare the vertex stream against a fresh upload.
/// @details Hold a frame across several poses. The original triangles must stay intact.
TEST(PoseCompute, RenderParity)
{
    Trial trial;
    trial.compare();
}

/// @brief Compare a moving surface with the processor reference.
/// @details Use the same joint hierarchy for contact, skinning and muscle contraction.
TEST(PoseCompute, ReferencePose)
{
    orion::Desktop desktop("Reference pose", true);
    orion::Renderer renderer;
    const orion::Skeleton bind = bindRig();
    const orion::Skeleton pose = articulate(bind, Settings { }.angles);
    const Tissues tissues      = measure(attachments(bind), pose);
    const Layer layer(bind, View::Bones);
    const orion::Mesh reference = layer.render(pose, tissues);
    Work work;
    orion::PoseDevice* device = renderer.poseDevice();
    layer.prepare(pose, tissues, work, device);
    layer.solve(pose, work);
    if (device != nullptr) {
        layer.normals(work, *device);
    }
    const orion::Mesh actual = layer.expand(work);
    ASSERT_TRUE((actual != nullptr) && (actual->size() == reference->size()));
    float maximum = 0;
    for (std::size_t i = 0; i < actual->size(); ++i) {
        maximum = std::max(maximum, glm::distance(reference->at(i).position, actual->at(i).position));
    }
    EXPECT_LT(maximum, distanceTolerance);
}
}
