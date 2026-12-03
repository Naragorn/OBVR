// Checks a hand's fit taken from its controller's grip pose
// (game/GripFitLogic.h): reading a render model component as a grip, the fit
// it asks for in either hand and with the roles swapped, whose fit a hand has
// from frame to frame, and when a controller is asked.
//
// The components are SteamVR's own answers (IVRRenderModels_006
// GetComponentState, mTrackingToComponentLocal, client 2.19.6 on Linux,
// 2026-12-03).

#include <cmath>
#include <cstdio>
#include <limits>

#include "game/GripFitLogic.h"

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %-5s %s\n", condition ? "ok" : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

using namespace obvr;
using namespace obvr::game;

bool Near(float a, float b, float within = 1.0e-3f) {
	return std::fabs(a - b) <= within;
}

bool Near(const NiPoint3& a, const NiPoint3& b, float within = 1.0e-3f) {
	return Near(a.x, b.x, within) && Near(a.y, b.y, within) && Near(a.z, b.z, within);
}

NiPoint3 Column(const NiMatrix33& m, int col) {
	return NiPoint3{m.data[0][col], m.data[1][col], m.data[2][col]};
}

struct Component {
	float m[3][4];
};

// {indexcontroller}valve_controller_knu_1_0_right "grip" and its left twin.
const Component kIndexRight{{{0.99933f, 0.01469f, 0.03344f, 0.0f},
                             {-0.00528f, 0.96407f, -0.26560f, -0.015f},
                             {-0.03614f, 0.26525f, 0.96350f, 0.13f}}};
const Component kIndexLeft{{{0.99933f, -0.01469f, -0.03344f, 0.0f},
                            {0.00528f, 0.96407f, -0.26560f, -0.015f},
                            {0.03614f, 0.26525f, 0.96350f, 0.13f}}};
// oculus_quest2_controller_right "openxr_grip" and "handgrip".
const Component kQuestRight{{{1.0f, 0.0f, 0.0f, -0.007f},
                             {0.0f, 0.93606f, -0.35184f, -0.00183f},
                             {0.0f, 0.35184f, 0.93606f, 0.10195f}}};
const Component kQuestHandgrip{{{1.0f, 0.0f, 0.0f, 0.0f},
                                {0.0f, 0.99614f, -0.08780f, 0.003f},
                                {0.0f, 0.08780f, 0.99614f, 0.097f}}};
// oculus_cv1_controller_right "grip": the grip button, properties 2.
const Component kRiftButton{{{-0.06976f, 0.0f, 0.99756f, -0.012f},
                             {0.0f, 1.0f, 0.0f, -0.00938f},
                             {-0.99756f, 0.0f, -0.06976f, 0.09077f}}};

const UInt32 kStaticVisible = 3;
const NiPoint3 kNoShared{0.0f, 0.0f, 0.0f};

ControllerGrip GripOf(const Component& c) {
	ControllerGrip grip;
	Check(ControllerGripFromComponent(c.m, kStaticVisible, grip), "  (the component reads as a grip)");
	return grip;
}

float RiseDegrees(const NiPoint3& v) {
	return std::atan2(v.z, std::sqrt(v.x * v.x + v.y * v.y)) * 180.0f / 3.14159265f;
}

