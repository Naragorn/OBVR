#pragma once

// Bound items (a spell's or a runestone's Bound Dagger, Bound Shield, bound
// armour): the engine marks the worn stack of one and, by that mark, never
// lets it be unequipped or dropped. OBVR's own drops went round that rule
// (GitHub issue 4, 2026-12-08): the hand opened away from a holster, the
// engine refused the unequip of the Bound Dagger (its answer does not say so,
// game/MeleeHits.cpp UnequipItemForm), and the RemoveItem after it took the
// still-equipped stack out from under the weapon slot - the next hit read the
// equipped entry's freed extra list and crashed in the extra lookup at
// Oblivion.exe 0x0041E298.
//
// The mark: an extra-data list's presence bits are at +0x08, one bit a type
// (xOBSE GameExtraData.h, BaseExtraList::m_presenceBitfield); type 0x47
// (xOBSE kExtraData_CannotWear) is put on a bound item's worn stack by the
// bound item effect (its summon and its update, 0x006918D0). The engine's own
// test is 0x0041DF40, `byte [ecx+0x10] >> 7` (the shipped bytes, read
// 2026-12-09). With it the engine refuses the unequip of a living actor's
// (the head of Actor::UnequipItem, 0x005F2E70), the inventory menu's drop and
// the quick key, and leaves the weapon out of a dead actor's drop (read in
// tes4decomp: Actor::UnEquipObject, InventoryMenu.cpp,
// InventoryChanges::SetQuickKeyItem, the death drop in Actor.cpp).
//
// A bound weapon put away is another matter and the engine's own: the effect's
// update dispels it once the player's weapon is neither drawn nor wanted drawn
// (same function, read in tes4decomp) - sheathed, it is gone.

#include "core/Types.h"

namespace obvr::game {

inline constexpr UInt32 kExtraListPresenceOffset = 0x08;
inline constexpr UInt8 kExtraTypeCannotWear = 0x47;
static_assert(kExtraListPresenceOffset + (kExtraTypeCannotWear >> 3) == 0x10 && (kExtraTypeCannotWear & 7) == 7,
              "the bound mark is the bit 0x0041DF40 reads");

// Whether an extra-data list carries the bound mark. Pure: `extraList` is the
// list's own memory, null answers false.
inline bool ExtraListMarksBound(const UInt8* extraList) {
	if (extraList == nullptr) {
		return false;
	}
	const UInt8 bits = extraList[kExtraListPresenceOffset + (kExtraTypeCannotWear >> 3)];
	return (bits & (1u << (kExtraTypeCannotWear & 7))) != 0;
}

// A place of the hand's (vr/Holster.h) keeps a bound weapon only while it is
// worn. A place remembers the base form it keeps, and a weapon that leaves the
// pack stays remembered so that it finds its place again when it is picked up.
// A bound weapon never comes back: once its spell ends the place would name a
// weapon that no longer exists until the hand reached for it (harness
// 2026-12-10, bound-weapon-recast.txt: the left hip's sign read "Bound Dagger"
// after the dagger was gone). So the place forgets it as it leaves the slot.
//
// The mark may come a frame or more after the weapon (the effect's update sets
// it when the summon found no worn stack yet, 0x006918D0), so a weapon new to
// the slot is asked about for a while; the asking is the engine's worn-stack
// search, not a thing for every frame.
inline constexpr UInt32 kBoundAskFrames = 60;

struct BoundPlaceState {
	UInt32 seen = 0;     // the weapon slot's form id at the last known frame
	UInt32 bound = 0;    // that id while it is a bound weapon's, else 0
	UInt32 askLeft = 0;  // frames the weapon in the slot is still asked about
};

// Whether the slot's weapon is to be asked about this frame (EquippedWeaponIsBound).
// `known` is false while the slot cannot be read (a load, no player).
inline bool BoundPlaceAsks(const BoundPlaceState& s, bool known, UInt32 equipped) {
	return known && equipped != 0 && equipped != s.bound && (equipped != s.seen || s.askLeft > 0);
}

// One frame. `isBound` is the answer when BoundPlaceAsks said to ask, false
// otherwise. Returns the form id the places are to forget, 0 for none.
inline UInt32 StepBoundPlace(BoundPlaceState& s, bool known, UInt32 equipped, bool isBound) {
	if (!known) {
		return 0;
	}
	UInt32 forget = 0;
	if (equipped != s.seen) {
		if (s.bound != 0) {
			forget = s.bound;
			s.bound = 0;
		}
		s.seen = equipped;
		s.askLeft = equipped != 0 ? kBoundAskFrames : 0;
	} else if (s.askLeft > 0) {
		--s.askLeft;
	}
	if (isBound && equipped != 0) {
		s.bound = equipped;
		s.askLeft = 0;
	}
	return forget;
}

// Empties every place that keeps `id`. Returns how many it emptied.
inline UInt32 ForgetAtPlaces(UInt32* places, UInt32 count, UInt32 id) {
	UInt32 emptied = 0;
	for (UInt32 i = 0; id != 0 && i < count; ++i) {
		if (places[i] == id) {
			places[i] = 0;
			++emptied;
		}
	}
	return emptied;
}

// Whether the player wears `item` (a base form) as a bound item. False for an
// item not worn.
bool PlayerWearsBound(UInt8* item);

// Whether the equipped weapon is a bound one. False with no weapon.
bool EquippedWeaponIsBound();

// The glue of StepBoundPlace over the places' memory (game/HolsterSlots.h),
// once a frame with the weapon slot's form id; `known` as above.
void StepBoundWeaponPlace(bool known, UInt32 equippedId);

}  // namespace obvr::game
