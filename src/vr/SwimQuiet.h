#pragma once

// While the player swims with the arms (vr/SwimStroke.h, docs/swimming-spec.md
// "The other gestures in water"), a stroke must not also be read as one of the
// hands' other gestures. Nadi's one run with the strokes (OBVR log of
// 2026-11-28 13:55) showed each of them firing off strokes: a breaststroke's
// start with the grips closed and the hands together was the tablet's unroll
// ("Tablet: both grips closed with the hands together"), the arms against each
// other were the arm-swing run ("Arm swing: running", "AnalogWalk: sprinting -
// the pace factor 1.40"), a closed hand reached for something to grab ("Hands:
// grab - left grip closed, reaching"), and the pull was a melee swing ("Hands:
// a light swing", "a forward power swing").
//
// The rule: a hand that can hold the water (vr::SwimHandBusy says it holds
// nothing and its grip is no holster's) is a swimmer's - its swing detector
// idles, its fist is followed but readies nothing, its grip grabs nothing.
// A hand with something in it keeps its gestures: a drawn weapon still swings
// in water. The run by swung arms is off while swimming, and so is the
// tablet's two-grip unroll (vr::TabletScrollFrame::swimming, read from the
// frame by vr::ScrollFrameOf). Out of water nothing changes. The holsters stay as they are:
// they act on a grip that closes at a place, which a stroke's catch in front of
// the body does not, and a reach to draw a weapon in water is the player's
// (the run's draw followed "the right hand is reaching back" with a fighter
// 7 m off). Pure; covered by swim_quiet_test.

#include "vr/HandModeFrame.h"
#include "vr/SwimStroke.h"

namespace obvr::vr {

struct SwimQuiet {
	bool armSwing = false;          // no run by swung arms (vr/ArmSwing.h)
	bool hand[2] = {false, false};  // the right role's, the left role's: the hand swims
};

// What each hand holds, from the frame the hand mode has: a weapon drawn
// (the fists too), a two-hander or a bow drawn, a torch, a grabbed thing, a
// grip the holster's (last frame's claims). A grabbed thing whose hand is not
// known (the engine's grab, grabHand -1) keeps both hands from swimming here.
inline SwimBusyInput SwimBusyOf(const HandModeFrame& f, bool rightClaimed, bool leftClaimed) {
	SwimBusyInput in;
	in.weaponDrawn = f.weaponSeen == WeaponSeen::Drawn;
	in.twoHanderOrBow = f.equipped == EquippedKind::TwoHand || f.equipped == EquippedKind::Bow;
	in.torchHeld = f.torchHeld;
	in.grabHolds = f.holdingObject || f.grabHand >= 0;
	in.grabWithLeft = f.grabHand == 1;
	const bool unknownGrab = f.holdingObject && f.grabHand < 0;
	in.claimed[0] = rightClaimed || unknownGrab;
	in.claimed[1] = leftClaimed || unknownGrab;
	return in;
}

inline SwimQuiet SwimQuietFor(bool swimArms, const SwimBusyInput& busy) {
	SwimQuiet q;
	if (!swimArms) {
		return q;
	}
	q.armSwing = true;
	q.hand[0] = !SwimHandBusy(busy, false);
	q.hand[1] = !SwimHandBusy(busy, true);
	return q;
}

// Whether the frame's player swims with the arms on: the setting, Full VR's
// hands live in the world with no menu, and the game's swimming state.
inline bool SwimArmsNow(bool strokesOn, bool handsLiveInWorld, bool gameSwimming) {
	return strokesOn && handsLiveInWorld && gameSwimming;
}

}  // namespace obvr::vr
