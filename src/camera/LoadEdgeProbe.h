#pragma once

// [Debug] LoadEdgeProbe=N (N loads kept, 0 off): the frames right after every
// load, pictured and traced (the plan and its reasons in
// test/LoadEdgeProbePlan.h; docs/flicker-inventory.md NEW-12). In the window:
// both eyes and the HUD layer filmed 256 wide into
// OBVR-LoadEdge\<slot>-<L|R|H>-NNNN.bmp beside the game, and a "Load edge:"
// log line a frame. Off it costs one compare a frame.

#include "core/Types.h"

namespace obvr::render {
class HeadsetRenderer;
class HudLayer;
}  // namespace obvr::render
namespace obvr::vr {
class OpenVRBackend;
}

namespace obvr::camera {

// Once a frame, after the eye pictures are final. `keep` the INI's value.
void StepLoadEdgeProbe(const render::HeadsetRenderer& renderer, vr::OpenVRBackend& backend,
                       const render::HudLayer& hud, void* gameDevice, UInt32 keep, bool worldFrame, float dt);

}  // namespace obvr::camera
