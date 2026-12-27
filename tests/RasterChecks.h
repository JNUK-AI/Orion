#pragma once
#include <cstddef>
#include <cstdint>
#include <glm/gtc/type_ptr.hpp>
#include <gtest/gtest.h>
#include <optional>
#include <orion/World.h>
#include <source_location>
#include <span>
#include <stdexcept>

namespace orion::Tests::rasterChecks {
/// @brief Read or update a vector component.
/// @details The returned reference borrows the input storage. Reject invalid indices.
/// @tparam Vector Mutable GLM vector.
/// @param value Vector to inspect.
/// @param index Zero-based component index.
/// @return Borrowed scalar reference.
template <typename Vector> Vector::value_type& channel(Vector& value, std::size_t index)
{
    const std::span components(glm::value_ptr(value), static_cast<std::size_t>(Vector::length()));
    if (index >= components.size()) {
        throw std::out_of_range("Vector component");
    }
    return components.subspan(index).front();
}

/// @brief Read a channel from a temporary pixel.
/// @details Copy the byte before the pixel expires.
/// @param pixel Colour sample.
/// @param index Channel number.
/// @return Sample value.
inline std::uint8_t channel(glm::u8vec4 pixel, std::size_t index)
{
    return channel<glm::u8vec4>(pixel, index);
}

/// @brief Locate one translation component.
/// @details Borrow the fourth column of the caller's packed matrix.
/// @param model Transform matrix.
/// @param axis Spatial axis from zero to two.
/// @return Mutable translation coordinate.
inline float& translation(glm::mat4& model, int axis)
{
    constexpr int axes            = 3;
    constexpr std::size_t start   = 12;
    constexpr std::size_t entries = 16;
    if ((axis < 0) || (axis >= axes)) {
        throw std::out_of_range("Translation axis");
    }
    return std::span(glm::value_ptr(model), entries).subspan(start + static_cast<std::size_t>(axis)).front();
}

/// @brief Find the test surface.
/// @details The world owns the result until a structural edit. Reject missing surfaces.
/// @param world Active world.
/// @param entity Test identity.
/// @return Surface reference.
inline Surface& selected(World& world, Id entity)
{
    std::optional<Surface>& surface = world.at(entity).surface;
    if (!surface) {
        throw std::logic_error("Missing test surface");
    }
    return *surface;
}

/// @brief Check equality at the calling test line.
/// @details Keep both operands in their original types for GoogleTest.
/// @tparam Left Observed type.
/// @tparam Right Reference type.
/// @param actual Observed value.
/// @param expected Reference value.
/// @param site Call location.
template <typename Left, typename Right>
void checkEqual(const Left& actual, const Right& expected, std::source_location site = std::source_location::current())
{
    EXPECT_EQ(actual, expected) << site.file_name() << ' ' << site.line();
}

/// @brief Check strict ordering at the calling test line.
/// @details Keep both operands in their original types for GoogleTest.
/// @tparam Left Observed type.
/// @tparam Right Reference type.
/// @param actual Observed value.
/// @param expected Reference value.
/// @param site Call location.
template <typename Left, typename Right>
void checkGreater(
    const Left& actual, const Right& expected, std::source_location site = std::source_location::current())
{
    EXPECT_GT(actual, expected) << site.file_name() << ' ' << site.line();
}

/// @brief Check a raster sample with an absolute tolerance.
/// @details Include the calling test line on failure.
/// @param actual Measured value.
/// @param expected Expected value.
/// @param tolerance Maximum absolute difference.
/// @param site Call location.
inline void checkNear(
    double actual, double expected, double tolerance, std::source_location site = std::source_location::current())
{
    EXPECT_NEAR(actual, expected, tolerance) << site.file_name() << ' ' << site.line();
}
}
