#pragma once

// How far ahead to predict the poses when the frame's wait for them comes late
// ([Render] LatePoseWait, docs/late-pose-wait.md): the camera hook takes the
// head's and the controllers' poses without waiting
// (GetDeviceToAbsoluteTrackingPose, predicted some seconds ahead), the
// engine's update runs on them, and WaitGetPoses - the frame's one block -
// comes at the render's entry, so the update's work lands in the wait instead
// of pushing the frame's present out (OBNG's measurement of 2026-11-20: a
// cell crossing's grid move after the wait cost a period at 36 of 40
// crossings; the menus' opening, docs/inventory-tablet-spec.md 13).
//
// The poses have to be predicted to the moment WaitGetPoses would have
// predicted them to: when the frame is first lit. SteamVR's frame timing of
// the last finished frame (Compositor_FrameTiming) says what that takes, and
// Nadi's capture of 2026-12-03 (the Pimax Dream Air at 90 Hz, 904 frames of
// Anvil's harbour, docs/late-pose-wait.md) measured it:
// - a wait ends a running start before its frame's vsync (newPosesReadyMs:
//   about 3 ms on most headsets, a whole period on the Dream Air - 10.98 of
//   11.11 ms);
// - the frame is first seen (1 + the frames SteamVR predicts further) periods
//   after that vsync, lit the display's vsync-to-photons later
//   (Prop_SecondsFromVsyncToPhotons_Float): one period at full rate, two at
//   SteamVR's half rate, where it throttles the game by a frame
//   (VRCompositor_ThrottleMask) and predicts a frame further
//   (VRCompositor_PredictionMask) - 0x11C on every half-rate frame there;
// - while throttled the waits end every (1 + throttled) beats;
// - a wait called after its beat but before that beat's vsync still ends on
//   the beat (46 of the 55 such calls).
// Valve's own figure for WaitGetPoses at 90 Hz with a 3 ms running start is
// about 25 ms (openvr issue 518); the Dream Air's is 29.1 ms past the wait's
// end at full rate and 40.2 at half rate.
//
// Until 2026-12-03 the running start was the submit pacing's
// (render/SubmitPacing.h), which drops one longer than 55 % of the period -
// the Dream Air's whole period read as none - and the half rate was not known
// at all: its poses were predicted 11.0 ms short at full rate and 22.1 to
// 33.2 ms short at half rate, flipping by a period from frame to frame with
// where the camera hook fell. The compositor puts the head right (the frame is
// submitted with the pose it was drawn with); nothing puts the hands right:
// they were drawn where the controllers had been, and every flip moved them a
// period's way against the world - the arms flickering in heavy scenes.
// Pure; covered by pose_prediction_test.

#include "core/Types.h"

