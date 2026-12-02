// Checks that a box new over the tablet's page is never seen where the game
// draws it on a flat screen (vr::MoveBoxAtPassEntry, game::MoveBoxesBeforePass;
// docs/flicker-inventory.md TAB-6), frame by frame through the order a frame
// runs in (camera/CameraHook.cpp): the game's update (a box made or answered,
// the menus opened), the first eye captured (the layer as the last 2D pass
// drew it), the 2D pass's entry (the new order's move, onto the paper read
// there - or the last one while the page is held), the 2D pass (the box drawn
// where its root stands), the second eye captured (this pass's picture),
// Present (the tablet's read: a box off the page's middle moved onto it; the
// tablet placed for the next frame's captures). The old order - moved at
// Present alone - showed each new box one frame at the game's place in each
// eye, the second eye first. The flows: one box; boxes made and answered on
// every other frame (spam); one answered and a new one made in the same
// frame; two boxes in one frame; one made in a frame whose page read fails
// (the page held, TAB-1); one made in the frame the menus open; the tablet
// not wanted (nothing moved, nothing to put back). The frame time plays no
// part: each step is one frame's order.

#include <cstdio>

#include "vr/TabletBoxes.h"

using namespace obvr;
using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

constexpr float kScreenWidth = 1280.0f;
constexpr float kScreenHeight = 960.0f;

// The Message box of the harness's run (tablet-box-first-frames.txt,
// 2026-11-30): 459,347..1247,614 where the game draws it, moved by -454,47.
UiRect GameBox() { return UiRect{459.0f, 347.0f, 1247.0f, 614.0f, true}; }
UiRect Paper() { return UiRect{50.0f, 120.0f, 748.0f, 935.0f, true}; }

struct SimBox {
	bool up = false;
	UInt32 serial = 0;  // a new box, a new root
	float dx = 0.0f;    // where its root stands, against the game's place
	float dy = 0.0f;
	UInt32 movedSerial = 0;  // the root the move was recorded for (MovedAlready)
	bool everMoved = false;
};

// What an eye shows of one box: nothing, the game's place, or the page's middle.
enum class Seen { Nothing, GamePlace, OnPage };

struct Picture {
	Seen box[2];
};

struct Sim {
	bool passEntry = false;  // the new order
	bool wanted = true;      // the tablet wanted (hands on, in the world)
	bool menusUp = false;
	SimBox boxes[2];
	bool pageHave = false;  // a page read or held at the last Present (vr::PageHoldState::have)
	bool tabletShown = false;  // placed at the last Present
	Picture lastPass{{Seen::Nothing, Seen::Nothing}};
	int wrongFirstEye = 0;
	int wrongSecondEye = 0;
	int shownOnPage = 0;
	UInt32 nextSerial = 1;
};

UiRect At(const SimBox& b) {
	return UiRect{GameBox().left + b.dx, GameBox().top + b.dy, GameBox().right + b.dx, GameBox().bottom + b.dy, true};
}

Seen Where(const SimBox& b) {
	if (!b.up) {
		return Seen::Nothing;
	}
	return ShiftOntoPage(At(b), Paper(), kScreenWidth, kScreenHeight).move ? Seen::GamePlace : Seen::OnPage;
}

void Move(SimBox& b) {
	const BoxShift shift = ShiftOntoPage(At(b), Paper(), kScreenWidth, kScreenHeight);
	if (shift.move) {
		b.dx += shift.dx;
		b.dy += shift.dy;
		b.movedSerial = b.serial;
		b.everMoved = true;
	}
}

void Count(Sim& s, const Picture& p, bool first) {
	if (!s.tabletShown) {
		return;
	}
	for (const Seen seen : p.box) {
		if (seen == Seen::GamePlace) {
			++(first ? s.wrongFirstEye : s.wrongSecondEye);
		} else if (seen == Seen::OnPage) {
			++s.shownOnPage;
		}
	}
}

struct Step {
	bool make[2] = {false, false};
	bool answer[2] = {false, false};
	bool readFails = false;  // no page read this frame, at the pass's entry nor at Present
	bool open = false;       // the menus open in this frame's update
};

void Frame(Sim& s, const Step& step) {
	s.menusUp = s.menusUp || step.open;
	for (int i = 0; i < 2; ++i) {
		if (step.answer[i]) {
			s.boxes[i] = SimBox{};
		}
		if (step.make[i]) {
			s.boxes[i] = SimBox{};
			s.boxes[i].up = true;
			s.boxes[i].serial = s.nextSerial++;
		}
	}
	Count(s, s.lastPass, true);  // the first eye: the last pass's picture
	if (s.passEntry && s.menusUp) {
		// The paper read there, or the last one while it may be held.
		const bool paper = !step.readFails || s.pageHave;
		for (SimBox& b : s.boxes) {
			if (b.up && paper &&
			    MoveBoxAtPassEntry(s.wanted, BoxesOnPage(true, TabletFigure::Tab), game::kMenuIdMessage,
			                       b.movedSerial == b.serial)) {
				Move(b);
			}
		}
	}
	const Picture drawn{{Where(s.boxes[0]), Where(s.boxes[1])}};
	Count(s, drawn, false);  // the second eye: this pass's picture
	s.lastPass = drawn;
	// Present: the tablet's read and its place for the next frame's captures.
	const bool read = s.wanted && s.menusUp && !step.readFails;
	const bool held = s.wanted && s.menusUp && step.readFails && s.pageHave;
	s.pageHave = read || held;
	if (read) {
		for (SimBox& b : s.boxes) {
			if (b.up) {
				Move(b);  // the read's own move (JoinFaceMenus): a box off the middle
			}
		}
	}
	s.tabletShown = read || held;
}

