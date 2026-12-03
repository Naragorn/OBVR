// Checks half-swording (vr/HalfSwordLogic.h): which weapons, where the blade
// is as a place for the left hand, and that the two-hand grip takes it there.

#include <cstdio>
#include <limits>

#include "vr/HalfSwordLogic.h"

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %-5s %s\n", condition ? "ok" : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float eps = 0.01f) { return a - b < eps && b - a < eps; }

using namespace obvr;
using namespace obvr::vr;

// A claymore's handle as StepTwoHands measures it: the pommel 20 below the
// right palm, the game's own left hand 7 below, the tip 90 above.
HandleSpan Handle() { return HandleSpanFor(TwoHandSettings{}, true, -20.0f, -7.0f); }

void TestWeapon() {
	std::printf("Which weapons\n");
	HalfSwordSettings s;
	Check(s.enabled, "on by default");
	Check(HalfSwordWeapon(s, 1), "a two-handed blade: yes");
	Check(!HalfSwordWeapon(s, 0), "a one-handed blade: no");
	Check(!HalfSwordWeapon(s, 2) && !HalfSwordWeapon(s, 3), "blunt weapons: no");
	Check(!HalfSwordWeapon(s, 4) && !HalfSwordWeapon(s, 5) && !HalfSwordWeapon(s, -1), "staff, bow, nothing: no");
	HalfSwordSettings off;
	off.enabled = false;
	Check(!HalfSwordWeapon(off, 1), "HalfSwording=0: no");
}

void TestBlade() {
	std::printf("The blade as a place\n");
	HalfSwordSettings s;
	const HandleSpan h = WithBlade(s, Handle(), 90.0f);
	Check(h.valid && h.above, "measured: the blade added");
	Check(Near(h.aboveLow, 12.0f) && Near(h.aboveHigh, 82.0f), "from past the guard to short of the tip");
	Check(Near(h.low, Handle().low) && Near(h.high, Handle().high), "the handle below unchanged");
	Check(!WithBlade(s, HandleSpan{}, 90.0f).above, "the handle not measured: nothing added");
	Check(!WithBlade(s, Handle(), std::numeric_limits<float>::quiet_NaN()).above, "no tip: nothing added");
	Check(!WithBlade(s, Handle(), 18.0f).above, "too short a blade: nothing added");
	HalfSwordSettings odd;
	odd.fromUnits = -1.0f;
	odd.tipInsetUnits = -1.0f;
	const HandleSpan d = WithBlade(odd, Handle(), 90.0f);
	Check(Near(d.aboveLow, 12.0f) && Near(d.aboveHigh, 82.0f), "settings out of range: the defaults");

	std::printf("The blade of a sword held lower than its grip\n");
	// Handed over, held 12 below the grip: the pommel 8 below, the tip 102 above.
	const HandleSpan lower =
	    WithBlade(s, HandleSpanFor(TwoHandSettings{}, true, -8.0f, -7.0f, false, 102.0f, 12.0f), 102.0f, 12.0f);
	Check(lower.above && Near(lower.aboveLow, 24.0f) && Near(lower.aboveHigh, 94.0f),
	      "the blade from past the guard, 12 further up, to short of the tip");
	Check(lower.upper && Near(lower.upperLow, 7.0f) && Near(lower.upperHigh, 12.0f), "the handle above the hand kept");
	Check(Near(LeftHandAxial(lower, 9.0f, -7.0f), 9.0f) && !OnUpperGrip(lower, 9.0f),
	      "closed on the handle above the hand: held there, no half-swording");
	Check(Near(LeftHandAxial(lower, 16.0f, -7.0f), 12.0f), "on the guard, nearer the handle: the handle's top");
	Check(Near(LeftHandAxial(lower, 20.0f, -7.0f), 24.0f), "on the guard, nearer the blade: past the guard");
	Check(Near(LeftHandAxial(lower, 40.0f, -7.0f), 40.0f) && OnUpperGrip(lower, 40.0f), "on the blade: half-swording");
	Check(Near(SlideAxial(lower, 40.0f, 5.0f, -7.0f), 24.0f), "sliding down the blade: stops past the guard");
	Check(!WithBlade(s, Handle(), 30.0f, 12.0f).above, "the blade too short once moved up: nothing added");
}