namespace obvr::vr {

// The compositor's pacing as the last finished frame told it (GetFrameTiming
// one frame back), with the headset's period and photons.
struct FramePacing {
	double period = 0.0;          // seconds, the display's; 0 not known
	double runningStart = 0.0;    // seconds from a wait's end to its frame's vsync; 0 not known
	UInt32 throttledFrames = 0;   // each frame shown 1 + this many times, the waits that many beats apart
	UInt32 additionalFrames = 0;  // SteamVR predicts this many periods further
	double vsyncToPhotons = 0.0;  // seconds; 0 not known
};

// openvr.h's masks of Compositor_FrameTiming::m_nReprojectionFlags.
inline constexpr UInt32 kReprojectionPredictionMask = 0xF0;  // VRCompositor_PredictionMask
inline constexpr UInt32 kReprojectionThrottleMask = 0xF00;   // VRCompositor_ThrottleMask
// A guard, not openvr's limit (its fields hold up to 15): more frames than
// this - 44 ms at 90 Hz - are taken as this many. The capture saw 1.
inline constexpr UInt32 kPacingFramesMost = 4;
// A running start of a little over a period is a whole one read with noise
// (the Dream Air's 10.95 to 11.00 ms of 11.11); more is not believed.
inline constexpr double kRunningStartMostPeriods = 1.05;

inline UInt32 PacingFrames(UInt32 count) { return count < kPacingFramesMost ? count : kPacingFramesMost; }

// The pacing from the finished frame's newPosesReadyMs (negative: before its
// vsync) and reprojection flags. Nothing is known without a period.
inline FramePacing PacingFromFrameTiming(double periodSeconds, float newPosesReadyMs, UInt32 reprojectionFlags,
                                         double vsyncToPhotonsSeconds) {
	FramePacing pacing;
	if (!(periodSeconds > 0.0)) {
		return pacing;
	}
	pacing.period = periodSeconds;
	// Whatever its length up to a period: the submit pacing's cap is about
	// when a hold pays, not about where the vsync is.
	const double runningStart = -static_cast<double>(newPosesReadyMs) / 1000.0;
	if (runningStart > 0.0 && runningStart <= periodSeconds * kRunningStartMostPeriods) {
		pacing.runningStart = runningStart;
	}
	pacing.throttledFrames = PacingFrames((reprojectionFlags & kReprojectionThrottleMask) >> 8);
	pacing.additionalFrames = PacingFrames((reprojectionFlags & kReprojectionPredictionMask) >> 4);
	pacing.vsyncToPhotons = vsyncToPhotonsSeconds > 0.0 && vsyncToPhotonsSeconds < 0.1 ? vsyncToPhotonsSeconds : 0.0;
	return pacing;
}

// Seconds from a frame's wait's end to its first view's photons.
inline double SecondsFromWaitToPhotons(const FramePacing& pacing) {
	return pacing.runningStart + pacing.period * (1.0 + pacing.additionalFrames) + pacing.vsyncToPhotons;
}

// Where the beats lie. A wait that blocked ended on a beat: the compositor
// handed the poses out then. A wait called after its beat returns at once,
// later than the beat by however late it was called (the capture's 55 such
// waits): the beat is then the latest of the grid the last blocking wait laid,
// one every period, at or before the return. Predicting the next frame from
// such a return instead put 74 of the capture's 904 frames 0.2 to 5.5 ms off
// (p90 1.9 ms), from the grid 5 (p90 0.09 ms).
//
// A wait that blocked less than this returned at once.
inline constexpr double kWaitBlockedSeconds = 0.0005;
// A return this share of a period before a grid beat still counts as that
// beat's: the display's period is not exactly its nominal one, and the
// compositor's hand-out is not exactly on time.
inline constexpr double kBeatGridSlack = 0.05;
// A grid laid more beats ago than this (a quarter of an hour at 90 Hz) is
// not trusted: the return is taken as it is.
inline constexpr double kBeatGridMostBeats = 80000.0;

// The beat a wait that returned at `returned` after waiting `waited` seconds
// ended on, for the next prediction. `gridAnchor` is the last blocking wait's
// end, which a blocking wait lays anew; before the first one (0) a return is
// taken as it is - a wait that did not block is no beat to lay a grid on.
inline double BeatOfWaitEnd(double& gridAnchor, double returned, double waited, double period) {
	if (waited >= kWaitBlockedSeconds) {
		gridAnchor = returned;
		return returned;
	}
	if (!(gridAnchor > 0.0) || !(period > 0.0) || returned < gridAnchor) {
		return returned;
	}
	// Whole beats since the anchor; not negative here, so the cast floors it
	// (an int's conversion, not std::floor's call: the whole prediction took
	// 68 ns a frame with the call, 9 with the conversion, 32-bit x87).
	const double beats = (returned - gridAnchor) / period + kBeatGridSlack;
	if (!(beats < kBeatGridMostBeats)) {
		return returned;
	}
	return gridAnchor + static_cast<double>(static_cast<int>(beats)) * period;
}

// Seconds from `now` to the photons of the frame being updated, its first
// view. All times in seconds on one clock. Negative when it cannot be said (no
// wait yet, no period): the caller then waits at once, as before.
inline double SecondsToPhotons(double now, double lastWaitEnd, const FramePacing& pacing) {
	const double period = pacing.period;
	if (!(period > 0.0) || !(lastWaitEnd > 0.0) || now < lastWaitEnd) {
		return -1.0;
	}
	// The wait this frame will end on: the first beat after the last wait's
	// whose vsync is still ahead. A frame late by more than a few beats is a
	// load, not a beat to keep - predict as if the next one is now.
	const double step = period * (1.0 + pacing.throttledFrames);
	double waitEnd = lastWaitEnd + step;
	for (int i = 0; i < 8 && waitEnd + pacing.runningStart <= now; ++i) {
		waitEnd += step;
	}
	if (waitEnd + pacing.runningStart <= now) {
		waitEnd = now;
	}
	return (waitEnd - now) + SecondsFromWaitToPhotons(pacing);
}

}  // namespace obvr::vr
