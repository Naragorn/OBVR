// Checks the engine's screen faders turned into a fade of the whole view
// (vr/ScreenFade.h): what goes to the compositor, when, and when it is left
// alone - the teleport's own fade, a menu up, the setting off.

#include <cstdio>

#include "vr/ScreenFade.h"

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

bool Near(float a, float b, float eps = 1e-4f) { return a - b < eps && b - a < eps; }

ScreenFadeInput In(float opacity) {
	ScreenFadeInput in;
	in.enabled = true;
	in.worldFrame = true;
	in.opacity = opacity;
	return in;
}

void TestOpacity() {
	std::printf("The opacity of the faders\n");
	Check(Near(FaderOpacity(nullptr, 0), 0.0f), "no faders: clear");
	const float none[3] = {0.0f, 0.0f, 0.0f};
	Check(Near(FaderOpacity(none, 3), 0.0f), "all clear: clear");
	const float some[3] = {0.2f, 0.9f, 0.4f};
	Check(Near(FaderOpacity(some, 3), 0.9f), "the most opaque one counts");
	const float wild[3] = {-1.0f, 3.0f, 0.5f};
	Check(Near(FaderOpacity(wild, 3), 1.0f), "kept within 0..1");

	std::printf("The view's fade leaves the letterbox out\n");
	// Fader 0 draws LetterBox.dds (Oblivion.exe, the table at 0x00B12DC0: its texture names at +0x04 are
	// LetterBox.dds, Black.dds, Black.dds) - a scripted scene's bars, opaque for the whole scene. Taken as a fade
	// it blacked the view out while the guards walk in at a new game (Nadi, 2026-11-15: "wenn ich mich an die
	// wand stellen soll ... verdunkelt sich der bildschirm"; the log: "the faders at 1.00 0.00 0.00").
	const float bars[3] = {1.0f, 0.0f, 0.0f};
	Check(Near(ViewFadeOpacity(bars, 3), 0.0f), "the letterbox alone: the view stays clear");
	Check(Near(FaderOpacity(bars, 3), 1.0f), "and still counts for keeping the faders off the HUD panel");
	const float barsAndFade[3] = {1.0f, 0.0f, 0.6f};
	Check(Near(ViewFadeOpacity(barsAndFade, 3), 0.6f), "the bars and a black fader: the black one's opacity");
	const float black[3] = {0.0f, 0.9f, 0.0f};
	Check(Near(ViewFadeOpacity(black, 3), 0.9f), "the other black fader counts too");
	Check(Near(ViewFadeOpacity(wild, 3), 1.0f), "kept within 0..1");
	Check(Near(ViewFadeOpacity(nullptr, 0), 0.0f), "no faders: clear");
	const float one[1] = {1.0f};
	Check(Near(ViewFadeOpacity(one, 1), 0.0f), "only the letterbox read: clear");
	ScreenFadeState s;
	ScreenFadeInput in;
	in.enabled = true;
	in.worldFrame = true;
	in.opacity = ViewFadeOpacity(bars, 3);
	const ScreenFadeStep step = StepScreenFade(s, in);
	Check(!step.send && !obvr::vr::HudHiddenByFade(s.owned ? s.sent : 0.0f),
	      "a scene's bars: nothing sent to the compositor, the HUD stays");
}

void TestFade() {
	std::printf("The view's fade\n");
	ScreenFadeState s;
	ScreenFadeStep step = StepScreenFade(s, In(0.0f));
	Check(!step.send && !step.cullFaders, "no fader: the compositor left alone, nothing culled");

	step = StepScreenFade(s, In(1.0f));
	Check(step.send && Near(step.alpha, 1.0f) && step.cullFaders,
	      "a fader opaque after a load: the view goes black, the fader kept out of the HUD panel");
	step = StepScreenFade(s, In(0.995f));
	Check(!step.send && step.cullFaders, "a change under the step: not sent again");
	step = StepScreenFade(s, In(0.6f));
	Check(step.send && Near(step.alpha, 0.6f), "fading out: the new opacity sent");
	step = StepScreenFade(s, In(0.0f));
	Check(step.send && Near(step.alpha, 0.0f) && !step.cullFaders, "gone: the view back, once");
	step = StepScreenFade(s, In(0.0f));
	Check(!step.send, "and not again");
}

