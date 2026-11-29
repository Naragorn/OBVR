// Checks which body the weapon hand has (game/WeaponHandBodyLogic.h): the
// blade's only with a weapon in the hand whose model is drawn, the hand's
// otherwise - bare fists, nothing drawn, a weapon not drawn yet - and, frame
// by frame through fists up, a weapon drawn, sheathed and the fists down,
// that no frame has a weapon body of a weapon that is not there.
// The tester's report of 2026-11-28: bare fists had a 60-unit blade body.

#include <cmath>
#include <cstdio>

#include "game/WeaponHandBodyLogic.h"

using namespace obvr;
using namespace obvr::game;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

constexpr UInt32 kSword = 0x0002521F;   // the Silver Longsword of Nadi's log
constexpr UInt32 kMace = 0x562ABF77;    // the Iron Mace of the same log
constexpr float kSwordBound = 47.9f;    // 91 units of blade (1.9 x the bound)
constexpr float kMaceBound = 41.1f;     // 78 units

WeaponHandFacts Facts(bool swungDrawn, UInt32 form, bool nodeFound, float radius) {
	WeaponHandFacts f;
	f.swungDrawn = swungDrawn;
	f.weaponForm = form;
	f.nodeFound = nodeFound;
	f.boundRadius = radius;
	return f;
}

bool IsHand(const WeaponHandBody& b, WeaponHandWhy why) {
	return b.kind == WeaponHandKind::Hand && b.why == why && b.bladeUnits == 0.0f;
}

void TestStates() {
	std::printf("Each state of the weapon hand\n");
	Check(IsHand(WeaponHandBodyFor(Facts(false, 0, true, 0.0f)), WeaponHandWhy::NothingDrawn),
	      "an empty open hand, nothing drawn: the hand's body");
	Check(IsHand(WeaponHandBodyFor(Facts(false, kSword, true, kSwordBound)), WeaponHandWhy::NothingDrawn),
	      "a weapon equipped and sheathed: the hand's body");
	Check(IsHand(WeaponHandBodyFor(Facts(true, 0, true, 0.0f)), WeaponHandWhy::Fists),
	      "fists up, the slot empty, the weapon node empty: the hand's body, no 60-unit blade");
	Check(IsHand(WeaponHandBodyFor(Facts(true, 0, false, 0.0f)), WeaponHandWhy::Fists),
	      "fists up, no weapon node at all: the hand's body");
	Check(IsHand(WeaponHandBodyFor(Facts(true, 0, true, kSwordBound)), WeaponHandWhy::Fists),
	      "fists up while the weapon node still has the last weapon's bound: the hand's body");
	const WeaponHandBody sword = WeaponHandBodyFor(Facts(true, kSword, true, kSwordBound));
	Check(sword.kind == WeaponHandKind::Blade && sword.why == WeaponHandWhy::Blade &&
	          Near(sword.bladeUnits, 1.9f * kSwordBound) && sword.weaponForm == kSword,
	      "a weapon drawn, its model drawn: the blade's body, its length from the bound");
	Check(IsHand(WeaponHandBodyFor(Facts(true, kSword, true, 0.0f)), WeaponHandWhy::BladeNotDrawnYet),
	      "a weapon drawn, its model not drawn yet (the bound 0): the hand's body until it is");
	Check(IsHand(WeaponHandBodyFor(Facts(true, kSword, false, 0.0f)), WeaponHandWhy::BladeNotDrawnYet),
	      "a weapon drawn, no weapon node yet: the hand's body");
	Check(IsHand(WeaponHandBodyFor(Facts(true, kSword, true, 500.0f)), WeaponHandWhy::BladeNotDrawnYet),
	      "a weapon drawn whose bound cannot be a weapon: the hand's body, no stand-in blade");
	Check(IsHand(WeaponHandBodyFor(Facts(true, kSword, true, std::nanf(""))), WeaponHandWhy::BladeNotDrawnYet),
	      "a bound that is not a number: the hand's body");
	Check(IsHand(WeaponHandBodyFor(Facts(true, kSword, true, 5.0f)), WeaponHandWhy::BladeNotDrawnYet),
	      "a bound of 5 units, at the refused edge: the hand's body");
	const WeaponHandBody dagger = WeaponHandBodyFor(Facts(true, kSword, true, 5.5f));
	Check(dagger.kind == WeaponHandKind::Blade && Near(dagger.bladeUnits, 10.45f),
	      "a bound just past the edge: a short blade");
}

void TestStale() {
	std::printf("When the built weapon body is another weapon's\n");
	Check(!BladeBodyStale(kSword, 91.0f, kSword, 92.0f), "the same weapon, its bound wobbling: kept");
	Check(BladeBodyStale(kSword, 91.0f, kSword, 78.0f), "the same weapon a new length: made anew");
	Check(BladeBodyStale(kSword, 78.0f, kMace, 78.0f), "another weapon of the same length: made anew");
	Check(BladeBodyStale(kSword, 91.0f, kMace, 78.0f), "another weapon, another length: made anew");
}

