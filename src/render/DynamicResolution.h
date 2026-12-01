#pragma once

// Dynamic resolution for the single pass ([Render] DynamicResolution): the
// frame's world render scale, advanced once per single-pass candidate from
// the compositor's GPU time of the frame finished one back, and the frame's
// one decision every reader takes (DynamicResolutionLogic.h FrameLayoutFor:
// the scale on a single-pass frame, the whole half on any other) - the world
// camera's port and the eye data for OBNG (both declared in
// render/ObngStereo.h), the eye copies' crops and the eye rectangle
// (render/SceneRenderHook.h). The decisions are
// render/DynamicResolutionLogic.h's; the state has one owner here.

#include "render/DynamicResolutionLogic.h"

#include <cstdint>

namespace obvr::render {

// The frame's scale, for the log (1 with the setting off).
float DynamicResolutionScale();

}  // namespace obvr::render