void TestTakes() {
	std::printf("The left hand takes the blade\n");
	const TwoHandSettings t;
	const HandleSpan plain = Handle();
	const HandleSpan blade = WithBlade(HalfSwordSettings{}, Handle(), 90.0f);
	Check(!TwoHandTakes(t, true, true, 40.0f, 3.0f, plain), "without half-swording the blade is refused");
	Check(TwoHandTakes(t, true, true, 40.0f, 3.0f, blade), "with it the blade is taken");
	Check(TwoHandTakes(t, true, true, -10.0f, 3.0f, blade), "the handle below still taken");
	Check(!TwoHandTakes(t, true, true, 40.0f, 20.0f, blade), "20 units beside the blade: not");
	Check(!TwoHandTakes(t, true, true, 110.0f, 3.0f, blade), "past the tip: not");
	Check(Near(LeftHandAxial(blade, 40.0f, -7.0f), 40.0f), "held where it closed");
	Check(Near(LeftHandAxial(blade, 5.0f, -7.0f), 12.0f), "on the guard: put past it");
	Check(Near(LeftHandAxial(blade, 88.0f, -7.0f), 82.0f), "at the tip: put short of it");
	Check(Near(NearestOnHandle(blade, -7.0f, 40.0f, 6.0f).distance, 6.0f), "near the blade: shaped by its distance");
	Check(Near(SlideAxial(blade, 40.0f, 60.0f, -7.0f), 60.0f), "slides up the blade");
	Check(Near(SlideAxial(blade, 40.0f, -5.0f, -7.0f), 12.0f), "does not slide through the right hand");
}

// The right hand's hold through one frame each.
RightHoldInput Frame(bool rightHold, bool closedNow, float rightAxial, float rightLateral = 3.0f) {
	RightHoldInput in;
	in.halfSwordDrawn = true;
	in.leftHolds = true;
	in.leftAxial = 30.0f;
	in.rightHold = rightHold;
	in.rightClosedNow = closedNow;
	in.rightAxial = rightAxial;
	in.rightLateral = rightLateral;
	in.handle = WithBlade(HalfSwordSettings{}, Handle(), 90.0f);
	in.dt = 0.05f;
	return in;
}

// Opens the right hand on the weapon for `seconds`.
RightHoldEvent OpenFor(RightHoldState& st, RightHoldInput in, float seconds) {
	in.rightHold = false;
	in.rightClosedNow = false;
	RightHoldEvent last = RightHoldEvent::None;
	for (float t = 0.0f; t < seconds; t += in.dt) {
		const RightHoldEvent e = StepRightHold(st, HalfSwordSettings{}, TwoHandSettings{}, in);
		if (e != RightHoldEvent::None) {
			last = e;
		}
	}
	return last;
}

