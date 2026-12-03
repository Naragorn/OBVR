#pragma once

// The tablet's transitions said in the log, a bounded number of times a
// session (docs/flicker-inventory.md) - what a headset run reads to see each
// happen:
// - its state as it changes (moved out of camera/hands/ControlsOut.cpp)
// - the overlay standing in the frame the eyes miss the tablet (NEW-1)
// - a book's page waited for (TAB-7)
// - the roll-up by itself (TAB-10)
// - the unroll kept through a short gap (TAB-2), and the game's cursor kept
//   hidden while the beam is gone (MM-3)

#include "core/Types.h"
#include "vr/HandMode.h"
#include "vr/TabletOverlayGate.h"

namespace obvr::camera::hands {

struct TabletLinesState {
	// The tab shown, the scroll between the hands, kept by the right hand, the
	// tablet up - each as last said - and the scroll's refusals left to say.
	vr::TabletTab showedTab = vr::TabletTab::Page;
	bool wasBetween = false;
	bool wasRight = false;
	bool wasUp = false;
	UInt32 refusalLines = 40;
	UInt32 fistLines = 12;  // the scroll begun with the fists up (vr::WeaponInHand)
	// Rolling up by itself (vr/TabletScroll.h RollingBack).
	bool rolling = false;
	UInt32 rollFrames = 0;
	float rollSeconds = 0.0f;
	UInt32 rollLines = 24;
	// The overlay standing in for the eyes' tablet.
	bool standIn = false;
	UInt32 standFrames = 0;
	UInt32 standLines = 12;
	// A book's page not read yet (vr::StepBookWait).
	bool bookWaiting = false;
	UInt32 bookFrames = 0;
	float bookSeconds = 0.0f;
	UInt32 bookLines = 12;
	// Back in the hand after a short gap, its unroll kept (vr::StepUnrollClock).
	UInt32 unrollLines = 12;
	// The game's cursor kept hidden by the latch alone, said once a menu (MM-3).
	bool cursorSaid = false;
	UInt32 cursorLines = 12;
};

// The tablet as it changes: the tab chosen, the scroll's refusals and its
// key, between the hands or not, the weapon hand keeping it, up or put down
// (and on which controller).
void SayTabletState(TabletLinesState& s, const vr::HandModeResult& hand, const vr::HandModeFrame& frame, bool inScene,
                    bool rolesSwapped);

// The scroll rolling the tablet up by itself: its start (from which share),
// its end - rolled up and closed, taken again, or the menus gone another way.
void SayRollUp(TabletLinesState& s, const vr::HandModeResult& hand, float dt);

// The overlay standing in for a tablet the eyes missed (`standIn`), at the
// tablet's frame `serial`: its start and how long.
void SayStandIn(TabletLinesState& s, bool standIn, UInt32 serial);

// A book's page waited for (`waiting`, nothing shown meanwhile): how long,
// and whether it came (`placed`), the wait ran out with it still unread
// (`unread`: the menus' panel takes it) or the book closed.
void SayBookWait(TabletLinesState& s, bool waiting, bool unread, bool placed, float dt);

// Back in the hand after a gap short enough that its unroll was kept
// (`before`: the clock before this frame's step) - not unrolled again (TAB-2).
void SayUnrollKept(TabletLinesState& s, const vr::UnrollClockState& before, bool inHand);

// The game's cursor sprite kept hidden by the latch alone - a laser was on the
// menus, it is gone now - said once a menu (game::StepMenuCursorHidden, MM-3).
void SayCursorKept(TabletLinesState& s, bool keptByLatch, bool menuUp);

}  // namespace obvr::camera::hands
