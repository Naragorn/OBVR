#include "game/HeldBookMenu.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/GameAddresses.h"
#include "game/HandGrip.h"
#include "game/MenuPause.h"
#include "game/MenuPausePolicy.h"
#include "game/MenuType.h"
#include "game/NearbyItems.h"
#include "game/RefFingerprint.h"
#include "platform/Win32Min.h"

namespace obvr::game {
namespace {

// Read 2026-11-29 (game/HeldBookMenu.h has the reading).
constexpr UInt32 kBookEnchantmentOffset = 0x64;   // `cmp dword ptr [esi+64h],0` at 0x004B574E
constexpr UInt8 kBookScrollFlag = 0x01;           // `test byte ptr [esi+88h],1` at 0x004B5743
constexpr UInt32 kPlayerBookTakesOffset = 0x10C;  // `cmp byte ptr [ecx+10Ch],0` at 0x004B57BE
constexpr UInt32 kActorInCombatSlot = 0x334;      // `mov edx,[eax+334h]; push 1; call edx` at 0x004B5758
constexpr UInt32 kShowBookMenu = 0x0057B740;      // called (book, ref) at 0x004B57D9
constexpr UInt32 kQueueUiMessage = 0x0057ACC0;    // (text, 0, 1, seconds) at 0x004B579F
constexpr UInt32 kCanNotReadBookSetting = 0x00B38A68;  // sCanNotReadBook's value (its name at 0x00A60024)
constexpr UInt32 kMessageSeconds = 0x00A30634;    // the float pushed with it at 0x004B578B
constexpr UInt32 kBookMenuClickSlot = 0x00A6B340; // the book menu's vtable 0x00A6B334, +0x0C
constexpr UInt32 kBookMenuClick = 0x00595FC0;
constexpr UInt32 kBookMenuRefOffset = 0x30;       // `mov ecx,[esi+30h]` at 0x00595FDA
constexpr UInt32 kBookTakeId = 32;                // `cmp eax,20h` at 0x00595FD5
constexpr UInt32 kBookExitId = 31;                // `cmp eax,1Fh` at 0x00595FC4

// The first bytes of the functions called, as read: `push 1; push 0; call`
// (0x0057B740) and `push ecx; fldz; fst [esp]` (0x0057ACC0).
constexpr UInt8 kShowBookMenuBytes[] = {0x6A, 0x01, 0x6A, 0x00, 0xE8};
constexpr UInt8 kQueueUiMessageBytes[] = {0x51, 0xD9, 0xEE, 0xD9, 0x14, 0x24};

UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }

UInt32 Player() {
	const UInt32 player = Read(addr::kPlayerPointer);
	return mem::LooksLikeObjectAddress(player) ? player : 0;
}

using ClickFn = void(__fastcall*)(UInt32 menu, void* edx, UInt32 id, UInt32 tile);

// The book hidden while its page is in the hand: the reference as it was, and
// whether this set the node's bit.
struct HiddenBook {
	RefFingerprint print;
	bool setBit = false;
};

HiddenBook& Hidden() {
	static HiddenBook hidden;
	return hidden;
}

UInt32 RefRootNode(UInt32 ref) {
	const UInt32 node = Read(ref + addr::kRefNiNodeOffset);
	return mem::LooksLikeObjectAddress(node) ? node : 0;
}

// The module whose code sits at `address`, by its file name; false when none
// holds it (heap, freed memory) or the page is not code.
bool ModuleCodeAt(UInt32 address, char* name, UInt32 size) {
	MEMORY_BASIC_INFORMATION info{};
	if (VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info)) == 0 || info.State != MEM_COMMIT ||
	    (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) == 0) {
		return false;
	}
	HMODULE module = nullptr;
	const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
	char path[512] = "";
	if (GetModuleHandleExA(flags, reinterpret_cast<const char*>(address), &module) == 0 || module == nullptr ||
	    GetModuleFileNameA(module, path, sizeof(path)) == 0) {
		return false;
	}
	const char* base = path;
	for (const char* c = path; *c != '\0'; ++c) {
		if (*c == '\\' || *c == '/') {
			base = c + 1;
		}
	}
	UInt32 i = 0;
	for (; base[i] != '\0' && i + 1 < size; ++i) {
		name[i] = base[i];
	}
	name[i] = '\0';
	return true;
}

