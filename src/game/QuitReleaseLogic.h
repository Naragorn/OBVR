#pragma once

#include "core/Types.h"

namespace obvr::game::quit_release {

// The game's way out, read in Oblivion.exe 1.2.0.416: the main loop left
// (quitGame set by the console's qqq, either menu or SteamVR's quit),
// 0x0040F488 stops the loader and then calls one clean-up after the other.
// This is the first call without arguments (MoviePlayer::Shutdown, cdecl).
// The scene goes later, at 0x0040F511, the shaders later still.
constexpr UInt32 kShutdownCall = 0x0040F4A5;
constexpr UInt32 kMovieShutdown = 0x00410B80;
constexpr UInt8 kShutdownCallBytes[] = {0xE8, 0xD6, 0x16, 0x00, 0x00};

}  // namespace obvr::game::quit_release
