#pragma once
#include <array>
#include <cstddef>

namespace PuttingChallenge {
constexpr std::size_t pelvis    = 0; ///< Root at the belt.
constexpr std::size_t torso     = 1; ///< Spine pivot.
constexpr std::size_t headJoint = 2; ///< Neck pivot.
constexpr float armLength       = .312F; ///< Length of each arm link in metres.
constexpr float hipOffset       = .112F; ///< Distance from the belt centre to either leg in metres.
constexpr float legLength       = .394F; ///< Length of each leg link in metres.
constexpr float fingerLength    = .049F; ///< Length of one finger link in metres.
constexpr float thumbLength     = .068F; ///< Length of the thumb in metres.

/// @brief Locate one side of the golfer in the parent-first hierarchy.
/// @details The six limb joints precede three pairs of finger joints and a thumb.
struct Side final {
    float sign; ///< Local lateral direction.
    std::size_t shoulder; ///< Upper arm index.
    const char* trouser; ///< Skin for this leg.

    /// @brief Locate the elbow.
    /// @details The forearm follows the upper arm.
    /// @return Elbow index.
    constexpr std::size_t elbow() const
    {
        return shoulder + 1;
    }
    /// @brief Locate the wrist.
    /// @details This pivot also anchors the grip.
    /// @return Wrist index.
    constexpr std::size_t wrist() const
    {
        return shoulder + 2;
    }
    /// @brief Locate the hip.
    /// @details The leg starts after the arm.
    /// @return Hip index.
    constexpr std::size_t hip() const
    {
        return shoulder + 3;
    }
    /// @brief Locate the knee.
    /// @details The shin follows the thigh.
    /// @return Knee index.
    constexpr std::size_t knee() const
    {
        return shoulder + 4;
    }
    /// @brief Locate the ankle.
    /// @details This pivot carries the shoe.
    /// @return Ankle index.
    constexpr std::size_t ankle() const
    {
        return shoulder + 5;
    }
    /// @brief Locate the first finger.
    /// @details Two joints control each finger.
    /// @return First knuckle index.
    constexpr std::size_t fingers() const
    {
        return shoulder + 6;
    }
    /// @brief Locate the thumb.
    /// @details The thumb follows the third finger.
    /// @return Thumb index.
    constexpr std::size_t thumb() const
    {
        return fingers() + 6;
    }
};
constexpr std::array<Side, 2> sides { Side { -1, 3, "leftLeg" },
    Side { 1, 16, "rightLeg" } }; ///< Mirrored joint groups.
}
