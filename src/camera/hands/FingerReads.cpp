#include "camera/hands/LaserTargets.h"
#include "game/FingerBodyLogic.h"
#include "game/HandBodies.h"
#include "game/HandGrip.h"

namespace obvr::camera::hands {
namespace {

static_assert(game::kFingerJoints == game::kFingerLinkCount, "a body for each finger link of the table");

// One hand's joints, from the world into the frame of the controller the hand
// was pinned to this frame (the hands' bodies stand on the same frame). A hand
// not tracked gives none: its joints go stale and its fingers leave the world.
void ReadFingerJoints(bool weaponHand, bool valid, const NiMatrix33& handRot, const NiPoint3& handOffsetUnits,
                      const NiMatrix33& cameraRot, const NiPoint3& cameraPos) {
	NiPoint3 at[game::kFingerLinkCount];
	bool found[game::kFingerLinkCount];
	if (!valid || !game::FingerJointsWorld(weaponHand, at, found)) {
		return;
	}
	const NiMatrix33 rot = cameraRot * handRot;
	const NiPoint3 pos = cameraPos + cameraRot * handOffsetUnits;
	game::FingerJoints joints;
	for (int k = 0; k < game::kFingerJoints; ++k) {
		joints.valid[k] = found[k];
		if (found[k]) {
			joints.at[k] = game::ToBodyFrame(rot, pos, at[k]);
		}
	}
	game::SetFingerJoints(weaponHand, joints);
}

}  // namespace

void StepFingerReads(LaserTargetsState& state, bool rightFollows, bool leftFollows, const NiMatrix33& cameraRot,
                     const NiPoint3& cameraPos, float unitsPerMetre, const vr::HandModeResult& hand) {
	StepIndexTips(state, rightFollows, leftFollows, cameraRot, cameraPos, unitsPerMetre, hand);
	ReadFingerJoints(true, hand.rightHandValid, hand.weaponHandRotation, hand.weaponHandOffsetUnits, cameraRot,
	                 cameraPos);
	ReadFingerJoints(false, hand.leftHandValid, hand.offHandRotation, hand.offHandOffsetUnits, cameraRot, cameraPos);
}

}  // namespace obvr::camera::hands
