#pragma once

// The stand-in runtime moving and pacing as SteamVR does, for runs about when
// the poses are predicted to and when a frame is lit - the arms that flickered
// in Nadi's heavy scenes (2026-12-03, docs/late-pose-wait.md). Off unless the
// game's environment asks (hand-script-run.py --env ...):
//
// - OBVR_MOCK_MOTION=sweep: the headset awake and the controllers of
//   OBVR_MOCK_CONTROLLERS tracked, on a fixed path through time. The head
//   drifts sideways at 1 mm/s - a slow lean, and the moment a frame was drawn
//   for can be read back from the head pose it was submitted with; the hands
//   drift with it, the right one sweeping 20 cm either side at 1 Hz (up to
//   1.26 m/s), the left one holding still. GetDeviceToAbsoluteTrackingPose answers the path at the
//   moment asked for (now + the prediction), WaitGetPoses at the moment SteamVR
//   predicts its render poses to: the frame's first view.
// - OBVR_MOCK_THROTTLE=<n>: SteamVR's half rate forced on, as its
//   "interleaved reprojection: always on" does: the waits end every 1 + n
//   beats, each frame is shown 1 + n times, and the frame timing says so - the
//   throttle and the frames predicted further in the reprojection flags, 0x11C
//   for n = 1 as on Nadi's half-rate frames.
// - With either, a wait called after its beat but before that beat's vsync
//   ends at once, on that beat: SteamVR's own answer to a late call (Nadi's
//   capture of 2026-12-03, 46 of the 55 such calls). Without them the
//   stand-in keeps its old rule - the next beat after the call - so every
//   older scenario keeps its pace.
// - OBVR_MOCK_TRACE=<file>: one line a frame - when its wait was called and
//   ended, its beat, when it was submitted, and the moment the head pose it
//   was submitted with belongs to. tools/hand-display-lag.py turns that into
//   how far the drawn hands were from the controllers at each view.
//
// Pure: the glue is MockOpenVR.cpp; covered by mock_motion_test.

#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "MockControllers.h"
#include "MockRuntime.h"

