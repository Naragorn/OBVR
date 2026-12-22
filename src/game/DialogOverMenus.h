#pragma once

namespace obvr::game {

// A conversation opening over the player's own menus closes them first
// (Nadi's headset run, 2026-12-21: a guard ran up and forced his dialogue
// while the tablet's inventory was up - the inventory and the dialogue stood
// on the big screen together, and the inventory came back after it).
//
// The world runs behind the tablet, a reached container and a lock, so an
// actor can walk up and greet; in vanilla those menus pause him. The dialogue
// menu's creation (0x0059ED30) is where every conversation
// starts, the greeting of an actor and the player's own activation alike, so
// the menus are closed there, before the dialogue joins the stack. Which
// ones: MenuPausePolicy.h, MenusGiveWayToDialogue.
//
// Asked once a frame with whether any menu runs the world; the entry is
// taken the first time one does.
void ApplyDialogOverMenus(bool worldRunsBehindMenus);

}  // namespace obvr::game
