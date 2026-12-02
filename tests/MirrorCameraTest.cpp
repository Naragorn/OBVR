// Checks the Mirror tab as a tablet's camera (vr/MirrorCameraLogic.h,
// docs/mirror-spec.md 16): the two lenses and the swipe that turns them, the
// tap that takes a photo and every touch that does not, the back lens's camera
// and the camera a frame renders through, the shutter's blink, the photo's
// crop, its name and its way through the frames.

#include <cstdio>
#include <cstring>
#include <limits>

#include "vr/MirrorCameraLogic.h"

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

bool Near(float a, float b, float tolerance = 0.001f) {
	const float d = a - b;
	return d < tolerance && d > -tolerance;
}

MirrorTouchInput On(float depth, float x = 0.0f, float y = 0.0f) {
	MirrorTouchInput in;
	in.shown = true;
	in.fingerOut = true;
	in.onGlass = true;
	in.depth = depth;
	in.glassX = x;
	in.glassY = y;
	in.dtSeconds = 1.0f / 90.0f;
	return in;
}

// Approach from in front, touch at the glass for `frames` frames at (x, y)
// moving by (dx, dy) a frame; returns the gestures seen, in order, as a count each.
struct Seen {
	int shots = 0;
	int flips = 0;
};

void Note(Seen& seen, MirrorGesture g) {
	seen.shots += g == MirrorGesture::Shot ? 1 : 0;
	seen.flips += g == MirrorGesture::Flip ? 1 : 0;
}

Seen Touch(MirrorTouchState& s, int frames, float dx, float dy, float lift = 0.06f) {
	Seen seen;
	Note(seen, StepMirrorTouch(s, On(0.08f)));
	float x = 0.0f;
	float y = 0.0f;
	for (int i = 0; i < frames; ++i) {
		Note(seen, StepMirrorTouch(s, On(0.0f, x, y)));
		x += dx;
		y += dy;
	}
	Note(seen, StepMirrorTouch(s, On(lift, x, y)));
	Note(seen, StepMirrorTouch(s, On(0.08f, x, y)));
	return seen;
}

void TestLens() {
	std::printf("the lens\n");
	Check(StepMirrorLens(MirrorLens::Selfie, MirrorGesture::Flip) == MirrorLens::Back, "a flip turns the selfie to the back");
	Check(StepMirrorLens(MirrorLens::Back, MirrorGesture::Flip) == MirrorLens::Selfie, "and back to the selfie");
	Check(StepMirrorLens(MirrorLens::Back, MirrorGesture::Shot) == MirrorLens::Back, "a shot keeps the lens");
	Check(StepMirrorLens(MirrorLens::Selfie, MirrorGesture::None) == MirrorLens::Selfie, "nothing keeps the lens");
	Check(std::strcmp(MirrorLensName(MirrorLens::Back), "back camera") == 0 &&
	          std::strcmp(MirrorLensName(MirrorLens::Selfie), "selfie") == 0,
	      "the lenses' names for the log");
}

