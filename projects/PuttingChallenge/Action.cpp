#include "Rig.h"
#include "Stage.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <orion/Skeleton.h>
#include <string>
#include <utility>
#include <vector>

namespace PuttingChallenge {
namespace {
/// @brief Turn a model in the plane of two vectors.
/// @details Both directions have unit length.
/// @param from Initial direction.
/// @param target Final direction.
/// @return Orientation matrix.
Matrix align(Point from, Point target)
{
    return glm::mat4_cast(glm::quat(from, target));
}

/// @brief Append one arm, leg and hand in bind order.
/// @details The knees and elbows have perpendicular hinges. Straight links point down.
/// @param joints Skeleton definitions to extend.
/// @param side Lateral offset and parent indices.
void appendSide(std::vector<orion::Joint>& joints, const Side& side)
{
    const orion::JointLimit elbow { .axis = Point(1, 0, 0), .minimum = 0, .maximum = 2.68F };
    const orion::JointLimit knee { .axis = Point(1, 0, 0), .minimum = 0, .maximum = 2.42F };
    const Point shoulder(side.sign * .206F, .399F, 0);
    const Point hip(side.sign * hipOffset, -.036F, 0);
    constexpr orion::JointLimit knuckle { .maximum = 2.62F };
    constexpr orion::JointLimit tip { .axis = Point(1, 0, 0), .minimum = 0, .maximum = 1.24F };
    constexpr Point thumb(.042F, 0, .011F);
    constexpr orion::JointLimit opposition { .maximum = 1.65F };
    joints.push_back({ .parent = torso, .offset = shoulder });
    joints.push_back({ .parent = side.shoulder, .offset = { 0, -armLength, 0 }, .limit = elbow });
    joints.push_back({ .parent = side.elbow(), .offset = { 0, -armLength, 0 } });
    joints.push_back({ .parent = pelvis, .offset = hip });
    joints.push_back({ .parent = side.hip(), .offset = { 0, -legLength, 0 }, .limit = knee });
    joints.push_back({ .parent = side.knee(), .offset = { 0, -legLength, 0 } });
    for (float digit : { -1.F, 0.F, 1.F }) {
        const Point base(.039F * digit, .047F, 0);
        joints.push_back({ .parent = side.wrist(), .offset = base, .limit = knuckle });
        joints.push_back({ .parent = joints.size() - 1, .offset = { 0, fingerLength, 0 }, .limit = tip });
    }
    joints.push_back({ .parent = side.wrist(), .offset = thumb, .limit = opposition });
}

/// @brief Attach a unit length mesh to a rigid joint.
/// @details The scale is constant for every pose.
/// @param stage Current frame.
/// @param root Translation of the belt.
/// @param key Registered attachment.
/// @param joint Index in the golfer skeleton.
/// @param length Signed rest length along local Y in metres.
void segment(Stage& stage, const Matrix& root, const std::string& key, std::size_t joint, float length)
{
    const Matrix flip = length < 0 ? pose({ }, { 180, 0, 0 }) : Matrix(1);
    stage.put(key, root * stage.rig.matrix(joint) * flip * pose({ }, { }, { 1, std::abs(length), 1 }));
}

/// @brief Set the active swing pose.
/// @details The two rotation phases meet when the club face reaches the ball.
struct Beat final {
    float ready; ///< Address fraction.
    float wind; ///< Backswing fraction.
    float finish; ///< Follow through fraction.
    float greet; ///< Gesture fraction.
    float turn; ///< Facing in degrees.
};

/// @brief Synchronise the performance to the spoken prompts.
/// @details Allow a brief pause at the top of the backswing.
/// @param time Time in seconds.
/// @return Weight of each pose.
Beat beats(float time)
{
    const float ready = glm::smoothstep(6.27F, 6.78F, time) - glm::smoothstep(9.05F, 9.58F, time)
        + glm::smoothstep(11.64F, 12.02F, time);
    const float wind   = glm::smoothstep(26.18F, 26.84F, time) - glm::smoothstep(26.95F, 27.18F, time);
    const float finish = glm::smoothstep(27.11F, 27.38F, time);
    const float greet  = 1 - glm::smoothstep(4.5F, 5.43F, time) + glm::smoothstep(9.55F, 9.98F, time)
        - glm::smoothstep(10.92F, 11.48F, time);
    const float turn = 8 + (63 * ready) - (64 * wind) + (65 * finish) - (17 * greet);
    return { .ready = ready, .wind = wind, .finish = finish, .greet = greet, .turn = turn };
}

/// @brief Solve each knee towards its toe and pose the shoe.
/// @details Keep both link lengths fixed as the golfer steps.
/// @param stage Current frame.
/// @param root Belt translation.
/// @param beat Stance and turn weights.
void lower(Stage& stage, const Matrix& root, const Beat& beat)
{
    orion::Skeleton& rig = stage.rig;
    for (const Side& side : sides) {
        const float step     = std::sin(glm::pi<float>() * beat.ready);
        const float lift     = step * .074F * glm::clamp(.5F + (side.sign * (.5F - beat.ready) * 2), 0.F, 1.F);
        const float stance   = (side.sign * (.178F + (.027F * beat.ready))) + (.046F * (1 - beat.ready));
        const glm::quat hips = glm::angleAxis(glm::radians(-6 + (81 * beat.ready)), Point(0, 1, 0));
        const Point ankle    = hips * Point(stance, -.811F + lift, 0);
        const Point forward  = hips * Point(.24F * side.sign, 0, 1);
        rig.reach(side.ankle(), ankle, rig.position(side.hip()) + forward);
        const float toeAngle = side.sign * (26 + (31 * (1 - beat.ready)));
        constexpr Point shoeOffset(0, -.104F, 0);
        rig.orient(side.ankle(), hips * glm::angleAxis(glm::radians(toeAngle), Point(0, 1, 0)));
        stage.put("shoe", root * rig.matrix(side.ankle()) * pose(shoeOffset));
        stage.put(side.trouser, root);
    }
    stage.put("belt", root * rig.matrix(pelvis));
}

/// @brief Turn the face and animate speech.
/// @details A blink briefly compresses the eye openings.
/// @param stage Current frame.
/// @param head Local head pose.
/// @param time Elapsed seconds.
/// @param speech Speech level.
void expression(Stage& stage, const Matrix& head, float time, float speech)
{
    float open = 1;
    for (float cue : { 2.3F, 4.74F, 6.38F, 9.12F, 11.31F, 15.75F, 19.F, 21.19F, 24.88F, 26.1F }) {
        const float blink = .12F + (.88F * glm::smoothstep(0.F, .092F, std::abs(time - cue)));
        open              = std::min(open, blink);
    }
    stage.put("portrait", head);
    stage.put("cap", head);
    stage.put("brows", head);
    stage.put("eyes", head * pose({ }, { }, { 1, open, 1 }));
    constexpr Point teeth(0, -.107F, .147F);
    const Point smileScale(1 - (.16F * speech), 1, 1);
    const Point jaw(0, -.119F - (.014F * speech), .143F);
    const Point mouthScale(1 - (.23F * speech), .13F + (.82F * speech), 1);
    stage.put("grin", head * pose(teeth, { }, smileScale));
    stage.put("mouth", head * pose(jaw, { }, mouthScale));
}

/// @brief Position the grip for the power drive.
/// @details Swing a rigid club about the hands. The centre of the club passes behind the ball at address.
/// @param beat Active pose.
/// @param time Elapsed seconds.
/// @return Club pose.
Matrix club(const Beat& beat, float time)
{
    const float tap       = std::sin(7 * time) * .013F * beat.ready;
    const float strike    = glm::smoothstep(26.93F, 27.15F, time);
    const Point rest      = glm::mix(Point(.124F, -1, -.086F), Point(.274F, -1, .18F), beat.greet);
    const Point direction = glm::normalize(glm::mix(rest, Point(.745F + tap, -.99F, -.175F), beat.ready));
    const Point start     = glm::mix(Point(-.264F, .058F, .21F), Point(-.048F, .055F, .218F), beat.greet);
    const Point contact(-.03F + (.113F * strike), .05F, .056F + (.043F * strike));
    const Point sole = glm::mix(start, contact, beat.ready);
    const Point grip = sole - .922F * direction;

    const float swing     = 10 * (time - 27.15F);
    const float backswing = 2.68F * (glm::smoothstep(26.22F, 26.9F, time) - strike);
    const float angle     = time < 27.15F ? backswing : std::min(2.4F, swing);
    const Point axis      = glm::normalize(glm::cross(direction, Point(0, 0, 1)));
    const Matrix rotation = glm::rotate(Matrix(1), angle, axis);
    const Point delta     = Point(-.258F, .615F, .214F) * beat.wind + Point(-.12F, .74F, -.72F) * beat.finish;
    return pose(grip + delta) * rotation * align({ 0, -1, 0 }, direction);
}

/// @brief Curl the three fingers and oppose the thumb.
/// @details Bend each link about its parent knuckle while the wrist turns.
/// @param stage Destination for the moving parts.
/// @param root Belt translation.
/// @param side Joint indices.
/// @param spread Weight of the open hand.
void fingers(Stage& stage, const Matrix& root, const Side& side, float spread)
{
    orion::Skeleton& rig = stage.rig;
    const float grip     = 1 - spread;
    const Point palm(0, 0, -.023F * grip);
    const float curl                     = 2.43F * grip;
    const float tipCurl                  = (.97F * grip) + (.12F * spread);
    constexpr std::size_t fingersPerHand = 3;
    stage.put("palm", root * rig.matrix(side.wrist()) * pose(palm));
    for (std::size_t finger = 0; finger < fingersPerHand; ++finger) {
        const std::size_t base = side.fingers() + (2 * finger);
        const float digit      = static_cast<float>(finger) - 1;
        const glm::quat fan    = glm::angleAxis((.08F - (.24F * digit)) * spread, Point(0, 0, 1));
        rig.rotate(base, fan * glm::angleAxis(curl, Point(1, 0, 0)));
        rig.rotate(base + 1, glm::angleAxis(tipCurl, Point(1, 0, 0)));
        segment(stage, root, "finger", base, fingerLength);
        segment(stage, root, "finger", base + 1, fingerLength);
    }
    const Point aim = glm::mix(Point(-.047F, -.034F, .048F), Point(.056F, .053F, .009F), spread);
    rig.rotate(side.thumb(), glm::quat(Point(0, 1, 0), glm::normalize(aim)));
    segment(stage, root, "finger", side.thumb(), thumbLength);
}

/// @brief Guide the wrists from the club to the greeting.
/// @details The free hand travels in front of the shirt. The guide moves with the torso.
/// @param stage Current frame.
/// @param root Belt translation.
/// @param wood Rigid club pose relative to the belt.
/// @param beat Gesture weights.
/// @param time Seconds since the start of the shot.
void reach(Stage& stage, const Matrix& root, const Matrix& wood, const Beat& beat, float time)
{
    orion::Skeleton& rig  = stage.rig;
    const glm::quat chest = rig.orientation(torso);
    for (const Side& side : sides) {
        const float lift   = side.sign < 0 ? beat.greet : 0;
        const float wave   = std::sin(5.8F * time);
        const Point handle = Point(wood * glm::vec4(0, side.sign * .053F * (1 - beat.greet), 0, 1));
        const Point high   = chest * Point(-.497F + (.03F * wave), .602F, .11F);
        const Point arc    = chest * Point(-.13F, 0, .24F) * (4 * lift * (1 - lift));
        const Point hand   = glm::mix(handle, high, lift) + arc;
        const Point pole   = rig.position(side.shoulder) + chest * Point(side.sign, -.65F, -.31F + (.48F * lift));
        rig.reach(side.wrist(), hand, pole);
        segment(stage, root, "sleeve", side.shoulder, -armLength);
        segment(stage, root, "arm", side.elbow(), -armLength);
        const float spread       = glm::smoothstep(.03F, .84F, lift);
        const glm::quat greeting = glm::angleAxis(glm::radians(10 - (14 * wave)), Point(0, 0, 1));
        const glm::quat grip     = glm::quat_cast(wood) * glm::angleAxis(glm::half_pi<float>(), Point(0, 0, 1));
        rig.orient(side.wrist(), glm::slerp(grip, greeting, spread));
        fingers(stage, root, side, spread);
    }
}
}

orion::Skeleton figure()
{
    constexpr orion::Joint spine { .parent = pelvis, .limit = { .maximum = 1.65F } };
    constexpr orion::Joint head { .parent = torso, .offset = { 0, .721F, .025F }, .limit = { .maximum = 1.42F } };
    std::vector<orion::Joint> joints { orion::Joint { }, spine, head };
    for (const Side& side : sides) {
        appendSide(joints, side);
    }
    return orion::Skeleton(std::move(joints));
}

void golfer(Stage& stage, float time, float speech)
{
    const Beat beat          = beats(time);
    const float breath       = .48F * std::sin(3.2F * time);
    const float pitch        = (29 * beat.ready) - (11 * beat.wind) - (23 * beat.finish) + breath;
    constexpr float sideStep = 435.F / 1000.F;
    const float lateral      = -.52F - (sideStep * beat.ready);
    const Point waist(lateral, .91F, -.063F);
    const Matrix root    = pose(waist);
    orion::Skeleton& rig = stage.rig;
    const float hipAngle = 9 + (66 * beat.ready) - (15 * beat.greet);
    rig.rotate(pelvis, glm::angleAxis(glm::radians(hipAngle), Point(0, 1, 0)));
    rig.orient(torso, glm::quat_cast(pose({ }, { pitch, beat.turn, 0 })));
    const Point shade(lateral + .127F, 0, -.074F);
    stage.put("shade", pose(shade));
    lower(stage, root, beat);
    stage.put("polo", root);
    const float emphasis = glm::smoothstep(19.77F, 20.04F, time) - glm::smoothstep(20.91F, 21.24F, time)
        + (.62F * (glm::smoothstep(15.72F, 16.16F, time) - glm::smoothstep(17.8F, 18.12F, time)))
        + (.74F * (glm::smoothstep(21.4F, 21.82F, time) - glm::smoothstep(24.8F, 25.2F, time)));
    const float nod = (1.25F * std::sin(5 * time)) + (speech * 2) - (3 * beat.greet) - (15 * emphasis);

    const Matrix head = pose({ },
        { nod + (25 * beat.ready) - (33 * beat.finish),
            19 + (46 * beat.ready) + (41 * beat.finish) - (31 * emphasis) - (38 * beat.greet), -2 * beat.greet });
    rig.orient(headJoint, glm::quat_cast(head));
    expression(stage, root * rig.matrix(headJoint), time, speech);
    const Matrix wood = club(beat, time);
    stage.put("shaft", wood);
    const Matrix face = pose({ 0, -.922F, 0 }, { 0, 0, (-39 * beat.ready) - (6 * (1 - beat.ready)) });
    stage.put("wood", wood * face);
    reach(stage, root, pose(-waist) * wood, beat, time);
}
}
