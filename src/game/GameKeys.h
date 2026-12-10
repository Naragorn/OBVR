#pragma once

#include "core/Types.h"
#include "game/HandControls.h"
#include "game/KeyScanCodes.h"

namespace obvr::game {

// The hand keys follow the game's own control map ([Hands] KeysFromGame).
//
// OBVR presses the game's controls as keys, and until 2026-12-10 took the
// keys from OBVR.ini alone - vanilla's defaults. A player whose Oblivion.ini
// binds the controls otherwise got another control for every press: a tester
// with Toggle POV on F saw the view flip to third person and back each time
// a weapon was sheathed at a holster, because the sheathe's "ready weapon"
// tap pressed F (Discord, 2026-12-09; his log shows "ready weapon sent"
// before every "Camera: switched", the weapon still drawn each time).
//
// The control map is OSInputGlobals' (the OSGlobals at 0x00B33398, its input
// at +0x20): three devices of 29 bytes from +0x1B7E - keyboard, mouse,
// joystick - one byte a control in ui/ControlPhrase.h's order, 0xFF for
// nothing bound (GetUserAction 0x00403520 reads exactly these). A keyboard
// byte is a DirectInput scan code, a mouse byte the button's index (0 left,
// 1 right).
inline constexpr UInt32 kGameControlCount = 29;
inline constexpr UInt32 kGameControlMapOffset = 0x1B7E;
inline constexpr UInt32 kOsGlobalsInputOffset = 0x20;
inline constexpr UInt8 kGameControlUnbound = 0xFF;

// The virtual key that sends a DirectInput scan code through HandControls:
// UsScanCode's inverse for the plain keys, the extended keys by name. 0 for
// a scan code OBVR has no key for.
inline UInt32 VirtualKeyForScan(UInt32 scan) {
	switch (scan) {
	case 0x9D: return 0xA3;  // right Ctrl
	case 0xB8: return 0xA5;  // right Alt
	case 0xC7: return 0x24;  // Home
	case 0xC8: return 0x26;  // Up
	case 0xC9: return 0x21;  // Page Up
	case 0xCB: return 0x25;  // Left
	case 0xCD: return 0x27;  // Right
	case 0xCF: return 0x23;  // End
	case 0xD0: return 0x28;  // Down
	case 0xD1: return 0x22;  // Page Down
	case 0xD2: return 0x2D;  // Insert
	case 0xD3: return 0x2E;  // Delete
	default: break;
	}
	if (scan == 0 || scan >= 0x80) {
		return 0;
	}
	for (UInt32 key = 0x08; key <= 0xDE; ++key) {
		if (!IsExtendedKey(key) && UsScanCode(key) == scan) {
			return key;
		}
	}
	return 0;
}

// Whether the game's map binds this virtual key to the control already.
inline bool GameBindsKey(UInt32 virtualKey, UInt8 gameKey, UInt8 gameMouse) {
	if (virtualKey == 0x01 || virtualKey == 0x02) {
		return gameMouse == virtualKey - 1;
	}
	if (gameKey == kGameControlUnbound) {
		return false;
	}
	return (!IsExtendedKey(virtualKey) && UsScanCode(virtualKey) == gameKey) || VirtualKeyForScan(gameKey) == virtualKey;
}

// The key to press for one control: the configured one while the game binds
// it, else the game's keyboard key, else its left or right mouse button; the
// configured one again when the game binds nothing OBVR can press (`known`
// false then, for the log).
inline UInt32 KeyForControl(UInt32 configured, UInt8 gameKey, UInt8 gameMouse, bool* known = nullptr) {
	if (known != nullptr) {
		*known = true;
	}
	if (GameBindsKey(configured, gameKey, gameMouse)) {
		return configured;
	}
	const UInt32 fromKeyboard = gameKey != kGameControlUnbound ? VirtualKeyForScan(gameKey) : 0;
	if (fromKeyboard != 0) {
		return fromKeyboard;
	}
	if (gameMouse == 0 || gameMouse == 1) {
		return gameMouse + 1;
	}
	if (known != nullptr) {
		*known = false;
	}
	return configured;
}

// The configured keys with every control's key taken from the game's map
// (keyboard and mouse, 29 bytes each). Escape is no control and stays.
// `unknown` counts the controls the game binds to nothing OBVR can press.
inline HandKeyMap HandKeysFromGame(const HandKeyMap& configured, const UInt8* keyboard, const UInt8* mouse,
                                   UInt32* unknown = nullptr) {
	HandKeyMap out = configured;
	UInt32 missed = 0;
	const auto take = [&](UInt32& key, UInt32 control) {
		bool known = true;
		key = KeyForControl(key, keyboard[control], mouse[control], &known);
		missed += known ? 0 : 1;
	};
	take(out.forward, 0);
	take(out.back, 1);
	take(out.left, 2);
	take(out.right, 3);
	take(out.attack, 4);
	take(out.activate, 5);
	take(out.block, 6);
	take(out.cast, 7);
	take(out.readyWeapon, 8);
	take(out.sneak, 9);
	take(out.run, 10);
	take(out.jump, 13);
	take(out.togglePov, 14);
	take(out.menu, 15);
	take(out.wait, 16);
	take(out.quickMenu, 17);
	for (UInt32 n = 0; n < 8; ++n) {
		take(out.quick[n], 18 + n);
	}
	take(out.quickSave, 26);
	take(out.grab, 28);
	if (unknown != nullptr) {
		*unknown = missed;
	}
	return out;
}

}  // namespace obvr::game
