#pragma once

// A book held in the hand, read with A (docs/inventory-tablet-spec.md
// section 36; Nadi, 2026-11-29: "wenn ich bÃ¼cher einfach so in die hand
// nehme dann a drÃ¼cken kann und Ã¼ber dem buch kommt die bÃ¼cher lese
// ansicht", and "schriftrollen auch!!"). Pure; covered by held_book_read_test.
//
// A book, a note, a letter or a magic scroll the engine's grab holds
// (player+0x578) in one hand: that hand's A opens the game's book menu for
// that very reference, and it stays in the hand while it is read:
// - A plain book, note or letter is opened by its own activation, as the
//   player's activate control calls it (TESObjectREFR::Activate 0x004DD260
//   with (player, 0, 0, 1)): its OnActivate script runs, a skill book
//   teaches, the combat refusal is the game's. The BOOK's activation
//   (0x004B5720) takes it instead of reading it when it is a magic scroll or
//   the player's byte +0x10C is set; neither is let through to it.
// - A magic scroll (the scroll flag and an enchantment) is opened by the
//   function that activation calls to read, 0x0057B740(book, ref), straight:
//   its activation would take it. Nothing is cast or used up - that function
//   only builds the menu. In combat the game's own refusal is repeated (its
//   message, sCanNotReadBook), as the activation would.
// - Under the book menu the grab is kept while that hand's hold stays closed:
//   the book does not drop.
// - Take: the book menu's Take (id 32) is caught for the held book (a hook on
//   the menu's click); the menu closes as Exit does, the grab lets go, and
//   once the engine has let go the book is taken as Take takes it. The hand
//   then grabs nothing until its hold opens.
//
// The hands are roles (vr::AssignHandRoles): 0 the off hand, 1 the weapon
// hand - left-handed the controllers behind them swap, the logic does not.
// One engine grab: one hand at a time holds a book.

#include "core/Types.h"

