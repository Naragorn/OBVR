#pragma once

// What each arm of the body carries from frame to frame (game/BodyIk.cpp,
// SolveArm): the elbow's eased direction, which way round the torso it went,
// and the two rolls continued the short way (UnwrapAngle). Forgotten when the
// arm stops following, and when the mirror switches - the weapon handed to the
// other hand (free-weapons-spec 5.16, step 3): an arm that eased its elbow
// from the other side crossed the body over two frames
// (hand-side-switch-probe 2026-11-22, 73 and 72 degrees running).
//
// Pure, covered by body_ik_test and fore_roll_continue_test.

#include "core/MathFns.h"
#include "game/NiMath.h"

namespace obvr::game {

struct ArmMemory {
	bool valid = false;
	NiPoint3 pole{0.0f, 0.0f, -1.0f};
	float sideSign = 0.0f;
	float upperRoll = 0.0f;
	float foreRoll = 0.0f;    // the hand's roll on the forearm, continued (ContinueForeRoll, HoldForeRollMemory)
	float foreAnchor = 0.0f;  // that roll as the arm began to follow, raw (ContinueForeRoll)
	bool mirrored = false;    // the mirror it was taken under
};

// After a frame's solve: what the next frame carries.
inline ArmMemory ArmMemoryAfter(bool mirrored, const NiPoint3& pole, float sideSign, float upperRoll, float foreRoll,
                                float foreAnchor = 0.0f) {
	ArmMemory m;
	m.valid = true;
	m.mirrored = mirrored;
	m.pole = pole;
	m.sideSign = sideSign;
	m.upperRoll = upperRoll;
	m.foreRoll = foreRoll;
	m.foreAnchor = foreAnchor;
	return m;
}

// The hand's roll on the forearm this frame, from last frame's `memory` and
// this frame's `raw` (-pi..pi): the short way on from last frame, so a roll
// past a half turn is followed. Until 2026-12-04 that was all: the memory
// could wind a whole turn away from the hand - a half turn in one frame
// taken the wrong way, or the arm swept round in small steps (the harness's
// 180 degree head turn wound the left arm from its -74.6 to -369.7, and with
// only the jump below to +243 and +269) - ran into its hold
// (HoldForeRollMemory, about 299 degrees) and came back to it every frame:
// the wrist twisted most of a turn with the hand at rest, until a load forgot
// the memory (the left wrist, Nadi and a tester). Now:
// - a step over kForeRollBreakRadians in one frame, which no wrist turns (45
//   degrees a frame is 4,000 a second at 90 Hz, 1,350 at a reprojected 30),
//   is a break: the roll starts again from the raw one;
// - a roll continued more than kForeRollReachRadians (a half turn) from
//   `anchor` - the raw roll as the arm began to follow, the hand as it is
//   held (63 and -110 degrees in the harness of 2026-10-12, 33.3 and -74.6
//   in the stand-in's) - is past any wrist (about half a turn of travel in
//   all) and is taken a turn nearer to it. So the roll stays within a half
//   turn either way of how the hand was held: a twist bone flips only at the
//   roll opposite that, which no wrist reaches.
// A raw roll not a number: the memory kept.
inline constexpr float kForeRollBreakRadians = 45.0f * math::kDegreesToRadians;
inline constexpr float kForeRollReachRadians = 180.0f * math::kDegreesToRadians;

inline float ContinueForeRoll(bool valid, float memory, float raw, float anchor) {
	if (!valid) {
		return raw;
	}
	if (!(raw == raw)) {
		return memory;
	}
	const float step = math::WrapAngle(raw - memory);
	if (step > kForeRollBreakRadians || step < -kForeRollBreakRadians) {
		return raw;
	}
	const float continued = memory + step;
	const float fromAnchor = continued - anchor;
	return fromAnchor > kForeRollReachRadians || fromAnchor < -kForeRollReachRadians ? anchor + math::WrapAngle(fromAnchor) : continued;
}

// Before a frame's solve: nothing carried across a switched mirror.
inline void ForgetArmAcrossMirror(ArmMemory& m, bool mirrored) {
	if (m.valid && m.mirrored != mirrored) {
		m = ArmMemory{};
	}
}

}  // namespace obvr::game