Sim Run(bool passEntry, int flow) {
	Sim s;
	s.passEntry = passEntry;
	s.wanted = flow != 6;
	Step none;
	Step one;
	one.make[0] = true;
	Step open = one;
	open.open = true;
	if (flow == 5) {
		Frame(s, none);  // in the world, the menus not up
		Frame(s, open);  // the box made in the frame the menus open
	} else {
		Step opening;
		opening.open = true;
		Frame(s, opening);
		for (int f = 0; f < 4; ++f) {
			Frame(s, none);  // the page up and read
		}
		Step answered;
		answered.answer[0] = true;
		Step both;
		both.make[0] = both.make[1] = true;
		Step failing = one;
		failing.readFails = true;
		Step stillFailing;
		stillFailing.readFails = true;
		Step anew = one;
		anew.answer[0] = true;
		switch (flow) {
		case 1:  // made and answered on every other frame
			for (int f = 0; f < 10; ++f) {
				Frame(s, (f % 2) == 0 ? one : answered);
			}
			break;
		case 2:  // answered and a new one made in the same frame
			Frame(s, one);
			Frame(s, none);
			Frame(s, anew);
			break;
		case 3:
			Frame(s, both);
			break;
		case 4:  // made in a frame whose page read fails, then the next fails too
			Frame(s, failing);
			Frame(s, stillFailing);
			break;
		default:  // one box; the tablet not wanted
			Frame(s, one);
			break;
		}
	}
	for (int f = 0; f < 6; ++f) {
		Frame(s, none);
	}
	return s;
}

const char* kFlows[6] = {"one box", "made and answered every other frame", "answered and made anew in one frame",
                         "two boxes in one frame", "made with the page read failing (held)",
                         "made in the frame the menus open"};

void TestFlows() {
	std::printf("A new box over the page, frame by frame through a frame's order:\n");
	int oldWrong = 0;
	for (int flow = 0; flow < 6; ++flow) {
		const Sim was = Run(false, flow);
		const Sim now = Run(true, flow);
		oldWrong += was.wrongFirstEye + was.wrongSecondEye;
		char line[220];
		std::snprintf(line, sizeof line,
		              "%s: never at the game's place in an eye (%d first-eye, %d second-eye frames; the old order: %d and %d)",
		              kFlows[flow], now.wrongFirstEye, now.wrongSecondEye, was.wrongFirstEye, was.wrongSecondEye);
		Check(now.wrongFirstEye == 0 && now.wrongSecondEye == 0, line);
		std::snprintf(line, sizeof line, "%s: the box seen on the page all the same (%d eye pictures)", kFlows[flow],
		              now.shownOnPage);
		Check(now.shownOnPage > 0, line);
	}
	char line[160];
	std::snprintf(line, sizeof line, "the old order shows the game's place in %d eye pictures over the flows", oldWrong);
	Check(oldWrong > 0, line);
	const Sim one = Run(false, 0);
	Check(one.wrongFirstEye == 1 && one.wrongSecondEye == 1,
	      "the old order, one box: one frame at the game's place in each eye (the harness's eye series, 2026-11-30)");
	const Sim unwanted = Run(true, 6);
	Check(!unwanted.boxes[0].everMoved && unwanted.shownOnPage == 0,
	      "the tablet not wanted: the box left where the game has it - nothing moved to be put back");
}

void TestDecision() {
	std::printf("Moved at the pass's entry:\n");
	Check(MoveBoxAtPassEntry(true, true, game::kMenuIdMessage, false), "a new message box, the tablet wanted: moved");
	Check(!MoveBoxAtPassEntry(true, true, game::kMenuIdMessage, true), "moved already: left to the read");
	Check(!MoveBoxAtPassEntry(false, true, game::kMenuIdMessage, false), "the tablet not wanted: not moved");
	Check(!MoveBoxAtPassEntry(true, false, game::kMenuIdMessage, false), "the figure beside the page: where the game has it");
	Check(!MoveBoxAtPassEntry(true, true, game::kMenuIdMagicPopup, false), "the item info: beside the page");
	Check(MoveBoxAtPassEntry(true, true, game::kMenuIdQuantity, false) &&
	          MoveBoxAtPassEntry(true, true, game::kMenuIdGeneric, false) &&
	          MoveBoxAtPassEntry(true, true, game::kMenuIdBook, false),
	      "a quantity box, a Generic box, a book: moved");
}

}  // namespace

int main() {
	TestFlows();
	TestDecision();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
