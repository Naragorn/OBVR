#include "game/LivingBodies.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/BladeBodies.h"
#include "game/BladeContactLogic.h"
#include "game/GameAddresses.h"
#include "game/GameTypes.h"
#include "game/GrabPhysics.h"
#include "game/Shove.h"
#include "game/WeaponBodyRelease.h"

namespace obvr::game {
namespace {

// bhkWorld::AdjustForceAddCount(object, increment, recurse, force)
// (0x0088CE30, cdecl; tes4decomp-public BSHavok/bhkWorld.cpp): posts the
// force-add message to every collision object of the tree; a blend
// object's count going from 0 puts its body into the stored world, back to
// 0 takes it out (measured, limb-probe.txt 2026-12-10).
constexpr UInt32 kAdjustForceAdd = 0x0088CE30;
constexpr UInt8 kAdjustForceAddBytes[] = {0x83, 0xEC, 0x1C, 0x53, 0x56, 0x8B, 0x74, 0x24, 0x28};
// bhkBlendCollisionObject's vtable and its AddRotation child's (read: the
// node's collision object at +0xA8; fHeirGain +0x14, fVelGain +0x18).
constexpr UInt32 kBlendVtable = 0x00A9643C;
constexpr UInt32 kBlendAddRotationVtable = 0x00A96384;
constexpr UInt32 kNodeCollision = 0xA8;
constexpr UInt32 kBlendHeir = 0x14;
constexpr UInt32 kBlendVelocity = 0x18;
// The actor's value slots: GetActorValue_F +0x288, GameModActorValue
// (float) +0x2A4 (Actor::GameModActorValue 0x005E2BE0); the base value
// 0x005F1910. Fatigue is actor value 10.
constexpr UInt32 kGetValueSlot = 0x288;
constexpr UInt32 kGameModValueSlot = 0x2A4;
constexpr UInt32 kGetBaseValue = 0x005F1910;
constexpr UInt32 kFatigue = 10;

constexpr UInt8 kLockBytes[] = {0x56, 0x8B, 0xF1, 0x56};

constexpr UInt32 kBonesMost = 12;

struct Bone {
	UInt32 blend = 0;
	float own[2] = {1.0f, 1.0f};
	float left[2] = {1.0f, 1.0f};
};

struct Living {
	UInt32 actor = 0;
	const NiAVObject* root = nullptr;
	bool counted = false;
	bool held = false;
	bool parked = false;   // knocked down while counted in: out once they stand
	float sinceTouch = 0.0f;
	float back = -1.0f;    // seconds into the way back; below 0 not on it
	Bone bones[kBonesMost];
	UInt32 boneCount = 0;
};

struct Memory {
	Living living[kLivingBodiesMost];
	bool verified = false;
	bool checked = false;
	UInt32 lines = 80;
};

Memory& Mem() {
	static Memory s_memory;
	return s_memory;
}

UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }
float& Gain(UInt32 blend, UInt32 offset) { return *reinterpret_cast<float*>(blend + offset); }

struct HavokLock {
	using LockFn = void(__thiscall*)(void* lock);
	HavokLock() { reinterpret_cast<LockFn>(kHavokLockEnter)(reinterpret_cast<void*>(kHavokLock)); }
	~HavokLock() { reinterpret_cast<LockFn>(kHavokLockLeave)(reinterpret_cast<void*>(kHavokLock)); }
};

UInt32 BlendOf(const NiAVObject* node) {
	if (node == nullptr) {
		return 0;
	}
	const UInt32 blend = Read(reinterpret_cast<UInt32>(node) + kNodeCollision);
	if (!mem::LooksLikeObjectAddress(blend)) {
		return 0;
	}
	const UInt32 vtable = Read(blend);
	return vtable == kBlendVtable || vtable == kBlendAddRotationVtable ? blend : 0;
}

void Count(const Living& l, bool in) {
	using AdjustFn = bool(__cdecl*)(const NiAVObject* object, bool increment, bool recurse, bool force);
	reinterpret_cast<AdjustFn>(kAdjustForceAdd)(l.root, in, true, true);
}

Living* Find(UInt32 actor) {
	for (Living& l : Mem().living) {
		if (l.actor == actor && actor != 0) {
			return &l;
		}
	}
	return nullptr;
}

Living* Free() {
	for (Living& l : Mem().living) {
		if (l.actor == 0) {
			return &l;
		}
	}
	return nullptr;
}

Bone* BoneFor(Living& l, UInt32 blend) {
	for (UInt32 i = 0; i < l.boneCount; ++i) {
		if (l.bones[i].blend == blend) {
			return &l.bones[i];
		}
	}
	if (l.boneCount >= kBonesMost) {
		return nullptr;
	}
	Bone& b = l.bones[l.boneCount++];
	b.blend = blend;
	b.own[0] = Gain(blend, kBlendHeir);
	b.own[1] = Gain(blend, kBlendVelocity);
	return &b;
}

void PutBack(Living& l) {
	for (UInt32 i = 0; i < l.boneCount; ++i) {
		Gain(l.bones[i].blend, kBlendHeir) = l.bones[i].own[0];
		Gain(l.bones[i].blend, kBlendVelocity) = l.bones[i].own[1];
	}
}

void Say(const Living& l, const char* what) {
	if (Mem().lines > 0) {
		--Mem().lines;
		OBVR_LOG("Living bodies: %08X - %s", *reinterpret_cast<const UInt32*>(l.actor + addr::kFormIdOffset), what);
	}
}

// Still the one softened: alive, its skeleton the same. Dead or gone, the
// engine has them; nothing of theirs is written again.
bool StillThere(const Living& l) {
	if (!mem::LooksLikeObjectAddress(l.actor) || Read(l.actor + addr::kRefNiNodeOffset) != reinterpret_cast<UInt32>(l.root) ||
	    ActorKnockState(reinterpret_cast<void*>(l.actor)) < 0) {
		return false;
	}
	return ActorBoneNode(l.actor, reinterpret_cast<UInt32>(l.root), kBoneSpine2) != nullptr;
}

// One step of the way back; true when they are back and counted out.
bool StepBack(Living& l, float dt) {
	if (l.back < 0.0f) {
		return false;
	}
	l.back += dt;
	for (UInt32 i = 0; i < l.boneCount; ++i) {
		Bone& b = l.bones[i];
		Gain(b.blend, kBlendHeir) = BlendBackGain(b.left[0], b.own[0], l.back, false);
		Gain(b.blend, kBlendVelocity) = BlendBackGain(b.left[1], b.own[1], l.back, true);
	}
	if (l.back < kBlendBackSeconds + dt) {
		return false;  // a frame at the own gains first: the bodies keyframed again before they leave
	}
	Count(l, false);
	Say(l, "back to the animation, the bodies out of the world");
	return true;
}

void StartBack(Living& l) {
	if (l.back >= 0.0f) {
		return;
	}
	l.back = 0.0f;
	for (UInt32 i = 0; i < l.boneCount; ++i) {
		l.bones[i].left[0] = Gain(l.bones[i].blend, kBlendHeir);
		l.bones[i].left[1] = Gain(l.bones[i].blend, kBlendVelocity);
	}
}

}  // namespace

