#include "game/LimbPhysicsProbe.h"

#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/BladeBodies.h"
#include "game/BladeContactLogic.h"
#include "game/GameTypes.h"
#include "game/GrabPhysics.h"
#include "game/HandBodies.h"
#include "game/RagdollHold.h"
#include "game/Shove.h"

namespace obvr::game {
namespace {

// bhkWorld::AdjustForceAddCount(object, increment, recurse, force): counts
// the bone bodies of a tree into the world or out of it.
constexpr UInt32 kAdjustForceAdd = 0x0088CE30;
constexpr UInt8 kAdjustForceAddBytes[] = {0x83, 0xEC, 0x1C, 0x53, 0x56, 0x8B, 0x74, 0x24, 0x28};
// bhkBlendCollisionObject and its AddRotation child: the only classes whose
// gains are written.
constexpr UInt32 kBlendVtable = 0x00A9643C;
constexpr UInt32 kBlendAddRotationVtable = 0x00A96384;
constexpr UInt32 kNodeCollision = 0xA8;
constexpr UInt32 kBlendHeir = 0x14;
constexpr UInt32 kBlendVelocity = 0x18;

constexpr float kBackSeconds = 0.4f;
constexpr float kPullUpUnits = 40.0f;
constexpr float kPushUnitsPerSecond = 140.0f;  // 2 m/s
constexpr float kSayEverySeconds = 0.1f;

constexpr UInt32 kRightArm[3] = {kBoneRUpperArm, kBoneRForearm, kBoneRHand};
constexpr UInt32 kLeftArm[3] = {kBoneLUpperArm, kBoneLForearm, kBoneLHand};

struct Softened {
	UInt32 bone = 0;
	UInt32 blend = 0;
	float own[2] = {1.0f, 1.0f};   // the gains it had
	float left[2] = {1.0f, 1.0f};  // the gains it was let go with
};

struct Probe {
	UInt32 actor = 0;
	const NiAVObject* root = nullptr;
	bool in = false;
	Softened soft[6];
	UInt32 softCount = 0;
	bool pulling = false;
	RagdollPart part;
	RagdollDrive drive;
	NiPoint3 target{0.0f, 0.0f, 0.0f};
	float back = -1.0f;  // seconds into the way back, below 0: not on it
	float sinceSaid = 0.0f;
	UInt32 linesLeft = 400;
};

Probe& State() {
	static Probe s_probe;
	return s_probe;
}

UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }
float& Gain(UInt32 blend, UInt32 offset) { return *reinterpret_cast<float*>(blend + offset); }

struct HavokLock {
	using LockFn = void(__thiscall*)(void* lock);
	HavokLock() { reinterpret_cast<LockFn>(kHavokLockEnter)(reinterpret_cast<void*>(kHavokLock)); }
	~HavokLock() { reinterpret_cast<LockFn>(kHavokLockLeave)(reinterpret_cast<void*>(kHavokLock)); }
};

const NiAVObject* BoneOf(const Probe& p, UInt32 bone) {
	return ActorBoneNode(p.actor, reinterpret_cast<UInt32>(p.root), bone);
}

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

void BodiesInWorld(const Probe& p, bool in) {
	using AdjustFn = bool(__cdecl*)(const NiAVObject* object, bool increment, bool recurse, bool force);
	HavokLock lock;
	const bool done = reinterpret_cast<AdjustFn>(kAdjustForceAdd)(p.root, in, true, true);
	OBVR_LOG("Limb probe: the bone bodies counted %s the world (%s)", in ? "into" : "out of", done ? "done" : "REFUSED");
}

void Soften(Probe& p, const UInt32 (&bones)[3], float heir, float velocity) {
	HavokLock lock;
	for (UInt32 bone : bones) {
		const UInt32 blend = BlendOf(BoneOf(p, bone));
		if (blend == 0 || p.softCount >= 6) {
			OBVR_LOG("Limb probe: bone %u has NO BLEND OBJECT", bone);
			continue;
		}
		Softened& s = p.soft[p.softCount++];
		s.bone = bone;
		s.blend = blend;
		s.own[0] = Gain(blend, kBlendHeir);
		s.own[1] = Gain(blend, kBlendVelocity);
		Gain(blend, kBlendHeir) = heir;
		Gain(blend, kBlendVelocity) = velocity;
		OBVR_LOG("Limb probe: bone %u from %.2f and %.2f to %.2f and %.2f", bone, static_cast<double>(s.own[0]),
		         static_cast<double>(s.own[1]), static_cast<double>(heir), static_cast<double>(velocity));
	}
}

void Take(Probe& p, const LimbProbeFrame& f) {
	LivingRef living[24];
	const UInt32 people = LivingNear(f.around, 200.0f, living, 24);
	const LivingRef* nearest = nullptr;
	for (UInt32 i = 0; i < people; ++i) {
		if (nearest == nullptr ||
		    (living[i].centre - f.around).LengthSquared() < (nearest->centre - f.around).LengthSquared()) {
			nearest = &living[i];
		}
	}
	if (nearest == nullptr) {
		OBVR_LOG("Limb probe: NOBODY NEAR");
		return;
	}
	const UInt32 lines = p.linesLeft;
	p = Probe{};
	p.linesLeft = lines;
	p.actor = nearest->actor;
	p.root = nearest->root;
	BodiesInWorld(p, true);
	p.in = true;
}

bool FindPart(const Probe& p, BodyPart part, UInt32 handBone, RagdollPart& out) {
	const NiAVObject* const hand = BoneOf(p, handBone);
	const char* why = "no hand bone";
	if (hand == nullptr || !FindRagdollPart(p.actor, part, hand->worldTransform.pos, out, &why)) {
		OBVR_LOG("Limb probe: NO PART TO MOVE - %s", why);
		return false;
	}
	return true;
}

void StartPull(Probe& p) {
	UInt32 type = 0;
	NiPoint3 centre;
	if (FindPart(p, BodyPart::RightArm, kBoneRHand, p.part) && ReadRagdollPart(p.part, centre, type)) {
		p.drive = RagdollDrive{};
		p.target = centre + NiPoint3{0.0f, 0.0f, kPullUpUnits};
		p.pulling = true;
		OBVR_LOG("Limb probe: the pull on bone %u (motion type %u) from %.1f %.1f %.1f, %.0f units up", p.part.bone, type,
		         static_cast<double>(centre.x), static_cast<double>(centre.y), static_cast<double>(centre.z),
		         static_cast<double>(kPullUpUnits));
	}
}

void PushOnce(const Probe& p) {
	RagdollPart part;
	if (FindPart(p, BodyPart::LeftArm, kBoneLForearm, part)) {
		HavokLock lock;
		const bool sent = ThrowRagdollPart(part, NiPoint3{0.0f, 0.0f, kPushUnitsPerSecond});
		OBVR_LOG("Limb probe: the left arm's bone %u pushed up (%s)", part.bone, sent ? "sent" : "NOT SENT");
	}
}

void OnMark(Probe& p, const LimbProbeFrame& f) {
	const auto is = [&f](const char* name) { return std::strcmp(f.mark, name) == 0; };
	if (is("limb-in")) {
		Take(p, f);
	} else if (!p.in) {
		return;
	} else if (is("limb-arm")) {
		Soften(p, kRightArm, 0.0f, 0.0f);
	} else if (is("limb-pull")) {
		StartPull(p);
	} else if (is("limb-drop")) {
		p.pulling = false;
	} else if (is("limb-soft")) {
		Soften(p, kLeftArm, 0.2f, 0.1f);
	} else if (is("limb-push")) {
		PushOnce(p);
	} else if (is("limb-back")) {
		p.pulling = false;
		p.back = 0.0f;
		for (UInt32 i = 0; i < p.softCount; ++i) {
			p.soft[i].left[0] = Gain(p.soft[i].blend, kBlendHeir);
			p.soft[i].left[1] = Gain(p.soft[i].blend, kBlendVelocity);
		}
	}
	p.sinceSaid = kSayEverySeconds;
}

// The gains on their way back to the animation's; the frame after they are
// there (the blend has turned the bodies keyframed again) the bodies go out.
void StepBack(Probe& p, float dt) {
	if (p.back >= kBackSeconds) {
		BodiesInWorld(p, false);
		p.in = false;
		p.back = -1.0f;
		return;
	}
	p.back += dt;
	const float k = p.back >= kBackSeconds ? 1.0f : p.back / kBackSeconds;
	HavokLock lock;
	for (UInt32 i = 0; i < p.softCount; ++i) {
		Softened& s = p.soft[i];
		Gain(s.blend, kBlendHeir) = k >= 1.0f ? s.own[0] : s.left[0] + (s.own[0] - s.left[0]) * k;
		Gain(s.blend, kBlendVelocity) = k >= 1.0f ? s.own[1] : s.left[1] + (s.own[1] - s.left[1]) * k;
	}
}

void Pull(Probe& p, float dt) {
	RagdollDriveReport report;
	const char* why = "";
	HavokLock lock;
	if (!DriveRagdollPart(p.part, p.target, dt, 0.0f, p.drive, report, &why)) {
		OBVR_LOG("Limb probe: THE PULL REFUSED - %s", why);
		p.pulling = false;
	}
}

// One bone: where it is drawn, its body's motion type, whether the body is
// in the world, and the gains.
void SayBone(const Probe& p, UInt32 bone, const char* name) {
	const NiAVObject* const node = BoneOf(p, bone);
	if (node == nullptr) {
		return;
	}
	const UInt32 blend = BlendOf(node);
	RagdollPart part{p.actor, bone, reinterpret_cast<UInt32>(node), HavokBodyOfNode(reinterpret_cast<UInt32>(node))};
	NiPoint3 at{0.0f, 0.0f, 0.0f};
	UInt32 type = 99;
	const bool read = ReadRagdollPart(part, at, type);
	const NiPoint3& n = node->worldTransform.pos;
	OBVR_LOG("Limb probe:   %s at %.1f %.1f %.1f, its body at %.1f %.1f %.1f, type %u, %s the world, gains %.2f %.2f", name,
	         static_cast<double>(n.x), static_cast<double>(n.y), static_cast<double>(n.z), static_cast<double>(at.x),
	         static_cast<double>(at.y), static_cast<double>(at.z), type,
	         read && Read(part.body + kBodyWorldOffset) != 0 ? "in" : "out of",
	         static_cast<double>(blend != 0 ? Gain(blend, kBlendHeir) : -1.0f),
	         static_cast<double>(blend != 0 ? Gain(blend, kBlendVelocity) : -1.0f));
}

void Say(Probe& p, const LimbProbeFrame& f) {
	p.sinceSaid += f.dtSeconds;
	if (p.linesLeft == 0 || p.sinceSaid < kSayEverySeconds) {
		return;
	}
	p.sinceSaid = 0.0f;
	--p.linesLeft;
	const NiPoint3& root = p.root->worldTransform.pos;
	OBVR_LOG("Limb probe: knock state %d, root %.1f %.1f %.1f%s", ActorKnockState(reinterpret_cast<void*>(p.actor)),
	         static_cast<double>(root.x), static_cast<double>(root.y), static_cast<double>(root.z), p.pulling ? ", pulled" : "");
	SayBone(p, kBoneRUpperArm, "right upper arm");
	SayBone(p, kBoneRForearm, "right forearm");
	SayBone(p, kBoneRHand, "right hand");
	SayBone(p, kBoneLForearm, "left forearm");
	SayBone(p, kBoneLHand, "left hand");
	SayBone(p, kBoneHead, "head");
	SayBone(p, kBoneSpine2, "chest");
}

// Still the one taken: in the walk of the living with the same skeleton.
bool StillThere(const Probe& p, const NiPoint3& around) {
	LivingRef living[24];
	const UInt32 people = LivingNear(around, 2000.0f, living, 24);
	for (UInt32 i = 0; i < people; ++i) {
		if (living[i].actor == p.actor && living[i].root == p.root) {
			return true;
		}
	}
	return false;
}

}  // namespace

void StepLimbProbe(const LimbProbeFrame& f) {
	if (!f.enabled) {
		return;
	}
	static const bool s_bytes =
		std::memcmp(reinterpret_cast<const void*>(kAdjustForceAdd), kAdjustForceAddBytes, sizeof(kAdjustForceAddBytes)) == 0;
	Probe& p = State();
	if (!s_bytes) {
		return;
	}
	if (p.actor != 0 && !StillThere(p, f.around)) {
		OBVR_LOG("Limb probe: THE ONE TAKEN IS GONE");
		p = Probe{};
	}
	if (f.mark != nullptr) {
		OnMark(p, f);
	}
	if (p.actor == 0) {
		return;
	}
	if (p.pulling) {
		Pull(p, f.dtSeconds);
	}
	if (p.back >= 0.0f) {
		StepBack(p, f.dtSeconds);
	}
	Say(p, f);
}

}  // namespace obvr::game
