#include "game/HandControls.h"

#include <cstring>

#include "core/Log.h"
#include "game/EngineInput.h"
#include "game/GameAddresses.h"
#include "game/GameKeys.h"
#include "game/KeyScanCodes.h"
#include "game/NativeMenuPrototype.h"
#include "platform/Win32Min.h"
#include "ui/NativeHandOver.h"

namespace obvr::game {
namespace {

// Where this frame's controls go (SetHandControlsRoute).
InputRoute g_route = InputRoute::Windows;

// Which keys OBVR itself put down through Windows, by virtual-key code.
// Bounded: the map has fifteen entries and nothing else is ever pressed from
// here.
constexpr UInt32 kHeldSlots = 16;
UInt32 g_heldKeys[kHeldSlots] = {};
UInt32 g_heldCount = 0;

bool IsHeld(UInt32 key) {
	for (UInt32 i = 0; i < g_heldCount; ++i) {
		if (g_heldKeys[i] == key) {
			return true;
		}
	}
	return false;
}

void RememberHeld(UInt32 key) {
	if (g_heldCount < kHeldSlots && !IsHeld(key)) {
		g_heldKeys[g_heldCount++] = key;
	}
}

void ForgetHeld(UInt32 key) {
	for (UInt32 i = 0; i < g_heldCount; ++i) {
		if (g_heldKeys[i] == key) {
			g_heldKeys[i] = g_heldKeys[g_heldCount - 1];
			--g_heldCount;
			return;
		}
	}
}

void SendKey(UInt32 key, bool down) {
	if (key == 0x01) {
		mouse_event(down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
		return;
	}
	if (key == 0x02) {
		mouse_event(down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
		return;
	}
	// The US scan code: the game binds physical keys, named for a US
	// keyboard (see KeyScanCodes.h). The layout only for keys not in the table.
	UInt32 scan = UsScanCode(key);
	if (scan == 0) {
		scan = MapVirtualKeyA(key, MAPVK_VK_TO_VSC);
	}
	keybd_event(static_cast<UInt8>(key), static_cast<UInt8>(scan),
	            KEYEVENTF_SCANCODE | (IsExtendedKey(key) ? KEYEVENTF_EXTENDEDKEY : 0) |
	                (down ? 0 : KEYEVENTF_KEYUP),
	            0);
}

// Lets go of every key OBVR put down through Windows.
void ReleaseWindowsHeld() {
	while (g_heldCount > 0) {
		const UInt32 key = g_heldKeys[g_heldCount - 1];
		SendKey(key, false);
		--g_heldCount;
	}
}

// Brings one key to the wanted state, sending nothing when it is there.
void SetKey(UInt32 key, bool wanted) {
	if (key == 0) {
		return;
	}
	if (g_route == InputRoute::Engine) {
		EngineHoldKey(key, wanted);
		return;
	}
	if (g_route == InputRoute::Off) {
		return;
	}
	const bool held = IsHeld(key);
	if (wanted && !held) {
		SendKey(key, true);
		RememberHeld(key);
	} else if (!wanted && held) {
		SendKey(key, false);
		ForgetHeld(key);
	}
}

}  // namespace

void SetHandControlsRoute(const InputRouteStep& step) {
	if (step.releaseWindowsKeys) {
		ReleaseWindowsHeld();
	}
	SetEngineInputActive(step.engineInject);
	g_route = step.route;
}

void TapKey(UInt32 virtualKey, bool shift, bool down) {
	if (g_route == InputRoute::Engine) {
		// Held in the game's state for the frame, like a key: what reads the
		// state takes it. A text field reads the keyboard's buffered events
		// instead (0x005834B9), which only Windows feeds - so typing reaches
		// a field only with the game in front.
		if (shift) {
			EngineHoldKey(0x10, down);
		}
		EngineHoldKey(virtualKey, down);
		return;
	}
	if (g_route == InputRoute::Off) {
		return;
	}
	if (down) {
		if (shift) {
			SendKey(0x10, true);
		}
		SendKey(virtualKey, true);
		return;
	}
	SendKey(virtualKey, false);
	if (shift) {
		SendKey(0x10, false);
	}
}

void ApplyHandControls(const vr::HandControlsWanted& wanted, const HandKeyMap& keys,
                       float turnSpeed, float deltaSeconds, vr::StickTurnState& turnState) {
	SetKey(keys.attack, wanted.attack || wanted.menuClick);
	SetKey(keys.block, wanted.block);
	SetKey(keys.cast, wanted.cast);
	SetKey(keys.activate, wanted.activate);
	SetKey(keys.grab, wanted.grab);
	SetKey(keys.jump, wanted.jump);
	SetKey(keys.sneak, wanted.sneak);
	SetKey(keys.run, wanted.run);
	SetKey(keys.readyWeapon, wanted.readyWeapon);
	SetKey(keys.menu, wanted.menu);
	// Over a window of OBVR's a menu's Escape is that window's back, not the game's pause menu over it
	// (ui::EscapeIsWindowBack; docs/flicker-inventory.md NM-3).
	const bool back = ui::EscapeIsWindowBack(wanted.escape, wanted.escape && NativeWindowTakesEscape());
	if (back) {
		RequestNativeWindowBack();
	}
	SetKey(keys.escape, wanted.escape && !back);
	SetKey(keys.quickMenu, wanted.quickMenu);
	SetKey(keys.quickSave, wanted.quickSave);
	// The hotkeys' number keys, 1-8 (Oblivion.ini [Controls] Quick1..Quick8,
	// "Quick1=0002FFFF" - the scan codes UsScanCode gives '1'..'8').
	for (UInt8 n = 1; n <= 8; ++n) {
		SetKey(keys.quick[n - 1], wanted.quickKey == n);
	}
	SetKey(keys.togglePov, wanted.togglePov);
	SetKey(keys.wait, wanted.wait);
	SetKey(keys.forward, wanted.move.forward);
	SetKey(keys.back, wanted.move.back);
	SetKey(keys.left, wanted.move.left);
	SetKey(keys.right, wanted.move.right);

	// The turn in time, not per frame (vr/StickTurnLogic.h).
	const int dx = vr::StepStickTurn(turnState, wanted.turn, turnSpeed, deltaSeconds);
	if (dx != 0) {
		MoveMouseBy(dx, 0);
	}
}

const HandKeyMap& HandKeysInGame(const HandKeyMap& configured, bool fromGame) {
	static HandKeyMap s_keys;
	static HandKeyMap s_from;
	static UInt8 s_map[2 * kGameControlCount];
	static bool s_read = false;
	const UInt32 globals = fromGame ? *reinterpret_cast<const UInt32*>(addr::kOsGlobalsPointer) : 0;
	const UInt32 input = globals != 0 ? *reinterpret_cast<const UInt32*>(globals + kOsGlobalsInputOffset) : 0;
	if (input == 0) {
		return configured;
	}
	const UInt8* const map = reinterpret_cast<const UInt8*>(input + kGameControlMapOffset);
	if (s_read && memcmp(s_map, map, sizeof(s_map)) == 0 && memcmp(&s_from, &configured, sizeof(s_from)) == 0) {
		return s_keys;
	}
	memcpy(s_map, map, sizeof(s_map));
	s_from = configured;
	s_read = true;
	UInt32 unknown = 0;
	s_keys = HandKeysFromGame(configured, s_map, s_map + kGameControlCount, &unknown);
	OBVR_LOG("Hands: the keys follow the game's controls - attack %02X, block %02X, cast %02X, activate %02X, "
	         "grab %02X, jump %02X, sneak %02X, run %02X, ready weapon %02X, menu %02X, quick menu %02X, view %02X, "
	         "wait %02X, walk %02X %02X %02X %02X; %u control(s) bound to nothing OBVR can press keep OBVR.ini's key",
	         s_keys.attack, s_keys.block, s_keys.cast, s_keys.activate, s_keys.grab, s_keys.jump, s_keys.sneak,
	         s_keys.run, s_keys.readyWeapon, s_keys.menu, s_keys.quickMenu, s_keys.togglePov, s_keys.wait,
	         s_keys.forward, s_keys.back, s_keys.left, s_keys.right, unknown);
	return s_keys;
}

void ReleaseHandControls(const HandKeyMap&) {
	ReleaseWindowsHeld();
	EngineReleaseAll();
}

void MoveMouseBy(int dx, int dy) {
	if (g_route == InputRoute::Engine) {
		EngineMoveMouse(dx, dy);
		return;
	}
	if (g_route == InputRoute::Off) {
		return;
	}
	mouse_event(MOUSEEVENTF_MOVE, static_cast<DWORD>(dx), static_cast<DWORD>(dy), 0, 0);
}

void ScrollMouseWheel(int notches) {
	if (notches == 0) {
		return;
	}
	if (g_route == InputRoute::Engine) {
		EngineScrollWheel(notches * WHEEL_DELTA);
		return;
	}
	if (g_route == InputRoute::Off) {
		return;
	}
	mouse_event(MOUSEEVENTF_WHEEL, 0, 0, static_cast<DWORD>(notches * WHEEL_DELTA), 0);
}

}  // namespace obvr::game
