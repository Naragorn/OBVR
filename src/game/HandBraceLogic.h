#pragma once

#include <cmath>

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"
#include "game/ShapeGripLogic.h"

namespace obvr::game {

// A free hand braces on what it comes to: a wall, the floor, a table, a
// door (Nadi, 2026-12-18: "halte animation ... an wänden und anderen stopp
// elementen ingame, sodass die hände sich darauf zubewegen und damit
// animieren", both stages asked for). Oblivion has no such animation; the
// pose is worked out each frame from what the world's rays meet.
//
// Stage 1, the palm: from kBraceReachUnits (8 cm) off a fixed surface the
// hand turns towards it and moves the last few centimetres onto it, more the
// nearer it comes; pulled away it turns back to the controller's pose.
// Turned about the palm's middle, so the hand stays where the player put it.
// The side that goes onto it follows the controller (SideFacing): the palm
// when it faces the surface, the back of the hand when it faces away.
//
// Stage 2, the fingers: the surface as a slab under the hand - with an edge
// where the rays from beyond the palm stop meeting it (a table's, a ledge's)
// - and each finger closed from open until it touches the slab
// (FingerTouchLogic.h's TouchCurl): flat on a wall, round a table's edge.
// Only with the palm on it: the back of a hand keeps the controller's fingers.
//
// Only fixed bodies (walls, the ground, tables, doors), never people or
// loose things; only a hand whose fingers follow the controller (empty), not
// a fist, no bow drawn. Pure, covered by hand_brace_test.

struct BraceSettings {
	bool enabled = true;  // [Hands] BraceOnSurfaces
};

inline constexpr float kBraceReachUnits = 5.6f;   // 8 cm: the hand starts to turn
inline constexpr float kBraceFullUnits = 1.4f;    // 2 cm: fully braced
inline constexpr float kBraceRisePerSecond = 5.0f;
inline constexpr float kBraceFallPerSecond = 4.0f;
// Where the palm's middle (between the wrist and the middle finger's base,
// the line the hands' contact sweeps) rests off the surface: just past the
// contact's margin (HandContactLogic.h, the hand body's radius, 2.5 units),
// so the contact, stepped after the brace, does not hold the braced hand
// back where it met the surface (the first films of 2026-12-18: the hand
// stayed on its side, held by the contact before it turned). The palm's skin
// is about 1.2 units under that line: it rests about 2 cm off.
inline constexpr float kPalmRestUnits = 2.6f;
// The most the palm is moved onto a surface from where the controller has it,
// and out of one the controller pushed it into.
inline constexpr float kBraceSettleMostUnits = 3.0f;
inline constexpr float kBraceLiftMostUnits = 6.0f;
// How deep in the surface the palm may be before the hand lets go of it: as
// far as a hand's contact holds (WeaponLetGoMetres, 0.60 m). Nothing stops the
// player's own hand at a table, and at 8 cm (until 2026-12-19) pressing on
// turned the hand back with its fingers in the ground. Only while the surface
// is still there beside the palm (KeepsSurface).
inline constexpr float kBraceKeepUnits = 42.0f;
// The edge's probes: from the palm's middle along the fingers, on the
// surface, this far out; a probe meets the surface when its ray from above
// hits within kEdgeProbeTolerance of the surface's plane.
inline constexpr int kEdgeProbes = 4;
inline constexpr float kEdgeProbeAt[kEdgeProbes] = {3.0f, 6.0f, 9.0f, 12.0f};
inline constexpr float kEdgeProbeAbove = 3.0f;
inline constexpr float kEdgeProbeBelow = 4.0f;
inline constexpr float kEdgeProbeTolerance = 1.5f;
// The slab the fingers close on: this deep below the surface (a table top's
// thickness guessed: an edge's face below it is not probed), and this far
// in every other way.
inline constexpr float kSlabDepthUnits = 4.0f;
inline constexpr float kSlabFarUnits = 200.0f;

inline float Dot3(const NiPoint3& a, const NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline NiPoint3 Cross3(const NiPoint3& a, const NiPoint3& b) {
	return NiPoint3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline NiPoint3 Unit3(const NiPoint3& v, const NiPoint3& fallback) {
	const float l2 = v.LengthSquared();
	return l2 > 1e-12f ? v * (1.0f / math::Sqrt(l2)) : fallback;
}

// How much the hand wants to brace at `distance` from the surface (its
// palm's middle to the surface, along the surface's normal): 0 past the
// reach, 1 within full, smooth between.
inline float BraceTargetWeight(bool surface, float distanceUnits) {
	if (!surface || !(distanceUnits < kBraceReachUnits)) {
		return 0.0f;
	}
	if (distanceUnits <= kBraceFullUnits) {
		return 1.0f;
	}
	const float t = (kBraceReachUnits - distanceUnits) / (kBraceReachUnits - kBraceFullUnits);
	return t * t * (3.0f - 2.0f * t);
}

// The weight followed towards its target at a limited rate: no snap in, no
// snap out.
inline float StepBraceWeight(float weight, float target, float dtSeconds) {
	const float dt = dtSeconds > 0.0f && dtSeconds < 0.25f ? dtSeconds : 0.0f;
	if (target > weight) {
		const float next = weight + kBraceRisePerSecond * dt;
		return next < target ? next : target;
	}
	const float next = weight - kBraceFallPerSecond * dt;
	return next > target ? next : target;
}

// The rotation turning unit `from` towards unit `to` by `share` of the angle
// between them (Rodrigues), about their common perpendicular. Parallel: none;
// opposite: about any perpendicular.
inline NiMatrix33 TurnTowards(const NiPoint3& from, const NiPoint3& to, float share) {
	const float c = Dot3(from, to);
	NiPoint3 axis = Cross3(from, to);
	float s = math::Sqrt(axis.LengthSquared());
	if (s < 1e-6f) {
		if (c > 0.0f) {
			return NiMatrix33::Identity();
		}
		axis = Unit3(Cross3(from, NiPoint3{1.0f, 0.0f, 0.0f}), Unit3(Cross3(from, NiPoint3{0.0f, 1.0f, 0.0f}),
		                                                               NiPoint3{0.0f, 0.0f, 1.0f}));
		s = 0.0f;
	} else {
		axis = axis * (1.0f / s);
	}
	const float angle = std::atan2(s, c) * share;
	const float sa = std::sin(angle);
	const float ca = std::cos(angle);
	const float t = 1.0f - ca;
	NiMatrix33 m;
	m.data[0][0] = ca + axis.x * axis.x * t;
	m.data[0][1] = axis.x * axis.y * t - axis.z * sa;
	m.data[0][2] = axis.x * axis.z * t + axis.y * sa;
	m.data[1][0] = axis.y * axis.x * t + axis.z * sa;
	m.data[1][1] = ca + axis.y * axis.y * t;
	m.data[1][2] = axis.y * axis.z * t - axis.x * sa;
	m.data[2][0] = axis.z * axis.x * t - axis.y * sa;
	m.data[2][1] = axis.z * axis.y * t + axis.x * sa;
	m.data[2][2] = ca + axis.z * axis.z * t;
	return m;
}

// Which side of the hand goes onto the surface: the one the controller
// already turns nearer to it (Nadi, 2026-12-18: "sie sollte sich adaptiv
// halten je nachdem wie der controller gerade ausgerichtet ist, dann mit
// handfläche oder handrücken"). The palm when it faces the surface at all
// (`palm` and `normal` unit, the normal out of the surface), the back of the
// hand when the palm faces away; a hand held edge-on goes the palm's way.
enum class BraceSide : UInt8 { Palm, Back };

// And only as far as the controller already leans that way (Nadi, the same
// evening: "der controller muss auch leicht in deren richtung zeigen damit es
// passiert. nicht dass dann die ingame hand drastisch anders ausrichtet als
// die controller"): the angle between the side's way and the way into the
// surface, as the controller holds the hand. Within kBraceFullAlign the hand
// braces fully; from there it braces less, to nothing at kBraceMostAlign -
// eased, so a hand turned through the limit does not snap.
inline constexpr float kBraceFullAlign = 0.44f;  // 25 degrees
inline constexpr float kBraceMostAlign = 0.70f;  // 40 degrees

// The angle from the nearer side of the hand (`palm` unit) to the surface's
// normal (unit), 0 to pi/2.
inline float AlignAngle(const NiPoint3& palm, const NiPoint3& normal) {
	float c = Dot3(palm, normal);
	c = c < 0.0f ? -c : c;
	c = c > 1.0f ? 1.0f : c;
	return std::acos(c);
}

inline float AlignShare(float angle) {
	if (!(angle < kBraceMostAlign)) {
		return 0.0f;
	}
	if (angle <= kBraceFullAlign) {
		return 1.0f;
	}
	const float t = (kBraceMostAlign - angle) / (kBraceMostAlign - kBraceFullAlign);
	return t * t * (3.0f - 2.0f * t);
}

inline BraceSide SideFacing(const NiPoint3& palm, const NiPoint3& normal) {
	return -Dot3(palm, normal) >= 0.0f ? BraceSide::Palm : BraceSide::Back;
}

// Whether the surface braced on holds over what the rays met: the palm is in
// it (`height` over it, units; a ray from within meets its far side or the
// next thing), not too deep, it is still there beside the palm (`there`), and
// what was met, if anything, is another surface (`metFacing`, the two
// normals' product; a bent one met afresh is followed).
inline bool KeepsSurface(float height, bool there, bool met, float metFacing) {
	return there && height < kPalmRestUnits && height > -kBraceKeepUnits && (!met || (height < 0.0f && metFacing < 0.8f));
}

// The hand's pose braced by `weight` on the surface (a point of it and its
// unit normal): turned so the side given faces it (the palm, or the back of
// the hand: the palm then faces away), about the palm's middle, then
// moved along the normal to rest on it: onto it by at most kBraceSettleMost,
// out of it by at most kBraceLiftMost.
// `palmLocal` and `palmNormalLocal` in the hand's own frame (the
// controller's).
struct BracePose {
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
};

inline BracePose BracedPose(const NiMatrix33& handRot, const NiPoint3& handPos, const NiPoint3& palmLocal,
                            const NiPoint3& palmNormalLocal, const NiPoint3& surfacePoint,
                            const NiPoint3& surfaceNormal, float weight, BraceSide side = BraceSide::Palm) {
	BracePose out;
	out.rot = handRot;
	out.pos = handPos;
	if (!(weight > 0.0f)) {
		return out;
	}
	const NiPoint3 palm = Unit3(handRot * palmNormalLocal, NiPoint3{0.0f, 0.0f, -1.0f});
	const NiPoint3 palmTo = side == BraceSide::Palm ? surfaceNormal * -1.0f : surfaceNormal;
	out.rot = TurnTowards(palm, palmTo, weight) * handRot;
	const NiPoint3 palmAt = handPos + handRot * palmLocal;
	out.pos = palmAt - out.rot * palmLocal;
	// Onto it from above, out of it from within (a controller pushed on into a floor): the hand rests on
	// the surface, as a hand would - the palm's middle as far off it either side down (the hand's line
	// lies about in its middle).
	const float height = Dot3(palmAt - surfacePoint, surfaceNormal);
	float move = height - kPalmRestUnits;
	move = move > kBraceSettleMostUnits ? kBraceSettleMostUnits : move;
	move = move < -kBraceLiftMostUnits ? -kBraceLiftMostUnits : move;
	out.pos = out.pos - surfaceNormal * (move * weight);
	return out;
}

// The way along the surface the fingers point: the hand's forward laid onto
// the surface's plane; none (false) when it points straight into it.
inline bool FingersAlongSurface(const NiPoint3& forward, const NiPoint3& normal, NiPoint3& out) {
	const NiPoint3 on = forward - normal * Dot3(forward, normal);
	if (on.LengthSquared() < 0.04f) {
		return false;
	}
	out = Unit3(on, NiPoint3{0.0f, 1.0f, 0.0f});
	return true;
}

// The edge from the probes along the fingers: how far out the surface ends
// (between the last probe that met it and the first that did not), or a
// negative number when every probe met it (no edge within reach). The first
// probe off it: the edge is between the palm's middle, which is on it (the
// brace met the surface there), and that probe.
inline float EdgeDistance(const bool (&met)[kEdgeProbes]) {
	if (!met[0]) {
		return 0.5f * kEdgeProbeAt[0];
	}
	for (int i = 1; i < kEdgeProbes; ++i) {
		if (!met[i]) {
			return 0.5f * (kEdgeProbeAt[i - 1] + kEdgeProbeAt[i]);
		}
	}
	return -1.0f;
}

// Whether a probe's ray met the surface itself: a fixed hit within the
// tolerance of its plane.
inline bool ProbeMetSurface(bool hit, bool fixedBody, const NiPoint3& at, const NiPoint3& surfacePoint,
                            const NiPoint3& normal) {
	if (!hit || !fixedBody) {
		return false;
	}
	const float off = Dot3(at - surfacePoint, normal);
	return off < kEdgeProbeTolerance && off > -kEdgeProbeTolerance;
}

// The surface as a slab in the world (a box; HeldShapeInHand's Flat kind,
// world units): its top the surface's plane through `palmOnSurface` (the
// palm's middle dropped onto it), kSlabDepth deep; with an edge `edge` units
// along `along` from there its far face is at the edge, without it reaches
// far every way.
inline HeldShapeInHand SlabInWorld(const NiPoint3& palmOnSurface, const NiPoint3& normal, const NiPoint3& along,
                                   float edge) {
	HeldShapeInHand s;
	s.kind = GripKind::Flat;
	const NiPoint3 side = Unit3(Cross3(normal, along), NiPoint3{1.0f, 0.0f, 0.0f});
	s.axis[0] = along;
	s.axis[1] = side;
	s.axis[2] = normal;
	s.half[0] = kSlabFarUnits;
	s.half[1] = kSlabFarUnits;
	s.half[2] = kSlabDepthUnits * 0.5f;
	NiPoint3 centre = palmOnSurface - normal * (kSlabDepthUnits * 0.5f);
	if (edge > 0.0f) {
		centre = centre + along * (edge - kSlabFarUnits);
	}
	s.centre = centre;
	return s;
}

// The slab from the world into the hand bone's frame (its rotation, origin
// and scale), as FingerTouchLogic.h's TouchCurl wants it: the bone's own
// units.
inline HeldShapeInHand SlabInHandBone(const HeldShapeInHand& world, const NiMatrix33& boneRot, const NiPoint3& bonePos,
                                      float boneScale) {
	const float scale = boneScale > 0.0f ? boneScale : 1.0f;
	HeldShapeInHand s = world;
	const NiPoint3 d = world.centre - bonePos;
	NiPoint3 local{boneRot.data[0][0] * d.x + boneRot.data[1][0] * d.y + boneRot.data[2][0] * d.z,
	               boneRot.data[0][1] * d.x + boneRot.data[1][1] * d.y + boneRot.data[2][1] * d.z,
	               boneRot.data[0][2] * d.x + boneRot.data[1][2] * d.y + boneRot.data[2][2] * d.z};
	s.centre = local * (1.0f / scale);
	for (int k = 0; k < 3; ++k) {
		const NiPoint3& a = world.axis[k];
		s.axis[k] = NiPoint3{boneRot.data[0][0] * a.x + boneRot.data[1][0] * a.y + boneRot.data[2][0] * a.z,
		                     boneRot.data[0][1] * a.x + boneRot.data[1][1] * a.y + boneRot.data[2][1] * a.z,
		                     boneRot.data[0][2] * a.x + boneRot.data[1][2] * a.y + boneRot.data[2][2] * a.z};
		s.half[k] = world.half[k] / scale;
	}
	return s;
}

// The fingers that close to the fist without touching the slab (`touch` below
// 0; thumb first) go with the nearest finger that does touch: round a shelf's
// narrow post the index finger's tip passes just short of it, and it stood
// out straight beside three closed ones (Nadi, 2026-12-19: "fix den
// zeigefinger am regal"). None of the four touches: all stay missed, the
// controller's. The thumb closes across the palm and is left to itself.
inline void MissedGoWithNeighbours(float (&touch)[5]) {
	const float met[5] = {touch[0], touch[1], touch[2], touch[3], touch[4]};
	for (int i = 1; i < 5; ++i) {
		for (int off = 1; met[i] < 0.0f && touch[i] < 0.0f && off < 4; ++off) {
			if (i + off < 5 && met[i + off] >= 0.0f) {
				touch[i] = met[i + off];
			} else if (i - off >= 1 && met[i - off] >= 0.0f) {
				touch[i] = met[i - off];
			}
		}
	}
}

// A finger's curl braced: the controller's, drawn towards the curl that
// touches the slab by the brace's weight; untouched, the controller's.
inline float BracedCurl(float controllerCurl, float touchCurl, bool touched, float weight) {
	if (!touched || !(weight > 0.0f)) {
		return controllerCurl;
	}
	const float w = weight < 1.0f ? weight : 1.0f;
	return controllerCurl + (touchCurl - controllerCurl) * w;
}

}  // namespace obvr::game
