#pragma once

// "VR Options" and "VR Guide" in the game's Options menu (Nadi, 2026-11-16:
// the main menu's "VR" button moves under Options as "VR Guide", with "VR
// Options" for OBVR's own menu; in the game, under the pause menu's Options,
// "VR Options" alone). The main menu and the pause menu open the same Options
// menu (options_menu.xml, menu type 1015): Return, Gameplay, Video, Audio,
// Controls, and an Xbox "Downloads" button that is invisible on the PC.
// OBVR ships no Options menu of its own - a UI mod's would lose its own - so
// the buttons are tiles put into the loaded menu's frame ("options_background")
// by MenuQue's InsertXML (cs.uesp.net/wiki/InsertXML: "file|component", the
// console's '@' for the pipe; the file under Data\Menus\Prefabs), once for
// each Options menu the game builds.
// They stand under the menu's last row that is shown - Controls, or the
// Downloads row when another mod shows it (LINK makes it its "Mods" button,
// LINK.esp LINKMenu1015UpdateMenuFunctionScript) - so OBVR's never lie on
// another mod's; the frame is made taller by OBVR's own rows, added to what
// stands. The rows' places are OBVR's own layout (LayOutOptionsRows below).
// The engine hands a click to the Options menu, which knows no such button;
// OBVR notices it itself: the hands' click with the cursor on the tile
// (camera/hands/ControlsOut.cpp), or the mouse's button going down while the
// tile is the interface's active one.
// Pure: one step a frame over plain values, game/OptionsMenuVr.cpp carries it
// out. Covered by options_vr_buttons_test.

#include <cstring>

#include "core/Types.h"