// The Take guard's state: the click's callback has no context of its own.
struct TakeGuard {
	bool tried = false;
	bool installed = false;
	ClickFn original = nullptr;
	UInt32 ref = 0;
	bool clicked = false;
	bool grabKept = false;
};

TakeGuard& Guard() {
	static TakeGuard guard;
	return guard;
}

// The book menu's HandleClick: Take on the guarded reference closes the menu
// as Exit does and is latched; everything else is the game's.
void __fastcall BookMenuClick(UInt32 menu, void* edx, UInt32 id, UInt32 tile) {
	TakeGuard& g = Guard();
	const UInt32 ref = mem::LooksLikeObjectAddress(menu) ? Read(menu + kBookMenuRefOffset) : 0;
	if (id == kBookTakeId && g.ref != 0 && ref == g.ref) {
		g.clicked = true;
		g.original(menu, edx, kBookExitId, tile);
		return;
	}
	g.original(menu, edx, id, tile);
}

}  // namespace

HeldBookFacts ReadHeldBookFacts(UInt32 ref) {
	HeldBookFacts f;
	if (RefBaseFormType(ref) != addr::kFormTypeBook) {
		return f;
	}
	const UInt32 base = RefBaseForm(ref);
	if (!mem::LooksLikeObjectAddress(base)) {
		return f;
	}
	f.isBook = true;
	f.scroll = (*reinterpret_cast<const UInt8*>(base + addr::kBookFlagsOffset) & kBookScrollFlag) != 0;
	f.enchanted = f.scroll && Read(base + kBookEnchantmentOffset) != 0;
	f.formId = Read(base + addr::kFormIdOffset);
	return f;
}

bool PlayerInCombatForBook() {
	const UInt32 player = Player();
	if (player == 0) {
		return false;
	}
	const UInt32 vtable = Read(player);
	const UInt32 entry = mem::LooksLikeObjectAddress(vtable) ? Read(vtable + kActorInCombatSlot) : 0;
	if (!(entry >= addr::kTextStart && entry < addr::kTextEnd)) {
		return false;
	}
	using InCombatFn = bool(__fastcall*)(UInt32 actor, void* edx, UInt32 arg);
	return reinterpret_cast<InCombatFn>(entry)(player, nullptr, 1);
}

bool PlayerActivationTakesBook() {
	const UInt32 player = Player();
	return player != 0 && *reinterpret_cast<const UInt8*>(player + kPlayerBookTakesOffset) != 0;
}

bool OpenBookByActivation(UInt32 ref) {
	const UInt32 player = Player();
	if (player == 0 || !mem::LooksLikeObjectAddress(ref)) {
		return false;
	}
	using ActivateFn = UInt8(__fastcall*)(UInt32 self, void* edx, UInt32 activator, UInt32 a2, UInt32 a3, UInt32 a4);
	return reinterpret_cast<ActivateFn>(addr::kRefActivate)(ref, nullptr, player, 0, 0, 1) != 0;
}

bool OpenBookMenuStraight(UInt32 ref) {
	const UInt32 base = RefBaseForm(ref);
	if (!mem::LooksLikeObjectAddress(base) || !mem::Verify(kShowBookMenu, kShowBookMenuBytes, sizeof(kShowBookMenuBytes))) {
		return false;
	}
	using ShowFn = void(__cdecl*)(UInt32 book, UInt32 ref);
	reinterpret_cast<ShowFn>(kShowBookMenu)(base, ref);
	return true;
}

