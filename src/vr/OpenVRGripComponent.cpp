// OpenVRBackend::RenderModelComponent, in a file of its own (OpenVRBackend.cpp
// is held at its length by the size ratchet, tests/function-sizes.txt): a
// part of a controller's render model as SteamVR places it on the device.
// Asked for the grip pose a hand's fit is taken from
// (camera/hands/ControllerGripFit.h) - once per controller, never per frame.

#include "vr/OpenVRBackend.h"
#include "vr/OpenVRTypes.h"

namespace obvr::vr {

bool OpenVRBackend::RenderModelComponent(const char* model, const char* component,
                                         openvr::RenderModelComponentState& out) const {
	if (model == nullptr || component == nullptr || model[0] == '\0') {
		return false;
	}
	openvr::IVRRenderModelsFnTable* const table = RenderModels();
	if (table == nullptr || table->GetComponentState == nullptr) {
		return false;
	}
	// A part that does not move reads the same whatever the buttons do; the
	// state is all zero, as SteamVR was asked on 2026-12-03.
	const openvr::VRControllerState state{};
	const openvr::RenderModelControllerModeState mode{};
	openvr::RenderModelComponentState read{};
	if (!table->GetComponentState(model, component, &state, &mode, &read)) {
		return false;
	}
	out = read;
	return true;
}

}  // namespace obvr::vr
