#pragma once

#include "core/Types.h"
#include "game/NiMath.h"
#include "game/BonePin.h"

namespace obvr::game {

// Floating hands on the controllers. The vanilla Hand mesh is also weighted
// to Forearm and ForearmTwist (measured by SkinProbe), so placement moves the
// forearm group while preserving its animated child-local transforms. Writing
// only Hand stretches the wrist. This is not shoulder/elbow IK; arms stay hidden.
//
// The relative rotation/offset are in head space; headWorld MUST be the actual
// cyclopean render camera. The skeleton root parent is not the world camera.
// The selected hand must be a direct child of the verified Bip01 forearm group.
// Returns success only after the engine's actual hand transform matches wanted.
// Pure solve and ownership restoration live in BonePin.h.
bool PinHandBone(bool rightHand, const char* boneName, const BonePose& headWorld,
                 const NiMatrix33& relativeRot,
                 const NiPoint3& offsetUnits, const NiMatrix33& calibration,
                 BonePose* placedWorld = nullptr);

// Forgets the bones found, so a new model is searched afresh.
void ForgetHandBones();
// Restore surviving group overrides before animation's next placement; keeps
// any components the engine has already overwritten. Fresh tree membership only.
void ReleaseHandBones();

}  // namespace obvr::game