void TestRightHold() {
	std::printf("The right hand on the blade\n");
	const HalfSwordSettings hs;
	const TwoHandSettings th;
	{
		RightHoldState st;
		Check(st.hold == RightHold::Handle, "at first on the handle");
		Check(WeaponHeldByOther(st, Frame(false, false, 0.0f)), "the left on the blade: the right letting go drops nothing");
		RightHoldInput onHandle = Frame(false, false, 0.0f);
		onHandle.leftAxial = -7.0f;
		Check(!WeaponHeldByOther(st, onHandle), "the left on the handle: the right letting go drops it, as before");
		RightHoldInput onUpper = Frame(false, false, 0.0f);
		onUpper.handle = WithBlade(HalfSwordSettings{}, HandleSpanFor(TwoHandSettings{}, true, -8.0f, -7.0f, false,
		                                                              102.0f, 12.0f), 102.0f, 12.0f);
		onUpper.leftAxial = 9.0f;
		Check(!WeaponHeldByOther(st, onUpper),
		      "held lower, the left on the handle above it: the right letting go hands it over, no blade carry");
		RightHoldState upperSt;
		Check(OpenFor(upperSt, onUpper, 0.3f) == RightHoldEvent::None && upperSt.hold == RightHold::Handle,
		      "and opened past the release time: no blade carry either");
		RightHoldInput alone = Frame(false, false, 0.0f);
		alone.leftHolds = false;
		Check(!WeaponHeldByOther(st, alone), "the left not holding: dropped");
		Check(OpenFor(st, Frame(false, false, 0.0f), 0.02f) == RightHoldEvent::None && st.hold == RightHold::Handle,
		      "a flicker of the grip: still on the handle");
		Check(OpenFor(st, Frame(false, false, 0.0f), 0.3f) == RightHoldEvent::LetGo && st.hold == RightHold::Free,
		      "opened past the release time: let go, the left hand carries the weapon");
		Check(WeaponHeldByOther(st, Frame(false, false, 0.0f)), "free: the left holds it");
		Check(!EngineStrikes(st), "free: no blade strike of the engine's");
		RightHoldEvent e = StepRightHold(st, hs, th, Frame(true, true, 50.0f, 20.0f));
		Check(e == RightHoldEvent::Missed, "closed 20 units off the blade: missed");
		e = StepRightHold(st, hs, th, Frame(true, true, 50.0f));
		Check(e == RightHoldEvent::TookBlade && st.hold == RightHold::Blade && Near(st.gripAxial, 50.0f) &&
		          Near(st.blend, 0.0f),
		      "closed on the blade above the left hand: holds it there, the weapon on its way to the hand");
		Check(!EngineStrikes(st) && HiltStrikes(st), "both on the blade: the hilt strikes, not the engine's blade");
		StepRightHold(st, hs, th, Frame(true, false, 50.0f));
		Check(st.blend > 0.0f && st.blend < 1.0f, "the weapon comes to the hand over the blend");
		for (int i = 0; i < 10; ++i) {
			StepRightHold(st, hs, th, Frame(true, false, 50.0f));
		}
		Check(Near(st.blend, 1.0f), "and arrives");
		Check(OpenFor(st, Frame(false, false, 50.0f), 0.3f) == RightHoldEvent::LetGo && st.hold == RightHold::Free,
		      "the right opens on the blade: free again, the left carries it");
		e = StepRightHold(st, hs, th, Frame(true, true, 3.0f));
		Check(e == RightHoldEvent::TookHandle && st.hold == RightHold::Handle && EngineStrikes(st),
		      "closed on the handle: back as it was, the engine's strike again");
	}
	{
		RightHoldState st;
		OpenFor(st, Frame(false, false, 0.0f), 0.3f);
		StepRightHold(st, hs, th, Frame(true, true, 88.0f));
		Check(st.hold == RightHold::Blade && Near(st.gripAxial, 82.0f), "closed at the tip: put short of it");
		RightHoldInput lost = Frame(false, false, 50.0f);
		lost.leftHolds = false;
		Check(OpenFor(st, lost, 0.3f) == RightHoldEvent::Lost && st.hold == RightHold::Handle,
		      "both hands open: nobody holds it - lost (the release drops it)");
	}
	{
		RightHoldState st;
		OpenFor(st, Frame(false, false, 0.0f), 0.3f);
		RightHoldInput gone = Frame(false, false, 0.0f);
		gone.leftHolds = false;
		Check(StepRightHold(st, hs, th, gone) == RightHoldEvent::Lost && st.hold == RightHold::Handle,
		      "free, and the left lets go: lost");
	}
	{
		RightHoldState st;
		OpenFor(st, Frame(false, false, 0.0f), 0.3f);
		StepRightHold(st, hs, th, Frame(true, true, 50.0f));
		RightHoldInput one = Frame(true, false, 50.0f);
		one.leftHolds = false;
		StepRightHold(st, hs, th, one);
		Check(st.hold == RightHold::Blade, "on the blade, the left lets go: the right holds it alone there");
		RightHoldInput sheathed = Frame(true, false, 50.0f);
		sheathed.halfSwordDrawn = false;
		Check(StepRightHold(st, hs, th, sheathed) == RightHoldEvent::Reset && st.hold == RightHold::Handle &&
		          Near(st.blend, 1.0f),
		      "the sword sheathed or gone: back on the handle at once");
		Check(StepRightHold(st, hs, th, sheathed) == RightHoldEvent::None, "and nothing more said");
	}
	{
		RightHoldState st;
		RightHoldInput tooShort = Frame(false, false, 0.0f);
		tooShort.leftAxial = 80.0f;
		OpenFor(st, tooShort, 0.3f);
		RightHoldInput close = tooShort;
		close.rightHold = true;
		close.rightClosedNow = true;
		close.rightAxial = 85.0f;
		Check(StepRightHold(st, hs, th, close) == RightHoldEvent::Missed,
		      "no room past the left hand on that side, the handle far: missed");
	}
	{
		// Nadi in the headset, 2026-11-01: the left hand at 50 on the blade, the
		// right closed between it and the guard every time (12 to 33 units up).
		RightHoldState st;
		RightHoldInput in = Frame(false, false, 0.0f);
		in.leftAxial = 50.0f;
		OpenFor(st, in, 0.3f);
		in.rightHold = true;
		in.rightClosedNow = true;
		in.rightAxial = 28.5f;
		in.rightLateral = 2.1f;
		Check(StepRightHold(st, hs, th, in) == RightHoldEvent::TookBlade && Near(st.gripAxial, 28.5f),
		      "closed on the blade between the guard and the left hand: holds it there");
	}
	{
		RightHoldState st;
		RightHoldInput in = Frame(false, false, 0.0f);
		in.leftAxial = 50.0f;
		OpenFor(st, in, 0.3f);
		in.rightHold = true;
		in.rightClosedNow = true;
		in.rightAxial = 46.0f;
		Check(StepRightHold(st, hs, th, in) == RightHoldEvent::TookBlade && Near(st.gripAxial, 43.0f),
		      "closed against the left hand: put a fist's width below it");
	}
	{
		RightHoldState st;
		RightHoldInput in = Frame(false, false, 0.0f);
		in.leftAxial = 50.0f;
		OpenFor(st, in, 0.3f);
		in.rightHold = true;
		in.rightClosedNow = true;
		in.rightAxial = 8.9f;
		in.rightLateral = 0.7f;
		Check(StepRightHold(st, hs, th, in) == RightHoldEvent::TookHandle,
		      "closed 9 units up, below the blade: the handle (as in the headset)");
	}
	{
		HalfSwordSettings off;
		off.rightHand = false;
		RightHoldState st;
		Check(!WeaponHeldByOther(st, Frame(false, false, 0.0f), off), "HalfSwordRightHand=0: the right letting go drops it");
		RightHoldInput in = Frame(false, false, 0.0f);
		for (int i = 0; i < 10; ++i) {
			StepRightHold(st, off, th, in);
		}
		Check(st.hold == RightHold::Handle, "and it never lets the left carry it");
	}
}

