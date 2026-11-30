// Dynamic resolution's decisions (render/DynamicResolutionLogic.h): the scale
// from the GPU's time against its budget, its steps, holds and bounds, and
// the layout a scale means - the eye's extents and the camera port whose
// truncation by the engine lands exactly on them.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "render/DynamicResolutionLogic.h"
#include "render/ObngStereoLogic.h"

using namespace obvr::render::dynres;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

void Section(const char* what) {
	std::printf("%s\n", what);
}

bool Near(float a, float b, float tolerance = 1e-4f) {
	return std::fabs(a - b) <= tolerance;
}

Settings On() {
	Settings s;
	s.enabled = true;
	return s;
}

struct Rect {
	int left;
	int top;
	int right;
	int bottom;
};

void TestBounds() {
	Section("The settings are bounded");
	Check(ClampMinScale(0.1f) == kMinScaleFloor && ClampMinScale(-1.0f) == kMinScaleFloor, "a minimum below the floor reads as the floor");
	Check(ClampMinScale(0.5f) == 0.5f && ClampMinScale(2.0f) == 1.0f, "the minimum within its range, capped at one");
	Check(ClampTargetShare(0.0f) == 0.1f && ClampTargetShare(0.85f) == 0.85f && ClampTargetShare(1.5f) == 1.0f, "the budget share within a tenth and one");
	Check(Near(Quantize(0.76f, 0.5f), 0.75f) && Near(Quantize(0.79f, 0.5f), 0.78125f), "the scale snaps to 1/32 steps");
	Check(Quantize(0.3f, 0.5f) == 0.5f && Quantize(1.3f, 0.5f) == 1.0f, "and stays inside the minimum and one");
}

void TestUpdate() {
	Section("Off: the scale is one and nothing moves");
	State state;
	state.scale = 0.7f;
	Settings off;
	Check(Update(state, off, 20.0f, 11.1f) == Move::kReset && state.scale == 1.0f, "turning off puts the scale back to one, once");
	Check(Update(state, off, 20.0f, 11.1f) == Move::kNone && state.scale == 1.0f, "then nothing");

	Section("Unknown times leave the scale alone");
	State s2;
	Check(Decide(s2, On(), 0.0f, 11.1f) == Move::kNone && s2.scale == 1.0f, "no GPU time");
	Check(Decide(s2, On(), 9.0f, 0.0f) == Move::kNone && s2.scale == 1.0f, "no period");

	Section("Over the budget: down, by what the square root asks, at most an eighth a frame");
	State s3;
	const Settings on = On();  // budget 0.85 * 11.1 = 9.435 ms
	Check(Decide(s3, on, 10.5f, 11.1f) == Move::kDown && Near(s3.scale, 0.96875f),
	      "10.5 of 9.4 ms, on time: sqrt(9.435/10.5) = 0.948 asked, one step of a 32nd this frame (DR-2)");
	State s4;
	Check(Decide(s4, on, 40.0f, 11.1f) == Move::kDown && Near(s4.scale, 0.875f), "40 ms would ask for 0.49 at once: an eighth only");
	Check(Decide(s4, on, 40.0f, 11.1f) == Move::kDown && Near(s4.scale, 0.75f), "the next frame another eighth");
	Settings floor = On();
	floor.minScale = 0.75f;
	Check(Decide(s4, floor, 40.0f, 11.1f) == Move::kNone && Near(s4.scale, 0.75f), "at the minimum: no move");

	Section("Under three quarters of the budget for fifteen frames: up one step");
	State s5;
	s5.scale = 0.75f;
	Move last = Move::kNone;
	for (unsigned i = 0; i < kUpHoldFrames - 1; ++i) {
		last = Decide(s5, on, 5.0f, 11.1f);
	}
	Check(last == Move::kNone && Near(s5.scale, 0.75f), "fourteen quiet frames: still waiting");
	Check(Decide(s5, on, 5.0f, 11.1f) == Move::kUp && Near(s5.scale, 0.78125f), "the fifteenth: one step up");
	for (unsigned i = 0; i < kUpHoldFrames - 1; ++i) {
		Decide(s5, on, 5.0f, 11.1f);
	}
	Check(Decide(s5, on, 8.0f, 11.1f) == Move::kNone && s5.underBudgetFrames == 0 && Near(s5.scale, 0.78125f),
	      "a frame between three quarters and the budget resets the hold");
	State s6;
	for (unsigned i = 0; i < kUpHoldFrames; ++i) {
		last = Decide(s6, on, 5.0f, 11.1f);
	}
	Check(last == Move::kNone && s6.scale == 1.0f, "at one there is nowhere up: no move");

	Section("The readings: implausible ones left out, the median of five decides");
	State s7;
	Check(!Feed(s7, 0.13f, 13.3f) && !Feed(s7, 46.0f, 13.3f) && !Feed(s7, 5.0f, 0.0f) && s7.sampleCount == 0,
	      "an empty frame, a hitch and an unknown period are not readings");
	Check(Feed(s7, 7.0f, 13.3f) && Feed(s7, 7.2f, 13.3f) && Feed(s7, 20.0f, 13.3f) && Feed(s7, 7.1f, 13.3f) && MedianGpuMs(s7) == 0.0f,
	      "four readings: no median yet");
	Check(Feed(s7, 6.9f, 13.3f) && Near(MedianGpuMs(s7), 7.1f), "five: the median, the 20 ms outlier outvoted");
	Check(Feed(s7, 6.8f, 13.3f) && Near(MedianGpuMs(s7), 7.1f), "the sixth replaces the oldest (7.0): 6.8 6.9 7.1 7.2 20, the median stays 7.1");
	State s8;
	for (int i = 0; i < 4; ++i) {
		Check(Update(s8, on, 30.0f, 11.1f) == Move::kNone && s8.scale == 1.0f, i == 0 ? "Update: the first four heavy frames move nothing yet" : "...");
	}
	Check(Update(s8, on, 30.0f, 11.1f) == Move::kDown && Near(s8.scale, 0.875f), "the fifth: the median is over the budget, down");
	Check(Update(s8, on, 0.1f, 11.1f) == Move::kDown && Near(s8.scale, 0.75f), "an empty frame is left out, the median still says down");
}

