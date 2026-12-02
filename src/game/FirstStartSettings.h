#pragma once

#include "ui/FirstStart.h"

namespace obvr::game {

// The start guide's choices that are settings - which hand holds the weapon,
// how the player runs: written to the INI and taken into the running config,
// said in the log. Any other choice does nothing here. Split out of
// game/NativeMenuPrototype.cpp, unchanged, to make room in its Tick for the
// pages handed over in one window (docs/flicker-inventory.md OB-1).
void SaveFirstStartChoice(ui::FirstStartChoice choice);

}  // namespace obvr::game
