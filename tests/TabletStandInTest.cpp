// Checks the overlay standing in for the tablet the eyes missed, frame by
// frame through the whole pipeline (docs/flicker-inventory.md NEW-1). The
// frame as camera/CameraHook.cpp runs it [read]: the eyes' captures during the
// scene render draw the quad the hand step before set (render/TabletQuad.h
// DrawIntoWorld, BetweenScenePasses and AfterSecondScenePass); at Present the
// hand step reads which eyes had it (TakeTabletDrawnEyes), sets the quad for
// the next frame's captures and decides the layer's overlay
// (camera/hands/ControlsOut.cpp PlaceLayerOverlay: vr::TabletOnOverlay,
// vr::StepOverlayReturn); then OnFrameEnd submits this frame's eyes and the
// overlay (render/HudLayer.cpp Submit: render::DecideHudSubmit). So the
// overlay of frame N is decided from frame N's eyes and shown with them.
//
// What the compositor shows on the first frame an overlay is shown again is
// not known (inventory spec 31.1): the picture it is handed that frame, or
// the one it was handed before. Both are run. The rules run: today's, the one
// before NEW-1 (the stand-in primed, the overlay not handed pictures while
// the eyes draw the tablet), and today's prime without the hand-over - which
// shows what the hand-over is for. Checked per frame: the tablet seen (both
// eyes, or the overlay standing in with this frame's or last frame's
// picture), never the overlay over a tablet both eyes have, and the room's
// panel after the close primed as before (31.1).

#include <cstdio>

#include "render/HudPlacementLogic.h"
#include "vr/TabletOverlayGate.h"

using namespace obvr;
using namespace obvr::vr;
using obvr::render::DecideHudSubmit;
using obvr::render::HudSubmitAction;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

struct Rules {
	const char* name;
	bool (*overlayReturn)(OverlayReturnState& s, bool held, bool standIn);
	HudSubmitAction (*submit)(bool captured, bool tabletHidden, bool feedHidden, bool primed);
};

bool NowReturn(OverlayReturnState& s, bool held, bool standIn) { return StepOverlayReturn(s, held, standIn); }

// As at db418f6: the stand-in primed like the room's panel, nothing handed
// over while the overlay is kept off for the eyes.
bool OldReturn(OverlayReturnState& s, bool held, bool) {
	const bool prime = s.heldLast && !held;
	s.heldLast = held;
	return prime;
}

HudSubmitAction OldSubmit(bool captured, bool tabletHidden, bool, bool primed) {
	HudSubmitAction a;
	if (!captured || tabletHidden) {
		return a;
	}
	a.feed = true;
	a.show = !primed;
	a.spendPrime = primed;
	return a;
}

HudSubmitAction NoFeedSubmit(bool captured, bool tabletHidden, bool, bool primed) {
	return DecideHudSubmit(captured, tabletHidden, false, primed);
}

const Rules kNow{"today's rule", NowReturn, DecideHudSubmit};
const Rules kOld{"the rule before NEW-1", OldReturn, OldSubmit};
const Rules kNoFeed{"today's prime, nothing handed over while hidden", NowReturn, NoFeedSubmit};

// The script: frames 3-69 the tablet in the hand (half open the first two
// frames, then whole), its menus closing 70-79, the room's panel from 80.
// The eyes miss it on frame 12 (both), 20-22 (both), 40 (the left alone) and
// 60 (both).
constexpr int kFrames = 90;
bool Placed(int n) { return n >= 3 && n < 70; }
bool Closing(int n) { return n >= 70 && n < 80; }
float Share(int n) { return !Placed(n) ? 0.0f : (n < 5 ? 0.5f : 1.0f); }
UInt32 EyesGiven(int n) {
	if (n == 12 || (n >= 20 && n <= 22) || n == 60) {
		return 0;
	}
	return n == 40 ? 2u : 3u;
}

struct Outcome {
	int gone = 0;      // frames the tablet was given to the eyes and not seen
	int doubled = 0;   // the overlay over a tablet both eyes have
	int stale = 0;     // the overlay standing in with an old picture (shown on its first frame)
	int oneEye = 0;    // the left missed alone: the stand-in over the right eye's tablet (inherent)
	bool roomPrimed = false;  // the room's panel's first frame back hidden, its next shown with a fresh picture
};

