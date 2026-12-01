// Frame by frame: what the overlays (the HUD, the hand HUD, the crosshair, the enemy bars) are given
// while the view fades (vr/ScreenFade.h HudFadeScale; docs/flicker-inventory.md HUD-3). The engine's
// faders step the compositor's fade (StepScreenFade), and the overlays follow the value it was last
// sent, so that in no frame an overlay is up at an opacity the fade does not explain, hidden while
// the view is not black, or cut by more than the fade moved. The same checks run on the rule the
// build had before (hidden at half dark): `hud_fade_test --old-rule` prints which frames it fails.
//
// Also the overlay opacity step (vr/OverlayAlpha.h) and the hold of a frame that cannot submit.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "vr/OverlayAlpha.h"
#include "vr/ScreenFade.h"

using namespace obvr::vr;

namespace {

int g_failures = 0;
int g_checks = 0;
bool g_oldRule = false;

void Check(bool condition, const char* what) {
	++g_checks;
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) < eps; }

// The rule before: hidden whole at half dark.
float OldAlpha(float fade) { return fade >= 0.5f ? 0.0f : 1.0f; }
float Alpha(float fade) { return g_oldRule ? OldAlpha(fade) : HudFadeScale(fade); }

struct Frame {
	bool world = true;
	float opacity = 0.0f;
	float dt = 1.0f / 90.0f;
};

struct Row {
	bool world = false;
	float fade = 0.0f;   // what the compositor holds
	float alpha = 0.0f;  // what the overlays are given
	bool up = false;     // the overlays are up
};

std::vector<Row> Run(const std::vector<Frame>& frames) {
	std::vector<Row> rows;
	ScreenFadeState state;
	for (const Frame& f : frames) {
		ScreenFadeInput in;
		in.enabled = true;
		in.worldFrame = f.world;
		in.opacity = f.opacity;
		StepScreenFade(state, in);
		Row r;
		r.world = f.world;
		r.fade = state.owned ? state.sent : 0.0f;
		r.alpha = Alpha(r.fade);
		r.up = f.world && r.alpha > 0.0f;  // the layers hide on a frame with no world, as before
		rows.push_back(r);
	}
	return rows;
}

void Ramp(std::vector<Frame>& out, float from, float to, int frames, float dt) {
	for (int i = 1; i <= frames; ++i) {
		Frame f;
		f.opacity = from + (to - from) * static_cast<float>(i) / static_cast<float>(frames);
		f.dt = dt;
		out.push_back(f);
	}
}

void Hold(std::vector<Frame>& out, float opacity, int frames, float dt) {
	for (int i = 0; i < frames; ++i) {
		Frame f;
		f.opacity = opacity;
		f.dt = dt;
		out.push_back(f);
	}
}

// The three frame-by-frame checks over one run; the frames that fail are said.
void Judge(const char* name, const std::vector<Row>& rows) {
	std::vector<size_t> jumps;
	std::vector<size_t> follows;
	std::vector<size_t> shows;
	for (size_t i = 0; i < rows.size(); ++i) {
		const Row& r = rows[i];
		if (!r.world) {
			continue;
		}
		// Within a hair of the step where it goes (0.98) either answer is right.
		const bool borderline = std::fabs(r.fade - (1.0f - kScreenFadeStep)) < 0.001f;
		const float want = r.fade > 1.0f - kScreenFadeStep ? 0.0f : 1.0f - r.fade;
		if (!borderline && !Near(r.alpha, want, 1e-3f)) {
			follows.push_back(i);
		}
		if (!borderline && r.up != (r.fade < 1.0f - kScreenFadeStep)) {
			shows.push_back(i);
		}
		if (i > 0 && rows[i - 1].world) {
			const float dAlpha = std::fabs(r.alpha - rows[i - 1].alpha);
			const float dFade = std::fabs(r.fade - rows[i - 1].fade);
			if (dAlpha > dFade + kScreenFadeStep) {
				jumps.push_back(i);
			}
		}
	}
	auto say = [&](const char* what, const std::vector<size_t>& bad) {
		char line[200];
		std::snprintf(line, sizeof(line), "%s: %s", name, what);
		Check(bad.empty(), line);
		if (!bad.empty()) {
			std::printf("        %zu frame(s), first:", bad.size());
			for (size_t k = 0; k < bad.size() && k < 6; ++k) {
				std::printf(" %zu(fade %.2f alpha %.2f)", bad[k], static_cast<double>(rows[bad[k]].fade),
				            static_cast<double>(rows[bad[k]].alpha));
			}
			std::printf("\n");
		}
	};
	say("no frame cuts the overlays more than the fade moved", jumps);
	say("every frame the overlays hold what the fade leaves", follows);
	say("up whenever the view is not black, gone only when it is", shows);
}