void TestNearestPlace() {
	std::printf("Where the free right hand would take hold\n");
	RightHoldInput in = Frame(false, false, 20.0f, 4.0f);
	RightPlace p = NearestRightPlace(in);
	Check(p.valid && p.blade && Near(p.axial, 20.0f) && Near(p.distance, 4.0f), "beside the blade: there, 4 off");
	in.rightAxial = 33.0f;
	p = NearestRightPlace(in);
	Check(p.blade && Near(p.axial, 37.0f), "on the left hand's tip side, too close: a fist's width past it");
	in.rightAxial = -10.0f;
	in.rightLateral = 3.0f;
	p = NearestRightPlace(in);
	Check(!p.blade && Near(p.axial, 0.0f) && Near(p.distance, 3.0f), "on the handle: the game's place, 3 off");
	in.rightAxial = -40.0f;
	p = NearestRightPlace(in);
	Check(!p.blade && p.distance > 20.0f, "past the pommel: the handle, far");
	in.leftHolds = false;
	Check(!NearestRightPlace(in).valid, "the left hand not holding: nowhere");
	in = Frame(false, false, 20.0f);
	in.rightLateral = std::numeric_limits<float>::quiet_NaN();
	Check(!NearestRightPlace(in).valid, "no distance from the line: nowhere");
	in = Frame(false, false, 20.0f);
	in.handle = Handle();
	p = NearestRightPlace(in);
	Check(p.valid && !p.blade, "no blade measured: only the handle");
}