namespace obvr::vr {

enum class HeldReadPhase : UInt8 { Idle, Opening, Reading, TakeOwed, AwaitOpen };

// How the menu is opened.
enum class HeldReadOpen : UInt8 { None, Activate, BookMenu };

// Why the holding hand's A on a held thing opened nothing.
enum class HeldReadRefusal : UInt8 { None, NotAllowed, MenuUp, NotABook, NoTakeGuard, InCombat, GameWouldTake };

struct HeldReadInput {
	bool allowed = false;     // Full VR running, the player in the world
	bool menuUp = false;      // a game menu is up this frame (the frame's own reading)
	bool bookMenuUp = false;  // the book menu is in the menu stack
	bool aDown[2] = {false, false};  // each role's A: 0 the off hand, 1 the weapon hand
	UInt32 heldRef = 0;       // what the engine's grab holds, 0 nothing
	bool holdLeft = false;    // the role that holds it is the off hand
	bool holdClosed = false;  // and that hand's hold is still closed
	bool isBook = false;      // heldRef's base form is a BOOK
	bool enchanted = false;   // a magic scroll: the scroll flag and an enchantment
	bool inCombat = false;    // the player is in combat
	bool gameWouldTake = false;  // the player's +0x10C: the book's activation would take it
	bool takeGuard = false;   // the book menu's Take is caught (the click hook is in)
	bool takeClicked = false; // Take was pressed for the held book since the last frame
	float dt = 0.0f;
};

struct HeldReadLimits {
	// The book menu this soon after the A, or the opening is given up (a book's
	// own script may answer its activation without the menu).
	float openWaitSeconds = 1.0f;
	// After Take, the engine this soon lets go of the grab, or nothing is taken.
	float releaseWaitSeconds = 1.0f;
};

struct HeldReadState {
	HeldReadPhase phase = HeldReadPhase::Idle;
	UInt32 ref = 0;      // the book being read
	bool left = false;   // the role holding it
	float waited = 0.0f;
	bool aWas[2] = {false, false};
	signed char withheld = -1;  // the role whose A opened it, while that A stays down; -1 none
	bool lostSaid = false;
	UInt32 frames = 0;   // frames since the A that opened it
};

struct HeldReadVerdict {
	bool pressed = false;   // the holding hand's A went down on a held thing this frame
	HeldReadRefusal refused = HeldReadRefusal::None;  // with pressed: why nothing opened
	HeldReadOpen open = HeldReadOpen::None;           // open the menu now, this way
	bool combatMessage = false;  // show the game's "cannot read during combat"
	bool withholdA = false;  // that A is this feature's while it stays down: no activate from it
	bool keepGrab = false;   // keep the grab held under the menu
	bool keepLeft = false;   // the role it is kept for
	bool dropGrab = false;   // the grab let go whatever the grip says
	bool reading = false;    // opening or reading: the page goes to the holding hand
	bool readRight = false;  // which: the weapon role
	UInt32 take = 0;         // take this reference into the inventory now
	// For the log, once each.
	bool menuSeen = false;   // the book menu came
	bool closed = false;     // the menus closed again, the book still held as before
	bool gaveUp = false;     // no book menu came
	bool lostHold = false;   // the hold opened or the engine let go while reading
	bool takeOwed = false;   // Take pressed: the grab lets go first
	bool takeGaveUp = false; // the engine kept holding it: nothing taken
	UInt32 frames = 0;       // frames since the A
};

// Why the holding hand's A opens nothing; None when it opens. In this order:
// the world first, then what is held, then the guard Take needs, then the
// game's own rules (combat; a book its activation would take).
inline HeldReadRefusal HeldReadRefusalOf(const HeldReadInput& in) {
	if (!in.allowed) {
		return HeldReadRefusal::NotAllowed;
	}
	if (in.menuUp) {
		return HeldReadRefusal::MenuUp;
	}
	if (!in.isBook) {
		return HeldReadRefusal::NotABook;
	}
	if (!in.takeGuard) {
		return HeldReadRefusal::NoTakeGuard;
	}
	if (in.inCombat) {
		return HeldReadRefusal::InCombat;
	}
	if (!in.enchanted && in.gameWouldTake) {
		return HeldReadRefusal::GameWouldTake;
	}
	return HeldReadRefusal::None;
}

// A magic scroll's activation takes it: the book menu straight. Anything else
// a BOOK is read by its own activation.
inline HeldReadOpen HeldReadOpenFor(bool enchanted) {
	return enchanted ? HeldReadOpen::BookMenu : HeldReadOpen::Activate;
}

namespace held_read_detail {

inline void Reset(HeldReadState& s) {
	s.phase = HeldReadPhase::Idle;
	s.ref = 0;
	s.waited = 0.0f;
	s.lostSaid = false;
}

// Idle: the holding hand's A going down on a held thing.
inline void StepIdle(HeldReadState& s, const HeldReadInput& in, const bool (&rising)[2], HeldReadVerdict& v) {
	const int hand = in.holdLeft ? 0 : 1;
	// Nothing held, or the hold already open (the engine lets go a frame or
	// two after the grip): the A is not this feature's.
	if (in.heldRef == 0 || !in.holdClosed || !rising[hand]) {
		return;
	}
	v.pressed = true;
	v.refused = HeldReadRefusalOf(in);
	if (v.refused == HeldReadRefusal::InCombat) {
		// The game's own answer to reading in combat: its message, nothing
		// opened - the press is this feature's, as it would be the book's.
		v.combatMessage = true;
		s.withheld = static_cast<signed char>(hand);
		return;
	}
	if (v.refused != HeldReadRefusal::None) {
		return;  // the A does what it did before
	}
	v.open = HeldReadOpenFor(in.enchanted);
	s.phase = HeldReadPhase::Opening;
	s.ref = in.heldRef;
	s.left = in.holdLeft;
	s.waited = 0.0f;
	s.lostSaid = false;
	s.frames = 0;
	s.withheld = static_cast<signed char>(hand);
}

// Opening and reading: the grab kept while that hand's hold stays closed on it.
inline void KeepWhileRead(HeldReadState& s, const HeldReadInput& in, HeldReadVerdict& v) {
	const bool held = in.heldRef == s.ref && in.holdClosed;
	v.keepGrab = held;
	v.keepLeft = s.left;
	v.reading = true;
	v.readRight = !s.left;
	if (!held && !s.lostSaid) {
		s.lostSaid = true;
		v.lostHold = true;
	}
}

}  // namespace held_read_detail

// One frame. The A edges are this function's own (aWas); `in.menuUp` must be
// the same reading of the frame the grab's own step uses, so the frame the
// menus are gone the grip's ordinary hold takes over with no frame between.
inline HeldReadVerdict StepHeldRead(HeldReadState& s, const HeldReadInput& in,
                                    const HeldReadLimits& l = HeldReadLimits{}) {
	using namespace held_read_detail;
	HeldReadVerdict v;
	const float dt = in.dt > 0.0f && in.dt < 0.25f ? in.dt : 0.0f;
	const bool rising[2] = {in.aDown[0] && !s.aWas[0], in.aDown[1] && !s.aWas[1]};
	s.aWas[0] = in.aDown[0];
	s.aWas[1] = in.aDown[1];
	if (s.phase != HeldReadPhase::Idle) {
		++s.frames;
	}
	switch (s.phase) {
	case HeldReadPhase::Idle:
		StepIdle(s, in, rising, v);
		if (s.phase == HeldReadPhase::Opening) {
			KeepWhileRead(s, in, v);
		}
		break;
	case HeldReadPhase::Opening:
		if (in.menuUp && in.bookMenuUp) {
			s.phase = HeldReadPhase::Reading;
			v.menuSeen = true;
			KeepWhileRead(s, in, v);
			break;
		}
		s.waited += dt;
		if (s.waited >= l.openWaitSeconds) {
			v.gaveUp = true;
			Reset(s);
			break;
		}
		KeepWhileRead(s, in, v);
		break;
	case HeldReadPhase::Reading:
		if (in.takeClicked) {
			s.phase = HeldReadPhase::TakeOwed;
			s.waited = 0.0f;
			v.takeOwed = true;
			v.dropGrab = true;
			break;
		}
		if (!in.menuUp) {
			v.closed = true;
			Reset(s);
			break;
		}
		KeepWhileRead(s, in, v);
		break;
	case HeldReadPhase::TakeOwed:
		v.dropGrab = true;
		if (in.heldRef != s.ref) {
			v.take = s.ref;
			s.phase = HeldReadPhase::AwaitOpen;
			break;
		}
		s.waited += dt;
		if (s.waited >= l.releaseWaitSeconds) {
			v.takeGaveUp = true;
			s.phase = HeldReadPhase::AwaitOpen;
		}
		break;
	case HeldReadPhase::AwaitOpen:
		// Taken (or given up): the hand grabs nothing more until its hold opens.
		if (!in.holdClosed) {
			Reset(s);
		} else {
			v.dropGrab = true;
		}
		break;
	}
	if (s.withheld >= 0 && !in.aDown[s.withheld]) {
		s.withheld = -1;
	}
	v.withholdA = s.withheld >= 0;
	v.frames = s.frames;
	return v;
}

// The frames of one held read, for the log (Nadi, 2026-11-29: "kein
// flickern!!!"): from the A (frame 0) the frame the menus came, the page was
// first on the tablet and in which hand, every frame the menus were up with
// the page not on the tablet (where the room's panel could have shown it),
// every frame the hand switched under the page, every frame the book was out
// of the grab; then the frame the menus went and the page went. Said twice:
// once the page is first shown, once both are gone.
struct HeldReadTrace {
	bool active = false;
	UInt32 frame = 0;
	SInt32 menuAt = -1;
	SInt32 pageAt = -1;
	bool pageRight = false;
	UInt32 offTablet = 0;   // frames the menus were up and the page not on the tablet
	UInt32 handSwitches = 0;
	UInt32 outOfGrab = 0;   // frames the book was not in the grab while the read lasted
	SInt32 menuGoneAt = -1;
	SInt32 pageGoneAt = -1;
	bool pageWas = false;
	bool lastRight = false;
};

struct HeldReadTraceFrame {
	bool start = false;     // the A opened it this frame (frame 0)
	bool menuUp = false;
	bool onTablet = false;  // the hand mode placed the menus on the tablet this frame
	bool holderRight = false;
	bool grabbed = false;   // the engine's grab holds the book this frame
	bool taken = false;     // the book is gone by Take: out of the grab on purpose
	bool opening = false;   // the read still waits for its menu (HeldReadPhase::Opening)
};

struct HeldReadTraceSay {
	bool shown = false;  // the page first on the tablet: say the opening's frames
	bool done = false;   // the menus and the page both gone: say the closing's frames
};

inline HeldReadTraceSay StepHeldReadTrace(HeldReadTrace& t, const HeldReadTraceFrame& f) {
	HeldReadTraceSay say;
	if (f.start) {
		t = HeldReadTrace{};
		t.active = true;
	} else if (!t.active) {
		return say;
	} else {
		++t.frame;
	}
	const SInt32 now = static_cast<SInt32>(t.frame);
	if (f.menuUp && t.menuAt < 0) {
		t.menuAt = now;
	}
	if (f.menuUp && !f.onTablet) {
		++t.offTablet;
	}
	if (f.onTablet) {
		if (t.pageAt < 0) {
			t.pageAt = now;
			t.pageRight = f.holderRight;
			say.shown = true;
		} else if (t.pageWas && f.holderRight != t.lastRight) {
			++t.handSwitches;
		}
		t.lastRight = f.holderRight;
	}
	if (!f.grabbed && !f.taken) {
		++t.outOfGrab;
	}
	if (t.menuAt >= 0 && !f.menuUp && t.menuGoneAt < 0) {
		t.menuGoneAt = now;
	}
	if (t.pageAt >= 0 && !f.onTablet && t.pageGoneAt < 0) {
		t.pageGoneAt = now;
	}
	t.pageWas = f.onTablet;
	if (t.menuGoneAt >= 0 && (t.pageAt < 0 || t.pageGoneAt >= 0)) {
		say.done = true;  // the menus went (and the page, if it ever came)
		t.active = false;
	} else if (t.menuAt < 0 && !f.opening && !f.start) {
		t.active = false;  // the opening was given up: no menu to say
	}
	return say;
}

inline const char* HeldReadRefusalWords(HeldReadRefusal r) {
	switch (r) {
	case HeldReadRefusal::None: return "";
	case HeldReadRefusal::NotAllowed: return "not in the world";
	case HeldReadRefusal::MenuUp: return "a menu is up";
	case HeldReadRefusal::NotABook: return "not a book";
	case HeldReadRefusal::NoTakeGuard: return "the book menu's Take could not be caught (another mod's code there)";
	case HeldReadRefusal::InCombat: return "in combat - the game's own refusal (sCanNotReadBook)";
	case HeldReadRefusal::GameWouldTake: return "its activation would take it (the player's +0x10C set)";
	}
	return "?";
}

}  // namespace obvr::vr
