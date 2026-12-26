#include <algorithm>
#include <array>
#include <cstdint>
#include <future>
#include <iterator>
#include <limits>
#include <orion/Identity.h>
#include <orion/Replay.h>
#include <random>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace orion {
namespace {
/// @brief Borrow the deterministic ordering fields.
/// @details References expire with the event.
/// @param event Stable event.
/// @return Key without payload.
std::tuple<const std::uint64_t&, const unsigned&, const std::string&, const std::string&, const std::uint64_t&>
eventKey(const EffectiveInput& event)
{
    return std::tie(event.boundary, event.phase, event.system, event.subject, event.sequence);
}

/// @brief Compare event priorities.
/// @details This comparator is independent of worker assignment.
/// @param first Left input.
/// @param second Right input.
/// @return True for an earlier input.
bool earlier(const EffectiveInput& first, const EffectiveInput& second)
{
    return eventKey(first) < eventKey(second);
}

/// @brief Encode one seed component.
/// @details Include the byte count to avoid ambiguous concatenation.
/// @param words Destination seed sequence.
/// @param component Required nonempty identifier.
void appendKey(std::vector<std::uint32_t>& words, const std::string& component)
{
    if (component.empty() || (component.size() > std::numeric_limits<std::uint32_t>::max())) {
        throw std::invalid_argument("Invalid stream component");
    }
    words.push_back(static_cast<std::uint32_t>(component.size()));
    for (const char symbol : component) {
        words.push_back(static_cast<unsigned char>(symbol));
    }
}
}

bool EffectiveInput::operator==(const EffectiveInput& other) const
{
    return (eventKey(*this) == eventKey(other)) && (value == other.value);
}

bool supportsExecution(const ExecutionProfile& profile)
{
    const ExecutionProfile supported;
    return (profile.engine == supported.engine) && !profile.extension.empty()
        && (profile.schedule == supported.schedule) && (profile.numeric == supported.numeric)
        && (profile.streams == supported.streams) && ((profile.workers == 1) || (profile.workers == 2));
}

bool canRestart(const ModuleSet& required, const ModuleSet& captured)
{
    return !required.empty() && !required.contains("") && (required == captured);
}

std::vector<EffectiveInput> orderInputs(std::vector<EffectiveInput> events, unsigned workers)
{
    for (const EffectiveInput& event : events) {
        if (event.system.empty() || !validObject(event.subject)) {
            throw std::invalid_argument("Invalid replay input");
        }
    }
    if (workers == 1) {
        std::ranges::sort(events, earlier);
    } else if (workers == 2) {
        const std::vector<EffectiveInput>::iterator middle
            = events.begin() + (std::distance(events.begin(), events.end()) / 2);
        std::future<void> left
            = std::async(std::launch::async, [begin = events.begin(), middle] { std::sort(begin, middle, earlier); });
        std::sort(middle, events.end(), earlier);
        left.get();
        std::ranges::inplace_merge(events, middle, earlier);
    } else {
        throw std::invalid_argument("Unsupported worker count");
    }
    const auto duplicate
        = [](const EffectiveInput& first, const EffectiveInput& second) { return eventKey(first) == eventKey(second); };
    if (std::ranges::adjacent_find(events, duplicate) != events.end()) {
        throw std::invalid_argument("Duplicate event key");
    }
    return events;
}

std::uint32_t streamSeed(const std::string& scenario, const std::string& process, const std::string& object)
{
    if (!validObject(object)) {
        throw std::invalid_argument("Invalid stream subject");
    }
    std::vector<std::uint32_t> words;
    appendKey(words, scenario);
    appendKey(words, process);
    appendKey(words, object);
    std::seed_seq seeds(words.begin(), words.end());
    std::array<std::uint32_t, 1> output { };
    seeds.generate(output.begin(), output.end());
    return output.front();
}
}
