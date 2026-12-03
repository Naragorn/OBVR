#pragma once

// The Mirror tab as a tablet's camera (docs/mirror-spec.md 20; Nadi,
// 2026-12-02: "selfie mode und camera mode am inventory mirror tab ...
// screenshots von dem was der mirror sieht und wenn ich einmal hoch oder
// runter swipe dreht er sich ... wie auf einem echten tablet mit kamera").
//
// - Two lenses. The selfie lens is the mirror as it was (stages 1 to 5): the
//   world reflected in the glass, flipped as a front camera's preview is. The
//   back lens is a camera on the tablet's back looking away from the player:
//   one picture from the glass's middle with a phone's field of view, shown
//   on the glass the right way round, the same for both eyes (a screen has no
//   depth), and so one world render a frame, not two.
// - The finger on the glass: a tap takes a photo; a swipe up or down turns the
//   camera to the other lens, once per touch, the moment it passes
//   kMirrorFlipMetres - as a camera app turns while the finger is still down.
//   A touch held longer than kMirrorShotSeconds, or moved past the slop and
//   let go without a swipe, does nothing.
// - The camera's buttons drawn on the glass (vr/MirrorCameraUi.h, 2026-12-03):
//   a touch that goes down on one does that button's thing when it is let go
//   over it - the shutter a photo, the lens a turn, the timer its toggle.
// - The A button on either controller takes a photo too (Nadi, 2026-12-02:
//   "lass uns auch per button auslösen ... mit A buttons auf einem der beiden
//   controller"), on the press; on the Mirror tab the left A drops nothing
//   from the inventory underneath.
// - A taken photo snaps: OBVR's own shutter sound (kMirrorShutterWave).
// - The photo is the picture the lens rendered, the steadied margin cut off,
//   saved as the glass shows it (Nadi, 2026-12-02: "selfies sollen so wie in
//   WhatsApp sein, also so wie man es im Moment auf der selfie cam sieht ist
//   das foto"): a selfie as in the mirror (the mirror camera's raw render is
//   the right way round, as others see the player; the glass flips it, and
//   so does the photo - MirrorPhotoMirrored), the back lens as shown.
// - The shutter: the glass blinks dark and comes back, as a phone's screen
//   does; a turn of the camera blinks the same.
//
// Pure; covered by mirror_camera_test. The touch is read in vr/MenuPlace.h
// (StepFingerOnTarget), the lens and the photo in render/MirrorGlassPass.cpp,
// the photo's file in render/MirrorPhoto.cpp.

#include <cstdint>
#include <cstdio>

#include "core/MathFns.h"
#include "vr/MirrorGlassLogic.h"
#include "vr/TabletTouch.h"

