// Checks the hand keys taken from the game's control map (game/GameKeys.h):
// the key a scan code is pressed by, when the configured key stays, and the
// whole map resolved against vanilla's bindings and a rebound set.

#include <cstdio>
#include <cstring>

#include "game/GameKeys.h"

namespace {

using obvr::game::HandKeyMap;
using obvr::game::HandKeysFromGame;
using obvr::game::KeyForControl;
using obvr::game::kGameControlCount;
using obvr::game::VirtualKeyForScan;

int g_failures = 0;

void Check(bool ok, const char* what) {
	if (!ok) {
		++g_failures;
		std::printf("FAILED: %s\n", what);
	}
}

// Vanilla's Oblivion.ini [Controls], keyboard and mouse bytes.
void Vanilla(UInt8* keyboard, UInt8* mouse) {
	static const UInt8 kKeys[kGameControlCount] = {0x11, 0x1F, 0x1E, 0x20, 0xFF, 0x39, 0x38, 0x2E, 0x21, 0x1D,
	                                              0x2A, 0x3A, 0x10, 0x12, 0x13, 0x0F, 0x14, 0x3B, 0x02, 0x03,
	                                              0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x3F, 0x43, 0x2C};
	std::memcpy(keyboard, kKeys, sizeof(kKeys));
	std::memset(mouse, 0xFF, kGameControlCount);
	mouse[4] = 0;   // Use: the left button
	mouse[6] = 1;   // Block: the right one
	mouse[14] = 2;  // Toggle POV: the middle one, beside R
}

void TestScan() {
	Check(VirtualKeyForScan(0x21) == 'F', "scan 0x21 is F");
	Check(VirtualKeyForScan(0x13) == 'R', "scan 0x13 is R");
	Check(VirtualKeyForScan(0x39) == 0x20, "scan 0x39 is Space");
	Check(VirtualKeyForScan(0x2A) == 0x10, "the left Shift's scan is pressed as Shift");
	Check(VirtualKeyForScan(0x1D) == 0x11, "the left Ctrl's scan is pressed as Ctrl");
	Check(VirtualKeyForScan(0xC8) == 0x26, "the Up arrow, an extended key");
	Check(VirtualKeyForScan(0x9D) == 0xA3, "the right Ctrl");
	Check(VirtualKeyForScan(0x4F) == 0, "a numpad key OBVR has no key for");
	Check(VirtualKeyForScan(0) == 0 && VirtualKeyForScan(0xFF) == 0, "nothing for no scan code");
}

void TestOneControl() {
	bool known = false;
	Check(KeyForControl('F', 0x21, 0xFF, &known) == 'F' && known, "the configured key the game binds stays");
	Check(KeyForControl('F', 0x13, 0xFF, &known) == 'R' && known, "a rebound control takes the game's key");
	Check(KeyForControl(0x01, 0xFF, 0, &known) == 0x01 && known, "the left button the game binds stays");
	Check(KeyForControl(0x01, 0x21, 0, &known) == 0x01 && known, "the button stays beside a keyboard key");
	Check(KeyForControl(0x01, 0x21, 0xFF, &known) == 'F' && known, "a control off the mouse takes its key");
	Check(KeyForControl('F', 0xFF, 1, &known) == 0x02 && known, "a control only on the right button takes it");
	Check(KeyForControl('F', 0xFF, 0xFF, &known) == 'F' && !known, "an unbound control keeps the configured key");
	Check(KeyForControl('F', 0x4F, 0xFF, &known) == 'F' && !known, "a key OBVR cannot press keeps the configured key");
	Check(KeyForControl('F', 0xFF, 2, &known) == 'F' && !known, "the middle button is not pressed");
	Check(KeyForControl(0x10, 0x2A, 0xFF) == 0x10, "Shift stays for the left Shift's scan code");
	Check(KeyForControl(0x26, 0xC8, 0xFF) == 0x26, "an extended key the game binds stays");
	Check(KeyForControl('H', 0x48, 0xFF, &known) == 'H' && !known, "numpad 8 is not the Up arrow");
}

void TestMap() {
	UInt8 keyboard[kGameControlCount];
	UInt8 mouse[kGameControlCount];
	Vanilla(keyboard, mouse);
	const HandKeyMap configured;
	UInt32 unknown = 9;
	HandKeyMap keys = HandKeysFromGame(configured, keyboard, mouse, &unknown);
	Check(std::memcmp(&keys, &configured, sizeof(keys)) == 0, "vanilla's bindings change nothing");
	Check(unknown == 0, "vanilla's bindings are all known");

	// The tester's case: the view on F, the weapon on R; the walk on the arrows; the hotkey 3 unbound.
	keyboard[8] = 0x13;
	keyboard[14] = 0x21;
	keyboard[0] = 0xC8;
	keyboard[20] = 0xFF;
	keys = HandKeysFromGame(configured, keyboard, mouse, &unknown);
	Check(keys.readyWeapon == 'R', "the weapon is readied with the game's key");
	Check(keys.togglePov == 'F', "the view is switched with the game's key");
	Check(keys.forward == 0x26, "the walk forward on the Up arrow");
	Check(keys.quick[2] == '3' && unknown == 1, "an unbound hotkey keeps its key and is counted");
	Check(keys.quick[0] == '1' && keys.quick[7] == '8', "the other hotkeys stay");
	Check(keys.escape == configured.escape, "Escape is no control and stays");
	Check(keys.attack == 0x01 && keys.block == 0x02 && keys.grab == 'Z', "the rest stays");
}

}  // namespace

int main() {
	TestScan();
	TestOneControl();
	TestMap();
	std::printf(g_failures == 0 ? "All game key checks passed\n" : "%d game key check(s) FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
