#pragma once

namespace obvr::vr {

// What an overlay's opacity was last given, so SetOverlayAlpha is called when
// it changes and always before the overlay is shown: an overlay shown at a
// stale opacity is composed once that way (docs/flicker-inventory.md HO-8,
// HUD-3). A new overlay holds 1, which is OpenVR's own default.
struct OverlayAlphaState {
	float sent = 1.0f;
};

inline float ClampOverlayAlpha(float alpha) { return alpha > 0.0f ? (alpha < 1.0f ? alpha : 1.0f) : 0.0f; }

// True when `want` (clamped) differs from what was sent; `state` then holds it.
inline bool StepOverlayAlpha(OverlayAlphaState& state, float want) {
	const float a = ClampOverlayAlpha(want);
	if (a == state.sent) {
		return false;
	}
	state.sent = a;
	return true;
}

// A frame that cannot hand its picture over (the Vulkan context or the
// interop bracket would not open) keeps the last quads up for a few frames,
// as a one-frame hiccup must not blink them, and hides them once the failure
// lasts: a quad held for good would hang at a pose and opacity nobody updates
// (docs/flicker-inventory.md HUD-4).
inline constexpr unsigned kOverlayHoldFrames = 5;

struct OverlayHoldState {
	unsigned failed = 0;  // frames in a row that could not submit
};

// True when the overlays are to be hidden this frame.
inline bool StepOverlayHold(OverlayHoldState& state, bool submitted) {
	if (submitted) {
		state.failed = 0;
		return false;
	}
	++state.failed;
	return state.failed > kOverlayHoldFrames;
}

}  // namespace obvr::vr
