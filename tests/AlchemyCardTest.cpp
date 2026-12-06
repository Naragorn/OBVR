// Checks the card over the mortar frame by frame (ui/AlchemyCardLogic.h) under
// Nadi's no-flicker rule: it appears from alpha 0 and never shows at 0 or
// without content, a change of content mid-fade swaps the picture without a
// drop of alpha, a bench leaving reach fades out with the old content and is
// hidden only at 0, a one-frame gap in the view changes nothing, a spam of
// changes paints only the newest once a frame, long and jittered frames stay
// within 0..1 and monotonic, a menu hides it and gives it back as it was.
// Then its place (upright, turned about the up axis only), the ground bar's
// steps, the words for the player and the painting (ui/AlchemyCardPainter.h).

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "ui/AlchemyCardLogic.h"
#include "ui/AlchemyCardPainter.h"

using namespace obvr;
using namespace obvr::ui;
using namespace obvr::ui::alchemy_card;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// One frame's step, with the frame's invariants checked: alpha within 0..1
// and a number, shown only above 0 and with a content painted.
struct Run {
	CardState state;
	bool broken = false;
	CardOutput Step(bool wanted, UInt32 revision, float seconds, bool suspended = false) {
		CardInput in;
		in.wanted = wanted;
		in.contentRevision = revision;
		in.seconds = seconds;
		in.suspended = suspended;
		const CardOutput out = StepCard(state, in);
		if (!(out.alpha >= 0.0f && out.alpha <= 1.0f) || (out.show && out.alpha <= 0.0f) ||
		    (out.show && out.paintRevision == 0)) {
			broken = true;
		}
		return out;
	}
};

constexpr float kFrame = 1.0f / 90.0f;

void TestAppear() {
	std::printf("appearing\n");
	Run r;
	CardOutput out = r.Step(false, 0, kFrame);
	Check(!out.show && r.state.phase == Phase::Hidden, "hidden before anything is wanted");
	out = r.Step(true, 0, kFrame);
	Check(!out.show, "wanted without content: still hidden (prepared, then shown)");
	out = r.Step(true, 1, kFrame);
	Check(out.show && out.started && out.paintRevision == 1, "the first frame shows content 1, painted first");
	Check(out.alpha > 0.0f && out.alpha < 0.1f, "it starts near 0, not at full (no snap)");
	float last = out.alpha;
	bool rising = true;
	UInt32 frames = 1;
	while (r.state.phase != Phase::Shown && frames < 100) {
		out = r.Step(true, 1, kFrame);
		rising = rising && out.alpha >= last;
		last = out.alpha;
		++frames;
	}
	Check(rising && out.alpha == 1.0f, "rising every frame to 1");
	Check(frames == 14, "in 0.15 s: 14 frames at 90 Hz");
	Check(!r.broken, "no frame broke the invariants");
}

void TestChangeMidFade() {
	std::printf("a change of content mid-fade\n");
	Run r;
	r.Step(true, 1, kFrame);
	r.Step(true, 1, kFrame);
	const float before = r.state.alpha;
	CardOutput out = r.Step(true, 2, kFrame);
	Check(out.paintRevision == 2 && out.show, "the new content is painted and shown that frame");
	Check(out.alpha > before, "the alpha goes on rising, no dip");
	for (int i = 0; i < 20; ++i) {
		r.Step(true, 2, kFrame);
	}
	out = r.Step(true, 3, kFrame);
	Check(out.alpha == 1.0f && out.paintRevision == 3, "shown: a change swaps at full alpha");
	Check(!r.broken, "no frame broke the invariants");
}

