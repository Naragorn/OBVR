#pragma once

// The right stick's smooth turn as a speed in time (docs/controls-spec.md,
// "smooth turning"). The engine turns a fixed angle per mouse pixel with no
// frame time of its own, so the pixels sent each frame must carry it: the
// turn a frame is the rate times the frame's real time. [Hands] TurnSpeed
// keeps its old number and is now "mouse pixels a frame at 90 Hz"
// (kStickTurnReferenceHz), so an INI written before keeps the feel it had at
// 90 Hz, and at any other frame rate (the half rate of 45 Hz) the same
// degrees a second come out. The mouse takes whole pixels: the part that does
// not fit is carried to the next frame, so a slow turn at a high frame rate
// neither stalls nor rounds away.

#include <cmath>

namespace obvr::vr {

constexpr float kStickTurnReferenceHz = 90.0f;
// The stick's dead zone, as it always was in the turn path.
constexpr float kStickTurnDeadZone = 0.1f;
// A frame longer than this (a hitch, a load) counts as this long: the view
// must not be flung by one long frame.
constexpr float kStickTurnMaxFrameSeconds = 0.1f;

struct StickTurnState {
	float remainder = 0.0f;  // pixels not yet sent, signed, less than one in size
};

// The whole mouse pixels to send this frame (signed), the remainder kept in state.
inline int StepStickTurn(StickTurnState& state, float stick, float turnSpeed, float deltaSeconds) {
	if (!(stick > kStickTurnDeadZone || stick < -kStickTurnDeadZone)) {
		state.remainder = 0.0f;
		return 0;
	}
	if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f || !std::isfinite(turnSpeed)) {
		return 0;
	}
	const float seconds = deltaSeconds < kStickTurnMaxFrameSeconds ? deltaSeconds : kStickTurnMaxFrameSeconds;
	const float wanted = stick * turnSpeed * seconds * kStickTurnReferenceHz + state.remainder;
	const int pixels = static_cast<int>(wanted);  // toward zero
	state.remainder = wanted - static_cast<float>(pixels);
	return pixels;
}

}  // namespace obvr::vr
