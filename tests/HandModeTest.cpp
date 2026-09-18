#include <initializer_list>
// Checks the hand-tracked mode's pure decisions: the gestures, the swing
// detector, the held heavy attack, the trigger and button edges, the stick
// directions, the control planner in and out of menus, the laser's hit on
// a wrist quad, the cursor step, and the wrist transform.

#include <cstdio>

#include "vr/HandInput.h"
#include "game/MenuType.h"
#include "render/OverlayPlacement.h"
#include "render/LeafFacing.h"
#include "render/LeafAudit.h"
#include <limits>
#include "game/NodeNameList.h"
#include "vr/ControllerActions.h"
#include "vr/HandMode.h"
#include "vr/OpenVRTypes.h"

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

bool Near(float a, float b, float eps = 0.001f) { return a - b < eps && b - a < eps; }

void TestGestures() {
	std::printf("Gestures\n");
	GestureThresholds t;
	Check(IsBlockGesture(NiPoint3{-0.1f, 0.3f, -0.2f}, t), "a hand up and out in front blocks");
	Check(!IsBlockGesture(NiPoint3{-0.1f, 0.3f, -0.6f}, t), "a hand hanging low does not");
	Check(!IsBlockGesture(NiPoint3{-0.1f, 0.05f, -0.2f}, t), "a hand at the chest does not");
	Check(IsReachBackGesture(NiPoint3{0.2f, -0.15f, -0.1f}, t), "a hand behind the head reaches back");
	Check(!IsReachBackGesture(NiPoint3{0.2f, 0.3f, -0.1f}, t), "a hand in front does not");
	Check(!IsReachBackGesture(NiPoint3{0.2f, -0.15f, -0.6f}, t), "a hand behind but low does not");
}

void TestSpeedAndSwing() {
	std::printf("Speed and swing\n");
	GestureThresholds t;
	Check(Near(HandSpeed(NiPoint3{0, 0, 0}, NiPoint3{0.03f, 0, 0}, 0.01f), 3.0f),
	      "three centimetres in ten milliseconds is three metres a second");
	Check(HandSpeed(NiPoint3{0, 0, 0}, NiPoint3{1, 0, 0}, 0.0f) == 0.0f, "no time is no speed");

	SwingDetector d;
	Check(StepSwing(d, 0.5f, t) == SwingVerdict::None, "a slow hand is idle");
	Check(StepSwing(d, 2.0f, t) == SwingVerdict::None, "a fast hand starts a swing, no verdict yet");
	Check(d.swinging, "and is swinging");
	Check(StepSwing(d, 2.5f, t) == SwingVerdict::None, "still swinging");
	Check(StepSwing(d, 0.3f, t) == SwingVerdict::Light, "slowing down ends it as a light swing");
	Check(!d.swinging, "and the detector is idle again");

	Check(StepSwing(d, 2.0f, t) == SwingVerdict::None, "a second swing starts");
	Check(StepSwing(d, 4.0f, t) == SwingVerdict::None, "peaks above the heavy speed");
	Check(StepSwing(d, 0.2f, t) == SwingVerdict::Heavy, "and ends heavy");

	HeldControl h;
	Check(!StepHeld(h, 0.016f), "nothing held reports nothing");
	HoldFor(h, 0.04f);
	Check(StepHeld(h, 0.016f), "held on the first frame");
	Check(StepHeld(h, 0.016f), "and the second");
	Check(StepHeld(h, 0.016f), "and the third");
	Check(!StepHeld(h, 0.016f), "released after the time is spent");
	HoldFor(h, 0.6f);
	HoldFor(h, 0.05f);
	Check(h.secondsLeft > 0.5f, "a shorter hold never cuts a longer one short");
}

void TestEdges() {
	std::printf("Edges\n");
	TriggerEdge e;
	Check(!StepTrigger(e, 0.4f), "a resting finger is not a press");
	Check(StepTrigger(e, 0.6f), "past the press point it is");
	Check(StepTrigger(e, 0.45f), "and stays pressed inside the hysteresis");
	Check(!StepTrigger(e, 0.3f), "until released");

	ButtonEdge b;
	Check(StepRisingEdge(b, true), "the frame a button goes down");
	Check(!StepRisingEdge(b, true), "not while it stays down");
	Check(!StepRisingEdge(b, false), "not when it comes up");
	Check(StepRisingEdge(b, true), "and again on the next press");

	StickDirections d = StickToDirections(0.1f, 0.9f, 0.4f);
	Check(d.forward && !d.back && !d.left && !d.right, "a stick pushed forward is forward");
	d = StickToDirections(-0.8f, -0.8f, 0.4f);
	Check(d.back && d.left && !d.forward && !d.right, "a diagonal is two directions");
	d = StickToDirections(0.2f, -0.2f, 0.4f);
	Check(!d.forward && !d.back && !d.left && !d.right, "inside the dead zone is nothing");
}

void TestPlanner() {
	std::printf("Planner\n");
	HandFrameInput in;
	in.rightValid = true;
	in.leftValid = true;
	in.rightTrigger = true;
	in.leftGrip = true;
	in.blockGesture = true;
	in.leftThumbY = 1.0f;
	in.rightThumbX = -0.5f;
	HandControlsWanted w = PlanHandControls(in, 0.4f);
	Check(w.attack, "the right trigger attacks");
	Check(w.grab && !w.activate, "the left grip grabs without activating");
	Check(w.block, "the raised left hand blocks");
	Check(w.move.forward, "the left stick walks");
	Check(Near(w.turn, -0.5f), "the right stick turns");
	Check(!w.menuClick && !w.cast && !w.activate, "nothing else is pressed");

	in.rightTrigger = false;
	in.swingAttackHeld = true;
	w = PlanHandControls(in, 0.4f);
	Check(w.attack, "a swing attacks without the trigger");

	HandFrameInput menu;
	menu.menuMode = true;
	menu.rightValid = true;
	menu.leftValid = true;
	menu.rightTrigger = true;
	menu.leftThumbY = 1.0f;
	menu.blockGesture = true;
	menu.leftMenuButton = true;
	w = PlanHandControls(menu, 0.4f);
	Check(w.menuClick && !w.attack, "in a menu the trigger clicks and does not attack");
	Check(!w.move.forward && !w.block, "and neither walks nor blocks");
	Check(w.menu, "the left menu button closes the menu");

	HandFrameInput oneHand;
	oneHand.rightValid = true;
	oneHand.leftValid = false;
	oneHand.leftGrip = true;
	oneHand.blockGesture = true;
	w = PlanHandControls(oneHand, 0.4f);
	Check(!w.activate && !w.block, "an untracked left hand presses nothing");

	HandFrameInput gated;
	gated.rightValid = true;
	gated.rightTrigger = true;
	gated.drawBlocked = true;
	w = PlanHandControls(gated, 0.4f);
	Check(!w.attack, "a blocked draw does not attack on the trigger");
	gated.swingAttackHeld = true;
	w = PlanHandControls(gated, 0.4f);
	Check(w.attack, "but a swing still does");

	HandFrameInput motion;
	motion.rightValid = true;
	motion.rightTrigger = true;
	motion.meleeByMotion = true;
	w = PlanHandControls(motion, 0.4f);
	Check(!w.attack, "with a swung weapon striking by motion the trigger does not attack");
	Check(w.turn == 0.0f && !w.grab, "and nothing else changes");
	motion.rightGrip = true;
	w = PlanHandControls(motion, 0.4f);
	Check(w.grab, "the grip still grabs");
}

void TestGamepadPlanner() {
	std::printf("The gamepad layout\n");
	GamepadInput in;
	in.rightValid = true;
	in.leftValid = true;
	in.rightTrigger = true;
	in.leftTrigger = true;
	in.rightGrip = true;
	in.leftGrip = true;
	in.rightA = true;
	in.leftA = true;
	in.rightB = true;
	in.leftB = true;
	in.rightStickClick = true;
	in.leftStickClick = true;
	in.rightTrackpadClick = true;
	in.leftTrackpadClick = true;
	in.leftThumbX = -0.9f;
	in.leftThumbY = 0.0f;
	in.rightThumbX = 0.7f;
	HandControlsWanted w = PlanGamepadControls(in, 0.4f);
	Check(w.attack && w.block, "the triggers attack and block");
	Check(w.cast && w.grab, "the grips cast and grab");
	Check(w.jump && w.activate, "the A buttons jump and activate");
	Check(w.escape && w.menu, "the B buttons are Escape and Tab");
	Check(w.togglePov && w.sneak, "the stick clicks switch the view and sneak");
	Check(w.readyWeapon && w.quickMenu, "the trackpad clicks ready the weapon and open the quick menu");
	Check(w.move.left && !w.move.right && !w.move.forward, "the left stick walks");
	Check(Near(w.turn, 0.7f), "the right stick turns");
	Check(!w.menuClick, "no menu click in the world");

	GamepadInput one;
	one.rightValid = true;
	one.leftTrigger = true;
	one.leftA = true;
	one.leftThumbY = 1.0f;
	w = PlanGamepadControls(one, 0.4f);
	Check(!w.block && !w.activate && !w.move.forward, "an untracked left hand presses nothing");
	GamepadInput none;
	w = PlanGamepadControls(none, 0.4f);
	Check(!w.attack && !w.jump && w.turn == 0.0f, "nothing tracked presses nothing");

	// The gamepad in the world through the mode itself: the tapped buttons
	// are edges, held ones are held, the stick chord still opens OBVR's menu.
	HandSettings settings;
	settings.enabled = false;
	HandModeFrame frame;
	frame.headValid = true;
	frame.menusOnly = true;
	frame.menuMode = false;
	frame.right.valid = true;
	frame.left.valid = true;
	HandMode mode;
	frame.right.buttonsPressed = 1ull << openvr::kButtonIndexB;
	frame.left.buttonsPressed = 1ull << openvr::kButtonIndexA;
	HandModeResult r = mode.Update(frame, settings);
	Check(r.controlsActive && r.controls.escape && r.controls.activate, "right B is Escape, left A activates");
	r = mode.Update(frame, settings);
	Check(!r.controls.escape && r.controls.activate, "Escape once, activate held");
	frame.right.buttonsPressed = 1ull << openvr::kButtonIndexJoystick;
	frame.left.buttonsPressed = 0;
	r = mode.Update(frame, settings);
	Check(!r.controls.togglePov, "a stick click waits for its release");
	frame.right.buttonsPressed = 0;
	r = mode.Update(frame, settings);
	Check(r.controls.togglePov, "released alone, it switches the view");
	frame.right.buttonsPressed = 1ull << openvr::kButtonIndexTrackpad;
	r = mode.Update(frame, settings);
	Check(r.controls.readyWeapon, "the right trackpad click readies the weapon");
	frame.right.buttonsPressed = 0;
	mode.Update(frame, settings);
	frame.right.buttonsPressed = 1ull << openvr::kButtonIndexJoystick;
	frame.left.buttonsPressed = 1ull << openvr::kButtonIndexJoystick;
	r = mode.Update(frame, settings);
	Check(r.settingsMenuToggle && !r.controls.togglePov && !r.controls.sneak,
	      "both sticks together: OBVR's menu, no view switch, no sneak");
	frame.right.buttonsPressed = 0;
	frame.left.buttonsPressed = 0;
	r = mode.Update(frame, settings);
	Check(!r.controls.togglePov && !r.controls.sneak, "and their release fires nothing");
}

