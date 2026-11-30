#pragma once

// What the view's fade does to the overlays, said for the log
// (docs/flicker-inventory.md HUD-3): a line when they start to follow the fade
// and when they are back at full light, the first several times; and with
// [Debug] HudTileProbe a line for every frame a fade is on, one state per
// overlay (up or not, the opacity it was last given, the fade it follows), the
// instrument for a load fade in a harness run. Split out of
// camera/CameraHook.cpp, which is at its size limit.

#include "core/Types.h"
#include "ui/CanvasOverlay.h"

namespace obvr::render {
class HudLayer;
class HandHudLayer;
class CrosshairLayer;
}  // namespace obvr::render

namespace obvr::camera {

struct HudFadeFrame {
	UInt32 frame = 0;       // the presented frame
	float viewFade = 0.0f;  // the alpha the compositor was last sent
	float scale = 1.0f;     // what the overlays are given (vr::HudFadeScale)
	bool worldFrame = false;
};

// The change lines. Cheap when nothing changed.
void SayHudFade(const HudFadeFrame& frame);

// The per-frame trace, after the overlays were submitted. `enabled` is the
// Debug switch; nothing is done, and nothing read, when it is off.
void TraceHudFade(bool enabled, const HudFadeFrame& frame, const render::HudLayer& hud,
                  const render::HandHudLayer& handHud, const render::CrosshairLayer& crosshair,
                  const ui::CanvasOverlay* bars, UInt32 barCount);

}  // namespace obvr::camera
