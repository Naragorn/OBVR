#pragma once

#include "core/Types.h"
#include "game/InputRoute.h"
#include "vr/HandInput.h"
#include "vr/StickTurnLogic.h"

namespace obvr::game {

// The keys the hand-tracked mode presses on the player's behalf, as
// virtual-key codes. Defaults are vanilla's bindings (UESP, Oblivion:Controls;
// Bethesda's own control list): attack and block on the mouse buttons, C to
// cast, Space to activate, Z to grab, E to jump, Ctrl to sneak, F to ready
// the weapon, Tab for the menus, Esc, F1 for the quick menu, WASD to move.
// With [Hands] KeysFromGame (the default) a control the player rebound in the
// game is pressed by the game's own key instead (game/GameKeys.h).
struct HandKeyMap {
	UInt32 attack = 0x01;      // VK_LBUTTON
	UInt32 block = 0x02;       // VK_RBUTTON
	UInt32 cast = 0x43;        // C
	UInt32 activate = 0x20;    // Space
	UInt32 grab = 0x5A;        // Z
	UInt32 jump = 0x45;        // E
	UInt32 sneak = 0x11;       // Ctrl
	UInt32 run = 0x10;         // Shift - Oblivion.ini [Controls] "Run=002AFFFF", scancode 0x2A
	UInt32 readyWeapon = 0x46; // F
	UInt32 menu = 0x09;        // Tab
	UInt32 escape = 0x1B;      // Esc
	UInt32 quickMenu = 0x70;   // F1
	UInt32 quickSave = 0x74;   // F5 - Oblivion.ini [Controls] "QuickSave=003FFFFF", scancode 0x3F
	UInt32 togglePov = 0x52;   // R - Oblivion.ini [Controls] "Toggle POV=001302FF", scancode 0x13
	UInt32 wait = 0x54;        // T - Oblivion.ini [Controls] "Rest=0014FFFF", scancode 0x14
	UInt32 forward = 0x57;     // W
	UInt32 back = 0x53;        // S
	UInt32 left = 0x41;        // A
	UInt32 right = 0x44;       // D
	// The hotkeys, Oblivion.ini [Controls] Quick1..Quick8 ("Quick1=0002FFFF").
	UInt32 quick[8] = {'1', '2', '3', '4', '5', '6', '7', '8'};
};

// The keys to press this frame: the configured ones, or with `fromGame` the
// ones the game's control map binds (game/GameKeys.h), read again whenever
// the map changes - the player rebinding in the Controls menu.
const HandKeyMap& HandKeysInGame(const HandKeyMap& configured, bool fromGame);

// Where everything below goes this frame (game/InputRoute.h), stepped once
// a frame before any of it: with the game's window in front through
// Windows; behind another window straight into the game's input
// (game/EngineInput.h); or nowhere. A step that leaves the Windows route
// lets go of what Windows holds for the hands first.
void SetHandControlsRoute(const InputRouteStep& step);

// Presses and releases the game's controls to match what the hands want.
// Through Windows only the edges are sent - a key already down is left
// down; mouse buttons go through mouse_event, keys through keybd_event with
// the key's US scan code (UsScanCode) - the form DirectInput sees, and the
// physical key the game's bindings name whatever the keyboard layout. Into
// the game's input the same keys are held by the same scan codes.
//
// The turn is a relative mouse movement: turnSpeed is mouse pixels a frame at
// 90 Hz at full deflection, and the pixels sent each frame follow the frame's
// real time (deltaSeconds), with the part under a pixel carried in turnState
// (vr/StickTurnLogic.h). A menu click is the left mouse button, which is
// what the game's cursor clicks with.
void ApplyHandControls(const vr::HandControlsWanted& wanted, const HandKeyMap& keys,
                       float turnSpeed, float deltaSeconds, vr::StickTurnState& turnState);

// Releases everything the mode is holding, on both routes. For switching the
// mode off and for a lost controller - a key held by nobody is the worst
// thing an input mode can leave behind.
void ReleaseHandControls(const HandKeyMap& keys);

// One key down or up, by its virtual key (the US scan code behind it, as
// the hand controls send theirs): the SteamVR keyboard's typing, a key a
// frame (vr/VrKeyboard.h, KeyTapQueue). Shift goes down with the key and up
// after it when `shift`. Outside the held-key bookkeeping: a tap is not a
// control held.
void TapKey(UInt32 virtualKey, bool shift, bool down);

// A relative mouse movement, for the laser cursor walking the game's cursor.
void MoveMouseBy(int dx, int dy);

// Mouse wheel notches, up positive - what scrolls the game's menu lists.
void ScrollMouseWheel(int notches);

}  // namespace obvr::game
