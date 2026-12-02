#pragma once

// How one of OBVR's windows hands over to the next (docs/flicker-inventory.md
// NM-1; Nadi, 2026-11-29: "Kein Flackern"). MenuQue keeps one generic menu at
// a time, so a settings row that brings another window (the controls card,
// the weapon places, the stow spot, the hands' fit), and the guide's pages
// on other windows (the controls card, the comfort and combat pages, the
// last page), close one window and open the next.
//
// The game's side (Oblivion.exe 1.2.0.416, read 2026-11-30):
// - MenuQue's ShowGenericMenu is the game's own generic show 0x005A3FF0 (its
//   Submodule.Game.dll jumps there through 0x005A44E0). With a generic menu
//   open (state 1) or fading in (8) the new one is queued and shown when the
//   old one has faded out (0x005A4510, from the fade walk); with any other
//   state - fading out (2) - the old window is deleted at once and the new
//   one made.
// - A closed menu leaves the stack at once and fades out; the interface's
//   mode goes to "leaving" (4) and back to the game (1, the HUD and the
//   cursor shown again, the world running) only in the fade walk 0x00583F40,
//   in the same call that deletes the faded window.
//
// So OBVR waiting for the old window's root to go waited for exactly the
// call that gives the frame back to the game: the window faded out, then a
// frame or two of the world with its HUD, then the next window faded in. A
// window of OBVR's that it has let go of and that fades out stands in no
// one's way: the next one opens over its fade, the game swaps them, and its
// mode goes from leaving to opening without a frame of the game between.
//
// Pure; native_hand_over_test.

#include "core/Types.h"

namespace obvr::ui {

// The generic menu's fade state (its Menu at TileMenu+0x44, the state at
// Menu+0x24; read in 0x00583F40 and 0x005A3FF0).
inline constexpr UInt32 kGenericOpen = 1;
inline constexpr UInt32 kGenericFadingOut = 2;
inline constexpr UInt32 kGenericFadingIn = 8;

// Whether the generic window in the slot stands in the way of a window of
// OBVR's opening: not when it is one OBVR owned, has let go of (`released`:
// not its window any more, the root it last held) and that fades out - the
// game swaps it for the new one. A foreign window, and any window still open
// or fading in, stands: a show then would only be queued.
inline bool GenericWindowStands(bool rootThere, bool released, UInt32 state) {
	return rootThere && !(released && state == kGenericFadingOut);
}

// What the slot holds after a show of OBVR's: the new window (fading in, or
// open), or nothing new - no root, or one fading out the game kept because it
// queued the show behind it. A state that cannot be read counts as the new
// window, as before this was asked.
inline bool ShownWindow(bool rootThere, UInt32 state) { return rootThere && state != kGenericFadingOut; }

// The window OBVR closed itself, by its own close tile: whether it is done
// with it this tick - gone, someone else's by now, or fading out. Then the
// window's own state ends at once (its next window may open over the fade),
// instead of a tick or more later when the game has deleted it.
inline bool OwnCloseTaken(bool rootThere, bool stillOurs, UInt32 state) {
	return !rootThere || !stillOurs || state == kGenericFadingOut;
}

// OBVR's own close of the settings window is waited for tick by tick, and every tick of OBVR's native windows
// stops meanwhile. When the click never takes (its console line fails, the window stays open) that wait would
// never end until the player pressed B/Esc: so it ends after kOwnCloseGiveUpTicks ticks. The game takes a
// working click in the click's own tick or the next ones (the fade-out is the sign); 10 ticks is about 0.14 s
// at 72 Hz, far past that. Giving up is harmless when it was only slow: the normal step then sees the
// window gone and releases it.
inline constexpr UInt32 kOwnCloseGiveUpTicks = 10;
enum class OwnCloseStep { Taken, Waiting, GaveUp };
// One waiting tick: `taken` is OwnCloseTaken's answer, `waited` the ticks spent so far (reset by Taken and GaveUp).
inline OwnCloseStep StepOwnClose(bool taken, UInt32& waited) {
	if (taken) {
		waited = 0;
		return OwnCloseStep::Taken;
	}
	if (++waited >= kOwnCloseGiveUpTicks) {
		waited = 0;
		return OwnCloseStep::GaveUp;
	}
	return OwnCloseStep::Waiting;
}

// Whether a window OBVR holds was closed from outside - by Escape's back, by
// CloseAllMenus, by the game: its root gone, another's in the slot, or its
// own fading out though OBVR's own close (which lets go of it in the same
// call) did not start it. Told the tick its fade begins, not ticks later when
// the game deletes it, so a window the game then makes at the same address -
// a quest's box - is never taken for OBVR's (docs/flicker-inventory.md NM-4).
// For the windows whose buttons are not their closing id (the guide's pages,
// the controls card, the places' and the hands' windows); the settings close
// by their own Close and the walkthrough by any of its tiles, so those two
// keep their own steps.
inline bool HeldWindowClosedFromOutside(bool rootThere, bool foreign, UInt32 state) {
	return !rootThere || foreign || state == kGenericFadingOut;
}

// A menu's Escape (the right B in a menu, vr::PlanHandControls) over a window
// of OBVR's is that window's own back - its close tile, taken as a close from
// outside: the guide ends, the places go back where they were, the card and
// the settings close - and no Escape reaches the game, whose Escape over a
// generic menu opens the pause menu on top of it (docs/flicker-inventory.md
// NM-3; harness controls-card.txt, 2026-10-15). Elsewhere it is the game's.
inline bool EscapeIsWindowBack(bool escape, bool ownWindowOnTop) { return escape && ownWindowOnTop; }

}  // namespace obvr::ui
