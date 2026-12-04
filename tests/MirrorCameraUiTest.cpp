// Checks the camera's buttons on the Mirror tab's glass (vr/MirrorCameraUi.h,
// vr/MirrorCameraIcons.h, docs/mirror-spec.md 20.6): where they stand and what
// a press hits; the touch on them (a press, a hold, a slide off, a swipe that
// began on one); the self-timer frame by frame (start, the ticks, the photo at
// 3 s, a press that stops it, the lens turned during it, the tab left, the
// timer's button during it, spam); the shutter's look; the icons' texels.

#include <cstdio>
#include <vector>

#include "vr/MirrorCameraLogic.h"
#include "vr/MirrorCameraUi.h"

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

bool Near(float a, float b, float tolerance = 0.01f) {
	const float d = a - b;
	return d < tolerance && d > -tolerance;
}

constexpr float kFrame = 1.0f / 90.0f;
constexpr float kPerMetre = 2000.0f;  // 0.5 mm a pixel

// A glass 0.30 m wide and 0.32 m tall, about the tablet's.
UiRect Glass() {
	UiRect g;
	g.left = 100.0f;
	g.top = 200.0f;
	g.right = 700.0f;
	g.bottom = 840.0f;
	g.valid = true;
	return g;
}

void TestLayout() {
	std::printf("where the buttons stand\n");
	const MirrorCameraLayout l = MirrorCameraLayoutOf(Glass(), kPerMetre);
	Check(l.valid && Near(l.scale, 1.0f), "on a tablet-sized glass: at their size in metres");
	Check(Near(l.shutter.r, 40.0f) && Near(l.lens.r, 30.0f) && Near(l.timer.r, 30.0f),
	      "the shutter 4 cm across, the lens and the timer 3 cm (a finger's width and more)");
	Check(Near(l.shutter.x, 700.0f - 30.0f - 40.0f) && Near(l.shutter.y, 520.0f),
	      "the shutter at the right edge, 1.5 cm in, at the glass's middle height");
	Check(Near(l.lens.x, l.shutter.x) && Near(l.timer.x, l.shutter.x), "the three in one column");
	Check(Near(l.lens.y, 520.0f - (40.0f + 20.0f + 30.0f)) && Near(l.timer.y, 520.0f + (40.0f + 20.0f + 30.0f)),
	      "the lens above the shutter, the timer below, 1 cm between their edges");
	Check(l.shutter.x - l.shutter.r > 100.0f + 0.75f * 600.0f,
	      "the column in the glass's right quarter: clear of a face in its middle");
	Check(Near(l.digit.right - l.digit.left, 0.4f * 600.0f) && Near(0.5f * (l.digit.left + l.digit.right), 400.0f) &&
	          Near(0.5f * (l.digit.top + l.digit.bottom), 520.0f),
	      "the count a square of 0.4 of the glass in its middle");
	UiRect tiny = Glass();
	tiny.right = 220.0f;  // 6 cm wide
	tiny.bottom = 300.0f; // 5 cm tall
	const MirrorCameraLayout s = MirrorCameraLayoutOf(tiny, kPerMetre);
	Check(s.valid && s.scale < 1.0f && s.shutter.r < 40.0f && s.lens.y - s.lens.r >= tiny.top - 0.5f &&
	          s.timer.y + s.timer.r <= tiny.bottom + 0.5f,
	      "a glass too small for them: shrunk to fit inside it");
	Check(!MirrorCameraLayoutOf(UiRect{}, kPerMetre).valid, "no glass: no buttons");
	Check(!MirrorCameraLayoutOf(Glass(), 0.0f).valid, "no scale: no buttons");
}

