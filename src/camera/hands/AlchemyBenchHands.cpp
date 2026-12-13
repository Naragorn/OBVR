#include "camera/hands/AlchemyBenchHands.h"

#include "camera/ViewFade.h"
#include "camera/hands/Alchemy.h"
#include "core/Log.h"
#include "game/AlchemyBench.h"
#include "game/AlchemyProbe.h"
#include "game/MenuMode.h"
#include "game/MenuPause.h"
#include "game/MenuType.h"
#include "game/TakeItem.h"
#include "test/HandScriptRuntime.h"
#include "vr/HandInput.h"

namespace obvr::camera::hands {

namespace {

game::AlchemyBenchHand HandOf(const HandShared& shared, const vr::HandPose& pose, bool left, bool valid,
                              const InventoryHold& hold) {
	const vr::HandModeResult& hand = shared.hand;
	game::AlchemyBenchHand h;
	h.valid = valid && pose.valid && shared.cyclopeanCameraValid;
	h.pos = shared.cyclopeanCamera.pos +
	        shared.cyclopeanCamera.rot * (left ? hand.leftHandOffsetUnits : hand.rightHandOffsetUnits);
	h.rot = shared.cyclopeanCamera.rot * (left ? hand.leftHandRotation : hand.rightHandRotation);
	h.grip = pose.valid && vr::GripDown(pose.buttonsPressed);
	h.busy = (hold.ref != 0 && hold.left == left) || (game::GrabbedRef() != 0 && hand.grabWithLeftHand == left);
	return h;
}

// A refusal's second beat, this long after the first (G).
constexpr float kSecondBeatSeconds = 0.09f;

float (&SecondBeatIn())[2] {
	static float s_in[2] = {-1.0f, -1.0f};
	return s_in;
}

void Pulse(const HandStep& step, bool rightRole, bool rolesSwapped, float amplitude, float seconds) {
	step.backend.Pulse(vr::HandDeviceForRole(rightRole, rolesSwapped), seconds, 160.0f, amplitude);
}

}  // namespace

void StepAlchemyBenchHands(const HandStep& step, const HandShared& shared, const vr::HandModeFrame& frame,
                           const AlchemyBenchLinks& links) {
	game::ProbeAlchemyAtMark(test::HandScriptMarkName());
	const Config& config = step.config;
	vr::HandModeResult& hand = shared.hand;
	game::AlchemyBenchFrame f;
	f.dt = step.dt;
	f.enabled = config.alchemyBench && step.active && !links.fitting;
	f.inWorld = frame.inWorld;
	f.menuUp = step.menuIsUp;
	f.cameraValid = shared.cyclopeanCameraValid;
	f.viewBlack = ViewFadeNow() >= 0.99f;
	f.loading = game::LoadingThreadActive() || (game::IsMenuMode() && game::TopVisibleMenu() == game::kMenuIdLoading);
	f.eyes = shared.cyclopeanCamera.pos;
	f.eyesRot = shared.cyclopeanCamera.rot;
	f.hand[0] = HandOf(shared, frame.right, false, hand.rightHandValid, links.inventoryHold);
	f.hand[1] = HandOf(shared, frame.left, true, hand.leftHandValid, links.inventoryHold);
	f.unitsPerMetre = config.tracker.unitsPerMetre;
	f.mark = step.scriptMarked ? test::HandScriptMarkName() : nullptr;
	f.placeAtMark = config.alchemyBenchPlace;
	f.traceFrames = config.alchemyBenchTrace;
	f.forgetTaken = links.forgetTaken;
	game::AlchemyBenchOut out;
	game::StepAlchemyBench(f, out);
	// The card over the mortar (camera/hands/Alchemy.h) after the bench: it
	// reads this frame's view, never the one before (no frame of a stale card).
	StepAlchemy(step, shared, frame);
	// A claimed grip is the bench's: the engine's grab does not take the mortar up.
	for (int i = 0; i < 2; ++i) {
		if (out.claim[i] && hand.grabWanted && hand.grabWithLeftHand == (i == 1)) {
			hand.grabWanted = false;
		}
		if (out.buzz[i] > 0.0f) {
			Pulse(step, i == 0, links.rolesSwapped, out.buzz[i], out.buzzSeconds[i]);
		}
		if (out.doubleBuzz[i]) {
			Pulse(step, i == 0, links.rolesSwapped, 0.6f, 0.03f);
			SecondBeatIn()[i] = kSecondBeatSeconds;
		} else if (SecondBeatIn()[i] >= 0.0f) {
			SecondBeatIn()[i] -= step.dt;
			if (SecondBeatIn()[i] < 0.0f) {
				Pulse(step, i == 0, links.rolesSwapped, 0.6f, 0.03f);
			}
		}
	}
	if (out.dropIntoHand != 0) {
		links.inventoryHold = InventoryHold{};
		links.inventoryHold.ref = out.dropIntoHand;
		links.inventoryHold.left = out.dropHand == 1;
	}
}

}  // namespace obvr::camera::hands
