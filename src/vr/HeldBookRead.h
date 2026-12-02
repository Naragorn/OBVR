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
// - While its page is shown the world's book is hidden: the page is the book
//   now, in the hand that held it (Nadi, 2026-11-30: "dass dieses dann aus der
//   welt verschwindet und stattdessen die buch lese ansicht an der hand die es
//   vorher gehalten hat kommt"). The grab is kept under the menu whatever the
//   grip does - the hand holds the page, as one opened by the B. Handed to the
//   other hand (the free hand's grip at the page's free end, vr/TabletScroll.h)
//   the book goes with it: the grab is that hand's.
// - Closed (Exit, the left B, rolled up): the page goes and the book is back in
//   the hand that held the page, on the frame the page is gone. It stays at
//   that hand for a grace (kHeldBookGraceSeconds from the close; Nadi,
//   2026-12-01: "hold grace period"), whatever the grip did at the close: the
//   grip closing within it holds it as normal (the grip's own hold from then,
//   let go as it opens); at its end a closed grip holds it, an open one lets
//   it go and it falls. Before 2026-12-01 a grip read closed at the close
//   handed it straight to the grip, and an open one kept it with no end.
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

// Returned: closed - the book kept at the hand that held the page for the grace
// after the close (HeldReadLimits::returnGraceSeconds).
enum class HeldReadPhase : UInt8 { Idle, Opening, Reading, TakeOwed, AwaitOpen, Returned };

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
	bool holdClosed = false;  // and the grab holds it there by its own rules (HeldReadGrabHolds)
	bool isBook = false;      // heldRef's base form is a BOOK
	bool enchanted = false;   // a magic scroll: the scroll flag and an enchantment
	bool inCombat = false;    // the player is in combat
	bool gameWouldTake = false;  // the player's +0x10C: the book's activation would take it
	bool takeGuard = false;   // the book menu's Take is caught (the click hook is in)
	bool takeClicked = false; // Take was pressed for the held book since the last frame
	// The tablet this frame, after the hand mode's step: its page shown, and the
	// role that holds it (1 the weapon hand, 0 the off hand, -1 not read).
	bool pageShown = false;
	signed char pageHand = -1;
	float dt = 0.0f;
};

// The grace after the close: the book kept at the hand this long with its grip
// open (Nadi, 2026-12-01: "hold grace period"). 1.5 s is a guess, not measured:
// long enough to close the hand again after reading, short enough that a book
// let go of falls soon. To be felt in the headset.
inline constexpr float kHeldBookGraceSeconds = 1.5f;

struct HeldReadLimits {
	// The book menu this soon after the A, or the opening is given up (a book's
	// own script may answer its activation without the menu).
	float openWaitSeconds = 1.0f;
	// After Take, the engine this soon lets go of the grab, or nothing is taken.
	float releaseWaitSeconds = 1.0f;
	// After the close, kept at the hand this long (Returned).
	float returnGraceSeconds = kHeldBookGraceSeconds;
};

// How Returned ended, for the log and the tests.
enum class HeldReadReturnEnd : UInt8 {
	None,
	Gripped,       // the grip closed in the grace: the grab's own hold from then
	GraceHeld,     // the grace over with the grip closed: the grab's own hold
	GraceDropped,  // the grace over with the grip open: let go, it falls
	EngineLetGo,   // the engine's grab no longer holds it
};

// Whether the engine's grab holds the book in that hand by its own rules this
// frame, before this feature keeps it: the grab wanted (the grip's click, or an
// item taken from the inventory kept by its hold - camera/hands/GrabKeep.cpp)
// and for that hand. Not the hand's hold by the grip's pull (vr/GripHold.h):
// the grab does not go by it, and fingers resting on the grip read closed there.
inline bool HeldReadGrabHolds(bool grabWanted, bool grabWithLeftHand, bool holdLeft) {
	return grabWanted && grabWithLeftHand == holdLeft;
}

