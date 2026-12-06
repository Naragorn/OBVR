#include "game/AlchemyUnseenMenu.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/GameAddresses.h"
#include "game/HudTiles.h"
#include "game/KeptOnBody.h"

namespace obvr::game::alchemy_menu {
namespace {

// The engine's alchemy menu and what it stands on (Oblivion.exe 1.2.0.416;
// names and fields from the reconstructed source tes4decomp-public
// AlchemyMenu.h/.cpp, each address's first bytes read in the EXE 2026-12-03
// and checked again here before the first call):
//   0x00593810 AlchemyMenu::Create(mortar, alembic, calcinator, retort), cdecl,
//              the menu's root tile; reads Alchemy.xml, registers the menu
//   0x00594F00 AlchemyMenu::UpdateIngredient(bool full), thiscall, ret 4; the
//              slot is the global 0x00B3B270; full runs UpdateListofEffects
//   0x00594CA0 AlchemyMenu::CreatePotion(), thiscall
//   0x005936F0 the menu's deleting destructor (its vtable 0x00A6B1B4 slot 0)
//   0x00589B70 Tile::GetMenuByClass(id), cdecl; 0x005898F0 Tile::GetMenu
//   0x00583CF0 InterfaceManager::ClearTimer(index), cdecl
//   0x00484420 ItemChange(object, count), thiscall ret 8; 0x00484470 its
//              destructor; 0x00401F00 / 0x00401F20 the game heap's allocate
//              (size) and free (pointer), cdecl
//   0x0044A750 TESDataHandler::DoesPotionMatch(potion), thiscall ret 4, on
//              the data handler at [0x00B33A98]
constexpr UInt32 kAlchemyCreate = 0x00593810;
constexpr UInt32 kUpdateIngredient = 0x00594F00;
constexpr UInt32 kCreatePotion = 0x00594CA0;
constexpr UInt32 kMenuByClass = 0x00589B70;
constexpr UInt32 kTileGetMenu = 0x005898F0;
constexpr UInt32 kClearTimer = 0x00583CF0;
constexpr UInt32 kItemChangeMake = 0x00484420;
constexpr UInt32 kItemChangeEnd = 0x00484470;
constexpr UInt32 kHeapAllocate = 0x00401F00;
constexpr UInt32 kHeapFree = 0x00401F20;
constexpr UInt32 kDoesPotionMatch = 0x0044A750;
constexpr UInt32 kDataHandlerPointer = 0x00B33A98;
constexpr UInt32 kAlchemySlot = 0x00B3B270;
constexpr UInt32 kAlchemyMenuClass = 0x410;
constexpr UInt32 kMenuBackgroundFlag = 0x00B42D54;

// InterfaceManager's fields (InterfaceManager.h; the stack at +0xE0 as
// GameAddresses.h has it).
constexpr UInt32 kImMenuMode = 0x08;
constexpr UInt32 kImLockForFade = 0x09;
constexpr UInt32 kImOverTile = 0x98;
constexpr UInt32 kImOverMenu = 0x9C;
constexpr UInt32 kImTopMenu = 0xAC;
constexpr UInt32 kImTimers = 0x130;
constexpr UInt32 kTimerNext = 0x10;

constexpr UInt16 kTraitUser1 = 0x0FAF;

bool Looks(UInt32 address) { return mem::LooksLikeObjectAddress(address); }
UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }

struct Entry {
	UInt32 address;
	UInt8 bytes[6];
};
const Entry kEntries[] = {
	{kAlchemyCreate, {0x81, 0xEC, 0x18, 0x01, 0x00, 0x00}}, {kUpdateIngredient, {0x81, 0xEC, 0x0C, 0x01, 0x00, 0x00}},
	{kCreatePotion, {0x6A, 0xFF, 0x68, 0x7B, 0xAD, 0x9C}},  {kClearTimer, {0xA1, 0xE0, 0xA6, 0xB3, 0x00, 0x8B}},
	{0x005936F0, {0x56, 0x8B, 0xF1, 0xE8, 0xC8, 0xFA}},     {kItemChangeMake, {0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B}},
	{kItemChangeEnd, {0x56, 0x8B, 0xF1, 0x8B, 0x0E, 0x85}}, {kHeapAllocate, {0x8B, 0x44, 0x24, 0x04, 0x6A, 0x01}},
	{kHeapFree, {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0}},      {kMenuByClass, {0x8B, 0x44, 0x24, 0x04, 0x8D, 0x88}},
	{kTileGetMenu, {0x56, 0x8B, 0xF1, 0x85, 0xF6, 0x74}},
};

UInt32 AlchemyMenuTile() { return reinterpret_cast<UInt32(__cdecl*)(UInt32)>(kMenuByClass)(kAlchemyMenuClass); }

UInt32 MenuOfTile(UInt32 tile) {
	using GetMenuFn = UInt32(__fastcall*)(UInt32, void*);
	return Looks(tile) ? reinterpret_cast<GetMenuFn>(kTileGetMenu)(tile, nullptr) : 0;
}

UInt32 MakeItemChange(UInt32 form, SInt32 count) {
	const UInt32 memory = reinterpret_cast<UInt32(__cdecl*)(UInt32)>(kHeapAllocate)(0x0C);
	if (memory != 0) {
		using MakeFn = void(__fastcall*)(UInt32, void*, UInt32, SInt32);
		reinterpret_cast<MakeFn>(kItemChangeMake)(memory, nullptr, form, count);
	}
	return memory;
}

void EndItemChange(UInt32 change) {
	if (change != 0) {
		reinterpret_cast<void(__fastcall*)(UInt32, void*)>(kItemChangeEnd)(change, nullptr);
		reinterpret_cast<void(__cdecl*)(UInt32)>(kHeapFree)(change);
	}
}

}  // namespace

