// Checks reading a book held in the hand with A (vr/HeldBookRead.h): which A
// opens it and how, every refusal, the grab kept under the menu frame by
// frame, the close, Take (the grab let go first, then taken, then no new grab
// until the hold opens), the timeouts, the left hand and the left-handed roles.

#include <cstdio>

#include "vr/HeldBookRead.h"

using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

constexpr UInt32 kBook = 0x80C8980C;
constexpr float kFrame = 1.0f / 90.0f;

// A book in the weapon hand, its hold closed, the world up, the hook in.
HeldReadInput Holding(bool left = false) {
	HeldReadInput in;
	in.allowed = true;
	in.heldRef = kBook;
	in.holdLeft = left;
	in.holdClosed = true;
	in.isBook = true;
	in.takeGuard = true;
	in.dt = kFrame;
	return in;
}

HeldReadInput Pressed(HeldReadInput in) {
	in.aDown[in.holdLeft ? 0 : 1] = true;
	return in;
}

HeldReadInput UnderBook(HeldReadInput in) {
	in.menuUp = true;
	in.bookMenuUp = true;
	return in;
}

// Up to the menu: the A frame, then the menu up the next.
void OpenToReading(HeldReadState& s, bool left = false) {
	StepHeldRead(s, Pressed(Holding(left)));
	StepHeldRead(s, UnderBook(Holding(left)));
}

void TestOpen() {
	std::printf("The holding hand's A opens the book menu:\n");
	HeldReadState s;
	HeldReadVerdict v = StepHeldRead(s, Holding());
	Check(!v.pressed && v.open == HeldReadOpen::None && s.phase == HeldReadPhase::Idle, "held, no A: nothing");
	v = StepHeldRead(s, Pressed(Holding()));
	Check(v.pressed && v.refused == HeldReadRefusal::None, "the A down: a press, not refused");
	Check(v.open == HeldReadOpen::Activate, "a book, a note or a letter: opened by its own activation");
	Check(v.withholdA, "that A is the feature's: no activate from it");
	Check(v.reading && v.readRight, "the page goes to the hand that holds it, the weapon hand");
	Check(s.phase == HeldReadPhase::Opening && s.ref == kBook, "opening, the held book remembered");
	v = StepHeldRead(s, Pressed(Holding()));
	Check(v.open == HeldReadOpen::None && !v.pressed, "the A still held the next frame: not opened again");
	Check(v.withholdA, "and still withheld while it stays down");
	v = StepHeldRead(s, Holding());
	Check(!v.withholdA, "let go: the A is free again");

	HeldReadState scroll;
	HeldReadInput in = Pressed(Holding());
	in.enchanted = true;
	v = StepHeldRead(scroll, in);
	Check(v.open == HeldReadOpen::BookMenu, "a magic scroll: the book menu straight - its activation would take it");

	HeldReadState taking;
	in = Pressed(Holding());
	in.enchanted = true;
	in.gameWouldTake = true;
	v = StepHeldRead(taking, in);
	Check(v.open == HeldReadOpen::BookMenu, "a magic scroll with the player's take byte set: the book menu still");
	Check(HeldReadOpenFor(false) == HeldReadOpen::Activate && HeldReadOpenFor(true) == HeldReadOpen::BookMenu,
	      "HeldReadOpenFor: activation for a book, the menu for a magic scroll");
}

