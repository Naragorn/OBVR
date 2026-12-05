// Checks how the hand's roll on the forearm is carried from frame to frame
// (game/ArmMemory.h ContinueForeRoll): a slow roll followed past a half turn,
// a jump of over 45 degrees in one frame taken as a break and started again
// from the raw roll, a roll swept more than a half turn from where the arm
// began taken a turn nearer to it, and the arm caught at the memory's hold set free
// (the left wrist that stayed twisted until a load, 2026-12-04).

#include <cmath>
#include <cstdio>

#include "core/MathFns.h"
#include "game/ArmMemory.h"
#include "game/BodyIkLogic.h"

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

bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) < eps; }

constexpr float kDeg = math::kDegreesToRadians;

// The rule before 2026-12-04: the short way from last frame, then the hold.
float OldStep(float memory, float raw) { return HoldForeRollMemory(UnwrapAngle(memory, raw)); }
// Now, with the memory's hold after it as SolveArm does.
float NewStep(float memory, float raw, float anchor) { return HoldForeRollMemory(ContinueForeRoll(true, memory, raw, anchor)); }

void TestFollow() {
	std::printf("A slow roll is followed\n");
	Check(Near(ContinueForeRoll(false, 2.0f, 0.5f, 0.0f), 0.5f), "no memory: the raw roll");
	float roll = 0.0f;
	for (int degrees = 10; degrees <= 170; degrees += 10) {
		roll = NewStep(roll, math::WrapAngle(degrees * kDeg), 0.0f);
	}
	Check(Near(roll, 170.0f * kDeg, 1e-3f), "rolled to 170 degrees from its start in steps of 10: followed");
	for (int degrees = 160; degrees >= -60; degrees -= 20) {
		roll = NewStep(roll, math::WrapAngle(degrees * kDeg), 0.0f);
	}
	Check(Near(roll, -60.0f * kDeg, 1e-3f), "and back to -60 in steps of 20: followed back");
	Check(Near(ContinueForeRoll(true, 1.0f, 1.0f + 44.0f * kDeg, 1.0f), 1.0f + 44.0f * kDeg), "44 degrees in one frame: still a roll");
	// The left arm held at -110: rolled out to -280 (170 from it), past the raw half turn, is followed.
	roll = -110.0f * kDeg;
	for (int degrees = -120; degrees >= -280; degrees -= 10) {
		roll = NewStep(roll, math::WrapAngle(degrees * kDeg), -110.0f * kDeg);
	}
	Check(Near(roll, -280.0f * kDeg, 1e-3f), "the left from its -110 out to -280: followed past the raw half turn, no flip");
}

void TestBreak() {
	std::printf("A jump in one frame is a break\n");
	const float memory = 20.0f * kDeg;
	const float raw = math::WrapAngle(memory + 170.0f * kDeg);
	Check(Near(ContinueForeRoll(true, memory, raw, 0.0f), raw), "170 degrees in one frame: started again from the raw roll");
	Check(Near(ContinueForeRoll(true, memory, math::WrapAngle(memory - 150.0f * kDeg), 0.0f), math::WrapAngle(memory - 150.0f * kDeg)),
	      "the other way: the same");
	Check(Near(ContinueForeRoll(true, 4.0f, math::WrapAngle(4.0f + 50.0f * kDeg), 4.0f), math::WrapAngle(4.0f + 50.0f * kDeg)),
	      "50 degrees in one frame past the half turn: a break, the raw roll");
}

void TestReach() {
	std::printf("A roll swept a turn from where the arm began is folded back\n");
	// The harness's left arm of 2026-12-04 22:02 with the break alone: from its -74.6 swept in steps under 45
	// degrees to +243.4 (a turn from -116.6) during the head's turn.
	const float anchor = -74.6f * kDeg;
	float roll = anchor;
	bool followedWhileNear = true;
	for (float degrees = -74.6f; degrees <= 243.4f; degrees += 20.0f) {
		roll = NewStep(roll, math::WrapAngle(degrees * kDeg), anchor);
		if (degrees - -74.6f <= 175.0f) {
			followedWhileNear = followedWhileNear && Near(roll, degrees * kDeg, 1e-3f);
		}
	}
	Check(followedWhileNear, "followed while within a half turn of where it began");
	Check(std::fabs(roll - anchor) <= 180.0f * kDeg + 1e-3f, "past it: kept within a half turn of where it began");
	Check(Near(ContinueForeRoll(true, 240.0f * kDeg, math::WrapAngle(243.4f * kDeg), anchor), -116.6f * kDeg, 1e-3f),
	      "the harness's +243.4 itself: folded to -116.6");
	// The right arm the same way, from its 33.3 to 326.8 (before the fix it stayed there).
	Check(Near(ContinueForeRoll(true, 326.0f * kDeg, math::WrapAngle(326.8f * kDeg), 33.3f * kDeg), -33.2f * kDeg, 1e-3f),
	      "the right's 326.8 from its 33.3: folded to -33.2");
}

void TestCaught() {
	std::printf("An arm caught at the hold comes free\n");
	// Before the fix: after the head's turn the left held -369.7 (the memory at its hold, -298.6) with the hand at -74.6.
	const float caught = -kForeRollMemoryMostRadians;
	const float rest = -74.6f * kDeg;
	float old = caught;
	for (int i = 0; i < 10; ++i) {
		old = OldStep(old, rest);
	}
	Check(std::fabs(old) > 250.0f * kDeg, "the old rule: the hand back at rest, the roll stays caught a turn off");
	float roll = caught;
	for (int i = 0; i < 10; ++i) {
		roll = NewStep(roll, rest, rest);
	}
	Check(Near(roll, rest), "now: back at rest, the roll is the rest's");
	bool free = true;
	for (int degrees = -118; degrees <= 61; ++degrees) {
		const float raw = degrees * kDeg;
		free = free && Near(NewStep(caught, raw, rest), raw);
	}
	Check(free, "any raw roll from -118 to +61 degrees (the old trap's window): free in one frame");
	Check(Near(ContinueForeRoll(true, 1.0f, std::nanf(""), 0.0f), 1.0f), "a raw roll that is not a number: the memory kept");
}

}  // namespace

int main() {
	TestFollow();
	TestBreak();
	TestReach();
	TestCaught();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
