#pragma once

#include "game/BodySeatLogic.h"
#include "game/BodyUprightLogic.h"
#include "game/BoneWrite.h"
#include "game/GameTypes.h"

namespace obvr::game {

// Stands the trunk's live pose upright as it is taken (game/BodyUprightLogic.h):
// `chain` is NonAccum, the pelvis, the spine's bones, the neck's and the head,
// `writes` their booking, `count` of each; `skeleton` the root (Bip01) the
// hips are put over; `bodyYaw` the way the body faces. The pelvis to the neck
// are turned about the body's forward and NonAccum moved across, through the
// booking, the world brought up to date after each. Runs once per take, not
// every frame. Answers what was done; logs it.
TrunkUpright StandTrunkUpright(NiAVObject* const* chain, BoneWrite* writes, UInt32 count, NiAVObject* skeleton,
                               float bodyYaw);

// The chest's own twist taken out (BodyIkLogic.h, ChestCorrection): the line
// between the two shoulders (the upper arms' joints) turned back to `torsoYaw`
// about the vertical, a third on each of the three spine bones `spines`
// (Spine, Spine1, Spine2, their booking `writes`), the world brought up to
// date after each. Each frame until the trunk is held, and once as it is taken
// (BodyUprightLogic.h, ChestTwistEachFrame). Answers the turn in radians; 0
// with a shoulder missing or no turn read.
float TakeOutChestTwist(NiAVObject* const* spines, BoneWrite* writes, const NiAVObject* leftShoulder,
                        const NiAVObject* rightShoulder, float torsoYaw);

// Once per take (the first eight): the held pose as the body stands it, in
// the body's frame - the head, the pelvis and the feet (`feet`: the right, the
// left, the world; `feetValid` both read) from the root, and the head across
// and ahead of the feet's middle (BodyUprightLogic.h, StandingFromRoot), with
// the twist taken out first. For the headset's "my head over the left leg".
void SayTrunkAsHeld(const NiAVObject* skeleton, const NiAVObject* pelvis, const NiAVObject* head, const NiPoint3* feet,
                    bool feetValid, float bodyYaw, float chestTwist);

// On a horse with [Body] SaddleSeat (game/BodySeatLogic.h): the hips left where the engine seats them, raised by the
// bend's lift through the root's booking `rootWrite`, and the trunk turned at `spine` (its booking `spineWrite`)
// towards `wantedHead`, the world brought up to date after each. Answers the bend; an invalid one (and nothing
// written) for a bone missing or numbers that are not numbers.
SeatBend StandTrunkSeated(NiAVObject* root, BoneWrite& rootWrite, NiAVObject* spine, BoneWrite& spineWrite,
                          const NiAVObject* head, const NiPoint3& wantedHead);

}  // namespace obvr::game
