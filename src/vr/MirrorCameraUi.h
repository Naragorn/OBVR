#pragma once

// The camera's buttons on the Mirror tab's glass (docs/mirror-spec.md 20.6;
// Nadi, 2026-12-03: "am spiegel eine anzeige wie am android handy also den
// kreis mit ring aussenrum und einen drehen button drüber die geste geht nat
// weiter", "füg noch einen 3s timer ein mit button", "nicht unten mitte,
// sondern rechts mitte. alle buttons").
//
// - One column at the glass's right edge, its middle at the glass's middle
//   height, as a phone's camera held sideways: the shutter (a white disc in a
//   white ring) in the middle, the lens's turn (two curved arrows) above it,
//   the 3 second self-timer (a stopwatch with a 3) below it. Sized in metres
//   on the glass (a finger's width and more), shrunk only on a glass too small
//   for them.
// - A press decides on the way out, as the page's touch does: a finger let go
//   over the button it went down on does what the button shows; slid off it
//   first, nothing. The rest of the glass keeps its gestures - a tap is a
//   photo, a swipe up or down turns the camera (vr/MirrorCameraLogic.h).
// - The self-timer: on, a shutter press (the button, a tap on the glass, an
//   A button) counts 3, 2, 1 a second each, big in the glass's middle, a tick
//   each, then takes the photo; another shutter press during the count, the
//   timer's button, or the Mirror tab left stops it without a photo. A turn of
//   the lens during the count does not stop it: the photo is the new lens's.
// - The shutter's disc shrinks while the finger holds it and dips once as a
//   photo goes (kMirrorPulseSeconds); red while the count runs (a press stops
//   it). The timer's icon is yellow while it is on.
//
// Pure; covered by mirror_camera_ui_test. The touch on the buttons is read in
// StepMirrorTouch (vr/MirrorCameraLogic.h) with the button under the tip from
// MirrorButtonAt (vr/MenuPlace.h StepMirrorFinger), the frame's step in
// KeepMirrorFromGame, the pieces in camera/hands/ControlsOut.cpp and their
// texture in vr/MirrorCameraIcons.h.

#include "core/Types.h"
#include "vr/HudTileTree.h"
#include "vr/MirrorCameraIcons.h"
#include "vr/TabletTouch.h"