void TestComponent() {
	std::printf("A render model component as a grip\n");
	ControllerGrip grip;
	Check(ControllerGripFromComponent(kIndexRight.m, kStaticVisible, grip), "the Index's grip is one");
	Check(Near(Column(grip.axes, 1), NiPoint3{-0.0334f, 0.9635f, 0.2656f}), "its fist's axis: forward, 15.4 degrees up");
	Check(Near(RiseDegrees(Column(grip.axes, 1)), 15.4f, 0.1f), "15.4 degrees");
	Check(Near(Column(grip.axes, 2), NiPoint3{0.9993f, 0.0361f, -0.0053f}), "the back of a right hand to the right");
	Check(Near(Column(grip.axes, 0), NiPoint3{-0.0147f, 0.2653f, -0.9641f}), "the knuckles forward and down");
	Check(Near(grip.originMetres, NiPoint3{0.0f, -0.13f, -0.015f}), "the fist's middle 13 cm back, 1.5 down");
	Check(ControllerGripFromComponent(kQuestRight.m, kStaticVisible, grip) &&
	          Near(RiseDegrees(Column(grip.axes, 1)), 20.6f, 0.1f),
	      "a Quest's openxr_grip rises 20.6 degrees");
	Check(Near(grip.originMetres, NiPoint3{-0.007f, -0.10195f, -0.00183f}), "its middle 10.2 cm back");

	std::printf("What is not a grip\n");
	ControllerGrip kept;
	kept.originMetres = NiPoint3{1.0f, 2.0f, 3.0f};
	Check(!ControllerGripFromComponent(kRiftButton.m, 2, kept), "a part that moves with a button");
	Check(!ControllerGripFromComponent(kRiftButton.m, kStaticVisible, kept), "a pose turned sideways, static or not");
	Check(!ControllerGripFromComponent(kIndexRight.m, 0, kept), "the Index's own without the static mark");
	Component far = kIndexRight;
	far.m[2][3] = 0.31f;
	Check(!ControllerGripFromComponent(far.m, kStaticVisible, kept), "a fist's middle 31 cm away");
	far.m[2][3] = 0.29f;
	Check(ControllerGripFromComponent(far.m, kStaticVisible, grip), "29 cm is taken");
	Component skew = kIndexRight;
	skew.m[0][0] = 0.9f;
	Check(!ControllerGripFromComponent(skew.m, kStaticVisible, kept), "an axis that is no unit");
	Component sheared = kQuestRight;
	sheared.m[1][0] = 0.1f;
	Check(!ControllerGripFromComponent(sheared.m, kStaticVisible, kept), "axes not square to each other");
	Component flipped = kQuestRight;
	for (int row = 0; row < 3; ++row) {
		flipped.m[row][1] = -flipped.m[row][1];
	}
	Check(!ControllerGripFromComponent(flipped.m, kStaticVisible, kept), "a frame turned inside out");
	Component backwards = kQuestRight;  // turned half round about its x: the fist's axis backwards
	for (int row = 0; row < 3; ++row) {
		backwards.m[row][1] = -backwards.m[row][1];
		backwards.m[row][2] = -backwards.m[row][2];
	}
	Check(!ControllerGripFromComponent(backwards.m, kStaticVisible, kept), "a fist pointing backwards");
	Component none = kIndexRight;
	none.m[1][1] = std::numeric_limits<float>::quiet_NaN();
	Check(!ControllerGripFromComponent(none.m, kStaticVisible, kept), "a number that is none");
	none = kIndexRight;
	none.m[0][3] = std::numeric_limits<float>::quiet_NaN();
	Check(!ControllerGripFromComponent(none.m, kStaticVisible, kept), "a place that is none");
	Check(Near(kept.originMetres, NiPoint3{1.0f, 2.0f, 3.0f}), "a refusal writes nothing");
}

void TestOtherHand() {
	std::printf("The other hand's controller\n");
	const ControllerGrip right = GripOf(kIndexRight);
	const ControllerGrip left = GripOf(kIndexLeft);
	const ControllerGrip mirrored = OtherHandsGrip(right);
	Check(Near(Column(mirrored.axes, 0), Column(left.axes, 0), 1.0e-4f) &&
	          Near(Column(mirrored.axes, 1), Column(left.axes, 1), 1.0e-4f) &&
	          Near(Column(mirrored.axes, 2), Column(left.axes, 2), 1.0e-4f) &&
	          Near(mirrored.originMetres, left.originMetres, 1.0e-4f),
	      "the right Index's grip mirrored is SteamVR's left one");
	const ControllerGrip back = OtherHandsGrip(mirrored);
	Check(Near(Column(back.axes, 0), Column(right.axes, 0), 1.0e-6f) &&
	          Near(Column(back.axes, 2), Column(right.axes, 2), 1.0e-6f) &&
	          Near(back.originMetres, right.originMetres, 1.0e-6f),
	      "twice is the grip itself");
	Check(Near(gripfit::Dot(gripfit::Cross(Column(mirrored.axes, 0), Column(mirrored.axes, 1)), Column(mirrored.axes, 2)),
	           1.0f),
	      "and still a rotation");
}