SkeletonBones BladeSkeletonBones() {
	SkeletonBones b;
	b.head = kBoneHead;
	b.spine2 = kBoneSpine2;
	b.spine1 = kBoneSpine1;
	b.upperArm[0] = kBoneLUpperArm;
	b.upperArm[1] = kBoneRUpperArm;
	b.forearm[0] = kBoneLForearm;
	b.forearm[1] = kBoneRForearm;
	b.hand[0] = kBoneLHand;
	b.hand[1] = kBoneRHand;
	b.thigh[0] = kBoneLThigh;
	b.thigh[1] = kBoneRThigh;
	b.calf[0] = kBoneLCalf;
	b.calf[1] = kBoneRCalf;
	b.foot[0] = kBoneLFoot;
	b.foot[1] = kBoneRFoot;
	return b;
}

bool VerifyLivingBodies() {
	if (!Mem().checked) {
		Mem().checked = true;
		Mem().verified = mem::Verify(kAdjustForceAdd, kAdjustForceAddBytes, sizeof(kAdjustForceAddBytes)) &&
		             mem::Verify(kHavokLockEnter, kLockBytes, sizeof(kLockBytes));
		if (!Mem().verified) {
			OBVR_LOG("Living bodies: the force-add function or the Havok lock is not the bytes read - the living stay "
			         "animated only");
		} else {
			InstallWeaponBodyRelease();  // before the first weapon body is counted in: none left behind to hang from
		}
	}
	return Mem().verified;
}