void TestStrikeByMotion() {
	std::printf("The swing for the strikes by motion\n");
	HandSettings settings;
	settings.enabled = true;
	HandModeFrame frame;
	frame.headValid = true;
	frame.dtSeconds = 0.01f;
	frame.right.valid = true;
	frame.right.position = NiPoint3{0.3f, -0.2f, -0.5f};
	frame.meleeInHand = true;
	HandMode mode;

	HandModeResult r = mode.Update(frame, settings);
	Check(r.strikeByMotion && !r.swingActive && r.swingSerial == 0,
	      "a melee weapon in hand: strikes by motion, no swing yet");

	// Three centimetres in ten milliseconds: three metres a second, a swing.
	frame.right.position = NiPoint3{0.33f, -0.2f, -0.5f};
	r = mode.Update(frame, settings);
	Check(r.swingActive && r.swingSerial == 1 && !r.swingHeavy, "a fast hand starts swing one, light");
	Check(!r.controls.attack && r.swing == SwingVerdict::None,
	      "and presses no attack control");
	frame.right.position = NiPoint3{0.37f, -0.2f, -0.5f};  // four metres a second
	r = mode.Update(frame, settings);
	Check(r.swingActive && r.swingHeavy && r.swingSerial == 1,
	      "past the heavy speed the same swing is heavy");
	frame.right.position = NiPoint3{0.371f, -0.2f, -0.5f};  // slowed down
	r = mode.Update(frame, settings);
	Check(!r.swingActive && r.swing == SwingVerdict::Heavy && !r.controls.attack,
	      "the swing ends heavy without holding the control");
	r = mode.Update(frame, settings);
	Check(!r.controls.attack, "and nothing is held after it either");
	frame.right.position = NiPoint3{0.40f, -0.2f, -0.5f};
	r = mode.Update(frame, settings);
	Check(r.swingActive && r.swingSerial == 2, "the next swing is number two");

	// The same swing with the attack control: no melee weapon in hand (a
	// bow, say) or strikes by motion switched off.
	frame.meleeInHand = false;
	HandMode byControl;
	frame.right.position = NiPoint3{0.3f, -0.2f, -0.5f};
	byControl.Update(frame, settings);
	frame.right.position = NiPoint3{0.34f, -0.2f, -0.5f};
	r = byControl.Update(frame, settings);
	Check(!r.strikeByMotion && r.swingActive, "without a melee weapon the swing is by control");
	frame.right.position = NiPoint3{0.341f, -0.2f, -0.5f};
	r = byControl.Update(frame, settings);
	Check(r.swing == SwingVerdict::Heavy && r.controls.attack,
	      "and a heavy swing holds the attack control as before");

	settings.motionHits = false;
	frame.meleeInHand = true;
	HandMode switchedOff;
	frame.right.position = NiPoint3{0.3f, -0.2f, -0.5f};
	switchedOff.Update(frame, settings);
	frame.right.position = NiPoint3{0.32f, -0.2f, -0.5f};
	r = switchedOff.Update(frame, settings);
	Check(!r.strikeByMotion && r.swingActive, "switched off, a melee weapon swings by control");
	frame.right.position = NiPoint3{0.321f, -0.2f, -0.5f};
	r = switchedOff.Update(frame, settings);
	Check(r.swing == SwingVerdict::Light && r.controls.attack, "and a light swing taps it");
}

void TestLaser() {
	std::printf("Laser\n");
	// A quad one metre ahead, facing the origin, half a metre wide, a
	// quarter high, showing 1000x500 pixels.
	const NiPoint3 centre{0.0f, 0.0f, -1.0f};
	const NiPoint3 right{1.0f, 0.0f, 0.0f};
	const NiPoint3 up{0.0f, 1.0f, 0.0f};
	LaserHit hit = LaserOnQuad(NiPoint3{0, 0, 0}, NiPoint3{0, 0, -1}, centre, right, up, 0.5f,
	                           0.25f, 1000.0f, 500.0f);
	Check(hit.hit && Near(hit.pixelX, 500.0f) && Near(hit.pixelY, 250.0f),
	      "straight ahead hits the middle pixel");
	hit = LaserOnQuad(NiPoint3{0.2f, 0.1f, 0}, NiPoint3{0, 0, -1}, centre, right, up, 0.5f, 0.25f,
	                  1000.0f, 500.0f);
	Check(hit.hit && Near(hit.pixelX, 900.0f) && Near(hit.pixelY, 50.0f),
	      "right and up on the quad is right and up in pixels");
	hit = LaserOnQuad(NiPoint3{0.4f, 0, 0}, NiPoint3{0, 0, -1}, centre, right, up, 0.5f, 0.25f,
	                  1000.0f, 500.0f);
	Check(!hit.hit, "past the edge misses");
	hit = LaserOnQuad(NiPoint3{0, 0, 0}, NiPoint3{0, 0, 1}, centre, right, up, 0.5f, 0.25f,
	                  1000.0f, 500.0f);
	Check(!hit.hit, "pointing away misses");
	hit = LaserOnQuad(NiPoint3{0, 0, 0}, NiPoint3{1, 0, 0}, centre, right, up, 0.5f, 0.25f,
	                  1000.0f, 500.0f);
	Check(!hit.hit, "a ray along the quad misses");

	Check(CursorStep(100.0f, 200.0f, 0.5f, 60.0f) == 50, "half the way, under the cap");
	Check(CursorStep(0.0f, 1000.0f, 0.5f, 60.0f) == 60, "capped");
	Check(CursorStep(500.0f, 100.0f, 0.5f, 60.0f) == -60, "capped the other way");
	Check(CursorStep(10.0f, 10.0f, 0.5f, 60.0f) == 0, "no distance, no step");
}

void TestPoke() {
	std::printf("Poke\n");
	// The same quad the laser test uses: one metre ahead, facing the origin,
	// half a metre wide, a quarter high, 1000x500 pixels. Its front is +z,
	// towards the origin.
	const NiPoint3 centre{0.0f, 0.0f, -1.0f};
	const NiPoint3 right{1.0f, 0.0f, 0.0f};
	const NiPoint3 up{0.0f, 1.0f, 0.0f};
	const auto sample = [&](float x, float y, float z) {
		return PokeOnQuad(NiPoint3{x, y, z}, centre, right, up, 0.5f, 0.25f, 1000.0f, 500.0f);
	};

	PokeSample s = sample(0.0f, 0.0f, -0.95f);
	Check(s.inside && Near(s.depth, 0.05f) && Near(s.pixelX, 500.0f) && Near(s.pixelY, 250.0f),
	      "a tip five centimetres before the middle is inside, at the middle pixel");
	s = sample(0.2f, 0.1f, -1.02f);
	Check(s.inside && Near(s.depth, -0.02f) && Near(s.pixelX, 900.0f) && Near(s.pixelY, 50.0f),
	      "pushed through by two centimetres is a negative depth at the right pixel");
	s = sample(0.4f, 0.0f, -0.99f);
	Check(!s.inside, "past the edge is outside");
	s = PokeOnQuad(NiPoint3{0, 0, -0.99f}, centre, right, up, 0.0f, 0.25f, 1000.0f, 500.0f);
	Check(!s.inside, "a quad with no width takes no poke");

	// The state machine.
	PokeThresholds t;  // hover 0.10, press 0.015, release 0.04, through 0.06
	PokeState state;
	PokeVerdict v = StepPoke(state, sample(0.0f, 0.0f, -0.5f), t);
	Check(!v.hover && !v.press && !v.held, "half a metre out: nothing");
	v = StepPoke(state, sample(0.0f, 0.0f, -0.92f), t);
	Check(v.hover && !v.press && !v.held, "within hover: the cursor follows, no click");
	v = StepPoke(state, sample(0.0f, 0.0f, -0.99f), t);
	Check(v.hover && v.press && v.held, "touching: one press");
	v = StepPoke(state, sample(0.0f, 0.0f, -0.995f), t);
	Check(v.hover && !v.press && v.held, "held on the surface: no second press");
	v = StepPoke(state, sample(0.0f, 0.0f, -0.97f), t);
	Check(v.hover && !v.press && v.held, "three centimetres out is still held (hysteresis)");
	v = StepPoke(state, sample(0.0f, 0.0f, -0.95f), t);
	Check(v.hover && !v.press && !v.held, "past release: let go, still hovering");
	v = StepPoke(state, sample(0.0f, 0.0f, -0.99f), t);
	Check(v.press, "and touching again presses again");
	v = StepPoke(state, sample(0.0f, 0.0f, -1.1f), t);
	Check(!v.hover && !v.press && !v.held, "ten centimetres behind the quad is a hand behind it");
	v = StepPoke(state, sample(0.0f, 0.0f, -0.99f), t);
	Check(v.press, "coming back from behind presses afresh");
	v = StepPoke(state, sample(0.4f, 0.0f, -0.99f), t);
	Check(!v.hover && !v.held, "sliding off the edge releases");
	state = PokeState{};
	v = StepPoke(state, sample(0.0f, 0.0f, -1.03f), t);
	Check(v.press && v.held, "arriving already three centimetres through still presses");
}

void TestStickChord() {
	std::printf("Stick chord\n");
	StickChordState s;
	StickChordVerdict v = StepStickChord(s, true, false);
	Check(!v.rightClick && !v.leftClick && !v.both, "the right stick down alone fires nothing yet");
	v = StepStickChord(s, false, false);
	Check(v.rightClick && !v.leftClick && !v.both, "released alone: the right click");
	v = StepStickChord(s, false, true);
	v = StepStickChord(s, false, false);
	Check(v.leftClick && !v.rightClick, "the left stick likewise");

	v = StepStickChord(s, true, false);
	v = StepStickChord(s, true, true);
	Check(v.both && !v.rightClick && !v.leftClick, "the left joining the right is the chord");
	v = StepStickChord(s, true, true);
	Check(!v.both, "held together it fires once");
	v = StepStickChord(s, true, false);
	Check(!v.leftClick && !v.both, "the left releasing after a chord is no click");
	v = StepStickChord(s, false, false);
	Check(!v.rightClick && !v.both, "nor is the right");
	v = StepStickChord(s, true, true);
	Check(v.both, "and both down again from nothing is a chord again");
	v = StepStickChord(s, false, false);
	v = StepStickChord(s, false, false);
	Check(!v.rightClick && !v.leftClick && !v.both, "nothing down, nothing fires");
}

void TestStickNav() {
	std::printf("Stick navigation\n");
	StickNavState s;
	StickNavVerdict v = StepStickNav(s, 0.0f, 0.9f, 0.4f);
	Check(v.up && !v.down && !v.left && !v.right, "pushed up: up once");
	v = StepStickNav(s, 0.0f, 0.9f, 0.4f);
	Check(!v.up, "held up: nothing more");
	v = StepStickNav(s, 0.0f, 0.1f, 0.4f);
	Check(!v.up && !v.down, "in the dead zone: nothing");
	v = StepStickNav(s, 0.0f, 0.9f, 0.4f);
	Check(v.up, "up again after coming back");
	v = StepStickNav(s, -0.9f, -0.9f, 0.4f);
	Check(v.down && v.left && !v.up && !v.right, "down-left: both directions at once");
	v = StepStickNav(s, 0.9f, 0.0f, 0.4f);
	Check(v.right && !v.left && !v.down, "swinging to the right: right, the others let go");
}

