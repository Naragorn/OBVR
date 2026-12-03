#pragma once

// [Debug] HandFitProbe's arithmetic (camera/hands/HandFitProbe.h): a hand's
// bone and the drawn weapon read in the controller's own axes - x right, y
// forward, z up, as the hand calibration's are (game/BonePin.h) - so that a
// run can say how the weapon lies in the real fist whatever the head, the
// body or an animation does. Pure, checked by tests/HandFitProbeTest.cpp.

#include "core/MathFns.h"
#include "vr/WeaponRestLogic.h"

namespace obvr::vr {

// A world point in a frame's own axes.
inline NiPoint3 PointInFrame(const NiMatrix33& rot, const NiPoint3& pos, const NiPoint3& world) {
	return Transposed(rot) * (world - pos);
}

// How far a bone is from where it was wanted: the way between the two places
// and the angle between the two turns.
struct BoneOff {
	float units = 0.0f;
	float degrees = 0.0f;
};

inline BoneOff BoneOffWanted(const NiMatrix33& wantedRot, const NiPoint3& wantedPos, const NiMatrix33& boneRot,
                             const NiPoint3& bonePos) {
	BoneOff off;
	off.units = math::Sqrt((bonePos - wantedPos).LengthSquared());
	off.degrees = TurnDegrees(wantedRot, boneRot);
	return off;
}

// The drawn weapon in the controller's axes: where its attach point is, the
// line its blade runs along, and that line's two angles - how far it is off
// the controller's forward, and how far it rises out of the controller's own
// right-forward plane (90 degrees: straight up its z).
struct BladeInController {
	bool valid = false;
	NiPoint3 grip{0.0f, 0.0f, 0.0f};  // units
	NiPoint3 line{0.0f, 0.0f, 0.0f};  // unit length
	float offForwardDegrees = 0.0f;
	float riseDegrees = 0.0f;
};

// `attach` the weapon node's place, `along` a point further up the blade (its
// bound's centre); both in the world. Not valid when the two are the same
// point: there is no line to read.
inline BladeInController ReadBladeInController(const NiMatrix33& controllerRot, const NiPoint3& controllerPos,
                                               const NiPoint3& attach, const NiPoint3& along) {
	BladeInController b;
	b.grip = PointInFrame(controllerRot, controllerPos, attach);
	const NiPoint3 line = Transposed(controllerRot) * (along - attach);
	const float length = math::Sqrt(line.LengthSquared());
	if (!(length > 1.0e-3f)) {
		return b;
	}
	b.valid = true;
	b.line = line * (1.0f / length);
	const float aside = math::Sqrt(b.line.x * b.line.x + b.line.z * b.line.z);
	b.offForwardDegrees = math::Atan2(aside, b.line.y) * math::kRadiansToDegrees;
	const float flat = math::Sqrt(b.line.x * b.line.x + b.line.y * b.line.y);
	b.riseDegrees = math::Atan2(b.line.z, flat) * math::kRadiansToDegrees;
	return b;
}

}  // namespace obvr::vr
