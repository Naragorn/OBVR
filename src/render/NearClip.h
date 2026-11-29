#pragma once

#include "core/Types.h"

namespace obvr::render {

// A piece of the tablet cut at the eye's near plane (docs/flicker-inventory.md
// TAB-5). The tablet's pieces go into the eyes as pre-transformed vertices
// (render/TabletQuad.cpp), which the device does not clip: a piece with a
// corner nearer than the near plane - the tablet held close and turned, one
// edge beside or behind the eye - could not be projected, and the whole eye
// went without the tablet while the other eye still had it (seen 2026-11-28,
// OBVR.log: "Tablet: not drawn into the left eye (no viewport, or a corner
// behind the eye)", then the overlay standing in four times in eight opens).
// The game's own geometry is clipped there by the device; this does the same
// on the CPU, so each eye shows the part of the piece in front of its near
// plane and nothing is refused. Pure; covered by near_clip_test.

// A corner in Direct3D's clip space (x, y, z, w before the divide; the near
// plane is z = 0, in front z >= 0) with what the piece carries per corner:
// the texture's u and v, and q for the mirror's laid glass (1 elsewhere).
// All of them are linear in the piece's plane, so a point on an edge takes
// them at the same share as its position.
struct ClipVertex {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 0.0f;
	float u = 0.0f;
	float v = 0.0f;
	float q = 1.0f;
};

// A quad cut by one plane keeps at most five corners.
inline constexpr UInt32 kNearClipMaxVertices = 5;

// A corner counts as in front with the same hair of slack the projection
// allows (render/ControllerProjection.h ProjectThroughD3D: z / w >= -1e-4),
// so a piece the eye drew before is drawn exactly as before.
inline constexpr float kNearClipSlack = 1.0e-4f;

enum class PieceInEye : UInt8 {
	Whole,   // every corner in front: the four as they came, in the strip's order
	Cut,     // part in front: `count` corners (3 to 5) in order around, for a fan
	Behind,  // nothing in front: nothing to draw in this eye, and nothing wrong
};

struct NearClipResult {
	PieceInEye verdict = PieceInEye::Behind;
	UInt32 count = 0;
	ClipVertex out[kNearClipMaxVertices];
};

inline bool InFrontOfNear(const ClipVertex& c) { return c.w > 0.0f && c.z >= -kNearClipSlack * c.w; }

// `quad` in the strip's order the pieces are drawn in: 0 top left, 1 top
// right, 2 bottom left, 3 bottom right (vr/MirrorGlassLogic.h reads them so).
inline NearClipResult ClipQuadNear(const ClipVertex (&quad)[4]) {
	NearClipResult r;
	bool all = true;
	for (const ClipVertex& c : quad) {
		all = all && InFrontOfNear(c);
	}
	if (all) {
		r.verdict = PieceInEye::Whole;
		r.count = 4;
		for (UInt32 i = 0; i < 4; ++i) {
			r.out[i] = quad[i];
		}
		return r;
	}
	// Around the quad (0, 1, 3, 2), each edge kept where it is in front and
	// cut where it crosses z = 0 (Sutherland-Hodgman against the one plane).
	// Clip space is linear in the eye's space, so the share along an edge is
	// the same for its place and for u, v and q.
	const UInt32 around[4] = {0, 1, 3, 2};
	for (UInt32 i = 0; i < 4; ++i) {
		const ClipVertex& from = quad[around[(i + 3) % 4]];
		const ClipVertex& to = quad[around[i]];
		const bool fromIn = from.z >= 0.0f;
		const bool toIn = to.z >= 0.0f;
		if (fromIn != toIn && r.count < kNearClipMaxVertices) {
			const float t = from.z / (from.z - to.z);
			ClipVertex& c = r.out[r.count++];
			c.x = from.x + (to.x - from.x) * t;
			c.y = from.y + (to.y - from.y) * t;
			c.z = 0.0f;
			c.w = from.w + (to.w - from.w) * t;
			c.u = from.u + (to.u - from.u) * t;
			c.v = from.v + (to.v - from.v) * t;
			c.q = from.q + (to.q - from.q) * t;
		}
		if (toIn && r.count < kNearClipMaxVertices) {
			r.out[r.count++] = to;
		}
	}
	r.verdict = r.count >= 3 ? PieceInEye::Cut : PieceInEye::Behind;
	if (r.verdict == PieceInEye::Behind) {
		r.count = 0;
	}
	return r;
}

}  // namespace obvr::render