void TestTouch() {
	std::printf("the touch\n");
	MirrorTouchState s;
	Seen tap = Touch(s, 5, 0.0f, 0.0f);
	Check(tap.shots == 1 && tap.flips == 0, "a tap takes one photo");
	Check(s.phase == MirrorTouchPhase::Idle, "and the touch is over");

	Seen wobble = Touch(s, 5, 0.001f, 0.001f);
	Check(wobble.shots == 1, "a tap with a finger's wobble still takes it");

	Seen up = Touch(s, 12, 0.0f, -0.005f);
	Check(up.flips == 1 && up.shots == 0, "a swipe up turns the camera once, no photo");
	Seen down = Touch(s, 12, 0.0f, 0.005f);
	Check(down.flips == 1 && down.shots == 0, "a swipe down turns it too");
	Seen far = Touch(s, 40, 0.0f, 0.005f);
	Check(far.flips == 1, "a long swipe turns it only once");

	Seen sideways = Touch(s, 12, 0.005f, 0.0f);
	Check(sideways.flips == 0 && sideways.shots == 0, "a swipe sideways does nothing");
	Seen shortMove = Touch(s, 6, 0.0f, 0.005f);
	Check(shortMove.flips == 0 && shortMove.shots == 0, "moved past the slop, short of a swipe: nothing");
	Seen diagonal = Touch(s, 12, 0.006f, 0.005f);
	Check(diagonal.flips == 0, "more across than up: no turn");

	Seen held = Touch(s, 120, 0.0f, 0.0f);
	Check(held.shots == 0 && held.flips == 0, "held over a second: no photo");
	Seen quick = Touch(s, 80, 0.0f, 0.0f);
	Check(quick.shots == 1, "under a second: the photo");

	// Pulled back from the deepest point without leaving the front: a tap's way out.
	MirrorTouchState p;
	StepMirrorTouch(p, On(0.08f));
	StepMirrorTouch(p, On(0.0f));
	StepMirrorTouch(p, On(-0.02f));
	Check(StepMirrorTouch(p, On(-0.01f)) == MirrorGesture::Shot, "turned back from behind the glass: the photo");

	// Off the glass's edge, the finger curled, the tab gone: no photo.
	MirrorTouchState e;
	StepMirrorTouch(e, On(0.08f));
	StepMirrorTouch(e, On(0.0f));
	MirrorTouchInput off = On(0.0f);
	off.onGlass = false;
	Check(StepMirrorTouch(e, off) == MirrorGesture::None && e.phase == MirrorTouchPhase::Idle,
	      "off the glass's edge: no photo, the touch over");
	StepMirrorTouch(e, On(0.08f));
	StepMirrorTouch(e, On(0.0f));
	MirrorTouchInput curled = On(0.0f);
	curled.fingerOut = false;
	Check(StepMirrorTouch(e, curled) == MirrorGesture::None, "the finger curled: no photo");
	StepMirrorTouch(e, On(0.08f));
	StepMirrorTouch(e, On(0.0f));
	MirrorTouchInput gone = On(0.06f);
	gone.shown = false;
	Check(StepMirrorTouch(e, gone) == MirrorGesture::None && e.phase == MirrorTouchPhase::Idle &&
	          !e.contact.touching,
	      "the Mirror tab left mid-touch: nothing, the state cleared");
	StepMirrorTouch(e, On(0.08f));
	StepMirrorTouch(e, On(0.0f));
	Check(StepMirrorTouch(e, On(-0.3f)) == MirrorGesture::None, "pushed far through the glass: no photo");
	Check(StepMirrorTouch(e, On(0.08f)) == MirrorGesture::None, "and none on the way back out");

	// Never touched: a hand passing in front does nothing.
	MirrorTouchState n;
	Check(StepMirrorTouch(n, On(0.08f)) == MirrorGesture::None && StepMirrorTouch(n, On(0.05f)) == MirrorGesture::None &&
	          n.phase == MirrorTouchPhase::Idle,
	      "a finger in front of the glass, not at it: nothing");
}

void TestButton() {
	std::printf("the A button\n");
	MirrorTouchState s;
	Check(!StepMirrorButton(s, true, false), "not pressed: nothing");
	Check(StepMirrorButton(s, true, true), "pressed on the mirror: a photo");
	Check(!StepMirrorButton(s, true, true) && !StepMirrorButton(s, true, true), "held: only the one");
	Check(!StepMirrorButton(s, true, false) && StepMirrorButton(s, true, true), "let go and pressed again: the next");
	StepMirrorButton(s, true, false);
	Check(!StepMirrorButton(s, false, true), "pressed on another tab: nothing");
	Check(!StepMirrorButton(s, true, true), "still held as the mirror is chosen: nothing");
	StepMirrorButton(s, true, false);
	// The touch's reset (the tab left) keeps what the button was.
	StepMirrorButton(s, false, true);
	MirrorTouchInput gone = On(0.08f);
	gone.shown = false;
	StepMirrorTouch(s, gone);
	Check(s.buttonWasDown && !StepMirrorButton(s, true, true), "the touch cleared with the tab left: the button's hold remembered");
}

GlassPlane Glass(float width, float height) {
	const NiPoint3 corners[4] = {NiPoint3{-0.5f * width, 0.0f, 0.5f * height}, NiPoint3{0.5f * width, 0.0f, 0.5f * height},
	                             NiPoint3{-0.5f * width, 0.0f, -0.5f * height},
	                             NiPoint3{0.5f * width, 0.0f, -0.5f * height}};
	return GlassPlaneOf(corners);
}

float Det(const NiMatrix33& m) {
	return m.data[0][0] * (m.data[1][1] * m.data[2][2] - m.data[1][2] * m.data[2][1]) -
	       m.data[0][1] * (m.data[1][0] * m.data[2][2] - m.data[1][2] * m.data[2][0]) +
	       m.data[0][2] * (m.data[1][0] * m.data[2][1] - m.data[1][1] * m.data[2][0]);
}

