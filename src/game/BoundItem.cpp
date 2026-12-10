#include "game/BoundItem.h"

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

}  // namespace obvr::game
