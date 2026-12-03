// The tablet's two-grip unroll with the bare fists drawn (vr/MenuPlace.h
// ScrollFrameOf, the scroll's "both hands empty" gate). Nadi's Windows run of
// 2026-12-03 (OBVR.log 3924-4000): "the fists are up", then four tries "the
// scroll not begun - a hand holds something" - his hands held nothing. The
// game's weapon drawn with nothing in the slot is the bare fists, which
// game::MeleeInHand counts as a swung weapon (HandModeFrame::meleeHeld, for
// the strikes); the gate read that as a weapon in the hand.
//
// Frame by frame through HandMode::Update at 90 Hz: the pose held with open
// grips, then both grips closed on one frame - the menu key on that frame
// alone, or the refusal and why. Every flow of the gate: nothing drawn, the
// fists drawn, a one- and a two-handed weapon drawn, a staff (not swung), a
// torch, a held thing, both hands on a handle - each alone and the fists with
// each of the others.

#include <cstdio>

#include "vr/MenuPlace.h"

using namespace obvr;
using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

struct Held {
	bool meleeHeld = false;  // game::MeleeInHand: a drawn blade, blunt weapon or the bare fists
	EquippedKind equipped = EquippedKind::Nothing;
	bool torch = false;
	bool holding = false;
	bool onHandle = false;
};

struct Try {
	int menuFrames = 0;   // frames that sent the menu key
	bool began = false;   // the frame of the second grip: the scroll began
	TabletScrollRefusal refused = TabletScrollRefusal::None;
};

Try ScrollTry(const Held& held) {
	HandSettings s;
	s.enabled = true;
	s.tablet.enabled = true;
	s.tablet.unroll = TabletUnroll::Sideways;
	s.tablet.widthMetres = 0.40f;
	s.stow.centreForward = 0.5f;  // the inventory ring where the hands are held
	s.stow.centreUp = -0.3f;
	HandModeFrame f;
	f.headValid = true;
	f.inWorld = true;
	f.dtSeconds = 1.0f / 90.0f;
	f.layerPixelsWidth = 1600.0f;
	f.layerPixelsHeight = 1200.0f;
	f.left.valid = true;
	f.right.valid = true;
	f.left.position = NiPoint3{-0.06f, -0.3f, -0.5f};
	f.right.position = NiPoint3{0.06f, -0.3f, -0.5f};
	f.meleeHeld = held.meleeHeld;
	f.equipped = held.equipped;
	f.weaponSeen = held.meleeHeld ? WeaponSeen::Drawn : WeaponSeen::Sheathed;
	f.torchHeld = held.torch;
	f.holdingObject = held.holding;
	f.bothHandsOnHandle = held.onHandle;
	HandMode mode;
	Try t;
	for (int i = 0; i < 30; ++i) {
		t.menuFrames += mode.Update(f, s).controls.menu ? 1 : 0;
	}
	const UInt64 grip = 1ull << openvr::kButtonIndexGrip;
	f.left.buttonsPressed = grip;
	f.right.buttonsPressed = grip;
	const HandModeResult r = mode.Update(f, s);
	t.menuFrames += r.controls.menu ? 1 : 0;
	t.began = r.tabletBegan && r.controls.menu;
	t.refused = static_cast<TabletScrollRefusal>(r.tabletRefusal);
	return t;
}

bool Opens(const Try& t) { return t.menuFrames == 1 && t.began && t.refused == TabletScrollRefusal::None; }

bool RefusedHolding(const Try& t) {
	return t.menuFrames == 0 && !t.began && t.refused == TabletScrollRefusal::HandsHold;
}

void TestGate() {
	std::printf("The scroll's gate with the fists drawn\n");
	Held nothing;
	Check(Opens(ScrollTry(nothing)), "nothing drawn: the second grip opens it, on that frame alone");

	Held fists;
	fists.meleeHeld = true;
	Check(Opens(ScrollTry(fists)), "the bare fists drawn: the hands hold nothing - it opens as with nothing drawn");

	Held sword = fists;
	sword.equipped = EquippedKind::OneHand;
	Check(RefusedHolding(ScrollTry(sword)), "a one-handed weapon drawn: refused, a hand holds something");
	Held twoHander = fists;
	twoHander.equipped = EquippedKind::TwoHand;
	Check(RefusedHolding(ScrollTry(twoHander)), "a two-handed weapon drawn: refused");
	// A staff is not swung (game::WeaponIsSwung): meleeHeld stays false, as before.
	Held staff;
	staff.equipped = EquippedKind::TwoHand;
	Check(Opens(ScrollTry(staff)), "a staff in the slot, not swung: it opens, as before");

	Held torch;
	torch.torch = true;
	Check(RefusedHolding(ScrollTry(torch)), "a torch in the off hand: refused");
	Held fistsTorch = torch;
	fistsTorch.meleeHeld = true;
	Check(RefusedHolding(ScrollTry(fistsTorch)), "the fists drawn and a torch: refused for the torch");

	Held holding;
	holding.holding = true;
	Check(RefusedHolding(ScrollTry(holding)), "a thing held: refused");
	Held fistsHolding = holding;
	fistsHolding.meleeHeld = true;
	Check(RefusedHolding(ScrollTry(fistsHolding)), "the fists drawn round a held thing: refused for the thing");

	Held handle;
	handle.onHandle = true;
	Check(RefusedHolding(ScrollTry(handle)), "both hands on a handle: refused");
	Held fistsHandle = handle;
	fistsHandle.meleeHeld = true;
	Check(RefusedHolding(ScrollTry(fistsHandle)), "the fists drawn and both hands on a handle: refused");
}

}  // namespace

int main() {
	TestGate();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
