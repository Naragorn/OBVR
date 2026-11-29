#include "camera/hands/HandDropout.h"

#include "core/Log.h"
#include "vr/HandDropoutLogic.h"

namespace obvr::camera::hands {

namespace {

struct Dropouts {
	vr::HandDropoutState hand[2];  // the right, the left
	UInt32 linesLeft = 40;
	UInt32 losses[2] = {0, 0};
};

Dropouts& State() {
	static Dropouts d;
	return d;
}

// Each loss once it ends, and each hold let go: what the next headset run
// measures the hold against (kHandDropoutHoldSeconds is an estimate).
void Say(int side, const vr::HandDropoutStep& step, Dropouts& d) {
	if (step.event != vr::HandDropoutEvent::Back && step.event != vr::HandDropoutEvent::LetGo) {
		return;
	}
	if (step.event == vr::HandDropoutEvent::Back) {
		++d.losses[side];
	}
	if (d.linesLeft == 0) {
		return;
	}
	--d.linesLeft;
	const char* const name = side == 0 ? "right" : "left";
	if (step.event == vr::HandDropoutEvent::LetGo) {
		OBVR_LOG("Hands: the %s controller still lost after %u frames (%.0f ms) - its pose held that long, let go "
		         "now: the hand untracked until it is back",
		         name, step.frames, static_cast<double>(step.seconds) * 1000.0);
		return;
	}
	OBVR_LOG("Hands: the %s controller lost for %u frame(s) (%.0f ms) and back - %s (loss %u of the session)", name,
	         step.frames, static_cast<double>(step.seconds) * 1000.0,
	         step.heldThrough ? "held at its last pose all through" : "held, then let go", d.losses[side]);
}

}  // namespace

void HoldDroppedHands(vr::HandModeFrame& frame, float dtSeconds) {
	Dropouts& d = State();
	Say(0, vr::StepHandDropout(d.hand[0], frame.right, dtSeconds), d);
	Say(1, vr::StepHandDropout(d.hand[1], frame.left, dtSeconds), d);
}

}  // namespace obvr::camera::hands
