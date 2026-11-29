#pragma once

// The head in the mirror turned with the headset (docs/mirror-spec.md 17;
// Nadi, 2026-11-28: "wenn ich meinen kopf bewege mit dem headset tut der char
// im spiegel das nicht").
//
// Why it did not turn [R]: the body IK holds the trunk - NonAccum up to Bip01
// Head - at the standing idle's pose, writing each bone's local every frame
// (game/BodyIk.cpp StepTrunk), and turns the body's root with the head's yaw
// only, a free turn and a follow behind it (StepBodyTorso); the engine's own
// head tracking is stopped for the player while the body is shown
// (game/PlayerHeadTrack.h). Nothing turned Bip01 Head by the headset: in the
// eyes' renders it is collapsed and nobody saw it; the mirror shows it.
//
// What it is turned to (since 2026-11-29, docs/mirror-spec.md 18): the
// headset's turn away from the held head's own FACE, laid on the held head,
// about the head bone's own place - world = headset x face^T x held, the face
// the frame of the face mesh as the held head carries it (game/
// MirrorHeadFaceLogic.h FaceFrameIn). The face then looks exactly along the
// headset's forward, its up the headset's up, whatever the idle's head did.
// Before, the turn was taken from the body's level facing (world = headset x
// facing^T x held): the face looked off the headset by however far the idle's
// held head looked off the body's facing (Nadi, 2026-11-28: the head in the
// mirror looked at the hand holding the tablet, not at the mirror). The turn
// from the body's facing is still worked out, for the log: how far the
// headset is turned from the body, and how far the held face looked off it.
//
// Only Bip01 Head, not the neck as well: the body's placement stands the head
// bone under the headset with the eyes at the bone plus the headset's turn
// times (eyeForward, eyeUp) - the bone the neck's pivot
// (game/BodyPlacement.h). Turning the bone about its own place so the face is
// the headset's frame puts the face's own eyes (the face model's (0, 8.14,
// 6.02), EyeLeft/RightHuman.nif) at the bone plus the headset's turn times
// that: on the cameras' line of sight, 2.54 units in front of the placement's
// (0, 5.6, 6.0) (mirror_head_turn_test); a turn split onto the neck would move
// the bone off the place the body was stood from.
//
// The held pose is read right before the lean (game/PlayerBody.cpp): the
// lean turns the trunk at Bip01 Spine towards the head, which carries the
// head with it - a tilt the headset's own turn already holds, so it is left
// out. The turn is written only for the mirror's renders, around them with the
// head's showing (game/MirrorHead.cpp), so the eyes' renders and the body's
// placement are untouched.
//
// Pure, but for HeadingOf and RotationFromHeading (core/Rotation.cpp); covered
// by mirror_head_turn_test.

#include <cstdint>

#include "core/MathFns.h"
#include "core/Rotation.h"
#include "game/MirrorHeadFaceLogic.h"
#include "game/NiMath.h"

