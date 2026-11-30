#pragma once

// The main menu's two notices of OBVR's native windows (game/NativeMenuPrototype.cpp
// steps them): the install self-check's problems and the update notice.

#include "core/Types.h"

namespace obvr::game {

// Each a native window with an OK, once per start and only over the main
// menu: the install self-check's problems (game/SelfCheck.h) first, then the
// update notice (ui::StepUpdateWindow: the answer from GitHub or
// Debug.ForceUpdateNotice behind it). `root`: the generic window standing in
// the way; `busy`: the walkthrough, the guide, its comfort page, the settings
// or the controls card under way. True while one of them waits or has just
// opened - the rest of the tick then waits.
bool StepMainMenuNotices(UInt32 top, void* root, bool busy);

}  // namespace obvr::game