void TestBackLens() {
	std::printf("the back lens\n");
	const GlassPlane portrait = Glass(20.0f, 30.0f);  // the face seen from -y (normal right x up = x x z = -y)
	Check(portrait.valid && Near(portrait.normal.y, -1.0f), "the test glass faces -y");
	const MirrorCamera c = BackLensCameraFor(portrait);
	Check(c.view == MirrorView::Ok, "a camera for a glass");
	Check(Near(c.rotation.data[1][0], 1.0f) && Near(c.rotation.data[0][0], 0.0f), "it looks away from the face (+y)");
	Check(Near(c.rotation.data[2][1], 1.0f), "the glass's up is its up");
	Check(Near(c.rotation.data[0][2], 1.0f), "its right is the glass's right: no flip on the glass");
	Check(Near(Det(c.rotation), 1.0f), "a proper rotation: the triangles keep their winding");
	Check(Near(c.position.x, 0.0f) && Near(c.position.y, 0.0f) && Near(c.position.z, 0.0f), "in the glass's middle");
	const float half = math::Tan(0.5f * kBackLensLongSideDegrees * (math::kPi / 180.0f));
	Check(Near(c.top, half) && Near(c.bottom, -half), "portrait: the long side up and down, 65 degrees");
	Check(Near(c.right, half * 20.0f / 30.0f) && Near(c.left, -c.right), "the short side by the glass's shape, symmetric");
	Check(Near(c.nearUnits, kBackLensNearUnits), "the near plane a hand's width out");
	const MirrorCamera wide = BackLensCameraFor(Glass(30.0f, 20.0f));
	Check(Near(wide.right, half) && Near(wide.top, half * 20.0f / 30.0f), "landscape: the long side across");
	Check(BackLensCameraFor(GlassPlane{}).view == MirrorView::NoGlass, "no glass: no camera");

	const NiPoint3 corners[4] = {NiPoint3{-10.0f, 0.0f, 15.0f}, NiPoint3{10.0f, 0.0f, 15.0f}, NiPoint3{-10.0f, 0.0f, -15.0f},
	                             NiPoint3{10.0f, 0.0f, -15.0f}};
	const MirrorCamera mirror = MirrorCameraFor(portrait, corners, NiPoint3{0.0f, -40.0f, 0.0f});
	Check(mirror.view == MirrorView::Ok, "the eye in front: the mirror's camera");
	const MirrorCamera selfie = LensCameraFor(MirrorLens::Selfie, mirror, portrait);
	Check(Near(selfie.position.y, mirror.position.y) && Near(selfie.left, mirror.left), "the selfie lens is the mirror");
	const MirrorCamera back = LensCameraFor(MirrorLens::Back, mirror, portrait);
	Check(back.view == MirrorView::Ok && Near(back.position.y, 0.0f) && Near(back.rotation.data[1][0], 1.0f),
	      "the back lens: the back's camera");
	Check(Near(back.eyeDistance, mirror.eyeDistance) && Near(back.facing, mirror.facing), "with how the eye saw the glass");
	const MirrorCamera behind = MirrorCameraFor(portrait, corners, NiPoint3{0.0f, 40.0f, 0.0f});
	Check(LensCameraFor(MirrorLens::Back, behind, portrait).view == MirrorView::EyeBehind,
	      "the glass's back to the eyes: no picture on the back lens either");
}

void TestShutter() {
	std::printf("the shutter\n");
	Check(MirrorShadeLevelAt(-1.0f) == kMirrorShadeLevel, "no blink: the mirror's 90 percent");
	Check(MirrorShadeLevelAt(std::numeric_limits<float>::quiet_NaN()) == kMirrorShadeLevel, "not a number: no blink");
	Check(MirrorShadeLevelAt(0.0f) == 0 && MirrorShadeLevelAt(kMirrorBlinkDarkSeconds) == 0, "black at first");
	const std::uint32_t mid = MirrorShadeLevelAt(0.5f * (kMirrorBlinkDarkSeconds + kMirrorBlinkSeconds));
	Check(mid > 100 && mid < 130, "half way back at the middle of the rise");
	Check(MirrorShadeLevelAt(kMirrorBlinkSeconds) == kMirrorShadeLevel, "back at the end");
	Check(MirrorShadeColour(kMirrorShadeLevel) == 0xFFE6E6E6u, "the glass's tint as before");
	Check(MirrorShadeColour(0) == 0xFF000000u && MirrorShadeColour(999) == 0xFFFFFFFFu, "black, and clamped at white");
}

