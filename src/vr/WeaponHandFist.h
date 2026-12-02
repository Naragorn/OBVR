#pragma once

// The weapon hand's fist for one frame of the hand mode (vr::StepFist): its
// input gathered from the frame. Pure; covered by swim_quiet_test.

#include "vr/Fist.h"
#include "vr/FingersRead.h"
#include "vr/HandModeFrame.h"

namespace obvr::vr {

// `rightClaimed`: the weapon hand's grip the holster's (from the last frame:
// the holster steps later, and a fist has to hold a quarter second).
// `swims`: the hand holds the water (vr/SwimQuiet.h) - the fist is followed,
// so a hand still closed as the player climbs out raises nothing, but it
// readies and puts away nothing meanwhile (StepFist's `allowed`).
inline FistVerdict StepWeaponHandFist(FistState& state, FingersRead& read, const HandModeFrame& f,
                                      bool rightClaimed, bool swims, const FistSettings& settings) {
	FistInput fin;
	fin.allowed = !f.menuMode && f.inWorld && !swims;
	FistFingersOf(fin, f.right);  // the fingers on an Index, the trigger on any other controller
	fin.busy = f.holdingObject || rightClaimed;  // holding something: a fist now is not a fist raised to fight
	fin.equipped = f.equipped;
	fin.seen = f.weaponSeen;
	fin.dt = f.dtSeconds;
	NoteFingerCurls(read, fin.curlValid, fin.curl);
	fin.read = &read;
	return StepFist(state, fin, settings);
}

}  // namespace obvr::vr