void TestMenuHandAndSettingsMenu() {
	std::printf("Menu hand and OBVR's menu\n");
	HandSettings settings;
	settings.enabled = true;
	HandModeFrame frame;
	frame.headValid = true;
	frame.menuMode = true;
	frame.right.valid = true;
	frame.left.valid = true;
	HandMode mode;

	HandModeResult r = mode.Update(frame, settings);
	Check(r.menuOnWrist && r.menuWristRight, "by default the menu hangs on the right wrist");
	settings.menuOnRight = false;
	r = mode.Update(frame, settings);
	Check(r.menuOnWrist && !r.menuWristRight, "MenuOnRight=0 hangs it on the left");
	Check(r.laserVisible && r.laserRight, "the right hand points at it, with the beam");
	frame.left.valid = false;
	r = mode.Update(frame, settings);
	Check(!r.menuOnWrist, "and with that hand lost the menu leaves the wrist");
	frame.left.valid = true;
	frame.inWorld = false;
	r = mode.Update(frame, settings);
	Check(!r.menuOnWrist, "before a game is loaded the menu stays off the wrist");
	Check(r.laserVisible && r.laserRight, "and the right hand points at the big quad");
	frame.inWorld = true;

	// Both sticks: the chord toggles OBVR's menu; while it is open a stick
	// scrolls and nothing reaches the game.
	frame.left.valid = true;
	frame.menuMode = false;
	mode.Update(frame, settings); // neutral sample after leaving the game menu
	frame.right.buttonsPressed = 1ull << openvr::kButtonIndexJoystick;
	r = mode.Update(frame, settings);
	Check(!r.settingsMenuToggle && !r.controls.readyWeapon,
	      "one stick down: no toggle, and its own click waits");
	frame.left.buttonsPressed = 1ull << openvr::kButtonIndexJoystick;
	r = mode.Update(frame, settings);
	Check(r.settingsMenuToggle, "both down: the toggle");
	frame.right.buttonsPressed = 0;
	frame.left.buttonsPressed = 0;
	r = mode.Update(frame, settings);
	Check(!r.settingsMenuToggle && !r.controls.readyWeapon && !r.controls.quickMenu,
	      "released after a chord: nothing else fires");

	frame.settingsMenuOpen = true;
	mode.Update(frame, settings); // fresh menu input starts after neutral
	frame.left.thumbY = 0.9f;
	frame.right.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(r.settingsNav.up && !r.controls.move.forward && !r.controls.attack,
	      "menu open: the stick is an arrow key, the trigger and the walk stay off");
	Check(r.controlsActive, "and the controls are actively released rather than left");
	frame.settingsMenuOpen = false;
	frame.left.thumbY = 0.0f;
	frame.right.trigger = 0.0f;
	r = mode.Update(frame, settings);
	Check(!r.settingsNav.up && !r.settingsNav.down, "menu closed: no arrows");
}

// A quad a metre ahead of an unturned head, 0.8 wide, showing 800x600.
HandModeFrame BigQuadFrame() {
	HandModeFrame frame;
	frame.headValid = true;
	frame.menuMode = true;
	frame.inWorld = false;
	frame.layerPixelsWidth = 800.0f;
	frame.layerPixelsHeight = 600.0f;
	frame.cursorValid = true;
	frame.cursorX = 400.0f;
	frame.cursorY = 300.0f;
	frame.menuQuad.valid = true;
	frame.menuQuad.centre = NiPoint3{0.0f, 0.0f, -1.0f};
	frame.menuQuad.right = NiPoint3{1.0f, 0.0f, 0.0f};
	frame.menuQuad.up = NiPoint3{0.0f, 1.0f, 0.0f};
	frame.menuQuad.width = 0.8f;
	frame.menuQuad.height = 0.6f;
	frame.right.valid = true;
	frame.right.position = NiPoint3{0.1f, -0.1f, 0.0f};  // a little right and below the eyes
	return frame;
}

void TestLaserOnBigQuad() {
	std::printf("The laser on the big quad\n");
	HandSettings settings;
	settings.enabled = true;
	HandModeFrame frame = BigQuadFrame();
	HandMode mode;

	// Pointing straight ahead from 0.1 right, 0.1 down: the hit is 0.1 right
	// of and 0.1 below the quad's centre - pixel 500, 400 - and the cursor
	// at the middle steps towards it by the gain.
	HandModeResult r = mode.Update(frame, settings);
	Check(r.laserHit, "the ray meets the quad");
	Check(r.cursorDx >= 49 && r.cursorDx <= 50 && r.cursorDy >= 49 && r.cursorDy <= 50,
	      "and the cursor walks half the way there");
	Check(r.laserVisible && r.laserRight && Near(r.laserLengthMetres, 1.0f, 0.01f),
	      "the beam is the right hand's and reaches the quad");
	Check(!r.menuOnWrist, "nothing on a wrist");

	frame.right.valid = false;
	frame.left.valid = true;
	frame.left.position = NiPoint3{0.0f, 0.0f, 0.0f};
	r = mode.Update(frame, settings);
	Check(r.laserHit && !r.laserRight && r.cursorDx == 0 && r.cursorDy == 0,
	      "only the left hand tracked: it points, dead centre");

	// The right hand back, its trigger pulled: that pull takes the pointer
	// back from the left hand and is spent on the move. The menu buttons are
	// Tab and Escape regardless.
	frame.right.valid = true;
	mode.Update(frame, settings); // tracked neutral re-arms the recovered hand
	frame.right.trigger = 1.0f;
	frame.left.buttonsPressed = 1ull << openvr::kButtonApplicationMenu;
	r = mode.Update(frame, settings);
	Check(r.laserRight && !r.controls.menuClick && r.controls.menu,
	      "the pull brings the pointer back without clicking; the left menu button is Tab");
	frame.right.trigger = 0.0f;
	frame.left.buttonsPressed = 0;
	mode.Update(frame, settings);
	frame.right.trigger = 1.0f;
	frame.left.buttonsPressed = 1ull << openvr::kButtonApplicationMenu;
	r = mode.Update(frame, settings);
	Check(r.controls.menuClick && r.controls.menu, "the trigger clicks, the left menu button is Tab");

	// The left stick is the wheel: a notch on the flick, quiet, then repeats.
	frame.right.trigger = 0.0f;
	frame.left.buttonsPressed = 0;
	frame.left.thumbY = 1.0f;
	frame.dtSeconds = 0.016f;
	r = mode.Update(frame, settings);
	Check(r.gameMenuNav.up && r.menuScroll == 0, "the stick navigates up without also scrolling");
	r = mode.Update(frame, settings);
	Check(r.menuScroll == 0, "and then waits");
	frame.dtSeconds = 0.4f;
	r = mode.Update(frame, settings);
	Check(!r.gameMenuNav.up && r.menuScroll == 0, "held stick waits for neutral before another navigation");
	frame.left.thumbY = -1.0f;
	r = mode.Update(frame, settings);
	Check(r.gameMenuNav.down && r.menuScroll == 0, "down navigates without scrolling");
	frame.left.thumbY = 0.0f;
	frame.menuMode = false;
	r = mode.Update(frame, settings);
	Check(!r.laserHit && r.menuScroll == 0, "no menu: no laser hit, no wheel");

	// A quad the frame does not know: nothing to point at, the beam still
	// shows at its default length.
	frame.menuMode = true;
	frame.menuQuad.valid = false;
	r = mode.Update(frame, settings);
	Check(!r.laserHit && r.laserVisible && Near(r.laserLengthMetres, 1.5f, 0.01f),
	      "no quad: no hit, a beam of default length");
}

void TestMenusOnly() {
	std::printf("The mode off, the controllers on the menus\n");
	HandSettings settings;
	settings.enabled = false;
	HandModeFrame frame = BigQuadFrame();
	frame.menusOnly = true;
	HandMode mode;

	HandModeResult r = mode.Update(frame, settings);
	Check(r.laserHit && r.cursorDx >= 49 && r.cursorDx <= 50 && r.laserVisible,
	      "the laser points at the game's menu");
	Check(!r.aimValid && !r.armsValid && !r.rightHandValid, "with no aim, no arms, no hand poses");
	frame.right.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(r.controls.menuClick && r.controlsActive, "the trigger clicks");
	Check(!r.controls.attack && !r.controls.grab, "and nothing else is pressed");

	// Out of the menu, in a loaded world: the disabled gamepad layout is inert.
	frame.inWorld = true;
	frame.menuMode = false;
	frame.right.trigger = 1.0f;
	frame.right.buttonsPressed = 1ull << openvr::kButtonIndexGrip;
	frame.left.valid = true;
	frame.left.thumbY = 1.0f;
	settings.gamepadLayout = false;
	r = mode.Update(frame, settings);
	Check(!r.controlsActive && !r.controls.attack && !r.controls.grab &&
	          !r.controls.move.forward && !r.laserVisible,
	      "in the world, without the gamepad layout, the controllers press nothing and the beam is off");

	// With the gamepad layout the same hands play: the trigger attacks, the
	// right grip casts, the left stick walks.
	settings.gamepadLayout = true;
	r = mode.Update(frame, settings);
	Check(!r.controls.attack && !r.controls.cast && !r.controls.move.forward,
	      "menu-held controls remain blocked in the gamepad world");
	frame.right.trigger = 0; frame.right.buttonsPressed = 0; frame.left.thumbY = 0;
	mode.Update(frame, settings);
	frame.right.trigger = 1; frame.right.buttonsPressed = 1ull << openvr::kButtonIndexGrip;
	frame.left.thumbY = 1;
	r = mode.Update(frame, settings);
	Check(r.controlsActive && r.controls.attack && r.controls.cast && r.controls.move.forward &&
	          !r.controls.grab && !r.laserVisible,
	      "with the gamepad layout: attack, cast, walk - no grab, no beam");
	frame.right.trigger = 0.0f;
	frame.right.buttonsPressed = 0;
	frame.left.thumbY = 0.0f;
	mode.Update(frame, settings);

	// Both sticks: OBVR's menu; in it the sticks and buttons steer.
	frame.right.buttonsPressed = 1ull << openvr::kButtonIndexJoystick;
	frame.left.buttonsPressed = 1ull << openvr::kButtonIndexJoystick;
	frame.left.thumbY = 0.0f;
	r = mode.Update(frame, settings);
	Check(r.settingsMenuToggle, "both sticks clicked: the toggle");
	frame.right.buttonsPressed = 0;
	frame.left.buttonsPressed = 0;
	frame.settingsMenuOpen = true;
	frame.right.trigger = 0.0f;
	r = mode.Update(frame, settings);
	Check(!r.settingsNav.right && !r.settingsMenuToggle, "open, nothing pressed: nothing");
	frame.right.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(r.settingsNav.right, "the trigger is Right");
	r = mode.Update(frame, settings);
	Check(!r.settingsNav.right, "once, while it stays pulled");
	frame.right.trigger = 0.0f;
	frame.left.buttonsPressed = 1ull << openvr::kButtonIndexGrip;
	r = mode.Update(frame, settings);
	Check(r.settingsNav.left, "a grip is Left");
	frame.left.buttonsPressed = 1ull << openvr::kButtonA;
	r = mode.Update(frame, settings);
	Check(r.settingsNav.right, "an A is Right");
	frame.left.buttonsPressed = 0;
	frame.right.thumbY = -1.0f;
	r = mode.Update(frame, settings);
	Check(r.settingsNav.down && r.laserVisible, "the stick is Down, and the beam shows");
	frame.right.thumbY = 0.0f;
	frame.right.buttonsPressed = 1ull << openvr::kButtonApplicationMenu;
	r = mode.Update(frame, settings);
	Check(r.settingsMenuToggle, "a menu button closes it");

	// Switched off entirely: nothing.
	frame.menusOnly = false;
	frame.settingsMenuOpen = false;
	frame.menuMode = true;
	r = mode.Update(frame, settings);
	Check(!r.laserHit && !r.laserVisible && !r.controlsActive, "ControllerMenus off: nothing");
}

void TestHandPoses() {
	std::printf("Hand poses for the bone pin\n");
	HandSettings settings;
	settings.enabled = true;
	HandModeFrame frame;
	frame.headValid = true;
	frame.unitsPerMetre = 70.0f;
	frame.right.valid = true;
	frame.right.position = NiPoint3{0.3f, -0.2f, -0.5f};  // OpenVR: right, down, ahead
	frame.left.valid = false;
	HandMode mode;

	HandModeResult r = mode.Update(frame, settings);
	Check(r.rightHandValid && !r.leftHandValid, "a tracked right hand and an untracked left");
	// Game axes: x right, y forward, z up; the offset is metres times units.
	Check(Near(r.rightHandOffsetUnits.x, 21.0f) && Near(r.rightHandOffsetUnits.y, 35.0f) &&
	          Near(r.rightHandOffsetUnits.z, -14.0f),
	      "the right hand's offset is in game axes and units");
	Check(Near(r.rightHandRotation.data[0][0], 1.0f) && Near(r.rightHandRotation.data[1][1], 1.0f),
	      "an unturned hand relative to an unturned head is the identity");

	frame.left.valid = true;
	frame.left.position = NiPoint3{-0.3f, 0.0f, -0.4f};
	frame.menuMode = true;
	r = mode.Update(frame, settings);
	Check(r.leftHandValid && Near(r.leftHandOffsetUnits.x, -21.0f) &&
	          Near(r.leftHandOffsetUnits.y, 28.0f),
	      "the left hand too, and in a menu as well");
	Check(!r.armsValid, "while the arms placement stays off in a menu");

	frame.firstPerson = false;
	r = mode.Update(frame, settings);
	Check(!r.rightHandValid && !r.leftHandValid, "no hand poses in third person");
}