void TestPoses() {
	std::printf("Where the weapon is\n");
	WeaponPose current;
	current.rot = NiMatrix33::Identity();  // the blade along +y
	current.pos = NiPoint3{0.0f, 0.0f, 0.0f};
	bool reversed = true;
	const NiPoint3 fistPoint{10.0f, 0.0f, 0.0f};
	WeaponPose p = BladeHoldPose(current, NiPoint3{0.0f, 1.0f, 0.0f}, fistPoint, 40.0f, &reversed);
	Check(!reversed && Near(p.pos.x, 10.0f) && Near(p.pos.y, -40.0f), "the fist along the blade: slid down to it, not turned");
	const NiPoint3 at = p.pos + p.rot * NiPoint3{0.0f, 40.0f, 0.0f};
	Check(Near(at.x, 10.0f) && Near(at.y, 0.0f), "the grip's point in the fist");
	p = BladeHoldPose(current, NiPoint3{0.0f, -1.0f, 0.0f}, fistPoint, 40.0f, &reversed);
	const NiPoint3 axis = p.rot * NiPoint3{0.0f, 1.0f, 0.0f};
	Check(reversed && Near(axis.y, 1.0f), "the fist the other way along it: held the other way round (reversed), not turned");
	p = BladeHoldPose(current, NiPoint3{1.0f, 0.0f, 0.2f}, fistPoint, 40.0f, &reversed);
	const NiPoint3 tilted = p.rot * NiPoint3{0.0f, 1.0f, 0.0f};
	Check(Near(tilted.x * tilted.x + tilted.z * tilted.z, 1.0f) && Near(tilted.y, 0.0f), "a fist across it: turned onto the fist");
	const NiPoint3 grip = p.pos + p.rot * NiPoint3{0.0f, 40.0f, 0.0f};
	Check(Near(grip.x, 10.0f) && Near(grip.y, 0.0f) && Near(grip.z, 0.0f), "its grip's point in the fist still");
	WeaponPose turned;
	turned.rot = RotationBetween(NiPoint3{0.0f, 1.0f, 0.0f}, NiPoint3{0.0f, -1.0f, 0.0f});
	turned.pos = NiPoint3{0.0f, 0.0f, 0.0f};
	BladeHoldPose(turned, NiPoint3{0.0f, 1.0f, 0.0f}, fistPoint, 40.0f, &reversed);
	Check(reversed, "the blade pointing back along the fist: reversed (the hilt ahead)");

	// The hand brought to the sword (FistOnBlade).
	WeaponPose hand2;
	hand2.rot = NiMatrix33::Identity();  // the fist's line along +y
	hand2.pos = NiPoint3{0.0f, 0.0f, 0.0f};
	const NiPoint3 fistLine{0.0f, 1.0f, 0.0f};
	const NiPoint3 fistAt{0.0f, 2.0f, 0.0f};
	WeaponPose h = FistOnBlade(hand2, fistLine, fistAt, NiPoint3{0.0f, 1.0f, 0.0f}, NiPoint3{5.0f, 10.0f, 0.0f}, true);
	Check(Near(h.pos.x, 5.0f) && Near(h.pos.y, 8.0f), "along the sword already: only moved onto it");
	h = FistOnBlade(hand2, fistLine, fistAt, NiPoint3{0.0f, -1.0f, 0.0f}, NiPoint3{5.0f, 10.0f, 0.0f}, true);
	Check(Near((h.rot * fistLine).y, 1.0f), "the sword the other way along the fist: held either way, not turned");
	h = FistOnBlade(hand2, fistLine, fistAt, NiPoint3{0.0f, -1.0f, 0.0f}, NiPoint3{5.0f, 10.0f, 0.0f}, false);
	Check(Near((h.rot * fistLine).y, -1.0f), "on the handle only the game's way: turned round");
	h = FistOnBlade(hand2, fistLine, fistAt, NiPoint3{1.0f, 0.0f, 0.0f}, NiPoint3{5.0f, 10.0f, 0.0f}, true);
	const NiPoint3 fp = h.pos + h.rot * fistAt;
	Check(Near((h.rot * fistLine).x, 1.0f) && Near(fp.x, 5.0f) && Near(fp.y, 10.0f),
	      "across the sword: tilted onto it, the fist's point on the sword");

	WeaponPose hand;
	hand.rot = RotationBetween(NiPoint3{0.0f, 1.0f, 0.0f}, NiPoint3{1.0f, 0.0f, 0.0f});
	hand.pos = NiPoint3{5.0f, 6.0f, 7.0f};
	WeaponPose world;
	world.rot = RotationBetween(NiPoint3{0.0f, 1.0f, 0.0f}, NiPoint3{0.0f, 0.0f, 1.0f});
	world.pos = NiPoint3{1.0f, 2.0f, 3.0f};
	const WeaponPose back = Compose(hand, RelativeTo(hand, world));
	Check(Near(back.pos.x, 1.0f) && Near(back.pos.y, 2.0f) && Near(back.pos.z, 3.0f) &&
	          Near((back.rot * NiPoint3{0.0f, 1.0f, 0.0f}).z, 1.0f),
	      "carried by a hand: the same pose back");
	WeaponPose b;
	b.rot = NiMatrix33::Identity();
	b.pos = NiPoint3{10.0f, 0.0f, 0.0f};
	const WeaponPose half = BlendPose(current, b, 0.5f);
	Check(Near(half.pos.x, 5.0f), "half way between two poses");
	Check(Near(BlendPose(current, b, 2.0f).pos.x, 10.0f) && Near(BlendPose(current, b, -1.0f).pos.x, 0.0f),
	      "a share out of range: kept to the ends");
}

