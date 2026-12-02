// Checks that a trigger still down from before a menu took the press never
// clicks in it (vr/MenuPress.h StepMenuPresses; docs/flicker-inventory.md
// MM-1, NEW-2). Frame by frame through vr/HandMode.cpp's dispatch: on a
// button menu the button press, on a touch menu the touch press, with no laser
// menu neither.

#include <cstdio>

#include "vr/MenuPress.h"

using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

enum class Menu { None, Button, Touch };

constexpr float kDt = 1.0f / 90.0f;

// One frame of the dispatch: the mouse button this frame.
struct Presses {
	MenuPresses presses;
	bool lastHeldOver = false;
	bool Step(Menu menu, bool trigger, bool hit) {
		MenuPressFrame f;
		f.kind = menu == Menu::Button ? MenuPressKind::Button
		         : menu == Menu::Touch ? MenuPressKind::Touch
		                               : MenuPressKind::None;
		f.trigger = trigger;
		f.hit = hit;
		f.x = 100.0f;
		f.y = 100.0f;
		f.height = 1444.0f;
		f.dtSeconds = kDt;
		const MenuPressStep step = StepMenuPresses(presses, f);
		lastHeldOver = step.heldOver;
		return step.mouseDown;
	}
};

// Frames of (menu, trigger, hit); answers the frames the button went down on
// the menu given, counted from its first frame.
int DownsOn(Presses& p, const Menu* menus, const bool* triggers, int frames, Menu on) {
	int downs = 0;
	for (int f = 0; f < frames; ++f) {
		const bool down = p.Step(menus[f], triggers[f], true);
		if (down && menus[f] == on) {
			++downs;
			std::printf("    frame %d: the button down on the %s menu\n", f, on == Menu::Touch ? "touch" : "button");
		}
	}
	return downs;
}

void TestMainMenuToOptions() {
	std::printf("Pulled on the main menu, held as Options opens, let go there\n");
	// 0-2 main menu (pull at 0), 3-9 Options with the trigger still down, 10-14 let go.
	Menu menus[15];
	bool triggers[15];
	for (int f = 0; f < 15; ++f) {
		menus[f] = f < 3 ? Menu::Button : Menu::Touch;
		triggers[f] = f < 10;
	}
	Presses p;
	Check(DownsOn(p, menus, triggers, 15, Menu::Touch) == 0, "no click into Options from the main menu's pull");
	// Then a pull made on Options: its click on the release, as always.
	bool clicked = false;
	clicked = p.Step(Menu::Touch, true, true) || clicked;
	clicked = p.Step(Menu::Touch, true, true) || clicked;
	clicked = p.Step(Menu::Touch, false, true) || clicked;
	Check(clicked, "a pull made on Options clicks on its release");
}

void TestListToMessageBox() {
	std::printf("Held on a list as a message box comes up\n");
	Menu menus[12];
	bool triggers[12];
	for (int f = 0; f < 12; ++f) {
		menus[f] = f < 4 ? Menu::Touch : Menu::Button;
		triggers[f] = f < 8 || f >= 10;  // held through 7, up at 8-9, pulled again at 10
	}
	Presses p;
	int downsBeforeRelease = 0;
	int downsAfterPull = 0;
	for (int f = 0; f < 12; ++f) {
		const bool down = p.Step(menus[f], triggers[f], true);
		if (down && menus[f] == Menu::Button) {
			(f < 10 ? downsBeforeRelease : downsAfterPull) += 1;
			std::printf("    frame %d: the box's button down\n", f);
		}
	}
	Check(downsBeforeRelease == 0, "the box's button is not pulled by the list's held trigger");
	Check(downsAfterPull > 0, "a pull made on the box presses its button");
}

void TestWorldToMessageBox() {
	std::printf("Held in the world (a swing) as a message box comes up\n");
	Menu menus[8];
	bool triggers[8];
	for (int f = 0; f < 8; ++f) {
		menus[f] = f < 3 ? Menu::None : Menu::Button;
		triggers[f] = true;
	}
	Presses p;
	Check(DownsOn(p, menus, triggers, 8, Menu::Button) == 0, "no press on the box from a trigger held before it");
}

void TestPlainClicks() {
	std::printf("Plain clicks stay as they were\n");
	Presses p;
	p.Step(Menu::Button, false, true);
	Check(p.Step(Menu::Button, true, true), "a pull on a button menu: the button down at once");
	Presses q;
	q.Step(Menu::Touch, false, true);
	q.Step(Menu::Touch, true, true);
	Check(q.Step(Menu::Touch, false, true), "a pull and release on a touch menu: the click on the release");
	Presses r;
	Check(!r.Step(Menu::Touch, true, true) && r.Step(Menu::Touch, false, true),
	      "a touch menu's very first frame with the trigger pulled, never seen up before: still a click (no menu before it)");
}

void TestHeldOverSaid() {
	std::printf("The held-back trigger is said, for the log\n");
	Presses p;
	p.Step(Menu::Button, true, true);
	p.Step(Menu::Touch, true, true);
	Check(p.lastHeldOver, "held over into Options: said held back");
	p.Step(Menu::Touch, true, true);
	Check(p.lastHeldOver, "still held: still held back");
	p.Step(Menu::Touch, false, true);
	Check(!p.lastHeldOver, "let go: no longer");
	p.Step(Menu::None, false, false);
	p.Step(Menu::Touch, true, true);
	Check(!p.lastHeldOver, "a pull on the menu's first frame, up the frame before: a fresh pull, not held back");
}

}  // namespace

int main() {
	TestMainMenuToOptions();
	TestListToMessageBox();
	TestWorldToMessageBox();
	TestPlainClicks();
	TestHeldOverSaid();
	if (g_failures > 0) {
		std::printf("menu_press_carry_test: %d failure(s)\n", g_failures);
		return 1;
	}
	std::printf("menu_press_carry_test: all passed\n");
	return 0;
}
