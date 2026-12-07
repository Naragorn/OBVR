#pragma once

#include "core/Types.h"

namespace obvr::game {

// The ridden horse's animation accumulation kept at one frame's (riding-reins-spec.md section 9.1: Nadi's dismount of
// 2026-12-07 flung the horse about 6350 units and up, the player was put 1.5 cells away and the Loading menu that
// followed never closed).
//
// Measured (horse-dismount-stuck.txt with [Debug] HorseTurnProbe's dismount trace, 2026-12-07 15:02, and the same
// without the hands at 15:07): the horse's AccumRootTranslate (its ActorAnimData +0x18, tes4decomp Animation.cpp
// 3340-3355) grows by the whole of its walk and gallop for as long as it is ridden - 8707 units in that ride - where
// each frame moves it by the growth (movementDelta +0x0C, 6.6 units at a gallop). The engine zeroes the
// accumulation every frame for the rider (Animation.cpp 3271-3275, ZeroGlobalTransform for an actor with a horse in
// the sit states of a ride), not for the horse. On the dismount's third frame, as the dismount's idle starts
// (MiddleHighProcess.cpp 2766-2776, SpecialIdlePlay), the horse's movementDelta came out as the whole 8707 at once,
// and its character controller moved it as far as the ground let it (798 and 865 units in those runs) - with or
// without OBVR's hands and its reins: not theirs.
//
// On every frame of the dismount (from the frame the player's +0x71D comes on, two frames before the idle starts,
// to its end), the horse's accumulation is zeroed with the engine's own ZeroGlobalTransform (0x004728C0, thiscall on
// the Animation: AccumRootTranslate, the accumulation root's transform and its interpolators' accumulated
// transforms), so the idle has nothing piled up to hand out; the horse stands through a dismount. Not on the ride's
// frames: zeroed on every frame of the ride (as the engine does for the rider), the ridden horse barely moved - 195
// units in four seconds of gallop where it went about 1200 (horse-ride-drift.txt, 2026-12-07 15:22) - though that
// version had no jump at the dismount (its largest horse step there 55 units, 15:16). Zeroed on the dismount's first
// frame alone (42e96826), Nadi's two dismounts of 2026-12-07 16:00 still threw the horse about 2700 and 2830 units:
// the pile comes back between that frame and the idle's. Refused, with one log line, when the function's first bytes
// are not the ones read in 1.2.0.416. Call every frame with the horse ridden (0 off it).
void ClearHorseAccumulationAtDismount(UInt32 horse);

}  // namespace obvr::game
