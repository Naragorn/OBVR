// Checks the spell from the casting hand (vr/SpellAim.h, game/SpellReachLogic.h):
// the hand raised - ahead and high enough, too low, too close, behind, a view
// straight up or down, numbers that are not numbers; the aim along a hand's
// ray - ahead, turned either way, up and down, a ray straight up; the step -
// switched off, not Full VR, third person, a menu, the hand lost, no target
// spell, raised without a cast, a cast without the hand raised, a touch or
// self spell cast; and the walk of a spell's effects for one at range Target
// - none, the first, a later one, an unreadable effect, a list that loops.

#include <cmath>
#include <cstdio>
#include <limits>

#include "game/SpellReachLogic.h"
#include "vr/SpellAim.h"

namespace {

using namespace obvr::vr;
using obvr::NiPoint3;
using ::UInt32;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float eps = 0.001f) { return a - b < eps && b - a < eps; }

const float kNaN = std::numeric_limits<float>::quiet_NaN();
const NiPoint3 kAhead{0.0f, 1.0f, 0.0f};

void TestRaised() {
	std::printf("The casting hand raised\n");
	const float below = 0.45f;
	const float ahead = 0.15f;
	Check(CastingHandRaised(NiPoint3{0.1f, 0.4f, -0.25f}, kAhead, below, ahead),
	      "held out ahead at chest height: raised");
	Check(!CastingHandRaised(NiPoint3{0.2f, 0.1f, -0.65f}, kAhead, below, ahead),
	      "hanging at the side: not raised");
	Check(!CastingHandRaised(NiPoint3{0.0f, 0.4f, -0.60f}, kAhead, below, ahead),
	      "ahead but low at the belly: not raised");
	Check(!CastingHandRaised(NiPoint3{0.0f, 0.10f, -0.10f}, kAhead, below, ahead),
	      "high but at the face: not far enough ahead");
	Check(!CastingHandRaised(NiPoint3{0.0f, -0.4f, -0.20f}, kAhead, below, ahead),
	      "behind the head: not raised");
	Check(CastingHandRaised(NiPoint3{0.0f, 0.4f, -0.45f}, kAhead, below, ahead),
	      "exactly at the height's limit: raised");
	Check(CastingHandRaised(NiPoint3{0.0f, 0.4f, 0.30f}, kAhead, below, ahead),
	      "held over the head and ahead: raised");
	// The view is levelled: looking down at the hand does not take "ahead" away.
	Check(CastingHandRaised(NiPoint3{0.0f, 0.4f, -0.25f}, NiPoint3{0.0f, 0.5f, -0.866f}, below, ahead),
	      "looking down at it: ahead along the levelled view, raised");
	Check(CastingHandRaised(NiPoint3{0.4f, 0.0f, -0.25f}, NiPoint3{1.0f, 0.0f, 0.0f}, below, ahead),
	      "the view turned right, the hand out to the right: raised");
	Check(!CastingHandRaised(NiPoint3{0.0f, 0.4f, -0.25f}, NiPoint3{0.0f, 0.0f, 1.0f}, below, ahead),
	      "a view straight up has no level ahead: not raised");
	Check(!CastingHandRaised(NiPoint3{kNaN, 0.4f, -0.25f}, kAhead, below, ahead), "a hand that is not a number");
	Check(!CastingHandRaised(NiPoint3{0.0f, 0.4f, -0.25f}, NiPoint3{kNaN, 1.0f, 0.0f}, below, ahead),
	      "a view that is not a number");
	Check(!CastingHandRaised(NiPoint3{0.0f, 0.4f, -0.25f}, kAhead, kNaN, ahead), "a height limit that is not a number");
}

// The casting hand height frame by frame, as CameraHook.cpp steps it:
// CastingHandRaised with last frame's verdict (SpellAimVerdict::raised), a
// target spell ready, no cast. Returns how often the hand changed state.
int RaiseChanges(const NiPoint3* hand, int frames, bool& onAtEnd, int menuFrame = -1) {
	SpellAimSettings s;
	SpellAimVerdict last;
	int changes = 0;
	for (int f = 0; f < frames; ++f) {
		SpellAimInput in;
		in.fullVr = true;
		in.firstPerson = true;
		in.menuUp = f == menuFrame;
		in.castingHandValid = true;
		in.reach = SpellReach::Target;
		in.raised = CastingHandRaised(hand[f], kAhead, s.raiseBelowEyesMetres, s.raiseAheadMetres, last.raised);
		const SpellAimVerdict v = StepSpellAim(in, s);
		Check(!v.crosshair, "hand movement alone never shows the crosshair");
		changes += v.raised != last.raised ? 1 : 0;
		last = v;
	}
	onAtEnd = last.raised;
	return changes;
}

