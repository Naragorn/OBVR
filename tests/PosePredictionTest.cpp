// Checks how far ahead the poses are predicted when the frame's wait comes
// late (vr/PosePrediction.h): to the photons of the frame being updated, as
// SteamVR predicts its own - at full rate and at its half rate, with a
// running start of 3 ms and with the Pimax Dream Air's whole period.
//
// The frame-by-frame flows run the frames against a model of the compositor
// read from Nadi's capture of 2026-12-03 (Anvil's harbour, the Dream Air at
// 90 Hz, OBVR-performance-2026-12-03_14-37-55-2, docs/late-pose-wait.md):
// a frame's vsync is its wait's end plus the running start, its first view
// (1 + the frames throttled) periods later, then once a period for every
// frame throttled; a wait called after a beat but before that beat's vsync
// still ends on the beat (46 of 55 such calls). The hand moves at 1 m/s, so a
// millisecond off is a millimetre off.

#include <cmath>
#include <cstdio>

#include "vr/PosePrediction.h"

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

bool Near(double a, double b, double tolerance = 1e-6) {
	const double d = a - b;
	return d < tolerance && d > -tolerance;
}

// Nadi's Dream Air at 90 Hz (OBVR.log and the capture of 2026-12-03): the
// poses handed out 10.98 ms before the vsync, the photons 7 ms after it;
// 0x0C at full rate (asynchronous reprojection, motion smoothing), 0x11C at
// half rate (and the throttle 1, one frame predicted further).
constexpr double kPeriod90 = 1.0 / 90.0;
constexpr float kPimaxReadyMs = -10.98f;
constexpr double kPimaxPhotons = 0.007;
constexpr UInt32 kFullRateFlags = 0x0C;
constexpr UInt32 kHalfRateFlags = 0x11C;

FramePacing Pimax90(UInt32 flags) { return PacingFromFrameTiming(kPeriod90, kPimaxReadyMs, flags, kPimaxPhotons); }

void TestPacingFromFrameTiming() {
	std::printf("The compositor's frame timing read for the prediction\n");
	const FramePacing full = Pimax90(kFullRateFlags);
	Check(Near(full.period, kPeriod90), "the period as given");
	Check(Near(full.runningStart, 0.01098), "the Pimax's running start of a whole period taken as it is");
	Check(full.throttledFrames == 0 && full.additionalFrames == 0, "full rate: nothing throttled, nothing predicted further");
	Check(Near(full.vsyncToPhotons, kPimaxPhotons), "the photons as given");
	const FramePacing half = Pimax90(kHalfRateFlags);
	Check(half.throttledFrames == 1, "0x11C: the game throttled by one frame (VR_COMPOSITOR_NUMBER_OF_THROTTLED_FRAMES)");
	Check(half.additionalFrames == 1, "0x11C: one frame predicted further (VR_COMPOSITOR_ADDITIONAL_PREDICTED_FRAMES)");
	const FramePacing beyond = PacingFromFrameTiming(1.0 / 75.0, -3.1f, 0x04, -1.0);
	Check(Near(beyond.runningStart, 0.0031), "the Beyond's running start of 3.1 ms");
	Check(Near(beyond.vsyncToPhotons, 0.0), "photons not said: none");
	Check(PacingFromFrameTiming(kPeriod90, 0.5f, 0, 0.0).runningStart == 0.0, "poses after the vsync: no running start");
	Check(PacingFromFrameTiming(kPeriod90, -14.0f, 0, 0.0).runningStart == 0.0,
	      "poses more than a period before the vsync: not believed");
	Check(PacingFromFrameTiming(kPeriod90, std::nanf(""), 0, 0.0).runningStart == 0.0, "not a number: none");
	const FramePacing most = PacingFromFrameTiming(kPeriod90, -3.0f, 0xFF0, 0.0);
	Check(most.throttledFrames == kPacingFramesMost && most.additionalFrames == kPacingFramesMost,
	      "fifteen frames held to the guard's four");
	Check(PacingFromFrameTiming(0.0, -3.0f, kHalfRateFlags, 0.0).period == 0.0, "no period: none");
}

void TestPimaxFullRate() {
	std::printf("The Dream Air at 90 Hz, full rate (the capture's 520 frames: 11.0 ms short at the median)\n");
	const FramePacing pacing = Pimax90(kFullRateFlags);
	// The camera hook 8.6 ms after the last wait's end (the capture's median).
	const double last = 10.0;
	const double now = last + 0.0086;
	const double ahead = SecondsToPhotons(now, last, pacing);
	// The wait ends on the next beat; its vsync 10.98 ms on; the first view a
	// period after that; the photons 7 ms later - SteamVR's own 29.1 ms from
	// the wait's end (the hands' lead of 25.7 to 27.5 ms in the log, read a
	// little after the wait).
	const double waitEnd = last + kPeriod90;
	Check(Near(now + ahead, waitEnd + 0.01098 + kPeriod90 + kPimaxPhotons), "to the first view's photons");
	Check(Near(now + ahead - waitEnd, 0.02909, 1e-5), "29.1 ms past the wait's end, not 18.1");
}

