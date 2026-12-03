#pragma once

// The stand-in runtime's controllers, for runs about what OBVR reads from a
// controller itself - today the grip pose of its render model, which a hand
// nobody fitted is laid into (src/game/GripFitLogic.h).
//
// Off unless the game's environment names a pair: OBVR_MOCK_CONTROLLERS=index
// or =quest (hand-script-run.py --env OBVR_MOCK_CONTROLLERS=index), or =bare
// for a pair whose render model has no grip pose at all. Then the
// two hand roles have devices (1 the left, 2 the right) and each device a
// render model name, as SteamVR gives them. The devices stay unconnected, with
// no pose and no buttons: the hands of a run are the hand script's, as ever.
//
// The render models' grip components are SteamVR's own answers
// (IVRRenderModels_006 GetComponentState, mTrackingToComponentLocal, client
// 2.19.6, 2026-12-03); they are known by the model's name whatever pair is
// held, as SteamVR's are.

#include <cstring>

#include "MockRuntime.h"

namespace obvr::mockvr {

enum class ControllerSet {
	None,
	Index,
	Quest,
	Bare,  // a model SteamVR has no components for
};

constexpr UInt32 kLeftControllerDevice = 1;
constexpr UInt32 kRightControllerDevice = 2;
constexpr UInt32 kComponentStaticVisible = 3;  // VRComponentProperty_IsStatic | IsVisible

// OBVR_MOCK_CONTROLLERS: "index", "quest" or "bare", any case; anything else is none.
inline ControllerSet ControllersByName(const char* name) {
	if (name == nullptr) {
		return ControllerSet::None;
	}
	if (SameNoCase(name, "index")) {
		return ControllerSet::Index;
	}
	if (SameNoCase(name, "quest")) {
		return ControllerSet::Quest;
	}
	if (SameNoCase(name, "bare")) {
		return ControllerSet::Bare;
	}
	return ControllerSet::None;
}

// GetTrackedDeviceIndexForControllerRole.
inline UInt32 ControllerDeviceForRole(ControllerSet set, int role) {
	if (set == ControllerSet::None) {
		return openvr::kTrackedDeviceIndexInvalid;
	}
	if (role == openvr::kControllerRoleLeftHand) {
		return kLeftControllerDevice;
	}
	if (role == openvr::kControllerRoleRightHand) {
		return kRightControllerDevice;
	}
	return openvr::kTrackedDeviceIndexInvalid;
}

// Prop_RenderModelName_String of a device, or nullptr for one that is no
// controller of the pair.
inline const char* ControllerModel(ControllerSet set, UInt32 device) {
	if (device != kLeftControllerDevice && device != kRightControllerDevice) {
		return nullptr;
	}
	const bool right = device == kRightControllerDevice;
	switch (set) {
	case ControllerSet::Index:
		return right ? "{indexcontroller}valve_controller_knu_1_0_right" : "{indexcontroller}valve_controller_knu_1_0_left";
	case ControllerSet::Quest:
		return right ? "oculus_quest2_controller_right" : "oculus_quest2_controller_left";
	case ControllerSet::Bare:
		return right ? "obvr_stand_in_bare_right" : "obvr_stand_in_bare_left";
	case ControllerSet::None:
		break;
	}
	return nullptr;
}

// A text property answered as OpenVR does (StringProperty's way).
inline UInt32 TextProperty(const char* text, char* value, UInt32 capacity, int* error) {
	const UInt32 needed = static_cast<UInt32>(std::strlen(text)) + 1;
	if (value == nullptr || capacity < needed) {
		SetError(error, kPropErrorBufferTooSmall);
		return needed;
	}
	std::memcpy(value, text, needed);
	SetError(error, kPropErrorSuccess);
	return needed;
}

// IVRRenderModels::GetComponentState for the grip poses of the four models:
// the tracking-to-component-local transform (the render model one the same -
// these parts do not move) and the properties. False for any other model or
// component, as SteamVR answers for one it does not have.
inline bool ControllerComponent(const char* model, const char* component, openvr::RenderModelComponentState* out) {
	struct Row {
		const char* model;
		const char* component;
		float m[3][4];
	};
	static const Row rows[] = {
		{"{indexcontroller}valve_controller_knu_1_0_right", "grip",
		 {{0.99933f, 0.01469f, 0.03344f, 0.0f}, {-0.00528f, 0.96407f, -0.26560f, -0.015f}, {-0.03614f, 0.26525f, 0.96350f, 0.13f}}},
		{"{indexcontroller}valve_controller_knu_1_0_right", "handgrip",
		 {{0.99933f, 0.01469f, 0.03344f, 0.00385f}, {-0.00528f, 0.96407f, -0.26560f, 0.00372f}, {-0.03614f, 0.26525f, 0.96350f, 0.07595f}}},
		{"{indexcontroller}valve_controller_knu_1_0_left", "grip",
		 {{0.99933f, -0.01469f, -0.03344f, 0.0f}, {0.00528f, 0.96407f, -0.26560f, -0.015f}, {0.03614f, 0.26525f, 0.96350f, 0.13f}}},
		{"{indexcontroller}valve_controller_knu_1_0_left", "handgrip",
		 {{0.99933f, -0.01469f, -0.03344f, -0.00385f}, {0.00528f, 0.96407f, -0.26560f, 0.00372f}, {0.03614f, 0.26525f, 0.96350f, 0.07595f}}},
		{"oculus_quest2_controller_right", "openxr_grip",
		 {{1.0f, 0.0f, 0.0f, -0.007f}, {0.0f, 0.93606f, -0.35184f, -0.00183f}, {0.0f, 0.35184f, 0.93606f, 0.10195f}}},
		{"oculus_quest2_controller_right", "grip",
		 {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.99614f, -0.08780f, 0.003f}, {0.0f, 0.08780f, 0.99614f, 0.097f}}},
		{"oculus_quest2_controller_right", "handgrip",
		 {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.99614f, -0.08780f, 0.003f}, {0.0f, 0.08780f, 0.99614f, 0.097f}}},
		{"oculus_quest2_controller_left", "openxr_grip",
		 {{1.0f, 0.0f, 0.0f, 0.007f}, {0.0f, 0.93606f, -0.35184f, -0.00183f}, {0.0f, 0.35184f, 0.93606f, 0.10195f}}},
		{"oculus_quest2_controller_left", "grip",
		 {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.99614f, -0.08780f, 0.003f}, {0.0f, 0.08780f, 0.99614f, 0.097f}}},
		{"oculus_quest2_controller_left", "handgrip",
		 {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.99614f, -0.08780f, 0.003f}, {0.0f, 0.08780f, 0.99614f, 0.097f}}},
	};
	if (model == nullptr || component == nullptr || out == nullptr) {
		return false;
	}
	for (const Row& row : rows) {
		if (std::strcmp(row.model, model) != 0 || std::strcmp(row.component, component) != 0) {
			continue;
		}
		std::memcpy(out->trackingToComponentRenderModel.m, row.m, sizeof(row.m));
		std::memcpy(out->trackingToComponentLocal.m, row.m, sizeof(row.m));
		out->properties = kComponentStaticVisible;
		return true;
	}
	return false;
}

}  // namespace obvr::mockvr
