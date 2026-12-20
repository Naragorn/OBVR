#pragma once

// The living as bodies (docs/physical-combat-spec.md, "The living as
// bodies"; Nadi, 2026-12-10: physics on the living "wie in Chasms Oblivion",
// "go mit dem kompletten rest"). [Hands] LivingPhysics.
//
// The engine's own blend between animation and ragdoll does the physics
// (BSHavok/bhkBlendCollisionObject, read in tes4decomp-public and measured
// in limb-probe.txt and limb-probe-alive.txt on 2026-12-10): each bone of
// skeleton.nif carries a Havok body and two gains. Heir 1 and velocity 1:
// the body follows the animated bone (keyframed). Heir 0 and velocity 0:
// the body is dynamic and the bone is drawn where the body is - that limb
// hangs on its joint from the still animated body. Between: the bone keeps
// its animated place, turned part of the way to the body, and the body is
// driven towards the animation by the velocity gain - a spring that
// overshoots. The bodies of someone standing are out of the world; the
// engine's force-add count (bhkWorld::AdjustForceAddCount) puts them in.
//
// Two things use it:
// - The hold. The off hand's grip closed on someone standing takes the part
//   it closed on: that limb (an arm, a leg) Havok's, the chest partly, the
//   rest of them animated and fighting on. The part is pulled after the hand
//   with the hand's pull (GrappleLogic.h's budget). Lifted by the head, the
//   neck or the torso, yanked away, or let go of fast, they go down into the
//   ragdoll hold GrappleLogic.h already has. Pulled along the ground they are
//   moved after the hand. A hand on the throat squeezes their fatigue away
//   until the game knocks them out.
// - The touch. A hand or the blade at someone standing softens the bones
//   about the touch; the hands' and the weapon's own Havok bodies
//   (HandBodies.h) push them, and they spring back. The head is the
//   prototype's spring (BodyGiveLogic.h), drawn after the head tracking.
//
// Pure; living_hold_test.

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/BodyPart.h"
#include "game/NiMath.h"