// The sword's pose against a parent whose world matrix carries the player's
// race build - the first-person hand bone as the animation leaves it, before a
// pin (PlayerCharacter::Load3D 0x00667BE0 turns the first-person skeleton by
// diag(weight, weight, height), TESObjectREFR::MultipleMatrixByRace 0x004D7C50).
// Composed back on that parent, the pose must be the one asked for.
void TestPosesUnderRaceBuild() {
	std::printf("The sword's pose against a hand that carries the race's build\n");
	struct Race {
		const char* name;
		float weight;
		float height;
	};
	const Race races[] = {
		{"a male Wood Elf", 0.95f, 0.90f},
		{"a male Nord", 1.10f, 1.06f},
		{"an Altmer", 1.00f, 1.10f},
		{"an Imperial", 1.00f, 1.00f},
	};
	const NiMatrix33 hand = RotationBetween(NiPoint3{0.0f, 1.0f, 0.0f}, NiPoint3{0.6f, 0.0f, 0.8f});
	WeaponPose world;
	world.rot = RotationBetween(NiPoint3{0.0f, 1.0f, 0.0f}, NiPoint3{0.0f, 0.6f, 0.8f});
	world.pos = NiPoint3{1.0f, 2.0f, 3.0f};
	char what[160];
	for (const Race& race : races) {
		NiMatrix33 s = NiMatrix33::Identity();
		s.data[0][0] = race.weight;
		s.data[1][1] = race.weight;
		s.data[2][2] = race.height;
		WeaponPose parent;
		parent.rot = s * hand;
		parent.pos = NiPoint3{5.0f, 6.0f, 7.0f};
		const WeaponPose back = Compose(parent, RelativeTo(parent, world));
		bool same = Near(back.pos.x, world.pos.x, 1e-3f) && Near(back.pos.y, world.pos.y, 1e-3f) &&
		            Near(back.pos.z, world.pos.z, 1e-3f);
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 3; ++c) {
				same = same && Near(back.rot.data[r][c], world.rot.data[r][c], 1e-4f);
			}
		}
		std::snprintf(what, sizeof(what), "%s: carried by the hand, the same pose back (the sword's size kept)",
		              race.name);
		Check(same, what);
	}
	WeaponPose plain;
	plain.rot = hand;
	plain.pos = NiPoint3{5.0f, 6.0f, 7.0f};
	const WeaponPose rel = RelativeTo(plain, world);
	const NiMatrix33 old = Transposed(hand) * world.rot;
	bool sameAsTranspose = true;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			sameAsTranspose = sameAsTranspose && Near(rel.rot.data[r][c], old.data[r][c], 1e-6f);
		}
	}
	Check(sameAsTranspose, "no build: what the transpose gave, within float rounding");
}