void TestMenuAndTeleport() {
	std::printf("A menu, the teleport, the setting\n");
	ScreenFadeState s;
	StepScreenFade(s, In(1.0f));
	ScreenFadeInput menu = In(1.0f);
	menu.worldFrame = false;
	ScreenFadeStep step = StepScreenFade(s, menu);
	Check(step.send && Near(step.alpha, 0.0f) && step.cullFaders,
	      "a menu up (the loading screen, a message): the view given back, the fader still out of the panel");
	step = StepScreenFade(s, menu);
	Check(!step.send, "and left alone while the menu stays");
	step = StepScreenFade(s, In(0.8f));
	Check(step.send && Near(step.alpha, 0.8f), "the world again: the fade back on");

	ScreenFadeInput teleport = In(0.5f);
	teleport.teleportFading = true;
	step = StepScreenFade(s, teleport);
	Check(!step.send && step.cullFaders, "the teleport's own fade: the compositor is its");
	step = StepScreenFade(s, In(0.5f));
	Check(step.send && Near(step.alpha, 0.5f), "after it: sent again, whatever the teleport left");

	ScreenFadeInput off = In(0.5f);
	off.enabled = false;
	step = StepScreenFade(s, off);
	Check(step.send && Near(step.alpha, 0.0f) && !step.cullFaders,
	      "switched off: the view given back and the fader drawn as vanilla");
	step = StepScreenFade(s, off);
	Check(!step.send && !step.cullFaders, "and nothing more");
}

// One frame of a load as the frame end sees it (the Windows log of 2026-12-03).
struct LoadFrame {
	bool worldShown;  // a world pair drawn or held this frame
	bool loading;     // the loading thread or the loading menu on top
	bool menuMode;    // the engine's menu mode
	UInt32 top;       // the menu on top of the stack, 0 none
	bool held;        // delivered as the held pair
	bool blacked;     // the held eyes blacked out behind the loading screen this frame
	float fader;      // the faders' opacity (not the letterbox)
};

constexpr float kFrame90 = 1.0f / 90.0f;
constexpr float kLiftPerSecond = 1.0f / kLoadBlackLiftSeconds;
constexpr UInt32 kRunMax = 64;

struct Run {
	float alpha[kRunMax] = {};  // the view's fade after each frame (what the compositor holds)
	bool sent[kRunMax] = {};
	UInt32 count = 0;
};

Run Play(const LoadFrame* frames, UInt32 count) {
	Run run;
	ScreenFadeState s;
	bool heldBlack = false;
	for (UInt32 i = 0; i < count && i < kRunMax; ++i) {
		const LoadFrame& f = frames[i];
		heldBlack = HeldPairBlackAfter(heldBlack, f.held, f.blacked);
		ScreenFadeInput in;
		in.enabled = true;
		in.worldFrame = ViewFadeWorldFrame(f.worldShown, f.loading, f.menuMode, f.top);
		in.opacity = f.fader;
		in.loadingBlack = f.held && heldBlack;
		in.frameSeconds = kFrame90;
		const ScreenFadeStep step = StepScreenFade(s, in);
		run.sent[i] = step.send;
		run.alpha[i] = s.owned ? s.sent : 0.0f;
		run.count = i + 1;
	}
	return run;
}

constexpr UInt32 kLoading = 0x3EF;
constexpr UInt32 kPause = 0x3F5;

void TestHeldPairBlack() {
	std::printf("The held pair black for a load\n");
	Check(HeldPairBlackAfter(false, true, true), "blacked out behind a loading screen: black");
	Check(HeldPairBlackAfter(true, true, false), "held again after the load (the bridged frame): still black");
	Check(!HeldPairBlackAfter(false, true, false), "a held world pair never blacked: not black");
	Check(!HeldPairBlackAfter(true, false, false), "a world pair drawn (or the flat copy): the black gone");
	Check(!HeldPairBlackAfter(true, false, true), "not held: never the load's black");
}

