// Checks the grinding gesture (vr/AlchemyGrind.h) with recorded-like paths:
// circles in the bowl at 90, 72 and 30 frames a second and with jittered
// frame times, a still hand's tracking noise, a one-frame tracking gap, a
// flick past the speed cap, pounding, the tip out of the band; and the lift
// that takes an ingredient back out.

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "vr/AlchemyGrind.h"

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

const GrindSettings kS;

// A tip circling the bowl's axis at `radius`, `speed` m/s, near the floor.
NiPoint3 CircleAt(float t, float radius, float speed) {
	const float w = speed / radius;
	return NiPoint3{radius * std::cos(w * t), radius * std::sin(w * t), kS.floorMetres + 0.01f};
}

struct Tally {
	UInt32 strokes = 0;
	UInt32 maxInFrame = 0;
	UInt32 grindingFrames = 0;
	UInt32 frames = 0;
};

// `seconds` of circling, frame time `dt` (or jittered between 1/120 and 1/30
// when dt is 0), every `gapEvery`-th frame without tracking (0: none).
Tally Circle(float seconds, float dt, float radius, float speed, UInt32 gapEvery = 0, bool tool = true) {
	GrindState g;
	Tally t;
	float clock = 0.0f;
	std::srand(11);
	while (clock < seconds) {
		const float step = dt > 0.0f ? dt
		                             : 1.0f / 120.0f + (static_cast<float>(std::rand() % 1000) / 1000.0f) *
		                                                   (1.0f / 30.0f - 1.0f / 120.0f);
		clock += step;
		GrindInput in;
		in.tool = tool;
		in.tipValid = gapEvery == 0 || (t.frames % gapEvery) != gapEvery - 1;
		in.tip = CircleAt(clock, radius, speed);
		in.dt = step;
		const GrindVerdict v = StepGrind(g, in, kS);
		t.strokes += v.strokes;
		t.maxInFrame = v.strokes > t.maxInFrame ? v.strokes : t.maxInFrame;
		t.grindingFrames += v.grinding ? 1 : 0;
		++t.frames;
	}
	return t;
}

void TestCircles() {
	std::printf("circles\n");
	// 0.4 m/s for 4.5 s: 1.8 m of path, 20 strokes of 9 cm (a chord is a hair
	// shorter than its arc).
	const Tally at90 = Circle(4.5f, 1.0f / 90.0f, 0.035f, 0.4f);
	Check(at90.strokes >= 19 && at90.strokes <= 20, "90 Hz: 1.8 m of circling is 19-20 strokes");
	const Tally at72 = Circle(4.5f, 1.0f / 72.0f, 0.035f, 0.4f);
	const Tally at30 = Circle(4.5f, 1.0f / 30.0f, 0.035f, 0.4f);
	const Tally jitter = Circle(4.5f, 0.0f, 0.035f, 0.4f);
	std::printf("    strokes: 90 Hz %u, 72 Hz %u, 30 Hz %u, jittered %u\n", at90.strokes, at72.strokes, at30.strokes,
	            jitter.strokes);
	Check(at72.strokes + 1 >= at90.strokes && at72.strokes <= at90.strokes + 1, "72 Hz grinds as 90 Hz (within one)");
	Check(at30.strokes + 2 >= at90.strokes && at30.strokes <= at90.strokes + 1,
	      "30 Hz grinds as 90 Hz (within two: chords cut the circle shorter)");
	Check(jitter.strokes + 2 >= at90.strokes && jitter.strokes <= at90.strokes + 1, "jittered frame times grind alike");
	Check(at90.maxInFrame <= 1 && at30.maxInFrame <= 1 && jitter.maxInFrame <= 1, "never two strokes in one frame");
	Check(at90.grindingFrames + 2 >= at90.frames, "grinding is felt on every frame of the circling");
}

void TestStillNoise() {
	std::printf("still hand\n");
	GrindState g;
	UInt32 strokes = 0;
	UInt32 grinding = 0;
	std::srand(3);
	for (UInt32 i = 0; i < 90 * 20; ++i) {
		GrindInput in;
		in.tool = true;
		in.tipValid = true;
		const float n = 0.002f;
		in.tip = NiPoint3{0.01f + n * (static_cast<float>(std::rand() % 2001) / 1000.0f - 1.0f),
		                  n * (static_cast<float>(std::rand() % 2001) / 1000.0f - 1.0f),
		                  kS.floorMetres + 0.01f + n * (static_cast<float>(std::rand() % 2001) / 1000.0f - 1.0f)};
		in.dt = 1.0f / 90.0f;
		const GrindVerdict v = StepGrind(g, in, kS);
		strokes += v.strokes;
		grinding += v.grinding ? 1 : 0;
	}
	Check(strokes == 0, "20 s of a still hand with 2 mm noise grinds nothing");
	Check(grinding == 0, "and never buzzes as grinding");
}

