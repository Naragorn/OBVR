#pragma once

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/HandBodyLogic.h"
#include "game/NiMath.h"

namespace obvr::game {

// The fingers as Havok bodies of their own (Nadi, 2026-12-18, after Blade &
// Sorcery's hand was read: "passt. go", and "kein obvr schalter sondern immer
// an": no switch of their own, they come with [Hands] BodyCollision).
//
// How B&S does it (ThunderRoad.dll, read 2026-12-18): the player's hand is one
// rigid body with a box for the palm and a capsule on each of the three links
// of every finger (RagdollHand.SetupFinger, default 1 cm round); each frame the
// hand poser sets the finger capsules to the posed finger (RagdollHandPoser)
// and the drawn finger bones hang on them, so the finger seen is the finger
// that collides. Only the player's hands have them (SetFingerColliders).
//
// Here: Oblivion's Havok shapes are fixed once made and the compound shape has
// not been read, so each link is a keyframed capsule of its own (the same
// constructor, filter and drive as the hands' bodies, game/HandBodies.h),
// driven every frame to where its drawn link is. The hand's own capsule ends
// at the knuckles (PalmOfHandSpan): the fingers beyond are theirs, so a fist
// no longer pushes a finger's length in front of its knuckles.
//
// The joints are read right after the fingers are posed (BeforeFirstScenePass,
// game::StepHandFingers has updated their bones), in the frame of the
// controller the hand was pinned to; the next frame's step puts them onto that
// frame's controller. Pure, covered by finger_body_test.

inline constexpr int kFingerJoints = 15;  // five fingers, three links each (game/HandGrip.h's table)
inline constexpr int kFingerLinksPerFinger = 3;
// About 1 cm round, B&S's default finger capsule (0.7 units at 70 a metre).
inline constexpr float kFingerBodyRadiusUnits = 0.7f;
// A link shorter or longer than these is no finger link (a bone read before
// the hand was placed, or another skeleton's).
inline constexpr float kFingerLinkShortestUnits = 0.3f;
inline constexpr float kFingerLinkLongestUnits = 8.0f;
// The last link as a share of the one before (vr::kIndexTipPastLastJoint): the
// skeleton has no bone at the fingertip.
inline constexpr float kFingerTipPastLastJoint = 0.8f;
// A built link whose drawn length differs by more than this (for
// kSpanRebuildFrames frames in a row) is made anew.
inline constexpr float kFingerRebuildUnits = 0.5f;
// Joints read this many steps ago or fewer still place the fingers; older,
// the fingers leave the world (the hands are not pinned: no fingers drawn).
inline constexpr UInt32 kFingerJointsFreshSteps = 2;

// Each link's joint (the bone's origin), in the frame of the controller the
// hand is pinned to, game units; by the table index (finger * 3 + depth, the
// thumb finger 0).
struct FingerJoints {
	bool valid[kFingerJoints] = {};
	NiPoint3 at[kFingerJoints];
	bool wristValid = false;  // the hand bone's origin, the wrist
	NiPoint3 wrist;
	bool palmValid = false;  // the way the palm faces (unit; game::PalmNormalWorld)
	NiPoint3 palmNormal;
};

// The way the palm faces, from the drawn skeleton: across the knuckles (the
// index finger's base to the little finger's) and along the hand (the wrist
// to the middle finger's base) span the palm's plane; its normal, on the side
// `curlHint` is on (the way the fingers close, game::PalmNormalWorld). The
// curl's way alone leans: the fingers' first links turn and spread as they
// close (read 2026-12-18: 45 degrees off the palm's plane on this skeleton,
// a brace turned the hand on its side).
inline bool PalmNormalFromJoints(const FingerJoints& joints, NiPoint3& out) {
	if (!joints.wristValid || !joints.palmValid || !joints.valid[3] || !joints.valid[6] || !joints.valid[12]) {
		return false;
	}
	const NiPoint3 across = joints.at[3] - joints.at[12];
	const NiPoint3 along = joints.at[6] - joints.wrist;
	NiPoint3 n{across.y * along.z - across.z * along.y, across.z * along.x - across.x * along.z,
	           across.x * along.y - across.y * along.x};
	const float l2 = n.LengthSquared();
	if (!(l2 > 1e-6f)) {
		return false;
	}
	n = n * (1.0f / math::Sqrt(l2));
	const NiPoint3& hint = joints.palmNormal;
	out = n.x * hint.x + n.y * hint.y + n.z * hint.z < 0.0f ? n * -1.0f : n;
	return true;
}

// The palm's middle: halfway from the wrist to the middle finger's base (the
// middle palm capsule's line). False when either was not read.
inline bool PalmMiddle(const FingerJoints& joints, NiPoint3& out) {
	if (!joints.wristValid || !joints.valid[6]) {
		return false;
	}
	out = (joints.wrist + joints.at[6]) * 0.5f;
	return true;
}

// The palm as B&S's flat box is approached with three thin capsules from the
// wrist to the index, the middle and the little finger's bases, on the hand
// where it is drawn; the hand's own body (on the controller, PalmOfHandSpan,
// as thin) stands only while the finger joints are not read. A hand's back is
// about 3 cm thick and its knuckles 8 cm across; one round capsule of 2.5
// units (7 cm across) stood out a few centimetres over and under the drawn
// hand (the film of 2026-12-18 with [Debug] ShowHandBodies).
inline constexpr float kPalmBodyRadiusUnits = 1.2f;
inline constexpr int kPalmEdges = 3;
// The index, the middle and the little finger's first joints.
inline constexpr int kPalmEdgeBase[kPalmEdges] = {3, 6, 12};

// A palm edge from the wrist to a finger's base; invalid when either is
// missing, it is no palm's length (2 to 20 units), or an end lies far from
// the grip.
inline BodySpan PalmEdgeSpan(const FingerJoints& joints, int edge) {
	BodySpan s;
	if (edge < 0 || edge >= kPalmEdges || !joints.wristValid || !joints.valid[kPalmEdgeBase[edge]]) {
		return s;
	}
	const NiPoint3 end = joints.at[kPalmEdgeBase[edge]];
	const float lengthSq = (end - joints.wrist).LengthSquared();
	if (!(lengthSq >= 2.0f * 2.0f && lengthSq <= 20.0f * 20.0f) || !NearGrip(joints.wrist) || !NearGrip(end)) {
		return s;
	}
	s.valid = true;
	s.a = joints.wrist;
	s.b = end;
	return s;
}

// A link from its joint to the next joint of its finger; the last link past
// its joint by kFingerTipPastLastJoint of the link before. Invalid when a
// joint it needs is missing, it is no finger's length, or an end lies further
// than kSpanMaxFromGripUnits from the grip.
inline BodySpan FingerLinkSpan(const FingerJoints& joints, int link) {
	BodySpan s;
	if (link < 0 || link >= kFingerJoints || !joints.valid[link]) {
		return s;
	}
	NiPoint3 end;
	if (link % kFingerLinksPerFinger < kFingerLinksPerFinger - 1) {
		if (!joints.valid[link + 1]) {
			return s;
		}
		end = joints.at[link + 1];
	} else {
		if (!joints.valid[link - 1]) {
			return s;
		}
		end = joints.at[link] + (joints.at[link] - joints.at[link - 1]) * kFingerTipPastLastJoint;
	}
	const float lengthSq = (end - joints.at[link]).LengthSquared();
	if (!(lengthSq >= kFingerLinkShortestUnits * kFingerLinkShortestUnits &&
	      lengthSq <= kFingerLinkLongestUnits * kFingerLinkLongestUnits) ||
	    !NearGrip(joints.at[link]) || !NearGrip(end)) {
		return s;
	}
	s.valid = true;
	s.a = joints.at[link];
	s.b = end;
	return s;
}

inline float SpanLength(const BodySpan& span) { return math::Sqrt((span.b - span.a).LengthSquared()); }

// A rotation whose y axis is `dir` (a unit vector): a capsule along its own y
// laid along the link. The roll about the link is free for a capsule; it is
// taken from the controller's x (the hand's side, across which the fingers
// curl), or its z when the link runs along x (a thumb pointing sideways), so
// it does not flip from frame to frame.
inline NiMatrix33 AlongY(const NiPoint3& dir) {
	NiPoint3 ref{1.0f, 0.0f, 0.0f};
	if (dir.x > 0.9f || dir.x < -0.9f) {
		ref = NiPoint3{0.0f, 0.0f, 1.0f};
	}
	const float along = ref.x * dir.x + ref.y * dir.y + ref.z * dir.z;
	NiPoint3 x = ref - dir * along;
	const float xLength = math::Sqrt(x.LengthSquared());
	x = x * (1.0f / xLength);
	// z = x cross y: a right-handed frame.
	const NiPoint3 z{x.y * dir.z - x.z * dir.y, x.z * dir.x - x.x * dir.z, x.x * dir.y - x.y * dir.x};
	NiMatrix33 m;
	m.data[0][0] = x.x;
	m.data[1][0] = x.y;
	m.data[2][0] = x.z;
	m.data[0][1] = dir.x;
	m.data[1][1] = dir.y;
	m.data[2][1] = dir.z;
	m.data[0][2] = z.x;
	m.data[1][2] = z.y;
	m.data[2][2] = z.z;
	return m;
}

// Where a link's body stands in the world: its joint, turned along the link,
// on the controller's frame of this step. The span must be valid.
struct FingerBodyPose {
	NiMatrix33 rot;
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
};

inline FingerBodyPose FingerLinkPose(const NiMatrix33& controllerRot, const NiPoint3& controllerPos,
                                     const BodySpan& span) {
	const NiPoint3 d = span.b - span.a;
	const float length = math::Sqrt(d.LengthSquared());
	FingerBodyPose pose;
	pose.rot = controllerRot * AlongY(d * (1.0f / length));
	pose.pos = controllerPos + controllerRot * span.a;
	return pose;
}

// The link's capsule: from its joint along its own y, in Havok units.
inline CapsuleSpec FingerCapsule(float lengthUnits, float radiusUnits = kFingerBodyRadiusUnits) {
	CapsuleSpec c;
	c.a = NiPoint3{0.0f, 0.0f, 0.0f};
	c.b = NiPoint3{0.0f, lengthUnits * kHavokPerUnit, 0.0f};
	c.radius = radiusUnits * kHavokPerUnit;
	return c;
}

inline bool FingerLengthMoved(float builtUnits, float nowUnits) {
	const float d = nowUnits - builtUnits;
	return d > kFingerRebuildUnits || d < -kFingerRebuildUnits;
}

// The hand's own body with the fingers as bodies: the drawn span from the
// wrist to the fingertips (HandSpanFromBones) cut at the knuckles - its far
// end is as far past the middle finger's base as the base is from the wrist,
// so the base is halfway.
inline BodySpan PalmOfHandSpan(const BodySpan& hand) {
	BodySpan s = hand;
	if (s.valid) {
		s.b = (hand.a + hand.b) * 0.5f;
	}
	return s;
}

// How fresh the joints are: 0 the step after they were read.
inline bool FingerJointsFresh(UInt32 stepsSinceRead) { return stepsSinceRead <= kFingerJointsFreshSteps; }

}  // namespace obvr::game
