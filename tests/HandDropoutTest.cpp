// Checks a controller's pose held over a short loss (vr/HandDropoutLogic.h),
// frame by frame at 90 a second: tracked frames passed as read; a loss of a
// frame and of a few held at the last pose, standing still, its buttons kept,
// the hand back on its own pose after; a loss longer than the hold let go once
// and untracked after; a hand never tracked not made up; a time of no number.

#include <cstdio>
#include <limits>

#include "vr/HandDropoutLogic.h"

namespace {

using namespace obvr::vr;
using obvr::NiPoint3;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; }

constexpr float kDt = 1.0f / 90.0f;

HandPose Tracked(float x) {
	HandPose p;
	p.valid = true;
	p.position = NiPoint3{x, 1.0f, -0.3f};
	p.velocity = NiPoint3{0.5f, 0.0f, 0.0f};
	p.angularVelocity = NiPoint3{0.0f, 2.0f, 0.0f};
	p.trigger = 0.8f;
	p.buttonsPressed = 4;
	return p;
}

HandPose Lost() { return HandPose{}; }

void TestShortLoss() {
	std::printf("a loss of three frames\n");
	HandDropoutState s;
	bool everUntracked = false;
	float worstJump = 0.0f;
	float lastX = 0.0f;
	HandDropoutStep step;
	for (int frame = 0; frame < 20; ++frame) {
		const bool lost = frame >= 10 && frame < 13;
		HandPose p = lost ? Lost() : Tracked(0.10f + 0.001f * static_cast<float>(frame));
		step = StepHandDropout(s, p, kDt);
		everUntracked = everUntracked || !p.valid;
		if (frame > 0) {
			const float jump = p.position.x > lastX ? p.position.x - lastX : lastX - p.position.x;
			worstJump = jump > worstJump ? jump : worstJump;
		}
		lastX = p.position.x;
		if (frame == 11) {
			Check(step.event == HandDropoutEvent::Holding && step.frames == 2, "the second lost frame: held, counted");
			Check(Near(p.position.x, 0.109f) && Near(p.trigger, 0.8f) && p.buttonsPressed == 4u,
			      "held at the last tracked pose, its trigger and buttons as they were");
			Check(Near(p.velocity.x, 0.0f) && Near(p.angularVelocity.y, 0.0f), "held still: no velocity");
		}
		if (frame == 13) {
			Check(step.event == HandDropoutEvent::Back && step.frames == 3 && step.heldThrough &&
			          Near(step.seconds, 3.0f * kDt),
			      "back after three frames: the loss said, held all through");
			Check(Near(p.position.x, 0.113f), "back on the controller's own pose");
		}
	}
	Check(!everUntracked, "no frame without the hand");
	Check(worstJump < 0.0051f, "no frame moves the hand more than the controller's own way back");
}

void TestLongLoss() {
	std::printf("a loss longer than the hold\n");
	HandDropoutState s;
	HandPose p = Tracked(0.2f);
	StepHandDropout(s, p, kDt);
	int held = 0;
	int letGo = 0;
	int untracked = 0;
	for (int frame = 0; frame < 90; ++frame) {
		p = Lost();
		const HandDropoutStep step = StepHandDropout(s, p, kDt);
		held += step.event == HandDropoutEvent::Holding ? 1 : 0;
		letGo += step.event == HandDropoutEvent::LetGo ? 1 : 0;
		untracked += p.valid ? 0 : 1;
	}
	Check(held == 45 && letGo == 1, "held for the hold's 45 frames, let go once after");
	Check(untracked == 45, "untracked after the hold, as before");
	p = Tracked(0.3f);
	const HandDropoutStep back = StepHandDropout(s, p, kDt);
	Check(back.event == HandDropoutEvent::Back && back.frames == 90 && !back.heldThrough,
	      "back after a second: the loss said, not held through");
	// Lost again right after: held again from the new pose.
	p = Lost();
	StepHandDropout(s, p, kDt);
	Check(p.valid && Near(p.position.x, 0.3f), "lost again: held at the pose it came back with");
}

void TestNeverTracked() {
	std::printf("a hand never tracked\n");
	HandDropoutState s;
	HandPose p = Lost();
	const HandDropoutStep step = StepHandDropout(s, p, kDt);
	Check(!p.valid && step.event == HandDropoutEvent::None, "nothing to hold: untracked, no hold");
	HandDropoutState t;
	HandPose a = Tracked(0.1f);
	StepHandDropout(t, a, kDt);
	a = Lost();
	StepHandDropout(t, a, std::numeric_limits<float>::quiet_NaN());
	Check(a.valid && Near(t.seconds, 0.0f), "a frame's time of no number: held, no time counted");
}

}  // namespace

int main() {
	TestShortLoss();
	TestLongLoss();
	TestNeverTracked();
	if (g_failures != 0) {
		std::printf("%d failure(s)\n", g_failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
