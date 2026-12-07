#pragma once

#include "core/Types.h"

namespace obvr::game {

// [Debug] HorseTurnProbe: the horse and the player frame by frame around a dismount (riding-reins-spec.md section
// 9.1: the horse flung hundreds to thousands of units along its heading and up at the dismount's start, after it had
// stood against a fence with the run held). Every frame on the horse the horse's place goes into a ring of the last
// kDismountTraceBefore frames; when the player's dismount byte (+0x71D) comes on, the ring is written out, then every
// frame of the dismount and kDismountTraceAfter after it: the sit/mount bytes, the horse's place, heading, scene node
// and movement flags, its anim data's movement delta and accumulated root, and the player's place; every 30th
// frame of the ride too. `horse` is the horse ridden this frame, 0 off it. Bounded.
inline constexpr UInt32 kDismountTraceBefore = 45;
inline constexpr UInt32 kDismountTraceAfter = 90;

void TraceDismountFrame(UInt32 horse);

}  // namespace obvr::game
