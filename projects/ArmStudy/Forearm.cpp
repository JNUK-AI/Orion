#include "Forearm.h"
#include "Anatomy.h"
#include <array>
#include <cstddef>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <orion/Muscle.h>
#include <orion/Skeleton.h>
#include <vector>

namespace ArmStudy {
namespace {
/// @brief Convert the local dimensions from the atlas registration.
/// @details Use millimetres in the landmark table only.
/// @param joint Index of the bone that carries this site.
/// @param position Point in the neutral model, in millimetres.
/// @return Offset in the local bone frame in metres.
constexpr orion::MuscleSite site(std::size_t joint, Point position)
{
    constexpr std::array pivots { longitudinal * shoulder, Point(0), radialHead, longitudinal * wrist };
    constexpr float millimetre = .001F;
    return { .joint = joint, .offset = millimetre * position - pivots.at(joint) };
}
/// @brief Route the four superficial wrist muscles from the humerus to the hand.
/// @details The proximal guides follow the ulna. The radial guides turn with the wrist.
/// The final sites use the fitted second and fifth metacarpal bases and the pisiform.
/// @param rig Reference skeleton.
/// @return Wrist muscles in the same order as the anatomical profiles.
std::array<orion::MusclePath, 4> wristPaths(const orion::Skeleton& rig)
{
    constexpr std::array extensorRadialis { site(humerus, { -35.86F, -7.94F, 11.42F }), site(ulna, { 18, -1, 23 }),
        site(ulna, { 62, -10, 24 }), site(radius, { 148, 3, 14 }), site(radius, { 257, 14, 7 }),
        site(hand, { 304.95F, 16.81F, 2.32F }) };
    constexpr std::array flexorRadialis { site(humerus, { -14.23F, 4.73F, -26.07F }), site(ulna, { 21, 8, -15 }),
        site(ulna, { 49, 2, -14 }), site(ulna, { 83, 6, -15 }), site(ulna, { 156, 9, -14 }),
        site(radius, { 260, 4, -13 }), site(hand, { 305.18F, 15.97F, -4.14F }) };
    constexpr std::array flexorUlnaris { site(humerus, { -15.22F, 4.58F, -24.33F }), site(ulna, { 24, 1, -22 }),
        site(ulna, { 104, -3, -25 }), site(ulna, { 180, -13, -14 }), site(radius, { 263, -18, -10 }),
        site(hand, { 289.25F, -18.82F, -11.17F }) };
    constexpr std::array extensorUlnaris { site(humerus, { -12.71F, -.07F, 19.68F }), site(ulna, { 22, -21, 11 }),
        site(ulna, { 96, -23, 9 }), site(ulna, { 180, -23, 6 }), site(radius, { 265, -19, 6 }),
        site(hand, { 300.43F, -18.79F, -.27F }) };
    return { orion::MusclePath(rig, { extensorRadialis.begin(), extensorRadialis.end() }),
        orion::MusclePath(rig, { flexorRadialis.begin(), flexorRadialis.end() }),
        orion::MusclePath(rig, { flexorUlnaris.begin(), flexorUlnaris.end() }),
        orion::MusclePath(rig, { extensorUlnaris.begin(), extensorUlnaris.end() }) };
}
}

orion::Skeleton forearm()
{
    const Point rotationAxis = glm::normalize(ulnarHead - radialHead);
    return orion::Skeleton({ orion::Joint { .offset = longitudinal * shoulder },
        orion::Joint { .parent = humerus,
            .offset            = -shoulder * longitudinal,
            .limit             = { .axis = hinge, .minimum = 0, .maximum = glm::radians(maxBend) } },
        orion::Joint { .parent = ulna,
            .offset            = radialHead,
            .limit = { .axis = rotationAxis, .minimum = glm::radians(-maxTwist), .maximum = glm::radians(maxTwist) } },
        orion::Joint { .parent = radius, .offset = wrist * longitudinal - radialHead } });
}

Paths attachments(const orion::Skeleton& rig)
{
    // The shoulder frame represents the fixed scapular origins of the two long heads.
    // The other endpoints project onto the fitted atlas surfaces. Guide sites keep the
    // crossing tendons on the appropriate side of the flexion axis.
    constexpr std::array biceps { site(humerus, { -308.00F, 7.00F, -16.00F }),
        site(humerus, { -248.00F, 27.00F, -6.00F }), site(humerus, { -139.00F, 26.00F, 0.00F }),
        site(humerus, { -67, 9, 5 }), site(ulna, { 20, 13, 9 }), site(radius, { 44.96F, -8.18F, 6.77F }) };
    constexpr std::array triceps { site(humerus, { -282.00F, -16.00F, -21.00F }),
        site(humerus, { -212.00F, -21.00F, -4.00F }), site(humerus, { -53.00F, -18.00F, -6.00F }),
        site(humerus, { -9.00F, -25.00F, -9.00F }), site(ulna, { -6.74F, -20.01F, -12.39F }) };
    constexpr std::array brachialis { site(humerus, { -113.41F, 2.62F, 4.21F }),
        site(humerus, { -61.00F, 7.00F, -4.00F }), site(ulna, { 17.00F, 8.00F, -7.00F }),
        site(ulna, { 41.27F, -8.31F, -4.81F }) };
    constexpr std::array brachioradialis { site(humerus, { -91.99F, -12.07F, 10.80F }),
        site(humerus, { -41.00F, 4.00F, 19.00F }), site(ulna, { 21.00F, 10.00F, 20.00F }), site(ulna, { 49, 7, 6 }),
        site(ulna, { 111, 18, 0 }), site(radius, { 268.01F, 19.57F, -3.10F }) };
    constexpr std::array pronatorTeres { site(humerus, { -24.01F, 1.01F, -20.00F }),
        site(ulna, { 19.00F, 15.00F, -13.00F }), site(ulna, { 47, 4, -6 }), site(radius, { 125.00F, 13.03F, 12.00F }) };
    constexpr std::array pronatorQuadratus { site(ulna, { 221.93F, -22.11F, -2.30F }),
        site(ulna, { 231.00F, -11.00F, -9.00F }), site(radius, { 238.22F, 9.17F, -0.62F }) };
    constexpr std::array supinator { site(ulna, { 40.99F, -16.89F, 2.59F }), site(ulna, { 50.00F, -13.00F, 21.00F }),
        site(radius, { 72.85F, 7.29F, 12.09F }) };
    const auto [radialExtensor, radialFlexor, ulnarFlexor, ulnarExtensor] = wristPaths(rig);
    return { orion::MusclePath(rig, { biceps.begin(), biceps.end() }),
        orion::MusclePath(rig, { triceps.begin(), triceps.end() }),
        orion::MusclePath(rig, { brachialis.begin(), brachialis.end() }),
        orion::MusclePath(rig, { brachioradialis.begin(), brachioradialis.end() }),
        orion::MusclePath(rig, { pronatorTeres.begin(), pronatorTeres.end() }),
        orion::MusclePath(rig, { pronatorQuadratus.begin(), pronatorQuadratus.end() }),
        orion::MusclePath(rig, { supinator.begin(), supinator.end() }), radialExtensor, radialFlexor, ulnarFlexor,
        ulnarExtensor };
}

void articulate(const Arm& arm, const orion::Skeleton& rig, Sample& sample)
{
    for (std::size_t i = 0; i < boneCount; ++i) {
        sample.displacement.at(i) = rig.matrix(i) * glm::inverse(arm.bind.matrix(i));
    }
    for (std::size_t i = 0; i < muscleCount; ++i) {
        sample.tissues.at(i) = arm.paths.at(i).sample(rig);
    }
}
}