void TestWorldFrame() {
	std::printf("The world's frames for the view's fade\n");
	Check(ViewFadeWorldFrame(true, false, false, 0), "the world, no menu: the world's");
	Check(ViewFadeWorldFrame(true, false, true, 0),
	      "the world drawn, menu mode on with nothing on the stack (the frame after a load): the world's");
	Check(!ViewFadeWorldFrame(true, false, true, kPause), "a menu on top: given back");
	Check(!ViewFadeWorldFrame(true, true, false, 0), "a load running: not the world's");
	Check(!ViewFadeWorldFrame(true, false, true, kLoading), "the loading screen on top: not the world's");
	Check(!ViewFadeWorldFrame(false, false, false, 0), "no world shown (the flat picture): not the world's");
}

void TestLoadingBlack() {
	std::printf("The loading screen's black is the compositor's fade\n");
	ScreenFadeState s;
	ScreenFadeInput in;
	in.enabled = true;
	in.loadingBlack = true;
	in.frameSeconds = kFrame90;
	ScreenFadeStep step = StepScreenFade(s, in);
	Check(step.send && Near(step.alpha, 1.0f), "the eyes black for a load: the whole view black");
	step = StepScreenFade(s, in);
	Check(!step.send && Near(s.sent, 1.0f), "and held there without sending again");

	ScreenFadeState off;
	ScreenFadeInput noFades = in;
	noFades.enabled = false;
	step = StepScreenFade(off, noFades);
	Check(step.send && Near(step.alpha, 1.0f) && !step.cullFaders,
	      "FadesInView off: the load's black still the view's (that switch is the game's faders')");

	ScreenFadeInput after;
	after.enabled = true;
	after.frameSeconds = kFrame90;
	step = StepScreenFade(s, after);
	Check(!step.send && Near(s.sent, 1.0f), "the black let go, no world shown yet (a menu over it): still black");
	after.worldFrame = true;
	step = StepScreenFade(s, after);
	Check(step.send && Near(step.alpha, 1.0f - kLiftPerSecond * kFrame90, 1e-3f),
	      "the world back: the black lifts a frame's worth, not at once");
	after.opacity = 0.99f;
	step = StepScreenFade(s, after);
	Check(step.send && Near(step.alpha, 0.99f), "the game's fader darker than the lift: the fader's");

	ScreenFadeState longFrame;
	StepScreenFade(longFrame, in);
	ScreenFadeInput slow = after;
	slow.opacity = 0.0f;
	slow.frameSeconds = 2.0f;
	step = StepScreenFade(longFrame, slow);
	Check(step.send && Near(step.alpha, 1.0f - kLiftPerSecond * kLoadBlackFrameSecondsMax, 1e-3f),
	      "a two-second frame lifts only as much as a capped one");

	ScreenFadeState tp;
	StepScreenFade(tp, in);
	ScreenFadeInput teleport = in;
	teleport.teleportFading = true;
	step = StepScreenFade(tp, teleport);
	Check(!step.send, "the teleport's own fade: the compositor left to it");
}