bool EntriesAsRead() {
	static int s_verified = 0;
	if (s_verified == 0) {
		s_verified = 1;
		for (const Entry& e : kEntries) {
			if (!mem::Verify(e.address, e.bytes, sizeof(e.bytes))) {
				mem::ReportForeignCode("Alchemy menu", e.address);
				OBVR_LOG("Alchemy menu: the code at %08X is not as read - the unseen menu is never made", e.address);
				s_verified = -1;
			}
		}
	}
	return s_verified > 0;
}

UInt32 FormIdOfForm(UInt32 form) { return Looks(form) ? Read(form + addr::kFormIdOffset) : 0; }

UInt32 LookupForm(UInt32 id) {
	using LookupFn = UInt32(__cdecl*)(UInt32);
	return id != 0 ? reinterpret_cast<LookupFn>(0x0046B250)(id) : 0;
}

alchemy::InterfaceState ReadInterface() {
	alchemy::InterfaceState s;
	const UInt32 im = Read(addr::kInterfaceManagerPointer);
	if (!Looks(im)) {
		return s;
	}
	for (UInt32 i = 0; i < alchemy::kStackSlots; ++i) {
		s.stack[i] = static_cast<SInt32>(Read(im + addr::kInterfaceMenuStackOffset + i * 4));
	}
	s.overTile = Read(im + kImOverTile);
	s.overMenu = Read(im + kImOverMenu);
	s.topMenu = Read(im + kImTopMenu);
	s.menuMode = *reinterpret_cast<const UInt8*>(im + kImMenuMode);
	s.lockForFade = *reinterpret_cast<const UInt8*>(im + kImLockForFade);
	s.menuBackground = *reinterpret_cast<const UInt8*>(kMenuBackgroundFlag);
	const UInt32 head = Read(im + kImTimers);
	for (UInt32 t = Looks(head) ? Read(head + kTimerNext) : 0; Looks(t) && s.timers < 256; t = Read(t + kTimerNext)) {
		++s.timers;
	}
	s.alchemyMenuLoaded = Looks(AlchemyMenuTile());
	return s;
}

// The fields the take-down may leave changed, put back as they were. The
// timers are not (the menu's own is cleared before it goes).
void RestoreInterface(const alchemy::InterfaceState& s) {
	const UInt32 im = Read(addr::kInterfaceManagerPointer);
	if (!Looks(im)) {
		return;
	}
	for (UInt32 i = 0; i < alchemy::kStackSlots; ++i) {
		*reinterpret_cast<SInt32*>(im + addr::kInterfaceMenuStackOffset + i * 4) = s.stack[i];
	}
	*reinterpret_cast<UInt32*>(im + kImOverTile) = s.overTile;
	*reinterpret_cast<UInt32*>(im + kImOverMenu) = s.overMenu;
	*reinterpret_cast<UInt32*>(im + kImTopMenu) = s.topMenu;
	*reinterpret_cast<UInt8*>(im + kImMenuMode) = s.menuMode;
	*reinterpret_cast<UInt8*>(im + kImLockForFade) = s.lockForFade;
	*reinterpret_cast<UInt8*>(kMenuBackgroundFlag) = s.menuBackground;
}

