#pragma once

// The per-frame trace of OBVR's native windows ([Debug] NativeMenuTrace;
// docs/flicker-inventory.md, "What flicker-menus-1130 fixed"): for the frames
// around each change - a window opened, closed or handed over, a page turned,
// the generic slot or the top menu changed while one of OBVR's windows is
// involved - a line at the host's tick and one at the frame's end: the top of
// the menu stack, the generic window and its fade state, OBVR's window and
// the one it let go of, the interface's mode, the main menu's visibility and
// what the host holds. It settles what a frame shows across a hand-over
// (NM-1), the guide's edges against the main menu (OB-3) and the windows'
// first frames (NM-2) without the headset. Bounded (game/NativeMenuTraceLogic.h).

#include "core/Types.h"

namespace obvr::game {

struct NativeMenuTraceState {
	const void* ours = nullptr;      // the window OBVR holds
	const void* released = nullptr;  // the one it last held
	bool settingsOpen = false;
	bool settingsClosing = false;
	bool cardOpen = false;
	bool guideActive = false;
	bool guideWindowUp = false;
	int guidePage = 0;  // ui::FirstStartPage
	bool comfortPending = false;
};

// A change of OBVR's windows: the frames from here are traced.
void NoteNativeMenuChange(const char* what);

// After the host's tick (the xOBSE task): its line, and a change of the slot
// or the top while OBVR's windows are involved starts a stretch.
void TraceNativeMenuTick(const NativeMenuTraceState& state);

// At the frame's end, on the game's thread (render/StageHost.cpp): the drawn
// frame's line, then the frame counted.
void TraceNativeMenuFrame();

}  // namespace obvr::game