void TestRefusals() {
	std::printf("Refusals - the A does what it did before:\n");
	struct Case {
		const char* what;
		HeldReadRefusal want;
		void (*set)(HeldReadInput&);
	};
	const Case cases[] = {
		{"Full VR off or not in the world: NotAllowed", HeldReadRefusal::NotAllowed,
		 [](HeldReadInput& in) { in.allowed = false; }},
		{"a menu up: MenuUp", HeldReadRefusal::MenuUp, [](HeldReadInput& in) { in.menuUp = true; }},
		{"not a book (a potion, a sword): NotABook", HeldReadRefusal::NotABook,
		 [](HeldReadInput& in) { in.isBook = false; }},
		{"the Take hook could not go in: NoTakeGuard", HeldReadRefusal::NoTakeGuard,
		 [](HeldReadInput& in) { in.takeGuard = false; }},
		{"in combat: InCombat", HeldReadRefusal::InCombat, [](HeldReadInput& in) { in.inCombat = true; }},
		{"a book whose activation would take it (+0x10C): GameWouldTake", HeldReadRefusal::GameWouldTake,
		 [](HeldReadInput& in) { in.gameWouldTake = true; }},
	};
	for (const Case& c : cases) {
		HeldReadState s;
		HeldReadInput in = Pressed(Holding());
		c.set(in);
		const HeldReadVerdict v = StepHeldRead(s, in);
		Check(v.pressed && v.refused == c.want && v.open == HeldReadOpen::None && s.phase == HeldReadPhase::Idle, c.what);
		Check(HeldReadRefusalOf(in) == c.want, "  HeldReadRefusalOf says the same");
		const bool consumed = c.want == HeldReadRefusal::InCombat;
		Check(v.withholdA == consumed, consumed ? "  in combat the A is consumed: the game's own message instead"
		                                        : "  the A is not consumed: the activate goes on as before");
		Check(v.combatMessage == consumed, consumed ? "  the combat message shown" : "  no message");
		Check(HeldReadRefusalWords(c.want)[0] != '\0', "  the refusal has words for the log");
	}
	HeldReadState s;
	HeldReadInput in = Pressed(Holding());
	in.allowed = false;
	in.isBook = false;
	Check(StepHeldRead(s, in).refused == HeldReadRefusal::NotAllowed, "several at once: NotAllowed first");
	Check(HeldReadRefusalWords(HeldReadRefusal::None)[0] == '\0', "None has no words");

	HeldReadState none;
	in = Holding();
	in.heldRef = 0;
	in.aDown[1] = true;
	HeldReadVerdict v = StepHeldRead(none, in);
	Check(!v.pressed && !v.withholdA && none.phase == HeldReadPhase::Idle, "no hand holds anything: the A is not ours");

	HeldReadState opened;
	in = Pressed(Holding());
	in.holdClosed = false;  // the hand just opened, the engine lets go a frame or two later
	v = StepHeldRead(opened, in);
	Check(!v.pressed && !v.withholdA && opened.phase == HeldReadPhase::Idle,
	      "the hold already open (the engine still holds it a frame): the A is not ours");

	HeldReadState other;
	in = Holding(false);
	in.aDown[0] = true;  // the off hand's A, the book in the weapon hand
	v = StepHeldRead(other, in);
	Check(!v.pressed && !v.withholdA && other.phase == HeldReadPhase::Idle,
	      "the other hand's A: nothing (one grab - one hand holds the book)");
}

void TestGrabKeptFrameByFrame() {
	std::printf("The grab under the menu, frame by frame:\n");
	HeldReadState s;
	HeldReadVerdict v = StepHeldRead(s, Pressed(Holding()));
	Check(v.frames == 0, "frame 0: the A");
	Check(v.keepGrab && !v.dropGrab, "frame 0: the grab kept (no menu yet - the grip keeps it anyway)");
	v = StepHeldRead(s, Holding());
	Check(v.keepGrab && v.reading && !v.menuSeen && v.frames == 1, "frame 1: no menu yet, still opening, kept");
	v = StepHeldRead(s, UnderBook(Holding()));
	Check(v.menuSeen && v.frames == 2 && s.phase == HeldReadPhase::Reading, "frame 2: the book menu seen");
	Check(v.keepGrab && !v.keepLeft && !v.dropGrab, "frame 2: the grab kept for the weapon hand");
	bool keptAll = true;
	bool readingAll = true;
	for (int frame = 3; frame < 200; ++frame) {
		v = StepHeldRead(s, UnderBook(Holding()));
		keptAll = keptAll && v.keepGrab && !v.dropGrab;
		readingAll = readingAll && v.reading && v.readRight;
	}
	Check(keptAll, "frames 3-199: kept on every frame - no frame the key goes up under the menu");
	Check(readingAll, "frames 3-199: the page in the weapon hand on every frame");
	HeldReadInput closing = Holding();
	closing.menuUp = false;
	v = StepHeldRead(s, closing);
	Check(v.closed && !v.keepGrab && !v.dropGrab && !v.reading && s.phase == HeldReadPhase::Idle,
	      "frame 200: the menus closed - idle, the grip holds it as before (not dropped)");
	v = StepHeldRead(s, Holding());
	Check(!v.closed && !v.keepGrab && !v.dropGrab, "frame 201: nothing more said");

	HeldReadState bookGone;
	OpenToReading(bookGone);
	HeldReadInput other = Holding();
	other.menuUp = true;  // the book menu gone, another menu still up (a script's message box)
	v = StepHeldRead(bookGone, other);
	Check(v.keepGrab && bookGone.phase == HeldReadPhase::Reading, "the book menu gone, another menu up: still kept");
}

