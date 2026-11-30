#pragma once

// SteamVR's keyboard closed by the runtime over a menu that would open it by
// itself (vr::StepKeyboardSession, docs/flicker-inventory.md KEY-1): said the
// frame it closed, the first several times; and its cover by another menu
// (KEY-3). Split out of camera/CameraHook.cpp, which reaches vr/VrKeyboard.h
// through this.

#include "core/Types.h"
#include "vr/VrKeyboard.h"

namespace obvr::vr {
class OpenVRBackend;
}

namespace obvr::camera {

void SayKeyboardShut(vr::KeyboardSession& session, UInt32 topMenuId);

// Whether the keyboard's menu is still in the menu stack (under another one
// when it is not on top), for vr::StepKeyboardSession's cover.
bool KeyboardMenuInStack(UInt32 menuId);

// The session's Cover and Drop (docs/flicker-inventory.md KEY-3): covered by
// another menu, SteamVR's keyboard is hidden and the typed keys are kept;
// its menu gone while covered, the kept keys go. Said the first several times.
void CarryKeyboardCover(vr::KeyboardStep step, vr::OpenVRBackend& backend, vr::KeyTapQueue& taps, UInt32 menuId,
                        UInt32 topMenuId);

}  // namespace obvr::camera
