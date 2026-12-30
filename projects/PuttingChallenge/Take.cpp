#include "Stage.h"
#include <GL/gl.h>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <exception>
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
    glBindTexture(GL_TEXTURE_2D, renderer.texture());
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, source.data());
    const std::size_t stride = static_cast<std::size_t>(width);
    const std::span<const Pixel> pixels(source);
    for (int line = height; line > 0; --line) {
        const std::span<const Pixel> row = pixels.subspan(static_cast<std::size_t>(line - 1) * stride, stride);
        if (std::fwrite(row.data(), sizeof(Pixel), stride, stdout) != stride) {
            throw std::runtime_error("Cannot write the captured frame");
        }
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
