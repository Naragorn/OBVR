// Checks the budget of the native windows' per-frame trace
// (game/NativeMenuTraceLogic.h, [Debug] NativeMenuTrace): off writes nothing;
// a change opens a stretch of kNativeTraceFrames frames; a change inside it
// carries it on without a new stretch; the session's stretches run out; the
// watch starts one only for a change while OBVR's windows are involved.

#include <cstdio>

#include "game/NativeMenuTraceLogic.h"

using namespace obvr::game;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// Frames with a line in a run of `frames` frames, a change at each frame in `changes`.
UInt32 LinesIn(NativeTraceBudget& b, bool enabled, UInt32 frames, const UInt32* changes, UInt32 changeCount) {
	UInt32 lines = 0;
	for (UInt32 f = 0; f < frames; ++f) {
		for (UInt32 c = 0; c < changeCount; ++c) {
			if (changes[c] == f) {
				StartNativeTrace(b, enabled);
			}
		}
		lines += NativeTraceOn(b) ? 1 : 0;
		EndNativeTraceFrame(b);
	}
	return lines;
}

void TestBudget() {
	std::printf("The trace's budget, frame by frame\n");
	{
		NativeTraceBudget b;
		const UInt32 changes[] = {3};
		Check(LinesIn(b, false, 100, changes, 1) == 0, "off: no line");
		Check(b.frame == 100, "the frames are counted all the same");
	}
	{
		NativeTraceBudget b;
		const UInt32 changes[] = {3};
		Check(LinesIn(b, true, 100, changes, 1) == kNativeTraceFrames, "one change: a stretch of its frames");
		Check(b.stretchesLeft == kNativeTraceStretches - 1, "one stretch used");
	}
	{
		NativeTraceBudget b;
		const UInt32 changes[] = {3, 13};
		Check(LinesIn(b, true, 100, changes, 2) == 10 + kNativeTraceFrames, "a change inside a stretch carries it on");
		Check(b.stretchesLeft == kNativeTraceStretches - 1, "still one stretch");
	}
	{
		NativeTraceBudget b;
		UInt32 changes[kNativeTraceStretches + 4];
		for (UInt32 i = 0; i < kNativeTraceStretches + 4; ++i) {
			changes[i] = i * (kNativeTraceFrames + 5);
		}
		const UInt32 lines = LinesIn(b, true, (kNativeTraceStretches + 4) * (kNativeTraceFrames + 5), changes,
		                             kNativeTraceStretches + 4);
		Check(lines == kNativeTraceStretches * kNativeTraceFrames, "the session's stretches run out");
		Check(!StartNativeTrace(b, true), "and a later change is not traced");
	}
}

void TestWatch() {
	std::printf("The watch on the generic slot and the top\n");
	NativeTraceWatch w;
	int a = 0, c = 0;
	Check(!NativeTraceWatchChanged(w, &a, 1, 0x3F3, false), "a change with none of OBVR's windows involved: nothing");
	Check(!NativeTraceWatchChanged(w, &a, 1, 0x3F3, true), "nothing changed: nothing");
	Check(NativeTraceWatchChanged(w, &a, 2, 0, true), "OBVR's window fading out, the top gone: a stretch");
	Check(NativeTraceWatchChanged(w, &c, 8, 0x3F3, true), "another window in the slot: a stretch");
}

}  // namespace

int main() {
	TestBudget();
	TestWatch();
	if (g_failures > 0) {
		std::printf("native_menu_trace_test: %d failure(s)\n", g_failures);
		return 1;
	}
	std::printf("native_menu_trace_test: all passed\n");
	return 0;
}