void TestDoorLoad() {
	std::printf("A door's load, frame by frame (Windows log 2026-12-03, lines 5240-5470)\n");
	// The world, the loading screen (held, blacked), the game's fader up and back down behind it, one
	// bridged held frame, the world at the game's 0.45 and on down - then the world clear.
	LoadFrame frames[kRunMax] = {
		{true, false, false, 0, false, false, 0.0f},     // the last world frame
		{true, true, true, kLoading, true, true, 0.0f},  // the loading screen: the held eyes blacked
		{true, true, true, kLoading, true, true, 0.0f},
		{true, true, true, kLoading, true, true, 1.0f},  // the game's fader up behind it
		{true, true, true, kLoading, true, true, 1.0f},
		{true, true, true, kLoading, true, true, 0.7f},  // its fade from black under the loading screen
		{true, false, false, 0, true, false, 0.5f},      // load done: the black pair bridged once
		{true, false, false, 0, false, false, 0.45f},    // the world drawn again
		{true, false, false, 0, false, false, 0.35f},
		{true, false, false, 0, false, false, 0.25f},
		{true, false, false, 0, false, false, 0.12f},
	};
	const UInt32 n = 50;
	for (UInt32 i = 11; i < n; ++i) {
		frames[i] = {true, false, false, 0, false, false, 0.0f};
	}
	const Run run = Play(frames, n);
	Check(Near(run.alpha[0], 0.0f), "the world before: clear");
	bool blackThroughLoad = true;
	for (UInt32 i = 1; i <= 5; ++i) {
		blackThroughLoad = blackThroughLoad && Near(run.alpha[i], 1.0f);
	}
	Check(blackThroughLoad, "the whole view black from the loading screen's first frame to its last");
	Check(run.alpha[6] > 0.95f, "the bridged black pair: the view still black");
	bool noSnap = true;
	UInt32 clears = 0;
	for (UInt32 i = 7; i < run.count; ++i) {
		const float drop = run.alpha[i - 1] - run.alpha[i];
		noSnap = noSnap && drop <= kLiftPerSecond * kFrame90 + 1e-3f;
		clears += run.sent[i] && Near(run.alpha[i], 0.0f) ? 1u : 0u;
	}
	Check(noSnap, "back to the world without a snap: no frame lifts more than the lift's rate");
	Check(Near(run.alpha[n - 1], 0.0f) && clears == 1, "clear in the end, the clear sent once");
}

void TestMenuLoadFirstFrame() {
	std::printf("A load from the main menu, the frame after it (Windows log 2026-12-03, lines 1684-1803)\n");
	// The flat loading screen (no held pair before the first world), then the world drawn with the engine
	// still in menu mode and nothing on the stack, the game's fader at 1, then the menu mode gone.
	const LoadFrame frames[] = {
		{false, true, true, kLoading, false, false, 0.0f},  // the flat loading screen
		{false, true, true, kLoading, false, false, 1.0f},
		{true, false, true, 0, false, false, 1.0f},  // the world drawn, menu mode, nothing on top
		{true, false, false, 0, false, false, 1.0f},
		{true, false, false, 0, false, false, 0.8f},
	};
	const Run run = Play(frames, sizeof(frames) / sizeof(frames[0]));
	Check(Near(run.alpha[0], 0.0f) && Near(run.alpha[1], 0.0f),
	      "the flat loading screen: the view clear (its picture carries the art)");
	Check(run.sent[2] && Near(run.alpha[2], 1.0f),
	      "the first world frame, menu mode still on: black with the fader (not the world at full light)");
	Check(Near(run.alpha[4], 0.8f), "then the game's fade");
}

void TestPauseMenuUnchanged() {
	std::printf("A pause menu over a world pair: unchanged\n");
	const LoadFrame frames[] = {
		{true, false, false, 0, false, false, 0.6f},
		{true, false, true, kPause, true, false, 0.6f},
		{true, false, false, 0, false, false, 0.6f},
	};
	const Run run = Play(frames, 3);
	Check(Near(run.alpha[0], 0.6f) && Near(run.alpha[1], 0.0f) && Near(run.alpha[2], 0.6f),
	      "the fade given back under the menu and on again after it, as before");
}

}  // namespace

void TestHudHidden() {
	std::printf("the overlays follow the view's fade (frame by frame in HudFadeTest.cpp)\n");
	Check(!obvr::vr::HudHiddenByFade(0.0f), "no fade: the HUD shown");
	Check(!obvr::vr::HudHiddenByFade(0.3f), "a light fade: still shown");
	Check(!obvr::vr::HudHiddenByFade(0.5f), "half dark: still shown, at half");
	Check(obvr::vr::HudHiddenByFade(1.0f), "black: gone");
}

int main() {
	TestOpacity();
	TestHudHidden();
	TestFade();
	TestMenuAndTeleport();
	TestHeldPairBlack();
	TestWorldFrame();
	TestLoadingBlack();
	TestDoorLoad();
	TestMenuLoadFirstFrame();
	TestPauseMenuUnchanged();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
