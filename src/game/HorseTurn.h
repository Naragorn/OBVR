#pragma once

#include "core/Types.h"

namespace obvr::game {

// The horse's turn under the rider, by a share (vr/Reins.h,
// docs/riding-reins-spec.md). Read in Oblivion.exe 1.2.416 (2026-12-03, the
// player's handler 0x00671620; tes4decomp's PlayerCharacter.cpp for the names):
//
// - Mounted, the handler turns the horse itself: with the left or right
//   control held it ramps a turn speed up (iHorseTurnDegreesRampUpPerSecond,
//   80) to iHorseTurnDegreesPerSecond (45), and calls the actor's turn-by
//   0x00659B90 on the horse with speed x seconds x the turn scale - which it
//   sets to 1.5 on every mounted frame, so a held control always turns the
//   horse at 67.5 degrees a second. It also gives the horse the turn's move
//   flags (0x10 left, 0x20 right), from which its animation is picked.
// - The two calls are `E8 rel32` at 0x0067247B (left) and 0x006724FF (right),
//   and nothing else comes through them.
//
// OBVR takes both calls and hands the turn on times the share set here, so
// the reins turn the horse by how far they are moved while the game still
// ramps, flags and animates the turn as its own. With the share at 1 - no
// rein steering, the stick's turn, the keyboard's - the turn is the game's.

// Takes the two calls, after checking each is a call of the turn-by. Once:
// further calls do nothing. Called from the game's thread on the first frame
// in the saddle with the reins on (camera/hands/Reins.cpp), where the handler
// that holds the calls is not running.
void InstallHorseTurn();

// This frame's share of the game's turn of the horse, 0 to 1.
void SetHorseTurnShare(float share);

// How many turns of the horse came through since the last call, and their
// sum in radians as handed on (signed: right positive), for the log.
UInt32 TakeHorseTurns(float& radians);

}  // namespace obvr::game
