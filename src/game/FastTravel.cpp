#include "game/FastTravel.h"

#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/GameAddresses.h"

namespace obvr::game {

namespace {

constexpr UInt32 kLookupForm = 0x0046B250;  // cdecl(id), the form or null (xOBSE obse/GameAPI.cpp)
constexpr UInt32 kFastTravel = 0x0066F420;
constexpr UInt32 kCanFastTravel = 0x006640D0;
// The first bytes of both in the shipped file; another game version or a plugin's detour reads otherwise.
constexpr UInt8 kFastTravelBytes[] = {0x6A, 0xFF, 0x68, 0x68, 0x42, 0x9C, 0x00};
constexpr UInt8 kCanFastTravelBytes[] = {0x81, 0xEC, 0xF8, 0x01, 0x00, 0x00};

constexpr UInt32 kFormTypeOffset = 0x04;  // TESForm, xOBSE GameForms.h
constexpr UInt32 kFormIdOffset = 0x0C;
constexpr UInt32 kRefBaseOffset = 0x1C;
constexpr UInt8 kFormTypeReference = 0x31;
constexpr UInt32 kMapMarkerBase = 0x00000010;  // the static every map marker is placed from (Oblivion.esm)

// Whether `form` is a placed map marker.
bool IsMapMarker(UInt32 form) {
	if (!mem::LooksLikeObjectAddress(form) ||
	    *reinterpret_cast<const UInt8*>(form + kFormTypeOffset) != kFormTypeReference) {
		return false;
	}
	const UInt32 base = *reinterpret_cast<const UInt32*>(form + kRefBaseOffset);
	return mem::LooksLikeObjectAddress(base) &&
	       *reinterpret_cast<const UInt32*>(base + kFormIdOffset) == kMapMarkerBase;
}

}  // namespace

void FastTravelTo(UInt32 markerFormId) {
	if (std::memcmp(reinterpret_cast<const void*>(kCanFastTravel), kCanFastTravelBytes,
	                sizeof(kCanFastTravelBytes)) != 0) {
		OBVR_LOG("Fast travel: WARNING - %08X is not the game's CanFastTravel - no travel", kCanFastTravel);
		return;
	}
	if (std::memcmp(reinterpret_cast<const void*>(kFastTravel), kFastTravelBytes, sizeof(kFastTravelBytes)) != 0) {
		OBVR_LOG("Fast travel: %08X does not start as the game's FastTravel - a plugin's detour, taken along",
		         kFastTravel);
	}
	const UInt32 player = *reinterpret_cast<const UInt32*>(addr::kPlayerPointer);
	const UInt32 marker = reinterpret_cast<UInt32(__cdecl*)(UInt32)>(kLookupForm)(markerFormId);
	if (!mem::LooksLikeObjectAddress(player) || !IsMapMarker(marker)) {
		OBVR_LOG("Fast travel: WARNING - %08X is no map marker of this game - no travel", markerFormId);
		return;
	}
	if (!reinterpret_cast<bool(__thiscall*)(UInt32)>(kCanFastTravel)(player)) {
		OBVR_LOG("Fast travel: WARNING - the game does not let the player travel now (its message says why) - no "
		         "travel to %08X",
		         markerFormId);
		return;
	}
	OBVR_LOG("Fast travel: to the map marker %08X", markerFormId);
	reinterpret_cast<void(__thiscall*)(UInt32, UInt32)>(kFastTravel)(player, marker);
	OBVR_LOG("Fast travel: the game's travel to %08X has returned", markerFormId);
}

}  // namespace obvr::game