void TestHit() {
	std::printf("what a press hits\n");
	const MirrorCameraLayout l = MirrorCameraLayoutOf(Glass(), kPerMetre);
	Check(MirrorButtonAt(l, l.shutter.x, l.shutter.y) == MirrorButton::Shutter, "the shutter's middle");
	Check(MirrorButtonAt(l, l.lens.x, l.lens.y) == MirrorButton::Lens, "the lens's middle");
	Check(MirrorButtonAt(l, l.timer.x, l.timer.y) == MirrorButton::Timer, "the timer's middle");
	Check(MirrorButtonAt(l, l.shutter.x + l.shutter.r + 0.8f * l.slack, l.shutter.y) == MirrorButton::Shutter,
	      "just outside the shutter's ring, within the slack: still the shutter");
	Check(MirrorButtonAt(l, l.shutter.x - l.shutter.r - l.slack - 2.0f, l.shutter.y) == MirrorButton::None,
	      "past the slack: nothing");
	Check(MirrorButtonAt(l, 400.0f, 520.0f) == MirrorButton::None, "the glass's middle: no button (a tap there is a photo)");
	const float between = 0.5f * ((l.shutter.y - l.shutter.r) + (l.lens.y + l.lens.r));
	const MirrorButton b = MirrorButtonAt(l, l.shutter.x, between);
	Check(b == MirrorButton::Shutter || b == MirrorButton::Lens, "between two: one of them, never both");
	Check(MirrorButtonAt(MirrorCameraLayout{}, l.shutter.x, l.shutter.y) == MirrorButton::None, "no layout: nothing");
	Check(MirrorButtonGesture(MirrorButton::Shutter) == MirrorGesture::Shot &&
	          MirrorButtonGesture(MirrorButton::Lens) == MirrorGesture::Flip &&
	          MirrorButtonGesture(MirrorButton::Timer) == MirrorGesture::Timer &&
	          MirrorButtonGesture(MirrorButton::None) == MirrorGesture::None,
	      "each button's gesture");
}

MirrorTouchInput At(float depth, MirrorButton under, float x = 0.0f, float y = 0.0f) {
	MirrorTouchInput in;
	in.shown = true;
	in.fingerOut = true;
	in.onGlass = true;
	in.depth = depth;
	in.glassX = x;
	in.glassY = y;
	in.dtSeconds = kFrame;
	in.under = under;
	return in;
}

// Down on `start`, `frames` frames there (or moved on to `then` halfway, by
// (dx, dy) a frame), then lifted: the gestures seen and the held button seen
// on the frame before the lift.
struct Press {
	MirrorGesture gesture = MirrorGesture::None;
	int gestures = 0;
	MirrorButton heldBefore = MirrorButton::None;
	MirrorButton button = MirrorButton::None;  // the state's button as the gesture came
};

Press PressOn(MirrorTouchState& s, MirrorButton start, int frames, MirrorButton then, float dx = 0.0f, float dy = 0.0f) {
	Press p;
	const auto note = [&](MirrorGesture g) {
		if (g != MirrorGesture::None) {
			p.gesture = g;
			p.button = s.button;
			++p.gestures;
		}
	};
	note(StepMirrorTouch(s, At(0.08f, start)));
	float x = 0.0f;
	float y = 0.0f;
	for (int i = 0; i < frames; ++i) {
		note(StepMirrorTouch(s, At(0.0f, i < frames / 2 ? start : then, x, y)));
		x += dx;
		y += dy;
	}
	p.heldBefore = MirrorHeldButton(s);
	note(StepMirrorTouch(s, At(0.06f, then, x, y)));
	note(StepMirrorTouch(s, At(0.08f, then, x, y)));
	return p;
}

