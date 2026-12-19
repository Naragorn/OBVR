#pragma once

#include "game/HandGrip.h"
#include "game/ShapeGripLogic.h"

namespace obvr::game {

// The fingers close until they touch what the hand holds (Nadi, 2026-12-17:
// "ich sehe ein gap zwischen hand und zB Apfel"). The fitted curls of
// ShapeGripLogic.h (CurlsForGrip) were a guess from the thing's thickness
// alone: round a 14 cm apple they left every finger nearly open, a hand's
// breadth off its skin. Here each finger is closed step by step, the way
// StepHandFingers turns its links (TrackedLinkRotation), and stops at the
// first step where a point of it reaches the thing's surface.
//
// The thing is its fitted shape (FitGrip, HeldShapeInHand) in the hand bone's frame, the same
// frame and units the finger links are walked in: a ball for a cupped grip, a
// rod for a wrapped one, a box for a flat thing or a pinch.
//
// Pure, covered by finger_touch_test.

// Whether a point of the hand is in or on the thing (within `margin`).
inline bool TouchesHeld(const HeldShapeInHand& s, const NiPoint3& p, float margin) {
	const NiPoint3 d = p - s.centre;
	float along[3];
	float half[3];
	for (int k = 0; k < 3; ++k) {
		along[k] = GripDot(d, s.axis[k]);
		half[k] = s.half[k] + margin;
		if (!(half[k] > 0.0f)) {
			return false;
		}
	}
	switch (s.kind) {
	case GripKind::Round: {
		float sum = 0.0f;
		for (int k = 0; k < 3; ++k) {
			const float r = along[k] / half[k];
			sum += r * r;
		}
		return sum <= 1.0f;
	}
	case GripKind::Wrap: {
		const float a = along[1] / half[1];
		const float b = along[2] / half[2];
		return a * a + b * b <= 1.0f && (along[0] <= half[0] && along[0] >= -half[0]);
	}
	case GripKind::Flat:
	case GripKind::Pinch:
	default:
		for (int k = 0; k < 3; ++k) {
			if (along[k] > half[k] || along[k] < -half[k]) {
				return false;
			}
		}
		return true;
	}
}

// One finger as the skeleton has it: each link's place in its parent's space
// (the first link's in the hand bone's), and how far the tip reaches past the
// last link along its x.
struct FingerChain {
	NiPoint3 linkPos[3] = {};
	float tipLength = 0.0f;
};

// The points of a finger curled by `curl`, in the hand bone's frame: the
// second and third joints, the tip, and the middle of each of those bones.
// Returns how many were written (6).
inline int FingerPointsAt(bool rightHand, int finger, const FingerChain& chain, float curl, NiPoint3 out[6]) {
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
	NiPoint3 joint[4];
	for (int k = 0; k < 3; ++k) {
		pos = pos + rot * chain.linkPos[k];
		rot = rot * TrackedLinkRotation(rightHand, finger * 3 + k, curl);
		joint[k] = pos;
	}
	joint[3] = pos + rot * NiPoint3{chain.tipLength, 0.0f, 0.0f};
	int n = 0;
	for (int k = 1; k < 4; ++k) {
		out[n++] = (joint[k - 1] + joint[k]) * 0.5f;
		out[n++] = joint[k];
	}
	return n;
}

// The way the palm faces in the hand bone's frame (unit): the way the finger's
// tip sets out as it begins to close, across the finger. Read over the first
// quarter of the curl only: a tip closed to the fist has come back round past
// where it started (the middle finger's, y 3.2 open, 4.9 at a quarter, 1.5 in
// the fist), and open to fist pointed out of the BACK of the hand - every
// brace until 2026-12-19 took the one side for the other. False when the
// finger does not move.
inline constexpr float kPalmWayCurl = 0.25f;

inline bool PalmWayFromCurl(bool rightHand, int finger, const FingerChain& chain, NiPoint3& out) {
	NiPoint3 open[6];
	NiPoint3 begun[6];
	FingerPointsAt(rightHand, finger, chain, 0.0f, open);
	FingerPointsAt(rightHand, finger, chain, kPalmWayCurl, begun);
	const NiPoint3& tip = open[5];
	const float tip2 = tip.LengthSquared();
	if (!(tip2 > 1e-6f)) {
		return false;
	}
	const NiPoint3 move = begun[5] - tip;
	const NiPoint3 across = move - tip * ((move.x * tip.x + move.y * tip.y + move.z * tip.z) / tip2);
	const float length2 = across.LengthSquared();
	if (!(length2 > 1e-6f)) {
		return false;
	}
	out = across * (1.0f / math::Sqrt(length2));
	return true;
}

// The curl steps tried, open to fist.
inline constexpr int kTouchSteps = 40;

// How far a finger closes before it touches the thing: the first step at
// which one of its points reaches the surface (within `margin`). A finger
// already in it open stays open (0); one that closes to the fist without
// touching (a finger past the end of a short thing) takes `missed`.
inline float TouchCurl(bool rightHand, int finger, const FingerChain& chain, const HeldShapeInHand& shape,
                       float margin, float missed) {
	for (int step = 0; step <= kTouchSteps; ++step) {
		const float curl = static_cast<float>(step) / static_cast<float>(kTouchSteps);
		NiPoint3 points[6];
		const int n = FingerPointsAt(rightHand, finger, chain, curl, points);
		for (int i = 0; i < n; ++i) {
			if (TouchesHeld(shape, points[i], margin)) {
				return curl;
			}
		}
	}
	return missed;
}

}  // namespace obvr::game
