#pragma once

// The ragdoll hold's own memory (game/GrappleLogic.h, the ragdoll hold;
// stepped in camera/CameraHook.cpp's StepGrapple): the body held, the
// knock state's log, the engine's clock stamps, the drive and the pull's
// budget. Begun by the grab or by a living hold that took them down
// (camera/hands/LivingHold.h).

#include "core/Types.h"
#include "game/GrappleLogic.h"
#include "game/NiMath.h"
#include "game/RagdollHold.h"

namespace obvr::camera::hands {

struct RagdollHoldRun {
	game::RagdollPart body;          // the ragdoll hold's body
	SInt32 knockState = -1;          // the held one's knock state last seen, for the changes' log
	float knockSeconds = 0.0f;       // seconds since the ragdoll hold began (the state's changes timed on it)
	float stampSeconds = 0.0f;       // since the engine's time stamp was last set anew
	UInt32 stamps = 0;               // how often, this hold
	UInt32 driveRefused = 0;         // frames the drive refused, this hold
	UInt32 motionType = 0;           // the held body's motion type last read
	game::RagdollDrive drive;        // the drive's memory: the velocity set last, the changes given and cut
	float pull = 0.0f;               // the pull's budget this hold (GrapplePullBudget; 0 no limit)
	float partMass = 0.0f;           // the held body's mass, Havok's (0 unread)
	float mass = 0.0f;               // the ragdoll's mass over its kept bones
	UInt32 massBodies = 0;
	float gravity = 0.0f;            // the world's gravity at the take, Havok units a second squared
	SInt32 strength = -1;            // the player's Strength at the take
	NiPoint3 bodyLast{0.0f, 0.0f, 0.0f};  // the held body's centre the frame before
	bool bodyHaveLast = false;
};

// A ragdoll hold begun on `body`: the memory reset, the pull's budget from
// the player's Strength against the ragdoll's Havok masses.
void StartRagdollHold(RagdollHoldRun& run, const game::GrappleSettings& g, UInt32 actor, const game::RagdollPart& body);

// The pull's line ("Grapple: the pull on ..."), from `lines`.
void SayRagdollPull(const RagdollHoldRun& run, const game::GrappleSettings& g, UInt32 actor, const game::RagdollPart& body,
                    UInt32& lines);

// The knock state's log: each change, timed from the hold's start
// (GrappleLogic.h, KnockStateDown, has the values).
void NoteRagdollKnockState(RagdollHoldRun& run, UInt32 actor, SInt32 state, UInt32& lines);

}  // namespace obvr::camera::hands