namespace obvr::ui {

inline constexpr const char* kVrOptionsTile = "obvr_vr_options";
inline constexpr const char* kVrGuideTile = "obvr_vr_guide";
// The console's lines (a path's backslash doubled for the C string only).
inline constexpr const char* kVrOptionsInsertLine = "InsertXML \"OBVR\\options_vr_options.xml@options_background\" 1015";
inline constexpr const char* kVrGuideInsertLine = "InsertXML \"OBVR\\options_vr_guide.xml@options_background\" 1015";
// The Options menu's own Return: the guide runs in front of the main menu, not of the Options menu.
inline constexpr const char* kOptionsReturnLine = "ClickMenuButton \"options_background\\options_return_button\" 1015";
// A button's row in the menu (button_floating_2.xml: height 64).
inline constexpr float kOptionsButtonHeight = 64.0f;

enum class OptionsVrTile : UInt8 { None, Options, Guide };

inline OptionsVrTile OptionsVrTileOf(const char* tileName) {
	if (tileName == nullptr) {
		return OptionsVrTile::None;
	}
	if (std::strcmp(tileName, kVrOptionsTile) == 0) {
		return OptionsVrTile::Options;
	}
	return std::strcmp(tileName, kVrGuideTile) == 0 ? OptionsVrTile::Guide : OptionsVrTile::None;
}

struct OptionsVrState {
	UInt32 seenFor = 0;     // the Options menu's tile that was looked at (0: none): asked into, or refused
	bool inserted = false;  // the buttons were asked into it
	bool mouseWas = false;
};

struct OptionsVrInput {
	UInt32 optionsTile = 0;     // the loaded Options menu's tile, 0 without one (or with the buttons switched off)
	bool frameFound = false;    // its frame and its Controls button are there by the game's names
	bool optionsOnTop = false;  // the Options menu is the menu on top
	bool fromMainMenu = false;  // the main menu is loaded under it
	bool guideShowing = false;  // the start guide is up already
	bool settingsOpen = false;  // OBVR's own menu is up
	bool mouseDown = false;     // the mouse's left button, the game in front
	OptionsVrTile pointerOn = OptionsVrTile::None;    // the interface's active tile
	OptionsVrTile handClickOn = OptionsVrTile::None;  // a hand's click went out with the cursor on it
};

struct OptionsVrStep {
	bool insertOptions = false;  // ask MenuQue to put "VR Options" into the menu now
	bool insertGuide = false;    // and "VR Guide"
	bool foreignLayout = false;  // this menu is not laid out as the game's: nothing put in (said once a menu)
	bool openSettings = false;   // VR Options clicked: OBVR's menu
	bool startGuide = false;     // VR Guide clicked: the menu's Return, then the start guide
};

inline OptionsVrStep StepOptionsVrButtons(OptionsVrState& s, const OptionsVrInput& in) {
	OptionsVrStep step;
	const bool mouseEdge = in.mouseDown && !s.mouseWas;
	s.mouseWas = in.mouseDown;
	if (in.optionsTile == 0) {
		s.seenFor = 0;  // the menu is gone: the next one gets its own buttons
		s.inserted = false;
		return step;
	}
	if (in.optionsTile != s.seenFor) {
		s.seenFor = in.optionsTile;
		s.inserted = in.frameFound;
		if (!in.frameFound) {
			step.foreignLayout = true;
			return step;
		}
		step.insertOptions = true;
		step.insertGuide = in.fromMainMenu;
		return step;  // nothing to click before they are there
	}
	if (!s.inserted || !in.optionsOnTop || in.settingsOpen) {
		return step;
	}
	const OptionsVrTile clicked =
		in.handClickOn != OptionsVrTile::None ? in.handClickOn : (mouseEdge ? in.pointerOn : OptionsVrTile::None);
	step.openSettings = clicked == OptionsVrTile::Options;
	step.startGuide = clicked == OptionsVrTile::Guide && in.fromMainMenu && !in.guideShowing;
	return step;
}

// --- When the rows come in -----------------------------------------------
//
// OBVR sees an Options menu only after its first frame was drawn (the frame's
// end, render/StageHost.cpp). The rows were asked for through the next
// frame's console queue, put in by it, laid out at that frame's end: the
// menu's second frame drew the taller frame with VR Options at its prefab's
// place - on another mod's row (LINK's "Mods") - and its text off its middle,
// for the game knows a new text's width only once it has been drawn (the
// prefab, button_floating_2.xml, centres the text by that width). Measured
// 2026-11-30 (options-first-frames.txt, the 2D layer frame by frame;
// docs/flicker-inventory.md OB-7). So: put in at once, hidden, on the frame
// the menu is first seen; the frame's height, the rows' places and the rows
// themselves together on the next; the menu changes once, from its third
// frame. Its first frame stays the game's own - drawn before OBVR sees it.
struct OptionsRowsState {
	UInt32 revealFor = 0;  // the menu whose rows came in hidden on the frame before
};

enum class OptionsRowsStep : UInt8 {
	Nothing,      // no rows of OBVR's in this menu
	PutInHidden,  // run the insert now, the rows hidden; nothing else changes this frame
	Reveal,       // the frame's height, the rows' places, the rows shown - all now
	KeepPlaced,   // the rows stand: keep them where the layout wants them
};

// One frame. `menuTile`: the Options menu's tile (0: none); `insertNow`: the
// buttons' step asks for the rows this frame; `inserted`: they are in it.
inline OptionsRowsStep StepOptionsRows(OptionsRowsState& r, UInt32 menuTile, bool insertNow, bool inserted) {
	if (insertNow) {
		r.revealFor = menuTile;
		return OptionsRowsStep::PutInHidden;
	}
	const bool reveal = r.revealFor != 0 && r.revealFor == menuTile;
	r.revealFor = 0;  // revealed now, or that menu went before it could be
	if (reveal) {
		return OptionsRowsStep::Reveal;
	}
	return inserted && menuTile != 0 ? OptionsRowsStep::KeepPlaced : OptionsRowsStep::Nothing;
}

// The frame's height (its user1) written at the reveal: the height as it
// stands on that frame, a row taller for each of OBVR's rows. Read on the
// reveal's frame, never at the insert a frame before: another mod's update
// script may make the frame taller in between (LINK: its "Mods" row, +64),
// and a height taken at the insert and written at the reveal drops that row
// from the frame - the layout, which ends the rows over the frame's end,
// then pushed the game's rows a row up, Return from the pause menu's 62 to
// -2, under its "Paused" line (OBVR.log 2026-12-01: "its frame 400 -> 464
// high" at the insert, "the game's rows from -2" at the reveal). Written once
// a menu, added to what stands, so another mod's own row stays whether it
// comes before OBVR's or after.
inline float OptionsFrameHeight(float standing, UInt32 ownRows) {
	return standing + kOptionsButtonHeight * static_cast<float>(ownRows);
}

// --- Where the rows stand -------------------------------------------------
//
// Making the frame taller moves the game's rows: their top is the menu's own
// formula, (the frame's height - five rows) / 2, so every 64 units of height
// push them 32 down, and a value another mod wrote into a row is lost when
// the formula runs again (measured 2026-11-16, options-vr-sweep
// 20261116-152150: with LINK and OBVR's two rows the game's rows stood from
// 84, OBVR's first row on LINK's "Mods"; LINK alone, 20261116-152405: the
// frame 424, the rows from 20 - 20 under the last, as the game's own 360 and
// five rows have it). So OBVR lays the rows out itself, each frame the menu
// is up, and writes only what is off: the rows that are shown, in the game's
// order, end the same distance over the frame's end as before OBVR's came;
// OBVR's follow the last of them.

inline constexpr UInt32 kOptionsGameRows = 6;  // Return, Gameplay, Video, Audio, Controls, Downloads
inline constexpr const char* const kOptionsGameRowTiles[kOptionsGameRows] = {
	"options_return_button", "options_gameplay_button", "options_video_button",
	"options_audio_button",  "options_controls_button", "options_downloads_button"};
inline constexpr float kOptionsDefaultMargin = 20.0f;  // the game's: 360 high, five rows from 20

struct OptionsRows {
	float frameHeight = 0.0f;  // the frame's user1 as it stands
	float y[kOptionsGameRows] = {};
	bool visible[kOptionsGameRows] = {};
	UInt32 ownRows = 0;  // OBVR's rows in the menu: 1 (VR Options) or 2 (and VR Guide)
};

struct OptionsLayout {
	float y[kOptionsGameRows] = {};  // a hidden row's: as it was
	float ownY[2] = {};
};

// A row's visible trait: the menus' true is 2 and false 1; a row without the
// trait is shown; a string (LINK's script writes "&true;") counts by its text.
inline bool OptionsRowShown(bool hasTrait, float number, const char* text) {
	if (!hasTrait) {
		return true;
	}
	if (text != nullptr) {
		return std::strcmp(text, "&true;") == 0 || std::strcmp(text, "2") == 0;
	}
	return number == 2.0f;
}

// The space under the last row shown, read before OBVR's rows come: what the
// layout keeps. The game's 20 when the rows make no sense against the frame.
inline float OptionsBottomMargin(const OptionsRows& rows) {
	float bottom = -1.0f;
	for (UInt32 i = 0; i < kOptionsGameRows; ++i) {
		if (rows.visible[i] && rows.y[i] + kOptionsButtonHeight > bottom) {
			bottom = rows.y[i] + kOptionsButtonHeight;
		}
	}
	const float margin = rows.frameHeight - bottom;
	return bottom >= 0.0f && margin >= 0.0f && margin <= 2.0f * kOptionsButtonHeight ? margin : kOptionsDefaultMargin;
}

inline OptionsLayout LayOutOptionsRows(const OptionsRows& rows, float bottomMargin) {
	OptionsLayout layout;
	UInt32 shown = 0;
	for (UInt32 i = 0; i < kOptionsGameRows; ++i) {
		shown += rows.visible[i] ? 1u : 0u;
	}
	float at = rows.frameHeight - bottomMargin - kOptionsButtonHeight * static_cast<float>(shown + rows.ownRows);
	for (UInt32 i = 0; i < kOptionsGameRows; ++i) {
		layout.y[i] = rows.y[i];
		if (rows.visible[i]) {
			layout.y[i] = at;
			at += kOptionsButtonHeight;
		}
	}
	for (UInt32 i = 0; i < 2 && i < rows.ownRows; ++i) {
		layout.ownY[i] = at;
		at += kOptionsButtonHeight;
	}
	return layout;
}

}  // namespace obvr::ui