void TestLayout() {
	Section("The layout at the full scale is the engine's left half");
	const Layout full = LayoutFor(5136, 2568, 1.0f);
	Check(full.full && full.width == 2568 && full.height == 2568 && full.portRight == 0.5f && full.portBottom == 0.0f, "the whole half, the port untouched");

	Section("A scaled layout: extents rounded, the port edges half a pixel past them");
	const Layout l = LayoutFor(5136, 2568, 0.75f);
	Check(!l.full && l.width == 1926 && l.height == 1926, "three quarters of 2568 is 1926");
	Check(EngineExtent(l.portRight - 0.0f, 5136) == 1926, "the engine's truncation of (right - left) * W lands on the width");
	Check(EngineExtent(1.0f - l.portBottom, 2568) == 1926, "and of (top - bottom) * H on the height");
	Check(EngineExtent(1.0f - 1.0f, 2568) == 0, "the top edge at one: Y = 0");
	bool everyScale = true;
	for (int step = 8; step <= 32; ++step) {
		const float scale = static_cast<float>(step) / 32.0f;
		for (std::uint32_t width : {5136u, 8072u, 4096u, 2570u}) {
			for (std::uint32_t height : {2568u, 3376u, 1444u, 2049u}) {
				const Layout x = LayoutFor(width, height, scale);
				everyScale = everyScale && EngineExtent(x.portRight, width) == x.width && EngineExtent(1.0f - x.portBottom, height) == x.height;
			}
		}
	}
	Check(everyScale, "for every step of the scale and four frame sizes the truncation lands on the extents");
	Check(ScaledExtent(100, 0.004f) == 1 && ScaledExtent(0, 0.5f) == 0 && ScaledExtent(100, 1.2f) == 100, "an extent is at least a pixel and at most the whole");
	const Layout tiny = LayoutFor(4, 4, 0.25f);
	Check(tiny.width == 1 && tiny.height == 1 && !tiny.full, "a tiny frame still has a pixel");

	Section("A crop moved into the drawn part: the same view from fewer pixels");
	const Rect left{0, 0, 2568, 2568};
	const Rect right{2568, 0, 5136, 2568};
	const Rect cutLeft = ScaledCrop(left, 0, 2568, 2568, l);
	const Rect cutRight = ScaledCrop(right, 2568, 2568, 2568, l);
	Check(cutLeft.left == 0 && cutLeft.top == 0 && cutLeft.right == 1926 && cutLeft.bottom == 1926, "the whole half: the drawn part");
	Check(cutRight.left == 2568 && cutRight.right == 2568 + 1926 && cutRight.bottom == 1926, "the right half: from its own corner");
	const Rect eyeCut = ScaledCrop(Rect{178, 8, 2390, 2560}, 0, 2568, 2568, l);
	Check(eyeCut.left == 134 && eyeCut.top == 6 && eyeCut.right == 1793 && eyeCut.bottom == 1920,
	      "an eye's crop of part of the half: each edge three quarters of the way from the corner");
	const Rect whole = ScaledCrop(Rect{178, 8, 2390, 2560}, 0, 2568, 2568, full);
	Check(whole.left == 178 && whole.top == 8 && whole.right == 2390 && whole.bottom == 2560, "the full layout leaves the crop as it is");
	Check(FrameLayoutFor(false, 5136, 2568, 0.75f).full && !FrameLayoutFor(true, 5136, 2568, 0.75f).full &&
	          FrameLayoutFor(true, 5136, 2568, 1.0f).full,
	      "the frame's layout: the scale on a single-pass frame only");
}