void TestWristTransform() {
	std::printf("Wrist transform\n");
	const openvr::HmdMatrix34 m = WristOverlayTransform(0.06f, 0.12f, 0.0f);
	// With no tilt the quad's front (+z) turns to face straight up (+y).
	const float frontY = m.m[1][2];
	const float frontZ = m.m[2][2];
	Check(Near(frontY, 1.0f) && Near(frontZ, 0.0f), "the front faces up");
	Check(Near(m.m[1][3], 0.06f) && Near(m.m[2][3], 0.12f), "sits up and back on the wrist");
	Check(Near(m.m[0][0], 1.0f), "keeps the controller's right axis");
	const openvr::HmdMatrix34 tilted = WristOverlayTransform(0.0f, 0.0f, 90.0f);
	Check(Near(tilted.m[2][2], 1.0f), "at ninety degrees of tilt it faces forward again");
}

}  // namespace

// The main menu: no quad, the cinema screen two metres ahead of an
// unturned anchor at the origin, showing 1600x900 from pixel 0,100.
HandModeFrame MainMenuFrame() {
	HandModeFrame frame;
	frame.headValid = true;
	frame.menuMode = true;
	frame.inWorld = false;
	frame.menusOnly = true;
	frame.cursorValid = true;
	frame.cursorX = 800.0f;
	frame.cursorY = 550.0f;
	frame.menuQuad.valid = false;
	frame.flat.valid = true;
	frame.flat.tanHalfWidth = 0.5f;
	frame.flat.tanHalfHeight = 0.28f;
	frame.flat.pixelLeft = 0.0f;
	frame.flat.pixelTop = 100.0f;
	frame.flat.pixelWidth = 1600.0f;
	frame.flat.pixelHeight = 900.0f;
	frame.right.valid = true;
	frame.right.position = NiPoint3{0.3f, 0.0f, 0.0f};  // held out to the right
	frame.left.valid = true;
	frame.left.position = NiPoint3{-0.3f, 0.0f, 0.0f};
	return frame;
}

void TestMainMenuLaser() {
	std::printf("The laser on the main menu's cinema screen, and the hand that holds it\n");
	HandSettings settings;
	settings.enabled = false;
	settings.laserGain = 1.0f;
	settings.laserMaxStep = 4096.0f;
	HandModeFrame frame = MainMenuFrame();
	HandMode mode;

	// With no quad the beam used to end in the air; now it meets the picture.
	HandModeResult r = mode.Update(frame, settings);
	Check(r.laserHit && r.laserVisible && r.laserRight, "the right hand's beam hits the picture");
	Check(Near(r.laserLengthMetres, 2.0f, 0.01f), "and ends at the stand-in plane");
	Check(r.cursorDx == 240 && r.cursorDy == 0,
	      "the cursor walks to where the head sees the beam's end: 240 right of centre");
	Check(!r.pokeHover, "no finger on a picture at infinity");

	// The right trigger: the click, from the right hand.
	frame.right.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(r.controls.menuClick && r.laserRight, "the right trigger clicks");
	frame.right.trigger = 0.0f;
	r = mode.Update(frame, settings);
	Check(!r.controls.menuClick, "and releases");

	// The left trigger takes the pointer to the left hand. That pull is not
	// a click: the cursor is still where the right hand left it.
	frame.left.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(!r.laserRight && r.laserVisible, "a pull on the left takes the pointer left");
	Check(!r.controls.menuClick, "and that pull is not a click");
	Check(r.cursorDx == -240, "the cursor now walks to the left hand's beam");
	r = mode.Update(frame, settings);
	Check(!r.controls.menuClick, "nor is holding it");
	frame.left.trigger = 0.0f;
	r = mode.Update(frame, settings);
	Check(!r.laserRight && !r.controls.menuClick, "released, the left hand keeps the pointer");
	frame.left.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(!r.laserRight && r.controls.menuClick, "pulled again, the left hand clicks");
	frame.left.trigger = 0.0f;
	mode.Update(frame, settings);

	// The right trigger while the left holds the pointer: takes it back,
	// without clicking.
	frame.right.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(r.laserRight && !r.controls.menuClick, "the right trigger takes it back, no click");
	frame.right.trigger = 0.0f;
	r = mode.Update(frame, settings);

	// The pointing hand goes untracked: the other one points.
	frame.right.valid = false;
	r = mode.Update(frame, settings);
	Check(!r.laserRight && r.laserHit, "the right hand lost: the left points");
	frame.right.valid = true;
	r = mode.Update(frame, settings);
	Check(!r.laserRight, "back, but the left keeps the pointer until a pull");

	// Both triggers on one frame: no change of hands.
	frame.right.trigger = 1.0f;
	frame.left.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(!r.laserRight, "both pulled at once: the hand stays");
	frame.right.trigger = 0.0f;
	frame.left.trigger = 0.0f;
	mode.Update(frame, settings);

	// No head pose: the mode stands down as a whole (its first gate), so
	// neither hit nor beam - the picture's pixel could not be told anyway.
	frame.headValid = false;
	r = mode.Update(frame, settings);
	Check(!r.laserHit && !r.laserVisible && r.cursorDx == 0,
	      "no head pose: nothing points and nothing moves");
	frame.headValid = true;

	// A quad present wins over the picture.
	frame.menuQuad = BigQuadFrame().menuQuad;
	frame.layerPixelsWidth = 800.0f;
	frame.layerPixelsHeight = 600.0f;
	r = mode.Update(frame, settings);
	Check(r.laserHit && Near(r.laserLengthMetres, 1.0f, 0.05f), "with a quad, the quad is the target");

	// The full mode, in a menu: the same pointer hand and click.
	settings.enabled = true;
	frame.menusOnly = false;
	frame.menuQuad.valid = false;
	frame.layerPixelsWidth = 0.0f;
	frame.layerPixelsHeight = 0.0f;
	HandMode full;
	r = full.Update(frame, settings);
	Check(r.laserHit && r.laserRight, "the full mode points at the picture too");
	frame.left.trigger = 1.0f;
	r = full.Update(frame, settings);
	Check(!r.laserRight && !r.controls.menuClick, "and switches hands on the left trigger, no click");
	frame.left.trigger = 0.0f;
	full.Update(frame, settings);
	frame.left.trigger = 1.0f;
	r = full.Update(frame, settings);
	Check(!r.laserRight && r.controls.menuClick, "the next pull clicks");
	frame.left.trigger = 0.0f;
	frame.menuMode = false;
	r = full.Update(frame, settings);
	Check(!r.laserVisible, "out of the menu: no beam");
}

void TestLaserOnOwnPanel() {
	std::printf("The laser on OBVR's own panel\n");
	HandSettings settings;
	settings.enabled = false;
	HandModeFrame frame = MainMenuFrame();
	frame.settingsMenuOpen = true;
	// The panel a metre ahead, 0.8 wide, painted on 1024x768.
	frame.settingsQuad.valid = true;
	frame.settingsQuad.centre = NiPoint3{0.0f, 0.0f, -1.0f};
	frame.settingsQuad.right = NiPoint3{1.0f, 0.0f, 0.0f};
	frame.settingsQuad.up = NiPoint3{0.0f, 1.0f, 0.0f};
	frame.settingsQuad.width = 0.8f;
	frame.settingsQuad.height = 0.6f;
	frame.settingsPixelsWidth = 1024.0f;
	frame.settingsPixelsHeight = 768.0f;
	// The right hand at the eyes, pointing a little down and right.
	frame.right.position = NiPoint3{0.0f, 0.0f, 0.0f};
	HandMode mode;

	HandModeResult r = mode.Update(frame, settings);
	Check(r.settingsPointerValid && r.laserVisible && r.laserRight,
	      "the right hand's beam lands on the panel");
	Check(Near(r.settingsPointerX, 512.0f, 1.0f) && Near(r.settingsPointerY, 384.0f, 1.0f),
	      "straight ahead is the panel's middle");
	Check(Near(r.laserLengthMetres, 1.0f, 0.01f), "the beam ends on the panel");
	Check(!r.settingsClick && !r.settingsNav.right, "nothing pulled: no click, no Right");

	// A pull on the pointing hand is a click on the row, not the stick's Right.
	frame.right.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(r.settingsClick && !r.settingsNav.right, "the pull is a click, and not Right");
	r = mode.Update(frame, settings);
	Check(!r.settingsClick, "once, while it stays pulled");
	frame.right.trigger = 0.0f;
	mode.Update(frame, settings);

	// The left trigger moves the pointer to the left hand without clicking
	// or stepping; the left hand, held out left, misses the panel.
	frame.left.position = NiPoint3{-2.0f, 0.0f, 0.0f};
	frame.left.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(!r.laserRight && !r.settingsClick && !r.settingsNav.right,
	      "a pull on the left moves the pointer: no click, no Right");
	Check(!r.settingsPointerValid && Near(r.laserLengthMetres, 1.0f, 0.01f),
	      "the left hand misses the panel: a metre of beam, no pixel");
	frame.left.trigger = 0.0f;
	mode.Update(frame, settings);

	// Off the panel, a pull is the stick's Right, as before.
	frame.left.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(r.settingsNav.right && !r.settingsClick, "off the panel the pull is Right");
	frame.left.trigger = 0.0f;
	mode.Update(frame, settings);

	// Back to the right hand with a pull: the pointer moves, nothing fires.
	frame.right.trigger = 1.0f;
	r = mode.Update(frame, settings);
	Check(r.laserRight && !r.settingsClick && !r.settingsNav.right,
	      "the right pull takes the pointer back, nothing fires");
	frame.right.trigger = 0.0f;
	mode.Update(frame, settings);

	// Pointing at the lower right of the panel: the pixel follows.
	frame.right.position = NiPoint3{0.2f, -0.15f, 0.0f};
	r = mode.Update(frame, settings);
	Check(r.settingsPointerValid && r.settingsPointerX > 700.0f && r.settingsPointerY > 500.0f,
	      "a hand out to the right and below lands right and below");

	// The A button is still Right, panel or no panel.
	frame.right.buttonsPressed = 1ull << openvr::kButtonA;
	r = mode.Update(frame, settings);
	Check(r.settingsNav.right, "A is Right");
	frame.right.buttonsPressed = 0;

	// The beam on the panel's bottom band scrolls down: a notch at once,
	// quiet through the first delay, then repeats; the top band scrolls up.
	// Down and right of the eyes by enough to land in the help band: the
	// quad is 0.6 high a metre out, so 0.28 below is 7% from the bottom.
	frame.dtSeconds = 0.05f;
	frame.right.position = NiPoint3{0.0f, -0.28f, 0.0f};
	r = mode.Update(frame, settings);
	Check(r.settingsPointerValid && r.settingsPointerY > 700.0f, "the beam rests on the help band");
	Check(r.settingsNav.down && !r.settingsNav.up, "and that is a notch down");
	r = mode.Update(frame, settings);
	Check(!r.settingsNav.down, "quiet through the first delay");
	for (int i = 0; i < 12; ++i) {
		r = mode.Update(frame, settings);
		if (r.settingsNav.down) {
			break;
		}
	}
	Check(r.settingsNav.down, "then it repeats");
	frame.right.position = NiPoint3{0.0f, 0.28f, 0.0f};
	r = mode.Update(frame, settings);
	Check(r.settingsPointerValid && r.settingsPointerY < 70.0f && r.settingsNav.up,
	      "the title band is a notch up");
	frame.right.position = NiPoint3{0.0f, 0.0f, 0.0f};
	r = mode.Update(frame, settings);
	Check(!r.settingsNav.up && !r.settingsNav.down, "the middle scrolls nothing");
}

