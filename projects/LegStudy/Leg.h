#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <orion/Anatomy.h>
#include <orion/Muscle.h>
#include <orion/Simulation.h>
#include <orion/Skeleton.h>
#include <vector>

namespace LegStudy {
/// @brief Represent a position or direction.
/// @details Model coordinates in metres, with the front towards negative Z.
using Point = glm::vec3;
constexpr Point hipCentre { .0835F, .861F, .005F }; ///< Centre of the femoral head in metres.
constexpr Point lateral { 1, 0, 0 }; ///< Rightward axis.
constexpr Point vertical { 0, 1, 0 }; ///< Upward axis.
constexpr Point posterior { 0, 0, 1 }; ///< Backward axis.

/// @brief Collect the vertices of a surface.
/// @details Expanded triangle corners.
using Corners = std::vector<orion::Vertex>;
/// @brief Store six joint angles.
/// @details Hip flexion, abduction, turn, knee, ankle and hallux base travel from the bind pose in degrees.
using Angles = std::array<float, 6>;

/// @brief Identify one anatomical surface.
/// @details Each layer has its own mesh and display settings.
using View = orion::AnatomicalLayer;

/// @brief Select a starting combination of visible layers.
/// @details The order determines the two preset shortcuts.
enum class Preset { Muscles, Bones, Skin };

/// @brief Choose the initial muscle view.
/// @details Hide the skin and show the iliotibial tract at reduced opacity.
/// @return Independent controls for a new leg.
orion::AnatomicalLayers initialLayers();

/// @brief Retain one interactive pose.
/// @details The camera and the joint angles change independently. A fresh session starts in a relaxed bend.
struct Settings final {
    Angles angles { 25, 6, 0, 48, -8, 0 }; ///< Initial free pose in degrees.
    std::size_t axis               = 3; ///< Selected axis, initially the knee.
    Preset preset                  = Preset::Muscles; ///< Last preset.
    orion::AnatomicalLayers layers = initialLayers(); ///< Visibility and opacity for each surface.
    std::optional<View> selected; ///< Active opacity control, or no value when posing.
    float yaw    = 124; ///< Orbit in degrees.
    float pitch  = 4; ///< Elevation in degrees.
    float zoom   = 1; ///< Magnification.
    bool blocked = false; ///< A proposed hip pose caused rigid contact.
    bool held    = false; ///< Latch for the preset keys.
};

/// @brief Check the current visibility against the last preset.
/// @details Opacity and joint angles do not affect this comparison.
/// @param state Live controls.
/// @return True if the preset still describes the visible layers.
bool matchesPreset(const Settings& state);

/// @brief Identify rigid frames in parent order.
/// @details The hallux has two phalanges. The four smaller toes each have three.
enum Joint : std::size_t {
    Pelvis, ///< Fixed pelvic frame.
    Hip, ///< Femur.
    Knee, ///< Tibia and fibula.
    Ankle, ///< Tarsals and metatarsals.
    Patella, ///< Guided kneecap.
    Hallux, ///< Proximal phalanx of toe 1.
    Second, ///< Proximal phalanx of toe 2.
    Third, ///< Proximal phalanx of toe 3.
    Fourth, ///< Proximal phalanx of toe 4.
    Fifth, ///< Proximal phalanx of toe 5.
    SecondMiddle, ///< Middle phalanx of toe 2.
    ThirdMiddle, ///< Middle phalanx of toe 3.
    FourthMiddle, ///< Middle phalanx of toe 4.
    FifthMiddle, ///< Middle phalanx of toe 5.
    HalluxTip, ///< Distal phalanx of toe 1.
    SecondTip, ///< Distal phalanx of toe 2.
    ThirdTip, ///< Distal phalanx of toe 3.
    FourthTip, ///< Distal phalanx of toe 4.
    FifthTip, ///< Distal phalanx of toe 5.
    Count ///< Number of frames.
};

/// @brief Describe one digit in the atlas.
/// @details The next phalanx after the base is the tip on the hallux. Elevation is positive towards the dorsum.
struct Digit final {
    Joint base; ///< Proximal phalanx.
    Joint next; ///< Phalanx after the proximal one.
    Joint tip; ///< Distal phalanx.
    float elevation; ///< Proximal axis relative to the metatarsal in degrees at rest.
    float radius; ///< Width from the centre line to the edge of the pad in metres.
};

constexpr std::array digits {
    Digit { .base = Hallux, .next = HalluxTip, .tip = HalluxTip, .elevation = 21.2F, .radius = .0123F },
    Digit { .base = Second, .next = SecondMiddle, .tip = SecondTip, .elevation = 17.F, .radius = .00835F },
    Digit { .base = Third, .next = ThirdMiddle, .tip = ThirdTip, .elevation = 18.1F, .radius = .0071F },
    Digit { .base = Fourth, .next = FourthMiddle, .tip = FourthTip, .elevation = 11.4F, .radius = .00605F },
    Digit { .base = Fifth, .next = FifthMiddle, .tip = FifthTip, .elevation = 12.6F, .radius = .0055F }
}; ///< Digit measurements in medial to lateral order.
constexpr float halluxFlexion   = -45; ///< Lower hallux base angle in degrees.
constexpr float halluxExtension = 70; ///< Upper hallux base angle in degrees.
constexpr Angles low { -15, -15, -35, 0, -40,
    halluxFlexion - digits.front().elevation }; ///< Lower travel from rest in degrees.
constexpr Angles high { 100, 45, 40, 115, 22,
    halluxExtension - digits.front().elevation }; ///< Upper travel from rest in degrees.

/// @brief Advance one fixed input sample.
/// @details Movement edits the selected angle. Reset takes precedence over simultaneous input.
/// @param state Session settings to modify.
/// @param step Current controls.
void update(Settings& state, const orion::Step& step);

/// @brief Construct the right leg in the atlas frame.
/// @details The parent of the hip stays fixed.
/// @return Fresh neutral skeleton.
orion::Skeleton bindRig();

/// @brief Set absolute joint angles on a copy of the bind rig.
/// @details Joint limits apply in local coordinates.
/// @param bind Reference hierarchy.
/// @param angles Requested angles in degrees.
/// @return Posed hierarchy with the original bind identity.
orion::Skeleton articulate(const orion::Skeleton& bind, const Angles& angles);

/// @brief Keep the attached muscle paths.
/// @details Quadriceps, hamstrings, calf and tibialis anterior.
using Paths = std::array<orion::MusclePath, 4>;
/// @brief Measure the four muscle paths.
/// @details Measured lengths and transverse scales.
using Tissues = std::array<orion::MusclePose, 4>;

/// @brief Bind muscle origins, guide points and insertions.
/// @details Each site follows a bone in the reference skeleton.
/// @param bind Neutral skeleton.
/// @return Rest paths for the four groups.
Paths attachments(const orion::Skeleton& bind);

/// @brief Evaluate paths in a free pose.
/// @details Propagate any invalid hierarchy error from Orion.
/// @param paths Attached paths.
/// @param pose Skeleton with the same bind identity.
/// @return Current muscle lengths and transverse scales.
Tissues measure(const Paths& paths, const orion::Skeleton& pose);

/// @brief Register the opt-in study.
/// @details Only a camera with the LegStudy behaviour starts the demonstration.
/// @param registry Project registry for the current host.
void install(orion::Registry& registry);
}