void TestTouch() {
	std::printf("the touch on the buttons\n");
	MirrorTouchState s;
	Press shutter = PressOn(s, MirrorButton::Shutter, 5, MirrorButton::Shutter);
	Check(shutter.gesture == MirrorGesture::Shot && shutter.gestures == 1 && shutter.button == MirrorButton::Shutter,
	      "a press on the shutter: one photo on the release, from the shutter");
	Check(shutter.heldBefore == MirrorButton::Shutter, "while down on it: the shutter drawn pressed");
	Check(MirrorHeldButton(s) == MirrorButton::None, "let go: nothing pressed");
	Press lens = PressOn(s, MirrorButton::Lens, 5, MirrorButton::Lens);
	Check(lens.gesture == MirrorGesture::Flip && lens.gestures == 1, "a press on the lens: the camera turned");
	Press timer = PressOn(s, MirrorButton::Timer, 5, MirrorButton::Timer);
	Check(timer.gesture == MirrorGesture::Timer && timer.gestures == 1, "a press on the timer: the timer toggled");
	Press held = PressOn(s, MirrorButton::Shutter, 270, MirrorButton::Shutter);
	Check(held.gesture == MirrorGesture::Shot, "held three seconds and let go on it: still the photo, as a phone's button");
	Press slid = PressOn(s, MirrorButton::Shutter, 10, MirrorButton::None, 0.003f, 0.0f);
	Check(slid.gestures == 0 && slid.heldBefore == MirrorButton::None, "slid off the shutter and let go: nothing, drawn unpressed");
	Press back = PressOn(s, MirrorButton::Shutter, 10, MirrorButton::Lens);
	Check(back.gestures == 0, "slid from the shutter onto the lens: neither");
	Press swiped = PressOn(s, MirrorButton::Shutter, 14, MirrorButton::None, 0.0f, -0.005f);
	Check(swiped.gesture == MirrorGesture::Flip && swiped.gestures == 1 && swiped.button == MirrorButton::None,
	      "a swipe up that began on the shutter: the swipe's turn, no photo");
	Press glass = PressOn(s, MirrorButton::None, 5, MirrorButton::Shutter);
	Check(glass.gesture == MirrorGesture::Shot && glass.button == MirrorButton::None,
	      "a tap that went down on the glass, not a button: the glass's photo");
	// Lifted far through the glass on the shutter: nothing, as a tap.
	MirrorTouchState t;
	StepMirrorTouch(t, At(0.08f, MirrorButton::Shutter));
	StepMirrorTouch(t, At(0.0f, MirrorButton::Shutter));
	Check(StepMirrorTouch(t, At(-0.3f, MirrorButton::Shutter)) == MirrorGesture::None, "pushed far through: nothing");
	// The tab left mid-press: nothing; the self-timer's setting kept.
	MirrorTouchState u;
	u.ui.timerOn = true;
	StepMirrorTouch(u, At(0.08f, MirrorButton::Shutter));
	StepMirrorTouch(u, At(0.0f, MirrorButton::Shutter));
	MirrorTouchInput gone = At(0.06f, MirrorButton::Shutter);
	gone.shown = false;
	Check(StepMirrorTouch(u, gone) == MirrorGesture::None && MirrorHeldButton(u) == MirrorButton::None && u.ui.timerOn,
	      "the tab left mid-press: nothing, nothing pressed, the timer still on");
	TabletTouchState old;
	old.mirror.ui.timerOn = true;
	old.mirror.ui.counting = true;
	old.mirror.phase = MirrorTouchPhase::Down;
	const TabletTouchState fresh = FreshTabletTouch(old);
	Check(fresh.mirror.ui.timerOn && !fresh.mirror.ui.counting && fresh.mirror.phase == MirrorTouchPhase::Idle,
	      "the menu closed: the touch and the count gone, the timer's setting kept");
}

MirrorCameraUiFrame Frame(MirrorGesture finger = MirrorGesture::None, MirrorButton from = MirrorButton::None) {
	MirrorCameraUiFrame f;
	f.shown = true;
	f.finger = finger;
	f.fingerButton = from;
	f.dtSeconds = kFrame;
	return f;
}

struct Run {
	int shots = 0;
	int ticks = 0;
	int flips = 0;
	int cancels = 0;
	int firstShotFrame = -1;
	UInt8 digits[400] = {};
};