void TestGap() {
	std::printf("tracking gap\n");
	const Tally clean = Circle(4.5f, 1.0f / 90.0f, 0.035f, 0.4f);
	const Tally gaps = Circle(4.5f, 1.0f / 90.0f, 0.035f, 0.4f, 30);
	std::printf("    strokes: clean %u, a frame lost in every 30 %u\n", clean.strokes, gaps.strokes);
	Check(gaps.strokes <= clean.strokes && gaps.strokes + 2 >= clean.strokes,
	      "a lost frame in every 30: never more, at most two fewer (the gap's move is not counted)");
	Check(gaps.maxInFrame <= 1, "no jump after a gap");
	// A jump across a gap: the tip comes back 5 cm away - nothing counted for it.
	GrindState g;
	GrindInput in;
	in.tool = true;
	in.tipValid = true;
	in.dt = 1.0f / 90.0f;
	in.tip = NiPoint3{0.0f, 0.0f, kS.floorMetres};
	StepGrind(g, in, kS);
	in.tipValid = false;
	StepGrind(g, in, kS);
	in.tipValid = true;
	in.tip = NiPoint3{0.05f, 0.0f, kS.floorMetres};
	StepGrind(g, in, kS);
	Check(g.path == 0.0f, "the move across a lost frame adds nothing");
}

void TestCap() {
	std::printf("speed cap\n");
	const Tally flick = Circle(2.0f, 1.0f / 90.0f, 0.04f, 3.0f);
	// 2 s at the 0.8 m/s cap is 1.6 m: about 17 strokes, not the 66 of 3 m/s.
	std::printf("    a 3 m/s flick for 2 s: %u strokes\n", flick.strokes);
	Check(flick.strokes <= 18 && flick.strokes >= 15, "faster than the cap grinds at the cap");
}

void TestPound() {
	std::printf("pounding\n");
	GrindState g;
	UInt32 strokes = 0;
	for (UInt32 i = 0; i < 90 * 3; ++i) {
		GrindInput in;
		in.tool = true;
		in.tipValid = true;
		in.dt = 1.0f / 90.0f;
		const float t = static_cast<float>(i) / 90.0f;
		// 4 cm up and down twice a second: 16 cm a second, 8 cm counted.
		in.tip = NiPoint3{0.0f, 0.0f, kS.floorMetres + 0.02f * std::sin(t * 2.0f * 3.14159265f * 2.0f)};
		strokes += StepGrind(g, in, kS).strokes;
	}
	const float counted = static_cast<float>(strokes) * kS.strokeMetres + g.path;
	std::printf("    3 s of pounding: %.3f m counted\n", static_cast<double>(counted));
	// Half of 48 cm is 24; the dead band loses up to a centimetre at each of
	// the 12 turns, so 12 to 24 cm count.
	Check(counted > 0.11f && counted <= 0.25f, "pounding counts, at most half its path (the dead band eats the turns)");
}

void TestOutside() {
	std::printf("outside the band\n");
	GrindState g;
	UInt32 strokes = 0;
	for (UInt32 i = 0; i < 900; ++i) {
		GrindInput in;
		in.tool = true;
		in.tipValid = true;
		in.dt = 1.0f / 90.0f;
		const float t = static_cast<float>(i) / 90.0f;
		in.tip = NiPoint3{0.035f * std::cos(t * 10.0f), 0.035f * std::sin(t * 10.0f), kS.floorMetres + 0.05f};
		strokes += StepGrind(g, in, kS).strokes;
	}
	Check(strokes == 0, "circling 5 cm over the floor grinds nothing");
	const Tally noTool = Circle(4.5f, 1.0f / 90.0f, 0.035f, 0.4f, 0, false);
	Check(noTool.strokes == 0, "without the pestle (or a fist) nothing grinds");
	const Tally wide = Circle(4.5f, 1.0f / 90.0f, 0.09f, 0.4f);
	Check(wide.strokes == 0, "circling outside the bowl's wall grinds nothing");
	GrindState n;
	GrindInput nan;
	nan.tool = true;
	nan.tipValid = true;
	nan.dt = std::nanf("");
	nan.tip = NiPoint3{0.0f, 0.0f, kS.floorMetres};
	StepGrind(n, nan, kS);
	nan.tip.x = 0.03f;
	const GrindVerdict v = StepGrind(n, nan, kS);
	Check(v.strokes == 0 && n.path == 0.0f, "a frame time that is not a number counts nothing");
}