void TestLeavingReach() {
	std::printf("the bench out of reach\n");
	Run r;
	for (int i = 0; i < 20; ++i) {
		r.Step(true, 5, kFrame);
	}
	CardOutput out;
	UInt32 graceFrames = 0;
	do {
		out = r.Step(false, 6, kFrame);
		++graceFrames;
	} while (out.alpha == 1.0f && graceFrames < 100);
	Check(graceFrames == 11, "full for the grace (0.12 s = 10 frames), the fade from the 11th");
	float last = out.alpha;
	bool falling = true;
	bool oldContent = out.paintRevision == 5;
	UInt32 frames = 0;
	while (out.show && frames < 100) {
		out = r.Step(false, 7, kFrame);
		falling = falling && out.alpha <= last;
		oldContent = oldContent && (out.paintRevision == 5);
		last = out.alpha;
		++frames;
	}
	Check(falling, "falling every frame");
	Check(oldContent, "the old content stays through the fade-out, newer content is not painted");
	Check(out.ended && !out.show && r.state.phase == Phase::Hidden, "hidden only once at 0");
	out = r.Step(false, 7, kFrame);
	Check(!out.show && !out.ended, "stays hidden, said once");
	Check(!r.broken, "no frame broke the invariants");
}

void TestOneFrameGap() {
	std::printf("a one-frame gap in the view\n");
	Run r;
	for (int i = 0; i < 20; ++i) {
		r.Step(true, 1, kFrame);
	}
	bool steady = true;
	for (int i = 0; i < 30; ++i) {
		const CardOutput out = r.Step(i % 3 != 1, 1, kFrame);  // a gap every third frame
		steady = steady && out.show && out.alpha == 1.0f;
	}
	Check(steady, "gaps of one frame: shown at full every frame");
	const CardOutput out = r.Step(false, 1, 1.0f / 30.0f);
	Check(out.show && out.alpha == 1.0f, "a gap of one 30 Hz frame (33 ms) too");
	Check(!r.broken, "no frame broke the invariants");
}

void TestSpam() {
	std::printf("a spam of changes\n");
	Run r;
	bool newest = true;
	for (UInt32 i = 1; i <= 60; ++i) {
		const CardOutput out = r.Step(true, i, kFrame);
		newest = newest && out.paintRevision == i && out.show;
	}
	Check(newest, "every frame shows the newest content (one paint a frame at most)");
	Check(r.state.alpha == 1.0f, "the fade is not restarted by changes");
	Check(!r.broken, "no frame broke the invariants");
}

void TestFrameTimes() {
	std::printf("frame times: 1/30, jitter, nonsense\n");
	Run r;
	UInt32 frames = 0;
	CardOutput out;
	do {
		out = r.Step(true, 1, 1.0f / 30.0f);
		++frames;
	} while (out.alpha < 1.0f && frames < 20);
	Check(frames == 5, "at 30 Hz in 5 frames");
	Run j;
	const float jitter[] = {1.0f / 30.0f, 1.0f / 144.0f, 0.0f, NAN, -1.0f, 0.5f, 1.0f / 90.0f, INFINITY};
	float last = 0.0f;
	bool rising = true;
	for (int i = 0; i < 16; ++i) {
		out = j.Step(true, 1, jitter[i % 8]);
		rising = rising && out.alpha >= last;
		last = out.alpha;
	}
	Check(rising && !j.broken, "jitter, zero, NaN, negative and infinite steps: rising, within 0..1");
	CardOutput big = Run{}.Step(true, 1, 0.5f);
	Check(big.alpha < 0.7f, "a half-second frame moves the fade at most 0.1 s (no jump to full)");
}

void TestMenuAndReturn() {
	std::printf("a menu over it, and wanted again while fading out\n");
	Run r;
	for (int i = 0; i < 20; ++i) {
		r.Step(true, 1, kFrame);
	}
	CardOutput out = r.Step(true, 1, kFrame, true);
	Check(!out.show && r.state.alpha == 1.0f, "a menu: hidden at once, kept at full");
	out = r.Step(true, 2, kFrame, true);
	Check(!out.show && r.state.shownRevision == 1, "nothing painted under a menu");
	out = r.Step(true, 2, kFrame);
	Check(out.show && out.alpha == 1.0f && out.paintRevision == 2, "back as it was, the newer content painted");
	for (int i = 0; i < 16; ++i) {
		out = r.Step(false, 2, kFrame);
	}
	const float mid = out.alpha;
	Check(mid > 0.0f && mid < 1.0f, "half faded out");
	out = r.Step(true, 3, kFrame);
	Check(out.alpha > mid && out.paintRevision == 3, "wanted again: rising from where it was, the new content");
	Check(!r.broken, "no frame broke the invariants");
}

