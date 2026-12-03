#include "camera/hands/MirrorCameraOut.h"

#include "core/Log.h"
#include "game/GameSound.h"
#include "render/MirrorGlassPass.h"
#include "test/HandScriptRuntime.h"
#include "vr/MirrorCameraLogic.h"
#include "vr/MirrorCameraUi.h"
#include "vr/MirrorPage.h"

namespace obvr::camera::hands {
namespace {

// Where the buttons are on the face, the first time the page is up and at a
// hand-script mark: what a scenario's finger is put by (the face's right and
// up, centimetres from the glass's middle), and the glass's own size and place.
void SayButtonsPlace(MirrorCameraOutState& state, const vr::UiRect& crop, const vr::UiRect& glass, float perMetre) {
	const bool mark = test::HandScriptMarkedThisFrame();
	if (state.placeSaid && !mark) {
		return;  // said: nothing more to work out this frame
	}
	const vr::MirrorCameraLayout l = vr::MirrorCameraLayoutOf(glass, perMetre);
	if (!l.valid) {
		return;
	}
	state.placeSaid = true;
	const float midX = 0.5f * (glass.left + glass.right);
	const float midY = 0.5f * (glass.top + glass.bottom);
	const auto right = [&](float x) { return static_cast<double>(100.0f * (x - midX) / perMetre); };
	const auto up = [&](float y) { return static_cast<double>(100.0f * (midY - y) / perMetre); };
	OBVR_LOG("Mirror: the camera's buttons on a glass %.1f x %.1f cm, its middle %.1f %.1f cm (right, up) from the face's "
	         "middle; from the glass's middle the shutter at %.1f %.1f cm, the lens at %.1f %.1f, the self-timer at %.1f "
	         "%.1f; %.1f and %.1f cm across%s",
	         static_cast<double>(100.0f * (glass.right - glass.left) / perMetre),
	         static_cast<double>(100.0f * (glass.bottom - glass.top) / perMetre),
	         static_cast<double>(100.0f * (midX - 0.5f * (crop.left + crop.right)) / perMetre),
	         static_cast<double>(100.0f * (0.5f * (crop.top + crop.bottom) - midY) / perMetre), right(l.shutter.x),
	         up(l.shutter.y), right(l.lens.x), up(l.lens.y), right(l.timer.x), up(l.timer.y),
	         static_cast<double>(200.0f * l.shutter.r / perMetre), static_cast<double>(200.0f * l.lens.r / perMetre),
	         mark ? " (at the mark)" : "");
}

}  // namespace

void MirrorCameraPieces(render::TabletQuadFrame& quad, const vr::TabletPlace& place, const vr::UiRect& crop,
                        const vr::UiRect& glass, float share, bool upright, const vr::MirrorCameraReport& camera) {
	const float perMetre = place.width > 0.0f ? (crop.right - crop.left) / place.width : 0.0f;
	vr::MirrorCameraPiece pieces[vr::kMirrorCameraPieceCount];
	vr::MirrorCameraPiecesOf(vr::MirrorCameraLayoutOf(glass, perMetre), camera, pieces);
	for (UInt32 i = 0; i < vr::kMirrorCameraPieceCount; ++i) {
		if (!pieces[i].valid) {
			continue;
		}
		const vr::TabletCorners corners =
			vr::RectOnTablet(place, crop, pieces[i].rect, pieces[i].source, static_cast<float>(vr::kMirrorIconsWidth),
			                 static_cast<float>(vr::kMirrorIconsHeight), share, upright);
		render::TabletQuadPiece& piece = quad.pieces[render::kTabletMirrorCameraPieces + i];
		piece.valid = corners.valid;
		piece.textured = false;
		piece.camera = true;
		piece.colour = pieces[i].colour;
		for (int c = 0; c < 4; ++c) {
			piece.corners[c] = corners.at[c];
			piece.u[c] = corners.u[c];
			piece.v[c] = corners.v[c];
		}
	}
}

void SayMirrorCamera(MirrorCameraOutState& state, const vr::HandModeResult& hand, const vr::TabletFrame& t,
                     float share) {
	const vr::MirrorCameraReport& camera = hand.tabletTouch.camera;
	if (hand.menuOnTablet && hand.tabletTab == vr::TabletTab::Mirror && share >= 1.0f && hand.tabletWidth > 0.0f) {
		SayButtonsPlace(state, t.crop, vr::MirrorPageOf(t.paper).glass, (t.crop.right - t.crop.left) / hand.tabletWidth);
	}
	if (camera.touchBegan && state.touchLines > 0) {
		--state.touchLines;
		OBVR_LOG("Mirror: a touch on the glass at %.1f %.1f cm (right, up) from the face's middle - %s",
		         static_cast<double>(100.0f * camera.touchX), static_cast<double>(-100.0f * camera.touchY),
		         camera.touchButton == vr::MirrorButton::None ? "on no button" : vr::MirrorButtonName(camera.touchButton));
	}
	if (camera.pressed != vr::MirrorButton::None) {
		OBVR_LOG("Mirror: the %s button pressed", vr::MirrorButtonName(camera.pressed));
	}
	if (camera.timerChanged) {
		OBVR_LOG("Mirror: the self-timer %s", camera.timerOn ? "on - a shutter press counts 3 seconds" : "off");
	}
	if (camera.cancelled) {
		OBVR_LOG("Mirror: the self-timer's count stopped - no photo");
	}
	if (camera.tick) {
		const bool ticked = game::PlayPluginWave(vr::kMirrorTickWave);
		OBVR_LOG("Mirror: the self-timer counts %u%s", static_cast<unsigned>(camera.digit),
		         ticked ? "" : " (its tick could not be played: OBVR_Sounds\\timer-tick.wav missing?)");
	}
	// The lens first: a photo of the same frame is the new lens's.
	if (camera.flip) {
		render::NoteMirrorGesture(vr::MirrorGesture::Flip);
	}
	if (camera.shot) {
		render::NoteMirrorGesture(vr::MirrorGesture::Shot);
	}
}

}  // namespace obvr::camera::hands