void TestPimaxHalfRate() {
	std::printf("The Dream Air at 90 Hz, half rate (the capture's 384 frames: 22.1 ms short, 33.2 at p90)\n");
	const FramePacing pacing = Pimax90(kHalfRateFlags);
	const double last = 10.0;
	// The waits end every second beat; the frame is first seen two periods
	// after its vsync and again a period later; SteamVR predicts to the first.
	const double waitEnd = last + 2.0 * kPeriod90;
	const double firstView = waitEnd + 0.01098 + 2.0 * kPeriod90 + kPimaxPhotons;
	const double early = last + 0.0088;  // the capture's tenth percentile
	const double late = last + 0.0140;   // its ninetieth
	Check(Near(early + SecondsToPhotons(early, last, pacing), firstView), "a hook before the next beat: the beat after it");
	Check(Near(late + SecondsToPhotons(late, last, pacing), firstView), "a hook after it: the same beat, the same moment");
}

void TestVsyncRule() {
	std::printf("A hook after a beat but before that beat's vsync keeps the beat\n");
	const double last = 10.0;
	const FramePacing pimax = Pimax90(kFullRateFlags);
	// 12.3 ms after the last wait's end: past the beat at 11.1, before its
	// vsync at 22.1 - the capture's frames called then got that beat.
	const double now = last + 0.0123;
	const double ahead = SecondsToPhotons(now, last, pimax);
	Check(Near(now + ahead, last + kPeriod90 + 0.01098 + kPeriod90 + kPimaxPhotons), "the Pimax: the beat at 11.1 ms");
	const double period75 = 1.0 / 75.0;
	const FramePacing beyond = PacingFromFrameTiming(period75, -3.0f, 0x04, 0.011);
	const double inside = last + 0.0145;  // the beat at 13.33, its vsync at 16.33
	Check(Near(inside + SecondsToPhotons(inside, last, beyond), last + period75 + 0.003 + period75 + 0.011),
	      "the Beyond: 1.2 ms past the beat, still its frame");
	const double past = last + 0.0170;  // past that vsync
	Check(Near(past + SecondsToPhotons(past, last, beyond), last + 2.0 * period75 + 0.003 + period75 + 0.011),
	      "past the vsync: the next beat");
}

void TestStallAndUnknowns() {
	std::printf("A stall, and what cannot be said\n");
	const FramePacing pacing = PacingFromFrameTiming(kPeriod90, -3.0f, 0x04, 0.011);
	// A load: seconds since the last wait. Predicted as if the next beat is now.
	const double load = SecondsToPhotons(12.0, 10.0, pacing);
	Check(Near(load, 0.003 + kPeriod90 + 0.011), "a long stall: from now, not eight periods on");
	Check(SecondsToPhotons(10.0, 0.0, pacing) < 0.0, "no wait yet: wait at once");
	FramePacing noPeriod = pacing;
	noPeriod.period = 0.0;
	Check(SecondsToPhotons(10.0, 9.99, noPeriod) < 0.0, "no period: wait at once");
	Check(SecondsToPhotons(9.0, 9.99, pacing) < 0.0, "a clock that ran backwards: wait at once");
	const FramePacing bare = PacingFromFrameTiming(1.0 / 75.0, 1.0f, 0, -1.0);
	const double s = SecondsToPhotons(10.001, 10.0, bare);
	Check(Near(s, (10.0 + 1.0 / 75.0 - 10.001) + 1.0 / 75.0), "no running start or photons read: the beats alone");
}

// ------------------------------------------------------------ frame by frame

// The compositor as the capture of 2026-12-03 showed it.
struct Compositor {
	double period = kPeriod90;
	double runningStart = 0.01098;
	double photons = kPimaxPhotons;
	UInt32 throttled = 0;
};

// The beat a wait called at `call` ends on: the first after `last` whose vsync
// is still ahead of the call.
double WaitEndsAt(const Compositor& c, double last, double call) {
	const double step = c.period * (1.0 + c.throttled);
	double end = last + step;
	while (end + c.runningStart <= call) {
		end += step;
	}
	return end;
}

UInt32 FlagsOf(const Compositor& c) { return 0x0Cu | (c.throttled << 8) | (c.throttled << 4); }

