# Corpses hanging in the air by the weapon hand, 2026-12-30

Seen in a player's video (YouTube wai3zF1XwYg, 4:39 to 5:01, OBVR version not stated): two dead
archers hang by one raised arm over the water of a fort. Reproduced with v0.3.0, fixed on main.

## Cause

1. `Actor::SetHavokWeapon(true)` (0x005EF9B0) gives the "Weapon" node a `WeaponObject`: an invisible
   capsule, keyframed, hinged to the right hand. For someone alive the engine keeps it out of the
   Havok world.
2. A touch by hand or blade counts the whole skeleton into the world (`game/LivingBodies.cpp`), the
   weapon body with it.
3. The weapon sheathed, swapped, taken off or dropped at death: `SetHavokWeapon(false)` only sets the
   node's collision object to null. The last reference gone, the body's destructor takes it out of the
   world.
4. In a cell with water the reference is not the last. `TESObjectCELL` adds a `TESWaterListener` to
   the Havok world when the cell has water, and that keeps an `NiPointer` to every body in the world.
   The body stays, keyframed where it was, its hinge on the hand. Whoever dies then hangs from it.

In a dry cell nothing is left over, which is why about 60 deaths there showed nothing.

## Fix

`game/WeaponBodyRelease.cpp` reroutes the one call in `SetHavokWeapon` that drops the object
(0x005EFABF): a weapon body still in the world is taken out first, its hinge with it. The listener
lets go on the removal. The reroute goes in before the first body is counted in
(`VerifyLivingBodies`), so `[Hands] LivingPhysics=0` leaves the engine's code alone. The blend gains,
the touch and the hold are unchanged.

## Measured

Linux, headless light slots, stand-in headset, about 20 to 35 fps, a temporary probe on every corpse.
"Held" is a keyframed body in the world, hinged to the right hand, 2 s after the death.

| Runs over water | corpses checked | held | taken out by the fix |
|---|---|---|---|
| v0.3.0, series of 4 runs | 15 | 4 (all 4 hang) | - |
| v0.3.0 with the fix, the same 4 runs | 15 | 0 | 10 |
| main with the fix, 4 runs | 10 | 0 | 4 |

- Fights with a sword against Fort Nikel's own bandits, and archers touched by hand whose sword was
  taken off. No run crashed.
- The pair with v0.3.0, the sword off while touched: over water the hand kept its joint to a keyframed
  body in 2 of 2 runs, in dry Fort Carmala in 0 of 1.
- The touch does not land every time, so the runs are not equal case by case.
- These builds put the reroute in at start-up. The final one puts it in at the first touch and ran without
  the probe: `hanging-corpses.txt` and the Fort Nikel fight passed, 5 weapon bodies taken out;
  `living-touch.txt` and `living-hold-fight.txt` passed too. Its corpses were not probed.

Repeat with [hanging-corpses.txt](../../tools/hand-scripts/hanging-corpses.txt).

## Not covered

A real headset and its frame rate, the MSVC build on Windows, and a save in which a corpse already
hangs. The video's own setup is unknown; that it shows this defect is derived from the matching
picture and place.
