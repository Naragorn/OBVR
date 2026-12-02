#pragma once

// The budget of the native windows' per-frame trace ([Debug] NativeMenuTrace,
// game/NativeMenuTrace.h): a stretch of frames after each change of OBVR's
// windows - an open, a close, a hand-over, a page turned - or of the generic
// slot or the top menu while one of OBVR's windows is involved, a line per
// tick and per drawn frame in it, a bounded number of stretches a session.
// A change inside a running stretch makes it run on from there, inside the
// same budget. Pure; native_menu_trace_test.

#include "core/Types.h"

namespace obvr::game {

inline constexpr UInt32 kNativeTraceFrames = 30;     // a stretch: half a second at 60 Hz, 0.33 s at 90
inline constexpr UInt32 kNativeTraceStretches = 24;  // at most 1440 lines a session (two a frame)

struct NativeTraceBudget {
	UInt32 framesLeft = 0;  // frames left in the running stretch
	UInt32 stretchesLeft = kNativeTraceStretches;
	UInt32 frame = 0;       // the drawn frames counted, for the lines
};

// A change: true when it is traced (a stretch starts, or the running one is
// carried on); false off, or with the budget spent.
inline bool StartNativeTrace(NativeTraceBudget& b, bool enabled) {
	if (!enabled) {
		return false;
	}
	if (b.framesLeft > 0) {
		b.framesLeft = kNativeTraceFrames;
		return true;
	}
	if (b.stretchesLeft == 0) {
		return false;
	}
	--b.stretchesLeft;
	b.framesLeft = kNativeTraceFrames;
	return true;
}

// A line of this frame is written (the tick's, or the drawn frame's).
inline bool NativeTraceOn(const NativeTraceBudget& b) { return b.framesLeft > 0; }

// The frame drawn: counted, and one frame of the stretch used.
inline void EndNativeTraceFrame(NativeTraceBudget& b) {
	++b.frame;
	if (b.framesLeft > 0) {
		--b.framesLeft;
	}
}

// What the trace watches besides the host's own notes: the slot's window,
// its state and the top of the stack. A change of them while a window of
// OBVR's is held, or the root it let go of is still in the slot, starts a
// stretch (an outside close, a window over it, the game's swap).
struct NativeTraceWatch {
	const void* root = nullptr;
	UInt32 state = 0;
	UInt32 top = 0;
};

inline bool NativeTraceWatchChanged(NativeTraceWatch& last, const void* root, UInt32 state, UInt32 top,
                                    bool oursInvolved) {
	const bool changed = root != last.root || state != last.state || top != last.top;
	last.root = root;
	last.state = state;
	last.top = top;
	return changed && oursInvolved;
}

}  // namespace obvr::game
