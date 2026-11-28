#pragma once

// The settings' "Back to first person" (Start & help, 2026-11-28): the player
// is stuck looking at the character from outside - a mod, or a fall, left the
// view in third person and did not switch back - and presses the row. This is
// the decision, pure over plain values, so every state and refusal is tested
// (tests/ViewBackTest.cpp); the switch itself is the game's own ToggleCamera,
// run by camera/hands/ViewAfterLoad.cpp the way the after-load and the
// after-knockdown switches run it.
//
// What is switched and what is not:
//   * Switched: standing or walking in third person, riding included once the
//     mount's animation is over - the game's own POV key does the same there.
//   * Not while the engine holds third person itself (EngineOwnsThirdPerson:
//     the sit/mount animation bytes, the sit/sleep state, the knock state).
//     The engine switches back from those by itself (measured 2026-10-20), and
//     forcing it mid-animation would put the camera against the game's own
//     state. The player is told to wait.
//   * Not dead: the death view is the game's, held until a load.
//   * Not outside the world (loading, main menu), and nothing to do when the
//     view already is first person.
// The chargen byte is no input: it read 1 on a character long past the
// character generation (camera/FrameLogic.h, the after-load comment).

#include "camera/FrameLogic.h"

namespace obvr::camera::hands {

enum class ViewBackVerdict {
	Switch,        // put the view into first person
	AlreadyFirst,  // nothing to do
	NotInGame,     // no world to switch in
	Dead,          // the death view stays
	EngineOwned,   // the engine's own third person is playing: wait
};

struct ViewBackInput {
	bool inWorld = false;       // the player stands in a cell
	bool thirdPerson = false;   // the player's byte at +0x588
	bool dead = false;
	UInt16 sitMountBytes = 0;   // PlayerSitMountBytes
	UInt8 sitSleepState = 0;    // PlayerSitSleepState
	SInt32 knockState = 0;      // PlayerKnockState
};

inline ViewBackVerdict DecideViewBack(const ViewBackInput& in) {
	if (!in.inWorld) {
		return ViewBackVerdict::NotInGame;
	}
	if (in.dead) {
		return ViewBackVerdict::Dead;
	}
	if (!in.thirdPerson) {
		return ViewBackVerdict::AlreadyFirst;
	}
	if (EngineOwnsThirdPerson(in.sitMountBytes, in.sitSleepState, in.knockState)) {
		return ViewBackVerdict::EngineOwned;
	}
	return ViewBackVerdict::Switch;
}

// What the player reads when the switch is refused; null for a switch.
inline const char* ViewBackNotice(ViewBackVerdict verdict) {
	switch (verdict) {
		case ViewBackVerdict::Switch: return nullptr;
		case ViewBackVerdict::AlreadyFirst: return "You're already looking through your own eyes.";
		case ViewBackVerdict::NotInGame: return "Start or load a game first.";
		case ViewBackVerdict::Dead: return "Not while you're dead. Load a save to get back.";
		case ViewBackVerdict::EngineOwned:
			return "Not while you sit, sleep, get on a horse or lie knocked down. Try again once you're up.";
	}
	return nullptr;
}

// For the log.
inline const char* ViewBackName(ViewBackVerdict verdict) {
	switch (verdict) {
		case ViewBackVerdict::Switch: return "switch";
		case ViewBackVerdict::AlreadyFirst: return "already first person";
		case ViewBackVerdict::NotInGame: return "not in the game";
		case ViewBackVerdict::Dead: return "dead";
		case ViewBackVerdict::EngineOwned: return "engine-owned";
	}
	return "?";
}

}  // namespace obvr::camera::hands