bool SoftenLivingBones(UInt32 actor, const NiAVObject* root, const LimbGainSet& gains, bool held) {
	if (!VerifyLivingBodies() || root == nullptr || gains.count == 0) {
		return false;
	}
	Living* l = Find(actor);
	if (l != nullptr && l->root != root) {
		*l = Living{};  // a new skeleton (a reload): the old one's bodies went with it
		l = nullptr;
	}
	if (l != nullptr && l->parked) {
		return false;  // down: the engine's
	}
	HavokLock lock;
	if (l == nullptr) {
		l = Free();
		if (l == nullptr) {
			return false;
		}
		l->actor = actor;
		l->root = root;
		Count(*l, true);
		l->counted = true;
		Say(*l, held ? "held - the bodies into the world" : "touched - the bodies into the world");
	}
	l->back = -1.0f;
	l->held = l->held || held;
	l->sinceTouch = 0.0f;
	UInt32 set = 0;
	for (UInt32 i = 0; i < gains.count; ++i) {
		const UInt32 blend = BlendOf(ActorBoneNode(actor, reinterpret_cast<UInt32>(root), gains.bone[i].bone));
		Bone* const b = blend != 0 ? BoneFor(*l, blend) : nullptr;
		if (b == nullptr) {
			continue;
		}
		// A held limb stays as loose as the hold made it under a touch.
		const float heir = gains.bone[i].heir;
		if (held || heir < Gain(blend, kBlendHeir) || l->back >= 0.0f || !l->held) {
			Gain(blend, kBlendHeir) = heir;
			Gain(blend, kBlendVelocity) = gains.bone[i].velocity;
		}
		++set;
	}
	return set > 0;
}

void LetLivingBodiesGo(UInt32 actor) {
	Living* const l = Find(actor);
	if (l != nullptr) {
		l->held = false;
		l->sinceTouch = 0.0f;
		HavokLock lock;
		StartBack(*l);
	}
}

bool LivingBodiesHave(UInt32 actor) { return Find(actor) != nullptr; }

void StepLivingBodies(float dtSeconds, bool mark) {
	bool any = false;
	for (const Living& l : Mem().living) {
		any = any || l.actor != 0;
	}
	if (!any) {
		return;
	}
	HavokLock lock;
	for (Living& l : Mem().living) {
		if (l.actor == 0) {
			continue;
		}
		if (!StillThere(l)) {
			Say(l, "dead or gone - the engine's now");
			l = Living{};
			continue;
		}
		const SInt32 knock = ActorKnockState(reinterpret_cast<void*>(l.actor));
		if (knock != 0) {
			if (!l.parked) {
				Say(l, "down - the ragdoll is the engine's; counted out once they stand");
			}
			l.parked = true;
			l.held = false;
			continue;
		}
		if (l.parked) {
			Count(l, false);
			Say(l, "stood up - the bodies out of the world");
			l = Living{};
			continue;
		}
		l.sinceTouch += dtSeconds;
		if (!l.held && l.sinceTouch >= kTouchSettleSeconds) {
			StartBack(l);
		}
		if (mark && Mem().lines > 0) {
			--Mem().lines;
			OBVR_LOG("Living bodies: at the mark - %08X %s, %u bones softened, %.2f s since a touch",
			         *reinterpret_cast<const UInt32*>(l.actor + addr::kFormIdOffset),
			         l.held ? "held" : l.back >= 0.0f ? "easing back" : "touched", l.boneCount,
			         static_cast<double>(l.sinceTouch));
		}
		if (StepBack(l, dtSeconds)) {
			l = Living{};
		}
	}
}

void ReleaseAllLivingBodies() {
	bool any = false;
	for (const Living& l : Mem().living) {
		any = any || l.actor != 0;
	}
	if (!any) {
		return;
	}
	HavokLock lock;
	for (Living& l : Mem().living) {
		if (l.actor != 0 && !l.parked && StillThere(l)) {
			PutBack(l);
			Count(l, false);
		}
		l = Living{};
	}
}

bool ReadActorFatigue(UInt32 actor, float& now, float& base) {
	if (!mem::LooksLikeObjectAddress(actor) || !mem::LooksLikeObjectAddress(Read(actor))) {
		return false;
	}
	const UInt32 slot = Read(Read(actor) + kGetValueSlot);
	if (!mem::LooksLikeObjectAddress(slot)) {
		return false;
	}
	using GetFn = float(__thiscall*)(void* actor, UInt32 av);
	using GetBaseFn = SInt32(__thiscall*)(void* actor, UInt32 av);
	now = reinterpret_cast<GetFn>(slot)(reinterpret_cast<void*>(actor), kFatigue);
	base = static_cast<float>(reinterpret_cast<GetBaseFn>(kGetBaseValue)(reinterpret_cast<void*>(actor), kFatigue));
	return now == now && base > 0.0f;
}

void DrainActorFatigue(UInt32 actor, float amount) {
	if (!(amount > 0.0f) || !mem::LooksLikeObjectAddress(actor)) {
		return;
	}
	const UInt32 slot = Read(Read(actor) + kGameModValueSlot);
	if (!mem::LooksLikeObjectAddress(slot)) {
		return;
	}
	using ModFn = void(__fastcall*)(void* actor, void* edx, UInt32 av, float change, UInt32 attacker);
	reinterpret_cast<ModFn>(slot)(reinterpret_cast<void*>(actor), nullptr, kFatigue, -amount, Read(addr::kPlayerPointer));
}

}  // namespace obvr::game
