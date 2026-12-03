#pragma once

// The tablet's camera beside the mirror's pass (docs/mirror-spec.md 20): the
// lens, the gestures the hand mode hands in, the shutter's blink on the glass
// and the photo's frames. The decisions are vr/MirrorCameraLogic.h's; this is
// the frame work around them, kept out of render/MirrorGlassPass.cpp, which
// calls it from RunMirrorGlassPass.

#include <atomic>

#include "core/Types.h"
#include "vr/MirrorCameraLogic.h"

namespace obvr::render {

class HeadsetRenderer;

struct MirrorCameraState {
	// The lens, the photo on its way, the shutter's blink (0: none) and the
	// shade last handed to the glass.
	vr::MirrorLens lens = vr::MirrorLens::Selfie;
	vr::MirrorPhotoState photo;
	long long blinkTicks = 0;
	UInt32 shade = 0;
	// The gestures the hand mode handed in since the last pass (NoteMirrorGesture):
	// counted, so none is lost between two passes and none taken twice.
	std::atomic<UInt32> shots{0};
	std::atomic<UInt32> flips{0};
};

// A gesture from the hand mode, counted for the next pass.
void CountMirrorGesture(MirrorCameraState& c, vr::MirrorGesture gesture);

// The glass's shade this frame: the shutter's blink while it runs, else the
// mirror's 90 percent; handed to the glass only when it changes.
void ShadeMirrorGlass(MirrorCameraState& c, HeadsetRenderer& renderer);

// The swipes and taps since the last pass, taken with the page up (dropped
// with it down). An odd count of swipes turns the lens; a tap asks for a photo
// unless one is still on its way, with the shutter's snap. Both blink the glass.
// True when the lens turned: the caller darkens the glass (no picture of the
// old lens shown the wrong way round) and starts the budget and the trace over.
bool TakeMirrorGestures(MirrorCameraState& c, bool pageUp);

// This frame's picture as the pass left it in the first texture.
struct MirrorPhotoSource {
	void* device = nullptr;
	void* surface = nullptr;
	UInt32 side = 0;
	UInt32 format = 0;
	vr::MirrorPictureSize size;
};

// The photo's frame (vr::StepMirrorPhoto): `picture` copied out when a photo
// was asked (none: no picture this frame), a copy due read, a photo whose
// glass was not seen for a while given up. `margin`: the steadied glass's,
// cut off the picture (the selfie lens only; the back lens has none).
void StepMirrorCameraPhoto(MirrorCameraState& c, const MirrorPhotoSource* picture, float margin);

// The photo on its way let go (the mirror switched off).
void ForgetMirrorCameraPhoto(MirrorCameraState& c);

}  // namespace obvr::render
