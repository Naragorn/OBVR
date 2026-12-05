// Checks what a swing's way makes of a power attack (vr/PowerSwingDirection.h):
// a thrust only for a way that goes clearly ahead along a nearly straight
// path; the slashes and chops that arc out in front stay what they are and
// need the swing's length (a public tester, 2026-12-04: every swing yelled
// as a power attack).

#include <cmath>
#include <cstdio>

#include "vr/HandInput.h"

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

float Length(const NiPoint3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

void TestThrust() {
	std::printf("A thrust\n");
	const NiPoint3 push{0.05f, 0.65f, -0.05f};
	Check(ClassifyPowerSwing(push, Length(push) * 1.05f) == PowerDirection::Forward, "straight ahead, nearly straight: forward");
	Check(ClassifyPowerSwing(push) == PowerDirection::Forward, "no path known: by the way alone, forward");
	Check(ClassifyPowerSwing(NiPoint3{0.1f, 0.8f, -0.2f}) == PowerDirection::Forward, "ahead with a little down: forward");
	GestureThresholds t;
	SwingDetector d;
	d.swinging = true;
	d.metres = 0.7f;
	Check(SwingIsPower(d, t, ClassifyPowerSwing(push, d.metres)), "a 0.7 m push: a power thrust (from 0.6 m)");
}

void TestArcs() {
	std::printf("Slashes and chops that end ahead\n");
	// What the old rule called a thrust: ahead beat across.
	const NiPoint3 diagonal{0.2f, 0.4f, -0.4f};  // from the shoulder, down and out in front
	Check(ClassifyPowerSwing(diagonal, 0.9f) == PowerDirection::Standing,
	      "a diagonal chop ending ahead and down: a chop (standing), not a thrust");
	const NiPoint3 sweep{0.35f, 0.45f, 0.0f};  // a slash that comes round to the front
	Check(ClassifyPowerSwing(sweep, 0.9f) == PowerDirection::Right, "a slash round to the front, mostly ahead: the slash (right)");
	const NiPoint3 aheadCurved{0.1f, 0.6f, 0.05f};  // ahead, but along a curve twice its length
	Check(ClassifyPowerSwing(aheadCurved, 2.0f * Length(aheadCurved)) == PowerDirection::Right,
	      "ahead but along a curve: no thrust, its larger part across names it");
	const NiPoint3 aheadRising{0.0f, 0.6f, 0.3f};
	Check(ClassifyPowerSwing(aheadRising, 2.0f * Length(aheadRising)) == PowerDirection::Back,
	      "ahead and rising along a curve: a blow up (the engine's backward)");
	GestureThresholds t;
	SwingDetector d;
	d.swinging = true;
	d.metres = 0.9f;
	Check(!SwingIsPower(d, t, ClassifyPowerSwing(diagonal, d.metres)),
	      "the diagonal chop at 0.9 m: no power attack yet (from 1.5 m), so no yell");
	d.metres = 1.6f;
	Check(SwingIsPower(d, t, ClassifyPowerSwing(diagonal, d.metres)), "at 1.6 m: a power chop");
}

void TestUnchanged() {
	std::printf("The other directions as before\n");
	Check(ClassifyPowerSwing(NiPoint3{0.1f, -0.6f, 0.1f}, 0.7f) == PowerDirection::Standing, "pulled back to the body: standing");
	Check(ClassifyPowerSwing(NiPoint3{0.1f, 0.3f, 0.9f}, 1.0f) == PowerDirection::Back, "struck up from below: backward");
	Check(ClassifyPowerSwing(NiPoint3{-0.7f, 0.2f, -0.3f}, 1.0f) == PowerDirection::Left, "across to the left: left");
	Check(ClassifyPowerSwing(NiPoint3{0.7f, -0.2f, 0.1f}, 1.0f) == PowerDirection::Right, "across to the right: right");
	Check(ClassifyPowerSwing(NiPoint3{0.1f, 0.2f, -0.9f}, 1.0f) == PowerDirection::Standing, "an overhead chop: standing");
	Check(ClassifyPowerSwing(NiPoint3{0.0f, 0.0f, 0.0f}, 0.5f) == PowerDirection::Standing, "no way at all: standing");
}

void TestStraightness() {
	std::printf("The way's straightness\n");
	Check(std::fabs(WayStraightness(NiPoint3{0.3f, 0.4f, 0.0f}, 0.5f) - 1.0f) < 1e-5f, "a straight path: 1");
	Check(std::fabs(WayStraightness(NiPoint3{0.3f, 0.4f, 0.0f}, 1.0f) - 0.5f) < 1e-5f, "twice the way: 0.5");
	Check(WayStraightness(NiPoint3{0.3f, 0.4f, 0.0f}, 0.0f) < 0.0f && WayStraightness(NiPoint3{0.3f, 0.4f, 0.0f}, std::nanf("")) < 0.0f,
	      "no path, or not a number: -1");
	Check(ClassifyPowerSwing(NiPoint3{0.05f, 0.65f, -0.05f}, std::nanf("")) == PowerDirection::Forward, "a path not a number: by the way alone");
}

}  // namespace

int main() {
	TestThrust();
	TestArcs();
	TestUnchanged();
	TestStraightness();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
