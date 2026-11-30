// Checks the tablet's per-frame trace (vr/TabletTrace.h; docs/flicker-inventory.md
// TAB-15): which frames the rule forbids - the menus out of the tablet while
// it owns them, the tablet gone from an eye with nothing standing in, an eye
// with the tablet and the overlay over it - and which frames are said: the
// ones kept before a change with the change, the frames after it, a wrong
// frame always, nothing between, and nothing once the session's lines are
// spent.

#include <cstdio>

#include "vr/TabletTrace.h"

using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// The tablet open in the hand, drawn into both eyes, the overlay hidden.
TabletTraceFrame Open(UInt32 frame) {
	TabletTraceFrame f;
	f.frame = frame;
	f.menuMode = true;
	f.menus = true;
	f.pages = true;
	f.placed = true;
	f.page = 0x3EA;
	f.share = 1.0f;
	f.whole = true;
	f.eyes = 3;
	f.overlay = TraceOverlay::Hidden;
	return f;
}

void TestJudge() {
	std::printf("The frames the rule forbids:\n");
	TabletTraceFrame f = Open(1);
	Check(JudgeTabletFrame(f) == TraceWrong::None, "open, in both eyes, the overlay hidden: ok");
	f.eyes = 0;
	f.overlay = TraceOverlay::Tablet;
	Check(JudgeTabletFrame(f) == TraceWrong::None, "missed by both eyes, the overlay standing in: ok");
	f.overlay = TraceOverlay::Primed;
	Check(JudgeTabletFrame(f) == TraceWrong::Gone, "missed by both eyes, the overlay primed (hidden): gone");
	f.overlay = TraceOverlay::Hidden;
	Check(JudgeTabletFrame(f) == TraceWrong::Gone, "missed by both eyes, the overlay hidden: gone");
	f.eyes = 1;
	Check(JudgeTabletFrame(f) == TraceWrong::OneEye, "the left eye only, nothing standing in: one eye");
	f.overlay = TraceOverlay::Tablet;
	Check(JudgeTabletFrame(f) == TraceWrong::Doubled, "the left eye with it and the overlay over it: doubled");
	f = Open(2);
	f.overlay = TraceOverlay::Room;
	Check(JudgeTabletFrame(f) == TraceWrong::MenusOut, "placed and the room's panel shown: the menus out");
	f.overlay = TraceOverlay::Wrist;
	Check(JudgeTabletFrame(f) == TraceWrong::MenusOut, "placed and shown on a wrist: the menus out");
	f = Open(3);
	f.placed = false;
	f.pages = false;
	f.share = 0.0f;
	f.eyes = 0;
	f.overlay = TraceOverlay::Room;
	Check(JudgeTabletFrame(f) == TraceWrong::MenusOut,
	      "the tablet's menus up, no page read, the room's panel shown: the menus out (TAB-1, TAB-7)");
	f.menus = false;
	f.closing = true;
	Check(JudgeTabletFrame(f) == TraceWrong::MenusOut, "its menus closing, the room's panel shown: the menus out");
	f.closing = false;
	f.holds = true;
	Check(JudgeTabletFrame(f) == TraceWrong::MenusOut, "the gesture holding them, the room's panel shown: the menus out");
	f.holds = false;
	Check(JudgeTabletFrame(f) == TraceWrong::None, "another menu (the Esc menu over the pages) on the room's panel: ok");
	f = Open(4);
	f.share = 0.4f;
	f.whole = false;
	f.eyes = 0;
	Check(JudgeTabletFrame(f) == TraceWrong::Gone, "unrolling, missed by both eyes: gone (no stand-in for a part)");
	f = Open(5);
	f.share = 0.0f;
	f.eyes = 0;
	Check(JudgeTabletFrame(f) == TraceWrong::None, "its first frame placed, no quad set for these eyes yet: ok");
	f = Open(6);
	f.inScene = false;
	f.eyes = 0;
	f.share = 0.0f;
	f.overlay = TraceOverlay::Tablet;
	Check(JudgeTabletFrame(f) == TraceWrong::None, "as an overlay (InScene=0), shown on the controller: ok");
	f.overlay = TraceOverlay::Hidden;
	Check(JudgeTabletFrame(f) == TraceWrong::Gone, "as an overlay, placed and hidden: gone");
	f.overlay = TraceOverlay::None;
	Check(JudgeTabletFrame(f) == TraceWrong::None, "no submit this frame: not judged");
}