void TestRaisedEdge() {
	std::printf("The casting hand at the raise's edge, frame by frame\n");
	// Held at chest height a hand's breadth ahead, its height trembling round
	// the line 45 cm under the eyes, as Nadi's OBVR.log of 2026-11-29 has the
	// crosshair come and go (lines 4624-4625; and 2026-11-28, lines 2120-2144).
	NiPoint3 low[20];
	for (int f = 0; f < 20; ++f) {
		low[f] = NiPoint3{0.0f, 0.30f, -0.45f + ((f % 3) == 0 ? 0.01f : (f % 3) == 1 ? -0.01f : 0.005f)};
	}
	bool on = false;
	const int lowChanges = RaiseChanges(low, 20, on);
	std::printf("    a hand trembling a centimetre round the height's line: %d change(s) in 20 frames\n", lowChanges);
	Check(lowChanges == 1 && on, "trembling at the height's line: the raised state stays set");
	// The same at the line ahead: 15 cm before the eyes.
	NiPoint3 near[20];
	for (int f = 0; f < 20; ++f) {
		near[f] = NiPoint3{0.0f, 0.15f + ((f % 2) == 0 ? 0.008f : -0.008f), -0.20f};
	}
	Check(RaiseChanges(near, 20, on) == 1 && on, "trembling at the line ahead: the same");
	// Lowered for good: gone once past the let-go, not before.
	const NiPoint3 lowered[4] = {NiPoint3{0.0f, 0.3f, -0.40f}, NiPoint3{0.0f, 0.3f, -0.49f},
	                             NiPoint3{0.0f, 0.3f, -0.51f}, NiPoint3{0.0f, 0.3f, -0.48f}};
	Check(RaiseChanges(lowered, 2, on) == 1 && on, "lowered 4 cm under the line: still up");
	Check(RaiseChanges(lowered, 4, on) == 2 && !on, "6 cm under it: gone, and not back at 3 cm under");
	// Raised from low: at the line itself, as before.
	const NiPoint3 raising[3] = {NiPoint3{0.0f, 0.3f, -0.60f}, NiPoint3{0.0f, 0.3f, -0.47f},
	                             NiPoint3{0.0f, 0.3f, -0.44f}};
	Check(RaiseChanges(raising, 3, on) == 1 && on, "raised from low: on at the line, not 2 cm under it");
	// A menu frame between: the memory goes with it.
	NiPoint3 held[6];
	for (int f = 0; f < 6; ++f) {
		held[f] = NiPoint3{0.0f, 0.3f, f < 2 ? -0.40f : -0.48f};
	}
	Check(RaiseChanges(held, 6, on, 3) == 2 && !on,
	      "a menu frame while held 3 cm under the line: off with the menu, and up again only at the line");
}

