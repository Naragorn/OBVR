#pragma once

// The direction of a power attack, from the hand's way through the swing
// (the tester, 2026-09-29: "die entsprechende richtung die man macht können
// wir dann an oblivion übergeben"). The engine keys its power attacks'
// effects on the attacker's attack animation group (AttackHandling reads the
// low byte of AnimData+0x42 at 0x005FF355 and 0x0060028E): the damage bonus
// by mastery (0x00546BA0), knockdown on a backward one (Expert), paralysis
// on a forward one (Master), disarm on a side one (Journeyman, 0x005FC090).
//
// In VR the direction is the blow's own, not the walk's (the tester,
// 2026-09-29: "powerattacks brauchen in full vr mode keine bewegungsrichtung
// mehr. stattdessen einfach die schlagrichtung"; a pull back to the body
// was "dumm und nicht machbar in VR"):
// - chopping down: standing (the damage bonus);
// - striking up from below: the engine's backward one (knockdown);
// - slashing across, left or right: sideways (disarm);
// - thrusting ahead: forward (paralysis);
// - a hand pulled back towards the body is no blow's direction: standing.
//
// A thrust is a power attack from a much shorter way than a slash
// (vr::PowerMetresFor: 0.6 m against 1.5 m), so what counts as one decides
// how often a swing becomes a power attack. Until 2026-12-04 any way whose
// part ahead beat its part across was a thrust, and the slashes and chops
// that arc out in front and end ahead of the body met that past 0.6 m of
// their path: nearly every natural swing became a forward power attack, with
// its yell (the game's fCombatSpeakPowerAttackChance is 1.0 in Oblivion.esm),
// the power damage and, at Master, paralysis (a public tester, 2026-12-04:
// "whenever I swing my weapon, my character makes that yelling noise every
// time as if I am doing a heavy swing"; 2026-10-25's note already had
// "thrusts" of 1.46 m, which no arm reaches). A thrust is now a way that
// goes ahead clearly more than across or up and down (kThrustLead), along a
// nearly straight path (kThrustStraightness: the way over the path the hand
// travelled). Anything else that ends ahead is the slash or chop it is, by
// its larger part across or vertical, and needs the swing's length.
//
// `way` is the hand's travel since the swing began, in the head's frame
// (x right, y forward, z up); `pathMetres` the length of the path it took
// (SwingDetector::metres), 0 or less for "not known" - then only the lead
// counts. Pure; covered by power_swing_direction_test.

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::vr {

enum class PowerDirection : UInt8 { Standing, Forward, Back, Left, Right };

// How much more the way goes ahead than its larger part across or vertical
// for a thrust, and how straight its path is at least. Guesses [G], from
// the geometry of an arm's reach, not measured: tune by the swing log's
// "straight" (camera/CameraHook.cpp).
inline constexpr float kThrustLead = 1.5f;
inline constexpr float kThrustStraightness = 0.8f;

// The way's length over the path's: 1 a straight line, less the more it
// curved; -1 without a path.
inline float WayStraightness(const NiPoint3& way, float pathMetres) {
	if (!(pathMetres > 0.0f)) {
		return -1.0f;
	}
	return math::Sqrt(way.x * way.x + way.y * way.y + way.z * way.z) / pathMetres;
}

inline PowerDirection ClassifyPowerSwing(const NiPoint3& way, float pathMetres = 0.0f) {
	const float across = math::Sqrt(way.x * way.x + way.y * way.y);
	const float up = way.z < 0.0f ? -way.z : way.z;
	if (!(across > 0.0f) || up >= 1.2f * across) {
		// Mostly up or down: a chop down, or a blow up from below.
		return way.z > 0.0f ? PowerDirection::Back : PowerDirection::Standing;
	}
	const float side = way.x < 0.0f ? -way.x : way.x;
	const float ahead = way.y < 0.0f ? -way.y : way.y;
	if (ahead >= side) {
		if (way.y < 0.0f) {
			return PowerDirection::Standing;  // pulled back to the body
		}
		const float larger = side > up ? side : up;
		const float straightness = WayStraightness(way, pathMetres);
		const bool straight = straightness < 0.0f || straightness >= kThrustStraightness;
		if (ahead >= kThrustLead * larger && straight) {
			return PowerDirection::Forward;
		}
		// A slash or a chop that ends ahead: its larger other part names it.
		if (up >= side) {
			return way.z > 0.0f ? PowerDirection::Back : PowerDirection::Standing;
		}
	}
	return way.x >= 0.0f ? PowerDirection::Right : PowerDirection::Left;
}

}  // namespace obvr::vr
