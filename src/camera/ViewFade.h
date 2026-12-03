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
};

// Steps the fade and sends it when it changed. Returns what the compositor
// holds from OBVR now (0 none).
float StepViewFade(const Config& config, const vr::OpenVRBackend& backend, const ViewFadeFrame& frame);

// What the last step left the compositor holding (0 none).
float ViewFadeNow();

}  // namespace obvr::camera
