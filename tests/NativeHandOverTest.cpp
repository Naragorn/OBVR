// Checks how one of OBVR's windows hands over to the next (ui/NativeHandOver.h;
// docs/flicker-inventory.md NM-1), frame by frame against a model of the
// game's generic slot as Oblivion.exe keeps it (read 2026-11-30): MenuQue's
// show is the game's 0x005A3FF0 - with a generic window open or fading in the
// new one is queued, with one fading out the old is deleted and the new made
// at once; a closed menu leaves the stack and fades out, and the interface
// goes back to the game (the HUD shown, the world running) only when the
// faded window is deleted in the fade walk 0x00583F40.
//
// The host's ticks as game/NativeMenuPrototype.cpp runs them: a settings row
// asks for the controls card, the settings window is closed by its own close
// tile, and the card opens when no window stands in the way. Each frame is
// the host's tick, then the game's interface update, then the frame drawn.
// The old rule: a window stands while its root is in the slot.

#include <cstdio>

#include "ui/NativeHandOver.h"

using namespace obvr::ui;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// The game's side: one generic slot, the stack's generic entry, the
// interface's mode (1 the game, 3 opening, 2 menu mode, 4 leaving).
struct Game {
	int slot = 0;  // the window's serial in the slot, 0 for none
	UInt32 state = 0;
	int fadeLeft = 0;
	bool inStack = false;
	int queued = 0;
	int serials = 1;
	int fadeFrames = 17;      // about 0.24 s at 72 Hz (inventory spec 26.3)
	bool mainMenu = false;    // the main menu under it: the mode never goes back to the game
	bool syncClose = true;    // the close tile takes the window into its fade within the click
	bool closeLater = false;
	unsigned char mode = 1;
};

int Show(Game& g) {
	if (g.slot != 0 && (g.state == kGenericOpen || g.state == kGenericFadingIn)) {
		g.queued = g.serials++;
		return 0;  // queued: shown when the old one has faded out
	}
	g.slot = g.serials++;  // a window fading out is deleted, the new one made
	g.state = kGenericFadingIn;
	g.fadeLeft = g.fadeFrames;
	g.inStack = true;
	g.mode = 3;
	return g.slot;
}

void CloseNow(Game& g) {
	g.state = kGenericFadingOut;
	g.fadeLeft = g.fadeFrames;
	g.inStack = false;
	if (!g.mainMenu) {
		g.mode = 4;
	}
}

void ClickClose(Game& g) {
	if (g.slot == 0) {
		return;
	}
	if (g.syncClose) {
		CloseNow(g);
	} else {
		g.closeLater = true;
	}
}

// The interface update, once a frame after the host's tick.
void Update(Game& g) {
	if (g.closeLater) {
		g.closeLater = false;
		CloseNow(g);
	}
	if (g.mode == 3) {
		g.mode = 2;
	}
	if (g.slot != 0 && g.state == kGenericFadingIn && --g.fadeLeft <= 0) {
		g.state = kGenericOpen;
	}
	if (g.slot != 0 && g.state == kGenericFadingOut && --g.fadeLeft <= 0) {
		g.slot = 0;
		g.state = 0;
		if (g.queued != 0) {
			g.slot = g.queued;
			g.queued = 0;
			g.state = kGenericFadingIn;
			g.fadeLeft = g.fadeFrames;
			g.inStack = true;
			g.mode = 3;
		} else if (!g.mainMenu && g.mode == 4) {
			g.mode = 1;
		}
	}
}

// The host: the settings window up, a row asks for the card.
struct Host {
	int ours = 0;          // g_ourRoot
	int released = 0;      // the root it last held
	bool settingsOpen = true;
	bool closeForCard = false;
	bool closing = false;  // its own close under way
	bool cardPending = false;
	bool cardOpen = false;
	int cardOpenedAt = -1;
	int shows = 0;
};

bool Stands(const Game& g, const Host& h) {
	return GenericWindowStands(g.slot != 0, g.slot != h.ours && g.slot == h.released, g.state);
}

void OpenCard(Game& g, Host& h, int frame) {
	h.cardPending = false;
	const int root = Show(g);
	++h.shows;
	if (root != 0) {
		h.ours = root;
		h.cardOpen = true;
		h.cardOpenedAt = frame;
	}
}

