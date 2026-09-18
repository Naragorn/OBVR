#pragma once

#include "core/Rotation.h"
#include "game/NiMath.h"

namespace obvr::game {

// The arithmetic of holding a skeleton bone where a controller is.
//
// The hand-tracked mode knows each controller relative to the head: a
// rotation and an offset, in the game's axes, the way the arms are placed.
// The camera node's world transform says where the head is in the world, so
// the bone's wanted WORLD pose is the controller's pose carried through the
// camera. A bone is only written in its parent's space, though - the world
// transform is recomputed from parent * local by the engine's update pass -
// so the wanted world pose is taken back under the parent.
//
// Pure, so every step is checked by a test with made-up frames.

struct BonePose {
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
};

// Confirm that the engine update kept the requested pose. NaNs fail closed.
inline bool PlacedHandMatches(const BonePose& wanted, const BonePose& actual) {
 const NiPoint3 delta = actual.pos - wanted.pos;
 if (!(delta.LengthSquared() <= 0.01f)) return false; // 0.1 game unit
 for (int row=0; row<3; ++row) for (int col=0; col<3; ++col) {
  const float difference = actual.rot.data[row][col] - wanted.rot.data[row][col];
  if (!(difference >= -0.001f && difference <= 0.001f)) return false;
 }
 return true;
}

// Where a hand bone belongs in the world: the controller's rotation and
// offset relative to the head, carried through the camera's world transform,
// with the calibration turned on last - the fixed rotation between the
// controller's axes (x right, y forward, z up) and the bone's own (x along
// the fingers on a Bip01 skeleton).
inline BonePose HandBoneWorld(const NiMatrix33& cameraRot, const NiPoint3& cameraPos,
                              const NiMatrix33& relativeRot, const NiPoint3& offsetUnits,
                              const NiMatrix33& calibration) {
	BonePose pose;
	pose.rot = cameraRot * relativeRot * calibration;
	pose.pos = cameraPos + cameraRot * offsetUnits;
	return pose;
}

// The local transform that puts a node at `wanted` under a parent whose
// world transform is given. A parent scale of zero or less is refused as
// identity scale: dividing by it would put the bone at infinity.
inline BonePose LocalUnderParent(const NiMatrix33& parentRot, const NiPoint3& parentPos,
                                 float parentScale, const BonePose& wanted) {
	const NiMatrix33 inverse = InverseRotation(parentRot);
	BonePose local;
	local.rot = inverse * wanted.rot;
	const float divisor = parentScale > 0.0f ? parentScale : 1.0f;
	local.pos = (inverse * (wanted.pos - parentPos)) * (1.0f / divisor);
	return local;
}

// Move the whole forearm group so its unchanged animated child reaches wanted.
// The Hand mesh is weighted to Forearm, ForearmTwist, Hand and fingers; moving
// only Hand stretches the wrist. Rigidly carrying the group preserves those
// influences and the animation within it. This is floating-hand placement, not IK.
inline bool ParentForChild(const BonePose& wanted,const BonePose& childLocal,
                           float parentWorldScale,BonePose& parentWorld) {
 if(!(parentWorldScale>0 && parentWorldScale<1000)) return false;
 parentWorld.rot=wanted.rot*InverseRotation(childLocal.rot);
 parentWorld.pos=wanted.pos-parentWorld.rot*(childLocal.pos*parentWorldScale);
 return PlacedHandMatches(parentWorld,parentWorld); // rejects nonfinite output
}

inline BonePose RestoreOwnedPose(const BonePose& current,const BonePose& original,const BonePose& written) {
 BonePose result=current;
 bool sameRotation=true;
 for(int r=0;r<3;++r) for(int c=0;c<3;++c)
  if(current.rot.data[r][c]!=written.rot.data[r][c]) sameRotation=false;
 if(sameRotation) result.rot=original.rot;
 if(current.pos.x==written.pos.x && current.pos.y==written.pos.y && current.pos.z==written.pos.z)
  result.pos=original.pos;
 return result;
}

// Measured Bip01 hand meshes mirror local Z (Finger0 Z: R +2.091, L -2.091).
// Mirror the calibration into the opposite hand's world-X side, keeping a
// proper rotation (two reflections), not a right-hand orientation on the left.
inline NiMatrix33 HandedCalibration(const NiMatrix33& rightConvention,bool right) {
 if(right) return rightConvention;
 NiMatrix33 result=rightConvention;
 for(int r=0;r<3;++r) for(int c=0;c<3;++c)
  result.data[r][c]*=(r==0?-1.f:1.f)*(c==2?-1.f:1.f);
 return result;
}
// The calibration from three angles in degrees: the roll about the bone's
// own axis first, then pitch, then yaw - EulerToMatrix's Z * Y * X order
// with X the roll. A Bip01 hand bone runs along x and the controller points
// along y, so ninety degrees of yaw with no roll is the starting point.
inline NiMatrix33 HandCalibration(float rollDegrees, float pitchDegrees, float yawDegrees) {
	return EulerToMatrix(rollDegrees, pitchDegrees, yawDegrees);
}

}  // namespace obvr::game
