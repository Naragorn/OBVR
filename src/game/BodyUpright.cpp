#include "game/BodyUpright.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/BodyIkLogic.h"
#include "game/GameCamera.h"
#include "game/SoftPushLogic.h"

namespace obvr::game {

namespace {
// The first eight takes are said: a take is once a skeleton, a load or so.
constexpr UInt32 kTakesSaidMost = 8;

bool LooksLikeBone(const void* pointer) { return mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(pointer)); }
}  // namespace

TrunkUpright StandTrunkUpright(NiAVObject* const* chain, BoneWrite* writes, UInt32 count, NiAVObject* skeleton,
                               float bodyYaw) {
	static UInt32 s_takesSaid = 0;
	// The joints are the chain's after NonAccum: the pelvis up to the head.
	if (chain == nullptr || writes == nullptr || skeleton == nullptr || count < 3 || count > kUprightMostJoints + 1) {
		return TrunkUpright{};
	}
	NiPoint3 joints[kUprightMostJoints];
	for (UInt32 i = 1; i < count; ++i) {
		if (chain[i] == nullptr || chain[i]->parent == nullptr) {
			return TrunkUpright{};
		}
		joints[i - 1] = chain[i]->worldTransform.pos;
	}
	const TrunkUpright up = UprightTrunk(joints, count - 1, skeleton->worldTransform.pos, bodyYaw);
	if (!up.valid) {
		if (s_takesSaid < kTakesSaidMost) {
			++s_takesSaid;
			OBVR_LOG("Body IK: the trunk's pose not stood upright - it reads as no standing pose (BodyUprightLogic.h)");
		}
		return up;
	}
	NiAVObject* const nonAccum = chain[0];
	if (up.moveHips && nonAccum != nullptr && nonAccum->parent != nullptr) {
		const NiPoint3 across = UprightRight(bodyYaw) * -up.hipsAsideUnits;
		NiTransform local = nonAccum->localTransform;
		local.pos = local.pos + WorldOffsetToLocal(nonAccum->parent->worldTransform.rot,
		                                           nonAccum->parent->worldTransform.scale, across);
		WriteLocal(writes[0], local);
		UpdateNodeTransforms(nonAccum);
	}
	const NiPoint3 forward = UprightForward(bodyYaw);
	for (UInt32 k = 0; k < up.turns; ++k) {
		NiAVObject* const bone = chain[k + 1];
		if (up.turn[k] == 0.0f) {
			continue;
		}
		NiTransform local = bone->localTransform;
		local.rot = InverseMatrix(bone->parent->worldTransform.rot) *
		            (ik::TurnAbout(forward, up.turn[k]) * bone->worldTransform.rot);
		WriteLocal(writes[k + 1], local);
		UpdateNodeTransforms(bone);
	}
	if (s_takesSaid < kTakesSaidMost) {
		++s_takesSaid;
		OBVR_LOG("Body IK: the trunk's pose stood upright - it leaned %.1f degrees aside, the hips %.1f units across "
		         "from the root%s (BodyUprightLogic.h)",
		         static_cast<double>(up.leanRadians * math::kRadiansToDegrees),
		         static_cast<double>(up.hipsAsideUnits), up.moveHips ? ", moved back over it" : ", left there");
	}
	return up;
}