// The held sword as a fit puts it, in the controller's axes.
struct Held {
	NiPoint3 blade;
	NiPoint3 knuckles;
	NiPoint3 handleMetres;
};

Held HeldWith(const HandFitValues& fit, bool leftHand, const NiPoint3& shared) {
	const NiMatrix33 c = HandCalibration(fit.roll, fit.pitch, fit.yaw);
	const float side = leftHand ? -1.0f : 1.0f;  // the left bone is the right's mirrored in its z
	const NiMatrix33 hold = SwordHoldInBone();
	Held held;
	const NiPoint3 blade = Column(hold, 1);
	const NiPoint3 knuckles = Column(hold, 0);
	held.blade = c * NiPoint3{blade.x, blade.y, blade.z * side};
	held.knuckles = c * NiPoint3{knuckles.x, knuckles.y, knuckles.z * side};
	held.handleMetres = shared + fit.grip +
	                    c * NiPoint3{kHoldAttachMetres.x, kHoldAttachMetres.y, kHoldAttachMetres.z * side};
	return held;
}

void TestFit() {
	std::printf("The hold\n");
	const NiMatrix33 hold = SwordHoldInBone();
	Check(Near(Column(hold, 1), NiPoint3{0.2110f, 0.0310f, 0.9770f}, 2.0e-3f), "the blade as read");
	Check(Near(Column(hold, 0), NiPoint3{0.977f, -0.054f, -0.209f}, 2.0e-3f), "the knuckles as read");
	Check(Near(Column(hold, 2), NiPoint3{-0.046f, -0.998f, 0.042f}, 2.0e-3f), "the back of the hand the bone's -y");

	std::printf("The right hand on an Index controller\n");
	const ControllerGrip index = GripOf(kIndexRight);
	const HandFitValues right = HandFitFromGrip(index, false, false, kNoShared);
	Check(Near(right.roll, 8.08f, 0.15f) && Near(right.pitch, 62.26f, 0.15f) && Near(right.yaw, 98.34f, 0.15f),
	      "roll 8.1, pitch 62.3, yaw 98.3 degrees");
	Check(Near(right.grip, NiPoint3{0.0337f, -0.1797f, 0.0560f}, 1.0e-3f), "grip 0.034 -0.180 0.056 m");
	Held held = HeldWith(right, false, kNoShared);
	Check(Near(held.blade, Column(index.axes, 1), 1.0e-4f), "the blade lies along the fist's axis");
	Check(Near(held.knuckles, Column(index.axes, 0), 1.0e-4f), "its edge out of the knuckles");
	Check(Near(held.handleMetres, index.originMetres, 1.0e-4f), "its handle in the fist's middle");
	Check(FitReadsLikeAHand(right.grip, right.roll, right.pitch, right.yaw), "a fit that reads like a hand");

	std::printf("The built-in fit against it\n");
	HandFitValues builtIn;
	builtIn.yaw = 90.0f;
	held = HeldWith(builtIn, false, kNoShared);
	Check(Near(RiseDegrees(held.blade), 77.7f, 0.2f), "stands the blade 77.7 degrees up (measured the same in the game)");
	const NiPoint3 off = held.handleMetres - index.originMetres;
	Check(Near(std::sqrt(off.LengthSquared()), 0.221f, 0.003f), "22 cm from the fist's middle");

	std::printf("The left hand\n");
	const ControllerGrip indexLeft = GripOf(kIndexLeft);
	const HandFitValues left = HandFitFromGrip(indexLeft, true, false, kNoShared);
	held = HeldWith(left, true, kNoShared);
	Check(Near(held.blade, Column(indexLeft.axes, 1), 1.0e-4f), "the blade along the left fist's axis");
	Check(Near(held.knuckles, Column(indexLeft.axes, 0), 1.0e-4f), "its edge out of the left knuckles");
	Check(Near(held.handleMetres, indexLeft.originMetres, 1.0e-4f), "its handle in the left fist's middle");
	Check(Near(left.grip, NiPoint3{-right.grip.x, right.grip.y, right.grip.z}, 1.0e-4f),
	      "the right hand's grip mirrored");
	Check(Near(left.roll, 180.0f - right.roll, 0.01f) && Near(left.pitch, right.pitch, 0.01f) &&
	          Near(left.yaw, 180.0f - right.yaw, 0.01f),
	      "its angles the right's turned over, as 180/0/90 is 0/0/90's");

	std::printf("The shared grip\n");
	const NiPoint3 shared{0.0f, -0.02f, -0.04f};
	const HandFitValues withShared = HandFitFromGrip(index, false, false, shared);
	Check(Near(withShared.grip, right.grip - shared, 1.0e-6f), "comes off the own grip");
	Check(Near(HeldWith(withShared, false, shared).handleMetres, index.originMetres, 1.0e-4f),
	      "and the handle stays in the fist's middle");
	const HandFitValues leftShared = HandFitFromGrip(indexLeft, true, false, shared);
	Check(Near(HeldWith(leftShared, true, shared).handleMetres, indexLeft.originMetres, 1.0e-4f), "in the left hand too");

	std::printf("Left-handed play: the roles swapped\n");
	// The right hand's role on the left controller, the keys the right-hander's.
	const HandFitValues swappedRight = HandFitFromGrip(indexLeft, false, true, kNoShared);
	Check(Near(swappedRight.roll, right.roll, 0.01f) && Near(swappedRight.pitch, right.pitch, 0.01f) &&
	          Near(swappedRight.yaw, right.yaw, 0.01f) && Near(swappedRight.grip, right.grip, 1.0e-4f),
	      "the weapon hand's keys are the right-hander's");
	const HandFitValues swappedLeft = HandFitFromGrip(index, true, true, kNoShared);
	Check(Near(swappedLeft.roll, left.roll, 0.01f) && Near(swappedLeft.pitch, left.pitch, 0.01f) &&
	          Near(swappedLeft.yaw, left.yaw, 0.01f) && Near(swappedLeft.grip, left.grip, 1.0e-4f),
	      "the other hand's the right-hander's left");
	// As the pin places it (MirroredCalibration, MirroredGrip): on the real left controller.
	const NiMatrix33 pinned = MirroredCalibration(HandCalibration(swappedRight.roll, swappedRight.pitch, swappedRight.yaw), true);
	Check(Near(pinned * Column(SwordHoldInBone(), 1), Column(indexLeft.axes, 1), 1.0e-4f),
	      "and the mirrored hand's blade lies along the left controller's fist");
	Check(Near(MirroredGrip(swappedRight.grip, true) + pinned * kHoldAttachMetres, indexLeft.originMetres, 1.0e-4f),
	      "its handle in that fist's middle");

	std::printf("A Quest\n");
	const HandFitValues quest = HandFitFromGrip(GripOf(kQuestRight), false, false, kNoShared);
	Check(Near(quest.roll, 6.48f, 0.15f) && Near(quest.pitch, 57.11f, 0.15f) && Near(quest.yaw, 94.87f, 0.15f) &&
	          Near(quest.grip, NiPoint3{0.0245f, -0.1591f, 0.0644f}, 1.0e-3f),
	      "its openxr_grip: 6.5 / 57.1 / 94.9, grip 0.025 -0.159 0.064");
	Check(Near(RiseDegrees(HeldWith(HandFitFromGrip(GripOf(kQuestHandgrip), false, false, kNoShared), false, kNoShared).blade),
	           5.0f, 0.1f),
	      "its handgrip would lay the blade 5 degrees up");
}

