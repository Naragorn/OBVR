#include "camera/hands/HandFitProbe.h"

#include <cstdio>
#include <cstring>

#include "core/Config.h"
#include "core/Log.h"
#include "game/BonePin.h"
#include "game/FirstPersonHide.h"
#include "game/PlayerAim.h"
#include "test/HandScriptRuntime.h"
#include "vr/HandFitProbeLogic.h"

namespace obvr::camera::hands {
namespace {

// Where the controller alone puts a hand's bone, with that hand's calibration
// and grip as the pin takes them.
game::BonePose BoneWanted(bool right, const vr::HandSettings& hands, const NiMatrix33& cameraRot,
                          const NiPoint3& cameraPos, const NiMatrix33& relativeRot, const NiPoint3& offsetUnits,
                          const NiPoint3& sharedGripMetres, float perMetre, bool mirrored) {
	const NiMatrix33 calibration = game::MirroredCalibration(
		right ? game::HandCalibration(hands.rightHandRoll, hands.rightHandPitch, hands.rightHandYaw)
		      : game::HandCalibration(hands.leftHandRoll, hands.leftHandPitch, hands.leftHandYaw),
		mirrored);
	const NiPoint3 own = right ? NiPoint3{hands.rightHandGripX, hands.rightHandGripY, hands.rightHandGripZ}
	                           : NiPoint3{hands.leftHandGripX, hands.leftHandGripY, hands.leftHandGripZ};
	const NiPoint3 grip = game::MirroredGrip((sharedGripMetres + own) * perMetre, mirrored);
	return game::HandBoneWorld(cameraRot, cameraPos, relativeRot, offsetUnits, calibration, grip);
}

// "<cm> <deg> off" of a hand's bone, or "none" without the bone or the hand.
void BoneWords(char* out, size_t size, bool valid, const char* boneName, const game::BonePose& wanted, float perMetre) {
	const NiAVObject* const bone = valid ? game::FindFirstPersonNode(boneName) : nullptr;
	if (bone == nullptr) {
		std::snprintf(out, size, "none");
		return;
	}
	const vr::BoneOff off =
		vr::BoneOffWanted(wanted.rot, wanted.pos, bone->worldTransform.rot, bone->worldTransform.pos);
	std::snprintf(out, size, "%.2f cm %.2f deg off", static_cast<double>(off.units / perMetre * 100.0f),
	              static_cast<double>(off.degrees));
}

}  // namespace

void ProbeHandFit(const vr::HandModeResult& hand, const vr::HandSettings& hands, const NiMatrix33& cameraRot,
                  const NiPoint3& cameraPos, const NiPoint3& sharedGripMetres, float perMetre, bool mirrored) {
	static UInt32 s_left = 0;
	static UInt32 s_frame = 0;
	static char s_mark[48] = "";
	const UInt32 frames = GetConfig().handFitProbeFrames;
	if (frames > 0 && test::HandScriptMarkedThisFrame()) {
		s_left = frames;
		s_frame = 0;
		strncpy_s(s_mark, test::HandScriptMarkName(), _TRUNCATE);
	}
	if (s_left == 0 || !(perMetre > 0.0f)) {
		return;
	}
	--s_left;
	char right[64];
	char left[64];
	BoneWords(right, sizeof(right), hand.rightHandValid, hands.rightHandBone,
	          BoneWanted(true, hands, cameraRot, cameraPos, hand.rightHandRotation, hand.rightHandOffsetUnits,
	                     sharedGripMetres, perMetre, mirrored),
	          perMetre);
	BoneWords(left, sizeof(left), hand.leftHandValid, hands.leftHandBone,
	          BoneWanted(false, hands, cameraRot, cameraPos, hand.leftHandRotation, hand.leftHandOffsetUnits,
	                     sharedGripMetres, perMetre, mirrored),
	          perMetre);
	char weapon[256] = "none";
	const NiAVObject* const node = hand.rightHandValid ? game::FindFirstPersonNode("Weapon") : nullptr;
	if (node != nullptr && node->worldBound.radius > 1.0f) {
		const vr::BladeInController b =
			vr::ReadBladeInController(cameraRot * hand.rightHandRotation, cameraPos + cameraRot * hand.rightHandOffsetUnits,
			                          node->worldTransform.pos, node->worldBound.center);
		const float toCm = 100.0f / perMetre;
		// The same line in the hand bone's own axes: the game's hold, whatever the fit.
		const NiAVObject* const bone = game::FindFirstPersonNode(hands.rightHandBone);
		const vr::BladeInController inHand =
			bone != nullptr ? vr::ReadBladeInController(bone->worldTransform.rot, bone->worldTransform.pos,
		                                                node->worldTransform.pos, node->worldBound.center)
		                    : vr::BladeInController{};
		if (b.valid) {
			std::snprintf(weapon, sizeof(weapon),
			              "grip %.1f %.1f %.1f cm, blade %.3f %.3f %.3f, %.1f deg off forward, %.1f deg rise, in the "
			              "hand %.3f %.3f %.3f",
			              static_cast<double>(b.grip.x * toCm), static_cast<double>(b.grip.y * toCm),
			              static_cast<double>(b.grip.z * toCm), static_cast<double>(b.line.x),
			              static_cast<double>(b.line.y), static_cast<double>(b.line.z),
			              static_cast<double>(b.offForwardDegrees), static_cast<double>(b.riseDegrees),
			              static_cast<double>(inHand.line.x), static_cast<double>(inHand.line.y),
			              static_cast<double>(inHand.line.z));
		}
	}
	OBVR_LOG("Fit probe: %s %u | R bone %s | L bone %s | weapon %s | weight %.2f cm %.2f deg | action %d mirrored %d",
	         s_mark, s_frame++, right, left, weapon, static_cast<double>(hand.weaponGapMetres * 100.0f),
	         static_cast<double>(hand.weaponGapDegrees), static_cast<int>(game::ReadPlayerAction()), mirrored ? 1 : 0);
}

}  // namespace obvr::camera::hands
