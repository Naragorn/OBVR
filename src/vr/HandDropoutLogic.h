#pragma once

// A controller's pose lost for a moment, held (Nadi in the headset, 2026-11-28:
// "außerdem hat der körper nun viel geflackert .. vll auch tracking verloren").
//
// The log of that run: the right controller untracked and back 91 times
// ("Hands: right controller not tracked, left controller tracked", each loss
// right after "Poses: the right hand from its pose at the moment of asking -
// this frame has no render pose for it": SteamVR gave no valid pose for it,
// neither the frame's render pose nor the pose asked for now). A frame with
// the right hand untracked has no arms (HandMode's armsValid follows the right
// controller), so the camera pass pins neither hand: the first-person arms go
// back to the animation's place, both of the body's arms are left to the body
// and collapsed ([Body] HideArms), the body's own hands are shown again - the
// log's "the right arm left to the body" and "the left arm left to the body"
// right after the first loss, and the hands hidden again right after it was
// back. The next tracked frame puts everything back: a flicker of the arms
// and the hands at each loss.
//
// So a hand that was tracked keeps its last pose for a short loss: the pose in
// the room (the tracking space, as SteamVR gives it), standing still (no
// velocity), its buttons as they were. Past kHandDropoutHoldSeconds it is
// let go and the hand is untracked as before - a controller put down or out
// of reach for good. The first tracked frame after a loss is the controller's
// own again.
//
// Pure, covered by hand_dropout_test.

#include "vr/HandInput.h"

namespace obvr::vr {

// Estimated, not measured: the log of 2026-11-28 says how often the right
// controller was lost, not for how long (no frame numbers on those lines).
// "Hands: the right controller lost for ..." (camera/hands/HandDropout.cpp)
// measures each loss; the next run's lines settle the hold.
inline constexpr float kHandDropoutHoldSeconds = 0.5f;

struct HandDropoutState {
	bool have = false;  // a tracked pose to hold
	HandPose last;
	bool holding = false;
	UInt32 frames = 0;     // of the loss under way (held or not)
	float seconds = 0.0f;  // the same, in seconds
};

// What a frame did, for the log.
enum class HandDropoutEvent : UInt8 { None, Holding, LetGo, Back };

struct HandDropoutStep {
	HandDropoutEvent event = HandDropoutEvent::None;
	UInt32 frames = 0;        // the loss's frames so far (Holding, LetGo) or in all (Back)
	float seconds = 0.0f;
	bool heldThrough = false;  // Back: the whole loss was held
};

// The frame's pose for one hand: `pose` as read, replaced by the held one
// while a short loss lasts. `dt` the frame's time in seconds.
inline HandDropoutStep StepHandDropout(HandDropoutState& s, HandPose& pose, float dt,
                                       float holdSeconds = kHandDropoutHoldSeconds) {
	HandDropoutStep step;
	const float frameSeconds = dt == dt && dt > 0.0f && dt < 1.0f ? dt : 0.0f;
	if (pose.valid) {
		if (s.frames > 0) {
			step.event = HandDropoutEvent::Back;
			step.frames = s.frames;
			step.seconds = s.seconds;
			step.heldThrough = s.holding;
		}
		s.have = true;
		s.last = pose;
		s.holding = false;
		s.frames = 0;
		s.seconds = 0.0f;
		return step;
	}
	const bool first = s.frames == 0;
	++s.frames;
	s.seconds += frameSeconds;
	if (s.have && (first || s.holding) && s.seconds <= holdSeconds) {
		s.holding = true;
		pose = s.last;
		pose.velocity = NiPoint3{0.0f, 0.0f, 0.0f};
		pose.angularVelocity = NiPoint3{0.0f, 0.0f, 0.0f};
		step.event = HandDropoutEvent::Holding;
	} else if (s.holding) {
		s.holding = false;
		s.have = false;
		step.event = HandDropoutEvent::LetGo;
	}
	step.frames = s.frames;
	step.seconds = s.seconds;
	return step;
}

}  // namespace obvr::vr