// `frames` plain frames, counted.
void Idle(MirrorCameraUiState& s, int frames, Run& run, int offset = 0) {
	for (int i = 0; i < frames; ++i) {
		const MirrorCameraReport r = StepMirrorCameraUi(s, Frame());
		run.shots += r.shot ? 1 : 0;
		run.ticks += r.tick ? 1 : 0;
		run.cancels += r.cancelled ? 1 : 0;
		if (r.shot && run.firstShotFrame < 0) {
			run.firstShotFrame = offset + i;
		}
		if (offset + i < 400) {
			run.digits[offset + i] = r.digit;
		}
	}
}

void TestStep() {
	std::printf("the frame's step, the self-timer off\n");
	MirrorCameraUiState s;
	MirrorCameraReport r = StepMirrorCameraUi(s, Frame(MirrorGesture::Shot, MirrorButton::Shutter));
	Check(r.shot && !r.tick && !r.counting && r.pressed == MirrorButton::Shutter, "the shutter: a photo at once");
	Check(r.pulseSeconds == 0.0f, "and the shutter's dip begins");
	r = StepMirrorCameraUi(s, Frame(MirrorGesture::Shot));
	Check(r.shot && r.pressed == MirrorButton::None, "a tap on the glass: a photo too, from no button");
	MirrorCameraUiFrame a = Frame();
	a.aPressed = true;
	r = StepMirrorCameraUi(s, a);
	Check(r.shot, "the A button: a photo");
	r = StepMirrorCameraUi(s, Frame(MirrorGesture::Flip, MirrorButton::Lens));
	Check(r.flip && !r.shot && r.pressed == MirrorButton::Lens, "the lens: the camera turned, no photo");
	int shots = 0;
	for (int i = 0; i < 20; ++i) {
		shots += StepMirrorCameraUi(s, Frame(i % 2 == 0 ? MirrorGesture::Shot : MirrorGesture::None)).shot ? 1 : 0;
	}
	Check(shots == 10, "spam: every press a photo asked (the camera drops what comes while one is on its way)");
	MirrorCameraUiState p;
	StepMirrorCameraUi(p, Frame(MirrorGesture::Shot));
	Run run;
	Idle(p, 30, run);
	Check(p.pulseSeconds < 0.0f, "the dip over after 0.2 s");
}

