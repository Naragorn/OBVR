#pragma once

// The empty-world watch's engine side (render/EmptyWorldLogic.h): fed the
// draw calls of each world render, it writes the frame down once when the
// world stops drawing with no menu up.

#include "core/Types.h"

namespace obvr::render {

// After a frame's world render: its draw calls, the scene call, and how the
// frame was drawn ("single pass through OBNG", "dual").
void WatchWorldDraws(UInt32 draws, UInt32 sceneCall, const char* how);

}  // namespace obvr::render
