// Checks the rider's body in the saddle (game/BodySeatLogic.h): the head wanted behind the eyes and back under a
// bowed head, and the trunk's bend from the engine's seat towards it - none when the head is where it is wanted, a
// bend for a head ahead or aside, the hips lifted for a head above (up to the cap) and the rest a gap, the bend capped
// for a head far off, the gap for a head below or at the pivot, straight against, and the refusals for numbers that
// are not numbers and a trunk of no length.

#include <cmath>
#include <cstdio>

#include "game/BodySeatLogic.h"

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

bool Near(float a, float b, float eps = 1e-2f) { return std::fabs(a - b) < eps; }
bool Near(const NiPoint3& a, const NiPoint3& b, float eps = 1e-2f) {
	return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps);
}
float Length(const NiPoint3& p) { return std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }

// The engine's seat: the spine's first bone at 100 units up, the head 40 above it.
const NiPoint3 kPivot{10.0f, 20.0f, 100.0f};
const NiPoint3 kHead{10.0f, 20.0f, 140.0f};
const NiPoint3 kNone{0.0f, 0.0f, 0.0f};

// Where the trunk's top lands after the bend.
NiPoint3 Landed(const SeatBend& b) {
	return kPivot + NiPoint3{0.0f, 0.0f, b.liftUnits} + b.turn * (kHead - kPivot);
}

void TestHeadWanted() {
	std::printf("The head wanted behind the eyes\n");
	const NiPoint3 eyes{0.0f, 0.0f, 180.0f};
	Check(Near(SeatHeadWanted(eyes, NiMatrix33::Identity(), NiPoint3{0.0f, 14.0f, 6.0f}, kNone),
	           NiPoint3{0.0f, -14.0f, 174.0f}),
	      "facing +y: 14 behind and 6 under the eyes");
	NiMatrix33 yaw{};  // the head turned to face +x (its forward, column 1, along x)
	yaw.data[0][0] = 0.0f;
	yaw.data[0][1] = 1.0f;
	yaw.data[0][2] = 0.0f;
	yaw.data[1][0] = -1.0f;
	yaw.data[1][1] = 0.0f;
	yaw.data[1][2] = 0.0f;
	yaw.data[2][0] = 0.0f;
	yaw.data[2][1] = 0.0f;
	yaw.data[2][2] = 1.0f;
	Check(Near(SeatHeadWanted(eyes, yaw, NiPoint3{0.0f, 14.0f, 6.0f}, kNone), NiPoint3{-14.0f, 0.0f, 174.0f}),
	      "facing +x: 14 behind along x");
	Check(Near(SeatHeadWanted(eyes, NiMatrix33::Identity(), NiPoint3{0.0f, 14.0f, 6.0f}, NiPoint3{0.0f, 5.0f, 0.0f}),
	           NiPoint3{0.0f, -19.0f, 174.0f}),
	      "a look down's step back of 5 along the face: 5 further back");
}

void TestNoBend() {
	std::printf("The head where it is wanted\n");
	const SeatBend b = SeatBendFor(kPivot, kHead, kHead);
	Check(b.valid && Near(b.degrees, 0.0f) && Near(b.liftUnits, 0.0f) && Near(b.gapUnits, 0.0f),
	      "nothing bent, nothing lifted, no gap: the body as the engine seats it");
}

void TestLeanAhead() {
	std::printf("A head ahead and aside\n");
	const NiPoint3 ahead = kHead + NiPoint3{0.0f, 10.0f, -1.25f};  // a lean forward: 10 ahead, a little lower
	const SeatBend b = SeatBendFor(kPivot, kHead, ahead);
	Check(b.valid && b.degrees > 13.0f && b.degrees < 15.5f, "about 14 degrees forward");
	Check(Near(b.liftUnits, 0.0f), "a head lower than seated lifts nothing");
	const NiPoint3 top = Landed(b);
	Check(Near(top, ahead, 0.3f) && b.gapUnits < 0.3f, "the trunk's top lands on the head wanted");
	Check(Near(Length(top - kPivot), 40.0f), "the trunk keeps its length");
	const NiPoint3 aside = kHead + NiPoint3{-8.0f, 0.0f, 0.0f};
	const SeatBend s = SeatBendFor(kPivot, kHead, aside);
	Check(s.valid && Landed(s).x < kHead.x - 7.0f, "a head aside bends the trunk that way");
	const NiPoint3 back = kHead + NiPoint3{0.0f, -6.0f, 0.0f};
	const SeatBend k = SeatBendFor(kPivot, kHead, back);
	Check(k.valid && Landed(k).y < kHead.y - 5.5f, "a head wanted back (a look down's step back) leans the trunk back");
}

