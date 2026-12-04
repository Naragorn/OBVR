// Checks how the hand's roll on the forearm is carried from frame to frame
// (game/ArmMemory.h ContinueForeRoll): a slow roll followed past a half turn,
// a jump of over 100 degrees in one frame taken as a break and started again
// from the raw roll, and the arm caught at the memory's hold set free (the
// left wrist that stayed twisted until a load, 2026-12-04).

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

void TestFollow() {
	std::printf("A slow roll is followed\n");
	Check(Near(ContinueForeRoll(false, 2.0f, 0.5f), 0.5f), "no memory: the raw roll");
	float roll = 0.0f;
	for (int degrees = 10; degrees <= 250; degrees += 10) {
		roll = HoldForeRollMemory(ContinueForeRoll(true, roll, math::WrapAngle(degrees * kDeg)));
	}
	Check(Near(roll, 250.0f * kDeg, 1e-3f), "rolled to 250 degrees in steps of 10: followed past the half turn");
	for (int degrees = 240; degrees >= -60; degrees -= 20) {
		roll = HoldForeRollMemory(ContinueForeRoll(true, roll, math::WrapAngle(degrees * kDeg)));
	}
	Check(Near(roll, -60.0f * kDeg, 1e-3f), "and back to -60 in steps of 20: followed back");
	Check(Near(ContinueForeRoll(true, 1.0f, 1.0f + 99.0f * kDeg), 1.0f + 99.0f * kDeg, 1e-4f), "99 degrees in one frame: still a roll");
}

void TestBreak() {
	std::printf("A jump in one frame is a break\n");
	const float memory = 20.0f * kDeg;
	const float raw = math::WrapAngle(memory + 170.0f * kDeg);
	Check(Near(ContinueForeRoll(true, memory, raw), raw), "170 degrees in one frame: started again from the raw roll");
	Check(Near(ContinueForeRoll(true, memory, math::WrapAngle(memory - 150.0f * kDeg)), math::WrapAngle(memory - 150.0f * kDeg)),
	      "the other way: the same");
}

void TestCaught() {
	std::printf("An arm caught at the hold comes free\n");
	// The harness's left arm of 2026-12-04 (obng-popin-probe, the 180 degree head turn): rolled -74.6 degrees at rest,
	// then held at -369.7 (the memory at its hold, -298.6).
	const float caught = -kForeRollMemoryMostRadians;
	const float rest = -74.6f * kDeg;
	float old = caught;
	for (int i = 0; i < 10; ++i) {
		old = OldStep(old, rest);
	}
	Check(std::fabs(old) > 250.0f * kDeg, "the old rule: the hand back at rest, the roll stays caught a turn off");
	float roll = caught;
	for (int i = 0; i < 10; ++i) {
		roll = HoldForeRollMemory(ContinueForeRoll(true, roll, rest));
	}
	Check(Near(roll, rest, 1e-4f), "now: back at rest, the roll is the rest's");
	// Every raw roll in the old trap's window frees it.
	bool free = true;
	for (int degrees = -118; degrees <= 61; ++degrees) {
		const float raw = degrees * kDeg;
		free = free && Near(HoldForeRollMemory(ContinueForeRoll(true, caught, raw)), raw, 1e-4f);
	}
	Check(free, "any raw roll from -118 to +61 degrees (the old trap's window): free in one frame");
	Check(!(ContinueForeRoll(true, 1.0f, std::nanf("")) == ContinueForeRoll(true, 1.0f, std::nanf(""))) ||
	          Near(ContinueForeRoll(true, 1.0f, std::nanf("")), 1.0f),
	      "a raw roll that is not a number: no crash");
}

}  // namespace

int main() {
	TestFollow();
	TestBreak();
	TestCaught();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