void TestWindows() {
	std::printf("What is said:\n");
	TabletTraceState s;
	UInt32 said = 0;
	for (UInt32 i = 1; i <= 20; ++i) {
		said += StepTabletTrace(s, Open(i)).count;
	}
	Check(said == 0, "twenty steady frames: nothing said");
	TabletTraceFrame closing = Open(21);
	closing.placed = false;
	closing.pages = false;
	closing.closing = true;
	TraceSay say = StepTabletTrace(s, closing);
	Check(say.count == kTabletTraceRing && say.why == TraceChange::Placed,
	      "the close: the frames kept before it and itself, six in all, said for the hand let go of");
	Check(TraceFrameBack(s, 0).frame == 21 && TraceFrameBack(s, say.count - 1).frame == 16,
	      "oldest first from frame 16, the close's own last");
	UInt32 after = 0;
	for (UInt32 i = 22; i <= 40; ++i) {
		TabletTraceFrame f = closing;
		f.frame = i;
		after += StepTabletTrace(s, f).count;
	}
	Check(after == kTabletTraceAfter, "the six frames after it said one by one, then nothing");
	TabletTraceFrame wrong = closing;
	wrong.frame = 41;
	wrong.overlay = TraceOverlay::Room;
	say = StepTabletTrace(s, wrong);
	Check(say.why == TraceChange::Wrong && say.count == kTabletTraceRing, "a wrong frame: said with the frames before it");
	TabletTraceFrame again = wrong;
	again.frame = 42;
	say = StepTabletTrace(s, again);
	Check(say.count == 1 && say.why == TraceChange::Wrong, "a wrong frame again: said itself, the window going on");
	Check(s.wrong == 2 && s.frames == 42, "the counts: 42 frames, 2 wrong");

	// Two changes close together: the frames between said once.
	TabletTraceState t;
	for (UInt32 i = 1; i <= 10; ++i) {
		StepTabletTrace(t, Open(i));
	}
	TabletTraceFrame turned = Open(11);
	turned.page = 0x3EB;
	say = StepTabletTrace(t, turned);
	Check(say.count == kTabletTraceRing, "a page turned: the six frames up to it");
	TabletTraceFrame next = turned;
	next.frame = 12;
	next.page = 0x3EC;
	say = StepTabletTrace(t, next);
	Check(say.count == 1 && say.why == TraceChange::Page, "turned again the next frame: itself only, nothing said twice");

	// An unroll: each frame its share moves is said.
	TabletTraceState u;
	for (UInt32 i = 1; i <= 10; ++i) {
		StepTabletTrace(u, Open(i));
	}
	UInt32 rolling = 0;
	for (UInt32 i = 11; i <= 20; ++i) {
		TabletTraceFrame f = Open(i);
		f.share = 1.0f - 0.1f * static_cast<float>(i - 10);
		f.whole = false;
		rolling += StepTabletTrace(u, f).count > 0 ? 1u : 0u;
	}
	Check(rolling == 10, "rolling up: every frame its share moves said");

	// The session's lines spent: nothing more.
	TabletTraceState spent;
	spent.linesLeft = 3;
	for (UInt32 i = 1; i <= 10; ++i) {
		StepTabletTrace(spent, Open(i));
	}
	TabletTraceFrame changed = Open(11);
	changed.eyes = 1;
	changed.overlay = TraceOverlay::Tablet;
	say = StepTabletTrace(spent, changed);
	Check(say.count == 3 && spent.linesLeft == 0, "three lines left: three said");
	changed.frame = 12;
	say = StepTabletTrace(spent, changed);
	Check(say.count == 0 && spent.wrong == 2, "none left: nothing said, the wrong frames still counted");
}

}  // namespace

int main() {
	TestJudge();
	TestWindows();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
