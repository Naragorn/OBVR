#pragma once

// The body IK's diagnostics that read the drawn tree (game/BodyIk.cpp):
// Debug.BodyTrace's drawn arms and the hand script's bounds walk; and the
// lean's restart after the body was away.

#include "game/BodyLeanLogic.h"
#include "game/GameTypes.h"

namespace obvr::game {

// After a traced frame's draw: how far each arm bone turned in the root's
// frame since the frame drawn before - per side the body's upper arm, its
// twist, forearm, its twist, hand, then the first-person hand; "h" after a
// bone hidden or collapsed. One "Body drawn" line (tools/drawn-arm-flicker.py):
// what was seen, not what the animation or the IK step left. `arm` holds the
// side's five body bones in that order.
void LogDrawnArms(const NiAVObject* root, const NiAVObject* const* rightArm, const NiAVObject* const* leftArm,
                  const NiAVObject* rightFpHand, const NiAVObject* leftFpHand, UInt32 frame);

// Once per `reported`: of the bones written last frame, how many the engine
// left holding the writes (put back to the animation's pose, named) and how
// many it had renewed.
void ReportKept(const char* what, UInt32 kept, UInt32 renewed, const bool* restored, NiAVObject* const* nodes,
                UInt32 count, bool& reported);

// Every leaf shape under `root` (and the root) with its bound against the
// camera, 48 lines at most ("Body bounds").
void WalkBodyBounds(const NiAVObject* root, const NiPoint3& camera, const char* mark);

// The first frame the body is shown after it was away (game/BodyLeanLogic.h,
// ForgetLeanAfterGap): what the lean's anchor would have held, the standing
// let-down forgotten and this frame's let-down - one line each time, 24 a
// session at most.
void SayLeanAfterGap(const LeanGapNote& note, float loweredUnits);

// The lean's anchor carried in the room on a frame the player's carry would
// have put it at least kLeanCarryNoteUnits elsewhere - a room follow's step
// under a still head (BodyLeanLogic.h, CarryLeanAnchorFrame): one line each
// time, 24 a session at most; and once, the first frame carried in the room.
inline constexpr float kLeanCarryNoteUnits = 2.0f;  // RoomScaleStart's default: the least a room walk starts with
void SayLeanCarry(const LeanCarryNote& note);

}  // namespace obvr::game