void TestLostHold() {
	std::printf("The hold opened, or the engine let go, while reading:\n");
	HeldReadState s;
	OpenToReading(s);
	HeldReadInput in = UnderBook(Holding());
	in.holdClosed = false;
	HeldReadVerdict v = StepHeldRead(s, in);
	Check(v.lostHold && !v.keepGrab, "the hold opened: not kept, said once");
	v = StepHeldRead(s, in);
	Check(!v.lostHold && !v.keepGrab && v.reading, "the next frame: not said again, the page still shown");
	HeldReadState gone;
	OpenToReading(gone);
	in = UnderBook(Holding());
	in.heldRef = 0;
	v = StepHeldRead(gone, in);
	Check(v.lostHold && !v.keepGrab, "the engine let go of it: not kept");
}

void TestOpeningGivesUp() {
	std::printf("No book menu after the A:\n");
	HeldReadState s;
	StepHeldRead(s, Pressed(Holding()));
	HeldReadVerdict v;
	int frames = 0;
	for (; frames < 200 && !v.gaveUp; ++frames) {
		v = StepHeldRead(s, Holding());
	}
	Check(v.gaveUp && s.phase == HeldReadPhase::Idle, "given up (its own script answered without the menu)");
	Check(frames >= 89 && frames <= 91, "after the open wait (1 s at 90 Hz)");
	Check(!v.keepGrab && !v.reading, "and nothing kept or shown");
}

void TestTake() {
	std::printf("Take, frame by frame:\n");
	HeldReadState s;
	OpenToReading(s);
	HeldReadInput in = UnderBook(Holding());
	in.takeClicked = true;
	HeldReadVerdict v = StepHeldRead(s, in);
	Check(v.takeOwed && v.dropGrab && !v.keepGrab && !v.reading && s.phase == HeldReadPhase::TakeOwed,
	      "the Take frame: the grab let go, the page gone (the menu closes as Exit)");
	Check(v.take == 0, "not taken yet: the engine still holds it");
	in = Holding();  // the menu closed, the engine still holds it one more frame
	v = StepHeldRead(s, in);
	Check(v.dropGrab && v.take == 0, "the next frame: still held by the engine, waiting");
	in.heldRef = 0;
	v = StepHeldRead(s, in);
	Check(v.take == kBook && v.dropGrab && s.phase == HeldReadPhase::AwaitOpen, "the engine let go: taken now");
	in = Holding();
	in.heldRef = 0;
	v = StepHeldRead(s, in);
	Check(v.dropGrab && v.take == 0, "the hold still closed: no new grab, nothing taken twice");
	in.holdClosed = false;
	v = StepHeldRead(s, in);
	Check(!v.dropGrab && s.phase == HeldReadPhase::Idle, "the hold opened: idle, the hand grabs again as ever");

	HeldReadState stuck;
	OpenToReading(stuck);
	in = UnderBook(Holding());
	in.takeClicked = true;
	StepHeldRead(stuck, in);
	int frames = 0;
	for (; frames < 200 && !v.takeGaveUp; ++frames) {
		v = StepHeldRead(stuck, Holding());
	}
	Check(v.takeGaveUp && v.take == 0 && stuck.phase == HeldReadPhase::AwaitOpen,
	      "the engine kept holding it: given up after the release wait, nothing taken");
	Check(frames >= 89 && frames <= 91, "after 1 s at 90 Hz");

	HeldReadState stray;
	in = UnderBook(Holding());
	in.takeClicked = true;
	v = StepHeldRead(stray, in);
	Check(!v.takeOwed && stray.phase == HeldReadPhase::Idle, "a Take latch while not reading: nothing");
}

void TestLeftHand() {
	std::printf("The off hand, and left-handed roles:\n");
	HeldReadState s;
	HeldReadVerdict v = StepHeldRead(s, Pressed(Holding(true)));
	Check(v.open == HeldReadOpen::Activate && v.reading && !v.readRight, "the off hand's A on its book: the page there");
	Check(v.keepGrab && v.keepLeft, "kept for the off hand");
	HeldReadState w;
	HeldReadInput in = Holding(true);
	in.aDown[1] = true;
	v = StepHeldRead(w, in);
	Check(!v.pressed && w.phase == HeldReadPhase::Idle, "the weapon hand's A while the off hand holds it: nothing");
	// Left-handed the roles have swapped (vr::AssignHandRoles): the weapon role
	// is the left controller. The logic sees roles only - the same verdicts,
	// the caller maps them to the controllers.
	HeldReadState lefty;
	v = StepHeldRead(lefty, Pressed(Holding(false)));
	Check(v.readRight && !v.keepLeft, "left-handed, the weapon role holds it: the weapon role's page, its grab");
}