struct Offsets {
	double worstFirstMm = 0.0;  // the frame's first view
	double worstLastMm = 0.0;   // its last (a period later at half rate)
	double worstJumpMm = 0.0;   // the first view's offset, frame to frame
	UInt32 framesOff = 0;       // frames whose first view is off by more than 0.01 mm
	UInt32 frames = 0;
};

// Frames run with the hook `hooks[i % n]` seconds after the last wait's
// return and the late wait 1 ms after the hook - returning on its beat, or at
// once when called after it. OBVR sees the return and takes the beat from it
// (BeatOfWaitEnd); the pacing the prediction reads is the finished frame's,
// one behind. Between `throttleFrom` and `throttleTo` the compositor
// throttles (when they differ). The hand at 1 m/s: the offset between where
// the frame drew it and where it is at each view, in mm.
Offsets RunFrames(const Compositor& c, const double* hooks, UInt32 n, UInt32 frames, UInt32 throttleFrom = 0,
                  UInt32 throttleTo = 0) {
	Offsets o;
	// The run starts after a wait that blocked and ended on its beat.
	double beat = 100.0;      // the beat the last wait ended on
	double returned = 100.0;  // when it returned
	double seenBeat = 100.0;  // the beat OBVR took it for
	double gridAnchor = 100.0;
	UInt32 finishedFlags = FlagsOf(c);
	double previous = 0.0;
	for (UInt32 i = 0; i < frames; ++i) {
		Compositor now = c;
		if (throttleTo > throttleFrom) {
			now.throttled = (i >= throttleFrom && i < throttleTo) ? 1u : 0u;
		}
		const double hook = returned + hooks[i % n];
		const FramePacing pacing = PacingFromFrameTiming(c.period, static_cast<float>(-c.runningStart * 1000.0),
		                                                 finishedFlags, c.photons);
		const double drawnFor = hook + SecondsToPhotons(hook, seenBeat, pacing);
		const double call = hook + 0.001;
		const double end = WaitEndsAt(now, beat, call);
		const double first = end + now.runningStart + (1.0 + now.throttled) * now.period + now.photons;
		const double lastView = first + now.throttled * now.period;
		const double firstMm = (first - drawnFor) * 1000.0;
		const double lastMm = (lastView - drawnFor) * 1000.0;
		if (i >= 2) {  // the first frames have no finished frame of their own rate yet
			o.worstFirstMm = std::fabs(firstMm) > o.worstFirstMm ? std::fabs(firstMm) : o.worstFirstMm;
			o.worstLastMm = std::fabs(lastMm) > o.worstLastMm ? std::fabs(lastMm) : o.worstLastMm;
			const double jump = std::fabs(firstMm - previous);
			o.worstJumpMm = jump > o.worstJumpMm ? jump : o.worstJumpMm;
			o.framesOff += std::fabs(firstMm) > 0.01 ? 1u : 0u;
			++o.frames;
		}
		previous = firstMm;
		finishedFlags = FlagsOf(now);
		beat = end;
		returned = end > call ? end : call;
		seenBeat = BeatOfWaitEnd(gridAnchor, returned, returned - call, c.period);
	}
	return o;
}

void TestBeatOfWaitEnd() {
	std::printf("The beat a wait ended on\n");
	double anchor = 0.0;
	Check(Near(BeatOfWaitEnd(anchor, 9.9937, 0.0001, kPeriod90), 9.9937) && anchor == 0.0,
	      "before a wait has blocked: a return at once taken as it is, no grid laid on it");
	Check(Near(BeatOfWaitEnd(anchor, 10.0, 0.004, kPeriod90), 10.0) && Near(anchor, 10.0),
	      "a wait that blocked ended on its beat, and lays the grid");
	Check(Near(BeatOfWaitEnd(anchor, 10.0 + kPeriod90, 0.004, kPeriod90), 10.0 + kPeriod90) &&
	          Near(anchor, 10.0 + kPeriod90),
	      "the next blocking one lays it anew");
	// Called 1.4 ms after the beat two periods on: back at once, late by that.
	const double lateReturn = 10.0 + 3.0 * kPeriod90 + 0.0014;
	Check(Near(BeatOfWaitEnd(anchor, lateReturn, 0.0001, kPeriod90), 10.0 + 3.0 * kPeriod90),
	      "a wait back at once: the grid's beat before its return, not the return");
	Check(Near(anchor, 10.0 + kPeriod90), "and the grid left as it was");
	const double justBefore = 10.0 + 5.0 * kPeriod90 - 0.0003;  // the display a little faster than its rate
	Check(Near(BeatOfWaitEnd(anchor, justBefore, 0.0002, kPeriod90), 10.0 + 5.0 * kPeriod90),
	      "a return 0.3 ms before a grid beat: that beat");
	Check(Near(BeatOfWaitEnd(anchor, 10.005, 0.0001, kPeriod90), 10.005), "a return before the grid: taken as it is");
	Check(Near(BeatOfWaitEnd(anchor, 12.0, 0.0001, 0.0), 12.0), "no period: taken as it is");
	const double longAfter = anchor + 90000.0 * kPeriod90 + 0.0004;
	Check(Near(BeatOfWaitEnd(anchor, longAfter, 0.0001, kPeriod90), longAfter),
	      "a grid laid 90000 beats ago is not trusted: taken as it is");
}

