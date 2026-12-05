#include "game/SpellOrbRevert.h"

#include "core/BranchDecode.h"
#include "core/EntryDetour.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/GameTypes.h"
#include "game/SpellOrb.h"
#include "game/SpellOrbRevertLogic.h"

namespace obvr::game {
namespace {

namespace orb = orb_revert;

// Animation::ClearControllersInterpolators: cdecl(node), ret.
using ClearFn = void(__cdecl*)(NiAVObject* node);

// The detour's state: the way into the original, the log's budget, whether the install was tried.
struct Detour {
	ClearFn original = nullptr;
	orb::Lines lines;
	bool tried = false;
};

Detour& D() {
	static Detour detour;
	return detour;
}

void __cdecl HookedClear(NiAVObject* node) {
	const NiAVObject* const dropped = DropSpellOrbUnder(node);
	if (dropped != nullptr && D().lines.Take()) {
		OBVR_LOG("Spell orb: let go before the engine strips the interpolators under %08X \"%s\" (a load's or a "
		         "death's revert, 0x00473120) - its sequence would write through the freed ones; the next charge "
		         "makes a new one",
		         reinterpret_cast<UInt32>(node), node != nullptr && node->name != nullptr ? node->name : "");
	}
	D().original(node);
}

bool EntryIsForeignJump() {
	mem::RelativeBranch branch;
	return mem::DecodeRelativeBranch(reinterpret_cast<const UInt8*>(orb::kClearControllersInterpolators),
	                                 orb::kClearControllersInterpolators, branch) &&
	       branch.isJump;
}

}  // namespace

void InstallSpellOrbRevert() {
	Detour& d = D();
	if (d.tried) {
		return;
	}
	d.tried = true;
	const bool asRead = mem::Verify(orb::kClearControllersInterpolators, orb::kEntryBytes, sizeof(orb::kEntryBytes));
	const orb::Patch patch = orb::PatchFor(asRead, !asRead && EntryIsForeignJump());
	if (patch != orb::Patch::Install) {
		mem::ReportForeignCode("Spell orb revert", orb::kClearControllersInterpolators);
		OBVR_LOG("Spell orb: the engine's interpolator strip at %08X is %s - left alone; an orb held across a load "
		         "or a death may crash the game",
		         orb::kClearControllersInterpolators,
		         patch == orb::Patch::Foreign ? "another plugin's jump" : "not as read");
		return;
	}
	constexpr UInt32 kTrampolineCapacity = 16;
	auto* const trampoline = static_cast<UInt8*>(mem::AllocExecutable(kTrampolineCapacity));
	UInt8 bytes[orb::kEntryLength];
	if (trampoline == nullptr ||
	    mem::BuildEntryTrampoline(trampoline, kTrampolineCapacity, reinterpret_cast<UInt32>(trampoline),
	                              orb::kClearControllersInterpolators, orb::kEntryBytes, orb::kEntryLength) == 0 ||
	    mem::BuildEntryPatch(bytes, sizeof(bytes), orb::kClearControllersInterpolators,
	                         reinterpret_cast<UInt32>(&HookedClear), orb::kEntryLength) != orb::kEntryLength) {
		OBVR_LOG("Spell orb: no room for the detour at %08X - left alone", orb::kClearControllersInterpolators);
		return;
	}
	d.original = reinterpret_cast<ClearFn>(trampoline);
	if (!mem::SafeWrite(orb::kClearControllersInterpolators, bytes, sizeof(bytes))) {
		d.original = nullptr;
		OBVR_LOG("Spell orb: the write to %08X failed - left alone", orb::kClearControllersInterpolators);
		return;
	}
	OBVR_LOG("Spell orb: the engine's interpolator strip (%08X) lets the orb go first when the orb hangs in what it "
	         "strips",
	         orb::kClearControllersInterpolators);
}

}  // namespace obvr::game
