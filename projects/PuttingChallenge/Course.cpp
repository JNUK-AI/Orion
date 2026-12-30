#include "Stage.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <orion/Frame.h>
#include <orion/World.h>
#include <string>

namespace PuttingChallenge {
namespace {
/// @brief Make cloud banks and rolling hills.
/// @details Project the scenery behind the two camera positions.
/// @param stage Destination.
void horizon(Stage& stage)
{
    Model m;
    const auto tint = [](float x, float y, Colour c) { return orion::Vertex { { x, y, -165 }, { 0, 0, 1 }, rgb(c) }; };
    m.patch(
        { tint(-320, -160, 0xdcf5efU), tint(320, -160, 0xdcf5efU), tint(320, 0, 0xc1ecf8U), tint(-320, 0, 0xc1ecf8U) });
    m.patch({ tint(-320, 0, 0xc1ecf8U), tint(320, 0, 0xc1ecf8U), tint(320, 46, 0x7acbf3U), tint(-320, 46, 0x7acbf3U) });
    m.patch(
        { tint(-320, 46, 0x7acbf3U), tint(320, 46, 0x7acbf3U), tint(320, 650, 0x2668b8U), tint(-320, 650, 0x2668b8U) });
    stage.add("sky", m, 0, 0);
    oval(m, 0xfffdf1U, { 0, 0, 0 }, { 5.5F, .55F, 1.1F });
    oval(m, 0xfffdf1U, { -2.4F, .55F, 0 }, { 1.8F, 1.05F, 1.4F });
    oval(m, 0xfffdf1U, { .1F, 1.1F, 0 }, { 2.1F, 1.92F, 1.8F });
    oval(m, 0xfffdf1U, { 2.4F, .25F, 0 }, { 1.4F, 1, 1 });
    stage.add("cloud", m, .055F, .18F);
    oval(m, 0x549e86U, { 0, 0, 0 }, { 1, 1, 1 });
    stage.add("hill", m, .12F, .2F);
    oval(m, 0x87bd63U, { 0, 0, 0 }, { 1, 1, 1 });
    stage.add("bank", m, .1F, .25F);
    m.tube(rgb(0x623839U), { 0, 0, 0 }, { 0, 3, 0 }, .22F, 10, .13F);
    m.tube(rgb(0x623839U), { 0, 1.1F, 0 }, { .78F, 2.6F, 0 }, .12F, 9, .06F);
    m.tube(rgb(0x623839U), { 0, 1.4F, 0 }, { -.85F, 2.54F, 0 }, .11F, 9, .07F);
    oval(m, 0x23745bU, { 0, 2.85F, 0 }, { 1.36F, 1.1F, 1.12F });
    oval(m, 0x308963U, { -.71F, 3.27F, .05F }, { 1.02F, 1.34F, 1.13F });
    oval(m, 0x2b835cU, { .94F, 3.08F, 0 }, { 1.02F, 1.13F, 1.01F });
    oval(m, 0x399861U, { .22F, 4.07F, -.21F }, { 1.17F, 1.47F, 1.18F });
    oval(m, 0x479e5FU, { -.05F, 3.73F, .68F }, { .72F, .84F, .67F });
    stage.add("elm", m, .24F, .48F);
    oval(m, 0x60a44eU, { .27F, -.022F, 0 }, { 1.69F, .004F, .7F });
    stage.add("tree shade", m, 0, 0);
    oval(m, 0x579451U, { 0, 0, 0 }, { 1, .75F, .82F });
    stage.add("shrub", m, .18F, .5F);
}

/// @brief Construct the green and flag.
/// @details Use concentric rings for the fringe and the cut grass.
/// @param stage Destination.
void green(Stage& stage)
{
    Model m;
    m.box(rgb(0x81bf52U), { 0, -.12F, -25 }, { 150, .18F, 150 });
    m.tube(rgb(0x47935cU), { 0, -.05F, -3.3F }, { 0, -.015F, -3.3F }, 5.15F, 128);
    m.tube(rgb(0x65b659U), { 0, -.02F, -3.3F }, { 0, -.007F, -3.3F }, 5.1F, 128);
    m.tube(rgb(0xabda70U), { 0, -.01F, -3.3F }, { 0, 0, -3.3F }, 4.81F, 128);
    for (int i = 1; i < 13; ++i) {
        const float h      = .0001F * static_cast<float>(i);
        const float radius = 4.81F - 4000 * h * .85F;
        m.tube(rgb(i % 2 == 0 ? 0xabda70U : 0xa6d66cU), { 0, 0, -3.3F }, { 0, h, -3.3F }, radius, 100);
    }
    oval(m, 0x579a50U, { .61F, .003F, -5.53F }, { .71F, .001F, .052F });
    oval(m, ink, { .49F, .006F, -5.53F }, { .111F, .002F, .111F });
    m.tube(rgb(ink), { .49F, .006F, -5.53F }, { .49F, 2.18F, -5.53F }, .022F, 12);
    for (int i = 0; i < 4; ++i) {
        const float y = .25F + static_cast<float>(i) * .42F;
        m.tube(rgb(white), { .49F, y, -5.53F }, { .49F, y + .21F, -5.53F }, .023F, 12);
    }
    oval(m, ink, { .49F, 2.18F, -5.53F }, Point(.041F));
    oval(m, 0xf9e2a9U, { 4.45F, -.08F, -7.5F }, { 2.15F, .08F, 1.2F });

    for (int i = 0; i < 60; ++i) {
        const float f = static_cast<float>(i);
        const Point foot(6 * std::sin(f * 18), -.03F, -8.6F - 4.5F * std::abs(std::cos(f)));
        for (float side : { -1.F, 0.F, 1.F }) {
            m.triangle(rgb(0x629b48U), foot, foot + Point(.075F * side, .061F + .035F * std::sin(f + side), 0),
                foot + Point(.04F, 0, 0));
        }
    }
    stage.add("green", m, 0, 0);
    oval(m, 0x619847U, { 0, 0, 0 }, { .052F, .001F, .045F });
    stage.add("tee shade", m, 0, 0);
    m.triangle(rgb(0xff542cU), { 0, 0, 0 }, { -.86F, -.21F, .11F }, { 0, -.46F, 0 });
    m.triangle(rgb(0xffbc23U), { 0, 0, .002F }, { -.86F, -.21F, .112F }, { 0, -.32F, .002F });
    stage.add("flag", m, 0);
}

/// @brief Detail the saloon body.
/// @details Put the bonnet towards the camera.
/// @param m Destination.
/// @param colour Body finish.
void body(Model& m, Colour colour)
{
    const Point shell = rgb(colour);
    m.box(shell, { 0, .61F, 0 }, { 1.87F, .62F, 4.27F });
    m.box(shell, { 0, .92F, 0 }, { 1.84F, .078F, 4.22F });
    m.box(rgb(ink), { 0, .62F, 2.14F }, { 1.8F, .28F, .035F });
    m.box(rgb(0xc3d2dcU), { 0, .38F, 2.145F }, { 1.94F, .134F, .13F });
    m.box(rgb(ink), { 0, .41F, 2.213F }, { 1.94F, .035F, .01F });
    m.box(rgb(0xffcb62U), { 0, .398F, 2.23F }, { .4F, .155F, .02F });
    for (int i = -2; i <= 2; ++i) {
        m.box(rgb(0x8c9fb1U), { 0, .623F + static_cast<float>(i) * .05F, 2.165F }, { .86F, .016F, .012F });
    }
    for (float side : { -1.F, 1.F }) {
        m.box(rgb(0xffe4a2U), { side * .694F, .627F, 2.166F }, { .383F, .195F, .03F });
        m.box(rgb(white), { side * .686F, .667F, 2.184F }, { .342F, .082F, .011F });
        m.box(rgb(0xff8026U), { side * .817F, .48F, 2.17F }, { .149F, .056F, .027F });
        m.box(rgb(ink), { side * .937F, .55F, 0 }, { .01F, .047F, 4.17F });
        m.box(rgb(ink), { side * .947F, 1.017F, .704F }, { .21F, .14F, .106F });
        for (float z : { -1.39F, 1.39F }) {
            m.tube(rgb(ink), { side * .76F, .33F, z }, { side * .97F, .33F, z }, .328F, 20);
            m.tube(rgb(0xb4c5cfU), { side * .97F, .33F, z }, { side * .99F, .33F, z }, .176F, 16);
        }
    }
}

/// @brief Add framed windows.
/// @details Paint reflections on the windscreen.
/// @param m Destination.
/// @param colour Roof paint.
void windows(Model& m, Colour colour)
{
    const Point glass = rgb(0x486b8aU);
    m.box(rgb(colour), { 0, 1.499F, -.272F }, { 1.59F, .105F, 1.729F });
    for (float side : { -1.F, 1.F }) {
        const Point a(.886F * side, .955F, 1.13F);
        const Point b(.773F * side, 1.46F, .557F);
        const Point c(.773F * side, 1.46F, -1.12F);
        const Point d(.886F * side, .955F, -1.6F);
        m.quad(glass, a, b, c, d);
        m.tube(rgb(colour), a, b, .048F, 8);
        m.tube(rgb(colour), c, d, .067F, 8);
        m.tube(rgb(ink), glm::mix(a, d, .51F), glm::mix(b, c, .51F), .035F, 8);
        m.box(rgb(ink), { side * .941F, .823F, -.18F }, { .023F, .043F, .205F });
    }
    m.quad(rgb(0x95c4ddU), { -.886F, .955F, 1.13F }, { .886F, .955F, 1.13F }, { .773F, 1.46F, .557F },
        { -.773F, 1.46F, .557F });
    m.quad(
        glass, { -.886F, .955F, -1.6F }, { .886F, .955F, -1.6F }, { .773F, 1.46F, -1.12F }, { -.773F, 1.46F, -1.12F });
    m.quad(rgb(0xd3ecf2U), { -.75F, .96F, 1.13F }, { -.41F, .96F, 1.13F }, { .18F, 1.46F, .565F },
        { -.16F, 1.46F, .565F });
    m.quad(
        rgb(0xd3ecf2U), { -.29F, .96F, 1.13F }, { -.21F, .96F, 1.13F }, { .38F, 1.46F, .565F }, { .3F, 1.46F, .565F });
}

/// @brief Build two rows of parking bays.
/// @details Each car shares one of eight body finishes.
/// @param stage Destination.
void parking(Stage& stage)
{
    Model m;
    m.box(rgb(0xbba69bU), { 0, -.04F, -57 }, { 19, .08F, 44 });
    for (float side : { -1.F, 1.F }) {
        m.box(rgb(0xeddbbcU), { side * 9.5F, .068F, -57 }, { .31F, .22F, 44 });
        for (int i = 0; i <= 14; ++i) {
            const float z = -36.F - static_cast<float>(i) * 2.9F;
            m.box(rgb(0xffedc3U), { side * 5.95F, .002F, z }, { 5.45F, .004F, .072F });
        }
    }
    m.box(rgb(0x7db454U), { 0, -.25F, -57 }, { 200, .48F, 200 });
    stage.add("asphalt", m, 0, 0);
    int i = 0;
    for (Colour colour : { 0xee835aU, 0x83caa8U, 0x405087U, 0xffbb39U, 0xb94232U, 0xffe6baU, 0x638fd0U, 0xb66f94U }) {
        oval(m, 0x836f70U, { .14F, .008F, -.03F }, { 1.32F, .007F, 2.6F });
        body(m, colour);
        windows(m, colour);
        stage.add("saloon" + std::to_string(i), m);
        ++i;
    }
}

/// @brief Place distant scenery.
/// @details The sky stays behind the camera path.
/// @param stage Current frame.
/// @param z Centre of the horizon in metres.
void distance(Stage& stage, float z)
{
    stage.put("sky");
    for (int i = -4; i <= 4; ++i) {
        const float x = static_cast<float>(i);
        stage.put("hill", pose({ x * 14, -3.1F, z - 56 }, { }, { 13, 7 + 3 * std::sin(x * 1.6F), 11 }));
        stage.put("bank", pose({ x * 11, -3, z - 40 }, { }, { 10, 6 + 1.9F * std::sin(x * 2), 11 }));
        stage.put("cloud", pose({ x * 17 - 2, 7 + 3.3F * std::cos(x * 5), z - 65 }, { }, { 1.5F, 1, 1 }));
    }
}

/// @brief Arrange trees beside the green.
/// @details Keep the flag clear of the tree line.
/// @param stage Current frame.
/// @param time Elapsed seconds.
void course(Stage& stage, float time)
{
    distance(stage, 0);
    stage.put("green");
    stage.put("flag", pose({ .49F, 2.15F, -5.53F }, { 0, 16 * std::sin(time * 3), 2 * std::sin(time * 4) }));
    stage.put("bank", pose({ 9, -4, -20 }, { }, { 12, 6, 7 }));
    stage.put("bank", pose({ -12, -4, -19 }, { }, { 12, 5, 8 }));
    for (float side : { -1.F, 1.F }) {
        for (int i = 0; i < 8; ++i) {
            const float f    = static_cast<float>(i);
            const float size = .63F + .29F * std::sin(f * 7.7F + side);
            stage.put("tree shade", pose({ side * (5.65F + f * 1.35F), 0, -13 - f * 1.6F - side * 2 }));
            stage.put("elm",
                pose({ side * (5.65F + f * 1.35F), -.1F, -13 - f * 1.6F - side * 2 }, { 0, 65 * f, 0 }, Point(size)));
        }
    }
}

/// @brief Arrange the cars beside the flight path.
/// @details Vary the paint, attitude and roof height in each bay.
/// @param stage Current frame.
void lot(Stage& stage)
{
    distance(stage, -62);
    stage.put("cloud", pose({ -11, 23, -54 }, { }, { 1.36F, 1, 1 }));
    stage.put("cloud", pose({ 14, 18, -57 }, { }, { 1.6F, .9F, 1 }));
    stage.put("asphalt");
    for (int i = 0; i < 14; ++i) {
        const float f = static_cast<float>(i);
        for (int side : { -1, 1 }) {
            const float sign   = static_cast<float>(side);
            const float z      = -37.45F - 2.9F * f;
            const float offset = .16F * std::sin(f * 5 + sign);
            const Point location(sign * (5.53F + offset), .002F, z);
            const Point size(1, 1 + offset * .67F, 1);
            stage.put("saloon" + std::to_string((i * 3 + i / 4 + 4 + side * 2) % 8),
                pose(location, { 0, -sign * 81 + 12 * offset, 0 }, size));
            stage.put("elm", pose({ sign * 11, 0, z }, { 0, 35 * f, 0 }, Point(1.02F + offset)));
        }
    }
    for (int i = -3; i <= 3; ++i) {
        const float f = static_cast<float>(i);
        stage.put("elm",
            pose({ f * 4, 0, -82 - 3 * std::cos(2 * f) }, { 0, 28 * f, 0 }, Point(.93F + .41F * std::sin(2 * f))));
        stage.put("shrub", pose({ f * 4, 0, -80 }, { }, { 2.7F, 1.5F + .4F * std::sin(f), 1.7F }));
    }
}
}
void landscape(Stage& stage)
{
    horizon(stage);
    green(stage);
    parking(stage);
    Model m;
    oval(m, white, { }, Point(1));
    stage.add("ball", m, .17F, .9F);
    oval(m, 0x775f63U, { }, Point(1));
    stage.add("contact", m, 0, 0);
}
namespace {
constexpr float impact  = 27.15F; ///< Strike in seconds.
constexpr float landing = 29.29F; ///< First ground contact in seconds.
constexpr Point tee { .126F, .037F, 0 }; ///< Ball centre on the green in metres.

/// @brief Sample a gravity arc.
/// @details The audio sets the interval between successive contacts.
/// @param time Sample time in seconds.
/// @param start Launch time in seconds.
/// @param end Contact time in seconds.
/// @return Height above the contact plane in metres.
float arc(float time, float start, float end)
{
    return 4.905F * (time - start) * (end - time);
}

/// @brief Follow the ball to rest.
/// @details Reduce forward speed after the first impact. Roll to a stop after the last bounce.
/// @param time Elapsed seconds.
/// @return Ball centre in metres.
Point trajectory(float time)
{
    if (time < impact) {
        return tee;
    }
    if (time < landing) {
        return tee + Point(0, arc(time, impact, landing), -22 * (time - impact));
    }
    constexpr std::array times { landing, 30.29F, 30.99F, 31.52F, 31.85F, 32.15F };
    float h = 0;
    for (std::size_t i = 1; i < times.size(); ++i) {
        if (time < times.at(i)) {
            h = arc(time, times.at(i - 1), times.at(i));
            break;
        }
    }
    const float travel         = std::min(time - landing, 3.95F);
    const float distanceMetres = 8 * travel * (1 - travel / 7.9F);
    return { .126F + .045F * distanceMetres, .081F + h, -22 * (landing - impact) - distanceMetres };
}

/// @brief Tilt up and track the drive.
/// @details Cut from the green to a chase camera. Ease the lens back as the ball comes to rest.
/// @param time Elapsed seconds.
/// @param ball Current ball centre.
/// @return Active shot.
orion::View camera(float time, Point ball)
{
    const float tilt = glm::smoothstep(impact, impact + .2F, time);
    const Point start(0, 1.69F, 4.6F);
    if (time < impact + .2F) {
        return { start, glm::mix(Point(0, .9F, 0), ball, tilt), { 0, 1, 0 }, 33 };
    }
    const float lower  = glm::smoothstep(27.89F, 29.12F, time);
    const float wide   = glm::smoothstep(29.33F, 33.16F, time);
    const float settle = glm::smoothstep(28.6F, 29.24F, time);
    const float drift  = glm::smoothstep(31.1F, 36.6F, time);
    const Point eye(-1.58F * lower - .33F * drift, .28F + 2.84F * lower + .36F * wide,
        ball.z + 4.3F + 1.22F * lower + 1.58F * wide + .55F * drift);
    const Point focus(ball.x - .23F * wide, glm::mix(ball.y, .51F + .37F * ball.y, settle) + .44F * wide, ball.z);
    return { eye, focus, { 0, 1, 0 }, 39 + 10 * lower + 2 * wide };
}
}
orion::View viewpoint(float time)
{
    return camera(time, trajectory(time));
}

void shot(Stage& stage, float time)
{
    const Point ball = trajectory(time);
    stage.frame.view = camera(time, ball);
    if (time < impact + .2F) {
        course(stage, time);
        stage.put("tee shade", pose({ ball.x + .13F * ball.y, .003F, ball.z }));
    } else {
        lot(stage);
    }
    const float size = .035F + .045F * glm::smoothstep(27.25F, 28.75F, time);
    stage.put("ball", pose(ball, { }, Point(size)));
    if (time > 28.8F) {
        const float r = .119F + .043F * ball.y;
        stage.put("contact", pose({ ball.x + .065F * ball.y, .008F, ball.z }, { }, { r, .007F, r }));
    }
}
}
