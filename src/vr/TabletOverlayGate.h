#pragma once

// What of the tablet's menus may show where, frame by frame
// (docs/inventory-tablet-spec.md section 31; Nadi, headset 2026-11-28: "beim
// schließen egal ob B oder geste sehe ich für einen frame das komplette
// inventar + texte vor mir aufploppen" and "wenn ich beide hände nah habe
// direkt am anfang der geste ... das inv + texte vor mir aufploppt"). Pure;
// covered by tablet_overlay_gate_test.
//
// The 2D layer is one texture: the HUD in the world, the menus under a menu.
// Three places show it - the tablet drawn into the eyes (render/TabletQuad.h),
// the overlay on the holding controller when the eyes did not get the
// tablet, and the room's panel ahead of the head. The decisions here keep
// the menus' picture on the tablet or nowhere.

#include "core/Types.h"

namespace obvr::vr {

// The share of the tablet drawn this frame: 0 once the scroll rolled it up
// or back and sent the close (`rolledUp`) - the menus are still up for a
// frame or two, and showing it open again there put the whole page in the
// hands for a frame (the B's unrolling clock, kept at open from the scroll);
// the scroll's own share while it stands between the hands (`scrollShare`
// >= 0); else the B's unrolling by time (`timedShare`).
inline float TabletDrawnShare(bool rolledUp, float scrollShare, float timedShare) {
	if (rolledUp) {
		return 0.0f;
	}
	return scrollShare >= 0.0f ? scrollShare : timedShare;
}

// The B's unrolling clock (vr::TabletUnrollShare's seconds; docs/flicker-
// inventory.md TAB-2): it counts while the tablet is in the hand. A gap of a
// frame or a few with the tablet not placed and its menus still up keeps it,
// so the tablet is back as open as it was, not unrolled again from nothing -
// up to kUnrollKeepSeconds; a longer one, where the menus went elsewhere and
// were seen there (the Esc menu over the pages, a hand lost for good), starts
// it again, and back it unrolls as at an open. The menus gone (`menusLeft`:
// their close, menu mode over) start it again at once: a tablet opened again
// right after a close unrolls.
inline constexpr float kUnrollKeepSeconds = 0.2f;

struct UnrollClockState {
	float seconds = 0.0f;  // up, for the unroll
	float gapSeconds = 0.0f;  // not placed, so far
};

inline float StepUnrollClock(UnrollClockState& s, bool inHand, bool menusLeft, float dt) {
	const float step = dt > 0.0f ? (dt < 0.25f ? dt : 0.25f) : 0.0f;  // a hitch counts a quarter second at most
	if (inHand) {
		s.gapSeconds = 0.0f;
		s.seconds += step;
		return s.seconds;
	}
	s.gapSeconds += step;
	if (menusLeft || s.gapSeconds > kUnrollKeepSeconds) {
		s.seconds = 0.0f;
	}
	return s.seconds;
}

// Whether the overlay on the holding controller shows the tablet this frame.
// Drawn into the eyes (`inScene`), the overlay stands in only for a tablet
// that is fully open (`share`), was set whole last frame (`lastFull`) and
// still did not reach both eyes (`drawnBoth` false) - a frame the eyes were
// not captured. Unrolled part of the way, or nothing of it open (the hands
// together at the gesture's start), the overlay showed the whole page
// between the hands, for as long as they were held there: it knows no
// share. Its first frame up the eyes have not had it yet either - and there
// is nothing to stand in for. As an overlay alone (InScene=0) it always is
// the tablet, as before.
inline bool TabletOnOverlay(bool inScene, float share, bool drawnBoth, bool lastFull) {
	if (!inScene) {
		return true;
	}
	return !drawnBoth && lastFull && share >= 1.0f;
}

// The gesture owns the menus (`between`: unrolling between the hands or
// rolling up; `rolledUp`: its close sent) while menu mode is on and the
// tablet is not placed (`onTablet` false - the page not read yet, or not at
// all): nothing of the layer shows, the room's panel neither.
inline bool GestureHoldsMenus(bool menuMode, bool onTablet, bool between, bool rolledUp) {
	return menuMode && !onTablet && (between || rolledUp);
}

// A book read alone - from the world, or from the hand that holds it
// (vr/HeldBookRead.h) - whose page is not read yet (TabletFrame::bookWaits;
// docs/flicker-inventory.md TAB-7): nothing of the layer shows, the room's
// panel neither, for up to kBookWaitSeconds, so its first frame is never the
// room's panel ahead of the head before it joins the hand. A book that stays
// unread past that (a UI mod's layout) goes to the menus' panel, as before.
inline constexpr float kBookWaitSeconds = 0.25f;

struct BookWaitState {
	float seconds = 0.0f;  // the book up and unread, so far
};

inline bool StepBookWait(BookWaitState& s, bool bookUnread, float dt) {
	if (!bookUnread) {
		s.seconds = 0.0f;
		return false;
	}
	s.seconds += dt > 0.0f && dt < 0.25f ? dt : 0.0f;
	return s.seconds <= kBookWaitSeconds;
}

// The room's panel coming back after frames it was kept off for the tablet
// (its place hidden, or its menus' close): that first frame the overlay is
// handed the layer's new picture and kept hidden; it shows from the next.
// Shown at once it showed, for a frame, the picture it was last given - the
// menus, from a frame the tablet was on the overlay - and the layer of a
// frame whose capture could still hold the menus' last draw.
struct OverlayReturnState {
	bool heldLast = false;
};

// `held`: the overlay is kept off for the tablet this frame. True: prime it -
// the picture handed over, nothing shown. `standIn`: it shows the tablet the
// eyes missed this frame (TabletOnOverlay, drawn into the eyes): never
// primed - it is the tablet, not the room's panel, and it was handed the
// layer's picture on every frame it was kept off for the eyes (render::
// DecideHudSubmit). Primed, that stand-in came a frame late and a one-frame
// miss got none (docs/flicker-inventory.md NEW-1).
inline bool StepOverlayReturn(OverlayReturnState& s, bool held, bool standIn = false) {
	const bool prime = s.heldLast && !held && !standIn;
	s.heldLast = held;
	return prime;
}

}  // namespace obvr::vr
