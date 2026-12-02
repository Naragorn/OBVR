#pragma once

// A scripted hand kept on the tablet's page (`right page <x> <y> <off>`,
// test/HandScript.h): the page in tracking space from the face the hand mode
// placed last frame, and the controller put so that its tapping tip stands on
// the place asked. The page's place in the holding hand comes from the drawn
// hand's model and six settings (docs/inventory-tablet-spec.md 21, 24.4), so a
// scenario that aims with fixed controller places misses once either changes;
// this takes the place from the game instead. The tip is the controller's
// ([Hands] PokeTipForward along the beam), so a scenario pins
// `[Tablet] DrawnFinger=0`. Pure; covered by hand_script_test.

#include "test/HandScript.h"
#include "vr/HandInput.h"
#include "vr/HandMode.h"
#include "vr/HudTileTree.h"
#include "vr/MenuPlace.h"
#include "vr/Quaternion.h"

namespace obvr::test {

// The page on the tablet's face: `face` the quad the hand mode points at
// (vr::QuadOnHand), `crop` the layer's pixels it shows and `paper` the page's
// rectangle among them (vr::TabletFrame), `tipLocal` the tapping tip in its
// controller's frame. Not valid without a face or a page on it.
inline ScriptPage ScriptPageOf(const vr::MenuQuad& face, const vr::UiRect& crop, const vr::UiRect& paper,
                               const NiPoint3& tipLocal) {
	ScriptPage page;
	const float cropWidth = crop.right - crop.left;
	const float cropHeight = crop.bottom - crop.top;
	if (!face.valid || !paper.valid || !(cropWidth > 0.0f) || !(cropHeight > 0.0f) || !(face.width > 0.0f) ||
	    !(face.height > 0.0f) || !(paper.right > paper.left) || !(paper.bottom > paper.top)) {
		return page;
	}
	const float u = (paper.left - crop.left) / cropWidth;
	const float v = (paper.top - crop.top) / cropHeight;
	page.valid = true;
	page.right = face.right;
	page.down = face.up * -1.0f;
	page.normal = vr::Cross(face.right, face.up);
	page.topLeft = face.centre + face.right * ((u - 0.5f) * face.width) + face.up * ((0.5f - v) * face.height);
	page.width = (paper.right - paper.left) / cropWidth * face.width;
	page.height = (paper.bottom - paper.top) / cropHeight * face.height;
	page.tipLocal = tipLocal;
	return page;
}

// The page of the frame the hand mode just placed: the face as PlaceMenu laid
// it (always as the left controller's place), and the tapping hand's tip as
// TapTip carries it along its beam. Not valid with no tablet up.
inline ScriptPage ScriptPageFor(const vr::HandModeResult& hand, const vr::HandModeFrame& frame,
                                const vr::HandSettings& settings) {
	const vr::MenuQuad face =
		vr::QuadOnHand(frame.left, hand.menuTransform, hand.tabletWidth, hand.tabletHeight, hand.menuOnTablet);
	const NiPoint3 beam = vr::LaserDirectionLocal(
		settings.laserPitchDegrees, vr::LaserYawFor(hand.tabletHolderRight, frame.rolesSwapped, settings.laserYawDegrees));
	return ScriptPageOf(face, frame.tablet.crop, frame.tablet.paper, beam * settings.pokeTipForward);
}

// A place on the page: x and y shares of it from its top left, off metres
// before its face.
inline NiPoint3 ScriptPagePoint(const ScriptPage& page, float x, float y, float off) {
	return page.topLeft + page.right * (x * page.width) + page.down * (y * page.height) + page.normal * off;
}

// The hand a script keeps on the page, moved so that its tip is on the place
// asked; as it was without the command or without a page. True when moved.
inline bool PutTipOnPage(vr::HandPose& pose, const ScriptHand& hand, const ScriptPage& page) {
	if (!hand.onPage || !page.valid || !pose.valid) {
		return false;
	}
	pose.position = ScriptPagePoint(page, hand.page.x, hand.page.y, hand.page.z) - vr::Rotate(pose.orientation, page.tipLocal);
	return true;
}

// A hand sent to the page with no page there for this many frames in a row is
// said once (a WARNING a scenario rejects): a frame or two without the face -
// the page turning - are not.
inline constexpr UInt32 kScriptPageLostFrames = 30;

inline bool StepScriptPageLost(UInt32& frames, bool wanted, bool valid) {
	frames = wanted && !valid ? frames + 1 : 0;
	return frames == kScriptPageLostFrames;
}

}  // namespace obvr::test
