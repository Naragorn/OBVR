// Checks the watch on the ridden horse's step at the dismount (game/DismountDeltaLogic.h): which actor is watched
// and when, the moment after the dismount running out, and which step is dropped.

#include <cmath>
#include <cstdio>

#include "game/DismountDeltaLogic.h"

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

}  // namespace

int main() {
	std::printf("Who is watched, and when\n");
	DismountGuardState s;
	Check(!DismountGuardOn(s, 0x1000, true), "no horse ridden yet: nobody is watched");
	StepDismountGuard(s, 0x1000, false, 0.011f);
	Check(!DismountGuardOn(s, 0x1000, false), "riding, no dismount: the horse's steps are its own");
	Check(DismountGuardOn(s, 0x1000, true), "the dismount byte on at the call, before the frame's step: watched");
	Check(!DismountGuardOn(s, 0x2000, true), "another actor: not watched");
	Check(!DismountGuardOn(s, 0, true), "no actor: not watched");
	StepDismountGuard(s, 0x1000, true, 0.011f);
	Check(DismountGuardOn(s, 0x1000, true), "dismounting: watched");
	StepDismountGuard(s, 0, false, 0.011f);
	Check(DismountGuardOn(s, 0x1000, false), "off the horse, the byte gone: still watched for a moment");
	for (int i = 0; i < 80; ++i) {
		StepDismountGuard(s, 0, false, 0.011f);
	}
	Check(DismountGuardOn(s, 0x1000, false), "0.9 s after: still watched");
	for (int i = 0; i < 20; ++i) {
		StepDismountGuard(s, 0, false, 0.011f);
	}
	Check(!DismountGuardOn(s, 0x1000, false), "over a second after: no longer");
	StepDismountGuard(s, 0, false, -1.0f);
	StepDismountGuard(s, 0, true, 0.011f);
	StepDismountGuard(s, 0, false, std::nanf(""));
	Check(DismountGuardOn(s, 0x1000, false), "a frame time that is no number takes nothing off the moment");
	StepDismountGuard(s, 0x3000, false, 0.011f);
	Check(DismountGuardOn(s, 0x3000, true) && !DismountGuardOn(s, 0x1000, true), "another horse ridden: that one");

	std::printf("Which step is dropped\n");
	Check(!DismountDeltaDropped(0.0f, 0.0f, 0.0f), "a standing horse's none: kept");
	Check(!DismountDeltaDropped(0.0f, 6.6f, 0.2f), "a gallop's frame: kept");
	Check(!DismountDeltaDropped(0.0f, 30.0f, 0.0f), "30 units: kept");
	Check(DismountDeltaDropped(0.0f, 30.5f, 0.0f), "over 30: dropped");
	Check(DismountDeltaDropped(0.0f, 8707.1f, 0.0f), "the ride's pile: dropped");
	Check(DismountDeltaDropped(-25.0f, -25.0f, 0.0f), "35 units askew: dropped");
	Check(DismountDeltaDropped(std::nanf(""), 0.0f, 0.0f), "no number: dropped");
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
