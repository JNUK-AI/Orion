#pragma once
#include <orion/Simulation.h>

namespace ArmStudy {
/// @brief Register the arm demonstration.
/// @details Only a world with the study camera activates the system.
/// @param registry Registry for either Orion host.
void install(orion::Registry& registry);
}
