// Checks the tablet's roll-up frame by frame (vr/TabletScroll.h; Nadi,
// 2026-11-30: "nein es soll sich einrollen" - docs/flicker-inventory.md
// TAB-10, with TAB-9's untracked frames): what share of the page is drawn
// each frame (vr::TabletDrawnShare, as camera/hands/ControlsOut.cpp draws it)
// and when the menus' close goes out. Let go short of open, brought back by
// the hands, the free end taken (as the page is held, at its middle, and far
// out), the free hand letting go, taken again mid roll-up, grips spammed, a
// hand or the head untracked, the hands brought together within one frame -
// each at 90 Hz, at 30 Hz and with a jittering
// frame time. Nothing may vanish or jump in a frame: the share changes by the
// hands' own motion or by at most one frame of the unroll's pace
// (kTabletUnrollSeconds), the close goes out only once nothing is drawn, and
// nothing comes back after it.
//
// Uses only what the scroll had before this change, so it also builds against
// the old header (the red run: docs/flicker-inventory.md, "What
// flicker-tab-1130 fixed").

#include <cstdio>

#include "vr/TabletOverlayGate.h"
#include "vr/TabletScroll.h"

using namespace obvr;
using namespace obvr::vr;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool condition, const char* what) {
	++g_checks;
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

constexpr float kEps = 0.0005f;

// The frame's time: 90 Hz, 30 Hz, or jittering between 1/120 and 1/30.
enum class Clock { Hz90, Hz30, Jitter };

struct Timer {
	Clock clock;
	unsigned seed = 12345u;
	float Next() {
		if (clock == Clock::Hz90) {
			return 1.0f / 90.0f;
		}
		if (clock == Clock::Hz30) {
			return 1.0f / 30.0f;
		}
		seed = seed * 1103515245u + 12345u;
		const float u = static_cast<float>((seed >> 8) & 0xFFFFu) / 65535.0f;
		return 1.0f / 120.0f + u * (1.0f / 30.0f - 1.0f / 120.0f);
	}
};

const char* ClockName(Clock c) { return c == Clock::Hz90 ? "90 Hz" : (c == Clock::Hz30 ? "30 Hz" : "jittering"); }

// The palms `apart` metres apart at the inventory ring, in menu mode.
TabletScrollFrame Hands(float apart, bool leftGrip, bool rightGrip, float dt, bool menu = true) {
	TabletScrollFrame f;
	f.allowed = true;
	f.handsEmpty = true;
	f.tracked = true;
	f.menuMode = menu;
	f.head = NiPoint3{0.0f, 0.0f, 0.0f};
	f.headForward = NiPoint3{0.0f, 0.0f, -1.0f};
	f.left = NiPoint3{-0.5f * apart, -0.33f, -0.17f};
	f.right = NiPoint3{0.5f * apart, -0.33f, -0.17f};
	f.leftController = f.left;
	f.rightController = f.right;
	f.grip[0] = leftGrip;
	f.grip[1] = rightGrip;
	f.fullMetres = 0.40f;
	f.dt = dt;
	return f;
}

// What a frame showed: the share drawn (the B's clock at open, as it is kept
// while the scroll's share is shown) - nothing outside menu mode - and the key.
struct Seen {
	float share = 0.0f;
	bool key = false;
};

Seen Step(TabletScrollState& s, const TabletScrollFrame& f) {
	const TabletScrollResult r = StepTabletScroll(s, f);
	Seen seen;
	seen.share = f.menuMode ? TabletDrawnShare(r.rolledUp, r.betweenHands ? r.amount : -1.0f, 1.0f) : 0.0f;
	seen.key = r.menuKey;
	return seen;
}

// The palms' distance that shows `share` on a scroll begun 0.12 m apart (the
// tablet 0.40 wide: open 0.28 further apart).
float ApartFor(float share) { return 0.12f + share * 0.28f; }

// Begun with the hands together and pulled open to `share`, settled.
Seen OpenTo(TabletScrollState& s, Timer& t, float share) {
	Step(s, Hands(0.12f, false, false, t.Next(), false));
	Step(s, Hands(0.12f, true, true, t.Next(), false));
	Seen seen;
	for (int i = 0; i < 3; ++i) {
		seen = Step(s, Hands(ApartFor(share), true, true, t.Next()));
	}
	return seen;
}

// Frames on the hands as they are, until the close goes out (or 3 s): the
// share never drops by more than a frame's pace, the close only once nothing
// is drawn, nothing back after it. `from` the share shown the frame before.
struct RollWatch {
	bool smooth = true;      // no frame dropped by more than the pace
	bool keyAtNothing = true;  // the key on a frame that drew nothing, after a frame of at most one step
	bool keySent = false;
	float seconds = 0.0f;    // from the first frame to the key
	bool stayedDown = true;  // nothing drawn after the key
};

RollWatch WatchRoll(TabletScrollState& s, Timer& t, float apart, bool leftGrip, bool rightGrip, float from) {
	RollWatch w;
	float last = from;
	for (int frame = 0; frame < 400 && !w.keySent; ++frame) {
		const float dt = t.Next();
		const Seen seen = Step(s, Hands(apart, leftGrip, rightGrip, dt));
		w.seconds += dt;
		w.smooth = w.smooth && seen.share >= last - dt / kTabletUnrollSeconds - kEps;
		if (seen.key) {
			w.keySent = true;
			w.keyAtNothing = seen.share == 0.0f && last <= dt / kTabletUnrollSeconds + kEps;
		}
		last = seen.share;
	}
	for (int frame = 0; frame < 5; ++frame) {
		w.stayedDown = w.stayedDown && Step(s, Hands(apart, leftGrip, rightGrip, t.Next())).share == 0.0f;
	}
	return w;
}

void TestLetGoShort(Clock clock) {
	std::printf("Let go short of open (%s):\n", ClockName(clock));
	const float shares[3] = {0.3f, 0.6f, 0.9f};
	for (const float share : shares) {
		Timer t{clock};
		TabletScrollState s;
		const Seen open = OpenTo(s, t, share);
		const float dt = t.Next();
		const Seen letGo = Step(s, Hands(ApartFor(share), true, false, dt));
		Check(letGo.share >= open.share - dt / kTabletUnrollSeconds - kEps && !letGo.key,
		      "  the frame the right lets go: the page still there, at most a frame's step less, no close yet");
		const RollWatch w = WatchRoll(s, t, ApartFor(share), true, false, letGo.share);
		Check(w.smooth, "  each frame after: down by at most one frame of the unroll's pace");
		Check(w.keySent && w.keyAtNothing, "  the close goes out on the frame the page is rolled up, not before");
		Check(w.seconds + 0.034f >= share * kTabletUnrollSeconds,
		      "  it took about the unroll's time for that share (no shortcut)");
		Check(w.stayedDown, "  nothing back after the close, the menus still fading");
	}
}

void TestBroughtBack(Clock clock) {
	std::printf("Brought back by the hands to nothing (%s):\n", ClockName(clock));
	Timer t{clock};
	TabletScrollState s;
	Seen seen = OpenTo(s, t, 0.8f);
	bool smooth = true;
	bool key = false;
	float apart = ApartFor(0.8f);
	// 5 mm a frame, 0.018 of the share: a hand brought back in about a second at 45 frames.
	const float handStep = 0.005f / 0.28f;
	for (int frame = 0; frame < 300 && !key; ++frame) {
		apart = apart > 0.13f ? apart - 0.005f : apart;
		const float dt = t.Next();
		const float last = seen.share;
		seen = Step(s, Hands(apart, true, true, dt));
		smooth = smooth && seen.share >= last - handStep - dt / kTabletUnrollSeconds - kEps;
		key = seen.key;
		if (key) {
			Check(seen.share == 0.0f && last <= handStep + dt / kTabletUnrollSeconds + kEps,
			      "  the close on the frame it is rolled up, after the last bit rolled by itself");
		}
	}
	Check(smooth, "  no frame lost more than the hands' step and a frame's pace");
	Check(key, "  closed");
}

// Taken again after `k` frames of rolling back: on from the share shown.
void TestTakenAgain(Clock clock) {
	std::printf("Taken again mid roll-up (%s):\n", ClockName(clock));
	// At 30 Hz a share of 0.7 rolls up in about seven frames: taken within five.
	const int afterFrames[3] = {1, 3, 5};
	for (const int k : afterFrames) {
		Timer t{clock};
		TabletScrollState s;
		OpenTo(s, t, 0.7f);
		Seen seen = Step(s, Hands(ApartFor(0.7f), true, false, t.Next()));
		bool closed = seen.key;
		for (int i = 0; i < k; ++i) {
			seen = Step(s, Hands(ApartFor(0.7f), true, false, t.Next()));
			closed = closed || seen.key;
		}
		const float before = seen.share;
		seen = Step(s, Hands(ApartFor(0.7f), true, true, t.Next()));
		Check(!closed && seen.share > 0.0f && seen.share <= before + kEps && seen.share >= before - kEps,
		      "  the grip pressed again: the share it showed, no jump, no close");
		const Seen still = Step(s, Hands(ApartFor(0.7f), true, true, t.Next()));
		Check(still.share >= before - kEps && still.share <= before + kEps && !still.key,
		      "  held still the frame after: the same share - the hands' distance now means that share");
		float apart = ApartFor(0.7f);
		bool rising = true;
		float last = still.share;
		for (int i = 0; i < 80; ++i) {
			apart += 0.01f;
			seen = Step(s, Hands(apart, true, true, t.Next()));
			rising = rising && seen.share >= last - kEps && !seen.key;
			last = seen.share;
		}
		Check(rising && seen.share == 1.0f, "  pulled apart: it opens on from there to fully open, no close");
		seen = Step(s, Hands(apart, true, false, t.Next()));
		Check(seen.share == 1.0f && !seen.key, "  let go fully open: held, open");
	}
}

// The right grip let go and taken every frame, or every other frame, the
// hands still: let go it rolls a frame's pace, taken it stays - never more
// than that at once, never up, the close only once rolled up. Every frame, a
// frame let go only goes over to rolling and the next takes it again, so it
// stays as it is; every other frame it rolls up in steps.
void TestSpam(Clock clock) {
	std::printf("Grips spammed mid roll-up (%s):\n", ClockName(clock));
	for (int period = 1; period <= 2; ++period) {
		Timer t{clock};
		TabletScrollState s;
		Seen seen = OpenTo(s, t, 0.6f);
		bool smooth = true;
		bool keyEarly = false;
		bool key = false;
		for (int frame = 0; frame < 400 && !key; ++frame) {
			const bool grip = (frame / period) % 2 == 1;
			const float dt = t.Next();
			const float last = seen.share;
			seen = Step(s, Hands(ApartFor(0.6f), true, grip, dt));
			smooth = smooth && seen.share >= last - dt / kTabletUnrollSeconds - kEps && seen.share <= last + kEps;
			key = seen.key;
			keyEarly = keyEarly || (key && last > dt / kTabletUnrollSeconds + kEps);
		}
		Check(smooth && !keyEarly, period == 1 ? "  every frame: never down by more than a frame's pace, never up"
		                                       : "  every other frame: never down by more than a frame's pace, never up");
		if (period == 2) {
			Check(key, "  every other frame: rolled up in steps, then closed");
		}
	}
}

// A hand or the head untracked while it unrolls (TAB-9).
void TestUntrackedUnrolling(Clock clock) {
	std::printf("Untracked while unrolling (%s):\n", ClockName(clock));
	Timer t{clock};
	TabletScrollState s;
	OpenTo(s, t, 0.5f);
	TabletScrollFrame f = Hands(ApartFor(0.5f), true, true, t.Next());
	f.tracked = false;
	Seen seen = Step(s, f);
	Check(seen.share >= 0.5f - kEps && seen.share <= 0.5f + kEps && !seen.key, "  one frame untracked: kept as it is");
	seen = Step(s, Hands(ApartFor(0.6f), true, true, t.Next()));
	Check(seen.share > 0.55f && !seen.key, "  tracked again: unrolling on");
	float lost = 0.0f;
	bool kept = true;
	while (lost < 0.3f) {
		f = Hands(ApartFor(0.6f), true, true, t.Next());
		f.tracked = false;
		lost += f.dt;
		seen = Step(s, f);
		kept = kept && seen.share > 0.55f && !seen.key;
	}
	Check(kept, "  0.3 s untracked: kept as it is all along");
	seen = Step(s, Hands(ApartFor(0.6f), true, true, t.Next()));
	Check(seen.share > 0.55f, "  back: as it was");
	// Lost for good: it rolls up by itself, the close once it is gone.
	float last = seen.share;
	bool smooth = true;
	bool key = false;
	bool keyEarly = false;
	for (int frame = 0; frame < 400 && !key; ++frame) {
		f = Hands(ApartFor(0.6f), true, true, t.Next());
		f.tracked = false;
		seen = Step(s, f);
		smooth = smooth && seen.share >= last - f.dt / kTabletUnrollSeconds - kEps;
		key = seen.key;
		keyEarly = keyEarly || (key && last > f.dt / kTabletUnrollSeconds + kEps);
		last = seen.share;
	}
	Check(smooth && key && !keyEarly, "  lost for good: after the hold it rolls up by itself, the close once rolled up");
}

// Opened by the B, the free end taken with the palms 0.40 apart, rolled half
// up by the hands, then a frame untracked; the free hand letting go.
void TestUntrackedRollingUp(Clock clock) {
	std::printf("Untracked while the free hand rolls it up (%s):\n", ClockName(clock));
	Timer t{clock};
	TabletScrollState s;
	TabletScrollFrame f = Hands(0.40f, false, false, t.Next());
	f.handsEmpty = false;
	f.tabletUp = true;
	Step(s, f);  // held by the off hand (the left)
	f = Hands(0.40f, false, true, t.Next());
	f.tabletUp = true;
	f.freeEndValid = true;
	f.freeEnd = f.right;
	Seen seen = Step(s, f);
	Check(seen.share == 1.0f, "  the free end taken: still fully open that frame");
	for (int i = 0; i < 4; ++i) {
		f = Hands(0.32f, false, true, t.Next());
		f.tabletUp = true;
		seen = Step(s, f);
	}
	Check(seen.share > 0.45f && seen.share < 0.55f, "  the palms brought 8 cm closer: half rolled up");
	const float half = seen.share;
	f = Hands(0.32f, false, true, t.Next());
	f.tabletUp = true;
	f.tracked = false;
	seen = Step(s, f);
	Check(seen.share >= half - kEps && seen.share <= half + kEps && !seen.key,
	      "  a frame untracked: kept as it is, not open again at once");
	f = Hands(0.32f, false, true, t.Next());
	f.tabletUp = true;
	seen = Step(s, f);
	Check(seen.share >= half - kEps && seen.share <= half + kEps, "  tracked again: as it was");
	// The free hand lets go: it opens again, at the unroll's pace.
	bool paced = true;
	float last = seen.share;
	for (int i = 0; i < 120; ++i) {
		f = Hands(0.32f, false, false, t.Next());
		f.tabletUp = true;
		seen = Step(s, f);
		paced = paced && seen.share <= last + f.dt / kTabletUnrollSeconds + kEps && seen.share >= last - kEps;
		last = seen.share;
	}
	Check(paced && seen.share == 1.0f && !seen.key, "  the free hand let go: open again by itself at the pace, no jump");
}

// The free end taken on a tablet the gesture opened: far out (the palms 0.30
// apart) and as it is held now, at its middle (the palms about as close as
// where the scroll began).
void TestFreeEnd(Clock clock) {
	std::printf("The free end taken (%s):\n", ClockName(clock));
	for (int near = 0; near < 2; ++near) {
		Timer t{clock};
		TabletScrollState s;
		OpenTo(s, t, 1.0f);
		Step(s, Hands(ApartFor(1.0f), false, true, t.Next()));  // held by the right
		Step(s, Hands(0.30f, false, false, t.Next()));
		const float apart = near == 1 ? 0.14f : 0.30f;
		TabletScrollFrame f = Hands(apart, true, false, t.Next());
		f.freeEndValid = true;
		f.freeEnd = f.left;
		Seen seen = Step(s, f);
		Check(seen.share == 1.0f && !seen.key,
		      near == 1 ? "  the palms as close as where it began: still fully open that frame"
		                : "  the palms 0.30 apart: still fully open that frame, not where the scroll began");
		if (near == 1) {
			// Taken there it is handed to that hand and stays open (Nadi, 2026-11-30:
			// the grip at the free end hands it over); before, it rolled up by itself
			// at once. Rolled up by the hands 10 cm closer (handRollMetres).
			bool open = true;
			for (int frame = 0; frame < 60; ++frame) {
				seen = Step(s, Hands(apart, true, false, t.Next()));
				open = open && seen.share == 1.0f && !seen.key;
			}
			Check(open, "  then it stays open in the hand that took it, the grip kept (handed over, not closed)");
			bool smooth = true;
			bool key = false;
			bool keyEarly = false;
			float hands = apart;
			for (int frame = 0; frame < 300 && !key; ++frame) {
				hands = hands > apart - 0.095f ? hands - 0.005f : hands;
				const float dt = t.Next();
				const float last = seen.share;
				seen = Step(s, Hands(hands, true, false, dt));
				smooth = smooth && seen.share >= last - 0.005f / 0.10f - dt / kTabletUnrollSeconds - kEps;
				key = seen.key;
				keyEarly = keyEarly || (key && last > 0.005f / 0.10f + dt / kTabletUnrollSeconds + kEps);
			}
			Check(smooth && key && !keyEarly, "  brought 10 cm closer: rolled up without a jump, the close once rolled up");
			continue;
		}
		// Brought together 5 mm a frame: 0.028 of the share between 0.30 and 0.12 apart.
		bool smooth = true;
		bool key = false;
		bool keyEarly = false;
		float hands = apart;
		for (int frame = 0; frame < 300 && !key; ++frame) {
			hands = hands > 0.125f ? hands - 0.005f : hands;
			const float dt = t.Next();
			const float last = seen.share;
			seen = Step(s, Hands(hands, true, false, dt));
			smooth = smooth && seen.share >= last - 0.005f / 0.18f - dt / kTabletUnrollSeconds - kEps;
			key = seen.key;
			keyEarly = keyEarly || (key && last > 0.005f / 0.18f + dt / kTabletUnrollSeconds + kEps);
		}
		Check(smooth && key && !keyEarly, "  brought together: rolled up without a jump, the close once rolled up");
	}
}

// The hands brought back together within one frame - a fast hand at 30 Hz,
// or one that jumps as its tracking comes back: the page follows them down to
// the last bit, which rolls up by itself; never shown one frame and gone the
// next. While both grips unroll it after a pull, and while the free hand
// rolls it up held (the free end taken with the palms 0.30 apart).
void TestJumpedTogether(Clock clock) {
	std::printf("The hands together within one frame (%s):\n", ClockName(clock));
	for (int held = 0; held < 2; ++held) {
		Timer t{clock};
		TabletScrollState s;
		Seen seen = OpenTo(s, t, held == 1 ? 1.0f : 0.6f);
		bool right = true;
		if (held == 1) {
			Step(s, Hands(ApartFor(1.0f), false, true, t.Next()));  // held by the right
			Step(s, Hands(0.30f, false, false, t.Next()));
			TabletScrollFrame f = Hands(0.30f, true, false, t.Next());
			f.freeEndValid = true;
			f.freeEnd = f.left;
			seen = Step(s, f);
			right = false;
		}
		const float dt = t.Next();
		const float before = seen.share;
		seen = Step(s, Hands(0.12f, true, right, dt));
		Check(seen.share > 0.0f && !seen.key,
		      held == 1 ? "  held, the free end's hand at the holder's in a frame: the last bit still drawn, no close"
		                : "  unrolled, the hands back where it began in a frame: the last bit still drawn, no close");
		Check(seen.share <= before + kEps, "  never more open than before");
		const RollWatch w = WatchRoll(s, t, 0.12f, true, right, seen.share);
		Check(w.smooth && w.keySent && w.keyAtNothing && w.stayedDown,
		      "  then the last bit rolls up by itself, the close once rolled up, nothing back");
	}
}

// A book or a letter on the page - read by the A on a held book, or from the
// inventory over the pages - never rolls up and never closes by the hands
// (Nadi, 2026-11-30: "bücher darf ich nicht mit der inventar öffnen geste
// schließen können"): the free hand's grip at its free end only hands it
// over, and the hands brought together after it leave it open; a book that
// comes up while the page rolls up stops the roll and the page opens again at
// the unroll's pace. The book closes by its own Exit or the left B.
void BringTogether(TabletScrollState& s, Timer& t, float from, bool leftGrip, bool rightGrip, bool book, bool& open,
                   bool& key) {
	for (float hands = from; hands > 0.02f; hands -= 0.005f) {
		TabletScrollFrame f = Hands(hands, leftGrip, rightGrip, t.Next());
		f.bookUp = book;
		const Seen seen = Step(s, f);
		open = open && seen.share == 1.0f;
		key = key || seen.key;
	}
}

void TestBookNeverRolls(Clock clock) {
	std::printf("A book on the page (%s):\n", ClockName(clock));
	for (int by = 0; by < 2; ++by) {
		Timer t{clock};
		TabletScrollState s;
		if (by == 0) {
			// The A on a book the right hand holds: the page in that hand.
			TabletScrollFrame f = Hands(0.30f, false, true, t.Next());
			f.handsEmpty = false;
			f.tabletUp = true;
			f.heldBook = 1;
			f.bookUp = true;
			Step(s, f);
		} else {
			// The inventory unrolled by the hands, held by the right, a book read from it.
			OpenTo(s, t, 1.0f);
			Step(s, Hands(ApartFor(1.0f), false, true, t.Next()));
		}
		bool open = true;
		bool key = false;
		for (int round = 0; round < 3; ++round) {
			// The free hand's grip at the free end, then the hands brought together, the grip kept.
			const bool leftTakes = round % 2 == 0;
			TabletScrollFrame f = Hands(0.30f, leftTakes, !leftTakes, t.Next());
			f.bookUp = true;
			f.freeEndValid = true;
			f.freeEnd = leftTakes ? f.left : f.right;
			const TabletScrollResult r = StepTabletScroll(s, f);
			Check(r.handedOver, by == 0 ? "  read by the A: the free end's grip hands the page over"
			                            : "  read from the inventory: the free end's grip hands the page over");
			open = open && !r.menuKey;
			BringTogether(s, t, 0.30f, leftTakes, !leftTakes, true, open, key);
			Step(s, Hands(0.30f, false, false, t.Next()));  // the grip let go
		}
		Check(open && !key, "  brought together three times, the grip kept: fully open every frame, no close");
	}
	// Rolling up by the free hand when the book comes up: no close, open again at the pace.
	Timer t{clock};
	TabletScrollState s;
	OpenTo(s, t, 1.0f);
	Step(s, Hands(ApartFor(1.0f), false, true, t.Next()));
	Step(s, Hands(0.30f, false, false, t.Next()));
	TabletScrollFrame f = Hands(0.30f, true, false, t.Next());
	f.freeEndValid = true;
	f.freeEnd = f.left;
	Seen seen = Step(s, f);
	for (int frame = 0; frame < 8; ++frame) {
		seen = Step(s, Hands(0.30f - 0.01f * static_cast<float>(frame + 1), true, false, t.Next()));
	}
	Check(seen.share < 1.0f && seen.share > 0.0f, "  rolling up by the free hand: part open");
	bool smooth = true;
	bool key = false;
	float last = seen.share;
	for (int frame = 0; frame < 120; ++frame) {
		const float dt = t.Next();
		TabletScrollFrame g = Hands(0.10f, true, false, dt);
		g.bookUp = true;
		seen = Step(s, g);
		smooth = smooth && seen.share >= last - kEps && seen.share <= last + dt / kTabletUnrollSeconds + kEps;
		key = key || seen.key;
		last = seen.share;
	}
	Check(smooth && !key && seen.share == 1.0f,
	      "  a book up meanwhile: no close, the page opens again at the unroll's pace, never a jump");
}

void TestByButtonUnchanged(Clock clock) {
	std::printf("Opened and closed by the B (%s):\n", ClockName(clock));
	Timer t{clock};
	TabletScrollState s;
	TabletScrollFrame f = Hands(0.40f, false, false, t.Next());
	f.handsEmpty = false;
	f.tabletUp = true;
	const Seen seen = Step(s, f);
	Check(seen.share == 1.0f && !seen.key, "  held by the off hand: its own clock's share, no key");
	const Seen closed = Step(s, Hands(0.40f, false, false, t.Next(), false));
	Check(closed.share == 0.0f && !closed.key, "  closed by the B: the scroll sends nothing");
}

}  // namespace

int main() {
	const Clock clocks[3] = {Clock::Hz90, Clock::Hz30, Clock::Jitter};
	for (const Clock clock : clocks) {
		TestLetGoShort(clock);
		TestBroughtBack(clock);
		TestTakenAgain(clock);
		TestSpam(clock);
		TestUntrackedUnrolling(clock);
		TestUntrackedRollingUp(clock);
		TestFreeEnd(clock);
		TestJumpedTogether(clock);
		TestByButtonUnchanged(clock);
		TestBookNeverRolls(clock);
	}
	std::printf("%d of %d check(s) failed\n", g_failures, g_checks);
	return g_failures == 0 ? 0 : 1;
}
