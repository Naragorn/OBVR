#pragma once

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::render {

// The figure the engine draws in its menus - the inventory's paperdoll, the
// stats page's - fitted to the rows the 2D layer shows.
//
// The engine keeps a scene of its own in the interface manager for it (its
// constructor 0x57E510, read with Ghidra 2026-10-23): a root, a shadow scene
// node, the "PlayerSceneLight" the fMenuPlayerLight settings colour, and an
// NiNode at manager+0x60 the player's model ("PlayerInventoryPC") is hung on
// at no offset. The scene's camera sits at its origin looking along +y; the
// engine stands the holder 33 units right, 168 ahead and 99 below that axis,
// turned to face the camera (finery-paperdoll.txt 2026-10-23 12:22). The
// model draws go through a projection of 45.7 by 26.6 degrees at the
// believed 16:9 (the vertex shader's c0 to c3, read 12:25) - a camera that
// sees 13.3 degrees down, while the figure's feet stand 30.5 degrees below
// its axis: everything under 40 units below the axis is outside the view,
// and 40 units above the feet is the hips. Which is the picture: the robe
// ending at the hips with nothing beneath, on the harness's woman, the male
// Altmer and the Quest 3 tester's (his "disappearing outfit", 2026-10-17),
// with the body code off and the dual pass off alike. Where the engine's 168
// and 99 come from, and what it assumes of the view, is not read; what is
// read is the view and the figure, and that is enough to stand the figure
// where the view sees it.
//
// So the holder is moved: the figure's middle on the axis, far enough that
// its height with a margin fills the view's rows, the engine's own angle to
// the side kept. The figure's top and bottom come from the model's world
// bound (the sphere round everything on it, the drawn weapon included) over
// its root - the head bone with a head on top read 119 units for a figure
// the view then showed 144 tall from the feet 14 below the root to the
// sword's tip (12:34, the margin gone). Pure, over plain values;
// InterfaceRenderHook reads the scene and writes the holder.

// How much of the view's height the bound leaves free, as a factor over its
// half-height. The bound is a sphere, its radius the farthest point on the
// figure in any direction, so it already stands past the figure's top and
// bottom (the woman with a drawn sword: the sphere from 26 units below her
// feet to 30 over the sword's tip, 12:37, the figure itself three quarters
// of it); 1.05 leaves the sphere a sliver inside the rows and the figure
// well clear of the HUD bar along the bottom.
inline constexpr float kMenuModelMargin = 1.05f;

struct MenuModelFitInput {
	bool holderFound = false;
	bool modelAttached = false;
	float figureBottom = 0.0f;   // units from the model's root, down negative
	float figureTop = 0.0f;      // units from the model's root
	float tanHalfY = 0.0f;       // the view's vertical half-angle, as its tangent
	NiPoint3 engine{0.0f, 0.0f, 0.0f};  // where the engine stands the model's root (right, ahead, up)
};

struct MenuModelFitVerdict {
	bool fit = false;
	NiPoint3 pos{0.0f, 0.0f, 0.0f};  // where the model's root goes
};

inline bool MenuModelNumber(float v) { return v == v && v < 1.0e9f && v > -1.0e9f; }

inline MenuModelFitVerdict FitMenuModel(const MenuModelFitInput& in) {
	MenuModelFitVerdict v;
	if (!in.holderFound || !in.modelAttached) {
		return v;
	}
	if (!MenuModelNumber(in.figureBottom) || !MenuModelNumber(in.figureTop) ||
	    !(in.figureTop - in.figureBottom > 10.0f)) {
		return v;
	}
	if (!MenuModelNumber(in.tanHalfY) || !(in.tanHalfY > 0.01f)) {
		return v;
	}
	if (!MenuModelNumber(in.engine.x) || !MenuModelNumber(in.engine.y) || !(in.engine.y > 1.0f)) {
		return v;
	}
	const float half = (in.figureTop - in.figureBottom) * 0.5f;
	const float middle = (in.figureTop + in.figureBottom) * 0.5f;
	const float distance = half * kMenuModelMargin / in.tanHalfY;
	v.fit = true;
	v.pos = NiPoint3{distance * (in.engine.x / in.engine.y), distance, -middle};
	return v;
}

// The view's y scale, read off one model draw's world-view-projection (the
// vertex shader's c0 to c3, one row each: clip x, y, z, w).
//
// c1.z alone is the y scale only for a piece whose own z axis stands up in
// the scene - the body. A rigid piece turned in the hand or at the hip gives
// the scale times the cosine of its tilt: in one frame the body read 4.229,
// the sheathed sword's pieces 0.075 and 0.027 (paperdoll-size.txt
// 2026-10-25 20:07), and whichever draw came last stood the figure. At 0.027
// the fit put it 2.6 units from the camera instead of 405 - the camera inside
// the figure, nothing to see (Nadi's "extrem vergrößert", Windows,
// 2026-10-24). The rows' lengths do not turn with the piece: the y row is the
// view's up times the y scale, the w row the view's direction, both in the
// piece's own units, so the y row's length over the w row's is the y scale
// for every piece at any turn and any scale of its own.
//
// Only rows that read as a perspective's are taken: the depth row along the
// view's direction (Direct3D's z = a w + b, a 1.001 here), the x and y rows
// square to it and to each other. Another layout - the Windows log's draws
// with the projection in c1 to c4, whose c1 is the x row - is refused, and so
// is anything not a number. A refusal leaves yScale as it was.
inline constexpr float kMenuViewRowSlack = 0.01f;  // of the rows' lengths, for "square" and "along"

inline bool MenuViewYScaleFromRows(const float* c, float& yScale) {
	if (c == nullptr) {
		return false;
	}
	for (int i = 0; i < 16; ++i) {
		if (!MenuModelNumber(c[i])) {
			return false;
		}
	}
	const float* const x = c;
	const float* const y = c + 4;
	const float* const z = c + 8;
	const float* const w = c + 12;
	const auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
	const auto within = [](float value, float bound) { return value <= bound && value >= -bound; };
	const float ww = dot(w, w);
	if (!(ww > 1.0e-8f)) {
		return false;
	}
	const float lw = math::Sqrt(ww);
	const float lx = math::Sqrt(dot(x, x));
	const float ly = math::Sqrt(dot(y, y));
	const float lz = math::Sqrt(dot(z, z));
	const float along = dot(z, w) / ww;
	if (!(along > 0.5f && along < 2.0f)) {
		return false;
	}
	const float off[3] = {z[0] - along * w[0], z[1] - along * w[1], z[2] - along * w[2]};
	if (!within(math::Sqrt(dot(off, off)), kMenuViewRowSlack * lz)) {
		return false;
	}
	if (!within(dot(y, w), kMenuViewRowSlack * ly * lw) || !within(dot(x, w), kMenuViewRowSlack * lx * lw) ||
	    !within(dot(x, y), kMenuViewRowSlack * lx * ly)) {
		return false;
	}
	const float scale = ly / lw;
	if (!(scale > 0.01f && scale < 100.0f)) {
		return false;
	}
	yScale = scale;
	return true;
}

// The bound's jumps, named in the log. Nadi's Windows log of 2026-10-25 21:17
// has the model's world bound at 97.9 and, for single frames, 158, 281, 291,
// 834 and 878 - the fit standing the figure up to three times smaller then -
// with nothing saying what reached out. The first bound read is named once as
// the baseline, and every frame the radius grows by more than 30 % over the
// frame before (the sword drawn, 91 to 105, stays under it).
inline constexpr float kMenuBoundGrowth = 1.3f;

inline bool MenuModelBoundWorthNaming(float before, float now) {
	if (!MenuModelNumber(now) || !(now > 0.0f) || !MenuModelNumber(before)) {
		return false;
	}
	return !(before > 0.0f) || now > before * kMenuBoundGrowth;
}

// How far a piece's bound reaches from the model's root: its centre's
// distance plus its radius; -1 for a bound that reads as nothing. A radius of
// 0 is nothing too: the empty node "Camera01" under the head keeps a bound of
// radius 0 at the scene's origin, 197.7 from the root, and the model's bound
// of 91.2 does not take it in (paperdoll-size.txt 2026-10-26 07:33).
inline float MenuBoundReach(const NiPoint3& centre, float radius, const NiPoint3& root) {
	if (!MenuModelNumber(radius) || !(radius > 0.0f) || !MenuModelNumber(centre.x) || !MenuModelNumber(centre.y) ||
	    !MenuModelNumber(centre.z)) {
		return -1.0f;
	}
	const float dx = centre.x - root.x;
	const float dy = centre.y - root.y;
	const float dz = centre.z - root.z;
	return math::Sqrt(dx * dx + dy * dy + dz * dz) + radius;
}

// Where the figure lands on the screen, for the tablet's cut (vr/TabletLogic.h;
// Nadi, 2026-11-17: the figure on the tablet beside the page). The menu's view
// stands at the scene's origin looking along +y, z up (the fit above), its
// half-angles' tangents given. Each point is a node of the model, or a small
// bound's centre with its radius (a weapon's: its blade reaches past every
// node); a point at or behind the view counts nothing. The rectangle in
// fractions of the screen, left/top 0, right/bottom 1, grown by `margin` of
// its height on every side and kept on the screen. False with no point seen.
struct FigurePoint {
	NiPoint3 at{0.0f, 0.0f, 0.0f};
	float radius = 0.0f;
};

struct FigureRect {
	float left = 0.0f;
	float top = 0.0f;
	float right = 0.0f;
	float bottom = 0.0f;
};

// The rectangle grown by `margin` of its height on every side and kept on
// the screen; false when nothing of it is left.
inline bool GrowFigureRect(FigureRect& out, float margin) {
	const float grow = margin * (out.bottom - out.top);
	out.left = out.left - grow < 0.0f ? 0.0f : out.left - grow;
	out.top = out.top - grow < 0.0f ? 0.0f : out.top - grow;
	out.right = out.right + grow > 1.0f ? 1.0f : out.right + grow;
	out.bottom = out.bottom + grow > 1.0f ? 1.0f : out.bottom + grow;
	return out.right > out.left && out.bottom > out.top;
}

inline bool FigureScreenRect(const FigurePoint* points, UInt32 count, float tanHalfX, float tanHalfY, float margin,
                             FigureRect& out) {
	if (points == nullptr || !(tanHalfX > 0.0f) || !(tanHalfY > 0.0f)) {
		return false;
	}
	bool any = false;
	for (UInt32 i = 0; i < count; ++i) {
		const FigurePoint& p = points[i];
		if (!(p.at.y > 1.0f) || !MenuModelNumber(p.at.x) || !MenuModelNumber(p.at.z) || !MenuModelNumber(p.radius)) {
			continue;
		}
		const float r = p.radius > 0.0f ? p.radius : 0.0f;
		const float u0 = 0.5f + 0.5f * ((p.at.x - r) / p.at.y) / tanHalfX;
		const float u1 = 0.5f + 0.5f * ((p.at.x + r) / p.at.y) / tanHalfX;
		const float v0 = 0.5f - 0.5f * ((p.at.z + r) / p.at.y) / tanHalfY;
		const float v1 = 0.5f - 0.5f * ((p.at.z - r) / p.at.y) / tanHalfY;
		if (!any) {
			out = FigureRect{u0, v0, u1, v1};
			any = true;
			continue;
		}
		out.left = u0 < out.left ? u0 : out.left;
		out.right = u1 > out.right ? u1 : out.right;
		out.top = v0 < out.top ? v0 : out.top;
		out.bottom = v1 > out.bottom ? v1 : out.bottom;
	}
	if (!any) {
		return false;
	}
	return GrowFigureRect(out, margin);
}

// The figure's rectangle whichever way it is turned (Nadi, 2026-12-04: the
// figure on the inventory tab jumped back and forth as it was turned left or
// right). The menu turns the figure about its root's upright axis, and the
// points' own rectangle (FigureScreenRect) turns with it: a hand held out, a
// backpack, a drawn blade swing in and out of the sides, and the tablet,
// which centres and scales the figure by that rectangle, moved it by up to
// 180 layer pixels (TabletFigureWatch, that session's log). Here the
// rectangle is what the figure fills at any turn: the circle the farthest
// reach from the axis sweeps (each point's distance across plus its radius),
// from the lowest sole to the highest crown. Left and right are the sight
// lines touching that circle; top and bottom the crown and the sole where
// the sweep stands nearest the view, or farthest for a height on the other
// side of the view's axis. It depends only on the reach and the heights,
// which a turn about the axis leaves as they are, so it holds still while
// the figure turns and still holds the figure at every turn. `axis` is the
// root's place in the view's frame. False with no point, no view, an axis
// that is not a number, or a sweep that reaches the view.
inline bool FigureTurnRect(const FigurePoint* points, UInt32 count, const NiPoint3& axis, float tanHalfX,
                           float tanHalfY, float margin, FigureRect& out) {
	if (points == nullptr || !(tanHalfX > 0.0f) || !(tanHalfY > 0.0f) || !MenuModelNumber(axis.x) ||
	    !MenuModelNumber(axis.y)) {
		return false;
	}
	bool any = false;
	float sweep = 0.0f;
	float top = 0.0f;
	float bottom = 0.0f;
	for (UInt32 i = 0; i < count; ++i) {
		const FigurePoint& p = points[i];
		if (!MenuModelNumber(p.at.x) || !MenuModelNumber(p.at.y) || !MenuModelNumber(p.at.z) ||
		    !MenuModelNumber(p.radius)) {
			continue;
		}
		const float r = p.radius > 0.0f ? p.radius : 0.0f;
		const float dx = p.at.x - axis.x;
		const float dy = p.at.y - axis.y;
		const float reach = math::Sqrt(dx * dx + dy * dy) + r;
		sweep = !any || reach > sweep ? reach : sweep;
		top = !any || p.at.z + r > top ? p.at.z + r : top;
		bottom = !any || p.at.z - r < bottom ? p.at.z - r : bottom;
		any = true;
	}
	const float distance = math::Sqrt(axis.x * axis.x + axis.y * axis.y);
	if (!any || !(axis.y - sweep > 1.0f) || !(distance > sweep)) {
		return false;
	}
	// The sight lines touching the circle: the axis's direction turned by the
	// circle's half-angle either way, as x over y.
	const float tanAxis = axis.x / axis.y;
	const float tanHalf = sweep / math::Sqrt(distance * distance - sweep * sweep);
	const float leftBelow = 1.0f + tanAxis * tanHalf;
	const float rightBelow = 1.0f - tanAxis * tanHalf;
	if (!(leftBelow > 0.0f) || !(rightBelow > 0.0f)) {
		return false;  // a sight line at or past a right angle to the view's axis
	}
	const float leftSlope = (tanAxis - tanHalf) / leftBelow;
	const float rightSlope = (tanAxis + tanHalf) / rightBelow;
	const float nearest = axis.y - sweep;
	const float farthest = axis.y + sweep;
	out.left = 0.5f + 0.5f * leftSlope / tanHalfX;
	out.right = 0.5f + 0.5f * rightSlope / tanHalfX;
	out.top = 0.5f - 0.5f * (top / (top > 0.0f ? nearest : farthest)) / tanHalfY;
	out.bottom = 0.5f - 0.5f * (bottom / (bottom < 0.0f ? nearest : farthest)) / tanHalfY;
	return GrowFigureRect(out, margin);
}

}  // namespace obvr::render
