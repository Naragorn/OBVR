#pragma once

#include "core/Types.h"

namespace obvr::game {

// The name of what a hand holds, in the game's own info element
// (game/HeldNameLogic.h): the world pick's call of the info update at
// 0x00580B60 goes through OBVR, which gives it the held thing while a hand
// holds one ([HandHud] HeldName, Full VR). Logged once; false and vanilla
// when the call's bytes are not the ones read from 1.2.0.416.
bool InstallHeldNameHook();

// What the last info call was given for a hold - the held thing, or the
// thing just let go of during its grace - 0 when it was given the pick's
// own. For the Target row (camera/HeldNameRowStep.h).
UInt32 HeldNameGiven();

}  // namespace obvr::game