// The pipeline over the script. `late`: the compositor shows, on an overlay's
// first frame shown again, the picture it was handed before that frame.
Outcome Run(const Rules& rules, bool late) {
	Outcome o;
	OverlayReturnState ret;
	bool prime = false;
	bool lastFull = false;
	bool quadValid = false;
	bool shownBefore = true;  // the world's HUD in the room before the open
	int lastFed = 0;          // the frame whose picture the compositor was last handed
	int fedBeforeThis = 0;
	int roomFrame = -1;
	for (int n = 1; n < kFrames; ++n) {
		// The eyes' captures: the quad the step before set.
		const UInt32 eyes = quadValid ? EyesGiven(n) : 0u;
		const bool given = quadValid;
		const bool givenWhole = lastFull;
		// The hand step at Present.
		const bool placed = Placed(n);
		const bool closing = Closing(n);
		const float share = Share(n);
		const bool tabletHidden = !TabletOnOverlay(true, share, eyes == 3, lastFull);
		const bool standIn = placed && !tabletHidden;
		const bool held = closing || (placed && tabletHidden);
		prime = rules.overlayReturn(ret, held, standIn) || prime;
		const bool atTablet = placed || closing;
		const bool hiddenAtTablet = atTablet && (closing || tabletHidden);
		const bool feedHidden = placed && tabletHidden;
		lastFull = placed && share >= 1.0f;
		quadValid = placed && share > 0.0f;
		// OnFrameEnd: the overlay's submit, and what the compositor shows.
		const HudSubmitAction a = rules.submit(true, hiddenAtTablet, feedHidden, prime);
		prime = prime && !a.spendPrime;
		fedBeforeThis = lastFed;
		lastFed = a.feed ? n : lastFed;
		const int picture = a.show ? ((late && !shownBefore) ? fedBeforeThis : n) : -1;
		const bool fresh = picture >= n - 1;
		if (given && givenWhole && placed) {
			const bool seen = eyes == 3 || (a.show && standIn);
			o.gone += seen ? 0 : 1;
			o.doubled += a.show && eyes == 3 ? 1 : 0;
			o.oneEye += eyes != 0 && eyes != 3 ? 1 : 0;
			o.stale += a.show && standIn && eyes == 0 && !fresh ? 1 : 0;
		}
		if (!placed && !closing && n >= 80 && roomFrame < 0) {
			roomFrame = n;
			o.roomPrimed = !a.show && a.feed;
		} else if (roomFrame >= 0 && n == roomFrame + 1) {
			o.roomPrimed = o.roomPrimed && a.show && fresh;
		}
		shownBefore = a.show;
	}
	return o;
}

void Report(const Rules& rules, bool late, const Outcome& o) {
	std::printf("    %s, the compositor showing %s: %d frame(s) gone, %d doubled, %d stale, %d one-eye, room %s\n",
	            rules.name, late ? "the picture handed before" : "the picture handed now", o.gone, o.doubled, o.stale,
	            o.oneEye, o.roomPrimed ? "primed" : "NOT primed");
}

void TestToday() {
	std::printf("Today's rule, both ways the compositor may show a picture:\n");
	for (int late = 0; late < 2; ++late) {
		const Outcome o = Run(kNow, late == 1);
		Report(kNow, late == 1, o);
		Check(o.gone == 0, "  no frame without the tablet: the overlay stands in the frame the eyes miss it");
		Check(o.doubled == 0, "  never the overlay over a tablet both eyes have, the frame they have it again included");
		Check(o.stale == 0, "  standing in with this frame's or last frame's picture");
		Check(o.oneEye == 1, "  the one frame the left eye alone missed it: the stand-in over the right eye's (inherent)");
		Check(o.roomPrimed, "  the room's panel after the close: its first frame primed, shown from the next (31.1)");
	}
}

void TestBefore() {
	std::printf("The rule before NEW-1 (red):\n");
	for (int late = 0; late < 2; ++late) {
		const Outcome o = Run(kOld, late == 1);
		Report(kOld, late == 1, o);
		Check(o.gone == 4, "  4 frames gone: each miss's first frame primed - the one-frame misses got no stand-in at all");
		Check(o.doubled == 0, "  no frame doubled: the overlay of frame N is decided from frame N's eyes");
		Check(o.roomPrimed, "  the room's panel primed as today");
	}
	std::printf("Today's prime without the hand-over while hidden:\n");
	const Outcome now = Run(kNoFeed, false);
	Report(kNoFeed, false, now);
	Check(now.gone == 0 && now.stale == 0, "  the compositor showing the picture handed now: fine");
	const Outcome late = Run(kNoFeed, true);
	Report(kNoFeed, true, late);
	Check(late.stale == 3,
	      "  showing the picture handed before: each episode's first frame with a picture from before it (the HUD "
	      "before the open, then the last episode's) - what the hand-over while hidden is for");
}

void TestDecide() {
	std::printf("The submit's decision:\n");
	HudSubmitAction a = DecideHudSubmit(false, false, false, false);
	Check(!a.feed && !a.show, "no picture: nothing handed over, hidden");
	a = DecideHudSubmit(true, false, false, false);
	Check(a.feed && a.show && !a.spendPrime, "a picture, nothing keeping it off: handed over, shown");
	a = DecideHudSubmit(true, true, true, false);
	Check(a.feed && !a.show, "kept off for the eyes' tablet: handed over, hidden");
	a = DecideHudSubmit(true, true, false, false);
	Check(!a.feed && !a.show, "kept off for the close or the gesture: nothing handed over, hidden (as before)");
	a = DecideHudSubmit(true, false, false, true);
	Check(a.feed && !a.show && a.spendPrime, "primed: handed over, hidden, the prime spent");
	a = DecideHudSubmit(true, true, true, true);
	Check(a.feed && !a.show && a.spendPrime, "primed while kept off for the eyes: spent by the picture handed over");
	a = DecideHudSubmit(false, false, false, true);
	Check(!a.spendPrime, "primed, no picture: the prime waits for one");
	OverlayReturnState s;
	StepOverlayReturn(s, true, false);
	Check(!StepOverlayReturn(s, false, true), "held, then standing in: not primed");
	StepOverlayReturn(s, true, false);
	Check(StepOverlayReturn(s, false, false), "held, then the room's panel: primed as before");
}

}  // namespace

int main() {
	TestDecide();
	TestToday();
	TestBefore();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
