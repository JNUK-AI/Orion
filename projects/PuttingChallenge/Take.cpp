#include "Stage.h"
#include <GL/gl.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <glm/common.hpp>
#include <iostream>
#include <memory>
#include <orion/Desktop.h>
#include <orion/Frame.h>
#include <orion/Motion.h>
#include <orion/Renderer.h>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <vector>

namespace PuttingChallenge {
namespace {
constexpr int frameRate        = 30; ///< Output frames per second.
constexpr std::size_t channels = 3; ///< Channel count for RGB capture.
/// @brief Three display channels.
/// @details Use this type for the putting demonstration.
using Pixel = std::array<unsigned char, channels>;
/// @brief Contiguous rows of pixels.
/// @details Use this type for the putting demonstration.
using Image = std::vector<Pixel>;

/// @brief Measure local contrast.
/// @details Use the strongest colour change for fine outlines.
/// @param left First pixel.
/// @param right Second pixel.
/// @return Maximum absolute channel difference.
int contrast(Pixel left, Pixel right)
{
    return std::max(
        { std::abs(left.at(0) - right.at(0)), std::abs(left.at(1) - right.at(1)), std::abs(left.at(2) - right.at(2)) });
}

/// @brief Ink high contrast boundaries in the rendered image.
/// @details Leave tonal variation inside a single colour band visible.
/// @param source Colour buffer from Orion.
/// @param i Centre index.
/// @param width Row length in pixels.
/// @return Pixel with a narrow border.
Pixel outline(const Image& source, std::size_t i, std::size_t width)
{
    const int horizontal     = contrast(source.at(i - 1), source.at(i + 1));
    const int vertical       = contrast(source.at(i - width), source.at(i + width));
    const int edge           = std::max(horizontal, vertical);
    constexpr float nearEdge = 42.F;
    constexpr float hardEdge = 102.F;
    constexpr float opacity  = .89F;
    const float amount       = opacity * glm::smoothstep(nearEdge, hardEdge, static_cast<float>(edge));
    Pixel pixel              = source.at(i);
    constexpr Pixel line { 22, 25, 42 };
    for (std::size_t k = 0; k < channels; ++k) {
        pixel.at(k) = static_cast<unsigned char>(
            glm::mix(static_cast<float>(pixel.at(k)), static_cast<float>(line.at(k)), amount));
    }
    return pixel;
}

/// @brief Record one frame.
/// @details Convert the OpenGL origin to the upper left and write raw video.
/// @param renderer Active context.
/// @param frame Camera and draws.
/// @param width Frame width in pixels.
void capture(orion::Renderer& renderer, const orion::Frame& frame, int width)
{
    const int height = width * 3 / 4;
    renderer.render(frame, width, height);
    Image source(static_cast<std::size_t>(width * height));
    Image output(source.size());
    glBindTexture(GL_TEXTURE_2D, renderer.texture());
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, source.data());
    const std::size_t stride = static_cast<std::size_t>(width);
    for (std::size_t i = 0; i < source.size(); ++i) {
        const std::size_t x   = i % stride;
        const std::size_t pos = source.size() - stride - (i - x) + x;
        output.at(pos)        = ((i < stride) || (i >= source.size() - stride) || (x == 0) || (x == stride - 1))
            ? source.at(i)
            : outline(source, i, stride);
    }
    if (std::fwrite(output.data(), sizeof(Pixel), output.size(), stdout) != output.size()) {
        throw std::runtime_error("Cannot write the captured frame");
    }
}

/// @brief Run the fixed step animation.
/// @details Sample the 60 Hz timeline twice per output frame interval.
/// @param width Frame width in pixels.
/// @param first First frame index.
/// @param last Exclusive end index.
void film(int width, int first, int last)
{
    orion::Desktop desktop("Putting Challenge", true);
    orion::Renderer renderer;
    Stage stage;
    landscape(stage);
    costume(stage);
    orion::Sequence clock;
    const std::shared_ptr<const std::vector<float>> sound = recording("sound.raw");
    for (int i = 0; i < last; ++i) {
        if (i >= first) {
            compose(stage, clock.seconds(), *sound);
            capture(renderer, stage.frame, width);
            if (i % frameRate == 0) {
                std::cerr << "Frame " << i << '\n';
            }
        }
        clock.advance();
        clock.advance();
    }
}

/// @brief Read one numeric argument.
/// @details Reject partial input and values outside the range of an integer.
/// @param text Argument string.
/// @return Decimal value.
int argument(std::string_view text)
{
    int result              = 0;
    const auto [end, error] = std::from_chars(std::to_address(text.begin()), std::to_address(text.end()), result);
    if ((error != std::errc { }) || (end != std::to_address(text.end()))) {
        throw std::invalid_argument("Expected a decimal integer");
    }
    return result;
}
}
}
/// @brief Record the selected range.
/// @details Send RGB samples to the encoder.
/// @param argc Argument count.
/// @param argv Width, first frame and exclusive end.
/// @return Zero for a complete take.
int main(int argc, char** argv)
{
    try {
        constexpr int argumentCount = 4;
        constexpr int minWidth      = 320;
        constexpr int maxWidth      = 3840;
        constexpr int alignment     = 4;
        constexpr int frames        = 1193;
        if (argc != argumentCount) {
            throw std::runtime_error("Supply width, first frame and end frame");
        }
        const std::span arguments(argv, static_cast<std::size_t>(argc));
        const int width = PuttingChallenge::argument(arguments.subspan(1).front());
        const int first = PuttingChallenge::argument(arguments.subspan(2).front());
        const int last  = PuttingChallenge::argument(arguments.back());
        if ((width < minWidth) || (width > maxWidth) || (width % alignment != 0) || (first < 0) || (first >= last)
            || (last > frames)) {
            throw std::invalid_argument("Invalid frame size or range");
        }
        PuttingChallenge::film(width, first, last);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