float TakeOutChestTwist(NiAVObject* const* spines, BoneWrite* writes, const NiAVObject* leftShoulder,
                        const NiAVObject* rightShoulder, float torsoYaw) {
	constexpr UInt32 kSpines = 3;
	float chestYaw = 0.0f;
	if (spines == nullptr || writes == nullptr || leftShoulder == nullptr || rightShoulder == nullptr ||
	    !ChestYaw(leftShoulder->worldTransform.pos, rightShoulder->worldTransform.pos, chestYaw)) {
		return 0.0f;
	}
	const float correction = ChestCorrection(torsoYaw, chestYaw);
	UInt32 present = 0;
	for (UInt32 b = 0; b < kSpines; ++b) {
		present += spines[b] != nullptr && LooksLikeBone(spines[b]->parent) ? 1u : 0u;
	}
	if (present == 0 || correction == 0.0f) {
		return correction;
	}
	const float share = correction / static_cast<float>(present);
	const NiPoint3 up{0.0f, 0.0f, 1.0f};
	for (UInt32 b = 0; b < kSpines; ++b) {
		NiAVObject* const bone = spines[b];
		if (bone == nullptr || !LooksLikeBone(bone->parent)) {
			continue;
		}
		NiTransform spine = bone->localTransform;
		spine.rot = InverseMatrix(bone->parent->worldTransform.rot) * (ik::TurnAbout(up, share) * bone->worldTransform.rot);
		WriteLocal(writes[b], spine);
		UpdateNodeTransforms(bone);
	}
	return correction;
}

void SayTrunkAsHeld(const NiAVObject* skeleton, const NiAVObject* pelvis, const NiAVObject* head, const NiPoint3* feet,
                    bool feetValid, float bodyYaw, float chestTwist) {
	static UInt32 s_said = 0;
	if (s_said >= kTakesSaidMost || skeleton == nullptr || pelvis == nullptr || head == nullptr || feet == nullptr) {
		return;
	}
	++s_said;
	const StandingReading r =
		StandingFromRoot(skeleton->worldTransform.pos, pelvis->worldTransform.pos, head->worldTransform.pos, feet[0],
		                 feet[1], feetValid, bodyYaw, skeleton->worldTransform.scale);
	OBVR_LOG("Body IK: the trunk as held - the chest's own twist of %.1f degrees taken out before it was stood "
	         "upright; from the root, right and ahead: the head %.1f %.1f, the pelvis %.1f %.1f, the right foot %.1f "
	         "%.1f, the left %.1f %.1f%s - the head %.1f right and %.1f ahead of the feet's middle (BodyUprightLogic.h)",
	         static_cast<double>(chestTwist * math::kRadiansToDegrees), static_cast<double>(r.head.x),
	         static_cast<double>(r.head.y), static_cast<double>(r.pelvis.x), static_cast<double>(r.pelvis.y),
	         static_cast<double>(r.right.x), static_cast<double>(r.right.y), static_cast<double>(r.left.x),
	         static_cast<double>(r.left.y), r.feet ? "" : " (the feet not read: from the root)",
	         static_cast<double>(r.headAcross), static_cast<double>(r.headAhead));
}

SeatBend StandTrunkSeated(NiAVObject* root, BoneWrite& rootWrite, NiAVObject* spine, BoneWrite& spineWrite,
                          const NiAVObject* head, const NiPoint3& wantedHead) {
	if (root == nullptr || spine == nullptr || head == nullptr || !LooksLikeBone(root->parent) ||
	    !LooksLikeBone(spine->parent)) {
		return SeatBend{};
	}
	const SeatBend b = SeatBendFor(spine->worldTransform.pos, head->worldTransform.pos, wantedHead);
	if (!b.valid) {
		return b;
	}
	if (b.liftUnits > 0.0f) {
		NiTransform rootLocal = root->localTransform;
		rootLocal.pos = rootLocal.pos + WorldOffsetToLocal(root->parent->worldTransform.rot,
		                                                   root->parent->worldTransform.scale,
		                                                   NiPoint3{0.0f, 0.0f, b.liftUnits});
		WriteLocal(rootWrite, rootLocal);
		UpdateNodeTransforms(root);
	}
	if (b.degrees > 0.01f) {
		NiTransform spineLocal = spine->localTransform;
		spineLocal.rot = InverseMatrix(spine->parent->worldTransform.rot) * (b.turn * spine->worldTransform.rot);
		WriteLocal(spineWrite, spineLocal);
		UpdateNodeTransforms(spine);
	}
	return b;
}

}  // namespace obvr::game
