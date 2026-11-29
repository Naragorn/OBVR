#pragma once

// The trigger on a menu, as the laser presses it (docs/flicker-inventory.md
// MM-1, NEW-2). Two presses take turns by the menu on top: on a menu that is
// buttons and nothing else (game::MenuTakesTouchPress false: the main menu, a
// message box) StepButtonPress - the click on the pull, held a moment, no
// drag; on any other StepLaserPress - the trigger as a finger on a touch
// screen: a click on the release, a drag that scrolls, a sideways drag that
// holds. The one not stepped starts afresh. Pure; covered by
// menu_press_carry_test. Moved out of vr/HandMode.cpp's PointAtMenu, which
// stepped them inline; vr/HandMode.h reaches vr/HandInput.h through this.
//
// A trigger still down from before a press took the menu reads up to it until
// it has come up: started as nothing, a held trigger counted as new - pulled
// on the main menu and held as Options or Load opened, the touch press armed
// on it and its release clicked into the new menu (controls-spec.md, the main
// menu measured 2026-10-21: "click sent to the none menu"); held on a list as
// a message box came up, the box's button was pulled at once.

#include "vr/HandInput.h"

namespace obvr::vr {

enum class MenuPressKind : UInt8 {
	None,    // no laser on a menu, or the plain held click: neither press steps
	Button,  // StepButtonPress
	Touch,   // StepLaserPress
};

inline MenuPressKind MenuPressKindOf(bool laserPath, bool menuTakesTouchPress, bool laserDragScroll) {
	if (laserPath && !menuTakesTouchPress) {
		return MenuPressKind::Button;
	}
	return laserPath && laserDragScroll ? MenuPressKind::Touch : MenuPressKind::None;
}

struct MenuPresses {
	LaserPressState touch;
	ButtonPressState button;
	bool heldOver = false;  // the trigger down since before the press that steps now
	MenuPressKind lastKind = MenuPressKind::None;
	bool triggerWas = false;
};

struct MenuPressFrame {
	MenuPressKind kind = MenuPressKind::None;
	bool trigger = false;  // its level, the drop's own click left out
	bool hit = false;      // the beam on the menu
	float x = 0.0f;        // the touch press's place and the layer's height
	float y = 0.0f;
	float height = 0.0f;
	float dtSeconds = 0.0f;
	bool onKnob = false;   // a scroll bar's knob or a drag surface under the beam
};

struct MenuPressStep {
	bool mouseDown = false;  // the left button this frame (Button or Touch only)
	int wheel = 0;           // the touch press's notches
	bool dragging = false;   // the touch press holds a drag
	bool running = false;    // the touch press is not idle
	bool heldOver = false;   // a trigger from before is held back this frame
};

// The trigger level the stepping press is given: up while it is still down
// from before. A frame with no press stepping takes the level as "from
// before" for whichever steps next.
inline bool CarriedTrigger(MenuPresses& p, MenuPressKind kind, bool trigger) {
	if (kind != p.lastKind) {
		// Another press steps from here (or none): a trigger that was down
		// the frame before is from before it. One pulled this very frame is not.
		p.heldOver = trigger && p.triggerWas;
	}
	p.lastKind = kind;
	p.triggerWas = trigger;
	p.heldOver = p.heldOver && trigger;
	return trigger && !p.heldOver;
}

inline MenuPressStep StepMenuPresses(MenuPresses& p, const MenuPressFrame& f) {
	MenuPressStep out;
	const bool trigger = CarriedTrigger(p, f.kind, f.trigger);
	out.heldOver = p.heldOver && f.kind != MenuPressKind::None;
	if (f.kind == MenuPressKind::Button) {
		out.mouseDown = StepButtonPress(p.button, trigger, f.hit, f.dtSeconds);
		p.touch = LaserPressState{};
	} else if (f.kind == MenuPressKind::Touch) {
		const LaserPressVerdict v =
			StepLaserPress(p.touch, trigger, f.hit, f.x, f.y, f.height, f.dtSeconds, f.onKnob);
		out.mouseDown = v.mouseDown;
		out.wheel = v.wheel;
		out.dragging = p.touch.phase == LaserPressPhase::Holding;
		out.running = p.touch.phase != LaserPressPhase::Idle;
		p.button = ButtonPressState{};
	} else {
		p.touch = LaserPressState{};
		p.button = ButtonPressState{};
	}
	return out;
}

}  // namespace obvr::vr
