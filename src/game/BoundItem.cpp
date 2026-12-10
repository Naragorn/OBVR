#include "game/BoundItem.h"

#include "core/Log.h"
#include "game/HolsterSlots.h"
#include "game/MeleeHits.h"

namespace obvr::game {

bool PlayerWearsBound(UInt8* item) {
	return ExtraListMarksBound(static_cast<const UInt8*>(PlayerWornStack(item)));
}

bool EquippedWeaponIsBound() {
	SInt32 type = 0;
	UInt8* const weapon = EquippedWeaponForm(&type);
	return weapon != nullptr && PlayerWearsBound(weapon);
}

void StepBoundWeaponPlace(bool known, UInt32 equippedId) {
	static BoundPlaceState s_state;
	const bool isBound = BoundPlaceAsks(s_state, known, equippedId) && EquippedWeaponIsBound();
	const UInt32 gone = StepBoundPlace(s_state, known, equippedId, isBound);
	const UInt32 emptied = ForgetAtPlaces(HolsterSlotIds(), vr::kHolsterSlotCount, gone);
	static UInt32 s_lines = 8;
	if (emptied > 0 && s_lines > 0) {
		--s_lines;
		OBVR_LOG("Holster: the bound weapon %08X left the weapon slot - its spell is over, its place keeps nothing",
		         gone);
	}
}

}  // namespace obvr::game
