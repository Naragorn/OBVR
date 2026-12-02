#pragma once

#include "core/Types.h"

namespace obvr::camera {

// First person again after a knockdown. The engine's own falls switch the
// player to third person and back by themselves once they are up
// (fall-third-person.txt, 2026-10-20). Not every way down comes back: an
// essential player at no health reads as dead while unconscious and gets
// the engine's death view in third person, and nothing switches back when
// they live again - Oblivion Combat Extender does exactly that (OBVR.log.prev
// of 2026-10-28: "Camera: switched to third person", "the death view is held
// still", the fatigue -999, the knock state 0 as Look.Exhaustion spares the
// collapse; Nadi in the headset 2026-10-29: up again, still third person,
// where the hands are not drawn). So a knockdown - the knock state above 0
// (1 to 4 down, 5 and 6 getting up) or the player reading dead - that began
// in first person ends in first person. Began in first person: standing in
// first person within the tolerance before it (the engine's switch can land
// a frame before the player reads dead). Once up and alive (the knock state
// 0, or -1 with no high process), the engine gets a grace to switch back
// itself, and if it has not, one switch through the game's own; a knockdown
// begun in third person is left as it was chosen. Waits while a menu is up
// or the engine's own third person plays (furniture, a mount -
// EngineOwnsThirdPerson without the knock); the grace counts only up and in
// the world, and a new knockdown starts it over. A real death stays down
// until the next load, where the first frame up and in third person switches
// as FirstPersonAfterLoad would. Not in VR View, not with the setting off.
//
// Up into a conversation (2026-11-29, the late run of 2026-11-28: a death-
// alternative mod, LoversDeathDenied, let the player get up and an NPC spoke
// to them at once). A conversation turns the view to first person while it
// lasts and gives back the one it began in when it closes: the Dialog menu's
// opening (0x0059ED30) keeps the player's +0x588 in the menu's +0x7C before
// SetDialogCamera (0x0066C6F0) switches to first person, its destructor
// (0x0059E580) calls ToggleCamera(+0x7C == 0), and OBVR's own dialogue shim
// (game/DialogZoom.cpp) undoes its flip the same way. The conversation began
// in the knockdown's third person, so its close put the view back there -
// with no knockdown, no death, no seat holding it, and the step had taken the
// conversation's first person for the end of the knockdown and stopped
// (OBVR.log 2026-11-28 23:07: "up after the knockdown - left as it is, the
// view first person" at frame 28196 under the Dialog menu, "switched to third
// person" at 29408 as it closed, three times). So first person under a menu
// or in a conversation's approach is that menu's, not the get-up's: the step
// waits for its close, and when the first frame without it finds third person
// with nothing of the engine's holding it, it switches on that frame - no
// grace: the get-up ended before (the knock state read 0 all through the
// conversation), and a wait would show the restored third person for it.
//
// The player's own choice is left alone: a knockdown begun in third person,
// and a knockdown during which the player pressed their switch-view control
// (OBVR's bound TogglePov) - from then on the view is the player's.
//
// Not fought: one switch per knockdown. If the view goes to third person
// again within kFirstPersonAfterKnockdownSeconds of that switch, with no menu,
// nothing of the engine's and not the player's control behind it, something
// holds third person on purpose (a mod switching back every frame): reported
// once, left as it is, and the player has the "Back to first person" row.
// Pure, view_after_knockdown_test and frame_logic_test.
inline constexpr float kFirstPersonAfterKnockdownSeconds = 1.0f;
inline constexpr float kKnockdownViewToleranceSeconds = 0.25f;

// What a step did, for the log (camera/hands/ViewAfterLoad.cpp says each once).
enum class KnockdownViewEvent {
	None,
	Down,             // a knockdown seen
	UpUnderMenu,      // up, first person under a menu or a conversation: waited for its close
	UpLeft,           // up and done: first person, or begun in third person
	PlayerTook,       // the player pressed switch view during it: theirs
	SwitchedBack,     // up in third person past the grace: switched
	SwitchedAfterMenu,// the menu closed and gave back third person: switched on that frame
	TakenBack,        // third person again right after the switch, nothing of ours behind it: not fought
};

struct FirstPersonAfterKnockdownState {
	float thirdPersonSeconds = 0.0f;  // standing in third person for this long
	bool down = false;                // a knockdown seen and not yet done with
	bool beganFirstPerson = false;    // it began in first person
	float upSeconds = 0.0f;           // up again for this long
	bool firstUnderMenu = false;      // up in first person under a menu, its close awaited
	bool watching = false;            // switched back, watching it is not taken back
	float watchSeconds = 0.0f;        // since the switch
	KnockdownViewEvent event = KnockdownViewEvent::None;  // this step's
};

struct FirstPersonAfterKnockdownInput {
	bool enabled = false;      // [Hands] FirstPersonAfterKnockdown
	bool fullVr = false;       // Full VR running
	SInt32 knockState = 0;     // the high process's +0x11C: 1 to 4 down, 5 and 6 getting up, -1 none
	bool thirdPerson = false;  // the player's byte at +0x588
	bool engineOwned = false;  // EngineOwnsThirdPerson
	bool menuIsUp = false;
	bool approach = false;     // a conversation's approach: SetDialogCamera called, its menu not up yet
	bool dead = false;         // reads dead: a death, or an essential's unconsciousness
	bool playerSwitch = false; // the player's switch-view control pressed this frame
	float dtSeconds = 0.0f;
};

// The watch after a switch (above): true when the switch was taken back.
inline bool KnockdownSwitchTakenBack(FirstPersonAfterKnockdownState& s, const FirstPersonAfterKnockdownInput& in,
                                     float dt) {
	if (!s.watching) {
		return false;
	}
	if (in.playerSwitch || s.watchSeconds >= kFirstPersonAfterKnockdownSeconds) {
		s.watching = false;
		return false;
	}
	s.watchSeconds += dt;
	if (!in.thirdPerson || in.menuIsUp || in.approach || in.engineOwned) {
		return false;
	}
	s.watching = false;
	return true;
}

// Up and the knockdown not yet done with: whether this frame switches.
inline bool StepKnockdownUp(FirstPersonAfterKnockdownState& s, const FirstPersonAfterKnockdownInput& in, float dt) {
	if (in.menuIsUp || in.approach) {
		if (!in.thirdPerson && !s.firstUnderMenu) {
			s.firstUnderMenu = true;
			s.event = KnockdownViewEvent::UpUnderMenu;
		}
		return false;
	}
	const bool afterMenu = s.firstUnderMenu;
	s.firstUnderMenu = false;
	if (!in.thirdPerson) {
		s.down = false;
		s.thirdPersonSeconds = 0.0f;
		s.event = KnockdownViewEvent::UpLeft;
		return false;
	}
	if (in.engineOwned) {
		return false;
	}
	if (!afterMenu) {
		s.upSeconds += dt;
		if (s.upSeconds < kFirstPersonAfterKnockdownSeconds) {
			return false;
		}
	}
	s.down = false;
	s.thirdPersonSeconds = 0.0f;
	s.watching = true;
	s.watchSeconds = 0.0f;
	s.event = afterMenu ? KnockdownViewEvent::SwitchedAfterMenu : KnockdownViewEvent::SwitchedBack;
	return true;
}

inline bool StepFirstPersonAfterKnockdown(FirstPersonAfterKnockdownState& s,
                                          const FirstPersonAfterKnockdownInput& in) {
	const float dt = in.dtSeconds > 0.0f ? in.dtSeconds : 0.0f;
	s.event = KnockdownViewEvent::None;
	if (!in.enabled || !in.fullVr) {
		s = FirstPersonAfterKnockdownState{};
		return false;
	}
	if (in.playerSwitch && s.down && s.beganFirstPerson) {
		s.beganFirstPerson = false;
		s.firstUnderMenu = false;
		s.event = KnockdownViewEvent::PlayerTook;
	}
	if (in.knockState > 0 || in.dead) {
		if (!s.down) {
			s.down = true;
			s.beganFirstPerson = s.thirdPersonSeconds <= kKnockdownViewToleranceSeconds && !in.playerSwitch;
			s.firstUnderMenu = false;
			s.watching = false;
			s.event = KnockdownViewEvent::Down;
		}
		s.upSeconds = 0.0f;
		return false;
	}
	if (s.down && !s.beganFirstPerson) {
		s.down = false;
		if (s.event == KnockdownViewEvent::None) {
			s.event = KnockdownViewEvent::UpLeft;
		}
	}
	if (!s.down) {
		if (KnockdownSwitchTakenBack(s, in, dt)) {
			s.event = KnockdownViewEvent::TakenBack;
		}
		s.thirdPersonSeconds = in.thirdPerson ? s.thirdPersonSeconds + dt : 0.0f;
		return false;
	}
	return StepKnockdownUp(s, in, dt);
}

}  // namespace obvr::camera
