#pragma once

// A book held in the hand, read with that hand's A (vr/HeldBookRead.h, the
// decisions; game/HeldBookMenu.h, the game's side; docs/inventory-tablet-
// spec.md section 36). The thin caller, around the hand mode's step:
// - before it (NoteHeldBookRead, from hands::NoteGrabHands): each role's A
//   as the frame has it, and the hand the page goes to while a held read lasts
//   (frame.heldBookHand, read by the tablet's holder, vr/TabletScroll.h);
// - after it (StepHeldBookRead, from hands::KeepGrabs): the decision, the
//   menu opened, the activate withheld for that A, the grab kept under the
//   menu for the hand that holds the book, Take's let-go and take, and the
//   log at each event and at the opening's and the closing's frames.
// Its state has one owner, this unit (a function's static): the two steps
// and the grab's own step (HeldBookKeepsGrab, camera/hands/Grab.cpp) share it.

#include "vr/HandMode.h"

namespace obvr::camera::hands {

// Before the hand mode's step: reads the frame's roles' A buttons and writes
// the page's hand into it.
void NoteHeldBookRead(vr::HandModeFrame& frame);

// After it: `active` Full VR runs, `menuIsUp` the frame's own reading (the
// one the grab's step uses), `dt` the frame's seconds.
void StepHeldBookRead(vr::HandModeResult& hand, bool active, bool menuIsUp, float dt);

// The grab kept under the book menu this frame: the grab's step lets the grip
// hold through the menu (camera/hands/Grab.cpp).
bool HeldBookKeepsGrab();

}  // namespace obvr::camera::hands
