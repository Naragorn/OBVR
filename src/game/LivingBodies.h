#pragma once

// The living as bodies, the engine's side (game/LivingHoldLogic.h for what
// and why): someone's bone bodies counted into the Havok world, bones'
// blend gains set and eased back, the bodies counted out again. Every write
// is under the Havok lock. At most kLivingBodiesMost people at once.

#include "core/Types.h"
#include "game/LivingHoldLogic.h"
#include "game/NiMath.h"

namespace obvr {
struct NiAVObject;
}

namespace obvr::game {

inline constexpr UInt32 kLivingBodiesMost = 6;

// The skeleton's bones in BladeBone's numbers (BladeContactLogic.h).
SkeletonBones BladeSkeletonBones();

// Checks the force-add function's first bytes once; false (and nothing
// done) when they differ. The first time they are right, the engine's release
// of a weapon body goes through OBVR too (game/WeaponBodyRelease.h).
bool VerifyLivingBodies();

// `actor` (its skeleton `root`) given these gains: its bodies counted into
// the world the first time, each bone's own gains kept to come back to.
// `held`: a hand holds them - nothing eases back until LetLivingBodiesGo.
// `touched`: a touch - eased back kTouchSettleSeconds after the last one.
// False when refused (not verified, six people already, no blend object).
bool SoftenLivingBones(UInt32 actor, const NiAVObject* root, const LimbGainSet& gains, bool held);

// The hold over: eased back from now (a touch on them goes on).
void LetLivingBodiesGo(UInt32 actor);

// Whether OBVR has them softened (held or touched).
bool LivingBodiesHave(UInt32 actor);

// Once a world frame: the gains on their way back, the bodies of those back
// counted out of the world; whoever is gone or dead forgotten, whoever lies
// knocked down kept counted in until they stand again (the knockdown's
// ragdoll needs the bodies). `mark`: a line for each at a hand script's mark.
void StepLivingBodies(float dtSeconds, bool mark);

// Everyone forgotten and counted out (a load, the setting off): the gains
// put back first.
void ReleaseAllLivingBodies();

// Their fatigue now and its base; false when it does not read.
bool ReadActorFatigue(UInt32 actor, float& now, float& base);

// Their fatigue lowered by `amount` as the game's own damage to it (the
// actor's GameModActorValue, vtable +0x2A4), the player its cause.
void DrainActorFatigue(UInt32 actor, float amount);

}  // namespace obvr::game
