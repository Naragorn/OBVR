#pragma once

// How many games were loaded this session: xOBSE's kMessage_PostLoadGame (8,
// PluginAPI.h; obse/NativeMenuApi.h), counted by the listener OBVR already has
// on "OBSE" (game/SkillCredit.cpp OnObseMessage). A feature that keeps state
// about world references compares the count with the one it saw last: a load
// can bring the same cell, the same references and the same 3D back with the
// saved state laid over them (the alchemy bench's mortar after a load, harness
// 20261203-200043-slot1: its reference and node unchanged, the mortar moved).

#include "core/Types.h"

namespace obvr::game {

void NoteGameLoaded();
UInt32 GameLoadCount();

}  // namespace obvr::game