void SayCannotReadInCombat() {
	const UInt32 text = Read(kCanNotReadBookSetting);
	if (!mem::LooksLikeObjectAddress(text) ||
	    !mem::Verify(kQueueUiMessage, kQueueUiMessageBytes, sizeof(kQueueUiMessageBytes))) {
		return;
	}
	using QueueFn = void(__cdecl*)(const char* text, UInt32 a1, UInt32 a2, float seconds);
	reinterpret_cast<QueueFn>(kQueueUiMessage)(reinterpret_cast<const char*>(text), 0, 1,
	                                           *reinterpret_cast<const float*>(kMessageSeconds));
}

bool InstallBookTakeGuard() {
	TakeGuard& g = Guard();
	if (g.tried) {
		return g.installed;
	}
	g.tried = true;
	const UInt32 slot = Read(kBookMenuClickSlot);
	char module[64] = "";
	const bool games = slot == kBookMenuClick;
	if (!games && !ModuleCodeAt(slot, module, sizeof(module))) {
		OBVR_LOG("Held book: the book menu's click (its vtable +0x0C at %08X) is %08X - neither the game's %08X nor "
		         "any loaded module's code; a held book is not read by A",
		         kBookMenuClickSlot, slot, kBookMenuClick);
		return false;
	}
	// Another mod's click there already (MenuQue's, for its click events): ours
	// goes in front of it and calls it for every click, as it called the game's.
	g.original = reinterpret_cast<ClickFn>(slot);
	const UInt32 ours = reinterpret_cast<UInt32>(&BookMenuClick);
	g.installed = mem::SafeWrite(kBookMenuClickSlot, &ours, sizeof(ours));
	OBVR_LOG("Held book: the book menu's Take %s for a held book (its vtable +0x0C at %08X)%s%s%s",
	         g.installed ? "is caught" : "could NOT be caught - the slot's protection", kBookMenuClickSlot,
	         games ? "" : ", in front of ", games ? "" : module, games ? "" : "'s click there, which is called on");
	return g.installed;
}

void GuardBookTake(UInt32 ref) {
	TakeGuard& g = Guard();
	if (g.ref != ref) {
		g.clicked = false;
	}
	g.ref = g.installed ? ref : 0;
}

bool TakeBookTakeClick() {
	TakeGuard& g = Guard();
	const bool clicked = g.clicked;
	g.clicked = false;
	return clicked;
}

bool BookMenuInStack() {
	UInt32 stack[kMenuStackEntries] = {};
	const UInt32 count = MenuStackEntries(stack, kMenuStackEntries);
	return MenuStackHas(stack, count, kMenuIdBook);
}

bool HideHeldBook(UInt32 ref, bool hide) {
	HiddenBook& h = Hidden();
	if (hide) {
		if (h.print.ref == ref && RefStillThere(h.print)) {
			return true;
		}
		const RefFingerprint print = TakeRefFingerprint(ref);
		if (print.ref == 0 || !RefStillThere(print)) {
			return false;
		}
		const UInt32 node = RefRootNode(ref);
		if (node == 0) {
			return false;
		}
		UInt16& flags = *reinterpret_cast<UInt16*>(node + addr::kNiFlagsOffset);
		h.print = print;
		h.setBit = (flags & kNiAppCulledFlag) == 0;
		flags = static_cast<UInt16>(flags | kNiAppCulledFlag);
		return true;
	}
	if (h.print.ref == 0) {
		return true;
	}
	bool shown = false;
	if (RefStillThere(h.print)) {
		const UInt32 node = RefRootNode(h.print.ref);
		if (node != 0 && h.setBit) {
			UInt16& flags = *reinterpret_cast<UInt16*>(node + addr::kNiFlagsOffset);
			flags = static_cast<UInt16>(flags & ~kNiAppCulledFlag);
		}
		shown = node != 0;
	}
	h = HiddenBook{};
	return shown;
}

void ForgetHiddenBook() { Hidden() = HiddenBook{}; }

void NoteHeldBookGrabKept(bool kept) { Guard().grabKept = kept; }

bool HeldBookGrabKept() { return Guard().grabKept; }

}  // namespace obvr::game
