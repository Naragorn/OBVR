// The empty-world watch's rule (render/EmptyWorldLogic.h): when a world that
// drew stops drawing with no menu up, it is said once a stretch.

#include <cstdio>

#include "render/EmptyWorldLogic.h"

namespace {

using namespace obvr;
using namespace obvr::render;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

// Frames of `draws`; true when any of them said it.
bool Frames(EmptyWorldWatch& w, UInt32 draws, UInt32 frames, bool menu = false) {
	bool said = false;
	for (UInt32 i = 0; i < frames; ++i) {
		said = StepEmptyWorld(w, draws, menu) || said;
	}
	return said;
}

}  // namespace

int main() {
	std::printf("the empty world\n");
	EmptyWorldWatch w;
	Check(!Frames(w, 1000, 200), "a world drawing 1000 draws: nothing said");
	Check(w.usual > 990.0f && w.usual < 1010.0f, "... the usual follows it");
	Check(!Frames(w, 100, kEmptyFrames - 1), "a tenth of it for less than a second: not yet");
	Check(StepEmptyWorld(w, 100, false), "the 90th frame: said");
	Check(!Frames(w, 100, 300), "... once a stretch");
	Check(w.usual > 990.0f, "the empty frames do not drag the usual down");
	Check(!Frames(w, 1000, 5), "the world back");
	Check(Frames(w, 50, kEmptyFrames), "empty again: said again");
	Check(!Frames(w, 1000, 5) && Frames(w, 50, kEmptyFrames), "a third time");
	Check(!Frames(w, 1000, 5) && !Frames(w, 50, kEmptyFrames * 2), "at most three times a session");

	EmptyWorldWatch m;
	Frames(m, 1000, 100);
	Check(!Frames(m, 10, 500, true), "a menu up (the game's snapshot behind it): never said");
	Check(m.usual > 990.0f, "... nor counted in the usual");
	Check(Frames(m, 10, kEmptyFrames), "the menu closed and still empty: said");

	EmptyWorldWatch small;
	Check(!Frames(small, 40, 500), "a usual under 150 draws: no world to judge");
	Check(!Frames(small, 1, 500), "... not even at nothing");
	EmptyWorldWatch fresh;
	Check(!Frames(fresh, 0, 500), "nothing drawn from the start: nothing said");

	std::printf(g_failures == 0 ? "all passed\n" : "%d FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
