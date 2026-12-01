#include "camera/hands/HeldBookRead.h"

#include "core/Log.h"
#include "game/GrabPhysics.h"
#include "game/HeldBookMenu.h"
#include "game/PlayerAim.h"
#include "game/TakeItem.h"
#include "vr/HandInput.h"
#include "vr/HeldBookRead.h"

namespace obvr::camera::hands {
namespace {

struct HeldBookReadState {
	vr::HeldReadState logic;
	vr::HeldReadTrace trace;
	bool aDown[2] = {false, false};  // this frame's roles' A, read before the hand mode's step
	bool keeps = false;              // the grab kept under the menu this frame
	UInt32 traceRef = 0;             // the book the trace follows, past the read's own end
	UInt32 linesLeft = 64;
	bool hidden = false;             // the world's book hidden, as last written
	UInt32 hiddenRef = 0;
};

HeldBookReadState& State() {
	static HeldBookReadState state;
	return state;
}

bool Say(HeldBookReadState& s) {
	if (s.linesLeft == 0) {
		return false;
	}
	--s.linesLeft;
	return true;
}

const char* HandWords(bool left) { return left ? "off" : "weapon"; }

// The press on a held thing: opened, or why not - said for a book only (a
// press on anything else is the activate's, as before).
void SayPress(HeldBookReadState& s, const vr::HeldReadVerdict& v, const vr::HeldReadInput& in, UInt32 formId,
              bool opened) {
	if (!in.isBook || !Say(s)) {
		return;
	}
	if (v.open != vr::HeldReadOpen::None) {
		OBVR_LOG("Held book: the %s hand's A on the held %08X (form %08X, %s) - its book menu opened %s%s", HandWords(in.holdLeft),
		         in.heldRef, formId, in.enchanted ? "a magic scroll" : "a book, note or letter",
		         v.open == vr::HeldReadOpen::Activate ? "by its own activation (0x004DD260)"
		                                               : "straight (0x0057B740 - its activation would take it)",
		         opened ? "" : " - the call answered NO");
		return;
	}
	OBVR_LOG("Held book: the %s hand's A on the held %08X (form %08X) - not opened: %s; the A does what it did",
	         HandWords(in.holdLeft), in.heldRef, formId, vr::HeldReadRefusalWords(v.refused));
}

const char* ReturnEndWords(vr::HeldReadReturnEnd end) {
	switch (end) {
	case vr::HeldReadReturnEnd::Gripped: return "the grip closed in the grace: the hand's own hold has it now";
	case vr::HeldReadReturnEnd::GraceHeld: return "the grace over, the grip closed: the hand's own hold has it";
	case vr::HeldReadReturnEnd::GraceDropped: return "the grace over, the grip open: let go, it falls";
	case vr::HeldReadReturnEnd::EngineLetGo: return "the engine let go of it";
	case vr::HeldReadReturnEnd::None: break;
	}
	return "?";
}

void SayEvents(HeldBookReadState& s, const vr::HeldReadVerdict& v, UInt32 ref, bool gripClosed) {
	if (v.menuSeen && Say(s)) {
		OBVR_LOG("Held book: the book menu up %u frame(s) after the A - the grab kept under it for the %s hand",
		         v.frames, HandWords(v.keepLeft));
	}
	if (v.lostHold && Say(s)) {
		OBVR_LOG("Held book: %08X out of the hand while reading (the hold opened or the engine let go) - no longer kept",
		         ref);
	}
	if (v.closed && Say(s)) {
		OBVR_LOG("Held book: the menus closed %u frame(s) after the A - %08X %s", v.frames, ref,
		         game::GrabbedRef() == ref ? "still in the grab" : "no longer in the grab");
	}
	if (v.gaveUp && Say(s)) {
		OBVR_LOG("Held book: no book menu %u frame(s) after the A - its own script answered the activation", v.frames);
	}
	if (v.takeOwed && Say(s)) {
		OBVR_LOG("Held book: Take pressed for %08X - the menu closed as Exit does, the grab lets go first", ref);
	}
	if (v.takeGaveUp && Say(s)) {
		OBVR_LOG("Held book: the engine kept holding %08X after Take - nothing taken, the hand grabs again once it opens",
		         ref);
	}
	if (v.handSwitched && Say(s)) {
		OBVR_LOG("Held book: the page handed to the %s hand %u frame(s) after the A - %08X goes with it, the grab is that "
		         "hand's",
		         HandWords(v.keepLeft), v.frames, ref);
	}
	if (v.returned && Say(s)) {
		OBVR_LOG("Held book: closed with the %s hand's grip %s - %08X back in that hand, kept %.1f s: a grip in that time "
		         "holds it as ever, else it falls",
		         HandWords(v.keepLeft), gripClosed ? "closed" : "open", ref,
		         static_cast<double>(vr::HeldReadLimits{}.returnGraceSeconds));
	}
	if (v.returnEnd != vr::HeldReadReturnEnd::None && Say(s)) {
		OBVR_LOG("Held book: %08X no longer kept, %u frame(s) after the A - %s", ref, v.frames,
		         ReturnEndWords(v.returnEnd));
	}
}

// The world's book hidden while its page is shown, written as it changes: on
// the page's first frame, and on the frame the page is gone.
void ApplyHidden(HeldBookReadState& s, const vr::HeldReadVerdict& v, UInt32 ref) {
	if (v.forgetHidden) {
		game::ForgetHiddenBook();
		s.hidden = false;
		if (Say(s)) {
			OBVR_LOG("Held book: %08X taken while hidden - forgotten, not shown again", s.hiddenRef);
		}
		return;
	}
	if (v.hideBook == s.hidden) {
		return;
	}
	const UInt32 which = v.hideBook ? ref : s.hiddenRef;
	const bool done = game::HideHeldBook(which, v.hideBook);
	s.hidden = v.hideBook;
	s.hiddenRef = v.hideBook ? ref : 0;
	if (Say(s)) {
		OBVR_LOG("Held book: %08X %s %u frame(s) after the A%s", which,
		         v.hideBook ? "hidden in the world - its page is in the hand" : "shown again - its page is gone",
		         s.logic.frames, done ? "" : " (NOT written: the reference or its 3D was not there to write)");
	}
}

void TakeAfterLetGo(HeldBookReadState& s, UInt32 ref) {
	UInt32 owner = 0;
	game::ForgetTakenRef(ref);
	const game::TakeResult taken = game::TakeIntoInventory(ref, &owner);
	if (Say(s)) {
		OBVR_LOG("Held book: the engine let go of %08X - %s (owner %08X), as the menu's Take takes it", ref,
		         game::TakeResultName(taken), owner);
	}
}

void StepTrace(HeldBookReadState& s, const vr::HeldReadVerdict& v, const vr::HandModeResult& hand, bool menuIsUp,
               UInt32 ref) {
	vr::HeldReadTraceFrame f;
	f.start = v.open != vr::HeldReadOpen::None;
	f.menuUp = menuIsUp;
	f.onTablet = hand.menuOnTablet;
	f.holderRight = hand.tabletHolderRight;
	f.grabbed = ref != 0 && game::GrabbedRef() == ref;
	f.taken = v.takeOwed || s.logic.phase == vr::HeldReadPhase::TakeOwed || s.logic.phase == vr::HeldReadPhase::AwaitOpen;
	f.opening = s.logic.phase == vr::HeldReadPhase::Opening;
	const vr::HeldReadTraceSay say = vr::StepHeldReadTrace(s.trace, f);
	const vr::HeldReadTrace& t = s.trace;
	if (say.shown && Say(s)) {
		OBVR_LOG("Held book: the page first on the tablet at frame %d after the A, in the %s hand (the menus up from "
		         "frame %d; %u frame(s) up and not on the tablet before it)",
		         t.pageAt, t.pageRight ? "weapon" : "off", t.menuAt, t.offTablet);
	}
	if (say.done && Say(s)) {
		OBVR_LOG("Held book: the menus gone at frame %d after the A, the page at frame %d; in all %u frame(s) up and "
		         "not on the tablet, %u switch(es) of the page's hand, %u frame(s) the book out of the grab",
		         t.menuGoneAt, t.pageGoneAt, t.offTablet, t.handSwitches, t.outOfGrab);
	}
}

}  // namespace

void NoteHeldBookRead(vr::HandModeFrame& frame) {
	HeldBookReadState& s = State();
	s.aDown[0] = frame.left.valid && vr::ButtonADown(frame.left.buttonsPressed);
	s.aDown[1] = frame.right.valid && vr::ButtonADown(frame.right.buttonsPressed);
	const bool reading =
		s.logic.phase == vr::HeldReadPhase::Opening || s.logic.phase == vr::HeldReadPhase::Reading;
	frame.heldBookHand = reading ? static_cast<signed char>(s.logic.left ? 0 : 1) : static_cast<signed char>(-1);
	// The grab is the read's hand's while it is kept - read, or back in the hand
	// after the close: the hand mode reaches through that hand.
	if (reading || s.logic.phase == vr::HeldReadPhase::Returned) {
		frame.grabHand = s.logic.left ? 1 : 0;
	}
}

void StepHeldBookRead(vr::HandModeResult& hand, bool active, bool menuIsUp, float dt) {
	HeldBookReadState& s = State();
	vr::HeldReadInput in;
	in.allowed = active && game::PlayerInWorld();
	in.menuUp = menuIsUp;
	in.aDown[0] = s.aDown[0];
	in.aDown[1] = s.aDown[1];
	in.heldRef = active ? game::GrabbedRef() : 0;
	const bool idle = s.logic.phase == vr::HeldReadPhase::Idle;
	// The holding hand: the grab's this frame while idle; the read's own once
	// it began (the other hand's grip, closed to roll the page up, makes the
	// hand mode name the right hand the grabbing one). Its hold: what the grab
	// itself goes by this frame, before this step keeps it - the grip's click
	// (the hand mode's controls.grab, the grip toggle's taking included), or an
	// inventory item's hold (KeepOwnGrabs ran before). Not the hold by the
	// grip's pull (HandModeResult::leftHold): fingers resting on the grip read
	// closed there while the grab lets go (the run of 2026-12-01: the close took
	// that for a hold and the book fell the next frame).
	in.holdLeft = idle ? hand.grabWithLeftHand : s.logic.left;
	in.holdClosed = vr::HeldReadGrabHolds(hand.grabWanted, hand.grabWithLeftHand, in.holdLeft);
	in.dt = dt;
	// What the held thing is, and the game's rules, only on a frame its A is down.
	UInt32 formId = 0;
	if (idle && in.heldRef != 0 && in.aDown[in.holdLeft ? 0 : 1]) {
		const game::HeldBookFacts facts = game::ReadHeldBookFacts(in.heldRef);
		in.isBook = facts.isBook;
		in.enchanted = facts.enchanted;
		formId = facts.formId;
		in.takeGuard = facts.isBook && game::InstallBookTakeGuard();
		in.inCombat = facts.isBook && game::PlayerInCombatForBook();
		in.gameWouldTake = facts.isBook && game::PlayerActivationTakesBook();
	}
	if (!idle) {
		in.bookMenuUp = menuIsUp && game::BookMenuInStack();
		in.takeClicked = game::TakeBookTakeClick();
	}
	// The page this frame, after the hand mode's step: shown, and which hand.
	in.pageShown = hand.menuOnTablet;
	in.pageHand = hand.menuOnTablet ? static_cast<signed char>(hand.tabletHolderRight ? 1 : 0) : static_cast<signed char>(-1);
	const UInt32 before = s.logic.ref;
	const vr::HeldReadVerdict v = vr::StepHeldRead(s.logic, in);
	const UInt32 ref = s.logic.ref != 0 ? s.logic.ref : before;
	if (v.pressed) {
		bool opened = false;
		if (v.open == vr::HeldReadOpen::Activate) {
			game::GuardBookTake(in.heldRef);
			opened = game::OpenBookByActivation(in.heldRef);
		} else if (v.open == vr::HeldReadOpen::BookMenu) {
			game::GuardBookTake(in.heldRef);
			opened = game::OpenBookMenuStraight(in.heldRef);
		}
		if (v.combatMessage) {
			game::SayCannotReadInCombat();
		}
		SayPress(s, v, in, formId, opened);
	}
	SayEvents(s, v, ref, in.holdClosed);
	ApplyHidden(s, v, ref);
	if (v.take != 0) {
		TakeAfterLetGo(s, v.take);
	}
	if (!v.reading) {
		game::GuardBookTake(0);
	}
	if (v.withholdA) {
		hand.controls.activate = false;
	}
	// Kept: under the menu (the grab's step lets the grip hold through it,
	// HeldBookKeepsGrab), and after the close in the hand that held the page.
	s.keeps = v.keepGrab && menuIsUp;
	if (v.keepGrab) {
		hand.grabWanted = true;
		hand.grabWithLeftHand = v.keepLeft;
	}
	if (v.dropGrab) {
		hand.grabWanted = false;
		hand.controls.grab = false;
	}
	game::NoteHeldBookGrabKept(s.keeps);
	if (v.open != vr::HeldReadOpen::None) {
		s.traceRef = in.heldRef;
	}
	if (v.open != vr::HeldReadOpen::None || s.trace.active) {
		StepTrace(s, v, hand, menuIsUp, s.traceRef);
	}
}

bool HeldBookKeepsGrab() { return State().keeps; }

}  // namespace obvr::camera::hands
