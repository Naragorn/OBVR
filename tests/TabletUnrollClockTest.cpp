// Checks the B's unrolling clock through frames the tablet is not in the hand
// (vr::StepUnrollClock, vr/TabletOverlayGate.h; docs/flicker-inventory.md
// TAB-2), frame by frame at 90 Hz, 30 Hz and a jittering frame time: a gap of
// a frame or a few with the menus still up brings the tablet back as open as
// it was - fully open, or on with its unroll - not unrolled again from
// nothing (the old rule reset the clock on every such frame); a longer gap,
// where the menus were seen elsewhere, and a close with a quick open after it
// unroll from nothing, as an open does.

#include <cstdio>

#include "vr/TabletOverlayGate.h"
#include "vr/TabletScroll.h"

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

// The clock as it was (db418f6): reset on every frame not in the hand.
float OldClock(float seconds, bool inHand, float dt) { return inHand ? seconds + dt : 0.0f; }

// `upFor` seconds in the hand, `gapFrames` frames not (menus still up, or
// gone with `menusLeft`), then one frame back: the share shown then, by the
// clock today and by the old one.
struct Back {
	float before = 0.0f;  // the share on the last frame before the gap
	float now = 0.0f;
	float old = 0.0f;
};

Back Gap(int clock, float upFor, int gapFrames, bool menusLeft) {
	unsigned seed = 3u;
	UnrollClockState c;
	float old = 0.0f;
	float up = 0.0f;
	Back b;
	while (up < upFor) {
		const float dt = DtOf(clock, seed);
		up += dt;
		b.before = TabletUnrollShare(StepUnrollClock(c, true, false, dt));
		old = OldClock(old, true, dt);
	}
	for (int i = 0; i < gapFrames; ++i) {
		const float dt = DtOf(clock, seed);
		StepUnrollClock(c, false, menusLeft, dt);
		old = OldClock(old, false, dt);
	}
	const float dt = DtOf(clock, seed);
	b.now = TabletUnrollShare(StepUnrollClock(c, true, false, dt));
	b.old = TabletUnrollShare(OldClock(old, true, dt));
	return b;
}

void TestGaps(int clock) {
	std::printf("Gaps (%s):\n", kClocks[clock]);
	for (int frames = 1; frames <= 3; ++frames) {
		const Back open = Gap(clock, 1.0f, frames, false);
		Check(open.now == 1.0f, frames == 1 ? "  open, a frame not placed: back fully open"
		                                    : "  open, a few frames not placed (within 0.2 s): back fully open");
		Check(open.old < 0.2f, "  (the old clock: unrolled again from nothing - red)");
	}
	const Back half = Gap(clock, 0.5f * kTabletUnrollSeconds, 2, false);
	Check(half.now >= half.before && half.now <= half.before + 0.1f,
	      "  half unrolled, two frames not placed: back where it was, unrolling on");
	Check(half.old < half.before - 0.2f, "  (the old clock: from nothing again - red)");
	const int longFrames = clock == 1 ? 10 : 30;  // 0.33 s at 30 Hz, 0.33 s at 90 Hz, 0.25-1.0 s jittering
	const Back away = Gap(clock, 1.0f, longFrames, false);
	Check(away.now < 0.2f, "  a longer gap (the menus seen elsewhere): back, it unrolls from nothing, as an open");
	const Back reopened = Gap(clock, 1.0f, 2, true);
	Check(reopened.now < 0.2f, "  closed and opened again two frames later: unrolls from nothing");
}

void TestPlain() {
	std::printf("Up without a gap:\n");
	UnrollClockState c;
	float share = 0.0f;
	int frames = 0;
	while (share < 1.0f && frames < 100) {
		share = TabletUnrollShare(StepUnrollClock(c, true, false, 1.0f / 90.0f));
		++frames;
	}
	Check(frames >= 31 && frames <= 32, "  unrolled over the unroll's 0.35 s, 32 frames at 90 Hz");
	StepUnrollClock(c, false, true, 1.0f / 90.0f);
	Check(c.seconds == 0.0f, "  the menus gone: from nothing next time");
	Check(StepUnrollClock(c, true, false, 0.5f) == 0.25f, "  a hitch of half a second counts a quarter second");
}

}  // namespace

int main() {
	for (int clock = 0; clock < 3; ++clock) {
		TestGaps(clock);
	}
	TestPlain();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