void TestTimer() {
	std::printf("the self-timer, frame by frame\n");
	MirrorCameraUiState s;
	MirrorCameraReport r = StepMirrorCameraUi(s, Frame(MirrorGesture::Timer, MirrorButton::Timer));
	Check(r.timerChanged && r.timerOn && !r.shot && r.pressed == MirrorButton::Timer, "the timer's button: on");
	r = StepMirrorCameraUi(s, Frame(MirrorGesture::Shot, MirrorButton::Shutter));
	Check(!r.shot && r.counting && r.tick && r.digit == 3, "the shutter with the timer on: the count starts at 3 with a tick");
	Run run;
	Idle(s, 280, run, 1);
	Check(run.shots == 1, "one photo from the count");
	Check(run.firstShotFrame >= 268 && run.firstShotFrame <= 271, "at 3 seconds (270 frames at 90 a second)");
	Check(run.ticks == 2, "two more ticks: at 2 and at 1 (three with the start's)");
	Check(run.digits[1] == 3 && run.digits[89] == 3 && run.digits[91] == 2 && run.digits[181] == 1 &&
	          run.digits[run.firstShotFrame] == 0,
	      "the count shows 3, 2, 1, a second each, and nothing from the photo on");
	Check(!s.counting && s.timerOn, "the count over, the timer still on for the next");
	Check(run.cancels == 0, "no stop said");

	// Another shutter press during the count: stopped, no photo.
	r = StepMirrorCameraUi(s, Frame(MirrorGesture::Shot));
	Run part;
	Idle(s, 100, part);
	r = StepMirrorCameraUi(s, Frame(MirrorGesture::Shot, MirrorButton::Shutter));
	Check(r.cancelled && !r.shot && !r.counting && r.digit == 0, "pressed again at 2: stopped, no photo, the count gone");
	Run after;
	Idle(s, 400, after);
	Check(after.shots == 0, "and none later");
	// The A button stops it too.
	StepMirrorCameraUi(s, Frame(MirrorGesture::Shot));
	MirrorCameraUiFrame a = Frame();
	a.aPressed = true;
	r = StepMirrorCameraUi(s, a);
	Check(r.cancelled && !r.shot, "an A during the count: stopped");

	// The lens turned during the count: it runs on; the photo is the new lens's.
	StepMirrorCameraUi(s, Frame(MirrorGesture::Shot));
	Run lens;
	Idle(s, 50, lens);
	r = StepMirrorCameraUi(s, Frame(MirrorGesture::Flip, MirrorButton::Lens));
	Check(r.flip && r.counting && !r.cancelled, "the lens turned at 0.5 s: the camera turns, the count runs on");
	Idle(s, 240, lens, 51);
	Check(lens.shots == 1, "and the photo comes at 3 s");

	// The Mirror tab left during the count: stopped; back on it, nothing pending.
	StepMirrorCameraUi(s, Frame(MirrorGesture::Shot));
	MirrorCameraUiFrame gone = Frame();
	gone.shown = false;
	r = StepMirrorCameraUi(s, gone);
	Check(r.cancelled && !r.counting && r.timerOn, "the tab left: stopped, the timer kept on");
	Run back;
	Idle(s, 400, back);
	Check(back.shots == 0 && back.ticks == 0, "back on the tab: no photo comes");

	// The timer's button during the count: off, and stopped.
	StepMirrorCameraUi(s, Frame(MirrorGesture::Shot));
	r = StepMirrorCameraUi(s, Frame(MirrorGesture::Timer, MirrorButton::Timer));
	Check(r.timerChanged && !r.timerOn && r.cancelled && !r.counting, "the timer turned off during the count: stopped");
	r = StepMirrorCameraUi(s, Frame(MirrorGesture::Shot));
	Check(r.shot, "off again: the shutter takes at once");

	// Spam with the timer on: start, stop, start... never a photo before 3 s of quiet.
	StepMirrorCameraUi(s, Frame(MirrorGesture::Timer));
	int spamShots = 0;
	int starts = 0;
	int stops = 0;
	for (int i = 0; i < 40; ++i) {
		const MirrorCameraReport x = StepMirrorCameraUi(s, Frame(i % 4 == 0 ? MirrorGesture::Shot : MirrorGesture::None));
		spamShots += x.shot ? 1 : 0;
		starts += x.tick && x.digit == 3 ? 1 : 0;
		stops += x.cancelled ? 1 : 0;
	}
	Check(spamShots == 0 && starts == 5 && stops == 5, "a press every 4 frames: five starts, five stops, no photo");
	Check(!s.counting, "ending stopped");
	// A frame of no time (a paused frame) does not move the count.
	StepMirrorCameraUi(s, Frame(MirrorGesture::Shot));
	MirrorCameraUiFrame still = Frame();
	still.dtSeconds = 0.0f;
	for (int i = 0; i < 500; ++i) {
		StepMirrorCameraUi(s, still);
	}
	Check(s.counting && s.countSeconds == 0.0f, "frames of no time: the count waits");
	still.dtSeconds = -1.0f;
	StepMirrorCameraUi(s, still);
	Check(s.countSeconds == 0.0f, "a negative time: ignored");
	// A long frame past 3 s at once: the photo, no tick on the way.
	still.dtSeconds = 3.5f;
	r = StepMirrorCameraUi(s, still);
	Check(r.shot && !r.tick && !r.counting, "one long frame past 3 s: the photo");
}

