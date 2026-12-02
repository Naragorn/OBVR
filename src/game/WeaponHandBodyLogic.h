#pragma once

// Which body the weapon hand has (game/HandBodies.h, game/WorldPush.h): the
// blade's, or the hand's. Pure, covered by weapon_hand_body_test.
//
// The tester's report of 2026-11-28 (OBVR 0.3.0 beta 9, Quest 2): with the
// fists up and the slot empty, a 60-unit invisible blade on the bare hand
// cleared tables from a few feet away. Read in the code on 2026-11-29: the
// weapon hand took the blade's body whenever game::MeleeInHand said yes - and
// it says yes for the fists, since an empty slot is weapon type None and None
// counts as swung (MeleeHit.h WeaponIsSwung, MeleeHits.cpp MeleeInHand). The
// empty "Weapon" node has no bound (Nadi's log of 2026-11-28 23:07, line
// 1679: "bound 0.0 round"), so the blade's length fell back to 60 units
// (WorldPush.h, then) and the body was a 60-unit capsule from the grip. The
// same fallback stood in for a real weapon in the frames after a draw before
// its model was under the node (that log: 6 of its 8 builds of the 60-unit
// body, each replaced by the weapon's own a few frames later).
//
// So the blade's body only for a weapon in the slot whose model is drawn
// (its bound read); the hand's body otherwise:
// - nothing drawn, or a weapon sheathed: the hand;
// - the fists up (no weapon in the slot): the hand - a fist is a hand. Its
//   blows are OBVR's own hit test (game/MeleeHits, a fist's 12 units), never
//   the body, so they land as before;
// - a weapon drawn whose model is not drawn yet: the hand, until it is - the
//   body follows what is seen, never a stand-in of a guessed length.
// The hand's body is the one an empty hand has: from the drawn wrist and
// middle finger bones (HandSpanFromBones), 2.5 units round.

#include "core/Types.h"
#include "game/HandBodyLogic.h"
#include "game/WorldPush.h"

namespace obvr::game {

// What is read of the weapon hand each frame.
struct WeaponHandFacts {
	bool swungDrawn = false;   // game::MeleeInHand: a blade, a blunt weapon or the fists, drawn
	UInt32 weaponForm = 0;     // the equipped weapon's form id (EquippedWeaponFormId); 0: none, the fists
	bool nodeFound = false;    // the first-person "Weapon" node
	float boundRadius = 0.0f;  // its world bound's radius, game units
};

enum class WeaponHandKind : UInt8 { Hand, Blade };
// Why, for the log.
enum class WeaponHandWhy : UInt8 { NothingDrawn, Fists, BladeNotDrawnYet, Blade };

struct WeaponHandBody {
	WeaponHandKind kind = WeaponHandKind::Hand;
	WeaponHandWhy why = WeaponHandWhy::NothingDrawn;
	float bladeUnits = 0.0f;  // the blade's length; 0 for the hand
	UInt32 weaponForm = 0;    // the weapon the blade is
};

inline WeaponHandBody WeaponHandBodyFor(const WeaponHandFacts& f) {
	WeaponHandBody b;
	if (!f.swungDrawn) {
		return b;
	}
	if (f.weaponForm == 0) {
		b.why = WeaponHandWhy::Fists;
		return b;
	}
	float length = 0.0f;
	if (!f.nodeFound || !BladeLengthFromBound(f.boundRadius, length)) {
		b.why = WeaponHandWhy::BladeNotDrawnYet;
		return b;
	}
	b.kind = WeaponHandKind::Blade;
	b.why = WeaponHandWhy::Blade;
	b.bladeUnits = length;
	b.weaponForm = f.weaponForm;
	return b;
}

// Whether the weapon body that was built is not this weapon's: another weapon
// (even of the same length - a mace's body is no sword's), or the same one
// whose blade reads another length.
inline bool BladeBodyStale(UInt32 builtForm, float builtUnits, UInt32 nowForm, float nowUnits) {
	return builtForm != nowForm || BladeNeedsRebuild(builtUnits, nowUnits);
}

inline const char* WeaponHandWhyName(WeaponHandWhy why) {
	switch (why) {
	case WeaponHandWhy::Fists:
		return "the hand's - the fists up, no weapon in the slot";
	case WeaponHandWhy::BladeNotDrawnYet:
		return "the hand's - the weapon drawn, its model not under the hand yet";
	case WeaponHandWhy::Blade:
		return "the blade's";
	default:
		return "the hand's - nothing drawn";
	}
}

}  // namespace obvr::game
