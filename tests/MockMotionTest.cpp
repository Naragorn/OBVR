// Checks the stand-in runtime moving and pacing as SteamVR does
// (tools/mock-openvr/MockMotion.h): the path, SteamVR's rule for the beat a
// wait ends on with and without the throttle, the frame timing it reports,
// the trace - and that OBVR's late pose prediction (vr/PosePrediction.h),
// fed that frame timing, lands where the stand-in lights the frame.

#include <cmath>
#include <cstdio>
#include <cstring>

#include "MockMotion.h"
#include "vr/PosePrediction.h"

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %-5s %s\n", condition ? "ok" : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(double a, double b, double eps = 1e-6) { return a - b < eps && b - a < eps; }

using namespace obvr;
using namespace obvr::mockvr;

void TestNames() {
	std::printf("The environment's words\n");
	Check(MotionByName("sweep") == Motion::Sweep && MotionByName("SWEEP") == Motion::Sweep, "sweep, any case");
	Check(MotionByName("") == Motion::None && MotionByName(nullptr) == Motion::None && MotionByName("walk") == Motion::None,
	      "anything else: still");
	Check(ThrottleByText("1") == 1 && ThrottleByText("0") == 0 && ThrottleByText("4") == 4, "a throttle of 0 to 4");
	Check(ThrottleByText("5") == 0 && ThrottleByText("1.5") == 0 && ThrottleByText("x") == 0 && ThrottleByText(nullptr) == 0,
	      "anything else: none");
}

void TestPath() {
	std::printf("The path\n");
	const openvr::TrackedDevicePose head = HeadAt(12.345);
	Check(head.poseIsValid && head.deviceIsConnected && head.trackingResult == kTrackingRunningOk, "the head awake");
	Check(Near(head.deviceToAbsoluteTracking.m[1][3], 1.6, 1e-6) && Near(head.velocity.v[0], 0.001, 1e-7),
	      "1.6 m up, drifting 1 mm/s sideways");
	Check(Near(HeadTimeFromPose(head.deviceToAbsoluteTracking), 12.345, 1e-5), "its moment read back from the pose");
	Check(Near(HeadTimeFromPose(HeadAt(100.0).deviceToAbsoluteTracking), 100.0, 2e-5),
	      "after 100 s still to 0.02 ms");
	const openvr::TrackedDevicePose right = ControllerAt(kRightControllerDevice, 0.0);
	Check(Near(right.deviceToAbsoluteTracking.m[0][3], 0.2, 1e-6) && Near(right.velocity.v[0], 0.4 * kPi + 0.001, 1e-5),
	      "the right hand in the middle of its sweep at full speed, 1.26 m/s");
	Check(Near(ControllerAt(kRightControllerDevice, 0.25).deviceToAbsoluteTracking.m[0][3], 0.40025, 1e-6) &&
	          Near(ControllerAt(kRightControllerDevice, 0.25).velocity.v[0], 0.001, 1e-6),
	      "at a quarter second its far end, moving with the head alone");
	Check(Near(ControllerAt(kLeftControllerDevice, 3.0).deviceToAbsoluteTracking.m[0][3], -0.197, 1e-6) &&
	          Near(ControllerAt(kLeftControllerDevice, 3.0).velocity.v[0], 0.001, 1e-7),
	      "the left hand still but for the head's drift");
	openvr::TrackedDevicePose poses[4];
	FillMovingPoses(poses, 4, 1.0, ControllerSet::Index);
	Check(poses[0].poseIsValid && poses[1].poseIsValid && poses[2].poseIsValid && !poses[3].poseIsValid,
	      "the head and the pair tracked, nothing else");
	FillMovingPoses(poses, 4, 1.0, ControllerSet::None);
	Check(poses[0].poseIsValid && !poses[1].poseIsValid && !poses[2].poseIsValid, "no pair: the head alone");
}

