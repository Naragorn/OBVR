#include "ui/AlchemyCardPainter.h"

#include "ui/MenuFont.h"

namespace obvr::ui {
namespace {

constexpr render::Pixel Colour(UInt8 r, UInt8 g, UInt8 b, UInt8 a) {
	return SwapRedAndBlue(render::Pixel{r, g, b, a});
}

// The enemy bars' and the quick menu's gold edge on the holster sign's quiet
// plate; the name in gold, the lines in white, a poison's name in a sick green.
constexpr render::Pixel kClear = render::Pixel{0, 0, 0, 0};
constexpr render::Pixel kPlate = Colour(12, 10, 8, 170);
constexpr render::Pixel kGold = Colour(222, 190, 140, 220);
constexpr render::Pixel kTitle = Colour(236, 210, 160, 255);
constexpr render::Pixel kPoison = Colour(150, 210, 110, 255);
constexpr render::Pixel kText = Colour(240, 236, 228, 255);
constexpr render::Pixel kNote = Colour(200, 190, 176, 255);
constexpr render::Pixel kBarBed = Colour(60, 50, 40, 200);
constexpr render::Pixel kBar = Colour(222, 190, 140, 235);

constexpr SInt32 kMargin = 14;
constexpr SInt32 kTitleScale = 4;
constexpr SInt32 kLineScale = 2;
constexpr SInt32 kLinePitch = 40;
constexpr SInt32 kBarHeight = 10;
constexpr SInt32 kGap = 12;

SInt32 ScaleToFit(const char* text, SInt32 width, SInt32 largest) {
	SInt32 scale = largest;
	while (scale > 1 && static_cast<SInt32>(TextWidth(text)) * scale > width) {
		--scale;
	}
	return scale;
}

// The content's height: the title, the lines (or the note), the bar.
SInt32 ContentHeight(const AlchemyCardView& v) {
	SInt32 h = kMargin + static_cast<SInt32>(kGlyphHeight) * kTitleScale + kGap;
	h += static_cast<SInt32>(v.lines) * kLinePitch;
	h += v.note[0] != '\0' ? static_cast<SInt32>(kGlyphHeight) * kLineScale + kGap : 0;
	h += v.groundSteps >= 0 ? kBarHeight + kGap : 0;
	return h + kMargin - kGap;
}

}  // namespace

// Bottom-aligned: the card's lower edge stays where it is whatever it says,
// so a change of content never moves what the player is reading from.
void PaintAlchemyCard(Canvas& canvas, const AlchemyCardView& v) {
	canvas.Fill(kClear);
	const SInt32 w = static_cast<SInt32>(canvas.Width());
	const SInt32 h = static_cast<SInt32>(canvas.Height());
	const SInt32 content = ContentHeight(v) < h ? ContentHeight(v) : h;
	SInt32 y = h - content;
	canvas.FillRect(0, y, w, content, kPlate);
	canvas.DrawFrame(0, y, w, content, 2, kGold);
	y += kMargin;
	const SInt32 inner = w - 2 * kMargin;
	const char* tag = v.poison ? "Poison" : "";
	const SInt32 tagWidth = v.poison ? static_cast<SInt32>(TextWidth(tag)) * kLineScale + kGap : 0;
	const SInt32 titleScale = ScaleToFit(v.title, inner - tagWidth, kTitleScale);
	canvas.DrawText(kMargin, y + (kTitleScale - titleScale) * static_cast<SInt32>(kGlyphHeight), v.title, titleScale,
	                v.poison ? kPoison : kTitle);
	if (v.poison) {
		canvas.DrawText(w - kMargin - tagWidth + kGap, y + (kTitleScale - kLineScale) * static_cast<SInt32>(kGlyphHeight),
		                tag, kLineScale, kPoison);
	}
	y += static_cast<SInt32>(kGlyphHeight) * kTitleScale + kGap;
	const SInt32 textX = kMargin + static_cast<SInt32>(kAlchemyCardIconSide) + 10;
	for (UInt32 k = 0; k < v.lines && k < kAlchemyCardLines; ++k) {
		if (v.hasIcon[k]) {
			canvas.BlendImage(kMargin, y + (kLinePitch - static_cast<SInt32>(kAlchemyCardIconSide)) / 2, v.icon[k],
			                  kAlchemyCardIconSide, kAlchemyCardIconSide);
		}
		const SInt32 scale = ScaleToFit(v.line[k], w - kMargin - textX, kLineScale);
		canvas.DrawText(textX, y + (kLinePitch - static_cast<SInt32>(kGlyphHeight) * scale) / 2, v.line[k], scale,
		                kText);
		y += kLinePitch;
	}
	if (v.note[0] != '\0') {
		const SInt32 scale = ScaleToFit(v.note, inner, kLineScale);
		canvas.DrawText(v.nothing ? kMargin : textX, y, v.note, scale, kNote);
		y += static_cast<SInt32>(kGlyphHeight) * kLineScale + kGap;
	}
	if (v.groundSteps >= 0) {
		canvas.FillRect(kMargin, y, inner, kBarHeight, kBarBed);
		canvas.FillRect(kMargin, y, inner * (v.groundSteps > 20 ? 20 : v.groundSteps) / 20, kBarHeight, kBar);
	}
}

void PaintAlchemyCardFor(Canvas& canvas, const void* view) {
	PaintAlchemyCard(canvas, *static_cast<const AlchemyCardView*>(view));
}

}  // namespace obvr::ui