namespace obvr::vr {

// ------------------------------------------------------------------ lenses

enum class MirrorLens : std::uint8_t { Selfie, Back };

inline MirrorLens StepMirrorLens(MirrorLens lens, MirrorGesture gesture) {
	if (gesture != MirrorGesture::Flip) {
		return lens;
	}
	return lens == MirrorLens::Selfie ? MirrorLens::Back : MirrorLens::Selfie;
}

inline const char* MirrorLensName(MirrorLens lens) { return lens == MirrorLens::Back ? "back camera" : "selfie"; }

// ------------------------------------------------------------ the touch

inline constexpr float kMirrorFlipMetres = 0.04f;   // up or down this far: the other lens (a page turn's swipe)
inline constexpr float kMirrorShotSeconds = 1.0f;   // a tap no longer than this takes the photo

// What the finger does on the mirror's glass this frame.
struct MirrorTouchInput {
	bool shown = false;      // the Mirror tab is chosen and no popup is over it
	bool fingerOut = false;  // the index out, the trigger let go (vr::FingerPokes)
	bool onGlass = false;    // the tip's foot inside the glass's rectangle
	float depth = 0.0f;      // metres in front of the face (negative: through it)
	float glassX = 0.0f;     // metres on the face from its centre, to the right
	float glassY = 0.0f;     // and down
	float dtSeconds = 0.0f;
	MirrorButton under = MirrorButton::None;  // the camera's button under the tip (vr::MirrorButtonAt)
};

// What a press of the camera's button does (vr/MirrorCameraUi.h).
inline MirrorGesture MirrorButtonGesture(MirrorButton b) {
	return b == MirrorButton::Shutter ? MirrorGesture::Shot
	       : b == MirrorButton::Lens  ? MirrorGesture::Flip
	       : b == MirrorButton::Timer ? MirrorGesture::Timer
	                                  : MirrorGesture::None;
}

// A touch that went down on a button, let go: the button's gesture if it
// ended on the glass's face (lifted or pulled back) with the finger still over
// that button and not swiped - however long it was held, as a phone's button.
inline MirrorGesture ReleaseMirrorButton(const MirrorTouchState& s, bool released) {
	return released && s.onButton ? MirrorButtonGesture(s.button) : MirrorGesture::None;
}

// One touch at a time: down, then a shot on the release, a flip on the
// swipe, or nothing - or, gone down on one of the camera's buttons, that
// button's gesture on the release. The contact (where a touch begins and
// ends) is the tablet's own (vr::StepTabletContact), so the glass feels as
// the page does.
inline MirrorGesture StepMirrorTouch(MirrorTouchState& s, const MirrorTouchInput& in,
                                     const TabletContactLimits& limits = TabletContactLimits{}) {
	if (!in.shown) {
		// The A's hold outlives the touch (StepMirrorButton), the self-timer the page.
		const bool button = s.buttonWasDown;
		const MirrorCameraUiState ui = s.ui;
		s = MirrorTouchState{};
		s.buttonWasDown = button;
		s.ui = ui;
		return MirrorGesture::None;
	}
	const bool still = s.phase == MirrorTouchPhase::Down && s.travel < kTabletTouchStillMetres;
	const bool moving = s.phase == MirrorTouchPhase::Swiped ||
	                    (s.phase == MirrorTouchPhase::Down && s.travel >= kTabletTouchSlopMetres);
	const TabletContact contact =
		StepTabletContact(s.contact, in.fingerOut, in.onGlass, in.depth, moving, limits, still);
	switch (s.phase) {
	case MirrorTouchPhase::Idle:
		if (contact.touching) {
			s.phase = MirrorTouchPhase::Down;
			s.startX = in.glassX;
			s.startY = in.glassY;
			s.travel = 0.0f;
			s.seconds = 0.0f;
			s.button = in.under;
			s.onButton = in.under != MirrorButton::None;
			s.began = true;
		}
		return MirrorGesture::None;
	case MirrorTouchPhase::Down: {
		const float dx = in.glassX - s.startX;
		const float dy = in.glassY - s.startY;
		const float ax = dx < 0.0f ? -dx : dx;
		const float ay = dy < 0.0f ? -dy : dy;
		if (contact.touching) {
			s.travel = ax > s.travel ? ax : s.travel;
			s.travel = ay > s.travel ? ay : s.travel;
			s.seconds += in.dtSeconds > 0.0f ? in.dtSeconds : 0.0f;
			// Once off its button, the press stays off it (slid off: nothing).
			s.onButton = s.onButton && in.under == s.button;
			if (ay >= kMirrorFlipMetres && ay > ax) {
				s.phase = MirrorTouchPhase::Swiped;
				s.button = MirrorButton::None;  // a swipe, whatever it began on
				s.onButton = false;
				return MirrorGesture::Flip;
			}
			return MirrorGesture::None;
		}
		// Let go: a tap where it went down, if it ended on the glass's face
		// (lifted or pulled back) - not off its edge, the finger curled, or
		// pushed far through. Gone down on a button: that button's press.
		const bool released = contact.end == TabletContactEnd::Lifted || contact.end == TabletContactEnd::PulledBack;
		const bool tap = released && s.travel < kTabletTouchSlopMetres && s.seconds <= kMirrorShotSeconds;
		const MirrorGesture gesture =
			s.button != MirrorButton::None ? ReleaseMirrorButton(s, released) : tap ? MirrorGesture::Shot : MirrorGesture::None;
		s.phase = MirrorTouchPhase::Idle;
		s.onButton = false;
		return gesture;
	}
	case MirrorTouchPhase::Swiped:
		if (!contact.touching) {
			s.phase = MirrorTouchPhase::Idle;
		}
		return MirrorGesture::None;
	}
	return MirrorGesture::None;
}

// The camera's button a finger is down on and still over (the button drawn
// pressed); None without one.
inline MirrorButton MirrorHeldButton(const MirrorTouchState& s) {
	return s.phase == MirrorTouchPhase::Down && s.onButton ? s.button : MirrorButton::None;
}

// The A button as the shutter: `aDown` - an A on either controller is down -
// stepped every frame a menu is up, `shown` as the touch's. A photo on the
// press with the mirror shown; a button already down when the Mirror tab is
// chosen takes nothing until it is let go.
inline bool StepMirrorButton(MirrorTouchState& s, bool shown, bool aDown) {
	const bool pressed = aDown && !s.buttonWasDown;
	s.buttonWasDown = aDown;
	return shown && pressed;
}

// OBVR's own shutter sound, under Data/OBSE/Plugins (assets/sounds/shutter.wav,
// made by tools/make-shutter-sound.py; game::PlayPluginWave).
inline constexpr const char* kMirrorShutterWave = "OBVR_Sounds\\shutter.wav";
// The self-timer's tick, once a second while it counts (vr/MirrorCameraUi.h),
// made by the same script.
inline constexpr const char* kMirrorTickWave = "OBVR_Sounds\\timer-tick.wav";

// ---------------------------------------------------------- the back lens

// A phone's main camera: about 65 degrees across its long side (a 26 mm lens
// on a full frame's equivalent) [G: no game measure]. The near plane a hand's
// width out: nearer than that the depth's precision suffers and the holding
// hand would fill the picture.
inline constexpr float kBackLensLongSideDegrees = 65.0f;
inline constexpr float kBackLensNearUnits = 10.0f;  // 14 cm at 70 units a metre

// The camera on the glass's back: in the glass's middle, looking away from
// the face (against its normal), the glass's up its up, its right
// (forward x up) the glass's right - so the picture needs no flip. A
// symmetric frustum with the glass's shape, its long side
// kBackLensLongSideDegrees wide. No camera without a glass.
inline MirrorCamera BackLensCameraFor(const GlassPlane& glass) {
	MirrorCamera m;
	if (!glass.valid || !(glass.width > 0.0f) || !(glass.height > 0.0f)) {
		return m;
	}
	const NiPoint3 forward = glass.normal * -1.0f;
	const NiPoint3 up = glass.up;
	m.position = glass.centre;
	m.rotation = MirrorColumns(forward, up, MirrorCross(forward, up));
	const float half = math::Tan(0.5f * kBackLensLongSideDegrees * (math::kPi / 180.0f));
	const bool wide = glass.width >= glass.height;
	const float across = wide ? half : half * glass.width / glass.height;
	const float upward = wide ? half * glass.height / glass.width : half;
	m.left = -across;
	m.right = across;
	m.bottom = -upward;
	m.top = upward;
	m.nearUnits = kBackLensNearUnits;
	m.facing = 1.0f;
	m.view = MirrorView::Ok;
	return m;
}

// The camera a frame renders through: the selfie lens's (the mirror's camera
// for the eye, as it was) or, with the back lens, the back's - but only while
// the eyes see the glass's face (the mirror's camera says so: Ok), so a
// screen turned away stays dark as the mirror's glass does.
inline MirrorCamera LensCameraFor(MirrorLens lens, const MirrorCamera& mirror, const GlassPlane& glass) {
	if (lens != MirrorLens::Back || mirror.view != MirrorView::Ok) {
		return mirror;
	}
	MirrorCamera back = BackLensCameraFor(glass);
	back.eyeDistance = mirror.eyeDistance;
	back.facing = mirror.facing;
	return back;
}

// ------------------------------------------------------------ the shutter

// The glass's shade under the picture: 230 of 255, a real mirror's 90 percent
// (the glass's tint in render/TabletQuad.h, m_glassShade). After a shot or a turn of the
// camera it drops to black and comes back over kMirrorBlinkSeconds, the first
// kMirrorBlinkDarkSeconds of it black.
inline constexpr std::uint32_t kMirrorShadeLevel = 0xE6;
inline constexpr float kMirrorBlinkSeconds = 0.25f;
inline constexpr float kMirrorBlinkDarkSeconds = 0.06f;

// The grey level, 0 to kMirrorShadeLevel, `seconds` after the blink began
// (none running: a negative number or not a number).
inline std::uint32_t MirrorShadeLevelAt(float seconds) {
	if (!(seconds >= 0.0f) || seconds >= kMirrorBlinkSeconds) {
		return kMirrorShadeLevel;
	}
	if (seconds <= kMirrorBlinkDarkSeconds) {
		return 0;
	}
	const float share = (seconds - kMirrorBlinkDarkSeconds) / (kMirrorBlinkSeconds - kMirrorBlinkDarkSeconds);
	return static_cast<std::uint32_t>(share * static_cast<float>(kMirrorShadeLevel) + 0.5f);
}

// Whether this pass starts the blink (again): a photo asked or the lens
// turned - in the middle of a blink too, so a lens turned during a photo's
// blink goes dark again at once and the old lens's picture is never shown the
// wrong way round. The shutter's buttons on the glass do not blink: they are
// the tablet's pieces, not the picture (vr/MirrorCameraUi.h).
inline bool MirrorBlinkStarts(bool turned, bool photoAsked) { return turned || photoAsked; }

// The colour the glass's vertices take: opaque, the level in all three.
inline std::uint32_t MirrorShadeColour(std::uint32_t level) {
	level = level > 0xFF ? 0xFF : level;
	return 0xFF000000u | (level << 16) | (level << 8) | level;
}

// ------------------------------------------------------------- the photo

// The part of the rendered picture that is the glass: the picture covers the
// steadied glass grown by `margin` on each side (vr/MirrorSteadyLogic.h), so
// its middle 1 / (1 + 2 margin). Pixels from the picture's top left; nothing
// for a picture of no size.
struct MirrorPhotoCrop {
	bool valid = false;
	std::uint32_t left = 0;
	std::uint32_t top = 0;
	std::uint32_t width = 0;
	std::uint32_t height = 0;
};

inline MirrorPhotoCrop MirrorPhotoCropOf(MirrorPictureSize picture, float margin) {
	MirrorPhotoCrop c;
	if (picture.width == 0 || picture.height == 0) {
		return c;
	}
	const float m = margin > 0.0f && margin < 0.5f ? margin : 0.0f;
	const float edge = m / (1.0f + 2.0f * m);
	c.left = static_cast<std::uint32_t>(edge * static_cast<float>(picture.width) + 0.5f);
	c.top = static_cast<std::uint32_t>(edge * static_cast<float>(picture.height) + 0.5f);
	c.width = picture.width - 2u * c.left;
	c.height = picture.height - 2u * c.top;
	c.valid = c.width > 0 && c.height > 0 && c.left < picture.width && c.top < picture.height;
	return c;
}

// The photo's file name: "OBVR Photo 2026-12-02 14-03-11.png", and " (2)"
// and on for a second photo in the same second. False when it does not fit.
inline bool MirrorPhotoName(char* out, std::size_t size, int year, int month, int day, int hour, int minute,
                            int second, unsigned index) {
	if (out == nullptr || size == 0) {
		return false;
	}
	const int n = index <= 1
	                  ? std::snprintf(out, size, "OBVR Photo %04d-%02d-%02d %02d-%02d-%02d.png", year, month, day, hour,
	                                  minute, second)
	                  : std::snprintf(out, size, "OBVR Photo %04d-%02d-%02d %02d-%02d-%02d (%u).png", year, month, day,
	                                  hour, minute, second, index);
	return n > 0 && static_cast<std::size_t>(n) < size;
}

// Whether a lens's photo is flipped left to right from its rendered picture:
// the selfie's, so the photo is what the glass showed (the glass flips the
// mirror camera's picture, vr::GlassTexCoords); the back lens's is shown and
// saved as rendered.
inline bool MirrorPhotoMirrored(MirrorLens lens) { return lens == MirrorLens::Selfie; }

// One row of the picture as the device keeps it (X8R8G8B8 or A8R8G8B8: blue,
// green, red, unused in memory) to a PNG's red, green, blue; `mirrored`: the
// row written right to left.
inline void MirrorPhotoRowToRgb(const std::uint32_t* source, std::uint32_t width, std::uint8_t* rgb,
                                bool mirrored = false) {
	for (std::uint32_t x = 0; x < width; ++x) {
		const std::uint32_t p = source[mirrored ? width - 1 - x : x];
		rgb[3 * x + 0] = static_cast<std::uint8_t>(p >> 16);
		rgb[3 * x + 1] = static_cast<std::uint8_t>(p >> 8);
		rgb[3 * x + 2] = static_cast<std::uint8_t>(p);
	}
}

// The photo's way through the frames (render/MirrorPhoto.cpp): asked by a
// tap; taken at the next frame whose pass copied a picture, rendered at the
// texture's full size for it (TakeThisFrame); the copy read back
// kMirrorPhotoLagFrames later, when the GPU has long finished it, so the
// frame that reads it does not wait; given up after kMirrorPhotoWaitFrames
// without a picture (the glass out of view, turned away, a load).
inline constexpr std::uint32_t kMirrorPhotoLagFrames = 2;
inline constexpr std::uint32_t kMirrorPhotoWaitFrames = 90;

enum class MirrorPhotoPhase : std::uint8_t { Idle, Asked, Copied };

struct MirrorPhotoState {
	MirrorPhotoPhase phase = MirrorPhotoPhase::Idle;
	std::uint32_t frames = 0;  // since asked, or since copied
};

// A tap: asked, unless a photo is still on its way (one at a time; the tap
// is dropped).
inline bool AskMirrorPhoto(MirrorPhotoState& s) {
	if (s.phase != MirrorPhotoPhase::Idle) {
		return false;
	}
	s.phase = MirrorPhotoPhase::Asked;
	s.frames = 0;
	return true;
}

// Whether this frame's pass renders at full size and copies its picture out.
inline bool MirrorPhotoWantsPicture(const MirrorPhotoState& s) { return s.phase == MirrorPhotoPhase::Asked; }

enum class MirrorPhotoStep : std::uint8_t { None, Read, GiveUp };

// Once a frame with the page up: `copied` - this frame's pass put the photo's
// picture on its way. Read: the copy is due to be read now.
inline MirrorPhotoStep StepMirrorPhoto(MirrorPhotoState& s, bool copied) {
	switch (s.phase) {
	case MirrorPhotoPhase::Idle:
		return MirrorPhotoStep::None;
	case MirrorPhotoPhase::Asked:
		if (copied) {
			s.phase = MirrorPhotoPhase::Copied;
			s.frames = 0;
			return MirrorPhotoStep::None;
		}
		if (++s.frames >= kMirrorPhotoWaitFrames) {
			s = MirrorPhotoState{};
			return MirrorPhotoStep::GiveUp;
		}
		return MirrorPhotoStep::None;
	case MirrorPhotoPhase::Copied:
		if (++s.frames >= kMirrorPhotoLagFrames) {
			s = MirrorPhotoState{};
			return MirrorPhotoStep::Read;
		}
		return MirrorPhotoStep::None;
	}
	return MirrorPhotoStep::None;
}

}  // namespace obvr::vr