HandFitValues Fit(float roll, float pitch, float yaw, float x, float y, float z) {
	HandFitValues v;
	v.roll = roll;
	v.pitch = pitch;
	v.yaw = yaw;
	v.grip = NiPoint3{x, y, z};
	return v;
}

void TestWhoseFit() {
	std::printf("Whose fit a hand has\n");
	const HandFitValues builtIn = Fit(0.0f, 0.0f, 90.0f, 0.0f, 0.0f, 0.0f);
	const HandFitValues index = Fit(8.0f, 62.0f, 98.0f, 0.03f, -0.18f, 0.056f);
	const HandFitValues quest = Fit(6.0f, 57.0f, 95.0f, 0.02f, -0.16f, 0.064f);
	const HandFitValues own = Fit(-2.0f, 45.0f, 98.0f, 0.03f, -0.15f, 0.04f);

	Check(SameFit(index, index) && !SameFit(index, quest), "two fits are the same when all six values are");
	for (int i = 0; i < 6; ++i) {
		HandFitValues one = index;
		(i == 0 ? one.roll : i == 1 ? one.pitch : i == 2 ? one.yaw : i == 3 ? one.grip.x : i == 4 ? one.grip.y : one.grip.z) +=
			0.001f;
		Check(!SameFit(one, index), "  one value changed is another fit");
	}

	GripFitSlot slot;
	Check(StepGripFit(slot, builtIn, builtIn) == GripFitAction::None && !slot.onFit,
	      "built-in values, the controller not known yet: nothing");
	Check(StepGripFit(slot, own, builtIn) == GripFitAction::None && !slot.onFit, "a fit of its own, not known: nothing");
	slot.known = true;
	slot.fit = index;
	Check(StepGripFit(slot, own, builtIn) == GripFitAction::None && !slot.onFit,
	      "a fit of its own stays when the controller is known");
	Check(StepGripFit(slot, builtIn, builtIn) == GripFitAction::Apply && slot.onFit && SameFit(slot.applied, index),
	      "built-in values take the controller's grip");
	Check(StepGripFit(slot, index, builtIn) == GripFitAction::None && slot.onFit, "and keep it, frame after frame");
	Check(StepGripFit(slot, builtIn, builtIn) == GripFitAction::Apply && slot.onFit,
	      "reset to the built-in values (or the INI read again): the grip again");
	slot.fit = quest;
	Check(StepGripFit(slot, index, builtIn) == GripFitAction::Apply && SameFit(slot.applied, quest) && slot.onFit,
	      "another controller in the hand: its grip");
	Check(StepGripFit(slot, quest, builtIn) == GripFitAction::None && slot.onFit, "kept");
	slot.known = false;
	Check(StepGripFit(slot, quest, builtIn) == GripFitAction::None && slot.onFit,
	      "a controller without a grip after it: the hand keeps what it has");
	Check(StepGripFit(slot, builtIn, builtIn) == GripFitAction::None && !slot.onFit,
	      "and after a reset it has the built-in fit, with no grip to take");
	slot.known = true;
	slot.fit = index;
	Check(StepGripFit(slot, builtIn, builtIn) == GripFitAction::Apply, "known again: taken");
	HandFitValues stepped = index;
	stepped.pitch += 1.0f;
	Check(StepGripFit(slot, stepped, builtIn) == GripFitAction::SaveOwn && !slot.onFit,
	      "one value stepped by hand: the six are the player's, saved once");
	Check(StepGripFit(slot, stepped, builtIn) == GripFitAction::None && !slot.onFit, "not twice");
	slot.fit = quest;
	Check(StepGripFit(slot, stepped, builtIn) == GripFitAction::None, "and no controller takes it back");
	Check(StepGripFit(slot, index, builtIn) == GripFitAction::None && !slot.onFit,
	      "not even when the player's values are an old grip's");

	GripFitSlot same;
	same.known = true;
	same.fit = builtIn;
	Check(StepGripFit(same, builtIn, builtIn) == GripFitAction::None && same.onFit,
	      "a grip that is the built-in fit: on it, nothing to write");
}

