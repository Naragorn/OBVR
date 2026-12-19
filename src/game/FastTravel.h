#pragma once

#include "core/Types.h"

namespace obvr::game {

// A fast travel to a map marker without the map, for the hand script's "fast-travel <marker>" line (OBNG's request,
// 2026-12-19: a player's game ends at every fast travel, and no scenario had ever travelled).
//
// Read in Oblivion.exe 1.2.0.416 (OBNG's rea-all 0x66f420.c, 0x6640d0.c, 0x5b8dc0.c; names from tes4decomp):
// - PlayerCharacter::FastTravel 0x0066F420, thiscall(player, marker), ret 4: the autosave when bSaveOnTravel is on,
//   the horse settled, the loading menu, the journey's hours run one by one, the actors and the player placed at the
//   marker, the horse brought after.
// - Its one caller is the map's travel question (MapMenu::HandleTravelResult 0x005B8DC0): the answer "yes" looks the
//   marker up, closes the menus, runs the interface's idle once so that they are gone, and calls it. So it starts
//   with no menu up and takes nothing from the map but the marker.
// - PlayerCharacter::CanFastTravel 0x006640D0, thiscall(player), bool: asked by the map before the question; a
//   refusal (combat, guards, damage, a script, too much carried, an interior) says why on the HUD.
//
// What this leaves out against a player's travel: the map menu itself, opened and closed.
//
// Has to run on the game's own loop (game/ConsoleLine.h RequestOnGameLoop): the travel draws the loading screen and
// loads cells before it returns. Every refusal is logged.
void FastTravelTo(UInt32 markerFormId);

}  // namespace obvr::game