void TestScenarios() {
	std::printf("The overlays under the view's fade, frame by frame\n");
	std::vector<Frame> load;  // a load from black: held, then lifted over a second
	Hold(load, 1.0f, 10, 1.0f / 90.0f);
	Ramp(load, 1.0f, 0.0f, 90, 1.0f / 90.0f);
	Hold(load, 0.0f, 5, 1.0f / 90.0f);
	Judge("a load's fade-in at 90 frames a second", Run(load));

	std::vector<Frame> script;  // a script's fade out, a hold, and in again
	Hold(script, 0.0f, 5, 1.0f / 90.0f);
	Ramp(script, 0.0f, 1.0f, 60, 1.0f / 90.0f);
	Hold(script, 1.0f, 20, 1.0f / 90.0f);
	Ramp(script, 1.0f, 0.0f, 60, 1.0f / 90.0f);
	Judge("a script's fade out and in", Run(script));

	std::vector<Frame> slow;  // 30 frames a second: the opacity moves 0.033 a frame
	Hold(slow, 1.0f, 3, 1.0f / 30.0f);
	Ramp(slow, 1.0f, 0.0f, 30, 1.0f / 30.0f);
	Judge("a fade at 30 frames a second", Run(slow));

	std::vector<Frame> jitter;  // uneven frames: the opacity follows the time, not the frame count
	{
		unsigned seed = 12345;
		float t = 0.0f;
		while (t < 1.0f) {
			seed = seed * 1664525u + 1013904223u;
			const float dt = 1.0f / 120.0f + static_cast<float>(seed >> 16 & 0xFF) / 255.0f * (1.0f / 20.0f);
			t += dt;
			Frame f;
			f.opacity = t < 1.0f ? 1.0f - t : 0.0f;
			f.dt = dt;
			jitter.push_back(f);
		}
	}
	Judge("a fade over uneven frames (8 to 58 ms)", Run(jitter));

	std::vector<Frame> turn;  // faded out to 0.8, turned half way back, out again - 0.5 crossed four times
	Ramp(turn, 0.0f, 0.8f, 40, 1.0f / 90.0f);
	Ramp(turn, 0.8f, 0.3f, 25, 1.0f / 90.0f);
	Ramp(turn, 0.3f, 1.0f, 40, 1.0f / 90.0f);
	Ramp(turn, 1.0f, 0.0f, 60, 1.0f / 90.0f);
	Judge("a fade turned round in the middle", Run(turn));

	std::vector<Frame> gap;  // one frame in the middle where the faders read clear
	Ramp(gap, 0.0f, 1.0f, 40, 1.0f / 90.0f);
	Hold(gap, 0.0f, 1, 1.0f / 90.0f);
	Ramp(gap, 1.0f, 0.0f, 40, 1.0f / 90.0f);
	Judge("a one-frame gap in the faders' reading", Run(gap));

	std::vector<Frame> menu;  // a menu up for five frames in the middle of a fade (HUD-2: the compositor's own cut)
	Ramp(menu, 0.0f, 0.7f, 30, 1.0f / 90.0f);
	for (int i = 0; i < 5; ++i) {
		Frame f;
		f.world = false;
		f.opacity = 0.7f;
		menu.push_back(f);
	}
	Hold(menu, 0.7f, 10, 1.0f / 90.0f);
	Ramp(menu, 0.7f, 0.0f, 30, 1.0f / 90.0f);
	std::vector<Row> menuRows = Run(menu);
	Judge("a menu up for five frames mid-fade (its own frames not judged)", menuRows);
	bool hiddenWithMenu = true;
	for (const Row& r : menuRows) {
		hiddenWithMenu = hiddenWithMenu && (r.world || !r.up);
	}
	Check(hiddenWithMenu, "the overlays are not up on the menu's frames");
}