void TestAsking() {
	std::printf("Asking the controller\n");
	GripAsk ask;
	Check(!GripAskDue(ask, kNoGripDevice, false), "no controller in the hand: not asked");
	Check(GripAskDue(ask, 3, false), "a controller: asked at once");
	Check(!NoteGripAnswer(ask, GripAnswer::NoModel), "no name yet: not the last word");
	UInt32 waited = 0;
	while (!GripAskDue(ask, 3, false) && waited < 1000) {
		++waited;
	}
	Check(waited == kGripAskEveryFrames, "asked again 90 frames later");
	Check(NoteGripAnswer(ask, GripAnswer::Found), "found: the last word");
	bool again = false;
	for (int i = 0; i < 500; ++i) {
		again = again || GripAskDue(ask, 3, false);
	}
	Check(!again, "and never asked again");
	Check(GripAskDue(ask, 4, false), "another device in the hand: asked at once");
	Check(NoteGripAnswer(ask, GripAnswer::NoComponent), "named without a grip: the last word too");
	Check(!GripAskDue(ask, 4, false), "not asked again");
	Check(GripAskDue(ask, 4, true), "the roles swapped: asked again");
	Check(!GripAskDue(ask, kNoGripDevice, true) && !GripAskDue(ask, kNoGripDevice, false),
	      "the controller gone for a moment changes nothing");
	UInt32 asked = 1;
	bool last = NoteGripAnswer(ask, GripAnswer::NoModel);
	for (int frame = 0; frame < 100000 && !last; ++frame) {
		if (GripAskDue(ask, 4, true)) {
			++asked;
			last = NoteGripAnswer(ask, GripAnswer::NoModel);
		}
	}
	Check(last && asked == kGripAskTries, "a controller never named is given up after 40 tries");
	Check(!GripAskDue(ask, 4, true), "and left alone");
}

