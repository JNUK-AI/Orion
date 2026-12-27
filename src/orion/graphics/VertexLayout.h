#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <orion/World.h>
#include <stdexcept>

namespace orion::graphics {
/// @brief Select safe vertex streams before allocation.
/// @details If a separate attribute exceeds the signed byte range, throw std::length_error.
/// @param count Number of vertices in the immutable mesh.
/// @param binding Whether the context supports separate attribute binding.
/// @return True for one interleaved buffer and false for separate streams.
inline bool useInterleaved(std::size_t count, bool binding)
{
    constexpr std::size_t limit = static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());
    if (count > limit / sizeof(glm::vec3)) {
        throw std::length_error("Vertex attribute exceeds signed byte range");
    }
    return binding && (count <= limit / sizeof(Vertex));
}
}
