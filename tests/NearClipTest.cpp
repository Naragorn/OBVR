// Checks the tablet's pieces cut at the eye's near plane (render/NearClip.h;
// docs/flicker-inventory.md TAB-5): a piece partly nearer than the near plane
// is drawn where it is in front, in each eye, instead of the eye refusing the
// whole tablet while the other eye still shows it. Frame by frame: the tablet
// brought up to the left eye, turned, its near edge crossing the left eye's
// near plane while the right eye still sees it whole.

#include <cmath>
#include <cstdio>

#include "render/NearClip.h"

using namespace obvr::render;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b) { return std::fabs(a - b) <= 1.0e-3f * (1.0f + std::fabs(b)); }

// The game's camera as the 2026-11-28 log read it: the near plane 4 units,
// the far 283840, the tangents 1.4019 across and 1.0913 up (OBVR.log
// "Camera: frustum #1"). Direct3D's left-handed projection, row vectors.
constexpr float kNearUnits = 4.0f;
constexpr float kFarUnits = 283840.0f;
constexpr float kTanAcross = 1.4019f;
constexpr float kTanUp = 1.0913f;

// A point in the eye's space - right, up, forward in game units - into clip
// space, as render/ControllerProjection.h's ProjectThroughD3D multiplies it.
ClipVertex Clip(float right, float up, float forward, float u, float v) {
	const float zScale = kFarUnits / (kFarUnits - kNearUnits);
	ClipVertex c;
	c.x = right / kTanAcross;
	c.y = up / kTanUp;
	c.z = forward * zScale - kNearUnits * zScale;
	c.w = forward;
	c.u = u;
	c.v = v;
	c.q = 1.0f;
	return c;
}

bool AllInFront(const NearClipResult& r) {
	for (UInt32 i = 0; i < r.count; ++i) {
		if (!InFrontOfNear(r.out[i])) {
			return false;
		}
	}
	return true;
}

void TestWhole() {
	std::printf("A piece wholly in front: as it came\n");
	const ClipVertex quad[4] = {Clip(-10, 10, 30, 0, 0), Clip(10, 10, 30, 1, 0), Clip(-10, -10, 30, 0, 1),
	                            Clip(10, -10, 30, 1, 1)};
	const NearClipResult r = ClipQuadNear(quad);
	Check(r.verdict == PieceInEye::Whole && r.count == 4, "whole, four corners");
	bool same = true;
	for (UInt32 i = 0; i < 4; ++i) {
		same = same && r.out[i].x == quad[i].x && r.out[i].y == quad[i].y && r.out[i].z == quad[i].z &&
		       r.out[i].w == quad[i].w && r.out[i].u == quad[i].u && r.out[i].v == quad[i].v;
	}
	Check(same, "bit for bit the corners it came with, in the strip's order (drawn exactly as before)");
	const ClipVertex onPlane[4] = {Clip(-10, 10, kNearUnits, 0, 0), Clip(10, 10, 30, 1, 0),
	                               Clip(-10, -10, 30, 0, 1), Clip(10, -10, 30, 1, 1)};
	Check(ClipQuadNear(onPlane).verdict == PieceInEye::Whole, "a corner exactly on the near plane: still whole");
}

void TestOneCornerNear() {
	std::printf("One corner nearer than the near plane: cut, five corners\n");
	// The top left 2 units out (behind the near plane), the rest 20 out.
	const ClipVertex quad[4] = {Clip(-10, 10, 2, 0, 0), Clip(10, 10, 20, 1, 0), Clip(-10, -10, 20, 0, 1),
	                            Clip(10, -10, 20, 1, 1)};
	const NearClipResult r = ClipQuadNear(quad);
	Check(r.verdict == PieceInEye::Cut, "cut, not refused");
	Check(r.count == 5, "five corners: the two edges from the near corner cut where they cross");
	Check(AllInFront(r), "every corner drawn is in front of the near plane");
	// On the top edge (0 -> 1) the plane is crossed at (4 - 2) / (20 - 2) = 1/9.
	bool foundTop = false;
	bool foundLeft = false;
	for (UInt32 i = 0; i < r.count; ++i) {
		const ClipVertex& c = r.out[i];
		if (Near(c.w, 4.0f) && Near(c.y * kTanUp, 10.0f)) {
			foundTop = Near(c.x * kTanAcross, -10.0f + 20.0f / 9.0f) && Near(c.u, 1.0f / 9.0f) && Near(c.v, 0.0f);
		}
		if (Near(c.w, 4.0f) && Near(c.x * kTanAcross, -10.0f)) {
			foundLeft = Near(c.y * kTanUp, 10.0f - 20.0f / 9.0f) && Near(c.u, 0.0f) && Near(c.v, 1.0f / 9.0f);
		}
	}
	Check(foundTop, "the top edge cut at 1/9: its place, u 1/9 and v 0 taken at the same share");
	Check(foundLeft, "the left edge cut at 1/9: its place, u 0 and v 1/9");
}