// What the first-fit guide may know of a hand, through the asking and the slot.
void TestState() {
	std::printf("What is known of a hand's fit\n");
	GripAsk ask;
	GripFitSlot slot;
	Check(GripFitStateOf(ask, slot) == GripFitState::Unknown, "no controller in the hand yet: unknown");
	Check(GripAskDue(ask, 3, false), "a controller: asked");
	Check(GripFitStateOf(ask, slot) == GripFitState::Unknown, "asked, not answered: unknown");
	Check(!NoteGripAnswer(ask, GripAnswer::NoModel) && GripFitStateOf(ask, slot) == GripFitState::Unknown,
	      "no name yet, asked again later: still unknown");
	GripAsk named = ask;
	Check(NoteGripAnswer(named, GripAnswer::NoComponent) && GripFitStateOf(named, slot) == GripFitState::Without,
	      "named without a grip pose: settled without");
	GripAsk never = ask;
	bool last = false;
	for (int frame = 0; frame < 100000 && !last; ++frame) {
		if (GripAskDue(never, 3, false)) {
			last = NoteGripAnswer(never, GripAnswer::NoModel);
		}
	}
	Check(last && GripFitStateOf(never, slot) == GripFitState::Without, "never named, given up: settled without");
	GripAsk found = ask;
	NoteGripAnswer(found, GripAnswer::Found);
	slot.known = true;
	slot.fit = HandFitValues{8.0f, 62.0f, 98.0f, NiPoint3{0.03f, -0.18f, 0.06f}};
	const HandFitValues builtIn{0.0f, 0.0f, 90.0f, NiPoint3{0.0f, 0.0f, 0.0f}};
	const HandFitValues own{-10.0f, 54.0f, 86.0f, NiPoint3{0.03f, -0.19f, 0.05f}};
	GripFitSlot kept = slot;
	Check(StepGripFit(kept, own, builtIn) == GripFitAction::None &&
	          GripFitStateOf(found, kept) == GripFitState::Without,
	      "a grip found, the hand on values of its own: settled without");
	Check(StepGripFit(slot, builtIn, builtIn) == GripFitAction::Apply &&
	          GripFitStateOf(found, slot) == GripFitState::OnGrip,
	      "a grip found, the hand at the built-in values: on the grip");
	Check(GripFitStateOf(GripAsk{}, slot) == GripFitState::OnGrip, "on the grip counts whatever the asking says");
	Check(StepGripFit(slot, own, builtIn) == GripFitAction::SaveOwn &&
	          GripFitStateOf(found, slot) == GripFitState::Without,
	      "changed by hand from the grip: settled without");
	GripAsk gone = found;
	Check(!GripAskDue(gone, kNoGripDevice, false) && GripFitStateOf(gone, kept) == GripFitState::Without,
	      "the controller gone for a moment: what was settled stays");
	GripAsk other = found;
	Check(GripAskDue(other, 5, false) && GripFitStateOf(other, kept) == GripFitState::Unknown,
	      "another controller in a hand not on a grip: unknown until it answers");
}

