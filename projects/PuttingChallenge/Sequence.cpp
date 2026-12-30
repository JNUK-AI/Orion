#include "Stage.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <glm/common.hpp>
#include <ios>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace PuttingChallenge {
namespace {
constexpr int sampleRate          = 48000; ///< Sound samples per second.
constexpr std::size_t sampleCount = static_cast<std::size_t>(sampleRate) / 20U; ///< Samples in 50 ms.
constexpr float cut               = 27.35F; ///< Camera cut in seconds.
/// @brief Measure speech at each animation cue.
/// @details The sound file contains mono samples at 48 kHz. Omit the menu tones.
/// @param time Elapsed seconds.
/// @param audio Normalised samples.
/// @return Normalised mouth opening.
float speech(float time, std::span<const float> audio)
{
    constexpr float endOfSpeech = 24.85F;
    constexpr float halfWindow  = .025F;
    constexpr float closedLevel = .022F;
    constexpr float openLevel   = .22F;
    constexpr std::array tones { std::pair { 6.F, 6.8F }, std::pair { 11.3F, 11.9F }, std::pair { 18.F, 19.F } };
    if (time > endOfSpeech) {
        return 0;
    }
    for (const auto& [start, end] : tones) {
        if ((time > start) && (time < end)) {
            return 0;
        }
    }
    const auto offset                    = static_cast<std::size_t>(std::max(0.F, time - halfWindow) * sampleRate);
    const std::span<const float> samples = audio.subspan(offset, sampleCount);
    const float level
        = std::sqrt(std::inner_product(samples.begin(), samples.end(), samples.begin(), 0.F) / sampleCount);
    return glm::smoothstep(closedLevel, openLevel, level);
}

}

std::shared_ptr<const std::vector<float>> recording(const std::filesystem::path& path)
{
    constexpr std::size_t rate    = static_cast<std::size_t>(sampleRate);
    constexpr std::size_t minimum = rate * 39U * sizeof(float);
    constexpr std::size_t maximum = rate * 40U * sizeof(float);
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Missing putting recording: " + path.string());
    }
    const std::uintmax_t size = std::filesystem::file_size(path);
    if ((size < minimum) || (size > maximum) || ((size % sizeof(float)) != 0U)) {
        throw std::runtime_error("Expected 39 to 40 seconds of mono float audio at 48 kHz");
    }
    std::vector<char> bytes(static_cast<std::size_t>(size));
    input.exceptions(std::ios::badbit | std::ios::failbit);
    input.read(bytes.data(), static_cast<std::streamsize>(size));
    auto samples = std::make_shared<std::vector<float>>(bytes.size() / sizeof(float));
    std::memcpy(samples->data(), bytes.data(), bytes.size());
    return samples;
}

void compose(Stage& stage, float time, std::span<const float> audio)
{
    stage.frame.draws.clear();
    shot(stage, time);
    if (time < cut) {
        golfer(stage, time, speech(time, audio));
    }
}
}
