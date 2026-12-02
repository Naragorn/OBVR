#pragma once

// The room for the body's lean (game/BodyLeanLogic.h, CarryLeanAnchorFrame):
// the tracking space placed in the world, the cyclopean camera over the head's
// pose in the room - the same room the controllers and the mirror stand in
// (vr/MirrorRoomLogic.h MirrorRoomOf, camera/hands/WorldHands.cpp).

#include "game/BodyLeanLogic.h"
#include "game/NiMath.h"

namespace obvr::game {

// The head's pose in the room the frame's hands were measured from, in the
// game's axes and units (vr::HeadInRoomOf), noted where the frame reads the
// head and the hands (camera/hands/WorldHands.cpp NoteHandsHead).
void NoteBodyHeadInRoom(bool valid, const NiMatrix33& rot, const NiPoint3& pos);

// The room for this frame's body: the cyclopean camera (`cameraValid`, its
// world turn and place) over the head noted since the last call. Not valid
// when the camera or no head was noted since - the lean then carries with the
// player's node. Takes the note: one room per noted head.
LeanCarryFrame TakeBodyRoom(bool cameraValid, const NiMatrix33& cameraRot, const NiPoint3& cameraPos);

}  // namespace obvr::game
