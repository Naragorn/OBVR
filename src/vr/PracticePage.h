#pragma once

#include "vr/InventoryPractice.h"
#include "vr/MenuPlace.h"

namespace obvr::vr {

inline constexpr UInt32 kPracticeWidth = 448;
inline constexpr UInt32 kPracticeHeight = 480;

struct PracticePage {
	bool visible = false;
	float width = 0;
	openvr::HmdMatrix34 pose{};
	openvr::VRTextureBounds bounds{};
};

// The guide has no world pass. Use the same palm placement and centre-out
// crop as the in-world tablet, expressed in the room for the overlay.
inline PracticePage PlacePracticePage(const InventoryPractice& s, const HandModeFrame& f, const HandSettings& settings) {
	PracticePage page;
	if ((s.step != PracticeStep::Pull && s.step != PracticeStep::Open) || !f.headValid || !f.left.valid || !f.right.valid)
		return page;
	const bool vertical = settings.tablet.unroll == TabletUnroll::Vertical;
	TabletPlace size;
	size.width = settings.tablet.widthMetres;
	size.height = size.width * kPracticeHeight / kPracticeWidth;
	const auto place = PlaceBetweenHands(size, f, settings);
	if (!place.valid) return page;
	const UiRect face{0, 0, kPracticeWidth, kPracticeHeight, true};
	const float share = s.scroll.amount < kRollShare ? kRollShare : s.scroll.amount;
	const auto crop = RectOnTablet(place, face, face, face, kPracticeWidth, kPracticeHeight, share, vertical);
	if (!crop.valid) return page;
	page.bounds = {crop.u[0], crop.v[0], crop.u[3], crop.v[3]};
	page.width = place.width * (page.bounds.uMax - page.bounds.uMin);
	const auto quad = QuadOnHand(f.left, place.transform, place.width, place.height, true);
	const NiPoint3 axes[] = {quad.right, quad.up, Cross(quad.right, quad.up), quad.centre};
	for (int i = 0; i < 4; ++i) {
		page.pose.m[0][i] = axes[i].x;
		page.pose.m[1][i] = axes[i].y;
		page.pose.m[2][i] = axes[i].z;
	}
	page.visible = true;
	return page;
}

}  // namespace obvr::vr
