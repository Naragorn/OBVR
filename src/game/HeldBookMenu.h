#pragma once

// The game's side of reading a book held in the hand (vr/HeldBookRead.h;
// docs/inventory-tablet-spec.md section 36): what the held BOOK is, the two
// ways of opening its menu, the game's combat refusal, and the book menu's
// Take caught for the held book.
//
// Read in Oblivion.exe 1.2.416 (dumpbin of the EXE, the decompile export,
// 2026-11-29) [R]:
// - The BOOK's activation, its base form's ActivateActionForReference
//   (0x004B5720, thiscall on the BOOK, (ref, activator, a2, a3, a4), ret 14h):
//   a magic scroll (flags +0x88 bit 0 and an enchantment at +0x64) or the
//   player's byte +0x10C set is taken (0x004B28E0, the item's pickup), the
//   +0x10C cleared after; else, for the player out of combat, it calls
//   0x0057B740(book, ref) (cdecl, add esp 8, at 0x004B57D9) to read it, counts
//   it (player +0x69C) and teaches a skill book once (0x004B52D0, 0x00668070,
//   the BOOK's +0x89 set to 0xFF). In combat (the actor's vtable +0x334 with
//   1) and out of menu mode it shows sCanNotReadBook ("You cannot read a
//   book/scroll during combat!", the setting at 0x00B38A68, named at
//   0x00A60024) through 0x0057ACC0(text, 0, 1, [0x00A30634]) and reads nothing.
// - 0x0057B740 does nothing unless the interface manager (0x00582160) has its
//   +0x1C and its menu root (+0x68) whose user0 (0xFAE) is 2.0 (what that
//   value means is not identified); then it closes a book menu already up and
//   tail-jumps to 0x005962C0(book, ref), which builds the menu from
//   book_menu.xml (0x00596020 sets its look and Take). Neither casts, uses or
//   takes anything.
// - The book menu's vtable at 0x00A6B334 (its RTTI locator 0x00AC1ECC before
//   it; +0x34 0x00595C30 answers 0x402): +0x0C HandleClick 0x00595FC0
//   (thiscall (id, tile), ret 8): id 31 (Exit) closes it (0x00595F30), id 32
//   (Take) calls the player's pickup (vtable +0x2CC) on the menu's reference
//   (+0x30) with its ExtraCount (0x0041E860), then closes it.
// - The player's byte +0x10C is written only 0 in the EXE (the constructor at
//   0x0066A8DB, after the take at 0x004B58A6) - a search of the disassembly
//   for byte writes at +0x10C, register and immediate sources.

#include "core/Types.h"

namespace obvr::game {

struct HeldBookFacts {
	bool isBook = false;     // the base form is a BOOK (0x15)
	bool scroll = false;     // the scroll flag (+0x88 bit 0): a note, a letter or a magic scroll
	bool enchanted = false;  // and an enchantment (+0x64): a magic scroll
	UInt32 formId = 0;
};

HeldBookFacts ReadHeldBookFacts(UInt32 ref);

// The player in combat, as the BOOK's activation asks (vtable +0x334, 1).
bool PlayerInCombatForBook();

// The player's +0x10C: the BOOK's activation would take, not read.
bool PlayerActivationTakesBook();

// Opens the book menu for `ref` as the player's activate control does:
// TESObjectREFR::Activate (0x004DD260) with (player, 0, 0, 1). Its answer.
bool OpenBookByActivation(UInt32 ref);

// Opens the book menu for `ref` straight (0x0057B740) - a magic scroll, whose
// activation would take it. False when the code there is not what was read.
bool OpenBookMenuStraight(UInt32 ref);

// The game's own combat refusal: sCanNotReadBook on the HUD.
void SayCannotReadInCombat();

// The book menu's Take caught for one reference: installed once, the vtable
// slot written over the game's own click (0x00595FC0) or over another mod's
// that sits there already - MenuQue's, in the harness and in Nadi's Windows
// game alike (2026-11-29/30: "the book menu's click ... is 79A50620" and
// "53410620", both +0x0620 into the same DLL), which is then called for every
// click as the game's would be. False when the slot holds neither the game's
// code nor a loaded module's (nothing written then).
bool InstallBookTakeGuard();

// The reference whose Take is caught (0 none). Its Take closes the menu as
// Exit does and is latched instead of taking.
void GuardBookTake(UInt32 ref);

// Take pressed for the guarded reference since the last call.
bool TakeBookTakeClick();

// The book menu in the interface manager's stack.
bool BookMenuInStack();

// The world's book hidden while its page is in the hand (vr/HeldBookRead.h):
// its 3D root's app-culled bit, set on a live reference and cleared through
// the same reference only while it is still the one hidden (game/
// RefFingerprint.h) - never through a reference taken meanwhile. A bit the
// node had already is left as it was. The answer: the bit is as asked.
bool HideHeldBook(UInt32 ref, bool hide);

// The hidden book was taken into the inventory: forgotten without a write
// (its reference is deleted and its memory reused).
void ForgetHiddenBook();

// While set, the player's controls read the grab key under a menu
// (game/MenuPausePolicy.h PlayerControlReadUnderMenu).
void NoteHeldBookGrabKept(bool kept);
bool HeldBookGrabKept();

}  // namespace obvr::game