void TestScale() {
	std::printf("The scale and the opacity under it\n");
	Check(Near(HudFadeScale(0.0f), 1.0f), "no fade: full");
	Check(Near(HudFadeScale(0.25f), 0.75f), "a quarter dark: three quarters");
	Check(Near(HudFadeScale(0.5f), 0.5f), "half dark: half (it was hidden)");
	Check(HudFadeScale(0.99f) == 0.0f, "less than a step left: gone");
	Check(HudFadeScale(1.0f) == 0.0f && HudHiddenByFade(1.0f), "black: gone");
	Check(HudFadeScale(-3.0f) == 1.0f && HudFadeScale(7.0f) == 0.0f, "kept within 0..1");
	Check(!HudHiddenByFade(0.5f), "half dark: not hidden");
	Check(Near(HudFadedAlpha(0.6f, 0.5f), 0.3f), "an overlay's own 0.6 under half the light");
	Check(HudFadedAlpha(2.0f, 1.0f) == 1.0f && HudFadedAlpha(-1.0f, 1.0f) == 0.0f, "kept within 0..1");
}

void TestAlphaStep() {
	std::printf("The opacity is sent when it changes, before the overlay shows\n");
	OverlayAlphaState s;
	Check(!StepOverlayAlpha(s, 1.0f), "a new overlay holds 1: nothing to send at full");
	Check(StepOverlayAlpha(s, 0.5f) && s.sent == 0.5f, "a new value is sent");
	Check(!StepOverlayAlpha(s, 0.5f), "the same again: not sent");
	Check(StepOverlayAlpha(s, 7.0f) && s.sent == 1.0f, "kept to 1");
	Check(StepOverlayAlpha(s, -1.0f) && s.sent == 0.0f, "and to 0");
	// A hidden overlay comes back at the opacity of that frame: nothing from before the hide is shown.
	OverlayAlphaState hidden;
	StepOverlayAlpha(hidden, 0.2f);
	Check(StepOverlayAlpha(hidden, 0.9f) && hidden.sent == 0.9f, "the frame it comes back: its opacity of that frame is given");
}

void TestHold() {
	std::printf("A frame that cannot submit holds the quads a few frames, then hides them\n");
	OverlayHoldState h;
	bool hidden = false;
	for (unsigned i = 0; i < kOverlayHoldFrames; ++i) {
		hidden = hidden || StepOverlayHold(h, false);
	}
	Check(!hidden, "a failure for the hold's length: held");
	Check(StepOverlayHold(h, false), "one frame more: hidden");
	Check(StepOverlayHold(h, false), "and on");
	Check(!StepOverlayHold(h, true), "a frame that submits: not hidden");
	Check(!StepOverlayHold(h, false), "and the count starts over");
	Check(h.failed == 1, "one failure counted");
}

}  // namespace

int main(int argc, char** argv) {
	for (int i = 1; i < argc; ++i) {
		g_oldRule = g_oldRule || std::strcmp(argv[i], "--old-rule") == 0;
	}
	if (g_oldRule) {
		std::printf("(the rule before: the overlays hidden whole from half dark)\n");
	}
	TestScenarios();
	TestScale();
	TestAlphaStep();
	TestHold();
	std::printf("%d of %d checks failed\n", g_failures, g_checks);
	if (g_oldRule) {
		return 0;  // a record of what the old rule fails, not a test
	}
	return g_failures == 0 ? 0 : 1;
}