void TestFirstFit() {
	std::printf("The first-fit guide\n");
	const GripFitState unknown = GripFitState::Unknown, onGrip = GripFitState::OnGrip, without = GripFitState::Without;
	Check(!HandsCountFitted(false, false, false, without, without),
	      "nothing kept, no own grips, no grip to take: not fitted, the guide is due");
	Check(HandsCountFitted(false, false, false, unknown, unknown), "nothing known of the controllers yet: the guide waits");
	Check(HandsCountFitted(false, false, false, onGrip, onGrip) && HandsCountFitted(false, true, true, onGrip, onGrip),
	      "both hands on their controllers' grips: nothing to fit");
	Check(!HandsCountFitted(false, true, false, onGrip, without) && !HandsCountFitted(false, false, true, without, onGrip),
	      "one hand on its grip, the other without one: the guide is due");
	Check(HandsCountFitted(false, true, false, onGrip, unknown) && HandsCountFitted(false, false, false, unknown, onGrip),
	      "one hand on its grip, the other's controller not seen yet: nothing to fit");
	Check(!HandsCountFitted(false, false, false, without, unknown) && !HandsCountFitted(false, false, false, unknown, without),
	      "one hand without a grip, the other's controller not seen yet: the guide is due");
	Check(HandsCountFitted(true, false, false, without, without) && HandsCountFitted(true, true, true, onGrip, onGrip) &&
	          HandsCountFitted(true, false, false, unknown, unknown),
	      "a fit kept in the window: fitted, whatever the controllers");
	Check(HandsCountFitted(false, true, false, without, without) && HandsCountFitted(false, false, true, without, without),
	      "an older fit's own grip in either hand: fitted");
	Check(HandsCountFitted(false, true, false, unknown, unknown) && HandsCountFitted(false, false, true, unknown, without),
	      "an own grip before the controllers answered: fitted");
	Check(HandsCountFitted(false, true, true, onGrip, without) && HandsCountFitted(false, true, true, without, onGrip),
	      "one grip the controller's, the other the player's: fitted");
}

}  // namespace

int main() {
	TestComponent();
	TestOtherHand();
	TestFit();
	TestWhoseFit();
	TestAsking();
	TestState();
	TestFirstFit();
	std::printf("%s\n", g_failures == 0 ? "all checks passed" : "CHECKS FAILED");
	return g_failures == 0 ? 0 : 1;
}
