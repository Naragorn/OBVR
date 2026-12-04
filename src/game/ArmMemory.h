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
	float foreRoll = 0.0f;  // the hand's roll on the forearm, continued (HoldForeRollMemory)
	bool mirrored = false;  // the mirror it was taken under
};

// After a frame's solve: what the next frame carries.
inline ArmMemory ArmMemoryAfter(bool mirrored, const NiPoint3& pole, float sideSign, float upperRoll, float foreRoll) {
	ArmMemory m;
	m.valid = true;
	m.mirrored = mirrored;
	m.pole = pole;
	m.sideSign = sideSign;
	m.upperRoll = upperRoll;
	m.foreRoll = foreRoll;
	return m;
}

// The hand's roll on the forearm this frame, from last frame's `memory` and
// this frame's `raw` (-pi..pi): the short way on from last frame, so a roll
// past a half turn is followed - unless that way is over kForeRollBreakRadians
// in one frame, which no wrist turns (100 degrees a frame is 9,000 a second at
// 90 Hz): then it is a break - the hand's turn read across a jump (the elbow
// switching sides, the tracking lost and back) - and the roll starts again
// from the raw one. Until 2026-12-04 a break was taken the short way like any
// step: a half turn in one frame could land on the wrong side, the memory ran
// into its hold (HoldForeRollMemory, about 299 degrees) and every frame after
// came back to it - the wrist twisted most of a turn, with the hand at rest,
// until a load forgot the memory (the left wrist, Nadi and a tester; the
// harness's arms after a 180 degree head turn: the left at -369.7 degrees from
// a rest of -74.6). And a roll continued past kForeRollFoldRadians - past
// what the forearm's bones are given (ForearmRollsFor, 270 degrees), and past
// any wrist: the resting rolls are 63 and -110 degrees and a wrist turns about
// half a turn - is the raw one a turn nearer: that frees an arm caught there
// whatever way it went in. A raw roll not a number: the memory kept.
inline constexpr float kForeRollBreakRadians = 100.0f * math::kDegreesToRadians;
inline constexpr float kForeRollFoldRadians = 270.0f * math::kDegreesToRadians;

inline float ContinueForeRoll(bool valid, float memory, float raw) {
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
	return continued > kForeRollFoldRadians || continued < -kForeRollFoldRadians ? raw : continued;
}

// Before a frame's solve: nothing carried across a switched mirror.
inline void ForgetArmAcrossMirror(ArmMemory& m, bool mirrored) {
	if (m.valid && m.mirrored != mirrored) {
		m = ArmMemory{};
	}
}

}  // namespace obvr::game