void TestLift() {
	std::printf("A head above the seated head\n");
	const SeatBend up = SeatBendFor(kPivot, kHead, kHead + NiPoint3{0.0f, 0.0f, 8.0f});
	Check(up.valid && Near(up.liftUnits, 8.0f) && Near(up.degrees, 0.0f) && Near(up.gapUnits, 0.0f),
	      "8 higher: the hips up 8, standing in the stirrups, no bend, no gap");
	const SeatBend far = SeatBendFor(kPivot, kHead, kHead + NiPoint3{0.0f, 0.0f, 20.0f});
	Check(far.valid && Near(far.liftUnits, kSeatLiftMaxUnits) && Near(far.gapUnits, 20.0f - kSeatLiftMaxUnits),
	      "20 higher: the lift at its cap, the rest a gap");
}

void TestBelowAndCap() {
	std::printf("A head below, far off, at the pivot, straight against\n");
	const SeatBend below = SeatBendFor(kPivot, kHead, kHead + NiPoint3{0.0f, 0.0f, -10.0f});
	Check(below.valid && Near(below.degrees, 0.0f) && Near(below.liftUnits, 0.0f) && Near(below.gapUnits, 10.0f),
	      "10 straight below: no bend and no drop - the hips stay on the seat, a gap of 10");
	const NiPoint3 farAhead = kPivot + NiPoint3{0.0f, 60.0f, 10.0f};
	const SeatBend capped = SeatBendFor(kPivot, kHead, farAhead);
	Check(capped.valid && Near(capped.degrees, kSeatBendMaxDegrees), "far ahead: the bend at its cap");
	const NiPoint3 top = Landed(capped);
	Check(top.y > kHead.y + 20.0f && Near(Length(top - kPivot), 40.0f), "the trunk leans the way wanted, its length kept");
	Check(capped.gapUnits > 5.0f && Near(capped.gapUnits, Length(farAhead - top)), "the rest a gap");
	const SeatBend atPivot = SeatBendFor(kPivot, kHead, kPivot);
	Check(atPivot.valid && Near(atPivot.degrees, 0.0f) && Near(atPivot.gapUnits, 40.0f), "wanted at the pivot: a gap");
	const SeatBend against = SeatBendFor(kPivot, kHead, kPivot + NiPoint3{0.0f, 0.0f, -30.0f});
	Check(against.valid && Near(against.degrees, kSeatBendMaxDegrees) && Near(Length(Landed(against) - kPivot), 40.0f),
	      "straight against: the capped bend some square way, the trunk's length kept");
}

void TestRefusals() {
	std::printf("Refusals\n");
	const float nan = std::nanf("");
	const SeatBend a = SeatBendFor(kPivot, kHead, NiPoint3{nan, 0.0f, 0.0f});
	Check(!a.valid && Near(a.degrees, 0.0f) && Near(a.liftUnits, 0.0f), "a wanted head that is no number: refused");
	const SeatBend b = SeatBendFor(NiPoint3{0.0f, nan, 0.0f}, kHead, kHead);
	Check(!b.valid, "a pivot that is no number: refused");
	const SeatBend c = SeatBendFor(kPivot, kPivot, kHead);
	Check(!c.valid, "a trunk of no length: refused");
}

}  // namespace

int main() {
	TestHeadWanted();
	TestNoBend();
	TestLeanAhead();
	TestLift();
	TestBelowAndCap();
	TestRefusals();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