// The weapon slot's body and the hand's, as game::StepHandBodies keeps them,
// over plain values: replaced when stale, then the lifecycle's action.
struct SimBody {
	bool made = false;
	bool inWorld = false;
	UInt32 form = 0;
	float units = 0.0f;
	UInt32 builds = 0;
};

constexpr UInt32 kWorld = 0x80C9C080;

void StepSim(SimBody& b, bool wanted, const WeaponHandBody* blade) {
	if (blade != nullptr && b.made && wanted && BladeBodyStale(b.form, b.units, blade->weaponForm, blade->bladeUnits)) {
		b = SimBody{0, 0, 0, 0.0f, b.builds};
	}
	HandBodyState s;
	s.wanted = wanted;
	s.made = b.made;
	s.bodyWorld = b.inWorld ? kWorld : 0;
	s.playerWorld = kWorld;
	switch (DecideHandBody(s)) {
	case HandBodyAction::Create:
		b.made = true;
		b.inWorld = true;
		++b.builds;
		if (blade != nullptr) {
			b.form = blade->weaponForm;
			b.units = blade->bladeUnits;
		}
		break;
	case HandBodyAction::Enter:
		b.inWorld = true;
		break;
	case HandBodyAction::Leave:
		b.inWorld = false;
		break;
	default:
		break;
	}
}

void TestFrameByFrame() {
	std::printf("Frame by frame: fists up, a weapon drawn, sheathed, fists up again, fists down\n");
	const WeaponHandFacts frames[] = {
		Facts(false, 0, true, 0.0f),               // 0 nothing drawn
		Facts(true, 0, true, 0.0f),                // 1 fists up
		Facts(true, 0, true, 0.0f),                // 2
		Facts(true, kSword, true, 0.0f),           // 3 the sword drawn, its model not yet
		Facts(true, kSword, true, kSwordBound),    // 4 its model drawn
		Facts(true, kSword, true, kSwordBound),    // 5
		Facts(true, kMace, true, 0.0f),            // 6 the mace in its place, its model not yet
		Facts(true, kMace, true, kMaceBound),      // 7 the mace drawn
		Facts(false, kMace, true, kMaceBound),     // 8 sheathed
		Facts(false, kSword, true, 0.0f),          // 9 the sword equipped, sheathed
		Facts(true, kSword, true, kSwordBound),    // 10 drawn
		Facts(true, 0, true, kSwordBound),         // 11 taken off for the fists, the bound stale
		Facts(true, 0, true, 0.0f),                // 12 fists up
		Facts(false, 0, true, 0.0f),               // 13 fists down
	};
	SimBody hand;
	SimBody weapon;
	UInt32 wrong = 0;
	UInt32 fistBlade = 0;
	UInt32 stand = 0;
	char line[160];
	for (UInt32 i = 0; i < sizeof(frames) / sizeof(frames[0]); ++i) {
		const WeaponHandBody now = WeaponHandBodyFor(frames[i]);
		const bool blade = now.kind == WeaponHandKind::Blade;
		StepSim(hand, !blade, nullptr);
		StepSim(weapon, blade, &now);
		// in the world only for the weapon in the hand, at its own length,
		// never the old 60-unit stand-in (WorldPush.h's former fallback)
		const bool weaponRight =
			!weapon.inWorld || (blade && weapon.form == frames[i].weaponForm && Near(weapon.units, now.bladeUnits) &&
		                        frames[i].weaponForm != 0 && !Near(weapon.units, 60.0f));
		const bool one = hand.inWorld != weapon.inWorld;
		wrong += weaponRight && one ? 0u : 1u;
		fistBlade += frames[i].swungDrawn && frames[i].weaponForm == 0 && weapon.inWorld ? 1u : 0u;
		stand += weapon.inWorld && Near(weapon.units, 60.0f) ? 1u : 0u;
		std::snprintf(line, sizeof(line), "frame %u: the hand's body %s, the weapon's %s (%08X, %.0f units)", i,
		              hand.inWorld ? "in" : "out", weapon.inWorld ? "in" : "out", weapon.form,
		              static_cast<double>(weapon.units));
		Check(weaponRight && one, line);
	}
	Check(wrong == 0, "no frame with a weapon body of a weapon not in the hand, or with both or neither body");
	Check(fistBlade == 0, "no frame of bare fists with a weapon body");
	Check(stand == 0, "no frame with the 60-unit stand-in");
	Check(weapon.builds == 3, "three weapon bodies made: the sword, the mace, the sword again");
}

}  // namespace

int main() {
	TestStates();
	TestStale();
	TestFrameByFrame();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
