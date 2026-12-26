#pragma once
#include <orion/Identity.h>

namespace orion {
/// @brief Compare adjacent declarations of one directed crossing.
/// @details Require distinct persistent endpoints. Local handles cannot identify an endpoint.
/// @param outgoing Network edge from the supplying region.
/// @param incoming Same edge as recorded by the receiving region.
/// @return True for identical, valid network declarations.
bool agreesAcross(const ObjectLink& outgoing, const ObjectLink& incoming);
}
