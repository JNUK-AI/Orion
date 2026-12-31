#pragma once
#include <map>
#include <orion/Deformation.h>
namespace orion::graphics {
/// @brief Associate completed snapshots with vertex streams on this context.
/// @details The device owns the buffers. Weak keys never extend the lifetime of a frame.
using PoseStreams = std::map<std::weak_ptr<const std::vector<Vertex>>, unsigned, std::owner_less<>>;

/// @brief Create the optional graphics backend.
/// @details The renderer retains the stream table while a device exists.
/// @param streams Shared table of prepared triangle buffers.
/// @return Context-bound compute device or null for OpenGL 3.3.
std::unique_ptr<PoseDevice> makeCompute(PoseStreams& streams);

extern const char* const skinKernel; ///< Dual quaternion blend and radial response.
extern const char* const normalKernel; ///< Incident triangle reduction.
extern const char* const distanceKernel; ///< Nearest oriented triangle search.
}
