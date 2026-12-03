#pragma once

// The camera's page on the Mirror tab, out of the hand mode's frame
// (docs/mirror-spec.md 20.6): its buttons and count as the tablet's pieces,
// and what it did this frame - a photo or the lens to the camera's pass
// (render::NoteMirrorGesture), the self-timer's tick, and the log's lines.
// The decisions are vr/MirrorCameraUi.h's; this is the frame work around them,
// kept out of camera/hands/ControlsOut.cpp.

#include "render/TabletQuad.h"
#include "vr/HandMode.h"
#include "vr/TabletLogic.h"
#include "vr/TabletTouch.h"

namespace obvr::camera::hands {

// The buttons and the count over `glass` (the layer's pixels), into the
// quad's camera pieces (render::kTabletMirrorCameraPieces on), laid as the
// page's other pieces are (vr::RectOnTablet).
void MirrorCameraPieces(render::TabletQuadFrame& quad, const vr::TabletPlace& place, const vr::UiRect& crop,
                        const vr::UiRect& glass, float share, bool upright, const vr::MirrorCameraReport& camera);

// What the log has said: the buttons' place (once, then at each hand-script
// mark) and how many touches are left to say.
struct MirrorCameraOutState {
	bool placeSaid = false;
	UInt32 touchLines = 200;
};

// This frame's report (hand.tabletTouch.camera): the photo and the lens to the
// camera's pass, the self-timer's tick played, the buttons, the timer, its
// count and the touches said; with the mirror page up and the tablet open
// (`share` 1), where the buttons are on `t`'s face.
void SayMirrorCamera(MirrorCameraOutState& state, const vr::HandModeResult& hand, const vr::TabletFrame& t,
                     float share);

}  // namespace obvr::camera::hands