namespace obvr::game {

// Why the head is not turned, in the order asked.
enum class MirrorHeadTurnRefusal : std::uint8_t {
	None,       // turned
	NoRest,     // the body's pose was not read this frame
	NoHeadset,  // no headset rotation with it
	NotFinite,  // a rotation of no number
	NoFace,     // the face skin's turn not read for this head (game/MirrorHeadFaceLogic.h)
	NoFacing,   // the root has no heading (its right axis upright)
	BodyMoved,  // at the pass, another skeleton or its root turned since the pose was read
	Mirrored,   // the head's parent turned over (the left-handed mirror, game/BonePin.h)
	Count
};

inline const char* MirrorHeadTurnRefusalName(MirrorHeadTurnRefusal r) {
	switch (r) {
	case MirrorHeadTurnRefusal::None: return "turned";
	case MirrorHeadTurnRefusal::NoRest: return "no pose read";
	case MirrorHeadTurnRefusal::NoHeadset: return "no headset";
	case MirrorHeadTurnRefusal::NotFinite: return "no number";
	case MirrorHeadTurnRefusal::NoFace: return "no face read";
	case MirrorHeadTurnRefusal::NoFacing: return "no facing";
	case MirrorHeadTurnRefusal::BodyMoved: return "body turned since";
	case MirrorHeadTurnRefusal::Mirrored: return "mirrored";
	case MirrorHeadTurnRefusal::Count: break;
	}
	return "?";
}

// What the body gives, read right before the lean: the skeleton's root (Bip01)
// and its world turn, Bip01 Head's world turn, and the headset's world turn the
// body was stood under (the cyclopean camera's, game::BodyFrame::headRot).
struct MirrorHeadRest {
	bool noted = false;
	const void* root = nullptr;
	NiMatrix33 rootRot = NiMatrix33::Identity();
	NiMatrix33 headRot = NiMatrix33::Identity();
	bool headsetValid = false;
	NiMatrix33 headset = NiMatrix33::Identity();
};

// The plan: the head's world turn in the mirror; the headset's turn from the
// body's level facing - its angle, and as left, up and towards the right ear,
// in degrees (the trace and the cost line); and the held head's face from the
// body's facing, left, up and towards the right ear - how far the face in the
// mirror looked off the headset under the plan of section 17.
struct MirrorHeadTurn {
	MirrorHeadTurnRefusal refusal = MirrorHeadTurnRefusal::NoRest;
	NiMatrix33 world = NiMatrix33::Identity();
	float degrees = 0.0f;
	float yawDegrees = 0.0f;
	float pitchDegrees = 0.0f;
	float rollDegrees = 0.0f;
	float heldFaceYawDegrees = 0.0f;
	float heldFacePitchDegrees = 0.0f;
	float heldFaceRollDegrees = 0.0f;
};

namespace head_turn_detail {
inline bool Finite(float v) { return v == v && v - v == 0.0f; }
inline bool Finite(const NiMatrix33& m) {
	for (const auto& row : m.data) {
		for (float v : row) {
			if (!Finite(v)) {
				return false;
			}
		}
	}
	return true;
}
inline NiMatrix33 Transposed(const NiMatrix33& m) {
	NiMatrix33 t{};
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			t.data[r][c] = m.data[c][r];
		}
	}
	return t;
}
inline bool Same(const NiMatrix33& a, const NiMatrix33& b) {
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			if (!(a.data[r][c] == b.data[r][c])) {
				return false;
			}
		}
	}
	return true;
}
}  // namespace head_turn_detail

// A frame (x right, y forward, z up) as seen from the body's level facing:
// left, up and towards the right ear, in degrees.
inline void AnglesFromFacing(const NiMatrix33& facing, const NiMatrix33& frame, float& yaw, float& pitch, float& roll) {
	const NiMatrix33 b = head_turn_detail::Transposed(facing) * frame;
	const float fx = b.data[0][1];
	const float fy = b.data[1][1];
	const float fz = b.data[2][1];
	yaw = math::Atan2(-fx, fy) * math::kRadiansToDegrees;
	pitch = math::Atan2(fz, math::Sqrt(fx * fx + fy * fy)) * math::kRadiansToDegrees;
	roll = math::Atan2(-b.data[2][0], b.data[2][2]) * math::kRadiansToDegrees;
}

// The angle of a rotation, in degrees.
inline float TurnDegreesOf(const NiMatrix33& turn) {
	const float vx = turn.data[2][1] - turn.data[1][2];
	const float vy = turn.data[0][2] - turn.data[2][0];
	const float vz = turn.data[1][0] - turn.data[0][1];
	const float trace = turn.data[0][0] + turn.data[1][1] + turn.data[2][2];
	return math::Atan2(math::Sqrt(vx * vx + vy * vy + vz * vz), trace - 1.0f) * math::kRadiansToDegrees;
}