void TestLook() {
	std::printf("the look\n");
	const MirrorCameraLayout l = MirrorCameraLayoutOf(Glass(), kPerMetre);
	MirrorCameraReport r;
	MirrorCameraPiece p[kMirrorCameraPieceCount];
	MirrorCameraPiecesOf(l, r, p);
	Check(p[0].valid && p[1].valid && p[2].valid && p[3].valid && !p[4].valid,
	      "at rest: the ring, the disc, the lens, the timer; no count");
	Check(Near(p[0].rect.right - p[0].rect.left, 80.0f) && Near(p[1].rect.right - p[1].rect.left, 80.0f * kMirrorDiscShare),
	      "the disc inside the ring");
	Check(p[1].colour == kMirrorUiWhite && p[3].colour == kMirrorUiWhite, "all white");
	const UiRect ring = MirrorIconSource(MirrorIcon::Ring);
	Check(p[0].source.left == ring.left && p[0].source.top == ring.top, "the ring from the ring's cell");
	r.held = MirrorButton::Shutter;
	MirrorCameraPiecesOf(l, r, p);
	Check(Near(p[1].rect.right - p[1].rect.left, 80.0f * kMirrorDiscHeldShare) && p[1].colour == kMirrorUiPressed,
	      "held: the disc smaller and grey");
	r.held = MirrorButton::Lens;
	MirrorCameraPiecesOf(l, r, p);
	Check(p[2].colour == kMirrorUiPressed && p[1].colour == kMirrorUiWhite, "the lens held: the lens grey, the disc white");
	r = MirrorCameraReport{};
	r.pulseSeconds = 0.0f;
	Check(Near(MirrorDiscShare(r), kMirrorDiscShare - kMirrorDiscDip, 0.001f), "the photo's dip at its deepest at once");
	r.pulseSeconds = 0.5f * kMirrorPulseSeconds;
	Check(Near(MirrorDiscShare(r), kMirrorDiscShare - 0.5f * kMirrorDiscDip, 0.001f), "half back halfway");
	r.pulseSeconds = -1.0f;
	Check(Near(MirrorDiscShare(r), kMirrorDiscShare, 0.001f), "back whole after it");
	r.timerOn = true;
	MirrorCameraPiecesOf(l, r, p);
	Check(p[3].colour == kMirrorUiTimerOn, "the timer on: its icon yellow");
	r.counting = true;
	r.digit = 2;
	MirrorCameraPiecesOf(l, r, p);
	const UiRect two = MirrorIconSource(MirrorIcon::Two);
	Check(p[4].valid && p[4].source.left == two.left && p[4].source.top == two.top && p[1].colour == kMirrorUiCounting,
	      "counting at 2: the 2 shown big, the disc red");
	r.digit = 0;
	MirrorCameraPiecesOf(l, r, p);
	Check(!p[4].valid, "no digit: no count shown");
	MirrorCameraPiecesOf(MirrorCameraLayout{}, r, p);
	Check(!p[0].valid && !p[4].valid, "no layout: nothing drawn");
}