void TestMoreCornersNear() {
	std::printf("Two, three and four corners near\n");
	const ClipVertex two[4] = {Clip(-10, 10, 2, 0, 0), Clip(10, 10, 2, 1, 0), Clip(-10, -10, 20, 0, 1),
	                           Clip(10, -10, 20, 1, 1)};
	const NearClipResult r2 = ClipQuadNear(two);
	Check(r2.verdict == PieceInEye::Cut && r2.count == 4 && AllInFront(r2), "the top edge near: cut to four corners");
	const ClipVertex three[4] = {Clip(-10, 10, 2, 0, 0), Clip(10, 10, 2, 1, 0), Clip(-10, -10, 2, 0, 1),
	                             Clip(10, -10, 20, 1, 1)};
	const NearClipResult r3 = ClipQuadNear(three);
	Check(r3.verdict == PieceInEye::Cut && r3.count == 3 && AllInFront(r3), "three near: a triangle at the far corner");
	const ClipVertex four[4] = {Clip(-10, 10, 2, 0, 0), Clip(10, 10, 2, 1, 0), Clip(-10, -10, -3, 0, 1),
	                            Clip(10, -10, 1, 1, 1)};
	const NearClipResult r4 = ClipQuadNear(four);
	Check(r4.verdict == PieceInEye::Behind && r4.count == 0, "all near or behind: nothing to draw in this eye");
}

// The tablet 34 cm wide (about 24 units at 70 units a metre) in the left
// hand, turned so its right edge comes towards the face, brought up frame by
// frame until that edge passes the near plane. The eyes 2.21 units either side
// of the head's middle (the log's half IPD), looking ahead in parallel or
// turned outwards by `cantDegrees` each (canted displays; the angle here only
// illustrates, it is no headset's). In each frame each eye has to draw what of
// the tablet is in front of its own near plane: its far edge stays 30 units
// out, so that is always something. The old rule dropped the whole tablet
// from an eye with one corner near - from both eyes at once when they look in
// parallel (the depth of a point is the same for both), from one of them when
// they are turned.
UInt32 FramesWithoutTheTablet(float cantDegrees, UInt32& framesCut, UInt32& framesNotInFront) {
	const float halfIpd = 2.21f;
	const float cant = cantDegrees * 3.14159265f / 180.0f;
	UInt32 missing = 0;
	for (int frame = 0; frame < 40; ++frame) {
		const float nearEdge = 20.0f - static_cast<float>(frame) * 0.5f;
		const float xs[4] = {-16.0f, -1.0f, -16.0f, -1.0f};
		const float ys[4] = {8.0f, 8.0f, -8.0f, -8.0f};
		const float zs[4] = {30.0f, nearEdge, 30.0f, nearEdge};
		bool drawn[2] = {};
		for (int eye = 0; eye < 2; ++eye) {
			const float eyeX = eye == 0 ? -halfIpd : halfIpd;
			// The left eye turned left (its forward towards -x), the right turned right.
			const float turn = eye == 0 ? -cant : cant;
			ClipVertex quad[4];
			for (int i = 0; i < 4; ++i) {
				const float dx = xs[i] - eyeX;
				const float right = dx * std::cos(turn) - zs[i] * std::sin(turn);
				const float forward = dx * std::sin(turn) + zs[i] * std::cos(turn);
				quad[i] = Clip(right, ys[i], forward, static_cast<float>(i & 1), static_cast<float>(i >> 1));
			}
			const NearClipResult r = ClipQuadNear(quad);
			drawn[eye] = r.verdict != PieceInEye::Behind && r.count >= 3;
			framesCut += r.verdict == PieceInEye::Cut ? 1u : 0u;
			framesNotInFront += AllInFront(r) ? 0u : 1u;
		}
		if (!drawn[0] || !drawn[1]) {
			++missing;
			std::printf("    cant %.0f, frame %d: left %s, right %s (the near edge %.1f units out)\n",
			            static_cast<double>(cantDegrees), frame, drawn[0] ? "drawn" : "NOT drawn",
			            drawn[1] ? "drawn" : "NOT drawn", static_cast<double>(nearEdge));
		}
	}
	return missing;
}

void TestEyesFrameByFrame() {
	std::printf("Frame by frame, the tablet brought up to the face\n");
	UInt32 cut = 0;
	UInt32 notInFront = 0;
	Check(FramesWithoutTheTablet(0.0f, cut, notInFront) == 0,
	      "eyes in parallel: no frame with the tablet gone from an eye that sees part of it");
	Check(FramesWithoutTheTablet(10.0f, cut, notInFront) == 0,
	      "eyes turned outwards: no frame with the tablet in one eye only");
	Check(cut > 0, "the frames past the near plane were cut, not dropped");
	Check(notInFront == 0, "no corner drawn nearer than the near plane");
}

}  // namespace

int main() {
	TestWhole();
	TestOneCornerNear();
	TestMoreCornersNear();
	TestEyesFrameByFrame();
	if (g_failures > 0) {
		std::printf("near_clip_test: %d failure(s)\n", g_failures);
		return 1;
	}
	std::printf("near_clip_test: all passed\n");
	return 0;
}