void TestSessionPolicy() {
 for(unsigned bits=0;bits<64;++bits) {
  bool headset=bits&1,motion=bits&2,pad=bits&4,world=bits&8,menu=bits&16,third=bits&32;
  auto p=PlanHandSession(headset,motion,pad,world,menu,third);
  auto expected=!headset ? HandSessionMode::Inactive : (motion && !third) ? HandSessionMode::Motion : (motion || pad || (!world && menu)) ? HandSessionMode::ControllerInput : HandSessionMode::Inactive;
  Check(p.mode==expected,"perspective never selects motion mode");
  Check(MotionPerspective(motion,third)==(motion&&!third),"effective motion policy exhausts perspectives");
 }
 for(unsigned bits=0;bits<32;++bits)
  Check(MotionGameplayAllowed(bits&1,bits&2,bits&4,bits&8,bits&16)==(bits==19),"combat only in first-person world without any menu");
 for(unsigned bits=0;bits<32;++bits) {
  bool motion=bits&1,own=bits&2,menu=bits&4,world=bits&8,first=bits&16;
  int kind=own?3:menu?2:(world && (!motion || first))?1:0;
  Check(HandInputContext(motion,own,menu,world,first)==(motion?8:0)+kind,"input context combinations");
  Check(HandControlsNeutral((bits&1)?1.0f:0.0f,(bits&2)?1:0,
   (bits&4)?0.5f:0.0f,(bits&8)?-0.5f:0.0f,(bits&16)?0.0f:0.2f)==((bits&15)==0),"each held control prevents neutral");
 }
 Check(HandControlsNeutral(0.35f,0,0,0,-1),"exact centre re-arms invalid deadzone");
 Check(!HandControlsNeutral(0.36f,0,0,0,0.2f),"trigger above release threshold remains blocked");
 Check(!HandControlsNeutral(0,0,0.2f,0,0.2f),"active stick threshold not neutral");
 Check(HandControlsNeutral(0,0,0.19f,-0.19f,0.2f),"stick inside deadzone is neutral");
 HandResumeGate gate;
 Check(gate.Allow(true,false),"initial input accepted");
 gate.Block(); Check(!gate.Allow(true,false),"boundary blocks held input");
 Check(!gate.Allow(false,true),"untracked neutral cannot re-arm");
 Check(gate.Allow(true,true) && gate.Allow(true,false),"tracked release re-arms");
 Check(!gate.Allow(false,false) && !gate.Allow(true,false),"tracking loss blocks held input");
}

void TestNativeMenuNavigation() {
 for(bool full: {false,true}) {
  HandMode mode;HandSettings settings;settings.enabled=full;
  auto frame=MainMenuFrame();frame.menusOnly=!full;
  mode.Update(frame,settings);
  for(int side=0;side<2;++side) {
   auto& hand=side?frame.left:frame.right;
   for(int direction=0;direction<4;++direction) {
    hand.thumbX=direction==2?-1.f:direction==3?1.f:0.f;
    hand.thumbY=direction==0?1.f:direction==1?-1.f:0.f;
    hand.buttonsPressed=1ull<<openvr::kButtonAxis0;
    auto r=mode.Update(frame,settings);
    Check(!r.settingsMenuToggle,"legacy deflection press never opens OBVR");
    Check(r.gameMenuNav.up==(direction==0) && r.gameMenuNav.down==(direction==1) &&
      r.gameMenuNav.left==(direction==2) && r.gameMenuNav.right==(direction==3),"either stick navigates all four menu directions");
    Check(r.cursorDx==0 && r.cursorDy==0,"resting laser does not override stick selection");
    r=mode.Update(frame,settings);
    Check(!r.gameMenuNav.up && !r.gameMenuNav.down && !r.gameMenuNav.left && !r.gameMenuNav.right,"held direction does not repeat each frame");
    hand.thumbX=hand.thumbY=0;hand.buttonsPressed=0;mode.Update(frame,settings);
   }
  }
  frame.right.trigger=1;auto r=mode.Update(frame,settings);
  Check(r.gameMenuAccept && !r.controls.menuClick,"trigger confirms stick selection without mouse click");
  frame.right.trigger=0;mode.Update(frame,settings);
  frame.right.position.x+=0.2f;r=mode.Update(frame,settings);
  Check(r.cursorDx!=0,"moving pointer deliberately resumes laser navigation");
  frame.right.buttonsPressed=frame.left.buttonsPressed=1ull<<openvr::kButtonAxis0;
  frame.left.thumbY=frame.right.thumbY=1;
  Check(!mode.Update(frame,settings).settingsMenuToggle,"both deflected sticks cannot open OBVR");
  frame.right.buttonsPressed=frame.left.buttonsPressed=0;frame.left.thumbY=frame.right.thumbY=0;mode.Update(frame,settings);
  frame.right.buttonsPressed=frame.left.buttonsPressed=1ull<<openvr::kButtonIndexJoystick;
  Check(mode.Update(frame,settings).settingsMenuToggle,"only both physical stick clicks open OBVR");
 }
}

void TestOnboardingModeTransition() {
 for(bool fullVR: {false,true}) for(int loss=0;loss<3;++loss) {
  HandMode mode; HandSettings settings; settings.enabled=false;
  auto frame=MainMenuFrame();
  auto session=PlanHandSession(true,false,false,false,true,false);
  frame.menusOnly=session.mode==HandSessionMode::ControllerInput;
  auto r=mode.Update(frame,settings);
  Check(r.laserVisible && r.laserHit && r.cursorDx>0,"default configuration reaches the start-menu laser");
  frame.right.trigger=1; r=mode.Update(frame,settings);
  Check(r.controls.menuClick,"onboarding choice can be clicked before selecting a mode");
  settings.enabled=fullVR; frame.menusOnly=!fullVR;
  r=mode.Update(frame,settings);
  Check(r.laserHit && !r.controls.attack && !r.grabWanted,"selecting either mode preserves menu pointing without combat");
  if(fullVR) Check(!r.controls.menuClick,"Full VR choice cannot carry its held trigger into another click");
  frame.right.trigger=0; mode.Update(frame,settings);
  frame.right.trigger=1; r=mode.Update(frame,settings);
  Check(r.controls.menuClick,"fresh trigger clicks the main menu in either mode");
  if(loss==1) {frame.right.valid=false; mode.Update(frame,settings); frame.right.valid=true;}
  if(loss==2) {frame.headValid=false; mode.Update(frame,settings); frame.headValid=true;}
  if(loss) Check(!mode.Update(frame,settings).controls.menuClick,"tracking recovery requires trigger release");
  frame.inWorld=true; frame.menuMode=false; frame.right.buttonsPressed=UInt64{1} << openvr::kButtonIndexGrip;
  r=mode.Update(frame,settings);
  Check(!r.controls.attack && !r.controls.cast && !r.grabWanted,"held selection and grip cannot become world actions");
 }
}

void TestCombatTransitions() {
 { HandMode mode; HandSettings settings; settings.enabled=true;
   HandModeFrame frame; frame.headValid=true; frame.right.valid=true; frame.left.valid=true;
   frame.motionSpaceValid=false; frame.settingsMenuOpen=true; frame.dtSeconds=0.02f;
   mode.Update(frame,settings);
   frame.left.thumbY=0.9f;
   const auto r=mode.Update(frame,settings);
   Check(r.settingsNav.up && !r.controls.attack && !r.grabWanted,
         "translation limit blocks gameplay but keeps the settings menu usable");
 }
 HandSettings settings; settings.enabled=true; settings.motionHits=false;
 HandModeFrame f; f.headValid=true; f.dtSeconds=0.01f; f.right.valid=true;
 f.right.position=NiPoint3{0.3f,-0.2f,-0.5f};
 // A fixed physical controller cannot swing just because the head moves.
 { HandMode mode; mode.Update(f,settings); auto moved=f;
   moved.headPosition.x=0.15f;
   Check(!mode.Update(moved,settings).swingActive,"head translation alone never starts a swing"); }
 { HandMode mode; mode.Update(f,settings); auto moved=f;
   moved.head=Quaternion{0,0.70710678f,0,0.70710678f};
   Check(!mode.Update(moved,settings).swingActive,"head rotation alone never starts a swing"); }
 for(int interruption=0;interruption<7;++interruption) {
  HandMode mode; auto frame=f; mode.Update(frame,settings);
  frame.right.position.x+=0.05f; mode.Update(frame,settings);
  auto paused=frame; auto modeSettings=settings;
  if(interruption==0) paused.menuMode=true;
  if(interruption==1) paused.settingsMenuOpen=true;
  if(interruption==2) paused.right.valid=false;
  if(interruption==3) paused.firstPerson=false;
  if(interruption==4) paused.inWorld=false;
  if(interruption==6) paused.motionSpaceValid=false;
  if(interruption==5) {modeSettings.enabled=false; paused.menusOnly=true;}
  auto r=mode.Update(paused,modeSettings);
  Check(!r.swingActive && !r.strikeByMotion && !r.controls.attack,"interruption cancels an active swing");
  r=mode.Update(frame,settings);
  Check(!r.swingActive && r.swing==SwingVerdict::None && !r.controls.attack,"resume takes a fresh motion sample");
  // Finish a heavy swing, leaving a timed attack pressed, then interrupt.
  frame.right.position.x+=0.05f; mode.Update(frame,settings);
  frame.right.position.x+=0.001f; r=mode.Update(frame,settings);
  Check(r.controls.attack,"fixture has a held heavy attack");
  paused.right.position=frame.right.position;
  mode.Update(paused,modeSettings); r=mode.Update(frame,settings);
  Check(!r.controls.attack,"interruption cancels the held attack, not just its detector");
 }
 // Held trigger/menu clicks cannot become attacks/casts after a boundary.
 for(int boundary=0;boundary<8;++boundary) {
  HandMode mode; auto frame=f; mode.Update(frame,settings);
  frame.right.trigger=1; frame.left.valid=true; frame.left.trigger=1;
  auto blocked=frame; auto selected=settings;
  if(boundary==0) blocked.menuMode=true;
  if(boundary==1) blocked.settingsMenuOpen=true;
  if(boundary==2) {blocked.right.valid=false; blocked.left.valid=false;}
  if(boundary==3) blocked.headValid=false;
  if(boundary==4) {selected.enabled=false; blocked.menusOnly=true;}
  if(boundary==5) blocked.firstPerson=false;
  if(boundary==6) blocked.inWorld=false;
  if(boundary==7) mode.Reset();
  mode.Update(blocked,selected);
  auto r=mode.Update(frame,settings);
  Check(!r.controls.attack && !r.controls.cast,"held triggers do not cross input boundaries");
  r=mode.Update(frame,settings);
  Check(!r.controls.attack && !r.controls.cast,"holding longer cannot re-arm input");
  frame.right.trigger=0; frame.left.trigger=0; mode.Update(frame,settings);
  frame.right.trigger=1; frame.left.trigger=1; r=mode.Update(frame,settings);
  Check(r.controls.attack && r.controls.cast,"release and fresh pull re-arm both hands");
 }
 // Invalid time breaks motion continuity, and explicit recenter/reset does too.
 for(int stop=0;stop<3;++stop) {
  HandMode mode; auto frame=f; mode.Update(frame,settings);
  frame.right.position.x+=0.05f; mode.Update(frame,settings);
  if(stop==2) mode.Reset();
  else { auto invalid=frame; invalid.dtSeconds=stop==0?0.0f:-1.0f;
   Check(!mode.Update(invalid,settings).swingActive,"invalid time cancels swing"); }
  frame.right.position.x+=1;
  auto r=mode.Update(frame,settings);
  Check(!r.swingActive && !r.controls.attack,"new origin/time cannot bridge old motion sample");
 }
 { HandMode mode; auto frame=f; frame.menusOnly=true; frame.inWorld=false;
   frame.right.trigger=1; auto pad=settings; pad.enabled=false; pad.gamepadLayout=true;
   Check(!mode.Update(frame,pad).controls.attack,"controller gamepad cannot attack without a loaded world"); }
 // One reach authorizes one draw; releasing consumes it.
 { HandMode mode; auto frame=f; settings.gestures.bowNeedsReachBack=true;
   frame.right.position=NiPoint3{0.2f,-0.1f,0.2f}; mode.Update(frame,settings);
   frame.right.position=f.right.position; frame.dtSeconds=1;
   frame.right.trigger=1; auto r=mode.Update(frame,settings);
   Check(r.controls.attack,"reach permits first draw");
   frame.right.trigger=0; mode.Update(frame,settings);
   frame.right.trigger=1; r=mode.Update(frame,settings);
   Check(!r.controls.attack,"second draw requires a fresh reach"); }
}