// The lens turned in the middle of a photo's blink, frame by frame at 90 Hz:
// the glass dark again at once, back a whole blink later; the buttons' side
// (the shutter's dip) runs on untouched and the turn goes out.
void TestBlink() {
	std::printf("the lens turned mid-blink\n");
	Check(!MirrorBlinkStarts(false, false) && MirrorBlinkStarts(true, false) && MirrorBlinkStarts(false, true) &&
	          MirrorBlinkStarts(true, true),
	      "a photo asked or the lens turned starts the blink");
	float start = -1.0f;
	UInt32 level[40] = {};
	for (int frame = 0; frame < 40; ++frame) {
		const float now = static_cast<float>(frame) * kFrame;
		if (MirrorBlinkStarts(frame == 9, frame == 0)) {
			start = now;
		}
		level[frame] = MirrorShadeLevelAt(start >= 0.0f ? now - start : -1.0f);
	}
	Check(level[0] == 0 && level[5] == 0, "the photo: the glass dark for its first 60 ms");
	Check(level[8] > 0 && level[8] < kMirrorShadeLevel, "coming back at 0.09 s");
	Check(level[9] == 0 && level[14] == 0, "the lens turned at 0.1 s: dark again at once, for 60 ms");
	Check(level[15] > 0 && level[31] < kMirrorShadeLevel && level[32] == kMirrorShadeLevel,
	      "back whole a full blink after the turn, not after the photo");
	bool neverAbove = true;
	for (int frame = 9; frame < 32; ++frame) {
		neverAbove = neverAbove && level[frame] <= level[frame + 1];
	}
	Check(neverAbove, "after the turn the glass only brightens: no step back to dark on the way");
	MirrorCameraUiState s;
	StepMirrorCameraUi(s, Frame(MirrorGesture::Shot, MirrorButton::Shutter));
	Run run;
	Idle(s, 8, run);
	const MirrorCameraReport r = StepMirrorCameraUi(s, Frame(MirrorGesture::Flip, MirrorButton::Lens));
	Check(r.flip && !r.shot && r.pulseSeconds > 0.0f, "on the buttons' side: the turn goes out, the shutter's dip runs on");
}

UInt32 Alpha(UInt32 t) { return t >> 24; }
UInt32 Grey(UInt32 t) { return (t >> 16) & 0xFFu; }

// The texel at (x, y) of a cell, in the cell's own 0..1.
UInt32 At(const std::vector<UInt32>& texels, MirrorIcon icon, float x, float y) {
	const UiRect s = MirrorIconSource(icon);
	const UInt32 tx = static_cast<UInt32>(s.left - 1.0f + x * static_cast<float>(kMirrorIconCell));
	const UInt32 ty = static_cast<UInt32>(s.top - 1.0f + y * static_cast<float>(kMirrorIconCell));
	return texels[ty * kMirrorIconsWidth + tx];
}