void TestAim() {
	std::printf("The aim along the hand's ray\n");
	float yaw = 9.0f;
	float sinPitch = 9.0f;
	const NiPoint3 levelRight{1.0f, 0.0f, 0.0f};  // a head facing +y, its right axis level
	Check(AimAlong(levelRight, NiPoint3{0.0f, 1.0f, 0.0f}, yaw, sinPitch) && Near(yaw, 0.0f) && Near(sinPitch, 0.0f),
	      "straight ahead: no turn, level");
	Check(AimAlong(levelRight, NiPoint3{1.0f, 1.0f, 0.0f}, yaw, sinPitch) && Near(yaw, -0.7854f),
	      "to the right: a turn of -45 degrees, as the grab's reach turns (atan2(-x, y))");
	Check(AimAlong(levelRight, NiPoint3{-1.0f, 1.0f, 0.0f}, yaw, sinPitch) && Near(yaw, 0.7854f),
	      "to the left: +45 degrees");
	Check(AimAlong(levelRight, NiPoint3{0.0f, 1.0f, 1.0f}, yaw, sinPitch) && Near(sinPitch, 0.7071f),
	      "up 45 degrees: the sine of the world's pitch, positive up");
	Check(AimAlong(levelRight, NiPoint3{0.0f, 3.0f, -3.0f}, yaw, sinPitch) && Near(sinPitch, -0.7071f),
	      "the pitch from the world's ray, not the head's (a head looking down)");
	// The head tilted (controls-spec, the bow's fix of 2026-11-15: the weapon hand and the spell's line had the
	// same error): the turn is the ray's heading less the head's, both laid flat - a head looking 45 degrees
	// down or tilted to the side has the heading of its right axis, which stays level when it only looks down.
	// Read in the head's own frame, a ray 30 degrees right of a head looking 45 down turned 39 degrees.
	const float d2r = 3.14159265f / 180.0f;
	const NiPoint3 right30{std::sin(30.0f * d2r), std::cos(30.0f * d2r), 0.0f};
	Check(AimAlong(levelRight, right30, yaw, sinPitch) && Near(yaw, -30.0f * d2r),
	      "a head looking 45 degrees down (its right axis level), a ray 30 right: -30, not -39");
	const NiPoint3 rolledRight{std::cos(20.0f * d2r), 0.0f, std::sin(20.0f * d2r)};
	const NiPoint3 aheadUp{0.0f, std::cos(25.0f * d2r), std::sin(25.0f * d2r)};
	Check(AimAlong(rolledRight, aheadUp, yaw, sinPitch) && Near(yaw, 0.0f) && Near(sinPitch, std::sin(25.0f * d2r)),
	      "a head tilted 20 degrees to the side, a ray ahead and 25 up: no turn");
	const NiPoint3 turnedRight{std::cos(40.0f * d2r), std::sin(40.0f * d2r), 0.0f};
	const NiPoint3 left10{-std::sin(10.0f * d2r), std::cos(10.0f * d2r), 0.0f};
	Check(AimAlong(turnedRight, left10, yaw, sinPitch) && Near(yaw, -30.0f * d2r),
	      "a head turned 40 left, a ray 10 left: 30 to the right of the head");
	const NiPoint3 backRight{-1.0f, 0.0f, 0.0f};
	const NiPoint3 back170{-std::sin(170.0f * d2r), std::cos(170.0f * d2r), 0.0f};
	Check(AimAlong(backRight, back170, yaw, sinPitch) && Near(yaw, -10.0f * d2r),
	      "a head facing back, a ray 170 left of ahead: 10 right, the short way round");
	Check(!AimAlong(levelRight, NiPoint3{0.0f, 0.0f, 1.0f}, yaw, sinPitch), "a ray straight up: no heading, refused");
	Check(!AimAlong(NiPoint3{0.0f, 0.0f, 1.0f}, NiPoint3{0.0f, 1.0f, 0.0f}, yaw, sinPitch),
	      "a head on its side (its right axis straight up): no heading, refused");
	Check(!AimAlong(levelRight, NiPoint3{0.0f, 0.0f, 0.0f}, yaw, sinPitch), "a world ray of no length: refused");
	Check(!AimAlong(NiPoint3{kNaN, 0.0f, 0.0f}, NiPoint3{0.0f, 1.0f, 0.0f}, yaw, sinPitch), "a head not a number: refused");
	Check(!AimAlong(levelRight, NiPoint3{kNaN, 1.0f, 0.0f}, yaw, sinPitch), "a ray not a number: refused");
}

SpellAimInput Ready() {
	SpellAimInput in;
	in.fullVr = true;
	in.firstPerson = true;
	in.menuUp = false;
	in.castingHandValid = true;
	in.reach = SpellReach::Target;
	in.castActive = false;
	in.raised = true;
	return in;
}

