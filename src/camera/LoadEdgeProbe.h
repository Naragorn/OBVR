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
void StepLoadEdgeProbe(const render::HeadsetRenderer& renderer, vr::OpenVRBackend& backend, void* gameDevice, UInt32 keep,
                       UInt32 worldlessStreak, float dt);

// The HUD layer's film, called just before the layer is handed to its overlay
// (CameraHook.cpp MaybeSubmitOverlays): what the panel in front of the eyes
// shows. With the hands on, the HUD's elements are lifted onto the hands' quads
// and erased from the layer (render/HandHudLayer.cpp), so this film is black
// but for what stays on the panel - a loading screen's text, a message, a
// subtitle: every HUD picture of both harness checks of 2026-12-05 was black
// after the load's first frame, before and after the film moved here from the
// Present hook. It follows the window of the frame before (the plan is stepped
// at the Present hook, after this), so its pictures lag the eyes' by one frame;
// a frame without a hand-over has no HUD picture. Only the believed part of the
// layer (where the 2D draws, the top left) is filmed.
void FilmLoadEdgeHud(const render::HudLayer& hud, void* gameDevice, float dt);

// Debug.HudTileProbe's line for each of the first 90 frames after a load:
// what the layer holds - captured and cleared this frame or not, the menu on
// top, the interface fade (moved here from CameraHook.cpp unchanged).
void SayHudAfterLoad(bool on, bool loading, bool worldFrame, UInt32 presentedFrame, const render::HudLayer& hud);

}  // namespace obvr::camera