namespace obvr::game {

// The bones that take part, by the skeleton's own order as BladeContactLogic
// keeps them (kBoneHead ...); the values match BladeBone, which is what the
// caller passes on.
struct LimbGains {
	UInt32 bone = 0;
	float heir = 1.0f;
	float velocity = 1.0f;
};

inline constexpr UInt32 kLimbGainsMost = 6;

struct LimbGainSet {
	LimbGains bone[kLimbGainsMost];
	UInt32 count = 0;
	void Add(UInt32 b, float heir, float velocity) {
		if (count < kLimbGainsMost) {
			bone[count++] = LimbGains{b, heir, velocity};
		}
	}
};

// The gains of a touch (Chasm's VR Oblivion's numbers, which its playtests
// settled on, docs/design/npcs.md; ours to tune in the headset): an arm
// hangs loose, the spine is firm, a leg the body stands on stiff.
inline constexpr float kTouchLooseHeir = 0.2f;
inline constexpr float kTouchLooseVelocity = 0.1f;
inline constexpr float kTouchFirmHeir = 0.5f;
inline constexpr float kTouchFirmVelocity = 0.3f;
inline constexpr float kTouchStiffHeir = 0.7f;
inline constexpr float kTouchStiffVelocity = 0.5f;
// The chest while a limb is held: the body leans after the pull, softly.
inline constexpr float kHoldChestHeir = 0.5f;
inline constexpr float kHoldChestVelocity = 1.0f;

// The skeleton's bones as the caller numbers them (BladeContactLogic.h's
// BladeBone order), passed in so this stays free of the engine's headers.
struct SkeletonBones {
	UInt32 head, spine2, spine1, upperArm[2], forearm[2], hand[2], thigh[2], calf[2], foot[2];
};

// Arm 0 left, 1 right; leg the same.
inline int ArmOf(BodyPart p) { return p == BodyPart::LeftArm ? 0 : p == BodyPart::RightArm ? 1 : -1; }
inline int LegOf(BodyPart p) { return p == BodyPart::LeftLeg ? 0 : p == BodyPart::RightLeg ? 1 : -1; }

// The bones a hold takes: the limb's own all Havok's, the chest leaning
// after it; held by the torso, the head or the neck, the chest alone leans.
inline LimbGainSet HoldGainsFor(BodyPart part, const SkeletonBones& b) {
	LimbGainSet s;
	const int arm = ArmOf(part);
	const int leg = LegOf(part);
	if (arm >= 0) {
		s.Add(b.upperArm[arm], 0.0f, 0.0f);
		s.Add(b.forearm[arm], 0.0f, 0.0f);
		s.Add(b.hand[arm], 0.0f, 0.0f);
		s.Add(b.spine2, kHoldChestHeir, kHoldChestVelocity);
	} else if (leg >= 0) {
		s.Add(b.thigh[leg], 0.0f, 0.0f);
		s.Add(b.calf[leg], 0.0f, 0.0f);
		s.Add(b.foot[leg], 0.0f, 0.0f);
	} else if (part == BodyPart::Torso || part == BodyPart::Head || part == BodyPart::Neck) {
		s.Add(b.spine2, kHoldChestHeir, kHoldChestVelocity);
		s.Add(b.spine1, kHoldChestHeir, kHoldChestVelocity);
	}
	return s;
}

// The bones a touch softens. The head is not among them: the head tracking
// turns a head back within frames (Chasm's playtests 2 to 6), so the head
// gives by the prototype's spring, written after it.
inline LimbGainSet TouchGainsFor(BodyPart part, const SkeletonBones& b, bool fighting = false) {
	LimbGainSet s;
	const int arm = ArmOf(part);
	const int leg = LegOf(part);
	// Keep the attack and block animation in charge of the weapon, even on a chest hit.
	if (arm >= 0 && !fighting) {
		s.Add(b.upperArm[arm], kTouchLooseHeir, kTouchLooseVelocity);
		s.Add(b.forearm[arm], kTouchLooseHeir, kTouchLooseVelocity);
		s.Add(b.hand[arm], kTouchLooseHeir, kTouchLooseVelocity);
	} else if (leg >= 0) {
		s.Add(b.thigh[leg], kTouchStiffHeir, kTouchStiffVelocity);
		s.Add(b.calf[leg], kTouchStiffHeir, kTouchStiffVelocity);
		s.Add(b.foot[leg], kTouchStiffHeir, kTouchStiffVelocity);
	} else if (part == BodyPart::Torso) {
		s.Add(b.spine1, kTouchFirmHeir, kTouchFirmVelocity);
		s.Add(b.spine2, kTouchFirmHeir, kTouchFirmVelocity);
		for (int side = 0; !fighting && side < 2; ++side) {
			s.Add(b.upperArm[side], kTouchLooseHeir, kTouchLooseVelocity);
			s.Add(b.forearm[side], kTouchLooseHeir, kTouchLooseVelocity);
		}
	}
	return s;
}

// ------------------------------------------------------------- easing back
//
// Let go (or untouched for kTouchSettleSeconds), the gains go back from what
// they were left at to the bone's own over kBlendBackSeconds; then the bodies
// leave the world.
inline constexpr float kBlendBackSeconds = 0.4f;
inline constexpr float kTouchSettleSeconds = 1.5f;
// The velocity gain never under this on the way back: at 0 the body would
// keep its own motion and never be driven home.
inline constexpr float kBlendBackLeastVelocity = 0.05f;

inline float BlendBackGain(float left, float own, float seconds, bool velocity) {
	const float k = seconds >= kBlendBackSeconds ? 1.0f : seconds <= 0.0f ? 0.0f : seconds / kBlendBackSeconds;
	const float g = left + (own - left) * k;
	return velocity && k < 1.0f && g < kBlendBackLeastVelocity ? kBlendBackLeastVelocity : g;
}

// ------------------------------------------------------------------ the hold

// Game units: 70 a metre (Oblivion's), so Chasm's centimetres convert.
inline constexpr float kLiftUnits = 8.4f;           // 12 cm up from where the hand took hold
inline constexpr float kLiftSeconds = 0.12f;        // ... held that long
inline constexpr float kYankUnits = 38.5f;          // 55 cm between the hand and the part held
inline constexpr float kTripUnits = 24.5f;          // 35 cm for a leg
inline constexpr float kThrowDownMetresPerSecond = 2.5f;  // let go this fast, they go down and fly
inline constexpr float kDragStartUnits = 8.4f;      // 12 cm across the ground: they are moved after the hand
inline constexpr float kDragPerUnit = 6.0f;         // a second's move per unit beyond
inline constexpr float kDragMostUnitsPerSecond = 175.0f;  // 2.5 m/s
// The throat squeezed: a full fatigue gone in this long at Strength 50,
// faster for the stronger (Chasm: 6 s; the Strength's share is ours).
inline constexpr float kChokeSeconds = 6.0f;
inline constexpr float kChokeStrengthAt = 50.0f;
// Held longer than this (or the GrabHoldSeconds of the old hold, the longer
// of the two for the throat) they pull free.
inline constexpr float kChokeHoldShare = 2.0f;
// The strain felt: from this far between the hand and the part held, full
// at kStrainFullUnits.
inline constexpr float kStrainFromUnits = 2.8f;   // 4 cm
inline constexpr float kStrainFullUnits = 21.0f;  // 30 cm

// A hand on the torso at the height of the neck's bone is on the throat:
// the torso's capsules reach up to the neck, so a grip round a neck most
// often lands on them (living-hold-choke.txt, 2026-12-10: "by the torso",
// 3.5 units off it and 11.8 from the neck's bone - the torso is 10 units
// round). Chasm's: the torso's top 10 cm. Up to 7 units under the bone and
// 3 over it, within 16 across.
inline constexpr float kThroatBelowUnits = 7.0f;
inline constexpr float kThroatAboveUnits = 3.0f;
inline constexpr float kThroatAcrossUnits = 16.0f;

inline bool OnTheThroat(const NiPoint3& hand, const NiPoint3& neckBone) {
	const float up = hand.z - neckBone.z;
	const float dx = hand.x - neckBone.x;
	const float dy = hand.y - neckBone.y;
	return up >= -kThroatBelowUnits && up <= kThroatAboveUnits && dx * dx + dy * dy <= kThroatAcrossUnits * kThroatAcrossUnits;
}

inline bool PartLiftsThem(BodyPart p) { return p == BodyPart::Head || p == BodyPart::Neck || p == BodyPart::Torso; }
inline bool PartIsThroat(BodyPart p) { return p == BodyPart::Head || p == BodyPart::Neck; }

enum class LimbHoldEnd : UInt8 {
	None,
	LetGo,     // the grip opened slowly: the limb eased back
	BrokeFree, // held too long
	Lost,      // the hand far from the part and not fast: dropped
	Gone,      // down, dead, out of reach, or the setting off
	Lifted,    // lifted by the head, the neck or the torso: down into the ragdoll hold
	Yanked,    // pulled far from them: down into the ragdoll hold
	Thrown,    // let go fast: down, the part sent off with the hand
	ChokedOut, // the game knocked them out: the ragdoll hold by the head
};

inline const char* LimbHoldEndName(LimbHoldEnd e) {
	switch (e) {
	case LimbHoldEnd::LetGo: return "let go - the limb eases back to the animation";
	case LimbHoldEnd::BrokeFree: return "broke free";
	case LimbHoldEnd::Lost: return "lost";
	case LimbHoldEnd::Gone: return "gone - down, dead, out of reach, or the setting off";
	case LimbHoldEnd::Lifted: return "lifted off their feet";
	case LimbHoldEnd::Yanked: return "yanked off their feet";
	case LimbHoldEnd::Thrown: return "thrown down";
	case LimbHoldEnd::ChokedOut: return "choked out";
	default: return "held";
	}
}

// Whether an end takes them down into the ragdoll hold (GrappleLogic.h).
inline bool LimbHoldEndKnocks(LimbHoldEnd e) {
	return e == LimbHoldEnd::Lifted || e == LimbHoldEnd::Yanked || e == LimbHoldEnd::Thrown;
}

struct LimbHoldState {
	UInt32 actor = 0;
	BodyPart part = BodyPart::Column;
	bool fights = false;  // in combat at the take
	float seconds = 0.0f;
	float liftedFor = 0.0f;
	NiPoint3 offset{0.0f, 0.0f, 0.0f};  // the part's body from the hand at the take
	float handZAtTake = 0.0f;
	bool attacked = false;  // the game told once this hold
};

struct LimbHoldInput {
	bool allowed = false;  // the setting, the mode, the hand free, alive and standing
	bool grip = false;
	NiPoint3 hand{0.0f, 0.0f, 0.0f};
	NiPoint3 handVelocity{0.0f, 0.0f, 0.0f};  // m/s
	bool bodyValid = false;
	NiPoint3 bodyAt{0.0f, 0.0f, 0.0f};        // the held part's body
	SInt32 knockState = 0;                    // theirs now
	float holdSeconds = 4.0f;                 // GrabHoldSeconds as used
	float dtSeconds = 0.0f;
	float playerStrength = 50.0f;
	float theirFatigue = 0.0f;                // now; the choke's base
	float theirFatigueBase = 0.0f;            // the most it is
};

struct LimbHoldVerdict {
	LimbHoldEnd end = LimbHoldEnd::None;
	NiPoint3 driveTo{0.0f, 0.0f, 0.0f};  // where the part's body is pulled
	NiPoint3 drag{0.0f, 0.0f, 0.0f};     // units to move them across the ground this frame
	float gap = 0.0f;                    // the part's body from where the hand wants it, units
	float strain = 0.0f;                 // 0..1, the controller's rumble
	float fatigueDrain = 0.0f;           // fatigue to take from them this frame
	bool tellAttacked = false;           // the game's reaction to an attack, once (not a fighter's)
	NiPoint3 throwVelocity{0.0f, 0.0f, 0.0f};  // Thrown: m/s
	float speed = 0.0f;                  // the hand at an end, m/s
};

// Where the hand is drawn while it holds: on the part, at the point it took
// hold of (the part's body less the offset kept at the take), while that is
// within kDrawnOnPartUnits of the controller; further, the controller's own
// place - a hold that far apart is about to end anyway (yanked, lost).
inline constexpr float kDrawnOnPartUnits = 30.0f;

inline NiPoint3 DrawnHandAt(const LimbHoldState& s, const NiPoint3& controller, const NiPoint3& bodyAt, bool bodyValid) {
	if (!bodyValid) {
		return controller;
	}
	const NiPoint3 onPart = bodyAt - s.offset;
	const NiPoint3 d = onPart - controller;
	return d.LengthSquared() <= kDrawnOnPartUnits * kDrawnOnPartUnits ? onPart : controller;
}

inline float ChokeDrainPerSecond(float fatigueBase, float playerStrength) {
	if (!(fatigueBase > 0.0f)) {
		return 0.0f;
	}
	const float s = playerStrength > 10.0f ? (playerStrength < 200.0f ? playerStrength : 200.0f) : 10.0f;
	return fatigueBase / kChokeSeconds * (s / kChokeStrengthAt);
}

inline float StrainOf(float gapUnits) {
	if (!(gapUnits > kStrainFromUnits)) {
		return 0.0f;
	}
	const float k = (gapUnits - kStrainFromUnits) / (kStrainFullUnits - kStrainFromUnits);
	return k > 1.0f ? 1.0f : k;
}

// Begins a hold; the body's centre and the hand at the take.
inline void StartLimbHold(LimbHoldState& s, UInt32 actor, BodyPart part, bool fights, const NiPoint3& hand,
                          const NiPoint3& bodyAt) {
	s = LimbHoldState{};
	s.actor = actor;
	s.part = part;
	s.fights = fights;
	s.offset = bodyAt - hand;
	s.handZAtTake = hand.z;
}

inline LimbHoldVerdict StepLimbHold(LimbHoldState& s, const LimbHoldInput& in) {
	LimbHoldVerdict v;
	const float dt = in.dtSeconds > 0.0f ? in.dtSeconds : 0.0f;
	v.speed = math::Sqrt(in.handVelocity.LengthSquared());
	if (s.actor == 0) {
		return v;
	}
	if (!in.allowed || !in.bodyValid) {
		v.end = LimbHoldEnd::Gone;
	} else if (in.knockState != 0) {
		// Knocked out by the choke (or down by anything else): the ragdoll
		// hold takes them as they lie.
		v.end = PartIsThroat(s.part) ? LimbHoldEnd::ChokedOut : LimbHoldEnd::Gone;
	} else if (!in.grip) {
		v.end = v.speed >= kThrowDownMetresPerSecond ? LimbHoldEnd::Thrown : LimbHoldEnd::LetGo;
		v.throwVelocity = in.handVelocity;
	}
	if (v.end != LimbHoldEnd::None) {
		s.actor = 0;
		return v;
	}
	s.seconds += dt;
	const bool choking = PartIsThroat(s.part);
	const float most = in.holdSeconds * (choking ? kChokeHoldShare : 1.0f);
	v.driveTo = in.hand + s.offset;
	const NiPoint3 gap = v.driveTo - in.bodyAt;
	v.gap = math::Sqrt(gap.LengthSquared());
	const float across = math::Sqrt(gap.x * gap.x + gap.y * gap.y);
	v.strain = StrainOf(v.gap);
	s.liftedFor = PartLiftsThem(s.part) && in.hand.z - s.handZAtTake > kLiftUnits ? s.liftedFor + dt : 0.0f;
	const float yank = LegOf(s.part) >= 0 ? kTripUnits : kYankUnits;
	if (s.liftedFor >= kLiftSeconds) {
		v.end = LimbHoldEnd::Lifted;
	} else if (across > yank) {
		v.end = LimbHoldEnd::Yanked;
	} else if (s.seconds >= most) {
		v.end = LimbHoldEnd::BrokeFree;
	}
	if (v.end != LimbHoldEnd::None) {
		s.actor = 0;
		return v;
	}
	if (across > kDragStartUnits) {
		float step = (across - kDragStartUnits) * kDragPerUnit * dt;
		const float cap = kDragMostUnitsPerSecond * dt;
		step = step > cap ? cap : step;
		v.drag = NiPoint3{gap.x / across * step, gap.y / across * step, 0.0f};
	}
	if (choking) {
		v.fatigueDrain = ChokeDrainPerSecond(in.theirFatigueBase, in.playerStrength) * dt;
		// The game knocks out at nothing: taken a little below it, so it does.
		const float floor = -1.0f;
		if (in.theirFatigue - v.fatigueDrain < floor) {
			v.fatigueDrain = in.theirFatigue - floor > 0.0f ? in.theirFatigue - floor : 0.0f;
		}
	}
	if (!s.fights && !s.attacked && choking && s.seconds >= 0.5f) {
		s.attacked = true;
		v.tellAttacked = true;
	}
	return v;
}

// A take: whom the hand may hold this way. Standing (knock state 0) and
// alive; a fighter as the old hold takes them, or anyone not fighting while
// the lead and the hands' objects leave the grip alone, nearer to the body
// (`reachPeaceful`) than a fighter's reach - a grip near someone peaceful
// is more often meant for a thing beside them.
inline constexpr float kLivingReachPeacefulUnits = 6.0f;

inline bool LimbHoldTakes(bool setting, bool standing, bool fights, bool handBusy, float gapUnits, float reachFighter,
                          BodyPart part) {
	if (!setting || !standing || handBusy || part == BodyPart::Column) {
		return false;
	}
	return gapUnits <= (fights ? reachFighter : kLivingReachPeacefulUnits);
}

}  // namespace obvr::game