void TestHilt() {
	std::printf("The hilt strikes\n");
	game::PommelSettings p;
	const HalfSwordSettings hs;
	// Nadi in the headset, 2026-11-01: "gegner umhauen geht damit noch zu
	// einfach" - his hilt strikes ran 5.3 to 5.7 m/s, all knockdowns at the
	// pommel's 4; since 2026-11-02 every blow knocks down from the one speed, 6.
	Check(hs.hiltHardSpeed == 6.0f, "the hilt knocks down from the one knockdown speed, 6 m/s");
	Check(HiltStrikeFor(p, hs, true, 1.0f) == game::ShoveKind::None, "too slow: nothing");
	Check(HiltStrikeFor(p, hs, true, 3.5f) == game::ShoveKind::Light, "from 3 m/s: they stagger");
	Check(HiltStrikeFor(p, hs, true, 5.6f) == game::ShoveKind::Light, "his 5.6 m/s: a stagger now, not a fall");
	Check(HiltStrikeFor(p, hs, true, 7.5f) == game::ShoveKind::Hard, "from 6 m/s (7.5 here): they fall");
	Check(HiltStrikeFor(p, hs, false, 7.5f) == game::ShoveKind::None, "not both on the blade: nothing");
	game::PommelSettings off;
	off.enabled = false;
	Check(HiltStrikeFor(off, hs, true, 7.5f) == game::ShoveKind::None, "PommelStrikes=0: nothing");
	Check(HiltStrikeFor(p, hs, true, std::numeric_limits<float>::quiet_NaN()) == game::ShoveKind::None, "no speed: nothing");
	HalfSwordSettings low = hs;
	low.hiltHardSpeed = 1.0f;
	Check(HiltStrikeFor(p, low, true, 3.5f) == game::ShoveKind::Hard, "a hard speed under the stagger's: hard from the stagger's");
}

void TestChokeUp() {
	std::printf("Choke-up on a blunt weapon's haft\n");
	HalfSwordSettings s;
	Check(ChokeUpWeapon(s, 2) && ChokeUpWeapon(s, 3), "a one- and a two-handed blunt weapon: the haft");
	Check(!ChokeUpWeapon(s, 0) && !ChokeUpWeapon(s, 1) && !ChokeUpWeapon(s, 4) && !ChokeUpWeapon(s, 5) &&
	          !ChokeUpWeapon(s, -1),
	      "blades, staff, bow, nothing: no haft");
	HalfSwordSettings off;
	off.chokeUp = false;
	Check(!ChokeUpWeapon(off, 3), "ChokeUp=0: no");
	HalfSwordSettings noHalf;
	noHalf.enabled = false;
	Check(ChokeUpWeapon(noHalf, 3) && !HalfSwordWeapon(noHalf, 1), "HalfSwording=0 leaves the haft");
	const HandleSpan h = WithHaft(Handle(), 60.0f);
	Check(h.valid && h.above && Near(h.aboveLow, kHaftFromUnits) && Near(h.aboveHigh, 57.0f),
	      "the head 60 up: the haft from a fist's width to short of the head");
	Check(Near(h.low, Handle().low) && Near(h.high, Handle().high), "the handle below unchanged");
	Check(!WithHaft(HandleSpan{}, 60.0f).above, "the handle not measured: no haft");
	Check(!WithHaft(Handle(), std::numeric_limits<float>::quiet_NaN()).above, "no head read: no haft");
	Check(!WithHaft(Handle(), kHaftFromUnits + kHaftHeadInsetUnits).above, "the head at the fist: no haft");
	// The right hand on the haft as on the blade: it lets go, takes it further up.
	RightHoldInput in = Frame(false, false, 0.0f);
	in.handle = h;
	RightHoldState st;
	Check(OpenFor(st, in, 0.3f) == RightHoldEvent::LetGo && st.hold == RightHold::Free,
	      "the left on the haft: the right lets go, the left carries it");
	in.rightHold = true;
	in.rightClosedNow = true;
	in.rightAxial = 45.0f;
	Check(StepRightHold(st, noHalf, TwoHandSettings{}, in) == RightHoldEvent::TookBlade && st.hold == RightHold::Blade &&
	          Near(st.gripAxial, 45.0f),
	      "closed up the haft (HalfSwording=0 too): holds it there");
	in.rightAxial = 59.0f;
	in.rightClosedNow = true;
	RightHoldState st2;
	OpenFor(st2, in, 0.3f);
	StepRightHold(st2, s, TwoHandSettings{}, in);
	Check(st2.hold == RightHold::Blade && Near(st2.gripAxial, 57.0f), "closed against the head: put short of it");
}