UInt32 OpenAlchemyMenu() {
	const UInt32 menu = MenuOfTile(AlchemyMenuTile());
	return Looks(menu) && Read(menu) == kAlchemyMenuVtable ? menu : 0;
}

UnseenMenu MakeUnseen(UInt32 mortarBase) {
	UnseenMenu m;
	m.mortarChange = MakeItemChange(mortarBase, 1);
	using CreateFn = UInt32(__cdecl*)(UInt32, UInt32, UInt32, UInt32);
	const UInt32 tile = reinterpret_cast<CreateFn>(kAlchemyCreate)(m.mortarChange, 0, 0, 0);
	const UInt32 menu = MenuOfTile(tile);
	if (!Looks(menu) || Read(menu) != kAlchemyMenuVtable) {
		OBVR_LOG("Alchemy menu: the menu was not made (tile %08X, menu %08X)", tile, menu);
		if (!Looks(menu)) {
			EndItemChange(m.mortarChange);
		}
		m.mortarChange = 0;
		return m;
	}
	m.menu = menu;
	return m;
}

// As RepairMenu::SelectIngredient (0x005D0A20) sets a slot: the old entry
// deleted, a new one with the pack's count, UpdateIngredient on the slot.
void FillIngredients(UInt32 menu, const UInt32* ingredientForms, UInt32 count) {
	using UpdateFn = void(__fastcall*)(UInt32, void*, bool);
	for (UInt32 i = 0; i < count && i < alchemy::kBowlSlots; ++i) {
		UInt32* const slot = reinterpret_cast<UInt32*>(menu + kMenuIngredients + i * 4);
		EndItemChange(*slot);
		const SInt32 have = static_cast<SInt32>(PlayerItemCount(reinterpret_cast<UInt8*>(ingredientForms[i])));
		*slot = MakeItemChange(ingredientForms[i], have);
		*reinterpret_cast<SInt32*>(kAlchemySlot) = static_cast<SInt32>(i);
		reinterpret_cast<UpdateFn>(kUpdateIngredient)(menu, nullptr, i + 1 == count);
	}
}

float CreateButtonState(UInt32 menu) {
	float state = 0.0f;
	ReadTileNumber(reinterpret_cast<const void*>(Read(menu + kMenuCreateButton)), kTraitUser1, state);
	return state;
}

UInt32 CreatePotion(UInt32 menu) {
	const UInt32 potion = Read(menu + kMenuNewPotion);
	using MatchFn = UInt32(__fastcall*)(UInt32, void*, UInt32);
	const UInt32 match = reinterpret_cast<MatchFn>(kDoesPotionMatch)(Read(kDataHandlerPointer), nullptr, potion);
	const UInt32 made = Looks(match) ? match : potion;
	reinterpret_cast<void(__fastcall*)(UInt32, void*)>(kCreatePotion)(menu, nullptr);
	return made;
}

void TakeDown(UnseenMenu& m) {
	if (m.menu == 0) {
		return;
	}
	reinterpret_cast<void(__cdecl*)(UInt32)>(kClearTimer)(m.menu);
	using DeleteFn = void(__fastcall*)(UInt32, void*, UInt32);
	reinterpret_cast<DeleteFn>(Read(Read(m.menu)))(m.menu, nullptr, 1);
	EndItemChange(m.mortarChange);
	m = UnseenMenu{};
}

const char* TileText(UInt32 tile, UInt16 trait) {
	float number = 0.0f;
	const char* text = nullptr;
	return Looks(tile) && ReadTileTrait(reinterpret_cast<const void*>(tile), trait, number, text) && text != nullptr
	           ? text
	           : "";
}

}  // namespace obvr::game::alchemy_menu
