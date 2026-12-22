#include "game/DialogOverMenus.h"

#include "core/AddressSpace.h"
#include "core/EntryDetour.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "core/Types.h"
#include "game/GameAddresses.h"
#include "game/MenuMode.h"
#include "game/MenuPause.h"
#include "game/MenuPausePolicy.h"
#include "game/ReachTargets.h"

namespace obvr::game {
namespace {

// DialogMenu::Create(speaker, greet topic), cdecl: every conversation's menu
// is made here, from TESNPC's activation (the player's own and an actor's
// forced greeting). And InterfaceManager::ClearTimer(menu), cdecl: drops the
// menu's fade timer. Both read in the EXE's decompile and tes4decomp-public.
constexpr UInt32 kDialogMenuCreate = 0x0059ED30;
constexpr UInt32 kClearTimer = 0x00583CF0;

// push edi; mov edi,[esp+8]; test edi,edi - whole instructions, nothing
// relative; the jump back keeps the flags the next one (jne) reads.
constexpr UInt8 kCreateEntry[] = {0x57, 0x8B, 0x7C, 0x24, 0x08, 0x85, 0xFF};
// mov eax,[00B3A6E0]; mov ecx,[eax+130h]
constexpr UInt8 kClearTimerEntry[] = {0xA1, 0xE0, 0xA6, 0xB3, 0x00, 0x8B, 0x88, 0x30, 0x01, 0x00, 0x00};

constexpr UInt32 kTileMenuMenuOffset = 0x44;   // a TileMenu's Menu (0x005898F0)
constexpr UInt32 kMenuFadeStateOffset = 0x24;  // Menu's fade state (0x00583F40)
constexpr UInt32 kMenuFadingOut = 2;
constexpr UInt32 kPages[] = {kMenuIdInventory, kMenuIdStats, kMenuIdMagic, kMenuIdMap};

using CreateFn = void*(__cdecl*)(void* speaker, void* topic);
struct Hook {
	CreateFn original = nullptr;
	bool tried = false;
	bool clearTimerVerified = false;
};
Hook& TheHook() {
	static Hook s_hook;
	return s_hook;
}

// The pages fade out over a quarter of a second, and with the tablet put
// down those frames would hang on the dialogue's panel. A menu whose timer
// is gone counts as faded (0x00583D50 answers 1), so the engine hides it in
// this frame's fade walk (0x00583F40) by its own way.
void EndPagesFade() {
	if (!TheHook().clearTimerVerified) {
		return;
	}
	const auto* const tiles = *reinterpret_cast<const UInt32* const*>(addr::kTileMenuArrayData);
	const UInt32 count = *reinterpret_cast<const UInt16*>(addr::kTileMenuArrayCount);
	if (tiles == nullptr) {
		return;
	}
	for (const UInt32 id : kPages) {
		const UInt32 slot = id - kMenuIdFirst;
		if (slot >= count || !mem::LooksLikeObjectAddress(tiles[slot])) {
			continue;
		}
		const UInt32 menu = *reinterpret_cast<const UInt32*>(tiles[slot] + kTileMenuMenuOffset);
		if (!mem::LooksLikeObjectAddress(menu) ||
		    *reinterpret_cast<const UInt32*>(menu + kMenuFadeStateOffset) != kMenuFadingOut) {
			continue;
		}
		using ClearTimerFn = void(__cdecl*)(UInt32 menu);
		reinterpret_cast<ClearTimerFn>(kClearTimer)(menu);
	}
}

void* __cdecl DialogMenuCreate(void* speaker, void* topic) {
	if (speaker != nullptr && IsMenuMode()) {
		UInt32 stack[kMenuStackEntries];
		const UInt32 count = MenuStackEntries(stack, kMenuStackEntries);
		if (MenusGiveWayToDialogue(stack, count)) {
			const UInt32 top = stack[count - 1];
			const bool closed = CloseMenus();
			if (closed) {
				EndPagesFade();
			}
			OBVR_LOG("Dialogue: %s (%u in the stack, %s on top)",
			         closed ? "a conversation opened over the player's menus - they are closed for it"
			                : "the menus stay under the conversation - the engine's close was not found",
			         count, MenuIdName(top));
		}
	}
	return TheHook().original(speaker, topic);
}

bool Install() {
	if (!mem::Verify(kDialogMenuCreate, kCreateEntry, sizeof(kCreateEntry))) {
		mem::ReportForeignCode("Dialogue", kDialogMenuCreate);
		return false;
	}
	constexpr UInt32 kCapacity = 16;
	auto* const trampoline = static_cast<UInt8*>(mem::AllocExecutable(kCapacity));
	if (trampoline == nullptr ||
	    mem::BuildEntryTrampoline(trampoline, kCapacity, reinterpret_cast<UInt32>(trampoline), kDialogMenuCreate,
	                              kCreateEntry, sizeof(kCreateEntry)) == 0) {
		return false;
	}
	UInt8 patch[sizeof(kCreateEntry)];
	if (mem::BuildEntryPatch(patch, sizeof(patch), kDialogMenuCreate, reinterpret_cast<UInt32>(&DialogMenuCreate),
	                         sizeof(patch)) != sizeof(patch)) {
		return false;
	}
	TheHook().original = reinterpret_cast<CreateFn>(trampoline);
	TheHook().clearTimerVerified = mem::Verify(kClearTimer, kClearTimerEntry, sizeof(kClearTimerEntry));
	return mem::SafeWrite(kDialogMenuCreate, patch, sizeof(patch));
}

}  // namespace

void ApplyDialogOverMenus(bool worldRunsBehindMenus) {
	if (!worldRunsBehindMenus || TheHook().tried) {
		return;
	}
	TheHook().tried = true;
	const bool installed = Install();
	OBVR_LOG("Dialogue: the menu's creation (%08X) %s%s", kDialogMenuCreate,
	         installed ? "closes the player's open menus first" : "keeps vanilla's way - open menus stay under a conversation",
	         installed && !TheHook().clearTimerVerified ? "; their fade runs on" : "");
}

}  // namespace obvr::game
