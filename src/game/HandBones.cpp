#include "game/HandBones.h"
#include "test/VRTestRuntime.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/BonePin.h"
#include "game/FirstPersonArms.h"
#include "game/FirstPersonHide.h"
#include "game/GameAddresses.h"
#include "game/GameCamera.h"
#include "game/GameTypes.h"

namespace obvr::game {
namespace {

bool LooksLikeObject(const void* pointer) {
	return mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(pointer));
}

// Remember only which current root/bone was logged. Lookup is fresh on every
// placement: a stable root does not imply stable descendants or a completed model.
struct HandBone {
	const NiAVObject* root = nullptr;
	NiAVObject* bone = nullptr;
	bool reported = false;
	NiAVObject* forearm = nullptr;
	bool held = false;
	BonePose original, written;
};

HandBone g_hands[2];
UInt32 g_missingReportsLeft = 4;

const char* NameOf(const NiAVObject* node) {
	const char* const name = node->name;
	if (!LooksLikeObject(name)) {
		return "";
	}
	for (UInt32 at = 0; at < 64; ++at) {
		if (name[at] == '\0') {
			return name;
		}
		if (name[at] < 0x20 || name[at] > 0x7E) {
			return "";
		}
	}
	return "";
}

}  // namespace

void ReleaseHandBones() {
 NiAVObject* root=FirstPersonArmsNode();
 for(unsigned i=0;i<2;++i) {
  auto& hand=g_hands[i];
  if(hand.held && hand.root==root && root &&
     FindFirstPersonNode(i==0?"Bip01 R Forearm":"Bip01 L Forearm")==hand.forearm) {
   auto& local=hand.forearm->localTransform;
   const BonePose restored=RestoreOwnedPose({local.rot,local.pos},hand.original,hand.written);
   local.rot=restored.rot;local.pos=restored.pos;
   UpdateNodeTransforms(hand.forearm);
  }
  hand.held=false;
 }
}
void ForgetHandBones() {
	ReleaseHandBones();
	g_hands[0] = HandBone{};
	g_hands[1] = HandBone{};
}

bool PinHandBone(bool rightHand, const char* boneName, const BonePose& headWorld,
                 const NiMatrix33& relativeRot,
                 const NiPoint3& offsetUnits, const NiMatrix33& calibration, BonePose* placedWorld) {
	if (placedWorld) *placedWorld = BonePose{};
	NiAVObject* const root = FirstPersonArmsNode();
	if (root == nullptr) {
		return false;
	}
	HandBone& hand = g_hands[rightHand ? 0 : 1];
	NiAVObject* const bone = FindFirstPersonNode(boneName);
	if (hand.root != root || hand.bone != bone) {
		hand = HandBone{};
		hand.root = root;
		hand.bone = bone;
	}
	if (bone == nullptr) {
		if (g_missingReportsLeft > 0) {
			--g_missingReportsLeft;
			OBVR_LOG("Hand bones: no current node named \"%s\" under the first-person root - the %s "
			         "hand stays with animation; lookup will retry (Debug.FirstPersonTreeProbe lists names)",
			         boneName, rightHand ? "right" : "left");
		}
		return false;
	}

	// The first-person root's parent is NOT the world camera: a real-engine
	// replay measured it at (0,0,0) while the player was thousands of units away.
	// Use the cyclopean render camera supplied by the camera hook. The bone's
	// parent is used only for converting the desired world pose to local space.
	NiAVObject* const parent = bone->parent;
	if (!LooksLikeObject(parent)) return false;
	const BonePose wanted = HandBoneWorld(headWorld.rot, headWorld.pos,
	                                     relativeRot, offsetUnits, HandedCalibration(calibration,rightHand));
	// The vanilla hand mesh has real weights on this parent and its twist child.
	// Require the verified group rather than silently stretching an unknown rig.
	NiAVObject* const forearm=FindFirstPersonNode(rightHand?"Bip01 R Forearm":"Bip01 L Forearm");
	if(parent!=forearm || !LooksLikeObject(forearm->parent)) return false;
	NiAVObject* const upper=forearm->parent;
	if(!(upper->worldTransform.scale>0 && upper->worldTransform.scale<1000)) return false;
	BonePose groupWorld;
	if(!ParentForChild(wanted,{bone->localTransform.rot,bone->localTransform.pos},
	                   forearm->worldTransform.scale,groupWorld)) return false;
	const BonePose local=LocalUnderParent(upper->worldTransform.rot,upper->worldTransform.pos,
	                                     upper->worldTransform.scale,groupWorld);
	if(!PlacedHandMatches(local,local)) return false;
	hand.forearm=forearm;hand.held=true;
	hand.original={forearm->localTransform.rot,forearm->localTransform.pos};
	hand.written=local;
	forearm->localTransform.rot=local.rot;
	forearm->localTransform.pos=local.pos;
	UpdateNodeTransforms(forearm);
	BonePose actual;
	actual.rot = bone->worldTransform.rot;
	actual.pos = bone->worldTransform.pos;
	if (!PlacedHandMatches(wanted, actual)) return false;
	if (placedWorld) *placedWorld = actual;
	test::ObserveHand(rightHand, actual, headWorld);

	if (!hand.reported) {
		hand.reported = true;
		OBVR_LOG("Hand bones: the %s hand is \"%s\" at %08X under \"%s\", placed by carrying its forearm group "
		         "to the controller (cyclopean world camera; wrist skin preserved)",
		         rightHand ? "right" : "left", NameOf(bone), reinterpret_cast<UInt32>(bone),
		         NameOf(parent));
	}
	return true;
}

}  // namespace obvr::game
