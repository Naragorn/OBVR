#pragma once

// SteamVR's keyboard closed by the runtime over a menu that would open it by
// itself (vr::StepKeyboardSession, docs/flicker-inventory.md KEY-1): said the
// frame it closed, the first several times. Split out of camera/CameraHook.cpp,
// which reaches vr/VrKeyboard.h through this.

#include "core/Types.h"
#include "vr/VrKeyboard.h"

namespace obvr::camera {

void SayKeyboardShut(vr::KeyboardSession& session, UInt32 topMenuId);

}  // namespace obvr::camera