void TestIcons() {
	std::printf("the icons' texels\n");
	std::vector<UInt32> texels(kMirrorIconsWidth * kMirrorIconsHeight, 0xDEADBEEFu);
	FillMirrorCameraIcons(texels.data());
	bool premultiplied = true;
	for (UInt32 t : texels) {
		premultiplied = premultiplied && Grey(t) <= Alpha(t) && Grey(t) == (t & 0xFFu) && Grey(t) == ((t >> 8) & 0xFFu);
	}
	Check(premultiplied, "every texel grey and premultiplied (never brighter than its alpha)");
	std::vector<UInt32> again(texels.size());
	FillMirrorCameraIcons(again.data());
	Check(again == texels, "the same texels every time");
	const UInt32 ringMiddle = At(texels, MirrorIcon::Ring, 0.5f, 0.5f);
	Check(Alpha(ringMiddle) > 40 && Alpha(ringMiddle) < 62 && Grey(ringMiddle) == 0,
	      "the ring: a faint dark round in its middle, under the disc (2026-12-04: softer, more see-through)");
	const UInt32 ringLine = At(texels, MirrorIcon::Ring, 0.94f, 0.5f);
	Check(Grey(ringLine) >= 200 && Grey(ringLine) <= 208 && Alpha(ringLine) < 235,
	      "and white on its line, the picture still showing through it");
	Check(Alpha(At(texels, MirrorIcon::Ring, 0.02f, 0.02f)) == 0, "clear in its corners");
	const UInt32 disc = At(texels, MirrorIcon::Disc, 0.5f, 0.5f);
	Check(Grey(disc) >= 200 && Grey(disc) <= 208 && Alpha(disc) == Grey(disc),
	      "the disc: white, not solid (2026-12-04)");
	const UInt32 lensRound = At(texels, MirrorIcon::Lens, 0.5f, 0.5f);
	Check(Alpha(lensRound) > 65 && Alpha(lensRound) < 90 && Grey(lensRound) == 0,
	      "the lens's middle: its dark round, mostly see-through (2026-12-04: softer, more see-through)");
	Check(Grey(At(texels, MirrorIcon::Lens, 0.5f, 0.25f)) >= 200, "and the arrows' arc white at its top");
	Check(Grey(At(texels, MirrorIcon::Timer, 0.5f + 0.22f, 0.55f)) >= 200, "the stopwatch's face white at its edge");
	// The lines' shadow fades out from the line instead of ending at an edge.
	{
		using namespace mirror_icons;
		const float texel = 1.0f / static_cast<float>(kMirrorIconCell);
		Texel nearShadow;
		Texel farShadow;
		Texel past;
		Lines(nearShadow, kStroke + 0.004f, texel);
		Lines(farShadow, kStroke + 0.016f, texel);
		Lines(past, kStroke + kShadow + 0.005f, texel);
		Check(nearShadow.white == 0.0f && farShadow.white == 0.0f && nearShadow.alpha > farShadow.alpha + 0.08f &&
		          farShadow.alpha > 0.0f && past.alpha == 0.0f,
		      "the line's shadow soft: darker near the line, fading out to nothing");
	}
	Check(Alpha(At(texels, MirrorIcon::Timer, 0.02f, 0.02f)) == 0, "the round's corners clear");
	for (MirrorIcon digit : {MirrorIcon::One, MirrorIcon::Two, MirrorIcon::Three}) {
		UInt32 white = 0;
		UInt32 edge = 0;
		const UiRect s = MirrorIconSource(digit);
		for (UInt32 y = static_cast<UInt32>(s.top); y < static_cast<UInt32>(s.bottom); ++y) {
			for (UInt32 x = static_cast<UInt32>(s.left); x < static_cast<UInt32>(s.right); ++x) {
				const UInt32 t = texels[y * kMirrorIconsWidth + x];
				white += Grey(t) == 255 ? 1u : 0u;
				edge += Alpha(t) > 0 && Grey(t) == 0 ? 1u : 0u;
			}
		}
		Check(white > 1500 && edge > 1000, "a digit: white strokes with a dark edge round them");
	}
	Check(Grey(At(texels, MirrorIcon::One, 0.5f + (0.34f - 0.30f) * 0.70f, 0.5f)) == 255, "the 1's stem where it is drawn");
	UInt32 emptyMost = 0;
	const UiRect e = MirrorIconSource(MirrorIcon::Empty);
	for (UInt32 y = static_cast<UInt32>(e.top); y < static_cast<UInt32>(e.bottom); ++y) {
		for (UInt32 x = static_cast<UInt32>(e.left); x < static_cast<UInt32>(e.right); ++x) {
			emptyMost = Alpha(texels[y * kMirrorIconsWidth + x]) > emptyMost ? Alpha(texels[y * kMirrorIconsWidth + x]) : emptyMost;
		}
	}
	Check(emptyMost == 0, "the spare cell empty");
	Check(MirrorDigitIcon(1) == MirrorIcon::One && MirrorDigitIcon(3) == MirrorIcon::Three &&
	          MirrorDigitIcon(0) == MirrorIcon::Empty && MirrorDigitIcon(4) == MirrorIcon::Empty,
	      "the count's digits, and none for anything else");
	const UiRect last = MirrorIconSource(MirrorIcon::Empty);
	Check(last.right < static_cast<float>(kMirrorIconsWidth) && last.bottom < static_cast<float>(kMirrorIconsHeight) &&
	          last.left > static_cast<float>(3 * kMirrorIconCell) && last.top > static_cast<float>(kMirrorIconCell),
	      "the cells a texel inside the texture's edges");
}

}  // namespace

int main() {
	TestLayout();
	TestHit();
	TestTouch();
	TestStep();
	TestTimer();
	TestLook();
	TestBlink();
	TestIcons();
	std::printf(g_failures == 0 ? "mirror_camera_ui_test: all passed\n" : "mirror_camera_ui_test: %d FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