// DR-1 (docs/flicker-inventory.md), frame by frame: what the engine draws into
// the back buffer, what each eye's copy reads of it and where OBVR draws its
// own things into the eye, on the single pass, the dual pass and a plain
// render, with the scale moving and the path switching under it. The old
// rule is the code before 2026-11-30, run beside the new one: the port took
// the scale on every side-by-side world render, the crop only on single-pass
// frames and cut from the crop's own corner with the extents of half the
// half, and the eye rectangle was the whole half.
enum class Path { Single, Dual, Plain };

struct Frame {
	Path path;
	float scale;
};

struct Region {
	int left;
	int top;
	int right;
	int bottom;
};

// The engine's viewport from a port (Do_SetCameraData's truncation), in the left half.
Region ViewportOf(float portRight, float portBottom, std::uint32_t w, std::uint32_t h) {
	return Region{0, 0, static_cast<int>(EngineExtent(portRight, w)), static_cast<int>(EngineExtent(1.0f - portBottom, h))};
}

Rect OldCroppedTo(const Rect& crop, const Layout& layout) {
	Rect cut = crop;
	cut.right = crop.left + static_cast<int>(layout.width);
	cut.bottom = crop.top + static_cast<int>(layout.height);
	return cut;
}

struct EyeResult {
	Region drawn;  // what the world was drawn into for this eye this frame
	Rect crop;     // what the eye's copy reads
	Region rect;   // where OBVR draws its own things into the eye (single pass), or the drawn region
	bool hasRect;
};

void FrameUnderRule(bool oldRule, const Frame& f, std::uint32_t w, std::uint32_t h, const Rect (&source)[2], EyeResult (&out)[2],
                    bool& portMatchesEyes) {
	const std::uint32_t half = w / 2;
	const bool single = f.path == Path::Single;
	const Layout port = oldRule ? (f.scale < 1.0f ? LayoutFor(w, h, f.scale) : LayoutFor(w, h, 1.0f)) : FrameLayoutFor(single, w, h, f.scale);
	const Region engine = ViewportOf(port.full ? 0.5f : port.portRight, port.full ? 0.0f : port.portBottom, w, h);
	const Layout eyes = oldRule ? LayoutFor(w, h, f.scale) : FrameLayoutFor(true, w, h, f.scale);
	portMatchesEyes = !single || (engine.right == static_cast<int>(eyes.width) && engine.bottom == static_cast<int>(eyes.height));
	for (int eye = 0; eye < 2; ++eye) {
		const int origin = single && eye == 1 ? static_cast<int>(half) : 0;
		EyeResult& r = out[eye];
		r.drawn = single && eye == 1 ? Region{origin, 0, origin + static_cast<int>(eyes.width), static_cast<int>(eyes.height)} : engine;
		Rect shifted = source[eye];
		shifted.left += origin;
		shifted.right += origin;
		if (oldRule) {
			r.crop = single && f.scale < 1.0f ? OldCroppedTo(shifted, LayoutFor(half, h, f.scale)) : shifted;
		} else {
			r.crop = ScaledCrop(shifted, origin, half, h, port);
		}
		obvr::render::EyeRect rect;
		r.hasRect = oldRule ? obvr::render::EyeRectFor(eye, single, w, h, rect)
		                    : obvr::render::EyeRectFor(eye, single, w, h, port.width, port.height, rect);
		r.rect = Region{static_cast<int>(rect.x), static_cast<int>(rect.y), static_cast<int>(rect.x + rect.width),
		                static_cast<int>(rect.y + rect.height)};
	}
}

