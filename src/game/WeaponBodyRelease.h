#pragma once

namespace obvr::game {

// Nobody left hanging in the air by the weapon hand.
//
// Actor::SetHavokWeapon(false) (0x005EF9B0) - a weapon sheathed, swapped,
// taken off or dropped at death - sets the "Weapon" node's collision object
// to null (the call at 0x005EFABF) and nothing more. That is enough for the
// engine: the weapon body of someone alive is never in the Havok world.
// OBVR's touch counts the whole skeleton in (game/LivingBodies.h), the weapon
// body with it, and one let go of in that time stayed in the world: ownerless,
// keyframed, hinged to the hand. Reproduced 2026-12-30 (two bandits in Fort
// Nikel; docs/verification/hanging-corpses.md).
//
// Only in a cell with water: its Havok world has a listener that keeps a
// reference to every body in it (TESWaterListener). Elsewhere the engine held
// the last one, and the body went with it.
//
// The call goes through OBVR, which takes the body out of the world first -
// its hinge goes with it, and the listener lets go - and then lets the engine
// carry on. Put in by VerifyLivingBodies, before the first body is counted in.
//
// Returns false, and changes nothing, when the call is not the one read.
bool InstallWeaponBodyRelease();

}  // namespace obvr::game
