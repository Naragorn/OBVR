#pragma once

#include <cstdio>

#include "core/Types.h"
#include "game/AlchemyPredict.h"
#include "render/TestPattern.h"
#include "ui/MenuCanvas.h"

namespace obvr::ui {

// The card over the mortar (docs/alchemy-bench-spec.md "The card"): the
// potion's name as the game would give it, its effect lines in the game's
// words with the effect's own icon, a "Poison" tag, the ground share as a
// thin bar while the pestle works; with nothing in common, a short line that
// says so. Painted into OBVR's own overlay (ui/CanvasOverlay.h) only when its
// content changes.
inline constexpr UInt32 kAlchemyCardWidth = 640;
inline constexpr UInt32 kAlchemyCardHeight = 320;
inline constexpr UInt32 kAlchemyCardLines = 5;
inline constexpr UInt32 kAlchemyCardIconSide = 32;

struct AlchemyCardView {
	char title[game::alchemy::kPotionNameSize] = {};
	char note[64] = {};  // the "nothing" line, or "+2 more" under five lines
	bool poison = false;
	bool nothing = false;
	UInt32 lines = 0;
	char line[kAlchemyCardLines][game::alchemy::kPotionLineSize] = {};
	bool hasIcon[kAlchemyCardLines] = {};
	render::Pixel icon[kAlchemyCardLines][kAlchemyCardIconSide * kAlchemyCardIconSide] = {};
	SInt32 groundSteps = -1;  // 0..20, -1 no bar (ui/AlchemyCardLogic.h GroundSteps)
};

// The words for the player (AGENTS.md "Words the player reads"): the
// prediction's own name and lines; with nothing shared, "Nothing yet" and
// what to do with one ingredient, "Nothing in common" with more. Icons are
// left to the caller. Pure.
inline void CardWordsFor(const game::alchemy::PotionText& p, UInt32 ingredients, AlchemyCardView& v) {
	v.poison = p.count > 0 && p.poison;
	v.nothing = p.count == 0;
	v.lines = 0;
	v.note[0] = '\0';
	if (v.nothing) {
		std::snprintf(v.title, sizeof(v.title), "%s", ingredients <= 1 ? "Nothing yet" : "Nothing in common");
		std::snprintf(v.note, sizeof(v.note), "%s",
		              ingredients <= 1 ? "Add another ingredient." : "These won't make a potion.");
		return;
	}
	std::snprintf(v.title, sizeof(v.title), "%s", p.name);
	v.lines = p.count < kAlchemyCardLines ? p.count : kAlchemyCardLines;
	for (UInt32 k = 0; k < v.lines; ++k) {
		std::snprintf(v.line[k], sizeof(v.line[k]), "%s", p.line[k]);
	}
	if (p.count > kAlchemyCardLines) {
		std::snprintf(v.note, sizeof(v.note), "+%u more", p.count - kAlchemyCardLines);
	}
}

// A 64-pixel icon (game/ItemIcons.h) to the card's 32: each pixel the mean of
// a 2x2 block, alpha too. Pure.
inline void ShrinkIcon(const render::Pixel* from64, render::Pixel* to32) {
	for (UInt32 y = 0; y < kAlchemyCardIconSide; ++y) {
		for (UInt32 x = 0; x < kAlchemyCardIconSide; ++x) {
			const render::Pixel* a = from64 + (y * 2) * 64 + x * 2;
			const render::Pixel* b = a + 64;
			render::Pixel& out = to32[y * kAlchemyCardIconSide + x];
			out.r = static_cast<UInt8>((a[0].r + a[1].r + b[0].r + b[1].r + 2) / 4);
			out.g = static_cast<UInt8>((a[0].g + a[1].g + b[0].g + b[1].g + 2) / 4);
			out.b = static_cast<UInt8>((a[0].b + a[1].b + b[0].b + b[1].b + 2) / 4);
			out.a = static_cast<UInt8>((a[0].a + a[1].a + b[0].a + b[1].a + 2) / 4);
		}
	}
}

void PaintAlchemyCard(Canvas& canvas, const AlchemyCardView& view);

// CanvasOverlay's painter signature: context is an AlchemyCardView.
void PaintAlchemyCardFor(Canvas& canvas, const void* view);

}  // namespace obvr::ui
