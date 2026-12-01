#pragma once

// The tablet's menus as the game has them this frame
// (docs/inventory-tablet-spec.md, 4.1 and 4.2): whether the menus that are up
// are the tablet's, and the rectangle of the interface's picture they take -
// the shown page of the F1-F4 menus with whatever is raised over it - read
// from the menus' own tiles, so a UI mod's layout is followed and none is
// assumed. The decisions are vr/TabletLogic.h's; this reads.

#include "core/Types.h"
#include "render/MenuModelFit.h"
#include "vr/TabletBoxes.h"
#include "vr/TabletFigureSteady.h"
#include "vr/TabletFigureWatch.h"
#include "vr/TabletLogic.h"
#include "vr/TabletPageHold.h"

namespace obvr::game {

// A box moved onto the page's middle (vr::TabletBoxMoves): its menu, the root
// tile shifted, the place the game had (to put back when the box is no longer
// on the page) and the one written.
struct TabletMovedBox {
	UInt32 menuId = 0;
	const void* root = nullptr;
	float originalX = 0.0f;
	float originalY = 0.0f;
	float writtenX = 0.0f;
	float writtenY = 0.0f;
};

// What a menu episode remembers of the tablet: the last page and crop
// logged, so a change is said once.
struct TabletMenuState {
	UInt32 loggedPage = 0;
	bool loggedBookScroll = false;  // the look of the book read alone, as last said
	UInt8 loggedBookOver = 0;       // a book over the pages as last said: 0 none, 1 a book, 2 a letter
	SInt32 loggedCrop[4] = {};
	UInt32 loggedPopups = 0;
	bool loggedMissing = false;
	bool figureSeen = false;  // the figure joined this frame's crop
	// The item info (MagicPopup) beside the page as last said, and the lines left to say it.
	bool itemInfoSeen = false;
	UInt32 itemInfoLines = 12;
	// The same for the page's own info box (the stats menu's, vr::PagePopupTileId).
	bool ownInfoSeen = false;
	UInt32 ownInfoLines = 12;
	// The boxes on the page (vr/TabletBoxes.h): the boxes the game was moved
	// to draw on the page's middle, the lines left to say a move, and whether
	// a box that could not be moved was said.
	TabletMovedBox moved[vr::kTabletPopupsMost];
	UInt32 movedCount = 0;
	UInt32 movedLines = 12;
	bool unmovableSaid = false;
	// The figure's rectangle as last read (game/MenuFigure.h), and how many
	// frames ago; 0 reads it on the next frame.
	render::FigureRect figure;
	bool figureRead = false;
	UInt32 figureAge = 0;
	// That rectangle in HUD units as read, and the one kept steady for the tablet (vr/TabletFigureSteady.h).
	vr::UiRect figureAsRead;
	vr::FigureSteadyState figureSteady;
	// What moved under the figure frame to frame (vr/TabletFigureWatch.h), said once in 90 frames when something did.
	vr::FigureWatchState figureWatch;
	// The read's cost between two hand-script marks (said at the mark).
	double costSeconds = 0.0;
	double worstSeconds = 0.0;
	UInt32 costFrames = 0;
	// The last page read, held through a frame or a few with none read under
	// the F1-F4 pages (vr/TabletPageHold.h), and each hold's end said.
	vr::PageHoldState pageHold;
	vr::TabletFrame lastPage;
	UInt32 holdLines = 12;
	// For a box moved onto the page before the 2D pass (MoveBoxesBeforePass):
	// whether the last read wanted the tablet, the last page's paper in HUD
	// units (while it may be held), and those moves said.
	bool wantedLast = false;
	vr::UiRect lastPaperUnits;
	UInt32 beforePassLines = 12;
};

// What the hand mode is told (vr::TabletFrame's `up`, `paper` and `crop`, in
// the layer's pixels): nothing unless `wanted`, the game is in menu mode,
// the menu stack is the tablet's (vr::TabletMenusUp) and the shown page's
// rectangle could be read. `layerPixelsWidth` by `layerPixelsHeight` is what
// the interface draws into. Read every frame the menus are up - the page
// changes with a tab, a popup comes and goes; logged at each change.
// `inScene` and `mode`: the tablet drawn into the eyes, and where the figure
// is on it ([Tablet] Figure: vr::SetFigurePage, vr::SetFigureTab); the
// overlay's cut holds it where the game draws it, unless it is off. `mirror`:
// [Tablet] Mirror - the tabs over the page (vr::TabsFor, vr::SetTabs) end in
// the Mirror tab, in every figure mode drawn into the eyes.
// `mark`: a hand-script mark this frame - the read's cost since the last is
// said. With the boxes on the page (vr::BoxesOnPage) a box that waits for an
// answer is moved by the game onto the page's middle - its menu's root tile
// shifted, and put back when the box is no longer on the page. A frame with
// none of the four pages read keeps the last one for a moment
// (vr/TabletPageHold.h; `dt` the frame's seconds).
vr::TabletFrame ReadTabletMenus(TabletMenuState& state, bool wanted, float layerPixelsWidth,
                                float layerPixelsHeight, bool inScene, vr::TabletFigure mode, bool mirror,
                                bool mark = false, float dt = 0.0f);

// A box that waits for an answer, new over the tablet's page, moved onto the
// page's middle at the 2D pass's entry - before the pass draws it the first
// time (vr::MoveBoxAtPassEntry; docs/flicker-inventory.md TAB-6): onto the
// paper as read there and then - in the frame the menus open too - or, with
// none read there while the last page may be held (vr/TabletPageHold.h), as
// last read. Nothing while the tablet was not wanted at the last read or the
// boxes stay where the game draws them; Present's read does the rest as before.
void MoveBoxesBeforePass(TabletMenuState& state, float layerPixelsWidth, float layerPixelsHeight, bool inScene,
                         vr::TabletFigure mode);

}  // namespace obvr::game
