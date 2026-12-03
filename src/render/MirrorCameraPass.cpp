#include "render/MirrorCameraPass.h"

#include "core/Log.h"
#include "game/GameSound.h"
#include "platform/Win32Min.h"
#include "render/HeadsetRenderer.h"
#include "render/MirrorPhoto.h"

namespace obvr::render {
namespace {

double SecondsSince(long long ticks) {
	static const long long perSecond = ReadPerformanceFrequency();
	return perSecond > 0 ? static_cast<double>(ReadPerformanceCounter() - ticks) / static_cast<double>(perSecond) : 0.0;
}

}  // namespace

void CountMirrorGesture(MirrorCameraState& c, vr::MirrorGesture gesture) {
	if (gesture == vr::MirrorGesture::Shot) {
		c.shots.fetch_add(1);
	} else if (gesture == vr::MirrorGesture::Flip) {
		c.flips.fetch_add(1);
	}
}

void ShadeMirrorGlass(MirrorCameraState& c, HeadsetRenderer& renderer) {
	float seconds = -1.0f;
	if (c.blinkTicks != 0) {
		seconds = static_cast<float>(SecondsSince(c.blinkTicks));
		c.blinkTicks = seconds < vr::kMirrorBlinkSeconds ? c.blinkTicks : 0;
	}
	const UInt32 colour = vr::MirrorShadeColour(vr::MirrorShadeLevelAt(seconds));
	if (colour != c.shade) {
		renderer.SetMirrorShade(colour);
		c.shade = colour;
	}
}

bool TakeMirrorGestures(MirrorCameraState& c, bool pageUp) {
	const UInt32 flips = c.flips.exchange(0);
	const UInt32 shots = c.shots.exchange(0);
	if (!pageUp) {
		return false;
	}
	const bool turned = flips % 2 == 1;
	if (turned) {
		c.lens = vr::StepMirrorLens(c.lens, vr::MirrorGesture::Flip);
		OBVR_LOG("Mirror: the camera turned to the %s", vr::MirrorLensName(c.lens));
	}
	bool asked = false;
	if (shots > 0 && !MirrorPhotoBusy() && vr::AskMirrorPhoto(c.photo)) {
		asked = true;
		const bool snapped = game::PlayPluginWave(vr::kMirrorShutterWave);
		OBVR_LOG("Mirror: a photo asked (%s) - the next picture at full size%s", vr::MirrorLensName(c.lens),
		         snapped ? "" : "; the shutter's sound could not be played (OBVR_Sounds\\shutter.wav missing?)");
	} else if (shots > 0) {
		OBVR_LOG("Mirror: a shutter press while a photo is on its way - not taken");
	}
	if (vr::MirrorBlinkStarts(turned, asked)) {
		c.blinkTicks = ReadPerformanceCounter();
	}
	return turned;
}

void StepMirrorCameraPhoto(MirrorCameraState& c, const MirrorPhotoSource* picture, float margin) {
	bool copied = false;
	if (vr::MirrorPhotoWantsPicture(c.photo) && picture != nullptr) {
		copied = CopyMirrorPhoto(picture->device, picture->surface, picture->side, picture->format,
		                         vr::MirrorPhotoCropOf(picture->size, margin), vr::MirrorLensName(c.lens),
		                         vr::MirrorPhotoMirrored(c.lens));
		if (!copied) {
			c.photo = vr::MirrorPhotoState{};
			return;
		}
	}
	switch (vr::StepMirrorPhoto(c.photo, copied)) {
	case vr::MirrorPhotoStep::Read:
		ReadMirrorPhoto();
		break;
	case vr::MirrorPhotoStep::GiveUp:
		DropMirrorPhoto();
		OBVR_LOG("Mirror: no photo - the glass was not seen for %u frames after the tap", vr::kMirrorPhotoWaitFrames);
		break;
	case vr::MirrorPhotoStep::None:
		break;
	}
}

void ForgetMirrorCameraPhoto(MirrorCameraState& c) {
	DropMirrorPhoto();
	c.photo = vr::MirrorPhotoState{};
}

}  // namespace obvr::render
