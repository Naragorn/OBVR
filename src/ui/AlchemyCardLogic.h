#pragma once

// When and how the card over the mortar shows (docs/alchemy-bench-spec.md
// "The card"), apart from the engine so every frame of it is tested: the
// fade in and out, which content is painted, and what a gap, a menu or a
// change mid-fade does. Nadi's rule "State changes without glitches or side
// effects" (global CLAUDE.md): hidden first, alpha set before the overlay is
// shown, the old picture up until the new one is painted (CanvasOverlay::Show
// paints and uploads within the call, so a swap is one frame's work), fades
// from the alpha they are at - no snap - and the overlay hidden only once the
// fade-out has reached 0. Pure.

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"
#include "vr/OpenVRTypes.h"

namespace obvr::ui::alchemy_card {

inline constexpr float kFadeSeconds = 0.15f;      // in and out (the spec's 0.15 s)
inline constexpr float kGraceSeconds = 0.12f;     // a gap in the bench's view shorter than this changes nothing
inline constexpr float kLongestStepSeconds = 0.1f;  // a long frame moves the fade at most this far
inline constexpr float kAboveRimMetres = 0.12f;   // the card's centre over the bowl's top (G, the headset decides)
inline constexpr float kWidthMetres = 0.18f;      // (G: the spec's 14 cm grown for 3-4 mm letters)

enum class Phase : UInt8 { Hidden = 0, FadingIn = 1, Shown = 2, FadingOut = 3 };

inline const char* PhaseName(Phase p) {
	switch (p) {
	case Phase::FadingIn:
		return "fading in";
	case Phase::Shown:
		return "shown";
	case Phase::FadingOut:
		return "fading out";
	default:
		return "hidden";
	}
}

struct CardState {
	Phase phase = Phase::Hidden;
	float alpha = 0.0f;
	float absentSeconds = 0.0f;  // how long `wanted` has been false
	UInt32 shownRevision = 0;    // the content the overlay carries (0: none yet)
};

struct CardInput {
	bool wanted = false;          // a bench in reach with ingredients, a prediction to show, the head seen
	bool suspended = false;       // a menu is up: hidden at once, everything kept for after
	UInt32 contentRevision = 0;   // the newest content's revision (never 0 while wanted)
	float seconds = 0.0f;         // since the last frame
};

struct CardOutput {
	bool show = false;            // Show the overlay this frame (else Hide)
	float alpha = 0.0f;           // the overlay's alpha, set before it is shown
	UInt32 paintRevision = 0;     // the content to show: its picture painted first when new
	bool started = false;         // the card began to appear (for the log)
	bool ended = false;           // the card is gone (for the log)
};

inline float StepSeconds(float s) {
	if (!(s > 0.0f)) {
		return 0.0f;  // negative, zero, NaN
	}
	return s < kLongestStepSeconds ? s : kLongestStepSeconds;
}

inline CardOutput StepCard(CardState& c, const CardInput& in) {
	CardOutput out;
	const float dt = StepSeconds(in.seconds);
	const float rate = dt / kFadeSeconds;
	if (in.suspended) {
		// Frozen as it is; shown again as it was once the menu goes.
		out.paintRevision = c.shownRevision;
		out.alpha = c.alpha;
		return out;
	}
	const Phase before = c.phase;
	if (in.wanted && in.contentRevision != 0) {
		c.absentSeconds = 0.0f;
		c.shownRevision = in.contentRevision;  // a new content is painted before this frame shows it
		if (c.phase != Phase::Shown) {
			c.alpha += rate;
			c.phase = c.alpha >= 1.0f ? Phase::Shown : Phase::FadingIn;
			c.alpha = c.alpha >= 1.0f ? 1.0f : c.alpha;
		}
	} else if (c.phase != Phase::Hidden) {
		c.absentSeconds += dt;
		if (c.absentSeconds > kGraceSeconds || c.phase == Phase::FadingOut) {
			// The old content stays painted through the fade-out.
			c.alpha -= rate;
			c.phase = c.alpha <= 0.0f ? Phase::Hidden : Phase::FadingOut;
			c.alpha = c.alpha <= 0.0f ? 0.0f : c.alpha;
		}
	}
	out.show = c.phase != Phase::Hidden && c.alpha > 0.0f;
	out.alpha = out.show ? c.alpha : 0.0f;
	out.paintRevision = c.shownRevision;
	out.started = before == Phase::Hidden && c.phase != Phase::Hidden;
	out.ended = before != Phase::Hidden && c.phase == Phase::Hidden;
	return out;
}

// The card's place: kAboveRimMetres over the bowl's top (tracking space,
// metres, y up), its face turned to the eyes about the up axis only - it
// never tilts with the head (the spec's "Where").
inline vr::openvr::HmdMatrix34 CardPose(const NiPoint3& bowlTop, const NiPoint3& eyes) {
	const NiPoint3 at{bowlTop.x, bowlTop.y + kAboveRimMetres, bowlTop.z};
	NiPoint3 z{eyes.x - at.x, 0.0f, eyes.z - at.z};
	const float length = math::Sqrt(z.LengthSquared());
	z = length > 1e-4f ? z * (1.0f / length) : NiPoint3{0.0f, 0.0f, 1.0f};
	const NiPoint3 x{z.z, 0.0f, -z.x};
	const NiPoint3 y{0.0f, 1.0f, 0.0f};
	vr::openvr::HmdMatrix34 pose{};
	const NiPoint3 axes[3] = {x, y, z};
	for (int column = 0; column < 3; ++column) {
		pose.m[0][column] = axes[column].x;
		pose.m[1][column] = axes[column].y;
		pose.m[2][column] = axes[column].z;
	}
	pose.m[0][3] = at.x;
	pose.m[1][3] = at.y;
	pose.m[2][3] = at.z;
	return pose;
}

// The ground share as the card draws it: twentieths, so grinding repaints the
// card at most twenty times an ingredient instead of every frame; -1 (no bar)
// before the first stroke.
inline SInt32 GroundSteps(float share) {
	if (!(share > 0.0f)) {
		return -1;
	}
	const float s = share < 1.0f ? share : 1.0f;
	return static_cast<SInt32>(s * 20.0f + 0.5f);
}

}  // namespace obvr::ui::alchemy_card