// The crop shows the view the eye shows at the full scale: each edge in the
// same share of the drawn region as the eye's crop has of the whole half,
// within one drawn pixel.
bool SameView(const Rect& crop, const Region& drawn, const Rect& source, std::uint32_t half, std::uint32_t h) {
	const int dw = drawn.right - drawn.left;
	const int dh = drawn.bottom - drawn.top;
	auto edge = [&](int got, int origin, int whole, int want, int extent) {
		const long long lhs = static_cast<long long>(got - origin) * whole;
		const long long rhs = static_cast<long long>(want) * extent;
		return (lhs > rhs ? lhs - rhs : rhs - lhs) <= whole;
	};
	return edge(crop.left, drawn.left, static_cast<int>(half), source.left, dw) &&
	       edge(crop.right, drawn.left, static_cast<int>(half), source.right, dw) &&
	       edge(crop.top, drawn.top, static_cast<int>(h), source.top, dh) && edge(crop.bottom, drawn.top, static_cast<int>(h), source.bottom, dh);
}

bool Inside(const Rect& crop, const Region& drawn) {
	return crop.left >= drawn.left && crop.right <= drawn.right && crop.top >= drawn.top && crop.bottom <= drawn.bottom;
}

int RunFrames(bool oldRule, bool print) {
	// The Beyond side by side (5136x2568); each eye's crop of its half cut at
	// the opposite side (EyeMirror::Create), illustrative edges.
	const std::uint32_t w = 5136;
	const std::uint32_t h = 2568;
	const Rect source[2] = {Rect{0, 8, 2390, 2560}, Rect{178, 8, 2568, 2560}};
	const Frame frames[] = {
		{Path::Single, 1.0f},     {Path::Single, 1.0f},     {Path::Single, 0.875f},   {Path::Single, 0.75f},
		{Path::Dual, 0.75f},      {Path::Plain, 0.75f},     {Path::Single, 0.75f},    {Path::Dual, 0.71875f},
		{Path::Single, 0.6875f},  {Path::Dual, 0.6875f},    {Path::Single, 0.65625f}, {Path::Plain, 0.625f},
		{Path::Single, 0.5f},     {Path::Dual, 0.5f},       {Path::Single, 0.53125f}, {Path::Single, 1.0f},
	};
	int failed = 0;
	int checks = 0;
	char frameList[256] = "";
	for (std::size_t i = 0; i < sizeof(frames) / sizeof(frames[0]); ++i) {
		EyeResult eyes[2];
		bool portMatchesEyes = true;
		FrameUnderRule(oldRule, frames[i], w, h, source, eyes, portMatchesEyes);
		bool frameOk = portMatchesEyes;
		++checks;
		for (int eye = 0; eye < 2; ++eye) {
			const EyeResult& r = eyes[eye];
			const bool inside = Inside(r.crop, r.drawn);
			const bool same = SameView(r.crop, r.drawn, source[eye], w / 2, h);
			const bool rect = !r.hasRect || (r.rect.left == r.drawn.left && r.rect.right == r.drawn.right &&
			                                 r.rect.top == r.drawn.top && r.rect.bottom == r.drawn.bottom);
			checks += 3;
			failed += (inside ? 0 : 1) + (same ? 0 : 1) + (rect ? 0 : 1);
			frameOk = frameOk && inside && same && rect;
		}
		failed += portMatchesEyes ? 0 : 1;
		if (!frameOk) {
			const std::size_t used = std::strlen(frameList);
			std::snprintf(frameList + used, sizeof(frameList) - used, "%s%zu", used > 0 ? " " : "", i);
		}
	}
	if (print) {
		std::printf("  %s rule: %d of %d checks failed; frames wrong: %s\n", oldRule ? "old" : "new", failed, checks,
		            frameList[0] != '\0' ? frameList : "none");
	}
	return failed;
}

// DR-2 (docs/flicker-inventory.md), frame by frame: the scale's steps down.
// The old rule (before 2026-11-30) took up to an eighth in one frame whatever
// the GPU's time; the new one a 32nd a frame while the frames make the
// headset's period, up to an eighth once they do not. The old rule is the
// same Decide with the down step pinned at an eighth.
float OldDecide(State& state, const Settings& settings, float gpuMs, float periodMs) {
	const float budget = periodMs * ClampTargetShare(settings.targetShare);
	if (gpuMs > budget) {
		const float wanted = state.scale * std::sqrt(budget / gpuMs);
		const float floor = state.scale - kMaxDownPerFrame;
		state.scale = Quantize(wanted > floor ? wanted : floor, settings.minScale);
		return state.scale;
	}
	Decide(state, settings, gpuMs, periodMs);
	return state.scale;
}

