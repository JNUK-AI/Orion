#include "Stage.h"
#include <glm/gtc/quaternion.hpp>

namespace PuttingChallenge {
namespace {
/// @brief Turn a model in the plane of two vectors.
/// @details Both directions have unit length.
/// @param from Initial direction.
/// @param to Final direction.
/// @return Orientation matrix.
Matrix align(Point from, Point to)
{
    return glm::mat4_cast(glm::quat(from, to));
}

/// @brief Join two joint centres with a limb.
/// @details The rest mesh has unit length along the positive Y axis.
/// @param a First joint.
/// @param b Second joint.
/// @return Stretched local pose.
Matrix link(Point a, Point b)
{
    return pose(a) * align({ 0, 1, 0 }, glm::normalize(b - a)) * pose({ }, { }, { 1, glm::length(b - a), 1 });
}

/// @brief Pose both parts of an arm.
/// @details Offset the elbow in the plane through the wrist and shoulder.
/// @param stage Current frame.
/// @param shoulder Shoulder position in metres.
/// @param hand Grip position in metres.
/// @param side Outward direction.
void arm(Stage& stage, Point shoulder, Point hand, Point side)
{
    const Point axis    = glm::normalize(hand - shoulder);
    const Point outward = side + Point(0, -.66F, -.19F);
    const Point pole    = glm::normalize(outward - axis * glm::dot(axis, outward));
    const float reach   = glm::distance(hand, shoulder);
    const float bend    = std::sqrt(std::max(.0007F, .312F * .312F - .25F * reach * reach));
    const Point elbow   = glm::mix(shoulder, hand, .5F) + bend * pole;
    stage.put("sleeve", link(shoulder, elbow));
    stage.put("arm", link(elbow, hand));
    stage.put("glove", pose(hand));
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
/// @param t Time in seconds.
/// @return Weight of each pose.
Beat beats(float t)
{
    const float ready
        = glm::smoothstep(6.27F, 6.78F, t) - glm::smoothstep(9.05F, 9.58F, t) + glm::smoothstep(11.64F, 12.02F, t);
    const float wind   = glm::smoothstep(26.18F, 26.84F, t) - glm::smoothstep(26.95F, 27.18F, t);
    const float finish = glm::smoothstep(27.11F, 27.38F, t);
    const float greet  = glm::smoothstep(3.09F, 3.49F, t) - glm::smoothstep(4.25F, 4.7F, t)
        + glm::smoothstep(9.69F, 9.98F, t) - glm::smoothstep(10.92F, 11.32F, t);
    return { ready, wind, finish, greet, 19 + 52 * ready - 64 * wind + 65 * finish };
}

/// @brief Place shoes and trouser legs.
/// @details The stance opens when the player turns away from the viewer.
/// @param stage Current frame.
/// @param hips Waist transform.
/// @param b Active pose.
void lower(Stage& stage, const Matrix& hips, const Beat& b)
{
    for (float s : { -1.F, 1.F }) {
        const float step   = std::sin(glm::pi<float>() * b.ready);
        const float lift   = step * .074F * glm::clamp(.5F + s * (.5F - b.ready) * 2, 0.F, 1.F);
        const Matrix ankle = hips * pose({ s * (.121F + .046F * b.ready), -.91F + lift, 0 }, { 0, s * 9, 0 });
        stage.put("shoe", ankle);
        stage.put("leg", ankle);
    }
    stage.put("belt", hips);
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
        open = std::min(open, .12F + .88F * glm::smoothstep(0.F, .092F, std::abs(time - cue)));
    }
    stage.put("portrait", head);
    stage.put("cap", head);
    stage.put("eyes", head * pose({ }, { }, { 1, open, 1 }));
    stage.put("mouth",
        head * pose({ 0, -.102F - .015F * speech, .139F }, { }, { 1 - .12F * speech, .13F + .84F * speech, 1 }));
}

/// @brief Position the grip for the power drive.
/// @details Swing a rigid club about the hands. The centre of the club passes behind the ball at address.
/// @param b Active pose.
/// @param time Elapsed seconds.
/// @return Club pose.
Matrix club(const Beat& b, float time)
{
    const float tap = std::sin(7 * time) * .013F * b.ready;
    const float f   = glm::smoothstep(26.93F, 27.15F, time);
    const Point direction
        = glm::normalize(glm::mix(Point(.124F, -1, -.086F), Point(.745F + tap, -.99F, -.175F), b.ready));
    const Point sole = glm::mix(Point(-.258F, .054F, .21F), Point(-.03F + .113F * f, .05F, .056F + .043F * f), b.ready);
    const Point grip = sole - .922F * direction;

    const float swing     = 10 * (time - 27.15F);
    const float angle     = time < 27.15F ? 2.68F * (glm::smoothstep(26.22F, 26.9F, time) - f) : std::min(2.4F, swing);
    const Point axis      = glm::normalize(glm::cross(direction, Point(0, 0, 1)));
    const Matrix rotation = glm::rotate(Matrix(1), angle, axis);
    const Point delta     = Point(-.258F, .615F, .214F) * b.wind + Point(-.12F, .74F, -.82F) * b.finish;
    return pose(grip + delta) * rotation * align({ 0, -1, 0 }, direction);
}

/// @brief Place the upper limbs.
/// @details Lift one hand to emphasise the introduction and the suggestion.
/// @param stage Frame under construction.
/// @param chest Shoulder frame.
/// @param wood Club pose.
/// @param b Gesture weights.
void reach(Stage& stage, const Matrix& chest, const Matrix& wood, const Beat& b)
{
    for (float side : { -1.F, 1.F }) {
        const Point shoulder = Point(chest * glm::vec4(side * .214F, .369F, 0, 1));
        const Point handle   = Point(wood * glm::vec4(0, side * .051F, 0, 1));
        const Point high     = Point(chest * glm::vec4(.097F, .384F, .232F, 1));
        const Point hand     = glm::mix(handle, high, side > 0 ? b.greet : 0.F);
        arm(stage, shoulder, hand, Point(chest * glm::vec4(side, 0, 0, 0)));
    }
}
}
void golfer(Stage& stage, float time, float speech)
{
    const Beat b       = beats(time);
    const float pitch  = 27 * b.ready - 11 * b.wind - 23 * b.finish;
    const float breath = .005F * std::sin(3.2F * time);
    const Point waist(-.52F - .467F * b.ready, .91F, -.063F);
    const Matrix hips  = pose(waist, { 0, 24 + 51 * b.ready, 0 });
    const Matrix chest = pose(waist + Point(0, breath, 0), { 0, b.turn, 0 }) * pose({ }, { pitch, 0, 0 });
    stage.put("shade", pose({ waist.x + .127F, 0, -.074F }));
    lower(stage, hips, b);
    stage.put("polo", chest);
    const float emphasis = glm::smoothstep(19.77F, 20.04F, time) - glm::smoothstep(20.91F, 21.24F, time)
        + .62F * (glm::smoothstep(15.72F, 16.16F, time) - glm::smoothstep(17.8F, 18.12F, time))
        + .74F * (glm::smoothstep(21.4F, 21.82F, time) - glm::smoothstep(24.8F, 25.2F, time));
    const float nod   = 1.25F * std::sin(5 * time) + speech * 2 - 9 * b.greet - 15 * emphasis;
    const Point neck  = Point(chest * glm::vec4(0, .721F, .025F, 1));
    const Matrix head = pose(
        neck, { nod + 25 * b.ready - 33 * b.finish, 25 + 40 * b.ready + 41 * b.finish - 31 * emphasis, -4 * b.greet });
    expression(stage, head, time, speech);
    const Matrix wood = club(b, time);
    stage.put("shaft", wood);
    const Matrix face = pose({ 0, -.922F, 0 }, { 0, 0, -39 * b.ready - 6 * (1 - b.ready) });
    stage.put("wood", wood * face);
    reach(stage, chest, wood, b);
}
}
