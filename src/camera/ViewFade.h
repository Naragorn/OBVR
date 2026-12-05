#pragma once

// The compositor's fade of the whole view, stepped once a frame before the
// eyes go out (vr/ScreenFade.h holds the decisions): the engine's screen faders
// on the world's frames, and the black behind a loading screen (Nadi,
// 2026-12-03: "der schwarze screen nach dem laden füllt nicht die komplette vr
// sicht. mehr schwarz"). Split out of camera/CameraHook.cpp, which is at its
// size limit; the overlays read the result (ViewFadeNow) for HUD-3.

#include "core/Types.h"

namespace obvr {
struct Config;
}
namespace obvr::vr {
class OpenVRBackend;
}

namespace obvr::camera {

struct ViewFadeFrame {
	UInt32 frame = 0;             // the presented frame
	bool held = false;            // delivered as the held pair
	bool heldBlacked = false;     // the held eyes blacked out behind a loading screen this frame
	bool worldShown = false;      // a world pair drawn or held (not the flat picture)
	bool teleportFading = false;  // the teleport's own fade owns the compositor
	bool pictureCanFade = false;  // a fresh stereo pair, which the renderer can fade
	bool pictureShaded = false;   // that pair wears a shade: only a whole black goes into it
};

// Steps the fade and sends the compositor's part when it changed. Returns the
// fade the fresh eye pair carries itself (vr::kWholeFade; 0 none), for the
// frame's request (HeadsetRenderer::FrameRequest::pictureFade).
float StepViewFade(const Config& config, const vr::OpenVRBackend& backend, const ViewFadeFrame& frame);

// How dark the last step left the view (0 none): the compositor's fade or the
// picture's, whichever is darker - what the overlays fade with.
float ViewFadeNow();

}  // namespace obvr::camera
