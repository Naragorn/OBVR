#pragma once

// The living as bodies, the hands' side (game/LivingHoldLogic.h): the off
// hand's hold on someone standing - one limb Havok's, the rest of them
// animated - and the touch that softens the bones about a hand or the blade.
// [Hands] LivingPhysics.

#include "core/Types.h"
#include "game/BodyGiveLogic.h"
#include "game/BodyPart.h"
#include "game/GrappleLogic.h"
#include "game/NiMath.h"
#include "game/RagdollHold.h"

namespace obvr::game {
struct BladeBodies;
}

namespace obvr::camera::hands {

struct LivingHoldLinks {
	bool enabled;      // [Hands] LivingPhysics and OffHandGrabs
	bool ragdoll;      // [Hands] GrabRagdoll: lifted or yanked they go down into the ragdoll hold
	bool inPlace;      // in the world, first person, no menu
	bool handFree;     // the off hand: no handle, no shield, nothing held, no lead
	bool handValid;
	bool grip;
	NiPoint3 hand;          // world
	NiPoint3 handVelocity;  // m/s, world
	float holdSeconds;      // GrabHoldSeconds
	float fatigue;          // GrabFatigue, spent at the take
	float weight;           // GrabWeight
	float dtSeconds;
	game::GrappleState& grapple;
	// The ragdoll hold begun from here (CameraHook's own start): the actor,
	// the part, the body held and the hand. False when it would not.
	bool (*beginRagdoll)(UInt32 actor, game::BodyPart part, const game::RagdollPart& body, const NiPoint3& hand);
	bool (*pulse)(bool device, float seconds, float hertz, float amplitude);
	bool offHandDevice;  // the off hand's controller for the pulse
	// The off hand's drawn place, relative to the camera (HandModeResult's
	// leftHandOffsetUnits): while a limb is held the hand is drawn on it,
	// where it took hold, not at the controller - the part's weight holds the
	// hand back, as HIGGS draws it.
	NiPoint3* drawnHandOffset;
	const NiTransform& camera;  // the cyclopean camera in the world
};

// Before the old hold's step, each frame: true when the frame was this hold's
// (a hold runs, began, or ended here) - the old step then does nothing.
bool StepLivingHold(const LivingHoldLinks& links);

// The hold dropped without a word (the hands' mode off): the limb eased back.
void EndLivingHold(game::GrappleState& grapple);

// The touch: each pusher (BodyGiveLogic.h - the controllers' own hands and
// the blade) lying in someone's capsule softens the bones about it, for the
// hands' and the weapon's Havok bodies to push. `bodies`: the capsules the
// hands' step collected this frame (null: not collected). Also steps the
// bodies' way back; with `enabled` false everyone is let go.
void StepLivingTouch(bool enabled, const game::GivePusher* pushers, UInt32 count, const game::BladeBodies* bodies,
                     float dtSeconds, bool mark);

}  // namespace obvr::camera::hands