void TestBladeGripStrikes() {
	std::printf("What the steel does with both hands on the blade\n");
	RightHoldState st;
	Check(BladeStrikeOf(st) == BladeStrike::Engine, "the game's hold: the engine's blade strike");
	Check(BladeCuts(st, true) && !BladeCuts(st, false), "on the handle: an edged weapon cuts, a blunt one never");
	st.hold = RightHold::Free;
	Check(BladeStrikeOf(st) == BladeStrike::None, "free: no blade strike");
	Check(BladeCuts(st, true), "free: the edge stays an edge");
	st.hold = RightHold::Blade;
	st.gripAxial = 40.0f;
	st.blend = 0.5f;
	Check(BladeStrikeOf(st) == BladeStrike::None, "on the blade, the weapon still on its way to the hand: no strike yet");
	st.blend = 1.0f;
	Check(BladeStrikeOf(st) == BladeStrike::TipByTouch, "on the blade, the tip ahead: the blade strikes by touch");
	Check(BladeCuts(st, true), "and its edge cuts - a stab is a blade's");
	st.reversed = true;
	Check(BladeStrikeOf(st) == BladeStrike::None, "a mordhau's grip: no blade strike");
	Check(!BladeCuts(st, true), "and no edge: the hilt is the blow");
	Check(HiltStrikes(st), "the hilt strikes in a mordhau's grip");
	st.reversed = false;
	Check(HiltStrikes(st), "and still behind the fist with the tip ahead");

	// The steel ahead of the fist: the handle's palm 5, the grip 40 up the
	// blade, the tip at 120 - from 48.5 to 120.
	AxialSpan a = TipAheadOfFist(st, 5.0f, 120.0f);
	Check(a.valid && Near(a.from, 48.5f) && Near(a.to, 120.0f), "the tip ahead: from half a fist past the palm to the tip");
	a = TipAheadOfFist(st, 5.0f, 50.0f);
	Check(!a.valid, "a fist at the tip: too little ahead of it to strike");
	a = TipAheadOfFist(st, 5.0f, 5.0f + 40.0f + 3.5f + kTipAheadMinUnits);
	Check(a.valid, "just enough ahead: it strikes");
	a = TipAheadOfFist(st, std::numeric_limits<float>::quiet_NaN(), 120.0f);
	Check(!a.valid, "the palm not measured: none");
	a = TipAheadOfFist(st, 5.0f, std::numeric_limits<float>::quiet_NaN());
	Check(!a.valid, "the tip not measured: none");
	st.reversed = true;
	Check(!TipAheadOfFist(st, 5.0f, 120.0f).valid, "a mordhau's grip: none ahead");
	st.reversed = false;
	st.hold = RightHold::Handle;
	Check(!TipAheadOfFist(st, 5.0f, 120.0f).valid, "on the handle: the engine's strike, none of its own");
}

}  // namespace

int main() {
	TestWeapon();
	TestBlade();
	TestTakes();
	TestRightHold();
	TestNearestPlace();
	TestPoses();
	TestPosesUnderRaceBuild();
	TestHilt();
	TestBladeGripStrikes();
	TestChokeUp();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
