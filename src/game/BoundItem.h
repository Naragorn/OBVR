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

// Whether the player wears `item` (a base form) as a bound item. False for an
// item not worn.
bool PlayerWearsBound(UInt8* item);

// Whether the equipped weapon is a bound one. False with no weapon.
bool EquippedWeaponIsBound();

}  // namespace obvr::game