void TestStep() {
	std::printf("The step\n");
	SpellAimSettings on;
	on.enabled = true;

	SpellAimVerdict v = StepSpellAim(Ready(), on);
	Check(!v.crosshair && !v.aim && !v.origin, "a raised hand alone is idle");

	SpellAimInput casting = Ready();
	casting.castHeld = true;
	v = StepSpellAim(casting, on);
	Check(v.crosshair && !v.aim && !v.origin, "holding the trigger previews the target before the cast");
	casting.castActive = true;
	v = StepSpellAim(casting, on);
	Check(v.crosshair && v.aim && v.origin, "and casting: the crosshair, the aim and the origin at the hand");

	casting.raised = false;
	v = StepSpellAim(casting, on);
	Check(v.crosshair && v.aim && v.origin, "a cast with the hand not raised still aims along it and shows where");

	SpellAimInput released = casting;
	released.castHeld = false;
	v = StepSpellAim(released, on);
	Check(!v.crosshair && v.aim && v.origin, "release hides the reticle without redirecting the projectile");

	SpellAimInput lowered = Ready();
	lowered.raised = false;
	v = StepSpellAim(lowered, on);
	Check(!v.crosshair && !v.aim && !v.origin, "the hand down, no cast: nothing");

	SpellAimInput touch = Ready();
	touch.castHeld = true;
	touch.reach = SpellReach::Touch;
	touch.castActive = true;
	v = StepSpellAim(touch, on);
	Check(!v.crosshair && v.aim && v.touchReach && v.origin,
	      "a touch spell cast (Nadi: \"das ziel an der hand ... direkt nach der hand\"): no crosshair, aimed at "
	      "what is just past the hand, from the hand");
	touch.raised = false;
	v = StepSpellAim(touch, on);
	Check(!v.crosshair && v.aim && v.touchReach, "the hand not raised: the same");
	touch.castActive = false;
	touch.raised = true;
	v = StepSpellAim(touch, on);
	Check(!v.crosshair && !v.aim && !v.origin, "a touch spell ready, no cast: nothing, not even raised");
	touch.castActive = true;
	touch.reach = SpellReach::Self;
	v = StepSpellAim(touch, on);
	Check(!v.crosshair && !v.aim && !v.touchReach && v.origin, "a self spell: the gaze's aim, from the hand");
	touch.reach = SpellReach::Unknown;
	v = StepSpellAim(touch, on);
	Check(!v.crosshair && !v.aim && v.origin, "an unreadable spell the same");
	v = StepSpellAim(casting, on);
	Check(!v.touchReach, "a target spell aims along the laser, not at the reach");

	SpellAimSettings off;
	off.enabled = false;
	v = StepSpellAim(casting, off);
	Check(!v.crosshair && !v.aim && !v.origin, "switched off: nothing");

	SpellAimInput flat = casting;
	flat.fullVr = false;
	v = StepSpellAim(flat, on);
	Check(!v.crosshair && !v.aim && !v.origin, "not Full VR: nothing");

	SpellAimInput third = casting;
	third.firstPerson = false;
	v = StepSpellAim(third, on);
	Check(!v.crosshair && !v.aim && !v.origin, "third person: nothing");

	SpellAimInput menu = casting;
	menu.menuUp = true;
	v = StepSpellAim(menu, on);
	Check(!v.crosshair && !v.aim && !v.origin, "a menu up: nothing");

	SpellAimInput lost = casting;
	lost.castingHandValid = false;
	v = StepSpellAim(lost, on);
	Check(!v.crosshair && !v.aim && !v.origin, "the casting hand not tracked: nothing");
}

void TestDepth() {
	std::printf("The crosshair's depth along an aim ray\n");
	// The ray from 0.3 m ahead of the hand, 60 m long.
	Check(Near(AimRayDepthMetres(true, true, 0.25f, 0.3f, 60.0f, 3.0f, 0.5f), 15.3f),
	      "a hit a quarter along: its distance from the ray's start plus the start");
	Check(Near(AimRayDepthMetres(true, false, 1.0f, 0.3f, 60.0f, 3.0f, 0.5f), 3.0f), "nothing hit: the fallback");
	Check(Near(AimRayDepthMetres(false, true, 0.25f, 0.3f, 60.0f, 3.0f, 0.5f), 3.0f),
	      "the world not asked: the fallback");
	Check(Near(AimRayDepthMetres(true, true, 0.0f, 0.1f, 60.0f, 3.0f, 0.5f), 0.5f),
	      "a wall at the hand: no nearer than the least depth");
	Check(Near(AimRayDepthMetres(true, true, kNaN, 0.3f, 60.0f, 3.0f, 0.5f), 3.0f), "a fraction not a number");
	Check(Near(AimRayDepthMetres(true, true, 1.5f, 0.3f, 60.0f, 3.0f, 0.5f), 3.0f), "a fraction past the end");
	Check(Near(AimRayDepthMetres(true, true, -0.1f, 0.3f, 60.0f, 3.0f, 0.5f), 3.0f), "a fraction before the start");
}