// The trace the log says at the opening and the closing, frame by frame.
void TestTrace() {
	std::printf("The frames said at the opening and the closing:\n");
	HeldReadTrace t;
	HeldReadTraceFrame f;
	HeldReadTraceSay say = StepHeldReadTrace(t, f);
	Check(!t.active && !say.shown && !say.done, "no A: nothing traced");
	f.start = true;
	f.grabbed = true;
	say = StepHeldReadTrace(t, f);  // frame 0: the A
	Check(t.active && t.frame == 0 && t.menuAt == -1 && !say.shown, "frame 0: the A, nothing up yet");
	f.start = false;
	f.menuUp = true;
	say = StepHeldReadTrace(t, f);  // frame 1: the menus up, the page not yet placed
	Check(t.menuAt == 1 && t.pageAt == -1 && t.offTablet == 1 && !say.shown,
	      "frame 1: the menus up, the page not on the tablet - counted");
	f.onTablet = true;
	f.holderRight = true;
	say = StepHeldReadTrace(t, f);  // frame 2: the page in the right hand
	Check(say.shown && t.pageAt == 2 && t.pageRight && t.offTablet == 1 && t.handSwitches == 0,
	      "frame 2: the page first shown, in the weapon hand - said once");
	say = StepHeldReadTrace(t, f);
	Check(!say.shown && !say.done, "frame 3: nothing said");
	f.holderRight = false;
	StepHeldReadTrace(t, f);  // frame 4: a switch of hands under the page
	Check(t.handSwitches == 1, "frame 4: the page switched hands - counted");
	f.holderRight = true;
	f.grabbed = false;
	StepHeldReadTrace(t, f);  // frame 5: back, the book out of the grab
	Check(t.handSwitches == 2 && t.outOfGrab == 1, "frame 5: switched back, the book out of the grab - counted");
	f.grabbed = true;
	f.menuUp = false;
	say = StepHeldReadTrace(t, f);  // frame 6: the menus gone, the page still placed this frame
	Check(t.menuGoneAt == 6 && t.pageGoneAt == -1 && !say.done, "frame 6: the menus gone, the page not yet");
	f.onTablet = false;
	say = StepHeldReadTrace(t, f);  // frame 7: the page gone
	Check(say.done && t.pageGoneAt == 7 && !t.active, "frame 7: the page gone - the closing said, the trace ends");
	Check(t.offTablet == 1, "one frame of the menus up off the tablet, in all");

	HeldReadTrace take;
	f = HeldReadTraceFrame{};
	f.start = true;
	f.grabbed = true;
	StepHeldReadTrace(take, f);
	f.start = false;
	f.menuUp = true;
	f.onTablet = true;
	StepHeldReadTrace(take, f);
	f.menuUp = false;
	f.onTablet = false;
	f.grabbed = false;
	f.taken = true;
	say = StepHeldReadTrace(take, f);
	Check(say.done && take.outOfGrab == 0 && take.menuGoneAt == 2 && take.pageGoneAt == 2,
	      "Take: both gone in one frame; out of the grab on purpose is not counted");

	HeldReadTrace never;
	f = HeldReadTraceFrame{};
	f.start = true;
	f.opening = true;
	StepHeldReadTrace(never, f);
	f.start = false;
	for (int i = 0; i < 50; ++i) {
		say = StepHeldReadTrace(never, f);
	}
	Check(never.active && !say.done, "no menu yet, still opening: traced on");
	f.opening = false;
	say = StepHeldReadTrace(never, f);
	Check(!never.active && !say.done, "the opening given up: the trace ends without a word (the give-up is said)");
}

}  // namespace

int main() {
	TestOpen();
	TestRefusals();
	TestGrabKeptFrameByFrame();
	TestLostHold();
	TestOpeningGivesUp();
	TestTake();
	TestLeftHand();
	TestTrace();
	if (g_failures != 0) {
		std::printf("%d check(s) FAILED\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
