// Checks how the start guide's pages hand over (ui/FirstStart.h
// FirstStartTurnTo; docs/flicker-inventory.md OB-1): a next page on the same
// window is written into the open one - no tick without the guide's window -
// and only a page with a window of its own, or the guide's end, closes it.
// Frame by frame through the whole chain, the host's ticks modelled as
// game/NativeMenuPrototype.cpp runs them: a closed window's root stays for
// the tick of its close at least, the next window opens on the first tick
// with no root.

#include <cstdio>

#include "ui/FirstStart.h"

using namespace obvr::ui;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

void TestTurns() {
	std::printf("The turns, page by page\n");
	Check(FirstStartTurnTo(FirstStartPage::Welcome, FirstStartPage::Mode) == FirstStartTurn::InPlace,
	      "welcome -> mode: the same window, written in place");
	Check(FirstStartTurnTo(FirstStartPage::Mode, FirstStartPage::Measure) == FirstStartTurn::InPlace,
	      "mode -> the T-pose: in place");
	Check(FirstStartTurnTo(FirstStartPage::Measure, FirstStartPage::Places) == FirstStartTurn::InPlace,
	      "the T-pose -> weapon places: in place");
	Check(FirstStartTurnTo(FirstStartPage::Places, FirstStartPage::Stow) == FirstStartTurn::InPlace,
	      "weapon places -> stow: in place");
	Check(FirstStartTurnTo(FirstStartPage::Stow, FirstStartPage::WhichHand) == FirstStartTurn::InPlace,
	      "stow -> which hand: in place");
	Check(FirstStartTurnTo(FirstStartPage::WhichHand, FirstStartPage::RunBy) == FirstStartTurn::InPlace,
	      "which hand -> running: in place");
	Check(FirstStartTurnTo(FirstStartPage::RunBy, FirstStartPage::Controls) == FirstStartTurn::Reopen,
	      "running -> the controls card: its own window, closed and opened");
	Check(FirstStartTurnTo(FirstStartPage::Controls, FirstStartPage::Comfort) == FirstStartTurn::Close,
	      "the controls card -> comfort: the settings' window, the guide's closes");
	Check(FirstStartTurnTo(FirstStartPage::Tutorial, FirstStartPage::Done) == FirstStartTurn::Close,
	      "the last page -> the end: closed");
	Check(FirstStartTurnTo(FirstStartPage::Seated, FirstStartPage::Done) == FirstStartTurn::Close,
	      "seated kept -> the end: closed");
	Check(SameWindowFile("a\\b.xml", "a\\b.xml") && !SameWindowFile("a\\b.xml", "a\\c.xml") &&
	          !SameWindowFile("a.xml", "a.xmlx") && !SameWindowFile(nullptr, "a.xml"),
	      "the window files compared by their text");
}

// The host, tick by tick: `root` the generic window's root this tick (a
// closed one lingers for its close's tick), `shown` whether the guide has a
// window up. A page is done on the tick after it opened.
struct Host {
	bool windowUp = false;   // g_chain.windowUp
	int closingTicks = 0;    // the old root still there after the close
	FirstStartPage page = FirstStartPage::Welcome;
	bool active = true;
	bool doneNext = false;
};

// One tick; true while some guide window stands (open, or closing).
bool Tick(Host& h, int& ticksWithout, int& reopens) {
	const bool root = h.windowUp || h.closingTicks > 0;
	if (h.closingTicks > 0) {
		--h.closingTicks;
	}
	if (!h.active) {
		return root;
	}
	if (!h.windowUp) {
		if (root) {
			return true;  // the page before is still closing
		}
		++ticksWithout;  // no window this tick: the gap the player sees
		h.windowUp = true;
		++reopens;
		h.doneNext = true;
		return false;
	}
	if (!h.doneNext) {
		h.doneNext = true;
		return true;
	}
	h.doneNext = false;
	const FirstStartPage next = FirstStartNext(h.page);
	switch (FirstStartTurnTo(h.page, next)) {
	case FirstStartTurn::InPlace:
		h.page = next;
		h.doneNext = true;
		return true;
	case FirstStartTurn::Reopen:
		h.page = next;
		h.windowUp = false;
		h.closingTicks = 1;
		return true;
	case FirstStartTurn::Close:
		h.windowUp = false;
		h.closingTicks = 1;
		h.active = false;
		return true;
	}
	return true;
}

void TestChainFrameByFrame() {
	std::printf("Frame by frame through the guide, welcome to the controls card\n");
	Host h;
	int ticksWithout = 0;
	int opens = 0;
	// The first window's own open is not a gap between pages.
	Tick(h, ticksWithout, opens);
	ticksWithout = 0;
	for (int tick = 0; tick < 60 && h.active; ++tick) {
		const FirstStartPage before = h.page;
		const bool shown = Tick(h, ticksWithout, opens);
		if (!shown) {
			std::printf("    tick %d: no guide window (on the way to %d after %d)\n", tick, static_cast<int>(h.page),
			            static_cast<int>(before));
		}
	}
	Check(!h.active, "the chain came through to its comfort page");
	Check(ticksWithout == 1, "one tick without a window in the whole chain: the controls card's own window");
	Check(opens == 2, "two windows opened: the guide's and the controls card's");
}

}  // namespace

int main() {
	TestTurns();
	TestChainFrameByFrame();
	if (g_failures > 0) {
		std::printf("first_start_turn_test: %d failure(s)\n", g_failures);
		return 1;
	}
	std::printf("first_start_turn_test: all passed\n");
	return 0;
}