void TestLift() {
	std::printf("lift out\n");
	const LiftSettings ls;
	LiftState l;
	LiftInput in;
	in.handValid = true;
	in.closed = true;
	in.closedNow = true;
	in.hand = NiPoint3{0.01f, 0.0f, -0.03f};
	Check(!StepLift(l, in, kS.innerRadiusMetres, kS, ls) && l.closedInBowl, "closed in the bowl's mouth");
	in.closedNow = false;
	in.hand.z = 0.03f;
	Check(!StepLift(l, in, kS.innerRadiusMetres, kS, ls), "rising, not out yet");
	in.hand.z = 0.07f;
	Check(StepLift(l, in, kS.innerRadiusMetres, kS, ls), "lifted out: takes the top one");
	Check(!StepLift(l, in, kS.innerRadiusMetres, kS, ls), "once");

	LiftState l2;
	in.closedNow = true;
	in.hand = NiPoint3{0.0f, 0.0f, -0.05f};
	StepLift(l2, in, kS.innerRadiusMetres, kS, ls);
	in.closedNow = false;
	in.strokes = 1;
	StepLift(l2, in, kS.innerRadiusMetres, kS, ls);
	in.strokes = 0;
	in.hand.z = 0.08f;
	Check(!StepLift(l2, in, kS.innerRadiusMetres, kS, ls), "a fist that ground a stroke takes nothing out");

	LiftState l3;
	in.closedNow = true;
	in.hand = NiPoint3{0.15f, 0.0f, -0.02f};
	StepLift(l3, in, kS.innerRadiusMetres, kS, ls);
	in.closedNow = false;
	in.hand = NiPoint3{0.0f, 0.0f, 0.08f};
	Check(!StepLift(l3, in, kS.innerRadiusMetres, kS, ls), "closed beside the bowl: nothing");

	LiftState l4;
	in.closedNow = true;
	in.hand = NiPoint3{0.0f, 0.0f, -0.02f};
	StepLift(l4, in, kS.innerRadiusMetres, kS, ls);
	in.closedNow = false;
	in.closed = false;
	StepLift(l4, in, kS.innerRadiusMetres, kS, ls);
	in.closed = true;
	in.hand.z = 0.08f;
	Check(!StepLift(l4, in, kS.innerRadiusMetres, kS, ls), "opened in the bowl and lifted: nothing");

	LiftState l5;
	in.closedNow = true;
	in.hand = NiPoint3{0.0f, 0.0f, -0.02f};
	StepLift(l5, in, kS.innerRadiusMetres, kS, ls);
	in.closedNow = false;
	in.handValid = false;
	StepLift(l5, in, kS.innerRadiusMetres, kS, ls);
	in.handValid = true;
	in.hand.z = 0.08f;
	Check(!StepLift(l5, in, kS.innerRadiusMetres, kS, ls), "tracking lost in the bowl: nothing taken on its return");
}

}  // namespace

void TestKeepOut() {
	std::printf("hands kept out of the world near the mortar\n");
	const KeepOutSettings k;
	const float mid = -k.middleBelowRimMetres;
	Check(!StepKeepOut(false, NiPoint3{0.0f, 0.0f, 0.60f}, k), "a hand 60 cm over the bowl: in the world");
	Check(StepKeepOut(false, NiPoint3{0.0f, 0.0f, -0.02f}, k), "a hand in the bowl: out");
	Check(StepKeepOut(false, NiPoint3{0.0f, 0.29f, mid}, k), "29 cm beside its middle: out");
	Check(!StepKeepOut(false, NiPoint3{0.0f, 0.31f, mid}, k), "31 cm beside, not out yet: stays in");
	Check(StepKeepOut(true, NiPoint3{0.0f, 0.35f, mid}, k), "out, 35 cm away: stays out");
	Check(!StepKeepOut(true, NiPoint3{0.0f, 0.37f, mid}, k), "out, 37 cm away: back in");
	// A hand going round the bowl and lifted out a centimetre a frame: one
	// change out and one back, never back and forth.
	bool out = false;
	int changes = 0;
	for (int i = 0; i < 200; ++i) {
		const float a = 0.2f * static_cast<float>(i);
		NiPoint3 hand{0.03f * std::cos(a), 0.03f * std::sin(a), -0.08f};
		if (i >= 100) {
			hand.z = -0.08f + 0.01f * static_cast<float>(i - 100);
		}
		if (i < 40) {
			hand.z = 0.60f - 0.017f * static_cast<float>(i);
		}
		const bool now = StepKeepOut(out, hand, k);
		changes += now != out ? 1 : 0;
		out = now;
	}
	Check(changes == 2 && !out, "in, out once while it works, in once when lifted away");
	// Out before the hand's body can touch the mortar, and back in only past
	// it: the body reaches 13 units along the hand and 2.5 round (0.19 m from
	// the grip at 70 units a metre - every way it points), the apprentice
	// mortar 0.105 m from its middle to its rim's edge (13 x 13 x 16.7 cm).
	Check(k.enterMetres >= 0.19f + 0.105f, "out before the body reaches the mortar");
	Check(k.leaveMetres > k.enterMetres + 0.05f, "back in 5 cm or more further out");
}

int main() {
	TestKeepOut();
	TestCircles();
	TestStillNoise();
	TestGap();
	TestCap();
	TestPound();
	TestOutside();
	TestLift();
	if (g_failures != 0) {
		std::printf("%d FAILED\n", g_failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
