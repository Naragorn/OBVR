#pragma once

#include "core/Types.h"

namespace obvr::game {

// The ridden horse kept where it stands through the dismount (game/DismountDeltaLogic.h): once a frame, with the
// horse ridden (0 off it) and the frame's seconds. Routes the engine's three calls of Animation::GetDelta through
// OBVR the first time a horse is ridden; refused, with one log line, when a call is not where 1.2.0.416 has it.
void StepDismountDelta(UInt32 mountedHorse, float dtSeconds);

}  // namespace obvr::game
