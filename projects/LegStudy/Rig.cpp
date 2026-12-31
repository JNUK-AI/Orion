#include "Leg.h"
#include "orion/Skeleton.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <stdexcept>
#include <utility>
#include <vector>

namespace LegStudy {
namespace {
/// @brief Locate each rigid frame in the neutral atlas.
/// @details The hip uses the centre of a sphere fitted to the femoral head. The patella travels about the knee.
constexpr std::array<Point, Count> centres { Point(0), hipCentre, Point(.080F, .450F, .035F),
    Point(.082F, .080F, .044F), Point(.080F, .450F, .035F), Point(.070F, .022F, -.079F), Point(.093F, .021F, -.081F),
    Point(.108F, .019F, -.076F), Point(.120F, .017F, -.068F), Point(.133F, .015F, -.055F), Point(.0995F, .016F, -.109F),
    Point(.115F, .015F, -.104F), Point(.128F, .014F, -.093F), Point(.140F, .0125F, -.080F), Point(.078F, .016F, -.109F),
    Point(.103F, .0138F, -.124F), Point(.118F, .013F, -.119F), Point(.132F, .013F, -.104F),
    Point(.142F, .012F, -.086F) };
constexpr std::size_t kneeAngle  = 3; ///< Knee angle index.
constexpr std::size_t ankleAngle = 4; ///< Ankle angle index.
constexpr std::size_t toeAngle   = 5; ///< Toe angle index.
constexpr float tracking         = .64F; ///< Fraction of knee flexion for the illustrative patella arc.

/// @brief Specify one hinge on the reference rig.
/// @details Each pivot uses the parent frame in metres.
/// @param frame Child index.
/// @param parent Earlier frame.
/// @param limits Lower and upper bounds in degrees.
/// @return Joint constrained to rotation about the lateral axis.
orion::Joint hinge(std::size_t frame, std::size_t parent, glm::vec2 limits)
{
    return { .parent = parent,
        .offset      = centres.at(frame) - centres.at(parent),
        .limit       = { .axis = lateral,
            .minimum     = glm::radians(glm::dot(limits, glm::vec2(1, 0))),
            .maximum     = glm::radians(glm::dot(limits, glm::vec2(0, 1))) } };
}

constexpr float lesserTravel = 40; ///< Symmetric range on either side of the metatarsal axis in degrees.

/// @brief Add a calibrated hinge to each phalanx.
/// @details Measure the base relative to its metatarsal. Use the aligned atlas pose as the reference for the smaller
/// hinges.
/// @param joints Parent-first list with all foot ancestors.
void addPhalanges(std::vector<orion::Joint>& joints)
{
    constexpr glm::vec2 proximal(-35, 0);
    constexpr glm::vec2 distal(-60, 10);
    constexpr glm::vec2 greatToe(-80, 0);
    for (const Digit& toe : digits) {
        const float lower = toe.base == Hallux ? halluxFlexion : -lesserTravel;
        const float upper = toe.base == Hallux ? halluxExtension : lesserTravel;
        joints.push_back({ .parent = Ankle,
            .offset                = centres.at(toe.base) - centres.at(Ankle),
            .limit                 = orion::JointLimit::calibratedHinge(
                lateral, glm::radians(toe.elevation), glm::radians(lower), glm::radians(upper)) });
    }
    for (const Digit& toe : digits) {
        if (toe.next != toe.tip) {
            joints.push_back(hinge(toe.next, toe.base, proximal));
        }
    }
    joints.push_back(hinge(HalluxTip, Hallux, greatToe));
    for (const Digit& toe : digits) {
        if (toe.next != toe.tip) {
            joints.push_back(hinge(toe.tip, toe.next, distal));
        }
    }
}

/// @brief Couple the toe hinges to one signed excursion.
/// @details The small toes lift early. On flexion the tips curl progressively as the bases descend.
/// @param pose Skeleton with the foot already in position.
/// @param travel Hallux base rotation from the reference in radians.
void bendToes(orion::Skeleton& pose, float travel)
{
    const float curl           = std::max(0.F, travel / glm::radians(low.back()));
    const float lift           = std::max(0.F, travel / glm::radians(high.back()));
    constexpr float earlyLift  = .85F;
    const float rise           = lift + (earlyLift * lift * (1 - lift));
    constexpr float halluxCurl = -42;
    constexpr float middleCurl = -29;
    constexpr float tipCurl    = -20;
    constexpr float tipLift    = 5;
    const float flex           = curl * curl;
    pose.rotate(Hallux, glm::angleAxis(travel, lateral));
    pose.rotate(HalluxTip, glm::angleAxis(glm::radians(halluxCurl * flex), lateral));
    for (const Digit& toe : digits) {
        if (toe.next == toe.tip) {
            continue;
        }
        const float angle = (rise * (lesserTravel - toe.elevation)) - (curl * (lesserTravel + toe.elevation));
        pose.rotate(toe.base, glm::angleAxis(glm::radians(angle), lateral));
        pose.rotate(toe.next, glm::angleAxis(glm::radians(middleCurl * flex), lateral));
        pose.rotate(toe.tip, glm::angleAxis(glm::radians((tipCurl * flex * curl) + (tipLift * lift * lift)), lateral));
    }
}
}

orion::Skeleton bindRig()
{
    std::vector<orion::Joint> joints { orion::Joint { }, { .parent = Pelvis, .offset = centres.at(Hip) },
        hinge(Knee, Hip, { -high.at(kneeAngle), 0 }), hinge(Ankle, Knee, { low.at(ankleAngle), high.at(ankleAngle) }),
        hinge(Patella, Hip, { -tracking * high.at(kneeAngle), 0 }) };
    addPhalanges(joints);
    return orion::Skeleton(std::move(joints));
}

orion::Skeleton articulate(const orion::Skeleton& bind, const Angles& angles)
{
    Angles bounded { };
    for (std::size_t i = 0; i < angles.size(); ++i) {
        if (!std::isfinite(angles.at(i))) {
            throw std::invalid_argument("Non-finite leg angle");
        }
        bounded.at(i) = glm::radians(std::clamp(angles.at(i), low.at(i), high.at(i)));
    }
    orion::Skeleton pose   = bind;
    const glm::quat flex   = glm::angleAxis(bounded.at(0), lateral);
    const glm::quat abduct = glm::angleAxis(bounded.at(1), posterior);
    const glm::quat twist  = glm::angleAxis(bounded.at(2), vertical);
    pose.rotate(Hip, flex * abduct * twist);
    pose.rotate(Knee, glm::angleAxis(-bounded.at(kneeAngle), lateral));
    pose.rotate(Patella, glm::angleAxis(-tracking * bounded.at(kneeAngle), lateral));
    pose.rotate(Ankle, glm::angleAxis(bounded.at(ankleAngle), lateral));
    bendToes(pose, bounded.at(toeAngle));
    return pose;
}
}
