#pragma once

// The engine side of OBVR's native windows (game/NativeMenuPrototype.cpp):
// xOBSE's console that runs MenuQue's and xOBSE's menu commands, MenuQue's
// button poll, and what the game holds of the generic window - its root in
// the tile menu array, the top of the menu stack, the window's fade state and
// the interface's menu mode. Split from the host so its windows' steps fit
// their files; nothing here decides anything.

#include "core/Types.h"

namespace obvr::obse {
struct ConsoleApi;
}

namespace obvr::game::native {

// xOBSE's console interface, set once at the install.
void SetConsole(obse::ConsoleApi* console);

// One console line (MenuQue's or xOBSE's menu commands); the first eight
// failures are logged with the line.
bool Run(const char* command);
// A string or a number into the generic window's trait (NativeTextCommand,
// NativeFloatCommand), through Run.
bool Text(const char* trait, const char* text);
bool Number(const char* trait, int value);

// A file under the game's folder.
bool AssetExists(const char* name);

// MenuQue v16b present, its poll verified, and OBVR's window XMLs there: the
// poll is taken from the module then. False with the reason logged.
bool CheckBackend();
// MenuQue's internal poll of the generic window's last button (-1 for none).
bool Poll(int* button);

// A menu's TileMenu in the game's tile menu array by its id (game/MenuType.h),
// null for none.
void* MenuRoot(UInt32 id);
// The generic menu's.
void* GenericRoot();
// The id on top of the interface's menu stack, 0 for none.
UInt32 TopMenu();
// The fade state of the generic window `root` (its Menu at TileMenu+0x44,
// the state at Menu+0x24; ui/NativeHandOver.h names the values), 0 when it
// cannot be read.
UInt32 GenericMenuState(const void* root);
// The interface manager's mode byte (+0x08: 1 the game, 3 a menu opening,
// 2 or 5 menu mode, 4 leaving) and whether a menu still fades (+0x09), for
// the trace; false with no manager.
bool InterfaceMode(UInt8& mode, UInt8& fading);

}  // namespace obvr::game::native
