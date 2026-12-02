// Checks the last page held through frames with none of the F1-F4 pages read
// (vr/TabletPageHold.h; docs/flicker-inventory.md TAB-1), frame by frame at
// 90 Hz, 30 Hz and a jittering frame time: a page turn with a gap of one, two
// or three frames keeps the tablet in the hand on every frame (the old rule:
// none read, not placed - gone from both eyes, the pages on the room's panel
// from the second such frame); a layout whose page never reads (a UI mod's)
// still goes to the menus' panel once the hold is over; nothing is held that
// was never read; a hold over is not taken up again until a page is read.

#include <cstdio>

#include "vr/TabletPageHold.h"

using namespace obvr;
using namespace obvr::vr;

namespace {

int g_failures = 0;
int g_oldFails = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

float DtOf(int clock, unsigned& seed) {
	if (clock == 0) {
		return 1.0f / 90.0f;
	}
	if (clock == 1) {
		return 1.0f / 30.0f;
	}
	seed = seed * 1103515245u + 12345u;
	return 1.0f / 120.0f + static_cast<float>((seed >> 8) & 0xFFFFu) / 65535.0f * (1.0f / 30.0f - 1.0f / 120.0f);
}

const char* kClocks[3] = {"90 Hz", "30 Hz", "jittering"};

// A page read for 10 frames, none for `gap`, read again for 10: whether the
// tablet was placed on every frame - by the hold (today) and by the read
// alone (the old rule).
void TestTurn(int clock) {
	std::printf("A page turned with a gap (%s):\n", kClocks[clock]);
	for (int gap = 1; gap <= 3; ++gap) {
		unsigned seed = 7u;
		PageHoldState s;
		bool placedAll = true;
		bool oldAll = true;
		for (int n = 0; n < 20 + gap; ++n) {
			const bool read = n < 10 || n >= 10 + gap;
			const PageHoldStep step = StepPageHold(s, read, DtOf(clock, seed));
			placedAll = placedAll && step != PageHoldStep::Missing;
			oldAll = oldAll && read;
		}
		g_oldFails += oldAll ? 0 : 1;
		Check(placedAll, gap == 1 ? "  one frame without a page: the tablet in the hand throughout"
		                          : (gap == 2 ? "  two frames without a page: in the hand throughout"
		                                      : "  three frames without a page: in the hand throughout"));
	}
}

void TestNeverRead(int clock) {
	std::printf("A page that never reads, or stops reading (%s):\n", kClocks[clock]);
	unsigned seed = 11u;
	PageHoldState s;
	bool none = true;
	for (int n = 0; n < 10; ++n) {
		none = none && StepPageHold(s, false, DtOf(clock, seed)) == PageHoldStep::Missing;
	}
	Check(none, "  none ever read (a UI mod's layout): nothing held, the menus' panel as before");
	StepPageHold(s, true, DtOf(clock, seed));
	float seconds = 0.0f;
	int held = 0;
	PageHoldStep step = PageHoldStep::Held;
	while (step == PageHoldStep::Held && held < 100) {
		const float dt = DtOf(clock, seed);
		step = StepPageHold(s, false, dt);
		if (step == PageHoldStep::Held) {
			seconds += dt;
			++held;
		}
	}
	Check(held > 0 && seconds <= kPageHoldSeconds && step == PageHoldStep::Missing,
	      "  read once, then none: held for at most the hold's time, then let go");
	Check(StepPageHold(s, false, DtOf(clock, seed)) == PageHoldStep::Missing,
	      "  the hold over: not taken up again by the next frame without a page");
	Check(StepPageHold(s, true, DtOf(clock, seed)) == PageHoldStep::Read &&
	          StepPageHold(s, false, DtOf(clock, seed)) == PageHoldStep::Held,
	      "  a page read again: the next gap held again");
}

void TestNoClock() {
	std::printf("Frames with no time read (0):\n");
	PageHoldState s;
	StepPageHold(s, true, 0.0f);
	int held = 0;
	while (StepPageHold(s, false, 0.0f) == PageHoldStep::Held && held < 1000) {
		++held;
	}
	Check(held == static_cast<int>(kPageHoldFramesMost), "  held no more frames than the most, whatever the clock says");
}

}  // namespace

int main() {
	for (int clock = 0; clock < 3; ++clock) {
		TestTurn(clock);
		TestNeverRead(clock);
	}
	TestNoClock();
	std::printf("The old rule (placed only on a frame a page reads): %d of 9 page turns left the hand\n", g_oldFails);
	Check(g_oldFails == 9, "the old rule is red on every gap");
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