void TestPhoto() {
	std::printf("the photo\n");
	MirrorPictureSize picture;
	picture.width = 720;
	picture.height = 960;
	MirrorPhotoCrop whole = MirrorPhotoCropOf(picture, 0.0f);
	Check(whole.valid && whole.left == 0 && whole.top == 0 && whole.width == 720 && whole.height == 960,
	      "no margin: the whole picture");
	MirrorPhotoCrop cut = MirrorPhotoCropOf(picture, 0.1f);
	Check(cut.valid && cut.left == 60 && cut.top == 80 && cut.width == 600 && cut.height == 800,
	      "a tenth's margin: a twelfth off each side");
	Check(MirrorPhotoCropOf(picture, 0.7f).width == 720, "a margin that makes no sense: the whole picture");
	Check(!MirrorPhotoCropOf(MirrorPictureSize{}, 0.1f).valid, "no picture: no photo");

	char name[64];
	Check(MirrorPhotoName(name, sizeof(name), 2026, 12, 2, 14, 3, 11, 1) &&
	          std::strcmp(name, "OBVR Photo 2026-12-02 14-03-11.png") == 0,
	      "the name from the time");
	Check(MirrorPhotoName(name, sizeof(name), 2026, 12, 2, 14, 3, 11, 2) &&
	          std::strcmp(name, "OBVR Photo 2026-12-02 14-03-11 (2).png") == 0,
	      "a second photo in that second numbered");
	char tiny[8];
	Check(!MirrorPhotoName(tiny, sizeof(tiny), 2026, 12, 2, 14, 3, 11, 1), "too small a buffer: refused");
	Check(!MirrorPhotoName(nullptr, 0, 2026, 12, 2, 14, 3, 11, 1), "no buffer: refused");

	const std::uint32_t pixels[2] = {0x00112233u, 0xFFA0B0C0u};
	std::uint8_t rgb[6] = {};
	MirrorPhotoRowToRgb(pixels, 2, rgb);
	Check(rgb[0] == 0x11 && rgb[1] == 0x22 && rgb[2] == 0x33 && rgb[3] == 0xA0 && rgb[4] == 0xB0 && rgb[5] == 0xC0,
	      "the device's blue-green-red to the PNG's red-green-blue, the unused byte dropped");
	MirrorPhotoRowToRgb(pixels, 2, rgb, true);
	Check(rgb[0] == 0xA0 && rgb[1] == 0xB0 && rgb[2] == 0xC0 && rgb[3] == 0x11 && rgb[4] == 0x22 && rgb[5] == 0x33,
	      "mirrored: the row right to left, each pixel's colours as before");
	const std::uint32_t three[3] = {0x00010000u, 0x00020000u, 0x00030000u};
	std::uint8_t odd[9] = {};
	MirrorPhotoRowToRgb(three, 3, odd, true);
	Check(odd[0] == 3 && odd[3] == 2 && odd[6] == 1, "an odd width: the middle stays, the ends swap");
	Check(MirrorPhotoMirrored(MirrorLens::Selfie), "the selfie's photo is what the glass showed: flipped like the mirror");
	Check(!MirrorPhotoMirrored(MirrorLens::Back), "the back camera's photo as rendered, as its glass showed it");

	MirrorPhotoState s;
	Check(StepMirrorPhoto(s, false) == MirrorPhotoStep::None && !MirrorPhotoWantsPicture(s), "nothing asked: nothing");
	Check(AskMirrorPhoto(s) && MirrorPhotoWantsPicture(s), "a tap asks for the picture");
	Check(!AskMirrorPhoto(s), "a second tap while one is on its way is dropped");
	Check(StepMirrorPhoto(s, false) == MirrorPhotoStep::None && MirrorPhotoWantsPicture(s), "no picture yet: still asked");
	Check(StepMirrorPhoto(s, true) == MirrorPhotoStep::None && !MirrorPhotoWantsPicture(s), "copied: no more pictures");
	std::uint32_t frames = 1;
	MirrorPhotoStep step = MirrorPhotoStep::None;
	while ((step = StepMirrorPhoto(s, false)) == MirrorPhotoStep::None && frames < 10) {
		++frames;
	}
	Check(step == MirrorPhotoStep::Read && frames == kMirrorPhotoLagFrames, "read the lag's frames later");
	Check(s.phase == MirrorPhotoPhase::Idle && AskMirrorPhoto(s), "and the next photo may be asked");
	frames = 1;
	while ((step = StepMirrorPhoto(s, false)) == MirrorPhotoStep::None && frames < 1000) {
		++frames;
	}
	Check(step == MirrorPhotoStep::GiveUp && frames == kMirrorPhotoWaitFrames, "no picture for a while: given up");
	Check(s.phase == MirrorPhotoPhase::Idle, "and idle again");
}

}  // namespace

int main() {
	TestLens();
	TestTouch();
	TestButton();
	TestBackLens();
	TestShutter();
	TestPhoto();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
