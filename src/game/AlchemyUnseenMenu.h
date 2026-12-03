#pragma once

// The game's own alchemy menu made unseen, used and taken down within one call
// (docs/alchemy-bench-spec.md, "Probe 2", route a): the probe's proven route,
// shared by the probe (game/AlchemyProbe.cpp) and the bench's Create
// (game/AlchemyBench.cpp). Moved out of the probe on 2026-12-03.
//
// Never call it from a render, never while a menu is up
// (alchemy::UnseenMenuAllowed). The take-down leaves menu mode and the menu
// background flag changed; RestoreInterface puts them back (the probe's runs:
// differences 000 after the restore).

#include "core/Types.h"
#include "game/AlchemyProbeLogic.h"

namespace obvr::game::alchemy_menu {

// AlchemyMenu's fields (the reconstructed source's AlchemyMenu.h).
constexpr UInt32 kMenuNameText = 0x2C;
constexpr UInt32 kMenuEffectList = 0x50;
constexpr UInt32 kMenuCreateButton = 0x58;
constexpr UInt32 kMenuMortar = 0x78;
constexpr UInt32 kMenuNewPotion = 0x94;
constexpr UInt32 kMenuWeight = 0x98;
constexpr UInt32 kMenuIngredientCount = 0x9C;
constexpr UInt32 kMenuIngredients = 0xB0;
constexpr UInt32 kAlchemyMenuVtable = 0x00A6B1B4;

// Every engine function used has its first bytes as read (said once in the
// log when not: then nothing here does anything).
bool EntriesAsRead();

alchemy::InterfaceState ReadInterface();
void RestoreInterface(const alchemy::InterfaceState& s);

// The game's alchemy menu open now (its own, from the inventory): the menu, or 0.
UInt32 OpenAlchemyMenu();

struct UnseenMenu {
	UInt32 menu = 0;          // the AlchemyMenu, 0 when it was not made
	UInt32 mortarChange = 0;  // OBVR's ItemChange for the mortar, freed at the take-down
};

// AlchemyMenu::Create with the mortar alone (alembic, calcinator, retort none).
UnseenMenu MakeUnseen(UInt32 mortarBase);

// The ingredients set as the menu's own selection sets them (the pack's count
// for each), the last one updating the effects.
void FillIngredients(UInt32 menu, const UInt32* ingredientForms, UInt32 count);

// The Create button's user1: 2 on (an effect shared), 1 off.
float CreateButtonState(UInt32 menu);

// The menu's own CreatePotion; answers the potion made (the match of one made
// before, or the new one), its base form.
UInt32 CreatePotion(UInt32 menu);

// The fade timer cleared, the menu deleted, the mortar's ItemChange freed.
void TakeDown(UnseenMenu& m);

// The text of a tile's trait, "" when unread.
const char* TileText(UInt32 tile, UInt16 trait);

UInt32 FormIdOfForm(UInt32 form);
UInt32 LookupForm(UInt32 id);

}  // namespace obvr::game::alchemy_menu
