#pragma once

// The decisions of the alchemy probe (Debug.AlchemyProbe, docs/alchemy-bench-
// spec.md "Probe 1" and "Probe 2"), kept apart from the engine so the tests
// cover them: which probe a hand script's mark asks for, the bowl's rules as
// the game's alchemy menu has them, and what a menu made and taken down again
// left changed in the interface.

#include "core/Types.h"

namespace obvr::game::alchemy {

// What a mark asks of the probe, by its name's start:
//   alchemy-tree     the node tree of every apparatus near the player
//   alchemy-predict  the potion of the ingredients given (menu made unseen)
//   alchemy-create   the same, then the menu's own Create
//   alchemy-menu     the open alchemy menu's ingredients set, its tiles read
//   alchemy-after    the interface's state a frame or more later
enum class ProbeAction : UInt8 { None, Tree, Predict, Create, ReadOpenMenu, After };

inline bool MarkStartsWith(const char* mark, const char* prefix) {
	if (mark == nullptr) {
		return false;
	}
	for (; *prefix != '\0'; ++mark, ++prefix) {
		if (*mark != *prefix) {
			return false;
		}
	}
	return true;
}

inline ProbeAction ActionOfMark(const char* mark) {
	if (MarkStartsWith(mark, "alchemy-tree")) {
		return ProbeAction::Tree;
	}
	if (MarkStartsWith(mark, "alchemy-predict")) {
		return ProbeAction::Predict;
	}
	if (MarkStartsWith(mark, "alchemy-create")) {
		return ProbeAction::Create;
	}
	if (MarkStartsWith(mark, "alchemy-menu")) {
		return ProbeAction::ReadOpenMenu;
	}
	if (MarkStartsWith(mark, "alchemy-after")) {
		return ProbeAction::After;
	}
	return ProbeAction::None;
}

// Up to `capacity` form ids from a text of hexadecimal ids separated by
// spaces or commas ("0001D05A 00033663"); a word that is not hexadecimal or
// runs past eight digits ends the list there. Answers how many were read.
inline UInt32 ParseFormIds(const char* text, UInt32* out, UInt32 capacity) {
	UInt32 count = 0;
	if (text == nullptr || out == nullptr) {
		return 0;
	}
	while (*text != '\0' && count < capacity) {
		while (*text == ' ' || *text == ',' || *text == '\t') {
			++text;
		}
		if (*text == '\0') {
			break;
		}
		UInt32 value = 0;
		UInt32 digits = 0;
		for (; *text != '\0' && *text != ' ' && *text != ',' && *text != '\t'; ++text, ++digits) {
			const char c = *text;
			const int nibble = c >= '0' && c <= '9'   ? c - '0'
			                   : c >= 'a' && c <= 'f' ? c - 'a' + 10
			                   : c >= 'A' && c <= 'F' ? c - 'A' + 10
			                                          : -1;
			if (nibble < 0 || digits >= 8) {
				return count;
			}
			value = (value << 4) | static_cast<UInt32>(nibble);
		}
		out[count++] = value;
	}
	return count;
}

// The menu's four ingredient slots (AlchemyMenu::pIngredientItem[4], 0x00594F00)
// and its rule that a kind is chosen once (RepairMenu::SelectIngredient
// 0x005D0A20 moves a kind already in another slot out of it).
constexpr UInt32 kBowlSlots = 4;

enum class BowlVerdict : UInt8 { Takes, NotIngredient, AlreadyIn, Full };

inline BowlVerdict BowlTakes(const UInt32* kinds, UInt32 count, UInt32 kind, bool isIngredient) {
	if (!isIngredient || kind == 0) {
		return BowlVerdict::NotIngredient;
	}
	for (UInt32 i = 0; i < count && i < kBowlSlots; ++i) {
		if (kinds[i] == kind) {
			return BowlVerdict::AlreadyIn;
		}
	}
	return count >= kBowlSlots ? BowlVerdict::Full : BowlVerdict::Takes;
}

// Whether the menu's Create may be pressed in code: only while its own button
// is on. UpdateListofEffects (0x00593CD0) sets the button's user1 to 2 when the
// potion has an effect and to 1 when it has none; CreatePotion (0x00594CA0)
// itself checks nothing and would add a potion without an effect.
inline bool CreateAllowed(float createButtonUser1) { return createButtonUser1 == 2.0f; }

// The interface's state a menu's making and taking down touches (the
// reconstructed source's AddToEnterStack 0x0057D640, PopFromEnterStack
// 0x0057CFE0, Menu::SetMenuTile 0x00584880, Menu::PrepForVisibility 0x00585190,
// InterfaceManager::NewTimer 0x00584300), read before and after.
constexpr UInt32 kStackSlots = 10;

struct InterfaceState {
	SInt32 stack[kStackSlots] = {};  // InterfaceManager +0xE0
	UInt32 overTile = 0;             // +0x98
	UInt32 overMenu = 0;             // +0x9C
	UInt32 topMenu = 0;              // +0xAC
	UInt32 timers = 0;               // the timer list's length (+0x130)
	UInt8 menuMode = 0;              // +0x08, 1 is no menu
	UInt8 lockForFade = 0;           // +0x09
	UInt8 menuBackground = 0;        // g_bMenuBGActive 0x00B42D54
	bool alchemyMenuLoaded = false;  // a tile menu of class 0x410 registered
};

// Each field that differs, as a bit: the stack 1, over tile 2, over menu 4,
// top menu 8, timers 16, menu mode 32, lock 64, background 128, the alchemy
// menu 256. 0 when the two are the same.
inline UInt32 InterfaceDifferences(const InterfaceState& a, const InterfaceState& b) {
	UInt32 bits = 0;
	for (UInt32 i = 0; i < kStackSlots; ++i) {
		if (a.stack[i] != b.stack[i]) {
			bits |= 1u;
		}
	}
	bits |= a.overTile != b.overTile ? 2u : 0u;
	bits |= a.overMenu != b.overMenu ? 4u : 0u;
	bits |= a.topMenu != b.topMenu ? 8u : 0u;
	bits |= a.timers != b.timers ? 16u : 0u;
	bits |= a.menuMode != b.menuMode ? 32u : 0u;
	bits |= a.lockForFade != b.lockForFade ? 64u : 0u;
	bits |= a.menuBackground != b.menuBackground ? 128u : 0u;
	bits |= a.alchemyMenuLoaded != b.alchemyMenuLoaded ? 256u : 0u;
	return bits;
}

// The stack's depth: the ids before the first empty slot.
inline UInt32 StackDepth(const InterfaceState& s) {
	UInt32 depth = 0;
	while (depth < kStackSlots && s.stack[depth] != 0) {
		++depth;
	}
	return depth;
}

// Whether the unseen menu may be made now: never while the game's own alchemy
// menu is up (AlchemyMenu::Create 0x00593810 deletes an alchemy menu already
// loaded), never in menu mode (a menu of the player's under it), and only
// with a mortar and at least one ingredient.
enum class UnseenVerdict : UInt8 { Go, AlchemyMenuUp, InMenu, NoMortar, NoIngredient };

inline UnseenVerdict UnseenMenuAllowed(const InterfaceState& now, bool haveMortar, UInt32 ingredients) {
	if (now.alchemyMenuLoaded) {
		return UnseenVerdict::AlchemyMenuUp;
	}
	if (now.menuMode != 1 || StackDepth(now) != 0) {
		return UnseenVerdict::InMenu;
	}
	if (!haveMortar) {
		return UnseenVerdict::NoMortar;
	}
	return ingredients == 0 ? UnseenVerdict::NoIngredient : UnseenVerdict::Go;
}

}  // namespace obvr::game::alchemy