// One tick of the host. The settings' own close: taken when the game has it
// (OwnCloseTaken) - in the click's tick, or a later one - and then the tick
// goes on to the card. Closed some other way, the settings are released once
// their window stands no more, and that tick ends there (as FinishSettings's
// caller returns).
void Tick(Game& g, Host& h, int frame) {
	if (h.ours != 0) {
		h.released = h.ours;
	}
	if (h.settingsOpen) {
		if (h.closeForCard) {
			h.closeForCard = false;
			ClickClose(g);
			h.closing = true;
		}
		if (!h.closing) {
			if (!Stands(g, h) || g.slot != h.ours) {
				h.settingsOpen = false;
				h.ours = 0;
			}
			return;
		}
		if (!OwnCloseTaken(g.slot != 0, g.slot == h.ours, g.state)) {
			return;
		}
		h.closing = false;
		h.settingsOpen = false;
		h.ours = 0;
	}
	if (h.cardPending && !h.cardOpen && !Stands(g, h)) {
		OpenCard(g, h, frame);
	}
}

struct Run {
	int gameFrames = 0;       // frames drawn with the interface back in the game (HUD, world)
	int windowless = 0;       // frames drawn with no window of OBVR's at all
	int cardAt = -1;
	int shows = 0;
	int queuedShows = 0;
};

// The settings window opens at frame 0 and has faded in long before its row
// is clicked at kRowFrame.
constexpr int kRowFrame = 30;

Run HandOver(int fadeFrames, bool syncClose, bool mainMenu, int skipTick = -1) {
	Game g;
	g.fadeFrames = fadeFrames;
	g.syncClose = syncClose;
	g.mainMenu = mainMenu;
	g.mode = mainMenu ? 2 : 1;
	Host h;
	h.ours = Show(g);
	Run r;
	for (int frame = 0; frame < 100; ++frame) {
		if (frame == kRowFrame) {
			h.closeForCard = true;
			h.cardPending = true;
		}
		if (frame != skipTick) {
			Tick(g, h, frame);
		}
		Update(g);
		const bool between = frame >= kRowFrame && (h.cardOpenedAt < 0 || frame < h.cardOpenedAt + 1);
		if (between && g.mode == 1) {
			++r.gameFrames;
		}
		if (frame >= kRowFrame && g.slot == 0) {
			++r.windowless;
		}
	}
	r.cardAt = h.cardOpenedAt;
	r.shows = h.shows;
	r.queuedShows = g.queued != 0 ? 1 : 0;
	return r;
}

void TestTruthTables() {
	std::printf("The decisions\n");
	Check(!GenericWindowStands(false, false, 0), "no root: nothing stands");
	Check(GenericWindowStands(true, false, kGenericOpen), "a foreign window open stands");
	Check(GenericWindowStands(true, false, kGenericFadingOut), "a foreign window fading out stands");
	Check(GenericWindowStands(true, true, kGenericOpen), "OBVR's let-go window still open stands (a show would be queued)");
	Check(GenericWindowStands(true, true, kGenericFadingIn), "OBVR's let-go window fading in stands");
	Check(!GenericWindowStands(true, true, kGenericFadingOut), "OBVR's let-go window fading out stands in no one's way");
	Check(GenericWindowStands(true, true, 0), "a state that cannot be read: it stands");
	Check(OwnCloseTaken(false, true, 0), "the own close: the root gone - taken");
	Check(OwnCloseTaken(true, false, kGenericOpen), "the own close: another window in the slot - taken");
	Check(OwnCloseTaken(true, true, kGenericFadingOut), "the own close: fading out - taken");
	Check(!OwnCloseTaken(true, true, kGenericOpen), "the own close not yet in the game: not taken");
	Check(ShownWindow(true, kGenericFadingIn) && ShownWindow(true, kGenericOpen), "after a show: a window fading in or open is the new one");
	Check(!ShownWindow(true, kGenericFadingOut) && !ShownWindow(false, 0), "a window fading out, or none: nothing new came");
}

