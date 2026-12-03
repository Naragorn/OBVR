#pragma once

// [Debug] HandFitProbe=<frames>: for that many frames after each hand-script
// mark, one log line a frame with how the hands and the drawn weapon lie in
// the controllers' own axes - after every pin of the frame, so what the eyes
// are shown. Made for the testers' "feels
// awkward swinging no matter where I calibrate my wrists" (2026-12-03): the
// hand fit only says where the hand's bone goes; how the blade then lies in
// the real fist is the animation's Weapon node on top of it, and this line
// reads that out, whatever the head, the body or an action's animation does.
//
// The line (cm and degrees; the controller's axes are x right, y forward, z up):
//   Fit probe: <mark> <n> | R bone <cm> <deg> off | L bone <cm> <deg> off |
//   weapon grip <x y z> cm, blade <x y z>, <deg> off forward, <deg> rise, in
//   the hand <x y z> | weight <cm> <deg> | action <n> mirrored <0|1>
// A bone's "off" is its place and turn against where its controller alone puts
// it with the hand's calibration and grip (game::HandBoneWorld): the weapon's
// weight, a held blade and a stop at a wall show here. The weapon's grip is the
// Weapon node's place in the right controller's axes, its blade the line from
// there to its bound's centre, and "in the hand" the same line in the hand
// bone's own axes - the game's hold, which no fit changes; "weapon none" with
// nothing drawn. The weight is
// the weapon lag's own gap (vr/WeaponWeight.h).

#include "core/Types.h"
#include "game/NiMath.h"
#include "vr/HandMode.h"

namespace obvr::camera::hands {

void ProbeHandFit(const vr::HandModeResult& hand, const vr::HandSettings& hands, const NiMatrix33& cameraRot,
                  const NiPoint3& cameraPos, const NiPoint3& sharedGripMetres, float perMetre, bool mirrored);

}  // namespace obvr::camera::hands