inline MirrorHeadTurn PlanMirrorHeadTurn(const MirrorHeadRest& rest, const MirrorHeadFace& face) {
	using head_turn_detail::Finite;
	using head_turn_detail::Transposed;
	MirrorHeadTurn t;
	if (!rest.noted) {
		t.refusal = MirrorHeadTurnRefusal::NoRest;
		return t;
	}
	if (!rest.headsetValid) {
		t.refusal = MirrorHeadTurnRefusal::NoHeadset;
		return t;
	}
	if (!Finite(rest.headset) || !Finite(rest.headRot) || !Finite(rest.rootRot)) {
		t.refusal = MirrorHeadTurnRefusal::NotFinite;
		return t;
	}
	NiMatrix33 heldFace = NiMatrix33::Identity();
	if (!face.valid || !UsableFaceRotation(face.skinToBone) || !FaceFrameIn(rest.headRot, face.skinToBone, heldFace)) {
		t.refusal = MirrorHeadTurnRefusal::NoFace;
		return t;
	}
	Heading heading{};
	if (!HeadingOf(rest.rootRot, heading)) {
		t.refusal = MirrorHeadTurnRefusal::NoFacing;
		return t;
	}
	const NiMatrix33 facing = RotationFromHeading(heading);
	// The headset's turn from the held head's face, in the world, laid on the
	// held head: the face becomes the headset's frame.
	t.world = rest.headset * Transposed(heldFace) * rest.headRot;
	if (!Finite(t.world)) {
		t.refusal = MirrorHeadTurnRefusal::NotFinite;
		return t;
	}
	// For the log, in the body's own frame (x right, y forward, z up): the
	// headset from the facing, and the held face from it.
	AnglesFromFacing(facing, rest.headset, t.yawDegrees, t.pitchDegrees, t.rollDegrees);
	AnglesFromFacing(facing, heldFace, t.heldFaceYawDegrees, t.heldFacePitchDegrees, t.heldFaceRollDegrees);
	t.degrees = TurnDegreesOf(rest.headset * Transposed(facing));
	t.refusal = MirrorHeadTurnRefusal::None;
	return t;
}

// At the mirror's pass: the head's local turn under its parent as the parent
// stands then (the lean, the arms' work done), so the head's world turn is the
// plan's - the true inverse of the parent, as every world target in OBVR is
// laid (game/NiMath.h InverseMatrix: a race's height is in the matrices). A
// refusal when the plan was refused, the skeleton is not the one read or its
// root turned since, the parent is no number, or turned over.
inline MirrorHeadTurnRefusal MirrorHeadLocalFor(const MirrorHeadTurn& turn, const MirrorHeadRest& rest,
                                                const void* rootNow, const NiMatrix33& rootRotNow,
                                                const NiMatrix33& parentWorldRot, NiMatrix33& local) {
	using head_turn_detail::Finite;
	if (turn.refusal != MirrorHeadTurnRefusal::None) {
		return turn.refusal;
	}
	if (rootNow != rest.root || !head_turn_detail::Same(rootRotNow, rest.rootRot)) {
		return MirrorHeadTurnRefusal::BodyMoved;
	}
	if (!Finite(parentWorldRot)) {
		return MirrorHeadTurnRefusal::NotFinite;
	}
	if (!(Determinant(parentWorldRot) > 0.0f)) {
		return MirrorHeadTurnRefusal::Mirrored;
	}
	const NiMatrix33 l = InverseMatrix(parentWorldRot) * turn.world;
	if (!Finite(l)) {
		return MirrorHeadTurnRefusal::NotFinite;
	}
	local = l;
	return MirrorHeadTurnRefusal::None;
}

// The cost line's head turn: the passes that asked, those turned, the turn's
// mean and most, and the last refusal.
struct MirrorHeadTurnCost {
	std::uint32_t asked = 0;
	std::uint32_t turned = 0;
	double sumDegrees = 0.0;
	float mostDegrees = 0.0f;
	MirrorHeadTurnRefusal lastRefusal = MirrorHeadTurnRefusal::None;
};

inline void NoteMirrorHeadTurn(MirrorHeadTurnCost& c, MirrorHeadTurnRefusal refusal, float degrees) {
	++c.asked;
	if (refusal != MirrorHeadTurnRefusal::None) {
		c.lastRefusal = refusal;
		return;
	}
	++c.turned;
	c.sumDegrees += degrees;
	c.mostDegrees = degrees > c.mostDegrees ? degrees : c.mostDegrees;
}

inline double MeanMirrorHeadTurn(const MirrorHeadTurnCost& c) {
	return c.turned > 0 ? c.sumDegrees / static_cast<double>(c.turned) : 0.0;
}

}  // namespace obvr::game