int main() {
 for(bool initial:{false,true}) for(bool request:{false,true}) for(bool held:{false,true}) {
  ReadyCombatGate gate;gate.Step(initial,true);
  Check(gate.Step(request,held)==(request || (initial&&held)),"ready combat gate all state/input paths");
  Check(!gate.Step(false,false),"ready gate releases at neutral");
 }
 for(bool side:{false,true}) for(bool enabled:{false,true}) for(bool tracked:{false,true}) for(bool menu:{false,true}) for(bool world:{false,true}) for(bool first:{false,true}) {
  HandSettings s;s.enabled=true;s.hudOnRight=side;s.wristHud=enabled;
  HandModeFrame f;f.headValid=true;f.right.valid=side?tracked:true;f.left.valid=side?true:tracked;
  f.menuMode=menu;f.inWorld=world;f.firstPerson=first;
  HandMode mode;const auto r=mode.Update(f,s);
  Check(r.hudOnWrist==(enabled&&tracked&&!menu&&world&&first),"HUD chosen hand availability and contexts");
  if(r.hudOnWrist) Check(r.hudWristRight==side,"HUD uses configured side");
 }
 for(unsigned flags=0;flags<64;++flags) {
  HandPose hand;hand.valid=flags&1;hand.indexController=flags&2;
  obvr::vr::input::PoseData base{};base.active=flags&4;base.pose.poseIsValid=flags&8;base.pose.deviceIsConnected=flags&16;
  for(int i=0;i<3;++i) base.pose.deviceToAbsoluteTracking.m[i][i]=1;
  obvr::vr::input::BoneTransform wrist{};wrist.position[0]=.02f;wrist.position[1]=-.04f;wrist.position[2]=.08f;
  const bool ok=obvr::vr::input::ApplySkeletalWrist(hand,flags&32,base,wrist);
  Check(ok==(flags==63) && hand.wristValid==ok,"skeletal wrist all availability paths");
  if(ok) Check(Near(hand.wristPosition.x,.02f)&&Near(hand.wristPosition.y,-.04f)&&Near(hand.wristPosition.z,.08f),"wrist model position composed once");
  else Check(Near(HandWristPosition(hand).x,hand.position.x),"missing skeleton uses raw controller fallback");
 }
 {
  HandSettings s;s.enabled=true;HandModeFrame f;f.headValid=f.right.valid=f.left.valid=true;
  f.left.position={0,0,-.3f};f.right.trigger=f.left.trigger=1; // raised block + both triggers
  HandMode mode;mode.Update(f,s);
  f.right.buttonsPressed=1ull<<obvr::vr::openvr::kButtonIndexJoystick;
  auto r=mode.Update(f,s);Check(!r.controls.attack&&!r.controls.cast&&!r.controls.block,"ready press clears conflicting combat");
  f.right.buttonsPressed=0;r=mode.Update(f,s);
  Check(r.controls.readyWeapon&&!r.controls.attack&&!r.controls.cast&&!r.controls.block,"ready release issues exactly one toggle with combat released");
  r=mode.Update(f,s);Check(!r.controls.readyWeapon&&!r.controls.cast&&!r.controls.block,"held combat cannot redraw after sheath");
  f.left.position={0,-1,0};f.left.trigger=f.right.trigger=0;mode.Update(f,s);
  f.right.trigger=1;r=mode.Update(f,s);Check(r.controls.attack,"new attack works after neutral");
 }

 {
  HandPose hand;hand.valid=hand.indexController=true;
  obvr::vr::input::PoseData base{};base.active=base.pose.poseIsValid=base.pose.deviceIsConnected=true;
  auto& m=base.pose.deviceToAbsoluteTracking.m;m[0][1]=-1;m[1][0]=1;m[2][2]=1;
  obvr::vr::input::BoneTransform wrist{};wrist.position[0]=.1f;
  Check(obvr::vr::input::ApplySkeletalWrist(hand,true,base,wrist) && Near(hand.wristPosition.y,.1f),"wrist follows skeleton pose rotation");
  for(int i=0;i<3;++i) {auto bad=wrist;bad.position[i]=std::numeric_limits<float>::quiet_NaN();
   Check(!obvr::vr::input::ApplySkeletalWrist(hand,true,base,bad)&&!hand.wristValid,"invalid wrist component falls back");}
  for(int i=0;i<3;++i) for(int j=0;j<4;++j) {auto bad=base;bad.pose.deviceToAbsoluteTracking.m[i][j]=std::numeric_limits<float>::quiet_NaN();
   Check(!obvr::vr::input::ApplySkeletalWrist(hand,true,bad,wrist),"invalid skeleton base falls back");}
  wrist.position[0]=.6f;Check(!obvr::vr::input::ApplySkeletalWrist(hand,true,base,wrist),"foreign distant wrist refused");
  HandSettings settings;settings.enabled=true;HandModeFrame frame;frame.headValid=frame.right.valid=true;frame.unitsPerMetre=100;
  frame.right.position={0,0,0};frame.right.wristValid=true;frame.right.wristPosition={.1f,.2f,-.3f};
  HandMode mode;const auto r=mode.Update(frame,settings);
  Check(Near(r.rightHandOffsetUnits.x,10)&&Near(r.rightHandOffsetUnits.y,30)&&Near(r.rightHandOffsetUnits.z,20),"render hand uses skeletal wrist in game units");
 }
 for(unsigned flags=0;flags<32;++flags) {
  const bool expected=(flags&7)==7 && (flags&24)!=0;
  Check(MenuWeaponHidden(flags&1,flags&2,flags&4,flags&8,flags&16)==expected,"menu weapon: full mode/world/POV/menu/opening gate combinations");
 }
 for(bool menu:{false,true}) for(bool scabbard:{false,true}) {
  for(const char* name:{"Weapon","SideWeapon","BackWeapon"})
   Check(obvr::game::HideFirstPersonPart(name,"",scabbard,menu)==menu,"weapon attachments hidden only for menu");
  Check(obvr::game::HideFirstPersonPart("Bip01 R Hand","",scabbard,menu)==menu,"menu hides armed hand as well as weapon");
  Check(obvr::game::HideFirstPersonPart("Scb","",scabbard,menu)==scabbard,"scabbard policy independent of menu");
  Check(obvr::game::HideFirstPersonPart("Arms","Arms",scabbard,menu),"configured mesh hide independent of menu");
 }
 {obvr::render::LeafAudit audit;
  audit.Record(9);auto empty=audit.End();Check(empty.both==0,"inactive audit ignores samples");
  audit.Begin();audit.Record(0);audit.Record(1);audit.Record(1);audit.Record(2);
  audit.Second();audit.Record(1);audit.Record(3);auto r=audit.End();
  Check(r.both==1 && r.leftOnly==1 && r.rightOnly==1 && !r.overflow && r.callsFirst==3 && r.callsSecond==2,"leaf audit distinguishes missing eye and deduplicates");
  audit.Begin();for(unsigned i=1;i<=513;++i) audit.Record(i);audit.Second();audit.Record(1);r=audit.End();
  Check(r.overflow && r.both==1 && r.leftOnly==511,"bounded audit reports overflow without losing existing matches");
  audit.Begin();r=audit.End();Check(!r.overflow && !r.both && !r.leftOnly && !r.rightOnly,"fresh audit resets all previous data");
 }

 for(int flags=0;flags<8;++flags) {
  NiPoint3 right{5,6,7},up{8,9,10};
  const bool ok=obvr::render::LeafFacing(flags&1,flags&2,flags&4,{0,0,0},{0,10,900},right,up);
  Check(ok==(flags==7),"leaf facing: disabled, unloaded and secondary cameras pass through");
  if(!ok) Check(right.x==5 && up.x==8,"refused leaf basis stays untouched");
  else Check(Near(right.x,1)&&Near(right.y,0)&&Near(up.z,1),"north leaf basis has right and up camera columns");
 }
 for(const auto tree : {NiPoint3{10,0,0},NiPoint3{0,-10,0},NiPoint3{-10,0,0},NiPoint3{10,10,0}}) {
  NiPoint3 r{},u{},r2{},u2{};
  Check(obvr::render::LeafFacing(true,true,true,{0,0,0},tree,r,u),"leaf quadrants accepted");
  Check(Near(r.LengthSquared(),1)&&Near(r.x*tree.x+r.y*tree.y,0)&&u.z==1,"leaf basis is orthonormal");
  obvr::render::LeafFacing(true,true,true,{40,50,100},tree+NiPoint3{40,50,999},r2,u2);
  Check(Near(r.x,r2.x)&&Near(r.y,r2.y)&&Near(u.z,u2.z),"leaf basis translation and elevation invariant");
 }
 for(float bad : {0.0f,.001f,1e30f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
  NiPoint3 r{5,6,7},u{8,9,10};
  Check(!obvr::render::LeafFacing(true,true,true,{0,0,0},{bad,0,0},r,u)&&r.x==5&&u.x==8,"degenerate or nonfinite tree direction preserves original");
 }

 for(bool wrist:{false,true}) for(float width:{.35f,.7f,1.4f})
  Check(Near(obvr::render::OverlayWidth(wrist,width,2.f),wrist?width:2.f),"overlay width follows each HUD/menu size even without attachment change");
 for(unsigned flags=0;flags<16;++flags) {
  const bool wrist=flags&1,was=flags&2,world=flags&4,anchor=flags&8;
  const auto p=obvr::render::PlanOverlayPlacement(wrist,was,world,anchor);
  Check(p.wrist==wrist && p.resetRoom==(!wrist&&was) && p.head==(!wrist&&!world&&(was||anchor)),"all compositor placement transitions rebuild stale wrist anchors");
 }
 for(bool inWorld:{false,true}) for(bool menu:{false,true}) for(bool first:{false,true}) for(bool enabled:{false,true}) {
  HandMode mode;HandSettings s;s.enabled=true;s.wristHud=enabled;HandModeFrame f;
  f.headValid=f.right.valid=true;f.inWorld=inWorld;f.menuMode=menu;f.firstPerson=first;
  Check(mode.Update(f,s).hudOnWrist==(inWorld&&!menu&&first&&enabled),"wrist HUD exists only during first-person gameplay");
 }
 for(bool index:{false,true}) for(bool aim:{false,true}) for(bool valid:{false,true}) for(float pitch:{-91.f,-90.f,-60.f,-30.f,0.f,30.f,90.f,91.f,std::numeric_limits<float>::quiet_NaN()}) {
  HandPose h;h.valid=valid;h.indexController=index;h.aimValid=aim;
  h.position={1,2,3};h.aimPosition={2,3,4};const auto raw=h.orientation;
  input::CalibrateIndexPointer(h,pitch);const auto d=PointerDirection(h);
  const bool changed=index&&valid&&pitch>=-90&&pitch<=90;
  Check(Near(d.y,changed?obvr::math::Sin(pitch*3.14159265359f/180):0),"Index ray calibration has correct pitch sign and refuses other devices/invalid range");
  const auto t=PointerTransform(h);
  if(changed) Check(Near(-t.m[1][2],d.y),"laser compositor direction equals interaction direction");
  Check(h.orientation.x==raw.x&&h.orientation.w==raw.w,"ray calibration never rotates skeleton grip");
 }
 for(bool success:{false,true}) for(bool valid:{false,true}) for(bool index:{false,true}) {
  HandPose h;h.valid=valid;h.indexController=index;h.position={1,2,3};h.orientation=FromAxisAngle(0,1,0,90);
  openvr::HmdMatrix34 local{};for(int i=0;i<3;++i) local.m[i][i]=1;local.m[0][3]=.02f;local.m[1][3]=-.015f;
  const bool applied=input::ApplyComponentTip(h,success,local);
  Check(applied==(success&&valid&&index),"component tip refuses unavailable/invalid/other controller without replacing fallback");
  if(applied) {
   Check(Near(h.aimPosition.x,1)&&Near(h.aimPosition.y,1.985f)&&Near(h.aimPosition.z,2.98f),"tip offset follows rotated controller, not independently sampled action position");
   Check(Near(PointerTransform(h).m[0][3],.02f),"beam begins exactly at runtime attachment");
  }
 }
 for(int row=0;row<3;++row) for(int col=0;col<4;++col) {
  HandPose h;h.valid=h.indexController=true;openvr::HmdMatrix34 m{};for(int i=0;i<3;++i)m.m[i][i]=1;
  m.m[row][col]=std::numeric_limits<float>::quiet_NaN();
  Check(!input::ApplyComponentTip(h,true,m)&&!h.aimValid,"nonfinite component matrix cannot replace action fallback");
 }
 for(float scale:{-1.f,0.f,.5f,2.f}) {
  HandPose h;h.valid=h.indexController=true;openvr::HmdMatrix34 m{};for(int i=0;i<3;++i)m.m[i][i]=scale;
  Check(!input::ApplyComponentTip(h,true,m),"nonrigid component matrix refused");
 }
 Check(input::IsIndexController("knuckles",true)&&!input::IsIndexController("knuckles",false)&&!input::IsIndexController("oculus_touch",true)&&!input::IsIndexController(nullptr,true),"Index calibration requires successful exact controller identification");

 for(bool selected:{false,true}) for(bool third:{false,true}) {
  InitialPerspectiveGate gate;
  Check(!gate.Step(true,selected,false,third),"main menu never changes POV");
  Check(!gate.Step(false,selected,false,third),"loading never consumes initial POV selection");
  Check(gate.Step(false,selected,true,third)==(selected&&third),"initial world entry sets first only in Full VR when needed");
  Check(!gate.Step(false,true,true,true),"later mod POV and mode changes cannot force first");
  gate.Step(false,selected,false,true);
  Check(!gate.Step(false,true,true,true),"cell transitions do not re-arm initial POV");
  gate.Loaded(false);
  Check(!gate.Step(false,true,true,true),"failed save load does not re-arm POV");
  gate.Loaded(true);
  Check(!gate.Step(false,selected,false,third),"successful load waits for controllable world");
  Check(gate.Step(false,selected,true,third)==(selected&&third),"successful reload restores first person once in Full VR");
  Check(!gate.Step(false,true,true,true),"post-load mod camera still respected");
  gate.Step(true,selected,false,true);
  Check(gate.Step(false,true,true,true),"return to main menu re-arms new game start");
 }
 for(const char* name:{"Scb","scb","SCB","Weapon","Scb:0","Arms",""})
  for(bool enabled:{false,true}) {
   const bool scb=obvr::game::NameInList(name,"Scb");
   Check(obvr::game::HideFirstPersonPart(name,"Arms",enabled)==(scb&&enabled || obvr::game::NameInList(name,"Arms")),
    "scabbard filter hides only its subtree plus configured arms");
  }
 for(unsigned id=0;id<0x420;++id) {
  HandMode mode;HandSettings settings;settings.enabled=true;settings.wristMenu=true;
  HandModeFrame f;f.headValid=f.left.valid=f.right.valid=true;f.menuMode=true;
  f.worldMenu=!obvr::game::MenuAllowsWrist(id);
  const bool inventory=id==1||id==0x3EA||id==0x3EB||id==0x3FE||id==0x3FF||id==0x400||id==0x416;
  Check(mode.Update(f,settings).menuOnWrist==inventory,"menu-type matrix keeps dialogue/pause/mod menus on world quad");
 }
 // Full button episodes, including neutral re-arm and exactly one event per press.
 for(bool first:{false,true}) for(int action=0;action<5;++action) {
  HandMode mode;HandSettings settings;settings.enabled=true;HandModeFrame f;
  f.firstPerson=first;f.headValid=f.right.valid=f.left.valid=true;mode.Update(f,settings);
  const auto button=[&](bool down) {
   f.left.buttonsPressed=down && (action==0||action==2||action==4)?
    1ull<<(action==0?openvr::kButtonIndexB:openvr::kButtonIndexJoystick):0;
   f.right.buttonsPressed=down && (action==1||action==3||action==4)?
    1ull<<(action==1?openvr::kButtonIndexB:openvr::kButtonIndexJoystick):0;
  };
  for(int episode=0;episode<2;++episode) {
   int events=0;
   for(int tick=0;tick<8;++tick) {
    button(tick<4);const auto r=mode.Update(f,settings);
    events+=action==0?r.controls.menu:action==1?r.controls.escape:
     action==2?(r.controls.quickMenu||r.controls.menu):action==3?r.controls.readyWeapon:r.settingsMenuToggle;
    Check(!r.controls.togglePov,"Full VR buttons never toggle POV");
    if(action==4) Check(!r.controls.quickMenu&&!r.controls.readyWeapon,"OBVR chord suppresses both individual actions");
   }
   Check(events==1,"button roundtrip emits exactly one open/close or draw/sheath event per press");
   if(action<3) f.menuMode=!f.menuMode;
   if(action==4) f.settingsMenuOpen=!f.settingsMenuOpen;
   mode.Update(f,settings);
  }
 }

 // All click/trackpad/tracking combinations, both POVs and vertical boundary values.
 bool common=true;
 for(unsigned bits=0;bits<256;++bits) for(float y:{-1.f,-.25f,0.f,.25f,1.f}) {
  GamepadInput pad;pad.rightValid=bits&1;pad.leftValid=bits&2;
  pad.rightStickClick=bits&4;pad.leftStickClick=bits&8;
  pad.rightTrackpadClick=bits&16;pad.leftTrackpadClick=bits&32;
  pad.rightA=bits&64;pad.leftA=bits&128;pad.rightThumbY=y;
  HandFrameInput hand;hand.rightValid=pad.rightValid;hand.leftValid=pad.leftValid;
  hand.rightStickClick=pad.rightStickClick;hand.leftStickClick=pad.leftStickClick;
  hand.rightA=pad.rightA;hand.leftA=pad.leftA;hand.rightThumbY=y;
  const auto third=PlanFullVRThirdPersonControls(pad,.25f), first=PlanHandControls(hand,.25f);
  common &= third.jump==first.jump && third.sneak==first.sneak && third.activate==first.activate
   && third.readyWeapon==first.readyWeapon && third.quickMenu==first.quickMenu && !third.togglePov && !third.menu;
 }
 Check(common,"1280 full-VR common-action combinations agree across perspectives including deadzone boundaries and ignored trackpads");
 for(bool first:{false,true}) for(bool right:{false,true}) {
  HandMode mode;HandSettings s;s.enabled=true;HandModeFrame f;
  f.firstPerson=first;f.headValid=f.right.valid=f.left.valid=true;mode.Update(f,s);
  auto& hand=right?f.right:f.left;hand.buttonsPressed=1ull<<openvr::kButtonIndexJoystick;
  auto pressed=mode.Update(f,s);hand.buttonsPressed=0;auto released=mode.Update(f,s);
  Check(!pressed.controls.readyWeapon&&!pressed.controls.quickMenu&&!pressed.controls.togglePov,
   "individual stick press waits for release in both perspectives");
  Check(released.controls.readyWeapon==right&&released.controls.quickMenu==!right&&!released.controls.togglePov,
   "stick release readies weapon or opens inventory, never switches POV, in both perspectives");
 }
 for(bool first:{false,true}) for(float y:{-1.f,1.f}) {
  HandMode mode;HandSettings s;s.enabled=true;HandModeFrame f;
  f.firstPerson=first;f.headValid=f.right.valid=f.left.valid=true;mode.Update(f,s);
  f.right.thumbY=y;const auto r=mode.Update(f,s);
  Check(r.controls.jump==(y>0)&&r.controls.sneak==(y<0),"right stick vertical reaches jump/sneak in both perspectives");
 }
 bool parity=true;
 for(unsigned bits=0;bits<1024;++bits) {
  HandMode mode;HandSettings settings;settings.enabled=true;settings.gamepadLayout=false;
  HandModeFrame f;f.firstPerson=false;f.headValid=true;f.right.valid=bits&1;f.left.valid=bits&2;
  mode.Update(f,settings);
  GamepadInput in;in.rightValid=f.right.valid;in.leftValid=f.left.valid;
  in.rightTrigger=bits&4;in.leftTrigger=bits&8;in.rightGrip=bits&16;in.leftGrip=bits&32;
  in.rightA=bits&64;in.leftA=bits&128;in.rightB=in.rightValid&&(bits&256);in.leftB=in.leftValid&&(bits&512);
  f.right.trigger=in.rightTrigger?1.f:0;f.left.trigger=in.leftTrigger?1.f:0;
  f.right.buttonsPressed=(in.rightGrip?1ull<<openvr::kButtonIndexGrip:0)|(in.rightA?1ull<<openvr::kButtonIndexA:0)|(in.rightB?1ull<<openvr::kButtonIndexB:0);
  f.left.buttonsPressed=(in.leftGrip?1ull<<openvr::kButtonIndexGrip:0)|(in.leftA?1ull<<openvr::kButtonIndexA:0)|(in.leftB?1ull<<openvr::kButtonIndexB:0);
  HandControlsWanted expected;
  expected.attack=in.rightValid&&in.rightTrigger;expected.block=in.leftValid&&in.leftTrigger;
  expected.cast=in.rightValid&&in.rightGrip;expected.grab=in.leftValid&&in.leftGrip;
  expected.activate=(in.rightValid&&in.rightA)||(in.leftValid&&in.leftA);
  expected.escape=in.rightValid&&in.rightB;expected.menu=in.leftValid&&in.leftB;
  auto actual=mode.Update(f,settings);
  parity &= actual.controls.attack==expected.attack && actual.controls.block==expected.block && actual.controls.cast==expected.cast && actual.controls.grab==expected.grab && actual.controls.activate==expected.activate && actual.controls.jump==expected.jump && actual.controls.escape==expected.escape && actual.controls.togglePov==expected.togglePov && actual.controls.menu==expected.menu;
  parity &= !actual.aimValid && !actual.armsValid && !actual.strikeByMotion && !actual.grabWanted;
 }
 Check(parity,"1024 third-person button/tracking combinations satisfy unified controls without motion effects");

 {HandSettings selected;selected.enabled=true;selected.gamepadLayout=false;selected.controllerMenus=false;
 HandMode hybrid;HandModeFrame f;f.headValid=f.right.valid=f.left.valid=true;f.firstPerson=false;
 auto idle=hybrid.Update(f,selected);Check(idle.controlsActive&&!idle.aimValid&&!idle.armsValid&&!idle.rightHandValid,"selected Full VR third-person forces gamepad input even if optional classic inputs disabled");
 f.right.trigger=1;f.left.trigger=1;f.right.buttonsPressed=1ull<<openvr::kButtonIndexA;f.left.buttonsPressed=1ull<<openvr::kButtonIndexGrip;
 const auto r=hybrid.Update(f,selected);
 Check(r.controls.attack&&r.controls.block&&!r.controls.jump&&r.controls.grab&&r.controls.activate&&!r.strikeByMotion&&!r.grabWanted,"third-person A activates while button combat stays available without motion combat/grab");
 f.right.trigger=f.left.trigger=0;f.right.buttonsPressed=f.left.buttonsPressed=0;hybrid.Update(f,selected);
 f.left.buttonsPressed=1ull<<openvr::kButtonIndexB;
 Check(hybrid.Update(f,selected).controls.menu,"third-person left B opens inventory without POV");
 Check(!hybrid.Update(f,selected).controls.menu,"held B cannot repeat inventory toggle");
 f.firstPerson=true;auto transition=hybrid.Update(f,selected);
 Check(!transition.controls.togglePov&&!transition.controls.attack,"perspective transition blocks held controls");
 f.left.buttonsPressed=0;hybrid.Update(f,selected);f.left.buttonsPressed=1ull<<openvr::kButtonIndexB;
 auto back=hybrid.Update(f,selected);Check(!back.controls.togglePov&&back.controls.menu,"first-person left B opens inventory without POV");
 }
 for(bool fromFirst:{false,true}) {
  HandMode mode;HandSettings s;s.enabled=true;HandModeFrame f;f.headValid=f.right.valid=true;f.firstPerson=fromFirst;
  mode.Update(f,s);f.right.trigger=1;mode.Update(f,s);f.firstPerson=!fromFirst;
  Check(!mode.Update(f,s).controls.attack,"held attack never crosses either perspective boundary");
  f.right.trigger=0;mode.Update(f,s);f.right.trigger=1;Check(mode.Update(f,s).controls.attack,"fresh attack re-arms after perspective transition");
 }

 {HandMode mode;HandSettings settings;settings.enabled=true;HandModeFrame f;
 f.headValid=f.right.valid=true;f.head=FromAxisAngle(0,1,0,60);
 f.right.aimValid=true;f.right.aimOrientation=FromAxisAngle(1,0,0,30);
 const auto out=mode.Update(f,settings);
 const auto world=ToMatrix(FromOpenXR(f.head))*out.aimDirection;
 Check(Near(world.x,0)&&Near(world.y,.8660254f)&&Near(world.z,.5f),"activation cancels head rotation and retains absolute pointer direction");
 }

 for(int flags=0;flags<4;++flags) Check(MotionReticleAllowed(flags&1,flags&2)==(!(flags&1)||bool(flags&2)),"Full VR never falls back to a head reticle after right-hand loss");

 for(bool aim:{false,true}) {
  HandMode mode;HandSettings s;s.enabled=true;HandModeFrame f;f.headValid=f.right.valid=true;
  f.right.aimValid=aim;f.right.aimOrientation=FromAxisAngle(1,0,0,30);
  f.right.aimRelative=PointerTransform(HandPose{});
  const auto matrix=ToMatrix(f.right.aimOrientation);
  for(int r=0;r<3;++r) for(int c=0;c<3;++c) f.right.aimRelative.m[r][c]=matrix.data[r][c];
  auto result=mode.Update(f,s);
  Check(Near(result.aimDirection.z,aim?.5f:0.f),"activation direction uses the same tip ray");
  Check(result.aimValid && Near(result.aimSinPitch,aim?.5f:0.f),"gameplay aim uses tip pitch with raw fallback");
  Check(Near(result.rightHandRotation.data[0][0],1)&&Near(result.rightHandRotation.data[1][1],1),"tip calibration does not tilt skeletal hand tracking");
  auto offset=PointerTransform(HandPose{});offset.m[2][3]=-2;
  auto target=ComposeTrackingTransform(result.weaponTransform,offset);
  Check(Near(target.m[1][3],aim?1.f:0.f),"crosshair placement follows same calibrated tip ray");
 }

 bool mapping=true;
 for(int flags=0;flags<128;++flags) for(float y:{-1.f,-.4f,-.39f,0.f,.39f,.4f,1.f}) {
  HandFrameInput in;in.rightValid=flags&1;in.leftValid=flags&2;in.rightGrip=flags&4;in.leftGrip=flags&8;
  in.rightA=flags&16;in.leftA=flags&32;in.menuMode=flags&64;in.rightThumbY=y;in.rightThumbX=.8f;
  const auto out=PlanHandControls(in,.4f);
  const bool world=!in.menuMode;
  mapping &= out.jump==(world && in.rightValid && y>.4f);
  mapping &= out.sneak==(world && in.rightValid && y<-.4f);
  mapping &= out.grab==(world && ((in.rightValid&&in.rightGrip)||(in.leftValid&&in.leftGrip)));
  mapping &= out.activate==(world && ((in.rightValid&&in.rightA)||(in.leftValid&&in.leftA)));
  mapping &= Near(out.turn,world&&in.rightValid?.8f:0.f);
 }
 Check(mapping,"remapping: all tracking/buttons/menu/deadzone combinations, including diagonal turning");
 for(int flags=0;flags<16;++flags) {
  const bool rv=flags&1,rg=flags&2,lv=flags&4,lg=flags&8;
  const int expected=rv&&rg?1:lv&&lg?0:-1;
  Check(GrabHand(rv,rg,lv,lg)==expected,"grab ownership covers both grips and tracking loss");
  HandMode mode;HandSettings s;s.enabled=true;HandModeFrame f;f.headValid=true;
  f.right.valid=rv;f.left.valid=lv;f.right.position={0,0,-.3f};f.left.position={0,0,-.8f};
  f.left.orientation=FromAxisAngle(0,1,0,35);mode.Update(f,s);
  f.right.buttonsPressed=rg?(1ull<<openvr::kButtonIndexGrip):0;
  f.left.buttonsPressed=lg?(1ull<<openvr::kButtonIndexGrip):0;
  auto out=mode.Update(f,s);
  Check(out.grabWanted==(expected>=0) && out.grabAimValid==(expected>=0),"selected grip has independent grab aim");
  if(expected>=0) Check(Near(out.grabDistanceMetres,expected?.3f:.8f),"grab distance follows the selected hand");
  if(expected==0) Check(out.grabYawTurn>.5f,"left grab direction does not use right weapon aim");
  f.right.buttonsPressed=f.left.buttonsPressed=0;out=mode.Update(f,s);
  Check(!out.grabWanted&&!out.grabAimValid,"released grips clear grab pose");
 }
 {HandMode mode;HandSettings s;s.enabled=true;HandModeFrame f;f.headValid=f.right.valid=true;
  mode.Update(f,s);f.right.thumbY=1;auto out=mode.Update(f,s);Check(out.controls.jump&&!out.controls.sneak,"right stick up reaches jump");
  f.right.thumbY=-1;out=mode.Update(f,s);Check(out.controls.sneak&&!out.controls.jump,"right stick down reaches sneak");
  f.menuMode=true;out=mode.Update(f,s);Check(!out.controls.jump&&!out.controls.sneak,"menu transition blocks vertical gameplay actions");
  f.menuMode=false;out=mode.Update(f,s);Check(!out.controls.sneak,"held menu stick cannot sneak after closing");
  f.right.thumbY=0;mode.Update(f,s);f.right.thumbY=-1;Check(mode.Update(f,s).controls.sneak,"neutral rearms vertical gameplay input");
 }

 for(int flags=0;flags<32;++flags) {
  HandPose hand;hand.valid=flags&1;hand.position={1,2,3};hand.aimValid=true;
  input::PoseData aim{};aim.active=flags&2;aim.pose.poseIsValid=flags&4;aim.pose.deviceIsConnected=flags&8;
  for(int i=0;i<3;++i) aim.pose.deviceToAbsoluteTracking.m[i][i]=1;
  aim.pose.deviceToAbsoluteTracking.m[0][3]=4;
  input::ApplyAimPose(hand,flags&16,aim);
  Check(hand.aimValid==(flags==31),"aim validity covers every raw/action/error/connection combination");
  if(hand.aimValid) Check(Near(hand.aimRelative.m[0][3],3)&&Near(hand.aimRelative.m[1][3],-2),"aim offset relative to raw controller");
 }

 for(int quadrant=0;quadrant<4;++quadrant) {
  const float sin[]={0,1,0,-1},cos[]={1,0,-1,0};
  const auto forward=HeadRelativeStick(0,1,sin[quadrant],cos[quadrant]);
  const auto right=HeadRelativeStick(1,0,sin[quadrant],cos[quadrant]);
  Check(Near(forward.x,-sin[quadrant])&&Near(forward.y,cos[quadrant]),"head-relative forward in every quadrant");
  Check(Near(right.x,cos[quadrant])&&Near(right.y,sin[quadrant]),"head-relative right in every quadrant");
  const auto back=HeadRelativeStick(0,-1,sin[quadrant],cos[quadrant]);
  const auto left=HeadRelativeStick(-1,0,sin[quadrant],cos[quadrant]);
  Check(Near(back.x,-forward.x)&&Near(back.y,-forward.y)&&Near(left.x,-right.x)&&Near(left.y,-right.y),"opposite movement directions");
 }
 {HandPose hand;hand.position={1,2,3};
  Check(Near(PointerOrigin(hand).x,1)&&Near(PointerDirection(hand).z,-1),"unbound aim uses raw pose");
  hand.aimValid=true;hand.aimPosition={3,4,5};hand.aimOrientation=FromAxisAngle(1,0,0,90);
  Check(Near(PointerOrigin(hand).x,3)&&Near(PointerDirection(hand).y,1),"bound aim position and orientation override raw pose");
  hand.aimValid=false;auto a=PointerTransform(hand),b=a;a.m[0][3]=2;b.m[1][3]=3;
  auto c=ComposeTrackingTransform(a,b);Check(Near(c.m[0][3],2)&&Near(c.m[1][3],3)&&Near(c.m[2][2],1),"beam transform composes offsets");
 }
 {TouchGesture touch;
  Check(!StepTouch(touch,true,false,0,0).click,"idle touch no click");
  Check(!StepTouch(touch,true,true,0,0).click,"contact down delays click");
  Check(!StepTouch(touch,true,true,2,2).click,"contact held no click");
  Check(StepTouch(touch,true,false,2,2).click,"contact release clicks");
  Check(!StepTouch(touch,true,false,2,2).click,"release clicks once");
  StepTouch(touch,true,true,0,0);Check(StepTouch(touch,true,true,0,-48).scroll==-2,"drag up scrolls down");
  Check(StepTouch(touch,true,true,0,24).scroll==3,"drag reverses");
  Check(!StepTouch(touch,true,false,0,24).click,"drag never clicks");
  StepTouch(touch,true,true,0,0);StepTouch(touch,false,true,0,0);
  Check(!StepTouch(touch,true,false,0,0).click,"tracking or panel loss cancels click");
  StepTouch(touch,true,true,0,0);StepTouch(touch,true,true,20,0);
  Check(!StepTouch(touch,true,false,20,0).click,"horizontal drag cancels click too");
 }
 {HandMode mode;HandSettings s;s.enabled=true;s.wristMenu=false;HandModeFrame f;
  f.headValid=true;f.menuMode=true;f.right.valid=true;f.cursorValid=true;
  f.menuQuad={};f.menuQuad.valid=true;f.menuQuad.centre={0,0,-1};f.menuQuad.right={1,0,0};f.menuQuad.up={0,1,0};f.menuQuad.width=2;f.menuQuad.height=2;
  f.layerPixelsWidth=f.layerPixelsHeight=1000;f.dtSeconds=.016f;
  mode.Update(f,s);f.right.thumbY=1;auto r=mode.Update(f,s);
  Check(r.menuScroll==1&&!r.gameMenuNav.up,"pointing stick scrolls hovered world menu without navigation");
  Check(mode.Update(f,s).menuScroll==0,"scroll first delay");f.dtSeconds=.4f;
  Check(mode.Update(f,s).menuScroll==1,"held pointing stick repeats scroll");f.right.thumbY=-1;
  Check(mode.Update(f,s).menuScroll==-1,"pointing stick scrolls down");
  f.right.thumbY=0;mode.Update(f,s);f.right.position.x=10;f.right.thumbY=1;
  Check(mode.Update(f,s).menuScroll==0,"off-panel does not scroll");
 }

	TestSessionPolicy();
	TestOnboardingModeTransition();
	TestNativeMenuNavigation();
	TestCombatTransitions();
	TestGestures();
	TestSpeedAndSwing();
	TestEdges();
	TestPlanner();
	TestGamepadPlanner();
	TestLaser();
	TestPoke();
	TestStickChord();
	TestStickNav();
	TestMenuHandAndSettingsMenu();
	TestHandPoses();
	TestWristTransform();
	TestStrikeByMotion();
	TestLaserOnBigQuad();
	TestMenusOnly();
	TestMainMenuLaser();
	TestLaserOnOwnPanel();

	if (g_failures != 0) {
		std::printf("%d check(s) FAILED\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
