// Checks the load-edge probe's plan (test/LoadEdgeProbePlan.h): when its
// window of frames after a load opens and closes, which load and slot each
// frame belongs to, how many loads it keeps, and the films' mark names.

#include <cstdio>
#include <cstring>

#include "test/LoadEdgeProbePlan.h"

using namespace obvr;
using namespace obvr::test;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// Steps `frames` frames with the same loading state; the last step's answer.
LoadEdgeStep Run(LoadEdgeProbe& p, UInt32 keep, bool loading, UInt32 frames) {
	LoadEdgeStep s;
	for (UInt32 i = 0; i < frames; ++i) {
		s = StepLoadEdge(p, keep, loading);
	}
	return s;
}

void TestWindow() {
	std::printf("The window after a load\n");
	LoadEdgeProbe p;
	Check(!StepLoadEdge(p, 3, false).open, "the world before any load: no window");
	Check(!Run(p, 3, true, 5).open, "while it loads: no window");
	const LoadEdgeStep first = StepLoadEdge(p, 3, false);
	Check(first.open && first.started && first.load == 0 && first.slot == 0 && first.index == 0,
	      "the first frame after the load: the window opens, load 0, slot 0, frame 0");
	const LoadEdgeStep second = StepLoadEdge(p, 3, false);
	Check(second.open && !second.started && second.index == 1, "the next frame: in it, not started again, frame 1");
	const LoadEdgeStep last = Run(p, 3, false, kLoadEdgeFrames - 2);
	Check(last.open && last.index == kLoadEdgeFrames - 1, "its last frame is frame kLoadEdgeFrames - 1");
	Check(!StepLoadEdge(p, 3, false).open, "one more: the window closed");
	Check(!Run(p, 3, false, 100).open, "and stays closed while no load comes");
}

void TestLoads() {
	std::printf("Loads one after another\n");
	LoadEdgeProbe p;
	Run(p, 3, true, 2);
	StepLoadEdge(p, 3, false);
	Run(p, 3, false, 10);
	Check(!StepLoadEdge(p, 3, true).open, "a load inside a window closes it at once");
	const LoadEdgeStep next = StepLoadEdge(p, 3, false);
	Check(next.started && next.load == 1 && next.slot == 1 && next.index == 0, "after it: load 1, slot 1, from frame 0");
	Run(p, 3, true, 1);
	Check(StepLoadEdge(p, 3, false).slot == 2, "load 2: slot 2");
	Run(p, 3, true, 1);
	const LoadEdgeStep wrapped = StepLoadEdge(p, 3, false);
	Check(wrapped.load == 3 && wrapped.slot == 0, "load 3 with three kept: slot 0 again, the oldest overwritten");
	Run(p, 3, true, 1);
	const LoadEdgeStep one = StepLoadEdge(p, 1, false);
	Check(one.load == 4 && one.slot == 0, "one kept: every load in slot 0");
}

void TestOff() {
	std::printf("Off, and the keep's limits\n");
	LoadEdgeProbe p;
	Run(p, 3, true, 1);
	StepLoadEdge(p, 3, false);
	const LoadEdgeStep off = StepLoadEdge(p, 0, false);
	Check(!off.open && !off.started, "keep 0 (off): nothing, even inside a window");
	Check(p.loads == 0 && !p.wasLoading && p.left == 0, "and the probe forgotten");
	Run(p, 0, true, 3);
	Check(!StepLoadEdge(p, 0, false).open, "off through a whole load: no window after it");
	Check(LoadEdgeKeep(0) == 0 && LoadEdgeKeep(4) == 4 && LoadEdgeKeep(500) == kLoadEdgeMaxKeep,
	      "the INI's value: 0 off, as asked, held to kLoadEdgeMaxKeep");
}

void TestNames() {
	std::printf("The films' mark names\n");
	char name[16] = "";
	LoadEdgeMark(2, LoadEdgeChannel::kLeftEye, name, sizeof(name));
	Check(std::strcmp(name, "2-L") == 0, "slot 2, the left eye: 2-L");
	LoadEdgeMark(0, LoadEdgeChannel::kRightEye, name, sizeof(name));
	Check(std::strcmp(name, "0-R") == 0, "slot 0, the right eye: 0-R");
	LoadEdgeMark(7, LoadEdgeChannel::kHudLayer, name, sizeof(name));
	Check(std::strcmp(name, "7-H") == 0, "slot 7, the HUD layer: 7-H");
	char tiny[2] = "";
	LoadEdgeMark(12, LoadEdgeChannel::kLeftEye, tiny, sizeof(tiny));
	Check(tiny[1] == '\0', "a buffer too small: cut, still ended");
}

}  // namespace

int main() {
	TestWindow();
	TestLoads();
	TestOff();
	TestNames();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
