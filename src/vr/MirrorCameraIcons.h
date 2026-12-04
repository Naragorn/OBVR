#pragma once

// The camera's icons on the Mirror tab's glass (vr/MirrorCameraUi.h,
// docs/mirror-spec.md 20.6): one texture made once on the CPU, as the
// mirror's dust is (vr/MirrorDust.h) - no file to ship, no shader. Eight
// square cells side by side in two rows: the shutter's ring (on a dark round), its disc, the
// lens's turn (two curved arrows on a dark round), the self-timer (a
// stopwatch with a 3 on a dark round), the count's 1, 2 and 3 (white, a dark
// edge round them, readable on a bright picture), and one left empty.
// Each shape is drawn from its distance to the pixel, smoothed over one texel,
// white over a soft dark shadow; premultiplied (the tablet's pieces blend one,
// inverse source alpha), A8R8G8B8's order in a 32-bit word. The same texels
// every time. Pure; covered by mirror_camera_ui_test.

#include "core/MathFns.h"
#include "core/Types.h"
#include "vr/HudTileTree.h"

namespace obvr::vr {

inline constexpr UInt32 kMirrorIconCell = 256;
inline constexpr UInt32 kMirrorIconColumns = 4;
inline constexpr UInt32 kMirrorIconRows = 2;
inline constexpr UInt32 kMirrorIconsWidth = kMirrorIconCell * kMirrorIconColumns;
inline constexpr UInt32 kMirrorIconsHeight = kMirrorIconCell * kMirrorIconRows;

enum class MirrorIcon : UInt8 { Ring, Disc, Lens, Timer, One, Two, Three, Empty };

inline MirrorIcon MirrorDigitIcon(UInt32 digit) {
	return digit == 1 ? MirrorIcon::One : digit == 2 ? MirrorIcon::Two : digit == 3 ? MirrorIcon::Three : MirrorIcon::Empty;
}

// A cell's texels in the texture, a texel in from each edge so that the
// filter never reads the neighbour.
inline UiRect MirrorIconSource(MirrorIcon icon) {
	const UInt32 i = static_cast<UInt32>(icon);
	UiRect r;
	r.left = static_cast<float>((i % kMirrorIconColumns) * kMirrorIconCell) + 1.0f;
	r.top = static_cast<float>((i / kMirrorIconColumns) * kMirrorIconCell) + 1.0f;
	r.right = r.left + static_cast<float>(kMirrorIconCell) - 2.0f;
	r.bottom = r.top + static_cast<float>(kMirrorIconCell) - 2.0f;
	r.valid = true;
	return r;
}

namespace mirror_icons {

struct P {
	float x;
	float y;
};

inline float Length(float x, float y) { return math::Sqrt(x * x + y * y); }

// The distance from p to the segment a-b.
inline float ToSegment(P p, P a, P b) {
	const float bx = b.x - a.x;
	const float by = b.y - a.y;
	const float px = p.x - a.x;
	const float py = p.y - a.y;
	const float len2 = bx * bx + by * by;
	float t = len2 > 0.0f ? (px * bx + py * by) / len2 : 0.0f;
	t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
	return Length(px - t * bx, py - t * by);
}

// The distance from p to the arc round c of radius r from angle a0 to a1
// (radians, a0 < a1, clockwise on the screen: y grows down).
inline float ToArc(P p, P c, float r, float a0, float a1) {
	const float dx = p.x - c.x;
	const float dy = p.y - c.y;
	float a = math::Atan2(dy, dx);
	while (a < a0) {
		a += math::kTwoPi;
	}
	if (a <= a1) {
		const float d = Length(dx, dy) - r;
		return d < 0.0f ? -d : d;
	}
	const P e0{c.x + r * math::Cos(a0), c.y + r * math::Sin(a0)};
	const P e1{c.x + r * math::Cos(a1), c.y + r * math::Sin(a1)};
	const float d0 = Length(p.x - e0.x, p.y - e0.y);
	const float d1 = Length(p.x - e1.x, p.y - e1.y);
	return d0 < d1 ? d0 : d1;
}

inline float Min(float a, float b) { return a < b ? a : b; }

// How much of a texel a shape `distance` from its edge covers (negative:
// inside), smoothed over one texel of `texel` size.
inline float Cover(float distance, float texel) {
	const float c = 0.5f - distance / texel;
	return c < 0.0f ? 0.0f : c > 1.0f ? 1.0f : c;
}

inline constexpr float kDeg = math::kPi / 180.0f;

// The strokes of a digit in a box from (0, 0) to (0.6, 1), y down: their
// distance to p.
inline float ToDigit(UInt32 digit, P p) {
	switch (digit) {
	case 1:
		return Min(ToSegment(p, P{0.34f, 0.0f}, P{0.34f, 1.0f}), ToSegment(p, P{0.34f, 0.0f}, P{0.12f, 0.18f}));
	case 2: {
		const P c{0.30f, 0.27f};
		const P end{c.x + 0.25f * math::Cos(30.0f * kDeg), c.y + 0.25f * math::Sin(30.0f * kDeg)};
		const float arc = ToArc(p, c, 0.25f, -180.0f * kDeg, 30.0f * kDeg);
		return Min(arc, Min(ToSegment(p, end, P{0.03f, 1.0f}), ToSegment(p, P{0.03f, 1.0f}, P{0.58f, 1.0f})));
	}
	case 3:
		return Min(ToArc(p, P{0.30f, 0.25f}, 0.23f, -160.0f * kDeg, 90.0f * kDeg),
		           ToArc(p, P{0.30f, 0.73f}, 0.26f, -90.0f * kDeg, 160.0f * kDeg));
	default:
		return 1e9f;
	}
}

// A digit `height` high with its box's middle at `middle` (cell units).
inline float ToDigitAt(UInt32 digit, P p, P middle, float height) {
	const P local{(p.x - middle.x) / height + 0.30f, (p.y - middle.y) / height + 0.5f};
	return ToDigit(digit, local) * height;
}

// The lens's turn: two arcs round the middle, an arrowhead at each one's end,
// clockwise.
inline float ToLensArrows(P p) {
	const P c{0.5f, 0.5f};
	const float r = 0.25f;
	float d = Min(ToArc(p, c, r, -160.0f * kDeg, -25.0f * kDeg), ToArc(p, c, r, 20.0f * kDeg, 155.0f * kDeg));
	const float ends[2] = {-25.0f * kDeg, 155.0f * kDeg};
	for (float a : ends) {
		const P tip{c.x + r * math::Cos(a), c.y + r * math::Sin(a)};
		const P along{-math::Sin(a), math::Cos(a)};  // the way the arc runs on
		const P out{math::Cos(a), math::Sin(a)};
		const P tipFront{tip.x + 0.05f * along.x, tip.y + 0.05f * along.y};
		const P barbOut{tip.x - 0.05f * along.x + 0.09f * out.x, tip.y - 0.05f * along.y + 0.09f * out.y};
		const P barbIn{tip.x - 0.05f * along.x - 0.09f * out.x, tip.y - 0.05f * along.y - 0.09f * out.y};
		d = Min(d, Min(ToSegment(p, tipFront, barbOut), ToSegment(p, tipFront, barbIn)));
	}
	return d;
}

// The stopwatch: its round face, the stem and the crown on top, the button
// at its shoulder, and a 3 in it.
inline float ToStopwatch(P p) {
	const P c{0.5f, 0.55f};
	const float face = Length(p.x - c.x, p.y - c.y) - 0.22f;
	float d = face < 0.0f ? -face : face;
	d = Min(d, ToSegment(p, P{0.5f, 0.25f}, P{0.5f, 0.32f}));
	d = Min(d, ToSegment(p, P{0.43f, 0.24f}, P{0.57f, 0.24f}));
	d = Min(d, ToSegment(p, P{0.66f, 0.36f}, P{0.71f, 0.31f}));
	return Min(d, ToDigitAt(3, p, c, 0.22f));
}

// A cell's texel as (alpha, grey of the white over it), both 0..1: the
// shape's white over its shadow, both on the dark round of a small button.
struct Texel {
	float alpha = 0.0f;
	float white = 0.0f;  // premultiplied: the colour's share
};

inline void Over(Texel& t, float alpha, float grey) {
	t.white = grey * alpha + t.white * (1.0f - alpha);
	t.alpha = alpha + t.alpha * (1.0f - alpha);
}

inline constexpr float kStroke = 0.035f;  // half a line's width, cell units
inline constexpr float kShadow = 0.025f;  // the shadow's reach past it, to the cell's edge round the ring
// Softer and more see-through since 2026-12-04 (Nadi: "die camera buttons
// noch weicher und durchsichtiger machen"), after the day before's "mehr
// opaque" had made them nearly solid (shadow 0.65, the small buttons' round
// 0.80, the ring's 0.55): the white lines and the disc at 0.8 so the picture
// shows through them too, a light round under each button, and the lines'
// shadow fading out from the line instead of ending at an edge.
inline constexpr float kLineAlpha = 0.80f;       // the white lines and the shutter's disc
inline constexpr float kShadowAlpha = 0.35f;     // the shadow at the line's edge
inline constexpr float kRoundAlpha = 0.30f;      // the small buttons' dark round
inline constexpr float kRingRoundAlpha = 0.20f;  // the shutter's, between its ring and disc

// How much of the shadow is left `beyond` past a line's edge: all of it at
// the edge, nothing at kShadow, smoothly between; none under the line, so the
// picture shows through the white undarkened.
inline float ShadowFade(float beyond) {
	const float f = beyond < 0.0f || beyond >= kShadow ? 0.0f : 1.0f - beyond / kShadow;
	return f * f;
}

// A line drawing of `distance` (to the lines' middles): white strokes over a
// soft shadow.
inline void Lines(Texel& t, float distance, float texel, float stroke = kStroke) {
	Over(t, kShadowAlpha * ShadowFade(distance - stroke), 0.0f);
	Over(t, kLineAlpha * Cover(distance - stroke, texel), 1.0f);
}

inline Texel IconTexel(MirrorIcon icon, P p, float texel) {
	Texel t;
	const float fromMiddle = Length(p.x - 0.5f, p.y - 0.5f);
	switch (icon) {
	case MirrorIcon::Ring: {
		const float ring = fromMiddle - 0.44f;
		Over(t, kRingRoundAlpha * Cover(fromMiddle - 0.44f, texel), 0.0f);
		Lines(t, ring < 0.0f ? -ring : ring, texel);
		break;
	}
	case MirrorIcon::Disc:
		Over(t, kShadowAlpha * ShadowFade(fromMiddle - 0.47f), 0.0f);
		Over(t, kLineAlpha * Cover(fromMiddle - 0.47f, texel), 1.0f);
		break;
	case MirrorIcon::Lens:
	case MirrorIcon::Timer:
		Over(t, kRoundAlpha * Cover(fromMiddle - 0.48f, texel), 0.0f);
		Lines(t, icon == MirrorIcon::Lens ? ToLensArrows(p) : ToStopwatch(p), texel, 0.032f);
		break;
	case MirrorIcon::One:
	case MirrorIcon::Two:
	case MirrorIcon::Three: {
		const UInt32 digit = static_cast<UInt32>(icon) - static_cast<UInt32>(MirrorIcon::One) + 1;
		const float d = ToDigitAt(digit, p, P{0.5f, 0.5f}, 0.70f);
		Over(t, 0.6f * Cover(d - 0.055f - 0.035f, texel), 0.0f);
		Over(t, Cover(d - 0.055f, texel), 1.0f);
		break;
	}
	case MirrorIcon::Empty:
		break;
	}
	return t;
}

inline UInt32 Pack(const Texel& t) {
	const auto byte = [](float v) {
		const float c = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
		return static_cast<UInt32>(c * 255.0f + 0.5f);
	};
	const UInt32 a = byte(t.alpha);
	UInt32 w = byte(t.white);
	w = w > a ? a : w;  // premultiplied: never brighter than opaque
	return (a << 24) | (w << 16) | (w << 8) | w;
}

}  // namespace mirror_icons

// The whole texture, kMirrorIconsWidth by kMirrorIconsHeight texels, rows
// top down, into `texels` (that many words).
inline void FillMirrorCameraIcons(UInt32* texels) {
	using namespace mirror_icons;
	const float texel = 1.0f / static_cast<float>(kMirrorIconCell);
	for (UInt32 y = 0; y < kMirrorIconsHeight; ++y) {
		for (UInt32 x = 0; x < kMirrorIconsWidth; ++x) {
			const UInt32 cell = (y / kMirrorIconCell) * kMirrorIconColumns + x / kMirrorIconCell;
			const P p{(static_cast<float>(x % kMirrorIconCell) + 0.5f) * texel,
			          (static_cast<float>(y % kMirrorIconCell) + 0.5f) * texel};
			texels[y * kMirrorIconsWidth + x] = Pack(IconTexel(static_cast<MirrorIcon>(cell), p, texel));
		}
	}
}

}  // namespace obvr::vr
