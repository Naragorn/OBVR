#pragma once

// A frame of the F1-F4 pages with none of the four read (docs/flicker-
// inventory.md TAB-1): the shown page's root hidden or its pictures clear for
// a moment - a page turned, a page fading in (game::ReadMenuPaper skips a
// hidden root and a picture of alpha 0). Without a page the tablet was not
// placed that frame: gone from both eyes, and a second such frame put the
// pages on the room's panel ahead of the head. With the F1-F4 entry still in
// the stack the last page read is held for up to kPageHoldSeconds - the tablet
// stays in the hand, at its place and size, showing the layer as the game
// draws it - and the boxes moved onto it stay where they are. A layout whose
// page cannot be told at all (a UI mod's) still goes to the menus' panel once
// the hold is over. Pure; covered by tablet_page_hold_test.

#include "core/Types.h"

namespace obvr::vr {

inline constexpr float kPageHoldSeconds = 0.2f;
// However the frames' time reads (0 on a first frame), no longer than this many.
inline constexpr UInt32 kPageHoldFramesMost = 30;

struct PageHoldState {
	bool have = false;     // a page read to hold
	bool holding = false;  // held this gap so far
	float seconds = 0.0f;  // of the gap under way
	UInt32 frames = 0;
};

enum class PageHoldStep : UInt8 {
	Read,     // a page read this frame
	Held,     // none read: the last one shown instead
	Missing,  // none read and none held: nothing to hold, or held long enough
};

// `read`: a page read this frame. `dt` the frame's seconds.
inline PageHoldStep StepPageHold(PageHoldState& s, bool read, float dt) {
	if (read) {
		s.have = true;
		s.holding = false;
		s.seconds = 0.0f;
		s.frames = 0;
		return PageHoldStep::Read;
	}
	s.seconds += dt > 0.0f && dt < 0.25f ? dt : 0.0f;
	++s.frames;
	if (s.have && s.seconds <= kPageHoldSeconds && s.frames <= kPageHoldFramesMost) {
		s.holding = true;
		return PageHoldStep::Held;
	}
	s.have = false;
	s.holding = false;
	return PageHoldStep::Missing;
}

}  // namespace obvr::vr