void TestBeats() {
	std::printf("The beat a wait ends on (a period of 100 ticks)\n");
	const UInt64 o = 1000;
	// The old rule: the next beat after the call, whatever was before.
	const Beat old = WaitBeat(o, o + 130, 100.0, 0, 100.0, false, false, 0);
	Check(old.tick == o + 200 && old.returnAt == o + 200, "the old rule: the next beat after the call");
	// SteamVR's, a whole-period running start (the Dream Air).
	Check(WaitBeat(o, o + 50, 100.0, 0, 100.0, true, false, 0).returnAt == o + 100, "in time: sleeps to the next beat");
	Check(WaitBeat(o, o + 120, 100.0, 0, 100.0, true, false, 1).tick == o + 200,
	      "its beat already handed out: the one after it");
	const Beat late = WaitBeat(o, o + 330, 100.0, 0, 100.0, true, false, 2);
	Check(late.index == 3 && late.returnAt == o + 330, "late, before its beat's vsync: at once, on that beat");
	Check(WaitBeat(o, o + 420, 100.0, 0, 100.0, true, false, 2).index == 4, "past that vsync: the next beat, at once");
	const Beat beyond = WaitBeat(o, o + 305, 100.0, 0, 3.0, true, false, 2);
	Check(beyond.index == 4 && beyond.returnAt == o + 400, "a 3-tick running start: past it, the next beat");
	// Throttled by one: every second beat.
	Check(WaitBeat(o, o + 250, 100.0, 1, 100.0, true, false, 2).tick == o + 400, "throttled: the next even beat");
	const Beat throttledLate = WaitBeat(o, o + 450, 100.0, 1, 100.0, true, false, 2);
	Check(throttledLate.index == 4 && throttledLate.returnAt == o + 450, "throttled and late: at once, on beat 4");
	Check(WaitBeat(o, o + 5, 100.0, 0, 100.0, true, true, 0).index == 0, "the first call: the beat it falls in");
}

void TestFrameTiming() {
	std::printf("The frame timing reported\n");
	const Headset air = MakeHeadset(HeadsetKind::DreamAir, 90.0f);
	Check(Near(air.vsyncToPhotonsMs, 7.0, 1e-6), "the Dream Air's photons 7 ms after the vsync");
	int error = -1;
	Check(Near(FloatProperty(air, 0, openvr::kPropSecondsFromVsyncToPhotons, &error), 0.007, 1e-7) && error == 0,
	      "said as Prop_SecondsFromVsyncToPhotons_Float");
	const Headset beyond = MakeHeadset(HeadsetKind::Beyond);
	FloatProperty(beyond, 0, openvr::kPropSecondsFromVsyncToPhotons, &error);
	Check(error == kPropErrorUnknownProperty, "the Beyond's never logged: not said");
	Check(ReprojectionFlags(0) == 0 && ReprojectionFlags(1) == 0x114u, "the flags: nothing, or the throttle with a frame further");
	FrameRecord r;
	r.index = 7;
	r.callSeconds = 1.000;
	r.vsyncSeconds = 1.020;
	r.submitSeconds = 1.015;
	r.throttle = 1;
	openvr::CompositorFrameTiming timing{};
	FillRecordedTiming(air, r, 500.0, &timing);
	Check(timing.frameIndex == 7 && timing.numFramePresents == 2 && timing.numVSyncsToFirstView == 2,
	      "frame 7, shown twice, first two vsyncs on");
	Check(Near(timing.systemTimeInSeconds, 501.020) && Near(timing.waitGetPosesCalledMs, -20.0, 1e-3) &&
	          Near(timing.newFrameReadyMs, -5.0, 1e-3) && Near(timing.newPosesReadyMs, -1000.0 / 90.0, 1e-3),
	      "its moments against its vsync, on the counter's clock");
	vr::FramePacing pacing = vr::PacingFromFrameTiming(1.0 / 90.0, timing.newPosesReadyMs, timing.reprojectionFlags, 0.007);
	Check(pacing.throttledFrames == 1 && pacing.additionalFrames == 1, "OBVR reads the half rate from it");
	Check(Near(RenderPosesSeconds(air, 1.0, 0), 1.0 + 1.0 / 90.0 + 0.007) &&
	          Near(RenderPosesSeconds(air, 1.0, 1), 1.0 + 2.0 / 90.0 + 0.007),
	      "the render poses: the first view's photons");
}

