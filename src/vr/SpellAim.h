#pragma once

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"
#include "vr/SpellCharge.h"

namespace obvr::vr {

// The spell from the casting hand (Nadi, 2026-10-28: "das projektil muss aus
// der casting hand (whl linke oder?) kommen statt irgendwo von rechts wie
// jetzt ... mit linker hand hochheben dann kommt das crosshair um zielen
// können und dann linke hand trigger drücken dann kommt das projektil aus der
// linken hand dahin wo das crosshair ist").
//
// The casting hand is the other hand - the left, or the right for a
// left-hander - the hand whose trigger holds the cast and whose palm carries
// the spell's hand effect (CameraHook PlaceMagicNodeAtCastingHand). With a
// spell that reaches a target ready:
//
//   * the crosshair: shown on that hand's ray while the hand is raised
//     (CastingHandRaised) or a cast is under way, and gone when it is let
//     down again;
//   * the aim: while a cast is under way the spell leaves along that hand's
//     ray (game/AimAtSource.h: the player's rotation swapped for the length
//     of the engine call that makes the projectile);
//   * the origin: the projectile starts at that hand's palm. The engine takes
//     a caster's start from the world position of its "magicNode"
//     (0x0069A060 reads [node+0x88..0x90] of the node the caster's virtual
//     +0x24, 0x005EDC40, finds by name in the first- or third-person
//     skeleton); game::SetSpellOrigin moves that node there for the call.
//     Any spell cast from the hand - a touch or self spell makes no
//     projectile, so it costs nothing there.

// The widest range among a spell's effects (the EffectItem's range: 0 self,
// 1 touch, 2 target - xOBSE GameMagicEffects.h). Unknown: not read.
enum class SpellReach : UInt8 { Unknown, Self, Touch, Target };

struct SpellAimSettings {
	bool enabled = true;                // [Hands] SpellFromCastingHand
	float raiseBelowEyesMetres = 0.45f;  // [Hands] SpellRaiseBelowEyesMetres
	float raiseAheadMetres = 0.15f;      // [Hands] SpellRaiseAheadMetres
	SpellChargeSettings charge;          // charged spells from the same hand (vr/SpellCharge.h)
};

// Whether the casting hand is held up to aim: no lower than belowEyesMetres
// under the eyes, and at least aheadMetres ahead of them along the view
// levelled to the horizon - looking down at the raised hand keeps it ahead.
// handFromEyes is the hand minus the eyes in the world, in metres, z up.
// `wasRaised`: the hand counted raised the frame before - then it stays
// raised until it is kSpellRaiseLetGoMetres past either line. Asked at the
// lines alone every frame, a hand resting at one blinked the spell's
// crosshair on and off (Nadi's OBVR.log of 2026-11-29, lines 4624-4625, and
// of 2026-11-28, lines 2120-2144; docs/flicker-inventory.md SCAN-7). It is
// raised at the lines themselves, as before.
inline constexpr float kSpellRaiseLetGoMetres = 0.05f;
inline bool CastingHandRaised(const NiPoint3& handFromEyes, const NiPoint3& viewForward, float belowEyesMetres,
                              float aheadMetres, bool wasRaised = false) {
	const float flatLength = math::Sqrt(viewForward.x * viewForward.x + viewForward.y * viewForward.y);
	if (!(flatLength > 1.0e-3f)) {
		return false;
	}
	const float ahead = (handFromEyes.x * viewForward.x + handFromEyes.y * viewForward.y) / flatLength;
	const float slack = wasRaised ? kSpellRaiseLetGoMetres : 0.0f;
	return ahead >= aheadMetres - slack && handFromEyes.z >= -(belowEyesMetres + slack);
}

// A hand's ray as the aim the source swap takes (game::AimSourcePose): the
// turn from the head's heading - the ray's heading less the head's, both laid
// flat in the world (the game's axes, x right, y forward, z up; the head's
// heading is its right axis laid flat, as HeadingOf reads it) - and the sine
// of its pitch in the world, positive up. Until 2026-11-20 the turn was read
// from the ray in the head's own frame (atan2(-x, y)): with the head looking
// down or tilted to the side the two differ - a ray 30 degrees to the right
// of a head looking 45 degrees down read 39, the error the bow's shot had
// (vr::LevelAim, controls-spec). False for a ray or a head with no heading,
// or a ray of no length.
inline bool AimAlong(const NiPoint3& headRight, const NiPoint3& world, float& yawTurn, float& sinPitch) {
	const float flat = world.x * world.x + world.y * world.y;
	const float headFlat = headRight.x * headRight.x + headRight.y * headRight.y;
	const float lengthSquared = world.LengthSquared();
	if (!(flat > 1.0e-6f) || !(headFlat > 1.0e-6f) || !(lengthSquared > 1.0e-6f)) {
		return false;
	}
	// The ray's own right axis (y, -x) against the head's: the cross and the
	// dot give the angle from one to the other, the short way round.
	yawTurn = math::Atan2(-headRight.x * world.x - headRight.y * world.y, headRight.x * world.y - headRight.y * world.x);
	float s = world.z / math::Sqrt(lengthSquared);
	if (s > 1.0f) {
		s = 1.0f;
	} else if (s < -1.0f) {
		s = -1.0f;
	}
	sinPitch = s;
	return true;
}

struct SpellAimInput {
	bool fullVr = false;
	bool firstPerson = false;
	bool menuUp = false;
	// The casting hand tracked, its ray and palm known this frame.
	bool castingHandValid = false;
	// The active spell's widest reach.
	SpellReach reach = SpellReach::Unknown;
	// The cast control held or its cast still under way (the cast window).
	bool castActive = false;
	// CastingHandRaised for the casting hand.
	bool raised = false;
};

struct SpellAimVerdict {
	bool crosshair = false;  // the crosshair on the casting hand's ray
	bool aim = false;        // the spell leaves along that ray
	// A touch spell's aim instead: from the eyes at the point just past
	// the palm (TouchReachPoint) - the engine finds its target by the
	// caster's heading and its reach from the caster (FindTouchTarget
	// 0x00699500: the hit cone 0x006131D0 and the distance 0x00612F50 to each
	// actor), so the heading has to point at what the hand reaches for.
	bool touchReach = false;
	bool origin = false;     // the projectile starts at that palm
	bool raised = false;     // the casting hand counted raised: CastingHandRaised's wasRaised next frame
};

// The aim and the origin only while a cast is under way: the swap and the
// node are read by every engine call around them, and a swing of the weapon
// hand with a target spell merely ready must keep its own heading.
inline SpellAimVerdict StepSpellAim(const SpellAimInput& in, const SpellAimSettings& s) {
	SpellAimVerdict v;
	if (!s.enabled || !in.fullVr || !in.firstPerson || in.menuUp || !in.castingHandValid) {
		return v;
	}
	const bool target = in.reach == SpellReach::Target;
	const bool touch = in.reach == SpellReach::Touch;
	v.raised = in.raised;
	v.crosshair = target && (in.raised || in.castActive);
	v.aim = (target || touch) && in.castActive;
	v.touchReach = touch && in.castActive;
	v.origin = in.castActive;
	return v;
}

// Where a touch spell is aimed: reachUnits past the palm along the hand's
// ray (any length), the palm itself for a ray of no length.
inline NiPoint3 TouchReachPoint(const NiPoint3& palm, const NiPoint3& ray, float reachUnits) {
	const float length = math::Sqrt(ray.LengthSquared());
	if (!(length > 1.0e-6f)) {
		return palm;
	}
	return palm + ray * (reachUnits / length);
}

// The crosshair's depth on an aim ray (the casting hand's laser, the arrow's
// line), from a pick along it: the ray starts startMetres along the aim and
// is lengthMetres long; a hit at `fraction` of it is that far plus the start,
// no nearer than minMetres. Nothing hit, the world not asked, or a fraction
// outside the ray: fallbackMetres, the fixed distance.
inline float AimRayDepthMetres(bool asked, bool hit, float fraction, float startMetres, float lengthMetres,
                               float fallbackMetres, float minMetres) {
	if (!asked || !hit || !(fraction >= 0.0f) || !(fraction <= 1.0f)) {
		return fallbackMetres;
	}
	const float depth = startMetres + fraction * lengthMetres;
	return depth < minMetres ? minMetres : depth;
}

}  // namespace obvr::vr