namespace obvr::mockvr {

constexpr int kTrackingRunningOk = 200;  // TrackingResult_Running_OK
constexpr double kPi = 3.14159265358979323846;

// The path (seconds since the stand-in's clock began; metres, OpenVR's axes:
// x right, y up, z back).
// The drift: 6 cm a minute; the time read back from a float of it holds to
// 0.015 ms over the first 250 seconds (a float's step below 0.25 m).
constexpr double kHeadDriftMetresPerSecond = 0.001;
constexpr double kHeadHeightMetres = 1.6;
constexpr double kSweepMetres = 0.20;
constexpr double kSweepHz = 1.0;
constexpr double kHandsBelowHeadMetres = 0.45;

enum class Motion { None, Sweep };

// OBVR_MOCK_MOTION: "sweep", any case; anything else is none.
inline Motion MotionByName(const char* name) {
	return name != nullptr && SameNoCase(name, "sweep") ? Motion::Sweep : Motion::None;
}

// OBVR_MOCK_THROTTLE: 0 to 4 frames; anything else is none.
inline UInt32 ThrottleByText(const char* text) {
	double value = 0.0;
	if (!ParseNumber(text, 0.0, 4.0, value) || value != static_cast<double>(static_cast<UInt32>(value))) {
		return 0;
	}
	return static_cast<UInt32>(value);
}

inline openvr::TrackedDevicePose TrackedAt(double x, double y, double z, double vx) {
	openvr::TrackedDevicePose pose{};
	pose.deviceToAbsoluteTracking = IdentityMatrix();
	pose.deviceToAbsoluteTracking.m[0][3] = static_cast<float>(x);
	pose.deviceToAbsoluteTracking.m[1][3] = static_cast<float>(y);
	pose.deviceToAbsoluteTracking.m[2][3] = static_cast<float>(z);
	pose.velocity.v[0] = static_cast<float>(vx);
	pose.trackingResult = kTrackingRunningOk;
	pose.poseIsValid = true;
	pose.deviceIsConnected = true;
	return pose;
}

inline openvr::TrackedDevicePose HeadAt(double t) {
	return TrackedAt(kHeadDriftMetresPerSecond * t, kHeadHeightMetres, 0.0, kHeadDriftMetresPerSecond);
}

// The right controller's sideways place and speed at t, the head's drift
// with it.
inline double SweepX(double t) {
	return kHeadDriftMetresPerSecond * t + 0.20 + kSweepMetres * std::sin(2.0 * kPi * kSweepHz * t);
}
inline double SweepSpeed(double t) {
	return kHeadDriftMetresPerSecond + kSweepMetres * 2.0 * kPi * kSweepHz * std::cos(2.0 * kPi * kSweepHz * t);
}

inline openvr::TrackedDevicePose ControllerAt(UInt32 device, double t) {
	const double y = kHeadHeightMetres - kHandsBelowHeadMetres;
	return device == kRightControllerDevice
	           ? TrackedAt(SweepX(t), y, -0.35, SweepSpeed(t))
	           : TrackedAt(kHeadDriftMetresPerSecond * t - 0.20, y, -0.30, kHeadDriftMetresPerSecond);
}

// The array as GetDeviceToAbsoluteTrackingPose and WaitGetPoses fill it with
// the motion on: the head, then the pair's two controllers when there is one.
inline void FillMovingPoses(openvr::TrackedDevicePose* poses, UInt32 count, double t, ControllerSet controllers) {
	FillPoses(poses, count);
	if (poses == nullptr) {
		return;
	}
	if (count > openvr::kTrackedDeviceIndexHmd) {
		poses[openvr::kTrackedDeviceIndexHmd] = HeadAt(t);
	}
	if (controllers == ControllerSet::None) {
		return;
	}
	for (UInt32 device : {kLeftControllerDevice, kRightControllerDevice}) {
		if (device < count) {
			poses[device] = ControllerAt(device, t);
		}
	}
}

// The moment a head pose of the path belongs to: its drift read back.
inline double HeadTimeFromPose(const openvr::HmdMatrix34& head) {
	return static_cast<double>(head.m[0][3]) / kHeadDriftMetresPerSecond;
}

// ------------------------------------------------------------- the beats

struct Beat {
	UInt64 index = 0;  // beats since the clock began
	UInt64 tick = 0;   // when its poses are handed out
	UInt64 returnAt = 0;  // when the wait returns: the beat, or at once for a late call
};

// The wait called at `now`, the last one having ended on beat `lastIndex`
// (none yet: `first`). The beats are `period` ticks apart from `origin`; a
// throttled compositor hands out every (1 + throttle)th of them; the frame's
// vsync is `runningStart` ticks after its beat. SteamVR's rule: the first such
// beat after the last frame's whose vsync is still ahead - at once when its
// hand-out is past. The old rule: the first beat after the call.
inline Beat WaitBeat(UInt64 origin, UInt64 now, double periodTicks, UInt32 throttle, double runningStartTicks,
                     bool steamVrRule, bool first, UInt64 lastIndex) {
	Beat beat;
	if (!(periodTicks > 0.0) || now < origin) {
		beat.tick = now;
		beat.returnAt = now;
		return beat;
	}
	const UInt64 step = 1u + throttle;
	const double elapsed = static_cast<double>(now - origin);
	UInt64 index = static_cast<UInt64>(elapsed / periodTicks) + 1;  // the old rule: the next beat after the call
	if (steamVrRule) {
		index = first ? 0 : lastIndex + 1;
		while (static_cast<double>(index) * periodTicks + runningStartTicks <= elapsed) {
			++index;
		}
	}
	while (index % step != 0 || (!first && index <= lastIndex)) {
		++index;
	}
	beat.index = index;
	beat.tick = origin + static_cast<UInt64>(static_cast<double>(index) * periodTicks);
	beat.returnAt = beat.tick > now ? beat.tick : now;
	return beat;
}

// ------------------------------------------------------- the frame timing

// What the stand-in keeps of a frame for GetFrameTiming and the trace. Its
// times are the path's: seconds since the stand-in's clock began.
struct FrameRecord {
	UInt32 index = 0;        // the frame's number, counted from 1
	UInt64 beat = 0;         // its beat's index
	double callSeconds = 0;  // the wait's call, its return, the vsync, the last submit
	double endSeconds = 0;
	double vsyncSeconds = 0;
	double submitSeconds = -1.0;
	double drawnForSeconds = -1.0;  // the moment its head pose belongs to; negative: not known
	bool withPose = false;          // submitted with the pose it was drawn with
	UInt32 throttle = 0;
};

// The reprojection flags SteamVR reports: asynchronous reprojection, and when
// throttled the throttle and as many frames predicted further (0x11C on
// Nadi's half-rate frames, with motion smoothing's 0x08 that the stand-in
// has not).
inline UInt32 ReprojectionFlags(UInt32 throttle) {
	return throttle == 0 ? 0u : (0x04u | (throttle << 8) | (throttle << 4));
}

// GetFrameTiming of a frame the stand-in kept: SteamVR's fields for it,
// relative to its vsync. The vsync's time is on the performance counter's
// clock, as OBVR's ticks: the path's plus `originSeconds`.
inline void FillRecordedTiming(const Headset& headset, const FrameRecord& r, double originSeconds,
                               openvr::CompositorFrameTiming* timing) {
	*timing = openvr::CompositorFrameTiming{};
	timing->size = sizeof(openvr::CompositorFrameTiming);
	timing->frameIndex = r.index;
	timing->numFramePresents = 1 + r.throttle;
	timing->reprojectionFlags = ReprojectionFlags(r.throttle);
	timing->systemTimeInSeconds = originSeconds + r.vsyncSeconds;
	timing->preSubmitGpuMs = headset.gpuMs;
	timing->waitGetPosesCalledMs = static_cast<float>((r.callSeconds - r.vsyncSeconds) * 1000.0);
	timing->newPosesReadyMs = -headset.runningStartMs;
	timing->newFrameReadyMs =
		r.submitSeconds >= 0.0 ? static_cast<float>((r.submitSeconds - r.vsyncSeconds) * 1000.0) : 0.0f;
	timing->hmdPose = HmdPose();
	timing->numVSyncsReadyForUse = 1;
	timing->numVSyncsToFirstView = 1 + r.throttle;
}

// When SteamVR predicts a frame's render poses to: its first view, (1 + the
// frames predicted further) periods after its vsync, lit the photons later.
inline double RenderPosesSeconds(const Headset& headset, double vsyncSeconds, UInt32 throttle) {
	const double photons = headset.vsyncToPhotonsMs > 0.0f ? headset.vsyncToPhotonsMs / 1000.0 : 0.0;
	return vsyncSeconds + (1.0 + throttle) / static_cast<double>(headset.displayHz) + photons;
}

// ---------------------------------------------------------------- the trace

// The header of a trace: what the analysis needs of the headset and the run,
// and where its clock began on the performance counter's (OBVR.log's mark
// lines give their tick: a mark's moment on the trace's clock).
inline int TraceHeader(char* out, size_t size, const Headset& headset, UInt32 throttle, Motion motion,
                       UInt64 originTick = 0, UInt64 frequency = 0) {
	return std::snprintf(out, size,
	                     "# openvr_mock trace (tools/mock-openvr/MockMotion.h): period_ms %.4f running_start_ms %.4f "
	                     "photons_ms %.4f throttle %u motion %s sweep_m %.3f sweep_hz %.3f origin_tick %llu "
	                     "frequency %llu drift_mps %.4f\n",
	                     1000.0 / static_cast<double>(headset.displayHz), static_cast<double>(headset.runningStartMs),
	                     headset.vsyncToPhotonsMs > 0.0f ? static_cast<double>(headset.vsyncToPhotonsMs) : 0.0,
	                     throttle, motion == Motion::Sweep ? "sweep" : "none", kSweepMetres, kSweepHz,
	                     static_cast<unsigned long long>(originTick), static_cast<unsigned long long>(frequency),
	                     kHeadDriftMetresPerSecond);
}

// A frame's line, milliseconds on the stand-in's clock.
inline int TraceLine(char* out, size_t size, const FrameRecord& r) {
	return std::snprintf(out, size, "frame %u beat %llu call %.3f end %.3f vsync %.3f submit %.3f drawn_for %.3f pose %d\n",
	                     r.index, static_cast<unsigned long long>(r.beat), r.callSeconds * 1000.0, r.endSeconds * 1000.0,
	                     r.vsyncSeconds * 1000.0, r.submitSeconds * 1000.0, r.drawnForSeconds * 1000.0,
	                     r.withPose ? 1 : 0);
}

}  // namespace obvr::mockvr
