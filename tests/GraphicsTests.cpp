#include "../src/orion/graphics/VertexLayout.h"
#include "FrameProbe.h"
#include "RasterChecks.h"
#include "RasterSamples.h"
#include "orion/Frame.h"
#include "orion/World.h"
#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_uint4_sized.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>
#include <initializer_list>
#include <limits>
#include <memory>
#include <orion/Desktop.h>
#include <orion/Renderer.h>
#include <orion/Simulation.h>
#include <stdexcept>
#include <utility>
#include <vector>

/// @file
/// @brief Checks multisample picking, detail maps, translucency and shadows.

namespace orion::Tests::rasterChecks {
namespace {
/// @brief Check the signed byte range without a large allocation.
/// @details Preserve the interleaved fast path and the separate OpenGL 3.3 path.
TEST(Raster, VertexStreamRange)
{
    EXPECT_EQ(sizeof(Vertex), 64U);
    EXPECT_EQ(sizeof(glm::vec3), 12U);
    constexpr std::size_t limit    = static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());
    constexpr std::size_t packed   = limit / sizeof(Vertex);
    constexpr std::size_t separate = limit / sizeof(glm::vec3);
    EXPECT_TRUE(graphics::useInterleaved(packed, true));
    EXPECT_FALSE(graphics::useInterleaved(packed, false));
    EXPECT_FALSE(graphics::useInterleaved(packed + 1U, true));
    EXPECT_FALSE(graphics::useInterleaved(separate, true));
    EXPECT_THROW(checkEqual(graphics::useInterleaved(separate + 1U, true), false), std::length_error);
    EXPECT_THROW(
        checkEqual(graphics::useInterleaved(std::numeric_limits<std::size_t>::max(), false), false), std::length_error);
}

/// @brief Check multisample identity.
/// @details Reverse draw order while checking nearest sample selection.
/// @param renderer Renderer for the active graphics context.
/// @param frame Frame for the current operation.
/// @param front Input front.
/// @param back Input back.
void checkMultisampleIdentity(Renderer& renderer, Frame& frame, const Id& front, const Id& back)
{
    for (int size : { 65, 93 }) {
        int centre = size / 2;
        renderer.render(frame, size, size);
        glm::u8vec4 edge = renderer.pixel(centre, centre);
        if (renderer.samples() > 1) {
            checkGreater(channel(edge, 0), 0);
            checkGreater(channel(edge, 2), 0);
        }
        checkNear(channel(edge, 0) + channel(edge, 2), opaqueByte, 1);
        checkEqual(renderer.pick(centre, centre), static_cast<bool>(channel(edge, 0)) ? front : back);
        checkEqual(renderer.pick(centre + 1, centre), back);
        std::swap(frame.draws.at(0), frame.draws.at(1));
    }
}

/// @brief Check the requested sample count and rejection path.
/// @details A rejected request keeps the current count.
/// @param renderer Current graphics context.
/// @param requested Sample count to check.
/// @return Active samples per pixel.
int checkSetting(Renderer& renderer, int requested)
{
    constexpr int invalidSamples = 3;
    renderer.setSamples(requested);
    int count = renderer.samples();
    checkEqual(count, std::min(requested, renderer.maxSamples()));
    bool rejected = false;
    try {
        renderer.setSamples(invalidSamples);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    checkEqual(rejected, true);
    checkEqual(renderer.samples(), count);
    return count;
}

/// @brief Check edge fractions.
/// @details Compare the resolved colour with actual sample coverage.
/// @param frame Frame for the current operation.
/// @param renderer Renderer for the active graphics context.
/// @param front Input front.
/// @param back Input back.
void checkEdgeFractions(Frame& frame, Renderer& renderer, const Id& front, const Id& back)
{
    // Move a straight edge through one pixel. Its red fraction must be an
    // integral number of samples, even when the driver rounds storage up.
    Mesh unlit = frame.draws.front().surface.mesh;
    auto lit   = std::make_shared<std::vector<Vertex>>(*unlit);
    for (Vertex& vertex : *lit) {
        vertex.unlit = 0;
    }
    for (int requested : { 2, 8, 4 }) {
        SCOPED_TRACE(requested);
        const int count = checkSetting(renderer, requested);
        bool partial    = false;
        for (int offset = -sampleRadius; offset <= sampleRadius; ++offset) {
            translation(frame.draws.front().model, 0)
                = spanMetres * static_cast<float>(offset) / (subdivisions * edgeSize);
            renderer.render(frame, edgeSize, edgeSize);
            glm::u8vec4 edge = renderer.pixel(edgeCentre, edgeCentre);
            int covered = static_cast<int>(std::round(static_cast<float>(channel(edge, 0) * count) / channelScale));
            checkNear(channel(edge, 0), channelScale * static_cast<float>(covered) / static_cast<float>(count), 1);
            checkNear(channel(edge, 0) + channel(edge, 2), opaqueByte, 1);
            checkEqual(renderer.pick(edgeCentre, edgeCentre), static_cast<bool>(covered) ? front : back);
            if ((covered > 0) && (covered < count) && !partial) {
                // Lighting must preserve the first thin hit and the blue
                // backing visible through the remaining samples.
                frame.draws.front().surface.mesh = lit;
                renderer.render(frame, edgeSize, edgeSize);
                glm::u8vec4 shaded = renderer.pixel(edgeCentre, edgeCentre);
                checkGreater(channel(shaded, 0), 0);
                checkEqual(channel(shaded, 2) >= channel(edge, 2), true);
                checkEqual(renderer.pick(edgeCentre, edgeCentre), front);
                checkEqual(renderer.pick(neighbour, edgeCentre), back);
                frame.draws.front().surface.mesh = unlit;
                partial                          = true;
            }
        }
        checkEqual((count <= 1) || partial, true);
    }
}

/// @brief Build a solid triangle for edge sampling.
/// @details The surface shares the allocated mesh.
/// @param points Corner positions in metres.
/// @param colour Linear vertex colour.
/// @return Unlit test surface.
Surface edgeTriangle(std::initializer_list<glm::vec3> points, glm::vec3 colour)
{
    auto vertices = std::make_shared<std::vector<Vertex>>();
    for (glm::vec3 point : points) {
        vertices->push_back({ .position = point, .normal = { 0, 0, 1 }, .tint = colour, .unlit = 1 });
    }
    Surface surface;
    surface.mesh  = vertices;
    surface.color = glm::vec3(1);
    return surface;
}

/// @brief Resolve partial colour coverage and the nearest integer ID independently.
/// @details A red triangle ends at the centre of a pixel above a blue triangle.
/// Reversing the submission order and removing the backing must preserve the edge hit.
TEST(Raster, MultisampleEdgesPreserveNearestIdentity)
{
    Desktop desktop("Multisample edges", true);
    Renderer renderer;
    checkEqual(renderer.samples(), std::min(defaultSamples, renderer.maxSamples()));
    Frame frame;
    frame.view.eye         = { 0, 0, 2 };
    frame.view.verticalFov = rightAngle;
    constexpr Id front     = 0xf0012345U;
    constexpr Id back      = 0x80000003U;

    frame.draws.push_back({ .id = front,
        .model                  = glm::mat4(1),
        .surface                = edgeTriangle(
            { { -frontExtent, -frontExtent, 0 }, { 0, -frontExtent, 0 }, { 0, frontExtent, 0 } }, { 1, 0, 0 }) });
    frame.draws.push_back({ .id = back,
        .model                  = glm::mat4(1),
        .surface                = edgeTriangle(
            { { -backingExtent, -backingExtent, -1 }, { backingExtent, -backingExtent, -1 }, { 0, backingExtent, -1 } },
            { 0, 0, 1 }) });
    checkMultisampleIdentity(renderer, frame, front, back);
    checkEdgeFractions(frame, renderer, front, back);
    translation(frame.draws.front().model, 0) = 0;
    frame.draws.pop_back();
    renderer.render(frame, edgeSize, edgeSize, true);
    if (renderer.samples() > 1) {
        checkEqual(renderer.pick(edgeCentre, edgeCentre), front);
        // Opacity reaches zero at the pixel centre. Covered samples to the
        // left are still visible, so interpolation must stay inside the face.
        auto fade                          = std::make_shared<std::vector<Vertex>>(*frame.draws.front().surface.mesh);
        channel(fade->front().position, 0) = -fadeOffset;
        (*fade).at(1).opacity = (*fade).at(2).opacity = 0;
        frame.draws.front().surface.mesh              = fade;
        for (int requested : { 2, 4, 8 }) {
            renderer.setSamples(requested);
            renderer.render(frame, edgeSize, edgeSize, true);
            SCOPED_TRACE(requested);
            checkEqual(renderer.pick(edgeCentre, edgeCentre), front);
        }
    }
    checkEqual(renderer.pick(neighbour, edgeCentre), 0U);
    checkEqual(glGetError(), GL_NO_ERROR);
}

/// @brief Create the two detail layers.
/// @details Use a stripe and a uniform blue layer with the same material response.
/// @return Shared texture data for the trial.
std::shared_ptr<DetailMaps> detailLayers()
{
    auto maps  = std::make_shared<DetailMaps>();
    maps->size = tileWidth;
    maps->layers.resize(2);
    for (int i = 0; i < texelCount; ++i) {
        maps->layers.at(0).colour.push_back(i % tileWidth < 2
                ? glm::u8vec4(halfChannel, lowChannel, lowChannel, opaqueByte)
                : glm::u8vec4(lowChannel, halfChannel, lowChannel, opaqueByte));
        maps->layers.at(1).colour.emplace_back(lowChannel, lowChannel, halfChannel, opaqueByte);
        for (DetailLayer& layer : maps->layers) {
            layer.response.emplace_back(halfChannel, halfChannel, 0, opaqueByte);
        }
    }
    return maps;
}

/// @brief Check repeating detail, layer selection, filtering and picking.
/// @details Two halves of a square use different maps. Move the mesh and shrink the
/// alternating stripes below pixel size, then switch to the original plain triangle list.
TEST(Raster, DetailFollowsGeometryAndFiltersAtDistance)
{
    Desktop desktop("Detail", true);
    Renderer renderer;
    Registry registry;
    std::shared_ptr<DetailMaps> maps = detailLayers();
    auto mesh                        = std::make_shared<std::vector<Vertex>>(*registry.mesh("Plane"));
    for (std::size_t i = 0; i < mesh->size(); ++i) {
        Vertex& vertex = mesh->at(i);
        vertex.detail  = static_cast<unsigned int>(i < triangleSize ? 1 : 2);
        vertex.uv      = { 2 * channel(vertex.position, 0), channel(vertex.position, 2) };
    }
    registry.addMesh("Detail", mesh, maps);
    Frame frame { .view = { .eye = { 0, half, 0 }, .target = { }, .up = { 0, 0, -1 }, .verticalFov = rightAngle },
        .draws          = { { .id = detailId, .model = glm::mat4(1), .surface = registry.surface("Detail") } },
        .lights         = { } };
    Draw& draw         = frame.draws.front();
    draw.surface.color = glm::vec3(diffuse);
    renderer.render(frame, detailSize, detailSize);
    checkGreater(channel(renderer.pixel(probeColumn, probeRow), 0),
        channel(renderer.pixel(probeColumn, probeRow), 1) + colourMargin);
    checkGreater(channel(renderer.pixel(stripeColumn, probeRow), 1),
        channel(renderer.pixel(stripeColumn, probeRow), 0) + colourMargin);
    checkGreater(
        channel(renderer.pixel(probeRow, lowerRow), 2), channel(renderer.pixel(probeRow, lowerRow), 0) + colourMargin);
    translation(draw.model, 0) = shift;
    renderer.render(frame, detailSize, detailSize);
    checkGreater(channel(renderer.pixel(stripeColumn, probeRow), 0),
        channel(renderer.pixel(stripeColumn, probeRow), 1) + colourMargin);
    checkEqual(renderer.pick(stripeColumn, probeRow), detailPick);
    checkEqual(renderer.pick(probeColumn, probeRow), 0U);
    draw.model = glm::mat4(1);
    auto fine  = std::make_shared<std::vector<Vertex>>(*mesh);
    for (Vertex& vertex : *fine) {
        vertex.uv *= repeats;
    }
    draw.surface.mesh = fine;
    renderer.render(frame, detailSize, detailSize);
    glm::u8vec4 average = renderer.pixel(probeColumn, probeRow);
    checkNear(channel(average, 0), channel(average, 1), 2);
    checkGreater(channel(average, 0), channel(average, 2) + blendMargin);
    registry.setMesh(draw.surface, "Plane");
    renderer.render(frame, detailSize, detailSize);
    glm::u8vec4 plain = renderer.pixel(probeColumn, probeRow);
    checkEqual(channel(plain, 0), channel(plain, 2));
    checkGreater(channel(plain, 0), channel(average, 0));
    checkEqual(glGetError(), GL_NO_ERROR);
}

/// @brief Measure relief and reflectance independently of colour.
/// @details Tilt the sampled normal towards and away from a point light. Compare a
/// polished conductor and a matte dielectric under the same light with identical tint.
TEST(Raster, DetailChangesHighlightsWithoutMovingTheSurface)
{
    Desktop desktop("Mapped lighting", true);
    Renderer renderer;
    Registry registry;
    auto mesh = std::make_shared<std::vector<Vertex>>(*registry.mesh("Plane"));
    for (Vertex& vertex : *mesh) {
        vertex.detail = 1;
        vertex.uv     = { channel(vertex.position, 0), channel(vertex.position, 2) };
    }
    Frame frame { .view = { .eye = { 0, 1, 0 }, .target = { }, .up = { 0, 0, -1 } },
        .draws          = { },
        .lights         = { { .position = { 1, half, 0 }, .light = { .color = glm::vec3(1), .intensity = 2 } } } };
    auto sample = [&](int slope, int roughness, int metallic) {
        auto maps  = std::make_shared<DetailMaps>();
        maps->size = 1;
        maps->layers.push_back({ .colour = { { halfChannel, halfChannel, halfChannel, roughness } },
            .response                    = { { slope, halfChannel, metallic, opaqueByte } } });
        Surface surface;
        surface.mesh      = mesh;
        surface.details   = maps;
        surface.color     = glm::vec3(half);
        surface.roughness = 1;
        frame.draws       = { { .id = surfaceId, .model = glm::mat4(1), .surface = surface } };
        renderer.render(frame, edgeSize, edgeSize);
        checkEqual(renderer.pick(edgeCentre, edgeCentre), surfacePick);
        return static_cast<int>(channel(renderer.pixel(edgeCentre, edgeCentre), 1));
    };
    checkGreater(sample(brightSlope, opaqueByte, 0), sample(darkSlope, opaqueByte, 0) + highlightMargin);
    int polished = sample(slopeByte, polish, opaqueByte);
    checkGreater(polished, sample(slopeByte, opaqueByte, opaqueByte) + glossMargin);
    checkGreater(polished, sample(slopeByte, polish, 0) + minimumGain);
}

/// @brief Check depth and picking after a resize.
/// @details Varies draw order while sampling the nearest visible surface.
TEST(Raster, NearestPixelSurvivesResizeAndDrawOrder)
{
    Desktop desktop("Raster test", true);
    Renderer renderer;
    Registry registry;
    World world;
    Id near                                      = world.create("near");
    world.at(near).surface                       = registry.surface("Cube");
    selected(world, near).color                  = { 1, 0, 0 };
    Id far                                       = world.duplicate(near);
    channel(world.at(far).transform.position, 2) = -2;
    selected(world, far).color                   = { 0, 1, 0 };
    View view;
    view.eye = { 0, 0, viewDepth };
    for (int size : { 128, 257 }) {
        renderer.render(extract(world, view), size, size);
        checkEqual(renderer.pick(size / 2, size / 2), near);
        checkEqual(renderer.pick(2, 2), 0U);
        checkEqual(renderer.pick(-1, 0), 0U);
        glm::u8vec4 rgba = renderer.pixel(size / 2, size / 2);
        checkGreater(channel(rgba, 0), channel(rgba, 1));
        EXPECT_NE(renderer.texture(), 0U);
        Frame reversed = extract(world, view);
        std::swap(reversed.draws.at(0), reversed.draws.at(1));
        renderer.render(reversed, size, size);
        checkEqual(renderer.pick(size / 2, size / 2), near);
        checkEqual(renderer.pixel(size / 2, size / 2), rgba);
    }
    world.erase(near);
    renderer.render(extract(world, view), viewportSize, viewportSize);
    checkEqual(renderer.pick(viewportCentre, viewportCentre), far);
    checkGreater(channel(renderer.pixel(viewportCentre, viewportCentre), 1),
        channel(renderer.pixel(viewportCentre, viewportCentre), 0));
    renderer.present(viewportSize, viewportSize);
    checkEqual(glGetError(), GL_NO_ERROR);
}

/// @brief Check editor grid and picking coordinates.
/// @details Samples the top-left coordinate system and checks that grid pixels have no entity ID.
TEST(Raster, GridHasNoIdentityAndPickingUsesTopLeft)
{
    Desktop desktop("Grid test", true);
    Renderer renderer;
    Registry registry;
    World world;
    Id entity                                       = world.create("upper");
    channel(world.at(entity).transform.position, 1) = 1;
    world.at(entity).surface                        = registry.surface("Sphere");
    View view;
    view.eye = { 0, 0, viewDepth };
    renderer.render(extract(world, view), viewportSize, viewportSize, true, entity);
    checkEqual(renderer.pick(viewportCentre, upperPixel), entity);
    checkEqual(renderer.pick(viewportCentre, lowerPixel), 0U);
    renderer.render(extract(World(), { }), viewportSize, viewportSize, true);
    checkEqual(renderer.pick(viewportCentre, viewportCentre), 0U);
    checkEqual(glGetError(), GL_NO_ERROR);
}

/// @brief Stress a single dense translucent surface across successive frames.
/// @details Small peripheral triangles exercise submission without heavy overdraw.
/// A near red and far green triangle over opaque blue check sorting and picking.
TEST(Raster, DenseTranslucentSurface)
{
    Desktop desktop("Dense transparency", true);
    Renderer renderer;
    Frame frame;
    frame.view.eye = { 0, 0, viewDepth };
    auto vertices  = std::make_shared<std::vector<Vertex>>();
    auto triangle  = [&](float x, float z, float radius, glm::vec3 tint, float opacity) {
        for (glm::vec2 offset : { glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(0, 1) }) {
            vertices->push_back({ .position = { x + (channel(offset, 0) * radius), channel(offset, 1) * radius, z },
                .normal                     = { 0, 0, 1 },
                .tint                       = tint,
                .unlit                      = 1,
                .opacity                    = opacity });
        }
    };
    triangle(0, 0, 1, { 1, 0, 0 }, half);
    triangle(0, -2, 1, { 0, 0, 1 }, 1);
    for (int i = 0; i < layers; ++i) {
        triangle(1, -static_cast<float>(i) / layers, radiusMetres, { 1, 1, 1 }, half);
    }
    triangle(0, -1, 1, { 0, 1, 0 }, half);
    Surface surface;
    surface.mesh  = vertices;
    surface.color = glm::vec3(1);
    frame.draws.push_back({ .id = paneId, .model = glm::mat4(1), .surface = surface });
    // Interleave another surface at varying depths to exercise unequal runs.
    vertices = std::make_shared<std::vector<Vertex>>();
    for (int i = 1; i < layers; i += separatorStep) {
        triangle(-1, -static_cast<float>(i) / layers, radiusMetres, { 1, 1, 1 }, half);
    }
    std::size_t separators = vertices->size() / triangleSize;
    surface.mesh           = vertices;
    frame.draws.push_back({ .id = dividerId, .model = glm::mat4(1), .surface = surface });
    for (int size : { 65, 97, 129 }) {
        renderer.render(frame, size, size);
        checkEqual(renderer.translucentDraws(), (2 * separators) + 1);
        glm::u8vec4 pixel = renderer.pixel(size / 2, size / 2);
        checkNear(channel(pixel, 0), halfChannel, 1);
        checkNear(channel(pixel, 1), quarterChannel, 1);
        checkNear(channel(pixel, 2), quarterChannel, 1);
        checkEqual(renderer.pick(size / 2, size / 2), panePick);
    }
    frame.draws.clear();
    renderer.render(frame, edgeSize, edgeSize);
    checkEqual(renderer.translucentDraws(), 0U);
}

/// @brief Check layer ordering.
/// @details Check blended colour and picking at both resolutions.
/// @param renderer Renderer for the active graphics context.
/// @param frame Frame for the current operation.
/// @param pane Input pane.
void checkLayerOrdering(Renderer& renderer, Frame& frame, Id pane)
{
    for (int size : { 101, 151 }) {
        int centre = size / 2;
        renderer.render(frame, size, size);
        glm::u8vec4 pixel = renderer.pixel(centre, centre);
        checkNear(channel(pixel, 0), halfChannel, 1);
        checkNear(channel(pixel, 1), quarterChannel, 1);
        checkNear(channel(pixel, 2), quarterChannel, 1);
        checkEqual(channel(pixel, alpha), opaqueByte);
        EXPECT_LT(channel(renderer.pixel(centre - 6, centre), 0), channel(renderer.pixel(centre + 6, centre), 0));
        checkEqual(renderer.pick(centre, centre), pane);
        std::swap(frame.draws.at(0), frame.draws.at(1));
    }
}

/// @brief Build one translucent layer.
/// @details Use an unlit surface in the local XY plane.
/// @param z Depth in metres.
/// @param tint Linear vertex colour.
/// @param opacity Coverage fraction.
/// @return Three vertices in submission order.
std::vector<Vertex> paneTriangle(float z, glm::vec3 tint, float opacity)
{
    std::vector<Vertex> vertices;
    for (glm::vec3 point : { glm::vec3(-1, -1, z), glm::vec3(1, -1, z), glm::vec3(0, 1, z) }) {
        vertices.push_back({ .position = point, .normal = { 0, 0, 1 }, .tint = tint, .unlit = 1, .opacity = opacity });
    }
    return vertices;
}

/// @brief Check transparent colour and identity.
/// @details Draws overlapping layers and compares blended colour with the nearest visible picking result.
TEST(Raster, TranslucentLayersBlendAndPickInDepthOrder)
{
    Desktop desktop("Transparency test", true);
    Renderer renderer;
    Registry registry;
    World world;
    auto layer = [&](const char* name, std::vector<Vertex> vertices) {
        registry.addMesh(name, std::make_shared<const std::vector<Vertex>>(std::move(vertices)));
        Id entity                     = world.create(name);
        world.at(entity).surface      = registry.surface(name);
        selected(world, entity).color = glm::vec3(1);
        return entity;
    };

    // The front and back of one mesh straddle a second entity. At the
    // centre, interpolated half red over half green over blue is 2:1:1.
    std::vector<Vertex> red  = paneTriangle(0, { 1, 0, 0 }, half);
    red.at(0).opacity        = 0;
    red.at(1).opacity        = 1;
    std::vector<Vertex> blue = paneTriangle(-2, { 0, 0, 1 }, 1);
    red.insert(red.end(), blue.begin(), blue.end());
    Id pane                                         = layer("Pane and backing", red);
    Id middle                                       = layer("Middle", paneTriangle(0, { 0, 1, 0 }, half));
    channel(world.at(middle).transform.position, 2) = -1;
    Id invisible                                    = layer("Invisible", paneTriangle(1, { 1, 1, 1 }, 0));

    View view;
    view.eye    = { 0, 0, viewDepth };
    Frame frame = extract(world, view);
    checkLayerOrdering(renderer, frame, pane);
    channel(frame.view.eye, 2) = -viewDepth;
    renderer.render(frame, paneSize, paneSize);
    checkEqual(renderer.pixel(paneCentre, paneCentre), glm::u8vec4(0, 0, opaqueByte, opaqueByte));
    checkEqual(renderer.pick(paneCentre, paneCentre), pane);
    world.erase(pane);
    world.erase(middle);
    renderer.render(extract(world, view), paneSize, paneSize);
    checkEqual(renderer.pick(paneCentre, paneCentre), 0U);
    glm::u8vec4 background = renderer.pixel(paneCentre, paneCentre);
    world.erase(invisible);
    renderer.render(extract(world, view), paneSize, paneSize);
    checkEqual(renderer.pixel(paneCentre, paneCentre), background);
    checkEqual(glGetError(), GL_NO_ERROR);
}

/// @brief Check double-sided glass lighting.
/// @details Samples the reflected sky from both sides of a translucent pane.
TEST(Raster, LitPaneReflectsTheSkyFromBothSides)
{
    Desktop desktop("Glass test", true);
    Renderer renderer;
    Registry registry;
    auto mesh = std::make_shared<std::vector<Vertex>>(*registry.mesh("Plane"));
    for (Vertex& vertex : *mesh) {
        vertex.opacity = glassOpacity;
    }
    registry.addMesh("Glass", mesh);
    World world;
    Id pane                                       = world.create("Glass");
    world.at(pane).surface                        = registry.surface("Glass");
    selected(world, pane).color                   = glm::vec3(glassTint);
    channel(world.at(pane).transform.rotation, 0) = rightAngle;
    for (float side : { -1.F, 1.F }) {
        auto sample = [&](float height) {
            View view;
            view.eye = { 0, height, side * eyeDistance };
            // Subtract the background contribution at this camera angle.
            renderer.render(extract(World(), view), paneSize, paneSize);
            glm::u8vec4 background = renderer.pixel(paneCentre, paneCentre);
            renderer.render(extract(world, view), paneSize, paneSize);
            checkEqual(renderer.pick(paneCentre, paneCentre), pane);
            return static_cast<float>(channel(renderer.pixel(paneCentre, paneCentre), 2))
                - (glassTransmission * static_cast<float>(channel(background, 2)));
        };
        float sky    = sample(-1);
        float ground = sample(1);
        checkGreater(sky, ground + minimumGain);
    }
}

/// @brief Check shadow upload.
/// @details Replace caster geometry and verify resource invalidation.
/// @param frame Frame for the current operation.
/// @tparam ShadowTrianglesFn Callable for shadow triangles.
/// @param shadowTriangles Input shadow triangles.
/// @param cube Input cube.
/// @param registry Input registry.
template <typename ShadowTrianglesFn>
void checkShadowUpload(
    Frame& frame, const ShadowTrianglesFn& shadowTriangles, const GLuint& cube, const Registry& registry)
{
    // Replace the upload at a fixed pose. Only its solid part at +200 m counts.
    auto mixed = std::make_shared<std::vector<Vertex>>();
    for (int part = 0; part < parts; ++part) {
        for (Vertex vertex : *frame.draws.back().surface.mesh) {
            channel(vertex.position, 0) -= static_cast<float>(static_cast<bool>(part) ? rearOffset : frontOffset);
            vertex.opacity = part == 1 ? half : 1.F;
            vertex.unlit   = part == 2 ? 1.F : 0.F;
            mixed->push_back(vertex);
        }
    }
    frame.draws.back().surface.mesh = std::move(mixed);
    checkEqual(shadowTriangles(), (shadowCasters + (lampViews * 2U)) * cube);
    // Release the last reference. Its previous bounds must survive until invalidation.
    frame.draws.back().surface = registry.surface("Cube");
    checkEqual(shadowTriangles(), (cubeFaces + lampViews) * cube);
    checkEqual(glGetError(), GL_NO_ERROR);
}

/// @brief Count shadow triangles independently of driver speed.
/// @details Six nearby cubes occupy distinct faces of each lamp and all cascades. A distant
/// cube touches just the far cascade and one face per lamp. Subtract an unchanged frame to
/// exclude the colour and ambient passes from the query.
TEST(Raster, ShadowViewsCullAndReuseIndependentCasters)
{
    Desktop desktop("Shadow submissions", true);
    Renderer renderer;
    Registry registry;
    Frame frame;
    frame.view.eye = { 0, 0, eyeDepth };
    for (int i = 0; i < lampCount; ++i) {
        frame.lights.push_back({ .position = { 0, lampStep * static_cast<float>(i), 0 }, .light = { } });
    }
    for (int axis = 0; axis < axes; ++axis) {
        for (float sign : { -1.F, 1.F }) {
            glm::mat4 model(1);
            translation(model, axis) = sign * axisDistance;
            frame.draws.push_back(
                { .id = static_cast<Id>(frame.draws.size() + 1), .model = model, .surface = registry.surface("Cube") });
        }
    }
    frame.draws.push_back({ .id = distantId, .model = glm::mat4(1), .surface = registry.surface("Cube") });
    translation(frame.draws.back().model, 0) = distant;
    FrameProbe probe;
    auto shadowTriangles = [&] {
        GLuint first  = probe.measure(renderer, frame, edgeSize, edgeSize).triangles;
        GLuint stable = probe.measure(renderer, frame, edgeSize, edgeSize).triangles;
        return first - stable;
    };
    constexpr GLuint cube = 12;
    checkEqual(shadowTriangles(), ((cascades * cubeFaces) + 1U + (lampViews * shadowCasters)) * cube);
    std::swap(frame.draws.at(0), frame.draws.at(1));
    std::swap(frame.lights.at(1), frame.lights.at(2));
    checkEqual(shadowTriangles(), 0U);
    frame.lights.front().light.intensity *= 2;
    checkEqual(shadowTriangles(), 0U);
    channel(frame.lights.front().position, 0) = lampOffset;
    checkEqual(shadowTriangles(), affectedCasters * cube);
    translation(frame.draws.back().model, 0) = moved;
    checkEqual(shadowTriangles(), (shadowCasters + (lampViews * 2U)) * cube);
    // Crossing to -X also refreshes the vacated +X faces, each with one static cube.
    translation(frame.draws.back().model, 0) = -moved;
    checkEqual(shadowTriangles(), (shadowCasters + (lampViews * refreshedFaces)) * cube);
    frame.draws.pop_back();
    checkEqual(shadowTriangles(), (cubeFaces + lampViews) * cube);
    frame.draws.push_back({ .id = distantId, .model = glm::mat4(1), .surface = registry.surface("Cube") });
    translation(frame.draws.back().model, 0) = remote;
    checkEqual(shadowTriangles(), 0U);

    checkShadowUpload(frame, shadowTriangles, cube, registry);
}

/// @brief Check split shading.
/// @details Move the caster across cascade boundaries.
/// @param world World borrowed for the duration of the call.
/// @param box Input box.
/// @param renderer Renderer for the active graphics context.
/// @param floor Input floor.
/// @param nearShade Updated near shade.
void checkSplitShading(World& world, Id box, Renderer& renderer, Id floor, int& nearShade)
{
    for (float distance : { 3.F, 9.9F, 10.1F, 34.9F, 35.1F, 104.9F, 105.1F, 220.F }) {
        SCOPED_TRACE(distance);
        View view;
        view.eye    = glm::vec3(0, elevation, forward) * distance;
        auto sample = [&](float x) {
            world.at(box).transform.position = { x, height, depth };
            renderer.render(extract(world, view), referenceWidth, referenceHeight);
            checkEqual(renderer.pick(centreColumn, centreRow), floor);
            return channel(renderer.pixel(centreColumn, centreRow), 1);
        };
        int sunlight = sample(-clearDistance);
        int shade    = sample(2);
        checkGreater(sunlight, shade + shadowMargin);
        if (orion::exactEqual(distance, initialDistance)) {
            nearShade = shade;
        } else {
            checkNear(shade, nearShade, shadeTolerance);
        }
        checkNear(sample(-clearDistance), sunlight, 1);
    }
}

/// @brief Check sunlight visibility across the cascade range.
/// @details Move an opaque caster along and away from the light ray at several view depths.
/// The nearest view places the caster outside the camera frustum.
/// Hold the central pixel's footprint fixed when comparing shadow intensity across resizes.
TEST(Raster, CascadesTrackMovingCastersAcrossSplits)
{
    Desktop desktop("Shadow test", true);
    Renderer renderer;
    Registry registry;
    World world;
    Id floor                        = world.create("Receiver");
    world.at(floor).surface         = registry.surface("Plane");
    world.at(floor).transform.scale = { width, 1, length };
    Id box                          = world.create("Caster");
    world.at(box).surface           = registry.surface("Cube");
    world.at(box).transform.scale   = { boxScale, boxScale, boxScale };
    int nearShade                   = 0;
    checkSplitShading(world, box, renderer, floor, nearShade);

    // Keep the world fixed. Only camera motion can bring this caster into the near map.
    channel(world.at(box).transform.position, 0) = shiftedBox;
    View view;
    view.eye = { 0, eyeHeight, eyeOffset };
    renderer.render(extract(world, view), referenceWidth, referenceHeight);
    checkGreater(channel(renderer.pixel(centreColumn, centreRow), 1), nearShade + shadowMargin);
    channel(view.eye, 0) = channel(view.target, 0) = shiftedTarget;
    renderer.render(extract(world, view), referenceWidth, referenceHeight);
    checkNear(channel(renderer.pixel(centreColumn, centreRow), 1), nearShade, 1);
    // At full field of view the single pixel spans both shade and sunlight.
    // Compare against the same footprint with the caster moved clear.
    renderer.render(extract(world, view), 1, 1);
    checkEqual(renderer.pick(0, 0), floor);
    int wideShade                                = channel(renderer.pixel(0, 0), 1);
    channel(world.at(box).transform.position, 0) = channel(view.target, 0) - clearDistance;
    renderer.render(extract(world, view), 1, 1);
    checkEqual(renderer.pick(0, 0), floor);
    checkGreater(channel(renderer.pixel(0, 0), 1), wideShade);
    channel(world.at(box).transform.position, 0) = channel(view.target, 0) + 2;

    // Match the central pixel of the 151-row reference. At unit depth the
    // half-height of one pixel is tan(verticalFov / 2) divided by row count.
    float halfPixel = std::tan(glm::radians(view.verticalFov) * half) / referenceHeight;
    for (int size : { 151, 7, 3, 1, 151 }) {
        SCOPED_TRACE(size);
        view.verticalFov = glm::degrees(fullAngleFactor * std::atan(halfPixel * static_cast<float>(size)));
        renderer.render(extract(world, view), size, size);
        const int middle = size / 2;
        checkNear(channel(renderer.pixel(middle, middle), 1), nearShade, 1);
        checkEqual(renderer.pick(size / 2, size / 2), floor);
    }
    checkEqual(glGetError(), GL_NO_ERROR);
}

/// @brief Keep glazing and unlit sky geometry out of the directional shadow maps.
/// @details Swap geometry at a fixed transform to check both the shadow cache and material exclusions.
TEST(Raster, GlassAndUnlitSkyAdmitDaylight)
{
    Desktop desktop("Skylight test", true);
    Renderer renderer;
    Registry registry;
    World world;
    Id floor                                      = world.create("Receiver");
    world.at(floor).surface                       = registry.surface("Plane");
    Id roof                                       = world.create("Roof");
    channel(world.at(roof).transform.position, 1) = roofHeight;
    world.at(roof).transform.scale                = { roofSpan, 1, roofSpan };
    View view;
    view.eye    = { 0, observerHeight, initialDistance };
    auto sample = [&] {
        renderer.render(extract(world, view), paneSize, paneSize);
        checkEqual(renderer.pick(paneCentre, paneCentre), floor);
        return channel(renderer.pixel(paneCentre, paneCentre), 1);
    };
    int clearSky           = sample();
    world.at(roof).surface = registry.surface("Plane");
    checkGreater(clearSky - shadowMargin, sample());
    for (bool sky : { false, true }) {
        auto vertices = std::make_shared<std::vector<Vertex>>(*registry.mesh("Plane"));
        for (Vertex& vertex : *vertices) {
            vertex.unlit   = sky ? 1.F : 0.F;
            vertex.opacity = sky ? 1.F : glassOpacity;
        }
        selected(world, roof).mesh = vertices;
        checkNear(sample(), clearSky, 1);
    }
}

}
}
