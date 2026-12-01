#include "camera/HudFadeTrace.h"

#include "core/Log.h"
#include "render/CrosshairLayer.h"
#include "render/HandHudLayer.h"
#include "render/HudLayer.h"

namespace obvr::camera {
namespace {

// The most trace lines a session writes: two long fades at 90 frames a second.
constexpr UInt32 kTraceLinesMax = 1200;

}  // namespace

void SayHudFade(const HudFadeFrame& frame) {
	static bool s_following = false;
	static UInt32 s_lines = 16;
	const bool following = frame.scale < 1.0f;
	if (following != s_following && s_lines > 0) {
		--s_lines;
		OBVR_LOG("Hud: %s (the view's fade %.2f, the overlays at %.2f)",
		         following ? "fading with the view" : "back at full light, the view's fade lifted",
		         static_cast<double>(frame.viewFade), static_cast<double>(frame.scale));
	}
	s_following = following;
}

void TraceHudFade(bool enabled, const HudFadeFrame& frame, const render::HudLayer& hud,
                  const render::HandHudLayer& handHud, const render::CrosshairLayer& crosshair,
                  const ui::CanvasOverlay* bars, UInt32 barCount) {
	static bool s_wasOn = false;
	static UInt32 s_lines = 0;
	// A frame the fade is on, and the first one after it.
	const bool on = enabled && (frame.viewFade > 0.0f || frame.scale < 1.0f);
	const bool trace = on || (enabled && s_wasOn);
	s_wasOn = on;
	if (!trace || s_lines >= kTraceLinesMax) {
		return;
	}
	++s_lines;
	UInt32 barsUp = 0;
	float barAlpha = 0.0f;
	for (UInt32 i = 0; bars != nullptr && i < barCount; ++i) {
		if (bars[i].IsVisible()) {
			++barsUp;
			barAlpha = bars[i].Alpha() > barAlpha ? bars[i].Alpha() : barAlpha;
		}
	}
	OBVR_LOG("Hud fade trace: frame %u fade %.3f scale %.3f world %d | hud %d a=%.3f | hand HUD %u quads a=%.3f | crosshair %d "
	         "a=%.3f | enemy bars %u a=%.3f",
	         frame.frame, static_cast<double>(frame.viewFade), static_cast<double>(frame.scale),
	         frame.worldFrame ? 1 : 0, hud.OverlayUp() ? 1 : 0, static_cast<double>(hud.OverlayAlpha()),
	         handHud.QuadsUp(), static_cast<double>(handHud.QuadsAlpha()), crosshair.OverlayUp() ? 1 : 0, static_cast<double>(crosshair.OverlayAlpha()), barsUp,
	         static_cast<double>(barAlpha));
}

}  // namespace obvr::camera