void TestStepsDown() {
	Section("DR-2 frame by frame: a 32nd a frame while the frames are on time, up to an eighth once they are late");
	const Settings on = On();  // budget 9.435 ms of an 11.1 ms period
	// 20 frames: on time but over the budget (11.0 ms), then late (30 ms), then on time again.
	float gpu[20];
	for (int i = 0; i < 20; ++i) {
		gpu[i] = i < 8 ? 11.0f : (i < 12 ? 30.0f : 10.0f);
	}
	for (int pass = 0; pass < 2; ++pass) {
		const bool old = pass == 0;
		State s;
		int failed = 0;
		int checks = 0;
		char frames[160] = "";
		for (int i = 0; i < 20; ++i) {
			const float before = s.scale;
			const float after = old ? OldDecide(s, on, gpu[i], 11.1f) : (Decide(s, on, gpu[i], 11.1f), s.scale);
			const float step = before - after;
			const bool onTime = gpu[i] <= 11.1f;
			const bool ok = onTime ? step <= kScaleStep + 1e-6f : step <= kMaxDownPerFrame + 1e-6f;
			++checks;
			if (!ok) {
				++failed;
				const std::size_t used = std::strlen(frames);
				std::snprintf(frames + used, sizeof(frames) - used, "%s%d (%.4f)", used > 0 ? " " : "", i,
				              static_cast<double>(step));
			}
		}
		std::printf("  %s rule: %d of %d frames stepped further than allowed: %s; ended at %.4f\n", old ? "old" : "new",
		            failed, checks, frames[0] != '\0' ? frames : "none", static_cast<double>(s.scale));
		if (old) {
			Check(failed > 0, "the old rule steps more than a 32nd in a frame the GPU is on time");
		} else {
			Check(failed == 0, "the new rule: a 32nd at most while on time");
		}
	}
	State late;
	Decide(late, on, 30.0f, 11.1f);
	Check(Near(late.scale, 0.875f), "late (30 ms of 11.1): an eighth at once, as before");
	State edge;
	Decide(edge, on, 11.1f, 11.1f);
	Check(Near(edge.scale, 0.96875f), "a GPU exactly at the period still counts as on time: one step");
}

// DR-1's input, frame by frame: the scale learns only from frames drawn at it.
// Frames 0-4 single-pass over the budget, 5-24 dual (OBNG refusing the eyes;
// drawn whole since DR-1, so heavier and late), 25-29 single again. Each
// frame's reading is the frame before's GPU time, as the compositor's is.
void TestReadingsOfFramesAtTheScale() {
	Section("DR-1 frame by frame: a dual frame's GPU time does not move the scale");
	const Settings on = On();
	auto singleFrame = [](int f) { return f < 5 || f >= 25; };
	for (int pass = 0; pass < 2; ++pass) {
		const bool old = pass == 0;  // before 2026-11-30: every frame's reading fed
		State s;
		float atSwitch = 0.0f;
		for (int f = 1; f < 30; ++f) {
			const bool lastAtScale = singleFrame(f - 1);
			const float gpu = lastAtScale ? 10.5f : 14.0f;
			if (old) {
				Update(s, on, gpu, 11.1f);
			} else {
				UpdateFromFrame(s, on, gpu, 11.1f, lastAtScale);
			}
			if (f == 5) {
				atSwitch = s.scale;  // the last single frame's reading taken
			}
			if (f == 25) {
				std::printf("  %s rule: the scale %.4f as the dual frames began, %.4f as they ended\n", old ? "old" : "new",
				            static_cast<double>(atSwitch), static_cast<double>(s.scale));
				if (old) {
					Check(s.scale < atSwitch, "the old rule: twenty dual frames carried the scale down while no frame used it");
				} else {
					Check(s.scale == atSwitch, "the new rule: the scale held through the dual frames");
				}
			}
		}
	}
	State fresh;
	Check(UpdateFromFrame(fresh, Settings{}, 20.0f, 11.1f, false) == Move::kNone && fresh.scale == 1.0f,
	      "off: one, whatever the frame");
}

void TestFrameByFrame() {
	Section("DR-1 frame by frame: port, eyes, crops and the eye rectangle read one decision on every path");
	const int oldFailed = RunFrames(true, true);
	Check(oldFailed > 0, "the old rule fails (the world shrunk on dual and plain frames, the crop's view wrong on scaled single frames)");
	Check(RunFrames(false, true) == 0, "the new rule: every frame, every eye, inside what was drawn, the same view, the rectangle on it");
}

}  // namespace

int main() {
	TestBounds();
	TestUpdate();
	TestLayout();
	TestStepsDown();
	TestReadingsOfFramesAtTheScale();
	TestFrameByFrame();
	std::printf("%s (%d failure%s)\n", g_failures == 0 ? "PASS" : "FAIL", g_failures, g_failures == 1 ? "" : "s");
	return g_failures;
}