// The settings' own close, tick by tick, the way the host waits for it (the closing flag stays up while the
// answer is Waiting; Taken and GaveUp end it). `takenAt` is the tick the game takes the click, -1 = never.
// Returns the tick the closing state ended, or -1 when it was still up after `ticks`.
int ClosingEndsAt(int takenAt, int ticks, OwnCloseStep* how) {
	UInt32 waited = 0;
	for (int tick = 0; tick < ticks; ++tick) {
		const OwnCloseStep step = StepOwnClose(takenAt >= 0 && tick >= takenAt, waited);
		if (step != OwnCloseStep::Waiting) {
			*how = step;
			return tick;
		}
	}
	return -1;
}

void TestOwnCloseGivesUp() {
	std::printf("The own close, tick by tick: taken, never taken, taken late, reopened\n");
	OwnCloseStep how = OwnCloseStep::Waiting;
	Check(ClosingEndsAt(0, 100, &how) == 0 && how == OwnCloseStep::Taken, "taken in the click's tick: ends at once, as Taken");
	Check(ClosingEndsAt(3, 100, &how) == 3 && how == OwnCloseStep::Taken, "taken a few ticks late: Taken, no give-up");
	const int last = static_cast<int>(kOwnCloseGiveUpTicks) - 1;
	Check(ClosingEndsAt(last, 100, &how) == last && how == OwnCloseStep::Taken, "taken on the last tick before the limit: still Taken");
	Check(ClosingEndsAt(-1, 1000, &how) == last && how == OwnCloseStep::GaveUp, "never taken: gives up after the limit, not stuck forever");
	Check(ClosingEndsAt(last + 1, 1000, &how) == last && how == OwnCloseStep::GaveUp, "taken one tick too late: gave up first, harmless");
	// Reopen during closing: another window in the slot is Taken at once (OwnCloseTaken), the counter starts anew.
	UInt32 waited = 0;
	Check(StepOwnClose(false, waited) == OwnCloseStep::Waiting && waited == 1, "waiting counts a tick");
	Check(StepOwnClose(OwnCloseTaken(true, false, kGenericOpen), waited) == OwnCloseStep::Taken && waited == 0,
	      "a window of another reopened in the slot: Taken, counter reset");
	// After a give-up the next close starts from zero, so a second failure gives up again after the same wait.
	for (int round = 0; round < 3; ++round) {
		int ticks = 0;
		OwnCloseStep step = OwnCloseStep::Waiting;
		while (step == OwnCloseStep::Waiting && ticks < 1000) {
			step = StepOwnClose(false, waited);
			++ticks;
		}
		Check(step == OwnCloseStep::GaveUp && ticks == static_cast<int>(kOwnCloseGiveUpTicks), "each failed close gives up after the same wait");
	}
}

void Say(const char* what, const Run& r) {
	std::printf("    %s: %d frame(s) of the game between, %d without a window, the card at frame %d, %d show(s)%s\n",
	            what, r.gameFrames, r.windowless, r.cardAt, r.shows, r.queuedShows != 0 ? ", one queued" : "");
}

void TestSettingsToCard() {
	std::printf("Settings row -> controls card in the world, frame by frame (the row at frame %d)\n", kRowFrame);
	const Run r = HandOver(17, true, false);
	Say("72 Hz fade", r);
	Check(r.gameFrames == 0, "no frame of the game (HUD, world) between the settings and the card");
	Check(r.windowless == 0, "no frame without a window of OBVR's");
	Check(r.cardAt == kRowFrame, "the card opens in the tick the row closed the settings");
	Check(r.shows == 1 && r.queuedShows == 0, "one show, none queued by the game");
}

void TestStress() {
	std::printf("Stress: a slow frame rate, a close the game takes a frame later, a skipped tick\n");
	const Run slow = HandOver(9, true, false);
	Say("a fade of 9 frames (36 Hz)", slow);
	Check(slow.gameFrames == 0 && slow.windowless == 0, "a short fade: no frame of the game, none without a window");
	const Run late = HandOver(17, false, false);
	Say("the close taken a frame later", late);
	Check(late.gameFrames == 0 && late.windowless == 0 && late.shows == 1 && late.queuedShows == 0,
	      "the close a frame late: the card a tick later over the fade, never queued, no game frame");
	const Run gap = HandOver(17, false, false, kRowFrame + 1);
	Say("a tick skipped inside the fade", gap);
	Check(gap.gameFrames == 0 && gap.windowless == 0, "a skipped tick inside the fade: still no game frame");
}