void TestTrace() {
	std::printf("The trace\n");
	char text[512];
	TraceHeader(text, sizeof(text), MakeHeadset(HeadsetKind::DreamAir, 90.0f), 1, Motion::Sweep);
	Check(std::strstr(text, "period_ms 11.1111") != nullptr && std::strstr(text, "throttle 1 motion sweep") != nullptr &&
	          std::strstr(text, "photons_ms 7.0000") != nullptr,
	      "the header names the period, the photons, the throttle, the motion");
	FrameRecord r;
	r.index = 3;
	r.beat = 7;
	r.callSeconds = 0.0701;
	r.endSeconds = 0.0778;
	r.vsyncSeconds = 0.0889;
	r.submitSeconds = 0.0850;
	r.drawnForSeconds = 0.1070;
	r.withPose = true;
	TraceLine(text, sizeof(text), r);
	Check(std::strcmp(text, "frame 3 beat 7 call 70.100 end 77.800 vsync 88.900 submit 85.000 drawn_for 107.000 pose 1\n") == 0,
	      "a frame's line in milliseconds");
}

// Frames through the stand-in's rule and OBVR's prediction: every frame's
// poses predicted to the moment the stand-in lights it. The camera hook
// `hook` ticks after the last wait's end, the late wait 1 ms after it; the
// run starts after a wait that blocked and ended on beat 0.
double WorstMs(UInt32 throttle, const double* hooksMs, UInt32 n) {
	const Headset air = MakeHeadset(HeadsetKind::DreamAir, 90.0f);
	const double freq = 1e6;  // ticks of a microsecond
	const double period = freq / 90.0;
	const double runningStart = air.runningStartMs * freq / 1000.0;
	const UInt64 origin = 1000000;
	UInt64 lastEnd = origin;
	UInt64 lastIndex = 0;
	bool first = false;
	// GetFrameTiming one frame back, read after the last wait: two frames
	// before the one being predicted.
	FrameRecord finished[2];
	double seenBeat = static_cast<double>(origin) / freq;  // the beat OBVR took the last wait for
	double gridAnchor = seenBeat;
	double worst = 0.0;
	for (UInt32 i = 0; i < 90; ++i) {
		const UInt64 hook = lastEnd + static_cast<UInt64>(hooksMs[i % n] * 1000.0);
		const UInt64 call = hook + 1000;
		const Beat beat = WaitBeat(origin, call, period, throttle, runningStart, true, first, lastIndex);
		FrameRecord r;
		r.index = i + 1;
		r.vsyncSeconds = (static_cast<double>(beat.tick) + runningStart) / freq;
		r.throttle = throttle;
		if (i >= 2) {
			openvr::CompositorFrameTiming timing{};
			FillRecordedTiming(air, finished[0], 0.0, &timing);
			const vr::FramePacing pacing =
				vr::PacingFromFrameTiming(1.0 / 90.0, timing.newPosesReadyMs, timing.reprojectionFlags, 0.007);
			const double predicted = static_cast<double>(hook) / freq +
			                         vr::SecondsToPhotons(static_cast<double>(hook) / freq, seenBeat, pacing);
			const double lit = RenderPosesSeconds(air, r.vsyncSeconds, throttle);
			worst = std::fabs(predicted - lit) * 1000.0 > worst ? std::fabs(predicted - lit) * 1000.0 : worst;
		}
		finished[0] = finished[1];
		finished[1] = r;
		lastEnd = beat.returnAt;
		lastIndex = beat.index;
		first = false;
		seenBeat = vr::BeatOfWaitEnd(gridAnchor, static_cast<double>(beat.returnAt) / freq,
		                             static_cast<double>(beat.returnAt - call) / freq, 1.0 / 90.0);
	}
	return worst;
}

void TestPredictionAgainstStandIn() {
	std::printf("OBVR's late pose prediction against the stand-in, 90 frames each (some waits called late)\n");
	const double fullHooks[] = {5.0, 8.6, 10.6, 7.1};
	const double halfHooks[] = {8.8, 12.0, 14.0, 6.7, 17.4};
	const double full = WorstMs(0, fullHooks, 4);
	const double half = WorstMs(1, halfHooks, 5);
	std::printf("    worst: %.4f ms at full rate, %.4f ms at half rate\n", full, half);
	Check(full < 0.01, "full rate: every frame predicted to its first view");
	Check(half < 0.01, "half rate: every frame predicted to its first view");
}

}  // namespace

int main() {
	TestNames();
	TestPath();
	TestBeats();
	TestFrameTiming();
	TestTrace();
	TestPredictionAgainstStandIn();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
