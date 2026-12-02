#pragma once

// A controller lost for a moment keeps its last pose (vr/HandDropoutLogic.h):
// each hand of the frame read (ReadFrameHeadAndHands), right after the
// controllers are read and before a hand script or a recording takes them.

#include "vr/HandMode.h"

namespace obvr::camera::hands {

void HoldDroppedHands(vr::HandModeFrame& frame, float dtSeconds);

}  // namespace obvr::camera::hands