void TestFramesFullRate90() {
	std::printf("120 frames at 90 Hz, full rate, the hook 5 to 10.5 ms after the wait (some waits called late)\n");
	const double hooks[] = {0.0050, 0.0086, 0.0102, 0.0071, 0.0105, 0.0062};
	const Offsets o = RunFrames(Compositor{}, hooks, 6, 120);
	std::printf("    worst offset at the view %.2f mm, frame to frame %.2f mm\n", o.worstFirstMm, o.worstJumpMm);
	Check(o.worstFirstMm < 0.01, "every frame drawn where the hand is when it is lit");
	Check(o.worstJumpMm < 0.01, "no jump from frame to frame");
}

void TestFramesHalfRate90() {
	std::printf("120 frames at 90 Hz, half rate (dt 1/45), the hook 6.7 to 17.4 ms after the wait\n");
	Compositor c;
	c.throttled = 1;
	const double hooks[] = {0.0088, 0.0120, 0.0140, 0.0067, 0.0174, 0.0105, 0.0113};
	const Offsets o = RunFrames(c, hooks, 7, 120);
	std::printf("    worst offset: first view %.2f mm, second view %.2f mm, frame to frame %.2f mm\n", o.worstFirstMm,
	            o.worstLastMm, o.worstJumpMm);
	Check(o.worstFirstMm < 0.01, "the first view: where the hand is");
	Check(Near(o.worstLastMm, kPeriod90 * 1000.0, 0.01), "the second view: a period behind, as any game at half rate");
	Check(o.worstJumpMm < 0.01, "no jump from frame to frame, wherever the hook falls");
}

void TestFramesHalfRate72() {
	std::printf("120 frames of the Dream Air at 72 Hz, half rate (dt 1/36), the hook jittering\n");
	Compositor c;
	c.period = 1.0 / 72.0;
	c.runningStart = 0.0138;  // the stand-in's whole period, as the Pimax's
	c.throttled = 1;
	const double hooks[] = {0.0120, 0.0150, 0.0090, 0.0170, 0.0135};
	const Offsets o = RunFrames(c, hooks, 5, 120);
	std::printf("    worst offset: first view %.2f mm, second view %.2f mm, frame to frame %.2f mm\n", o.worstFirstMm,
	            o.worstLastMm, o.worstJumpMm);
	Check(o.worstFirstMm < 0.01, "the first view: where the hand is");
	Check(Near(o.worstLastMm, 1000.0 / 72.0, 0.01), "the second view: a period behind");
	Check(o.worstJumpMm < 0.01, "no jump from frame to frame");
}

void TestFramesBeyond() {
	std::printf("120 frames of the Beyond at 75 Hz, full rate, a running start of 3 ms\n");
	Compositor c;
	c.period = 1.0 / 75.0;
	c.runningStart = 0.003;
	c.photons = 0.011;
	const double hooks[] = {0.0040, 0.0081, 0.0110, 0.0062};
	const Offsets o = RunFrames(c, hooks, 4, 120);
	Check(o.worstFirstMm < 0.01, "every frame drawn where the hand is when it is lit");
}

void TestFramesIntoHalfRate() {
	std::printf("90 Hz into half rate at frame 40 and out at frame 80\n");
	const double hooks[] = {0.0086, 0.0102, 0.0120};
	const Offsets o = RunFrames(Compositor{}, hooks, 3, 120, 40, 80);
	std::printf("    %u of %u frames off at the first view, the worst by %.2f mm\n", o.framesOff, o.frames,
	            o.worstFirstMm);
	// The pacing is the finished frame's, a frame behind: the first frame of
	// each rate is predicted for the other one - its wait a beat off and its
	// view a beat off, two periods in all.
	Check(o.framesOff <= 2, "a frame off at each turn, no more");
	Check(o.worstFirstMm < 2.0 * kPeriod90 * 1000.0 + 0.01, "by two periods at most");
}

}  // namespace

int main() {
	TestPacingFromFrameTiming();
	TestPimaxFullRate();
	TestPimaxHalfRate();
	TestVsyncRule();
	TestStallAndUnknowns();
	TestBeatOfWaitEnd();
	TestFramesFullRate90();
	TestFramesHalfRate90();
	TestFramesHalfRate72();
	TestFramesBeyond();
	TestFramesIntoHalfRate();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
