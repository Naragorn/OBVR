// Checks what swimming with the arms keeps quiet (vr/SwimQuiet.h,
// vr/WeaponHandFist.h, the tablet's try in vr/TabletScroll.h, and through
// vr::HandMode::Update): a hand that can hold the water neither swings, nor
// readies fists, nor grabs; the arms run by swinging nothing; a breaststroke's
// start unrolls no tablet. A hand with something in it keeps its gestures,
// the holsters stay as they are, and out of the water nothing changes - each
// checked against the same input out of the water, and the frames where the
// swim begins and ends.

#include <cstdio>

#include "vr/HandMode.h"
#include "vr/SwimQuiet.h"
#include "vr/TabletScroll.h"
#include "vr/WeaponHandFist.h"

namespace {

using namespace obvr::vr;
using obvr::NiPoint3;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

const float kDt = 1.0f / 90.0f;
const unsigned long long kGrip = 1ull << openvr::kButtonIndexGrip;

HandSettings Settings() {
	HandSettings s;
	s.enabled = true;
	s.laserOffsetRightMetres = 0.0f;
	s.laserOffsetUpMetres = 0.0f;
	return s;
}

HandModeFrame WorldFrame(bool swimming) {
	HandModeFrame f;
	f.headValid = true;
	f.inWorld = true;
	f.unitsPerMetre = 70.0f;
	f.dtSeconds = kDt;
	f.weaponSeen = WeaponSeen::Sheathed;
	f.equipped = EquippedKind::Nothing;
	f.right.valid = true;
	f.left.valid = true;
	f.right.position = NiPoint3{0.2f, -0.3f, -0.4f};
	f.left.position = NiPoint3{-0.2f, -0.3f, -0.4f};
	f.swimArms = swimming;
	return f;
}

void TestQuietFor() {
	std::printf("Which hands swim\n");
	SwimBusyInput none;
	SwimQuiet q = SwimQuietFor(false, none);
	Check(!q.armSwing && !q.hand[0] && !q.hand[1], "out of the water: nothing quiet");
	q = SwimQuietFor(true, none);
	Check(q.armSwing && q.hand[0] && q.hand[1], "swimming, nothing held: both hands swim, no arm-swing run");
	SwimBusyInput weapon;
	weapon.weaponDrawn = true;
	q = SwimQuietFor(true, weapon);
	Check(q.armSwing && !q.hand[0] && q.hand[1], "a weapon drawn: the weapon hand keeps its gestures, the other swims");
	weapon.twoHanderOrBow = true;
	q = SwimQuietFor(true, weapon);
	Check(!q.hand[0] && !q.hand[1], "a two-hander or a bow: neither hand swims");
	SwimBusyInput torch;
	torch.torchHeld = true;
	q = SwimQuietFor(true, torch);
	Check(q.hand[0] && !q.hand[1], "a torch: the other hand keeps it");
}

void TestBusyOf() {
	std::printf("What the frame says each hand holds\n");
	HandModeFrame f = WorldFrame(true);
	SwimBusyInput b = SwimBusyOf(f, false, false);
	Check(!SwimHandBusy(b, false) && !SwimHandBusy(b, true), "nothing: both free");
	f.weaponSeen = WeaponSeen::Drawn;
	b = SwimBusyOf(f, false, false);
	Check(SwimHandBusy(b, false) && !SwimHandBusy(b, true), "the fists or a one-hander drawn: the weapon hand");
	f.equipped = EquippedKind::Bow;
	b = SwimBusyOf(f, false, false);
	Check(SwimHandBusy(b, true), "a bow drawn: the other hand too");
	f.equipped = EquippedKind::TwoHand;
	b = SwimBusyOf(f, false, false);
	Check(SwimHandBusy(b, true), "a two-hander drawn: the other hand too");
	f = WorldFrame(true);
	f.torchHeld = true;
	b = SwimBusyOf(f, false, false);
	Check(SwimHandBusy(b, true) && !SwimHandBusy(b, false), "a torch: the other hand");
	f = WorldFrame(true);
	b = SwimBusyOf(f, true, false);
	Check(SwimHandBusy(b, false) && !SwimHandBusy(b, true), "the weapon hand's grip the holster's");
	b = SwimBusyOf(f, false, true);
	Check(SwimHandBusy(b, true) && !SwimHandBusy(b, false), "the other hand's grip the holster's");
	f.grabHand = 1;
	b = SwimBusyOf(f, false, false);
	Check(SwimHandBusy(b, true) && !SwimHandBusy(b, false), "a thing OBVR keeps in the left grab");
	f.grabHand = 0;
	b = SwimBusyOf(f, false, false);
	Check(SwimHandBusy(b, false) && !SwimHandBusy(b, true), "and in the right");
	f.grabHand = -1;
	f.holdingObject = true;
	b = SwimBusyOf(f, false, false);
	Check(SwimHandBusy(b, false) && SwimHandBusy(b, true), "the engine's grab, its hand unknown: neither swims");
}

void TestArmsNow() {
	std::printf("When the frame swims\n");
	int on = 0;
	for (int bits = 0; bits < 8; ++bits) {
		on += SwimArmsNow((bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0) ? 1 : 0;
	}
	Check(on == 1 && SwimArmsNow(true, true, true), "only with the strokes on, the hands live and the game swimming");
}

void TestFist() {
	std::printf("The weapon hand's fist in water\n");
	const FistSettings settings;
	HandModeFrame f = WorldFrame(true);
	f.right.curlValid = true;
	for (int finger = 0; finger < 5; ++finger) {
		f.right.curl[finger] = 0.95f;
	}
	FistState state;
	FingersRead read;
	bool readied = false;
	FistVerdict v;
	for (int i = 0; i < 60; ++i) {
		v = StepWeaponHandFist(state, read, f, false, true, settings);
		readied = readied || v.readyClick;
	}
	Check(!readied && v.closed, "a closed hand holding the water: followed as closed, no fists raised");
	f.swimArms = false;
	for (int i = 0; i < 60; ++i) {
		v = StepWeaponHandFist(state, read, f, false, false, settings);
		readied = readied || v.readyClick;
	}
	Check(!readied, "out of the water still closed: nothing raised as the player climbs out");
	FistState dry;
	for (int i = 0; i < 60; ++i) {
		v = StepWeaponHandFist(dry, read, f, false, false, settings);
		readied = readied || v.readyClick;
	}
	Check(readied, "the same fist made out of the water: the fists come up, as before");
	FistState drawn;
	f.weaponSeen = WeaponSeen::Drawn;
	for (int finger = 0; finger < 5; ++finger) {
		f.right.curl[finger] = 0.95f;
	}
	for (int i = 0; i < 30; ++i) {
		StepWeaponHandFist(drawn, read, f, false, false, settings);
	}
	for (int finger = 0; finger < 5; ++finger) {
		f.right.curl[finger] = 0.0f;
	}
	readied = false;
	for (int i = 0; i < 60; ++i) {
		v = StepWeaponHandFist(drawn, read, f, false, true, settings);
		readied = readied || v.readyClick;
	}
	Check(!readied, "a swimming hand opened: the fists are not put away either");
}

TabletScrollFrame ScrollAtRing(bool swimming) {
	TabletScrollFrame f;
	f.allowed = true;
	f.handsEmpty = true;
	f.tracked = true;
	// The ring 0.17 m ahead and 0.33 m below the eyes, the head at the origin looking along -z.
	const NiPoint3 at{0.0f, -0.33f, -0.17f};
	f.left = f.right = f.leftController = f.rightController = at;
	f.grip[0] = f.grip[1] = true;
	f.swimming = swimming;
	return f;
}

void TestTabletTry() {
	std::printf("The tablet's two-grip unroll\n");
	const TabletScrollLimits l;
	float by = 0.0f;
	bool said = false;
	Check(ScrollTry(ScrollAtRing(false), l, 0.0f, by, said) == TabletScrollRefusal::None && said,
	      "both grips closed at the ring out of the water: it unrolls");
	const TabletScrollRefusal why = ScrollTry(ScrollAtRing(true), l, 0.0f, by, said);
	Check(why != TabletScrollRefusal::None && !said, "swimming, the same pose (a breaststroke's start): no try, nothing said");
	TabletScrollState s;
	const bool down[2] = {true, true};
	TabletScrollResult r;
	StepIdle(s, ScrollAtRing(true), l, down, 0.25f, r);
	Check(s.phase == TabletScrollPhase::Idle && !r.menuKey && r.refused == TabletScrollRefusal::None,
	      "the scroll's step: idle, no menu key, no refusal to log");
}

// A hand moved at `speed` m/s along x for `frames` frames, then held still.
bool SwingSeen(HandMode& mode, HandModeFrame f, const HandSettings& s, bool left, bool& active) {
	bool swung = false;
	active = false;
	for (int i = 0; i < 60; ++i) {
		const float dx = i < 25 ? 4.0f * kDt : 0.0f;
		(left ? f.left : f.right).position.x += dx;
		const HandModeResult r = mode.Update(f, s);
		swung = swung || (left ? r.leftSwing : r.swing) != SwingVerdict::None;
		active = active || (left ? r.leftSwingActive : r.swingActive);
	}
	return swung;
}

void TestSwingsInMode() {
	std::printf("Swings through the mode\n");
	const HandSettings s = Settings();
	bool active = false;
	HandMode dry;
	Check(SwingSeen(dry, WorldFrame(false), s, false, active) && active, "out of the water a fast right hand swings");
	HandMode wet;
	Check(!SwingSeen(wet, WorldFrame(true), s, false, active) && !active,
	      "swimming, the hand empty: the same pull is no swing");
	HandMode leftDry;
	Check(SwingSeen(leftDry, WorldFrame(false), s, true, active), "out of the water the left hand swings too");
	HandMode leftWet;
	Check(!SwingSeen(leftWet, WorldFrame(true), s, true, active) && !active, "swimming: the left's pull is none");
	HandModeFrame armed = WorldFrame(true);
	armed.weaponSeen = WeaponSeen::Drawn;
	armed.equipped = EquippedKind::OneHand;
	HandMode fighting;
	Check(SwingSeen(fighting, armed, s, false, active), "swimming with a sword drawn: the sword still swings");
}

void TestArmSwingInMode() {
	std::printf("The arm-swing run through the mode\n");
	HandSettings s = Settings();
	s.armSwing.enabled = true;
	HandModeFrame f = WorldFrame(false);
	f.left.velocity = NiPoint3{0.0f, 0.0f, -1.2f};
	f.right.velocity = NiPoint3{0.0f, 0.0f, 1.2f};
	HandMode mode;
	HandModeResult r = mode.Update(f, s);
	Check(r.armSwinging && r.controls.run, "out of the water the arms against each other run");
	f.swimArms = true;
	r = mode.Update(f, s);
	Check(!r.armSwinging && !r.controls.run, "the frame the swim begins: the run is over at once");
	for (int i = 0; i < 30; ++i) {
		r = mode.Update(f, s);
	}
	Check(!r.armSwinging && !r.controls.run, "strokes against each other in water: no run");
	f.swimArms = false;
	r = mode.Update(f, s);
	Check(r.armSwinging && r.controls.run, "out of the water again: the arms run as before");
}

void TestGrabInMode() {
	std::printf("The grab through the mode\n");
	const HandSettings s = Settings();
	HandModeFrame f = WorldFrame(true);
	f.right.buttonsPressed = kGrip;
	f.left.buttonsPressed = kGrip;
	HandMode mode;
	HandModeResult r = mode.Update(f, s);
	Check(!r.grabWanted && !r.controls.grab, "both grips closed in water, nothing held: no grab");
	Check(r.rightHold && r.leftHold, "the holds the strokes read are still closed");
	f.swimArms = false;
	HandMode dry;
	r = dry.Update(f, s);
	Check(r.grabWanted, "the same grips out of the water: the grab");
	f.swimArms = true;
	f.holdingObject = true;
	r = mode.Update(f, s);
	Check(r.grabWanted, "holding a thing in water: the grab keeps it");
	f.holdingObject = false;
	f.weaponSeen = WeaponSeen::Drawn;
	f.equipped = EquippedKind::OneHand;
	f.left.buttonsPressed = 0;
	HandMode armed;
	r = armed.Update(f, s);
	Check(r.grabWanted && !r.grabWithLeftHand, "a sword drawn: the weapon hand's grip still grabs");
	f.right.buttonsPressed = 0;
	f.left.buttonsPressed = kGrip;
	r = armed.Update(f, s);
	Check(!r.grabWanted, "and the swimming other hand's does not");
}

void TestFistInMode() {
	std::printf("Fists through the mode\n");
	const HandSettings s = Settings();
	HandModeFrame f = WorldFrame(true);
	f.right.curlValid = true;
	for (int finger = 0; finger < 5; ++finger) {
		f.right.curl[finger] = 0.95f;
	}
	HandMode mode;
	bool readied = false;
	for (int i = 0; i < 60; ++i) {
		readied = readied || mode.Update(f, s).controls.readyWeapon;
	}
	Check(!readied, "a fist held in water: no ready-weapon key");
	f.swimArms = false;
	for (int i = 0; i < 60; ++i) {
		readied = readied || mode.Update(f, s).controls.readyWeapon;
	}
	Check(!readied, "out of the water, the hand still closed: none either");
	HandMode dry;
	for (int i = 0; i < 60; ++i) {
		readied = readied || dry.Update(f, s).controls.readyWeapon;
	}
	Check(readied, "the fist made out of the water: the key, as before");
}

void TestHolsterInWater() {
	std::printf("The holsters in water\n");
	const HandSettings s = Settings();
	HandModeFrame f = WorldFrame(true);
	f.equipped = EquippedKind::OneHand;
	f.equippedSlot = HolsterSlot::HipLeft;
	f.slotItem[static_cast<UInt32>(HolsterSlot::HipLeft)] = SlotItem::OneHand;
	f.slotWorn[static_cast<UInt32>(HolsterSlot::HipLeft)] = true;
	const HolsterSettings& zones = s.holster;
	const NiPoint3 hip{zones.oneHandZone.x, zones.oneHandZone.z, -zones.oneHandZone.y};
	f.right.position = hip;
	HandMode reach;
	reach.Update(f, s);
	f.right.buttonsPressed = kGrip;
	HandModeResult r = reach.Update(f, s);
	Check(r.holster.readyClick && r.controls.readyWeapon, "a grip closed at the hip in water: the weapon drawn");
	HandMode stroke;
	f.right.buttonsPressed = 0;
	f.right.position = NiPoint3{0.2f, -0.2f, -0.5f};
	stroke.Update(f, s);
	f.right.buttonsPressed = kGrip;
	stroke.Update(f, s);
	f.right.position = hip;
	r = stroke.Update(f, s);
	Check(!r.holster.readyClick && !r.controls.readyWeapon, "a catch in front pulled back to the hip: nothing drawn");
}

}  // namespace

int main() {
	TestQuietFor();
	TestBusyOf();
	TestArmsNow();
	TestFist();
	TestTabletTry();
	TestSwingsInMode();
	TestArmSwingInMode();
	TestGrabInMode();
	TestFistInMode();
	TestHolsterInWater();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