void TestPose() {
	std::printf("the card's place\n");
	const NiPoint3 top{1.0f, 0.8f, -0.5f};
	const NiPoint3 eyes{1.0f, 1.7f, 0.5f};
	const vr::openvr::HmdMatrix34 p = CardPose(top, eyes);
	Check(std::fabs(p.m[1][3] - (0.8f + kAboveRimMetres)) < 1e-6f && p.m[0][3] == 1.0f && p.m[2][3] == -0.5f,
	      "12 cm over the bowl's top");
	Check(p.m[0][1] == 0.0f && p.m[1][1] == 1.0f && p.m[2][1] == 0.0f, "upright: never tilted with the head");
	Check(p.m[1][2] == 0.0f && std::fabs(p.m[2][2] - 1.0f) < 1e-6f, "facing the eyes about the up axis");
	const vr::openvr::HmdMatrix34 above = CardPose(top, NiPoint3{1.0f, 3.0f, -0.5f});
	Check(std::fabs(above.m[2][2] - 1.0f) < 1e-6f, "eyes straight above: a fixed facing, no NaN");
}

void TestGroundSteps() {
	std::printf("the ground bar's steps\n");
	Check(GroundSteps(0.0f) == -1 && GroundSteps(NAN) == -1 && GroundSteps(-1.0f) == -1, "nothing ground: no bar");
	Check(GroundSteps(0.01f) == 0 && GroundSteps(0.5f) == 10 && GroundSteps(1.0f) == 20 && GroundSteps(3.0f) == 20,
	      "twentieths, capped");
}

void TestWordsAndPaint() {
	std::printf("the words and the picture\n");
	game::alchemy::PotionText p;
	p.valid = true;
	AlchemyCardView v;
	CardWordsFor(p, 1, v);
	Check(v.nothing && std::strcmp(v.title, "Nothing yet") == 0 && std::strcmp(v.note, "Add another ingredient.") == 0,
	      "one ingredient, nothing: what to do");
	CardWordsFor(p, 2, v);
	Check(std::strcmp(v.title, "Nothing in common") == 0 && v.lines == 0, "two, nothing in common");
	p.count = 7;
	p.poison = true;
	std::snprintf(p.name, sizeof(p.name), "Damage Health");
	for (UInt32 k = 0; k < 7; ++k) {
		std::snprintf(p.line[k], sizeof(p.line[k]), "Damage Health %u pts for 5 secs", k);
	}
	CardWordsFor(p, 4, v);
	Check(v.poison && !v.nothing && v.lines == 5 && std::strcmp(v.note, "+2 more") == 0, "seven effects: five, +2 more");
	std::vector<render::Pixel> pixels(kAlchemyCardWidth * kAlchemyCardHeight);
	Canvas canvas(pixels.data(), kAlchemyCardWidth, kAlchemyCardHeight);
	v.groundSteps = 10;
	PaintAlchemyCard(canvas, v);
	Check(canvas.GetPixel(320, kAlchemyCardHeight - 1).a > 0, "painted down to the bottom edge");
	p.count = 1;
	p.poison = false;
	CardWordsFor(p, 2, v);
	v.groundSteps = -1;
	PaintAlchemyCard(canvas, v);
	Check(canvas.GetPixel(320, 0).a == 0 && canvas.GetPixel(320, kAlchemyCardHeight - 1).a > 0,
	      "one line: the plate bottom-aligned, the top clear (the lower edge never moves)");
	render::Pixel big[64 * 64];
	for (render::Pixel& px : big) {
		px = render::Pixel{200, 100, 50, 255};
	}
	render::Pixel small[32 * 32];
	ShrinkIcon(big, small);
	Check(small[0].r == 200 && small[1023].a == 255, "the icon shrunk to 32, colours kept");
}

}  // namespace

int main() {
	TestAppear();
	TestChangeMidFade();
	TestLeavingReach();
	TestOneFrameGap();
	TestSpam();
	TestFrameTimes();
	TestMenuAndReturn();
	TestPose();
	TestGroundSteps();
	TestWordsAndPaint();
	std::printf("%s (%d failures)\n", g_failures == 0 ? "PASS" : "FAIL", g_failures);
	return g_failures == 0 ? 0 : 1;
}