namespace obvr::vr {

// ------------------------------------------------------------- the layout

inline constexpr float kMirrorShutterMetres = 0.040f;    // the shutter's ring, across
inline constexpr float kMirrorSmallButtonMetres = 0.030f;  // the lens's and the timer's buttons, across
inline constexpr float kMirrorButtonEdgeMetres = 0.015f;   // from the glass's right edge to the shutter's
inline constexpr float kMirrorButtonGapMetres = 0.010f;    // between two buttons' edges
inline constexpr float kMirrorButtonSlackMetres = 0.005f;  // a press this far outside a button still hits it
inline constexpr float kMirrorDigitShare = 0.40f;          // the count's square, of the glass's smaller side
// The column may take at most this much of the glass's height, and its width
// this much of the glass's width; a smaller glass shrinks the buttons.
inline constexpr float kMirrorColumnHeightShare = 0.6f;
inline constexpr float kMirrorColumnWidthShare = 0.3f;

struct MirrorUiCircle {
	bool valid = false;
	float x = 0.0f;  // the middle, the layer's pixels
	float y = 0.0f;
	float r = 0.0f;  // the radius, pixels
};

struct MirrorCameraLayout {
	bool valid = false;
	MirrorUiCircle shutter;
	MirrorUiCircle lens;
	MirrorUiCircle timer;
	UiRect digit;        // the count's square
	float slack = 0.0f;  // pixels
	float scale = 0.0f;  // 1: the buttons at their size in metres
};

inline MirrorUiCircle MirrorUiCircleAt(float x, float y, float r) {
	MirrorUiCircle c;
	c.valid = true;
	c.x = x;
	c.y = y;
	c.r = r;
	return c;
}

// The buttons on `glass` (the layer's pixels), `pixelsPerMetre` the face's.
// None without a glass or a scale.
inline MirrorCameraLayout MirrorCameraLayoutOf(const UiRect& glass, float pixelsPerMetre) {
	MirrorCameraLayout out;
	const float width = glass.right - glass.left;
	const float height = glass.bottom - glass.top;
	if (!glass.valid || !(width > 0.0f) || !(height > 0.0f) || !(pixelsPerMetre > 0.0f)) {
		return out;
	}
	const float columnHeight = kMirrorShutterMetres + 2.0f * (kMirrorButtonGapMetres + kMirrorSmallButtonMetres);
	const float columnWidth = kMirrorButtonEdgeMetres + kMirrorShutterMetres;
	float scale = 1.0f;
	const float byHeight = kMirrorColumnHeightShare * height / (columnHeight * pixelsPerMetre);
	const float byWidth = kMirrorColumnWidthShare * width / (columnWidth * pixelsPerMetre);
	scale = byHeight < scale ? byHeight : scale;
	scale = byWidth < scale ? byWidth : scale;
	const float m = scale * pixelsPerMetre;  // pixels a metre at the buttons' scale
	const float shutterRadius = 0.5f * kMirrorShutterMetres * m;
	const float buttonRadius = 0.5f * kMirrorSmallButtonMetres * m;
	const float x = glass.right - kMirrorButtonEdgeMetres * m - shutterRadius;
	const float y = 0.5f * (glass.top + glass.bottom);
	const float step = shutterRadius + kMirrorButtonGapMetres * m + buttonRadius;
	out.shutter = MirrorUiCircleAt(x, y, shutterRadius);
	out.lens = MirrorUiCircleAt(x, y - step, buttonRadius);
	out.timer = MirrorUiCircleAt(x, y + step, buttonRadius);
	const float side = kMirrorDigitShare * (width < height ? width : height);
	const float middleX = 0.5f * (glass.left + glass.right);
	out.digit.left = middleX - 0.5f * side;
	out.digit.right = middleX + 0.5f * side;
	out.digit.top = y - 0.5f * side;
	out.digit.bottom = y + 0.5f * side;
	out.digit.valid = true;
	out.slack = kMirrorButtonSlackMetres * m;
	out.scale = scale;
	out.valid = true;
	return out;
}

// The button under the layer's pixel (x, y): the nearest whose circle, grown
// by the slack, holds it; None off them all.
inline MirrorButton MirrorButtonAt(const MirrorCameraLayout& layout, float x, float y) {
	if (!layout.valid) {
		return MirrorButton::None;
	}
	const MirrorUiCircle* circles[3] = {&layout.shutter, &layout.lens, &layout.timer};
	const MirrorButton buttons[3] = {MirrorButton::Shutter, MirrorButton::Lens, MirrorButton::Timer};
	MirrorButton best = MirrorButton::None;
	float bestShare = 0.0f;
	for (int i = 0; i < 3; ++i) {
		const MirrorUiCircle& c = *circles[i];
		const float reach = c.r + layout.slack;
		const float dx = x - c.x;
		const float dy = y - c.y;
		const float d2 = dx * dx + dy * dy;
		if (!c.valid || !(reach > 0.0f) || d2 > reach * reach) {
			continue;
		}
		const float share = d2 / (reach * reach);  // nearer its middle, for its size
		if (best == MirrorButton::None || share < bestShare) {
			best = buttons[i];
			bestShare = share;
		}
	}
	return best;
}

inline const char* MirrorButtonName(MirrorButton b) {
	switch (b) {
	case MirrorButton::Shutter:
		return "shutter";
	case MirrorButton::Lens:
		return "lens";
	case MirrorButton::Timer:
		return "self-timer";
	case MirrorButton::None:
		break;
	}
	return "none";
}

// ------------------------------------------------- the frame's step

inline constexpr float kMirrorTimerSeconds = 3.0f;
inline constexpr float kMirrorPulseSeconds = 0.2f;  // the shutter's dip as a photo goes

// What a frame with a menu up brings to the camera's page.
struct MirrorCameraUiFrame {
	bool shown = false;                         // the Mirror tab is chosen and no popup is over it
	MirrorGesture finger = MirrorGesture::None;  // the finger's gesture this frame (StepMirrorTouch)
	MirrorButton fingerButton = MirrorButton::None;  // the button it came from (None: the glass)
	bool aPressed = false;                      // an A button's press this frame (StepMirrorButton)
	MirrorButton held = MirrorButton::None;     // a finger down on this button now
	float dtSeconds = 0.0f;
};

// The self-timer's count stopped.
inline void StopMirrorCount(MirrorCameraUiState& s, MirrorCameraReport& r) {
	r.cancelled = r.cancelled || s.counting;
	s.counting = false;
	s.countSeconds = 0.0f;
}

// One frame: the finger's gesture and the A button to a photo now, the count
// started or stopped, the lens turned or the timer toggled; the count run on
// by `dtSeconds`. With the page not shown the count stops and the press
// animation ends; the timer's setting stays.
inline MirrorCameraReport StepMirrorCameraUi(MirrorCameraUiState& s, const MirrorCameraUiFrame& in) {
	MirrorCameraReport r;
	const float dt = in.dtSeconds > 0.0f ? in.dtSeconds : 0.0f;
	if (s.pulseSeconds >= 0.0f) {
		s.pulseSeconds += dt;
		s.pulseSeconds = s.pulseSeconds < kMirrorPulseSeconds ? s.pulseSeconds : -1.0f;
	}
	if (!in.shown) {
		StopMirrorCount(s, r);
		s.pulseSeconds = -1.0f;
		r.timerOn = s.timerOn;
		return r;
	}
	r.pressed = in.finger != MirrorGesture::None ? in.fingerButton : MirrorButton::None;
	r.flip = in.finger == MirrorGesture::Flip;
	if (in.finger == MirrorGesture::Timer) {
		s.timerOn = !s.timerOn;
		r.timerChanged = true;
		StopMirrorCount(s, r);
	}
	const bool shutter = in.finger == MirrorGesture::Shot || in.aPressed;
	if (s.counting) {
		if (shutter) {
			StopMirrorCount(s, r);
		} else {
			const int before = static_cast<int>(s.countSeconds);
			s.countSeconds += dt;
			if (s.countSeconds >= kMirrorTimerSeconds) {
				s.counting = false;
				s.countSeconds = 0.0f;
				r.shot = true;
				s.pulseSeconds = 0.0f;
			} else {
				r.tick = static_cast<int>(s.countSeconds) != before;
			}
		}
	} else if (shutter && s.timerOn) {
		s.counting = true;
		s.countSeconds = 0.0f;
		r.tick = true;
	} else if (shutter) {
		r.shot = true;
		s.pulseSeconds = 0.0f;
	}
	r.held = in.held;
	r.timerOn = s.timerOn;
	r.counting = s.counting;
	r.digit = s.counting ? static_cast<UInt8>(3 - static_cast<int>(s.countSeconds)) : 0;
	r.pulseSeconds = s.pulseSeconds;
	return r;
}

// ------------------------------------------------------------ the look

inline constexpr float kMirrorDiscShare = 0.76f;      // the disc's size, of the ring's
inline constexpr float kMirrorDiscHeldShare = 0.66f;  // pressed by the finger
inline constexpr float kMirrorDiscDip = 0.12f;        // the most a photo's dip takes off it
inline constexpr UInt32 kMirrorUiWhite = 0xFFFFFFFFu;
inline constexpr UInt32 kMirrorUiPressed = 0xFFB4B4B4u;  // a button under the finger
inline constexpr UInt32 kMirrorUiCounting = 0xFFE53935u; // the disc while the count runs
inline constexpr UInt32 kMirrorUiTimerOn = 0xFFFFD54Fu;  // the timer's icon while it is on

// The disc's size, of the ring's, this frame.
inline float MirrorDiscShare(const MirrorCameraReport& r) {
	float share = r.held == MirrorButton::Shutter ? kMirrorDiscHeldShare : kMirrorDiscShare;
	if (r.pulseSeconds >= 0.0f && r.pulseSeconds < kMirrorPulseSeconds) {
		// Down at once, back over the dip's time.
		const float dipped = kMirrorDiscShare - kMirrorDiscDip * (1.0f - r.pulseSeconds / kMirrorPulseSeconds);
		share = dipped < share ? dipped : share;
	}
	return share;
}

// The camera's pieces this frame, in their drawing order (ring, disc, lens,
// timer, count): where on the face, which cell of the icons' texture
// (vr/MirrorCameraIcons.h, its texels) and the colour it is drawn in (the
// texture times it). The count only while it runs.
inline constexpr UInt32 kMirrorCameraPieceCount = 5;

struct MirrorCameraPiece {
	bool valid = false;
	UiRect rect;
	UiRect source;
	UInt32 colour = kMirrorUiWhite;
};

inline UiRect MirrorUiSquare(const MirrorUiCircle& c, float share = 1.0f) {
	UiRect r;
	if (!c.valid) {
		return r;
	}
	const float h = c.r * share;
	r.left = c.x - h;
	r.right = c.x + h;
	r.top = c.y - h;
	r.bottom = c.y + h;
	r.valid = h > 0.0f;
	return r;
}

inline void MirrorCameraPiecesOf(const MirrorCameraLayout& layout, const MirrorCameraReport& r,
                                 MirrorCameraPiece (&out)[kMirrorCameraPieceCount]) {
	for (MirrorCameraPiece& p : out) {
		p = MirrorCameraPiece{};
	}
	if (!layout.valid) {
		return;
	}
	const auto set = [&](UInt32 i, const UiRect& rect, MirrorIcon icon, UInt32 colour) {
		out[i].valid = rect.valid;
		out[i].rect = rect;
		out[i].source = MirrorIconSource(icon);
		out[i].colour = colour;
	};
	set(0, MirrorUiSquare(layout.shutter), MirrorIcon::Ring, kMirrorUiWhite);
	set(1, MirrorUiSquare(layout.shutter, MirrorDiscShare(r)), MirrorIcon::Disc,
	    r.counting ? kMirrorUiCounting : r.held == MirrorButton::Shutter ? kMirrorUiPressed : kMirrorUiWhite);
	set(2, MirrorUiSquare(layout.lens), MirrorIcon::Lens, r.held == MirrorButton::Lens ? kMirrorUiPressed : kMirrorUiWhite);
	set(3, MirrorUiSquare(layout.timer), MirrorIcon::Timer,
	    r.held == MirrorButton::Timer ? kMirrorUiPressed : r.timerOn ? kMirrorUiTimerOn : kMirrorUiWhite);
	if (r.counting && r.digit >= 1 && r.digit <= 3) {
		set(4, layout.digit, MirrorDigitIcon(r.digit), kMirrorUiWhite);
	}
}

}  // namespace obvr::vr