struct HeldReadState {
	HeldReadPhase phase = HeldReadPhase::Idle;
	UInt32 ref = 0;      // the book being read
	bool left = false;   // the role holding it
	float waited = 0.0f;
	bool aWas[2] = {false, false};
	signed char withheld = -1;  // the role whose A opened it, while that A stays down; -1 none
	bool lostSaid = false;
	UInt32 frames = 0;   // frames since the A that opened it
	bool hidden = false;   // the world's book hidden: from the page's first frame until it is gone
	bool holdWas = false;  // Returned: the hold of the hand it is kept for, last frame (from the close)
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
	bool hideBook = false;   // the world's book hidden this frame (the caller writes the change)
	bool forgetHidden = false;  // taken: the hidden book's reference is the inventory's - not shown again
	// For the log, once each.
	bool menuSeen = false;   // the book menu came
	bool closed = false;     // the menus closed again, the book still held as before
	bool gaveUp = false;     // no book menu came
	bool lostHold = false;   // the hold opened or the engine let go while reading
	bool takeOwed = false;   // Take pressed: the grab lets go first
	bool takeGaveUp = false; // the engine kept holding it: nothing taken
	bool handSwitched = false;  // the page went to the other hand, the book with it
	bool returned = false;   // closed: the book kept at that hand for the grace (Returned)
	HeldReadReturnEnd returnEnd = HeldReadReturnEnd::None;  // Returned over, and how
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

// The page handed to the other hand (`in.pageHand`, the tablet's holder after
// the hand mode's step): the book follows it.
inline void FollowPage(HeldReadState& s, const HeldReadInput& in, HeldReadVerdict& v) {
	if (in.pageHand < 0) {
		return;
	}
	const bool left = in.pageHand == 0;
	if (left != s.left) {
		s.left = left;
		v.handSwitched = true;
	}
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

// Opening and reading: the grab kept for the hand that holds the page, whatever
// its grip does, while the engine holds the book.
inline void KeepWhileRead(HeldReadState& s, const HeldReadInput& in, HeldReadVerdict& v) {
	const bool held = in.heldRef == s.ref;
	v.keepGrab = held;
	v.keepLeft = s.left;
	v.reading = true;
	v.readRight = !s.left;
	if (!held && !s.lostSaid) {
		s.lostSaid = true;
		v.lostHold = true;
	}
}

// The menus closed: the book stays at the hand that holds the page for the
// grace (Returned), whatever its grip does now - the grip at the close is the
// page's, not a hold the player chose (the run of 2026-12-01: closed with the
// grip's hold read closed, opened a frame later, the book fell at once).
inline void Close(HeldReadState& s, const HeldReadInput& in, HeldReadVerdict& v) {
	v.closed = true;
	if (in.heldRef == s.ref) {
		s.phase = HeldReadPhase::Returned;
		s.holdWas = in.holdClosed;
		s.waited = 0.0f;
		v.returned = true;
		v.keepGrab = true;
		v.keepLeft = s.left;
	} else {
		Reset(s);
	}
}

// How Returned ends this frame, if it does: the engine let go; the grip closed
// (an opening and a closing within the grace - a grip closed at the close and
// never opened is no closing); the grace over, the grip closed or open.
inline HeldReadReturnEnd ReturnEndOf(const HeldReadState& s, const HeldReadInput& in, float graceSeconds) {
	if (in.heldRef != s.ref) {
		return HeldReadReturnEnd::EngineLetGo;
	}
	if (in.holdClosed && !s.holdWas) {
		return HeldReadReturnEnd::Gripped;
	}
	if (s.waited >= graceSeconds) {
		return in.holdClosed ? HeldReadReturnEnd::GraceHeld : HeldReadReturnEnd::GraceDropped;
	}
	return HeldReadReturnEnd::None;
}

// Returned: kept at the hand through the grace, counted from the close. Its
// grip closing within it holds it as normal (from then the grab's own hold,
// let go as it opens); the grace over, the grab's own hold has it if the grip
// is closed, else it is let go and falls. Its A meanwhile reads it again. On
// the frame it ends the grab's own step decides: kept up to that frame, never
// a frame between.
inline void StepReturned(HeldReadState& s, const HeldReadInput& in, const bool (&rising)[2], float dt,
                         float graceSeconds, HeldReadVerdict& v) {
	s.waited += dt;
	const HeldReadReturnEnd end = ReturnEndOf(s, in, graceSeconds);
	const bool ends = end != HeldReadReturnEnd::None;
	if (!ends && !rising[s.left ? 0 : 1]) {
		s.holdWas = in.holdClosed;
		v.keepGrab = true;
		v.keepLeft = s.left;
		return;
	}
	HeldReadInput held = in;
	if (ends) {
		v.returnEnd = end;
	} else {
		held.holdClosed = true;  // its A while kept: as held
		held.holdLeft = s.left;
	}
	Reset(s);
	StepIdle(s, held, rising, v);  // the A with it: read again
	if (s.phase == HeldReadPhase::Opening) {
		KeepWhileRead(s, held, v);
	}
}

// The world's book: hidden on every frame its page is shown while the read
// lasts, and shown on every frame it is not - the page's first frame, the
// menu's fade-out after Exit or the B (the page goes before the menus do),
// after the close: never both, never neither. Through Take it stays hidden
// until the engine lets go of it and it is taken.
inline void StepHidden(HeldReadState& s, const HeldReadInput& in, HeldReadVerdict& v) {
	const bool reads = s.phase == HeldReadPhase::Opening || s.phase == HeldReadPhase::Reading;
	if (reads) {
		s.hidden = in.pageShown && in.heldRef == s.ref;
	} else if (s.phase != HeldReadPhase::TakeOwed) {
		s.hidden = s.hidden && in.pageShown;  // closed with the page still shown: until it goes
	}
	v.hideBook = s.hidden;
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
			FollowPage(s, in, v);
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
			Close(s, in, v);
			break;
		}
		FollowPage(s, in, v);
		KeepWhileRead(s, in, v);
		break;
	case HeldReadPhase::Returned:
		StepReturned(s, in, rising, dt, l.returnGraceSeconds, v);
		break;
	case HeldReadPhase::TakeOwed:
		v.dropGrab = true;
		if (in.heldRef != s.ref) {
			v.take = s.ref;
			v.forgetHidden = s.hidden;
			s.hidden = false;
			s.phase = HeldReadPhase::AwaitOpen;
			break;
		}
		s.waited += dt;
		if (s.waited >= l.releaseWaitSeconds) {
			v.takeGaveUp = true;
			s.hidden = false;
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
	StepHidden(s, in, v);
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
