#include "camera/hands/ControllerGripFit.h"

#include <cstdio>

#include "core/AtomicFlag.h"
#include "core/Config.h"
#include "core/Log.h"
#include "game/GripFitLogic.h"
#include "vr/HandInput.h"
#include "vr/OpenVRBackend.h"
#include "vr/OpenVRTypes.h"

namespace obvr::camera::hands {
namespace {

// The grip poses a render model may carry, the one made for it first. A
// Quest's "grip" and "handgrip" are one generic pose; the Index has no
// "openxr_grip" and its "grip" is the fist's middle; the Rift CV1's "grip" is
// its grip button, which game::ControllerGripFromComponent refuses.
constexpr const char* kGripComponents[] = {"openxr_grip", "grip", "handgrip"};
constexpr UInt32 kLookEveryFrames = 90;

struct Slot {
	game::GripAsk ask;
	game::GripFitSlot fit;
	UInt32 lookIn = 0;      // frames until the hand's device is looked up again
	UInt32 linesLeft = 6;   // the log's lines about this hand taking a grip
	game::GripFitState state = game::GripFitState::Unknown;
	AtomicFlag onGrip;      // the state for the menus' thread: on the grip,
	AtomicFlag without;     // settled without it, or neither yet
};

// The state handed to the menus' thread, the new flag raised before the old
// one falls: a reader between the two sees "on the grip", never a hand
// without a fit that has one.
void Publish(Slot& slot, game::GripFitState state) {
	if (state == slot.state) {
		return;
	}
	slot.state = state;
	if (state == game::GripFitState::Without) {
		slot.without.Set(true);
		slot.onGrip.Set(false);
		return;
	}
	slot.onGrip.Set(state == game::GripFitState::OnGrip);
	slot.without.Set(false);
}

Slot& SlotOf(bool right) {
	static Slot s_slots[2];
	return s_slots[right ? 0 : 1];
}

game::HandFitValues FitOf(const vr::HandSettings& hands, bool right) {
	game::HandFitValues fit;
	fit.roll = right ? hands.rightHandRoll : hands.leftHandRoll;
	fit.pitch = right ? hands.rightHandPitch : hands.leftHandPitch;
	fit.yaw = right ? hands.rightHandYaw : hands.leftHandYaw;
	fit.grip = right ? NiPoint3{hands.rightHandGripX, hands.rightHandGripY, hands.rightHandGripZ}
	                 : NiPoint3{hands.leftHandGripX, hands.leftHandGripY, hands.leftHandGripZ};
	return fit;
}

void SetFit(vr::HandSettings& hands, bool right, const game::HandFitValues& fit) {
	(right ? hands.rightHandRoll : hands.leftHandRoll) = fit.roll;
	(right ? hands.rightHandPitch : hands.leftHandPitch) = fit.pitch;
	(right ? hands.rightHandYaw : hands.leftHandYaw) = fit.yaw;
	(right ? hands.rightHandGripX : hands.leftHandGripX) = fit.grip.x;
	(right ? hands.rightHandGripY : hands.leftHandGripY) = fit.grip.y;
	(right ? hands.rightHandGripZ : hands.leftHandGripZ) = fit.grip.z;
}

// All six keys of a hand into the INI: a row stepped saved one of them.
bool SaveFit(bool right, const game::HandFitValues& fit) {
	const float values[] = {fit.roll, fit.pitch, fit.yaw, fit.grip.x, fit.grip.y, fit.grip.z};
	const char* const suffixes[] = {"HandRoll", "HandPitch", "HandYaw", "HandGripX", "HandGripY", "HandGripZ"};
	bool saved = true;
	for (UInt32 i = 0; i < 6; ++i) {
		char key[32];
		char value[32];
		std::snprintf(key, sizeof(key), "%s%s", right ? "Right" : "Left", suffixes[i]);
		std::snprintf(value, sizeof(value), "%.4f", static_cast<double>(values[i]));
		saved = SaveSetting("Hands", key, value) && saved;
	}
	return saved;
}

// The controller that plays this hand asked for its grip; the fit it asks for
// kept in the slot.
game::GripAnswer AskController(const vr::OpenVRBackend& backend, bool right, bool rolesSwapped,
                               const NiPoint3& sharedGripMetres, Slot& slot) {
	const char* const side = right ? "right" : "left";
	char model[128] = "";
	if (!backend.HandRenderModelName(vr::HandDeviceForRole(right, rolesSwapped), model, sizeof(model))) {
		return game::GripAnswer::NoModel;
	}
	for (const char* const component : kGripComponents) {
		vr::openvr::RenderModelComponentState state{};
		game::ControllerGrip grip;
		if (!backend.RenderModelComponent(model, component, state) ||
		    !game::ControllerGripFromComponent(state.trackingToComponentLocal.m, state.properties, grip)) {
			continue;
		}
		const game::HandFitValues fit = game::HandFitFromGrip(grip, !right, rolesSwapped, sharedGripMetres);
		if (!game::FitReadsLikeAHand(fit.grip, fit.roll, fit.pitch, fit.yaw)) {
			continue;
		}
		slot.fit.known = true;
		slot.fit.fit = fit;
		OBVR_LOG("Hands: the %s hand's controller \"%s\" has its grip in \"%s\" - the fist's axis %.3f %.3f %.3f, its "
		         "middle %.3f %.3f %.3f m (x right, y forward, z up); the fit that lays a sword into it: roll %.1f, "
		         "pitch %.1f, yaw %.1f degrees, grip %.3f/%.3f/%.3f m",
		         side, model, component, static_cast<double>(grip.axes.data[0][1]),
		         static_cast<double>(grip.axes.data[1][1]), static_cast<double>(grip.axes.data[2][1]),
		         static_cast<double>(grip.originMetres.x), static_cast<double>(grip.originMetres.y),
		         static_cast<double>(grip.originMetres.z), static_cast<double>(fit.roll),
		         static_cast<double>(fit.pitch), static_cast<double>(fit.yaw), static_cast<double>(fit.grip.x),
		         static_cast<double>(fit.grip.y), static_cast<double>(fit.grip.z));
		return game::GripAnswer::Found;
	}
	slot.fit.known = false;
	OBVR_LOG("Hands: the %s hand's controller \"%s\" has no grip pose OBVR can use (openxr_grip, grip, handgrip) - a "
	         "hand without a fit of its own keeps the built-in one",
	         side, model);
	return game::GripAnswer::NoComponent;
}

void StepSlot(const vr::OpenVRBackend& backend, bool right, bool handValid, bool rolesSwapped,
              vr::HandSettings& hands, const vr::HandSettings& builtIn) {
	Slot& slot = SlotOf(right);
	UInt32 device = slot.ask.device;
	if (slot.lookIn > 0) {
		--slot.lookIn;
	}
	if (handValid && (slot.lookIn == 0 || rolesSwapped != slot.ask.rolesSwapped)) {
		device = backend.HandDeviceIndex(vr::HandDeviceForRole(right, rolesSwapped));
		slot.lookIn = kLookEveryFrames;
	}
	if (game::GripAskDue(slot.ask, device, rolesSwapped)) {
		const NiPoint3 shared{0.0f, hands.handGripForwardMetres, hands.handGripUpMetres};
		const game::GripAnswer answer = AskController(backend, right, rolesSwapped, shared, slot);
		if (game::NoteGripAnswer(slot.ask, answer) && answer == game::GripAnswer::NoModel) {
			OBVR_LOG("Hands: SteamVR did not name the %s hand's controller model in %u tries - a hand without a fit "
			         "of its own keeps the built-in one",
			         right ? "right" : "left", game::kGripAskTries);
		}
	}
	const game::HandFitValues live = FitOf(hands, right);
	switch (game::StepGripFit(slot.fit, live, FitOf(builtIn, right))) {
	case game::GripFitAction::Apply:
		SetFit(hands, right, slot.fit.fit);
		if (slot.linesLeft > 0) {
			--slot.linesLeft;
			OBVR_LOG("Hands: the %s hand has no fit of its own and takes its controller's grip - roll %.1f, pitch "
			         "%.1f, yaw %.1f degrees, grip %.3f/%.3f/%.3f m (not saved: the INI keeps the built-in values)",
			         right ? "right" : "left", static_cast<double>(slot.fit.fit.roll),
			         static_cast<double>(slot.fit.fit.pitch), static_cast<double>(slot.fit.fit.yaw),
			         static_cast<double>(slot.fit.fit.grip.x), static_cast<double>(slot.fit.fit.grip.y),
			         static_cast<double>(slot.fit.fit.grip.z));
		}
		break;
	case game::GripFitAction::SaveOwn:
		OBVR_LOG("Hands: the %s hand's fit was changed from its controller's grip by hand - all six values are "
		         "the player's now%s",
		         right ? "right" : "left", SaveFit(right, live) ? ", saved" : " - COULD NOT SAVE the INI");
		break;
	case game::GripFitAction::None:
		break;
	}
	Publish(slot, game::GripFitStateOf(slot.ask, slot.fit));
}

}  // namespace

const vr::HandSettings& HandsOnControllerGrip(const vr::OpenVRBackend& backend, const vr::HandModeResult& hand,
                                              bool rolesSwapped) {
	static const vr::HandSettings s_builtIn;
	vr::HandSettings& hands = GetConfig().hands;
	StepSlot(backend, true, hand.rightHandValid, rolesSwapped, hands, s_builtIn);
	StepSlot(backend, false, hand.leftHandValid, rolesSwapped, hands, s_builtIn);
	return hands;
}

game::GripFitState HandGripFitState(bool right) {
	const Slot& slot = SlotOf(right);
	if (slot.onGrip.Get()) {
		return game::GripFitState::OnGrip;
	}
	return slot.without.Get() ? game::GripFitState::Without : game::GripFitState::Unknown;
}

}  // namespace obvr::camera::hands
