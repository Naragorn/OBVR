#include "camera/hands/Reins.h"

#include "core/Log.h"
#include "game/AnalogWalk.h"
#include "game/HorseTurn.h"
#include "game/PlayerAim.h"
#include "game/PlayerTeleport.h"
#include "game/ReinsDrawn.h"
#include "test/HandScriptRuntime.h"
#include "vr/AnalogWalkLogic.h"
#include "vr/HeadOffset.h"
#include "vr/ReinsDrawn.h"

namespace obvr::camera::hands {

namespace {

constexpr float kDegrees = 57.2957795f;

// A hand for the reins: its place from the head and from the anchor, both
// turned into the horse's axes. The pose is tracking space; the head's
// rotation takes it into the head's frame, the camera's into the world.
vr::ReinsHand HandNow(const vr::HandPose& pose, bool grip, const vr::Quaternion& headRotation, const NiPoint3& headAt,
                      const NiPoint3& anchor, const NiMatrix33& camera, float heading) {
	vr::ReinsHand h;
	h.tracked = pose.valid;
	h.grip = grip;
	h.trigger = pose.trigger;
	if (pose.valid) {
		h.fromHead = vr::ReinsHorseAxes(camera * vr::OffsetFromPose(headRotation, pose.position, headAt, 1.0f), heading);
		h.at = vr::ReinsHorseAxes(camera * vr::OffsetFromPose(headRotation, pose.position, anchor, 1.0f), heading);
	}
	return h;
}

void Buzz(const HandStep& step, bool rightRole, bool rolesSwapped, float seconds, float frequency, float amplitude) {
	step.backend.Pulse(vr::HandDeviceForRole(rightRole, rolesSwapped), seconds, frequency, amplitude);
}

void Say(ReinsRideState& state, const char* what, const vr::ReinsVerdict& v) {
	if (state.lines > 0) {
		--state.lines;
		OBVR_LOG("Reins: %s - the gait %s at pace %.2f (effort %.2f), steer %+.2f, the pull %.2f m", what,
		         vr::ReinsGaitName(v.gait), static_cast<double>(v.pace), static_cast<double>(v.effort),
		         static_cast<double>(v.steer), static_cast<double>(v.pull));
	}
}

void LogEvents(ReinsRideState& state, const vr::ReinsVerdict& v, bool riding) {
	if (riding != state.wasRiding && state.lines > 0) {
		--state.lines;
		OBVR_LOG("Reins: %s", riding ? "on a horse - a grip closed in front of the rider takes a rein"
		                             : "off the horse - the reins are forgotten");
	}
	const char* const took[2] = {"the right hand took a rein", "the left hand took a rein"};
	const char* const letGo[2] = {"the right hand let its rein go", "the left hand let its rein go"};
	for (int i = 0; i < 2; ++i) {
		if (v.tookNow[i]) {
			++state.taken;
			Say(state, took[i], v);
		}
		if (v.letGoNow[i] && riding) {
			Say(state, letGo[i], v);
		}
	}
	state.moving = v.gait != vr::ReinsGait::Stand;
	state.flicks += v.spurNow && v.spurSpeed > 0.0f ? 1 : 0;
	state.pulls += (v.slowedNow || (v.stoppedNow && v.holding)) ? 1 : 0;
	if (v.spurNow) {
		Say(state, v.spurSpeed > 0.0f ? "spurred on by a flick" : "spurred on by the trigger", v);
		if (v.spurSpeed > 0.0f && state.lines > 0) {
			--state.lines;
			OBVR_LOG("Reins: the flick fell at %.2f m/s at its fastest", static_cast<double>(v.spurSpeed));
		}
	}
	if (v.slowedNow) {
		Say(state, "the reins drawn back, the gallop down to a walk", v);
	}
	if (v.stoppedNow) {
		Say(state, v.holding ? "the reins drawn back, the horse stands" : "the reins let go, the horse stands", v);
	}
	if (v.back != state.wasBacking) {
		Say(state, v.back ? "the reins drawn back at a stand, the horse backs" : "the backing ends", v);
	}
}

void LogAtMark(ReinsRideState& state, const vr::ReinsVerdict& v, const vr::ReinsInput& in, bool riding, float heading,
               const NiPoint3& horseAt, const vr::HandControlsWanted& controls) {
	if (!test::HandScriptMarkedThisFrame()) {
		return;
	}
	const bool right = state.reins.hand[0].holding;
	const bool left = state.reins.hand[1].holding;
	OBVR_LOG("Reins: at the mark - %s, %s, the gait %s at pace %.2f (effort %.2f), steer %+.2f (the turn's share %.2f), "
	         "the pull %.2f m, the keys "
	         "%s%s%s%s%s, the horse at %.1f %.1f %.1f heading %.1f degrees, %u turns of %+.1f degrees handed on since "
	         "the last mark, the hands from the head %.2f %.2f %.2f and %.2f %.2f %.2f",
	         riding ? "riding" : "not riding",
	         right && left ? "both hands on the reins" : right ? "the right hand on the reins"
	                                                   : left  ? "the left hand on the reins"
	                                                           : "no hand on the reins",
	         vr::ReinsGaitName(v.gait), static_cast<double>(v.pace), static_cast<double>(v.effort),
	         static_cast<double>(v.steer), static_cast<double>(v.turnShare),
	         static_cast<double>(v.pull), controls.move.forward ? "forward " : "", controls.move.back ? "back " : "",
	         controls.move.left ? "left " : "", controls.move.right ? "right " : "", controls.run ? "run" : "",
	         static_cast<double>(horseAt.x), static_cast<double>(horseAt.y), static_cast<double>(horseAt.z),
	         static_cast<double>(heading * kDegrees), state.turnsSinceMark,
	         static_cast<double>(state.turnedSinceMark * kDegrees), static_cast<double>(in.hand[0].fromHead.x),
	         static_cast<double>(in.hand[0].fromHead.y), static_cast<double>(in.hand[0].fromHead.z),
	         static_cast<double>(in.hand[1].fromHead.x), static_cast<double>(in.hand[1].fromHead.y),
	         static_cast<double>(in.hand[1].fromHead.z));
	state.turnsSinceMark = 0;
	state.turnedSinceMark = 0.0f;
}

}  // namespace

void StepReins(ReinsRideState& state, const HandStep& step, const HandShared& shared, const vr::HandModeFrame& frame,
               bool flying, bool rolesSwapped, vr::HandControlsWanted& controls) {
	const vr::ReinsSettings& settings = step.config.reins;
	const UInt32 horse = settings.enabled ? game::PlayerMountedHorse() : 0;
	float heading = 0.0f;
	NiPoint3 horseAt{0.0f, 0.0f, 0.0f};
	vr::Quaternion headRotation = vr::Quaternion::Identity();
	NiPoint3 headAt{0.0f, 0.0f, 0.0f};
	vr::ReinsGate gate;
	gate.fullVr = step.active;
	gate.inWorld = game::PlayerInWorld();
	// On a horse whose heading reads, with the view and the head known: else the hands have no place on it.
	gate.riding = horse != 0 && game::ReadActorPlacement(horse, heading, horseAt) && shared.cyclopeanCameraValid &&
	              step.backend.ReadHeadPose(headRotation, headAt);
	gate.menuUp = step.menuIsUp;
	gate.flyCam = flying;
	vr::ReinsInput in;
	in.riding = vr::ReinsRiding(gate);
	if (in.riding) {
		game::InstallHorseTurn();
	}
	in.live = vr::ReinsLive(gate);
	in.dt = step.dt;
	if (in.riding) {
		// The anchor: where the head was in the room when the first rein was
		// taken. The hands are measured from it, so the head's leaning is no
		// pull, and the view's turn with the horse swings them about a point an
		// arm's length away, not about the room's origin.
		if (!state.reins.hand[0].holding && !state.reins.hand[1].holding) {
			state.anchor = headAt;
		}
		const NiMatrix33& camera = shared.cyclopeanCamera.rot;
		in.hand[0] = HandNow(frame.right, shared.hand.rightHold, headRotation, headAt, state.anchor, camera, heading);
		in.hand[1] = HandNow(frame.left, shared.hand.leftHold, headRotation, headAt, state.anchor, camera, heading);
	} else {
		// Off the horse (or the setting off) the grips and triggers still
		// count: StepReins' Forget keeps them, so a grip held into the mount or
		// through the setting switched on is no fresh close and takes nothing.
		// Left empty, every held grip read as closed anew on the first frame
		// (reins-drawn.txt, 20261206-093645: both hands took a rein at "on").
		in.hand[0].grip = shared.hand.rightHold;
		in.hand[0].trigger = frame.right.trigger;
		in.hand[1].grip = shared.hand.leftHold;
		in.hand[1].trigger = frame.left.trigger;
	}
	const vr::ReinsVerdict v = vr::StepReins(state.reins, settings, in);
	// With the reins on they ride alone (Nadi, 2026-12-09: reins or stick, the other off): on a horse the stick's
	// keys are not handed on, the reins' are; the pace goes to the game's pace factor (game/AnalogWalk.h).
	if (settings.enabled && in.riding && !flying) {
		controls.move.forward = v.forward;
		controls.move.back = v.back;
		controls.move.left = v.left;
		controls.move.right = v.right;
		controls.run = vr::AnalogRunKey(v.run, game::PlayerAlwaysRuns());
	}
	game::SetRidingPace(settings.enabled && in.live, v.pace);
	game::SetHorseTurnShare(v.left || v.right ? v.turnShare : 1.0f);
	float turned = 0.0f;
	state.turnsSinceMark += game::TakeHorseTurns(turned);
	state.turnedSinceMark += turned;
	for (int i = 0; i < 2; ++i) {
		if (v.pulse > 0.0f && state.reins.hand[i].holding && in.hand[i].tracked) {
			Buzz(step, i == 0, rolesSwapped, 0.065f, 105.0f, v.pulse);
		}
		if (v.tookNow[i]) {
			Buzz(step, i == 0, rolesSwapped, 0.02f, 160.0f, 0.35f);
		}
		if (state.reins.hand[i].holding && v.spurNow) {
			Buzz(step, i == 0, rolesSwapped, 0.06f, 80.0f, 0.6f);
		}
		if (state.reins.hand[i].holding && (v.slowedNow || v.stoppedNow)) {
			Buzz(step, i == 0, rolesSwapped, 0.04f, 60.0f, 0.3f);
		}
	}
	LogEvents(state, v, in.riding);
	LogAtMark(state, v, in, in.riding, heading, horseAt, controls);
	state.wasRiding = in.riding;
	state.wasBacking = v.back;
}

void ReleaseReins(ReinsRideState& state) {
	if (state.wasRiding || state.reins.hand[0].holding || state.reins.hand[1].holding) {
		state.reins = vr::ReinsState{};
		state.wasRiding = false;
		state.wasBacking = false;
	}
	game::SetHorseTurnShare(1.0f);
}

void DrawReins(const ReinsRideState& state, const Config& config, bool rolesSwapped, float dt) {
	game::ReinsDrawnInput in;
	in.enabled = config.reins.enabled;
	in.riding = state.wasRiding;
	in.holds[0] = state.reins.hand[0].holding;
	in.holds[1] = state.reins.hand[1].holding;
	in.rolesSwapped = rolesSwapped;
	in.unitsPerMetre = config.tracker.unitsPerMetre;
	in.tension = state.reins.tension;
	in.lengthUnits = vr::ReinsLengthUnits(config.reins.lengthMetres, in.unitsPerMetre);
	in.dt = dt;
	game::StepReinsDrawn(in);
}

}  // namespace obvr::camera::hands
