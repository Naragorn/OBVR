#pragma once

// A frame-by-frame trace of where the tablet's menus are seen ([Debug]
// TabletTrace; docs/flicker-inventory.md TAB-15). Each frame: what the player
// was shown - the tablet drawn into each eye (the quad the step before set,
// render/TabletQuad.h) and the layer's overlay as the frame's submit left it
// (render/HudLayer.h) - beside what owned the menus that frame (the tablet's
// menus up, placed in a hand, their close, the gesture or a book not read yet
// keeping them off), and whether the frame is one the rule forbids: the menus
// ahead of the head or on a wrist while the tablet owns them, the tablet gone
// from an eye with nothing standing in, or an eye with the tablet and the
// overlay over it. The last frames are kept in a ring and said around each
// change - an open, a close, a page turned, the overlay standing in - and
// around every wrong frame, within a session's budget of lines. Pure; covered
// by tablet_trace_test.

#include "core/Types.h"

namespace obvr::vr {

// Where the layer's overlay hung at the frame's submit, and whether it showed.
enum class TraceOverlay : UInt8 {
	None,    // no submit that frame: the overlay stayed as it was
	Hidden,  // hidden
	Primed,  // handed the frame's picture and kept hidden (vr::StepOverlayReturn)
	Tablet,  // shown on the holding controller as the tablet
	Wrist,   // shown on a wrist
	Room,    // shown in the room or ahead of the head
};

// What the rule forbids in a frame (docs/flicker-inventory.md, the rule's P1-P8).
enum class TraceWrong : UInt8 {
	None,
	MenusOut,  // the tablet owns the menus and the overlay shows them ahead of the head or on a wrist
	Gone,      // the eyes were given the tablet and neither drew it, nothing standing in
	OneEye,    // one eye drew it, the other not, nothing standing in
	Doubled,   // an eye drew it and the overlay stood in over it
};

// One frame as the player saw it.
struct TabletTraceFrame {
	UInt32 frame = 0;        // the tablet's frame (TabletQuad's serial while these eyes drew)
	bool menuMode = false;   // a game menu is up
	bool menus = false;      // the menus up are the tablet's (vr::TabletMenusUp), its page read or not
	bool pages = false;      // its page read, or held through a gap (TabletFrame::up)
	bool placed = false;     // in a hand (MenuPlaceResult::menuOnTablet)
	bool closing = false;    // one of its menus' closing frames (vr/TabletClose.h)
	bool holds = false;      // the gesture or a book not read yet keeps the menus off (nothing shown)
	bool inScene = true;     // [Tablet] InScene: drawn into the eyes; off, the overlay is the tablet
	UInt32 page = 0;         // the page read, a menu id
	float share = 0.0f;      // of the quad these eyes were given (set the step before), 0 none
	bool whole = false;      // that quad fully open
	UInt8 eyes = 0;          // the eyes that drew it: 1 the left, 2 the right
	TraceOverlay overlay = TraceOverlay::None;
};

// The frame judged by the rule.
inline TraceWrong JudgeTabletFrame(const TabletTraceFrame& f) {
	const bool owned = f.menus || f.placed || f.closing || f.holds;
	if (owned && (f.overlay == TraceOverlay::Room || f.overlay == TraceOverlay::Wrist)) {
		return TraceWrong::MenusOut;
	}
	const bool standIn = f.overlay == TraceOverlay::Tablet;
	if (!f.inScene) {
		// The overlay is the tablet: placed, it shows.
		return f.placed && !standIn && f.overlay != TraceOverlay::None ? TraceWrong::Gone : TraceWrong::None;
	}
	if (standIn && f.eyes != 0) {
		return TraceWrong::Doubled;
	}
	if (f.share > 0.0f && f.eyes != 3 && !standIn) {
		return f.eyes == 0 ? TraceWrong::Gone : TraceWrong::OneEye;
	}
	return TraceWrong::None;
}

inline const char* TraceWrongText(TraceWrong w) {
	switch (w) {
	case TraceWrong::MenusOut:
		return "the menus shown out of the tablet (the room's panel or a wrist) while the tablet owns them";
	case TraceWrong::Gone:
		return "the tablet in neither eye and nothing standing in";
	case TraceWrong::OneEye:
		return "the tablet in one eye only and nothing standing in";
	case TraceWrong::Doubled:
		return "the tablet in an eye and the overlay standing in over it";
	default:
		return "ok";
	}
}

inline const char* TraceOverlayText(TraceOverlay o) {
	switch (o) {
	case TraceOverlay::Hidden:
		return "hidden";
	case TraceOverlay::Primed:
		return "primed (handed the picture, hidden)";
	case TraceOverlay::Tablet:
		return "shown as the tablet";
	case TraceOverlay::Wrist:
		return "shown on a wrist";
	case TraceOverlay::Room:
		return "shown in the room";
	default:
		return "not submitted";
	}
}

// What changed from the frame before, the first that applies: what opens a
// window of lines. The share too, so an unroll or a roll-up is said frame by
// frame while it moves.
enum class TraceChange : UInt8 { None, Wrong, Placed, Menus, Page, Closing, Holds, Overlay, Eyes, Share };

inline const char* TraceChangeText(TraceChange c) {
	switch (c) {
	case TraceChange::Wrong:
		return "a wrong frame";
	case TraceChange::Placed:
		return "placed in a hand or not";
	case TraceChange::Menus:
		return "the tablet's menus up or not";
	case TraceChange::Page:
		return "the page";
	case TraceChange::Closing:
		return "the close";
	case TraceChange::Holds:
		return "the menus kept off";
	case TraceChange::Overlay:
		return "the overlay";
	case TraceChange::Eyes:
		return "the eyes";
	case TraceChange::Share:
		return "the share";
	default:
		return "nothing";
	}
}

inline TraceChange TabletTraceChange(const TabletTraceFrame& was, const TabletTraceFrame& now) {
	if (JudgeTabletFrame(now) != TraceWrong::None) {
		return TraceChange::Wrong;
	}
	if (was.placed != now.placed) {
		return TraceChange::Placed;
	}
	if (was.menus != now.menus || was.pages != now.pages) {
		return TraceChange::Menus;
	}
	if (was.page != now.page) {
		return TraceChange::Page;
	}
	if (was.closing != now.closing) {
		return TraceChange::Closing;
	}
	if (was.holds != now.holds) {
		return TraceChange::Holds;
	}
	if (was.overlay != now.overlay) {
		return TraceChange::Overlay;
	}
	if (was.eyes != now.eyes) {
		return TraceChange::Eyes;
	}
	if (was.share != now.share) {
		return TraceChange::Share;
	}
	return TraceChange::None;
}

inline constexpr UInt32 kTabletTraceRing = 6;    // frames kept, said with a change
inline constexpr UInt32 kTabletTraceAfter = 6;   // frames said after it
inline constexpr UInt32 kTabletTraceLines = 600;  // lines a session

struct TabletTraceState {
	TabletTraceFrame ring[kTabletTraceRing];
	UInt32 count = 0;  // frames in the ring
	UInt32 head = 0;   // the slot the next frame goes into
	UInt32 after = 0;  // frames still to say after the last change
	UInt32 linesLeft = kTabletTraceLines;
	UInt32 said = 0;   // frames said so far, the newest last: the ring's frames not yet said
	bool have = false;
	TabletTraceFrame last;
	UInt32 frames = 0;  // frames traced
	UInt32 wrong = 0;   // and of them wrong
};

// What to say this frame: the newest `count` frames of the ring, oldest
// first (TraceFrameBack), and what opened the window.
struct TraceSay {
	UInt32 count = 0;
	TraceChange why = TraceChange::None;
};

// The frame `back` frames before the newest in the ring (0 the newest).
inline const TabletTraceFrame& TraceFrameBack(const TabletTraceState& s, UInt32 back) {
	const UInt32 slot = (s.head + kTabletTraceRing - 1 - back % kTabletTraceRing) % kTabletTraceRing;
	return s.ring[slot];
}

// One frame into the trace. A change (or a wrong frame) says the frames kept
// before it that were not said yet and itself, and the next kTabletTraceAfter
// frames one by one; a change inside that window carries it on. Nothing once
// the session's lines are spent.
inline TraceSay StepTabletTrace(TabletTraceState& s, const TabletTraceFrame& f) {
	TraceSay say;
	const TraceChange change =
		s.have ? TabletTraceChange(s.last, f)
		       : (JudgeTabletFrame(f) != TraceWrong::None ? TraceChange::Wrong : TraceChange::None);
	s.ring[s.head] = f;
	s.head = (s.head + 1) % kTabletTraceRing;
	s.count = s.count < kTabletTraceRing ? s.count + 1 : kTabletTraceRing;
	s.last = f;
	s.have = true;
	++s.frames;
	s.wrong += JudgeTabletFrame(f) != TraceWrong::None ? 1u : 0u;
	// Frames in the ring not said yet, this one counted.
	const UInt32 unsaid = s.count < s.frames - s.said ? s.count : s.frames - s.said;
	if (change != TraceChange::None) {
		say.count = unsaid;
		say.why = change;
		s.after = kTabletTraceAfter;
	} else if (s.after > 0) {
		say.count = 1;
		--s.after;
	}
	say.count = say.count < s.linesLeft ? say.count : s.linesLeft;
	s.linesLeft -= say.count;
	if (say.count > 0) {
		s.said = s.frames;
	}
	return say;
}

}  // namespace obvr::vr