void TestTouchPoint() {
	std::printf("Where a touch spell is aimed\n");
	const NiPoint3 p = TouchReachPoint(NiPoint3{10.0f, 20.0f, 30.0f}, NiPoint3{0.0f, 2.0f, 0.0f}, 14.0f);
	Check(Near(p.x, 10.0f) && Near(p.y, 34.0f) && Near(p.z, 30.0f),
	      "the palm plus the reach along the hand's ray, the ray's length taken out");
	const NiPoint3 q = TouchReachPoint(NiPoint3{1.0f, 2.0f, 3.0f}, NiPoint3{0.0f, 0.0f, 0.0f}, 14.0f);
	Check(Near(q.x, 1.0f) && Near(q.y, 2.0f) && Near(q.z, 3.0f), "a ray of no length: the palm itself");
}

// A small memory of words for the walk, by address.
struct FakeMemory {
	UInt32 address[32];
	UInt32 value[32];
	int count = 0;
	void Set(UInt32 a, UInt32 v) {
		address[count] = a;
		value[count] = v;
		++count;
	}
	UInt32 operator()(UInt32 a) const {
		for (int i = 0; i < count; ++i) {
			if (address[i] == a) {
				return value[i];
			}
		}
		return 0;
	}
};

bool Plausible(UInt32 a) { return a >= 0x1000; }

void TestReach() {
	std::printf("The spell's reach from its effects\n");
	using obvr::game::SpellReachOf;
	const UInt32 item = 0x2000;
	// The list's head is embedded at item+0x0C: its effect at +0x10 (item+0x0C+4)
	// and its next node at +0x14; a further node's effect at its +0 and next at
	// its +4 (the engine's walk at 0x0069A060: data at node+4, next-4).
	FakeMemory none;
	Check(SpellReachOf(item, none, Plausible, 8) == SpellReach::Unknown, "no effect at all: unknown");

	FakeMemory self;
	self.Set(item + 0x10, 0x3000);
	self.Set(0x3000 + 0x10, 0);
	Check(SpellReachOf(item, self, Plausible, 8) == SpellReach::Self, "one effect on self: self");

	FakeMemory target;
	target.Set(item + 0x10, 0x3000);
	target.Set(0x3000 + 0x10, 2);
	Check(SpellReachOf(item, target, Plausible, 8) == SpellReach::Target, "one effect at a target: target");

	FakeMemory later;
	later.Set(item + 0x10, 0x3000);
	later.Set(0x3000 + 0x10, 1);
	later.Set(item + 0x14, 0x4000);
	later.Set(0x4000, 0x5000);
	later.Set(0x5000 + 0x10, 2);
	Check(SpellReachOf(item, later, Plausible, 8) == SpellReach::Target,
	      "touch first, a target effect second: target (the widest)");

	FakeMemory touchOnly;
	touchOnly.Set(item + 0x10, 0x3000);
	touchOnly.Set(0x3000 + 0x10, 1);
	touchOnly.Set(item + 0x14, 0x4000);
	touchOnly.Set(0x4000, 0x5000);
	touchOnly.Set(0x5000 + 0x10, 0);
	Check(SpellReachOf(item, touchOnly, Plausible, 8) == SpellReach::Touch, "touch and self: touch");

	FakeMemory odd;
	odd.Set(item + 0x10, 0x3000);
	odd.Set(0x3000 + 0x10, 7);
	Check(SpellReachOf(item, odd, Plausible, 8) == SpellReach::Unknown, "a range that is no range: unknown");

	FakeMemory badEffect;
	badEffect.Set(item + 0x10, 0x10);
	Check(SpellReachOf(item, badEffect, Plausible, 8) == SpellReach::Unknown, "an effect pointer that is no object");

	FakeMemory loop;
	loop.Set(item + 0x10, 0x3000);
	loop.Set(0x3000 + 0x10, 1);
	loop.Set(item + 0x14, 0x4000);
	loop.Set(0x4000, 0x3000);
	loop.Set(0x4004, 0x4000);  // the node points at itself
	Check(SpellReachOf(item, loop, Plausible, 8) == SpellReach::Touch, "a list that loops ends after the limit");

	Check(SpellReachOf(0, target, Plausible, 8) == SpellReach::Unknown, "no item: unknown");
}

}  // namespace

int main() {
	TestRaised();
	TestRaisedEdge();
	TestAim();
	TestStep();
	TestDepth();
	TestTouchPoint();
	TestReach();
	if (g_failures != 0) {
		std::printf("%d failure(s)\n", g_failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
