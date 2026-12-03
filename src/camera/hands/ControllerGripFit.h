#pragma once

// A hand nobody fitted takes its controller's own grip (game/GripFitLogic.h).
//
// Asked for where the frame's pins take the hand settings, so a hand's first
// pin is already placed with it: the controller in a hand is asked once for
// the grip pose of its render model (SteamVR's "openxr_grip", else "grip",
// else "handgrip"), and a hand whose six keys are still the built-in ones
// gets the fit that lays a held sword into that grip - in the running
// settings only. The INI keeps the built-in values, so another controller the
// next day gets its own grip, "reset both hands" comes back to the
// controller's, and a fit made by hand (Adjust hands, or a settings row
// stepped) is the player's and stays. A controller without a usable grip pose
// keeps the built-in fit, and only such a hand has the first-fit guide open
// by itself.
//
// Per frame: two counters and twelve compares. SteamVR is asked once per
// controller in a hand, the hand's device looked up every 90th frame.

#include "vr/HandMode.h"

namespace obvr::vr {
class OpenVRBackend;
}
namespace obvr::game {
enum class GripFitState : UInt8;  // game/GripFitLogic.h
}

namespace obvr::camera::hands {

// The hand settings for this frame's pins, each hand on its controller's grip
// where it has no fit of its own.
const vr::HandSettings& HandsOnControllerGrip(const vr::OpenVRBackend& backend, const vr::HandModeResult& hand,
                                              bool rolesSwapped);

// What is known of that hand's fit - in its controller's grip, settled without
// it, or not asked yet - for the first-fit guide (game::HandsCountFitted). Safe
// from the menus' thread.
game::GripFitState HandGripFitState(bool right);

}  // namespace obvr::camera::hands