// The right B over OBVR's controls card, frame by frame (EscapeIsWindowBack;
// NM-3): its press is the card's back - no Escape key for the game, whose
// Escape over a generic menu opened the pause menu on top - held, nothing
// more; with the card gone, a new press is the game's Escape again.
void TestEscapeOverWindow() {
	std::printf("The right B over OBVR's window, frame by frame\n");
	Check(!EscapeIsWindowBack(false, true), "no press: nothing");
	Check(EscapeIsWindowBack(true, true), "a press over OBVR's window: its back");
	Check(!EscapeIsWindowBack(true, false), "a press over another menu: the game's Escape");
	// Frames 0-9: the card up until the back's close takes it at frame 3 (it
	// fades, the stack has no generic menu from there); the B down 2-5 and
	// again 8-9. A press is its first frame down (StepRisingEdge).
	int escapes = 0;
	int backs = 0;
	bool wasDown = false;
	bool windowOnTop = true;
	for (int f = 0; f < 10; ++f) {
		const bool down = (f >= 2 && f <= 5) || f >= 8;
		const bool press = down && !wasDown;
		wasDown = down;
		const bool back = EscapeIsWindowBack(press, windowOnTop);
		backs += back ? 1 : 0;
		escapes += press && !back ? 1 : 0;
		if (back) {
			windowOnTop = false;  // the close tile clicked at the next tick: off the stack, fading
		}
	}
	Check(backs == 1, "one back: the press over the card");
	Check(escapes == 1, "one Escape for the game: the later press, with no window of OBVR's up");
}

// An outside close of the guide's window, frame by frame
// (HeldWindowClosedFromOutside; NM-4): Escape's back clicks its close tile at
// frame 3, the window fades for 17 frames, the game deletes it and at once
// makes a quest's box - a generic menu - at the same address (the allocator
// gives the block back: the 2026-11-28 log has the comfort and the combat
// page both at 1C08DE58). The guide must end at the fade's first tick and
// never take the box for its page.
void TestOutsideClose() {
	std::printf("An outside close of OBVR's window, then a quest's box at its address\n");
	Check(HeldWindowClosedFromOutside(false, false, 0), "the root gone: closed from outside");
	Check(HeldWindowClosedFromOutside(true, true, kGenericOpen), "another's window in the slot: closed from outside");
	Check(HeldWindowClosedFromOutside(true, false, kGenericFadingOut), "its own window fading out: closed from outside");
	Check(!HeldWindowClosedFromOutside(true, false, kGenericOpen) && !HeldWindowClosedFromOutside(true, false, kGenericFadingIn),
	      "its own window open or fading in: still up");
	const int kAddress = 0x1C08;
	int slot = kAddress;
	UInt32 state = kGenericOpen;
	int ours = kAddress;
	int endedAt = -1;
	int boxTakenForOurs = 0;
	for (int f = 0; f < 30; ++f) {
		if (f == 3) {
			state = kGenericFadingOut;  // the close tile, from Escape's back
		}
		if (f == 21) {
			state = kGenericFadingIn;  // deleted at its fade's end; the box made at the same address
		}
		if (ours != 0) {
			const bool foreign = slot != 0 && slot != ours;
			if (HeldWindowClosedFromOutside(slot != 0, foreign, state)) {
				ours = 0;
				endedAt = f;
			} else if (f >= 21) {
				++boxTakenForOurs;
			}
		}
	}
	std::printf("    the guide ended at frame %d, the box taken for its page on %d frame(s)\n", endedAt, boxTakenForOurs);
	Check(endedAt == 3, "the guide ends the tick its window starts to fade");
	Check(boxTakenForOurs == 0, "the box at the same address is never the guide's page");
}

void TestMainMenu() {
	std::printf("In front of the main menu (the guide's running page -> the controls card)\n");
	const Run r = HandOver(17, true, true);
	Say("main menu", r);
	Check(r.windowless == 0, "no frame of the dome without a window");
}

}  // namespace

int main() {
	TestTruthTables();
	TestOwnCloseGivesUp();
	TestSettingsToCard();
	TestStress();
	TestMainMenu();
	TestEscapeOverWindow();
	TestOutsideClose();
	if (g_failures > 0) {
		std::printf("native_hand_over_test: %d failure(s)\n", g_failures);
		return 1;
	}
	std::printf("native_hand_over_test: all passed\n");
	return 0;
}
