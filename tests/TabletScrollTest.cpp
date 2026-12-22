// Checks the tablet as a scroll (vr/TabletScroll.h): both grips closed soon
// after each other with the hands together at the inventory ring - the menus
// opened, the tablet unrolled by how far the hands are pulled apart - let go
// with one hand fully open (held by the other) or short of it (it rolls up by
// itself, then the menus close: Nadi, 2026-11-30, TAB-10), the free hand
// rolling it up, a close owed to menus not yet open, the tablet opened by the
// left B, Nadi's five refused tries of 2026-11-27, and what keeps the gesture
// away. Frame by frame at several frame rates: tablet_roll_up_test.

#include <cstdio>

#include "vr/TabletScroll.h"
#include "vr/InventoryPractice.h"
#include "vr/PracticePage.h"

using namespace obvr;
using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance = 0.001f) {
	const float d = a - b;
	return d < tolerance && d > -tolerance;
}

// The hands in the inventory ring (its default place: 17 cm ahead of the eyes,
// 33 cm below them), `apart` metres apart - the drawn palms and the
// controllers alike.
TabletScrollFrame Hands(float apart, bool leftGrip, bool rightGrip) {
	TabletScrollFrame f;
	f.allowed = true;
	f.handsEmpty = true;
	f.tracked = true;
	f.head = NiPoint3{0.0f, 0.0f, 0.0f};
	f.headForward = NiPoint3{0.0f, 0.0f, -1.0f};
	f.left = NiPoint3{-0.5f * apart, -0.33f, -0.17f};
	f.right = NiPoint3{0.5f * apart, -0.33f, -0.17f};
	f.leftController = f.left;
	f.rightController = f.right;
	f.grip[0] = leftGrip;
	f.grip[1] = rightGrip;
	f.fullMetres = 0.40f;
	f.dt = 0.05f;
	return f;
}

TabletScrollFrame InMenu(TabletScrollFrame f) {
	f.menuMode = true;
	return f;
}

// Brought together with open grips, both closed in one frame: unrolling.
void Begin(TabletScrollState& s, float apart) {
	StepTabletScroll(s, Hands(apart, false, false));
	StepTabletScroll(s, Hands(apart, true, true));
}

void TestOpen() {
	std::printf("Unrolling it open:\n");
	TabletScrollState s;
	TabletScrollResult r = StepTabletScroll(s, Hands(0.12f, false, false));
	Check(r.phase == TabletScrollPhase::Idle && !r.menuKey, "the hands together, grips open: nothing yet");
	r = StepTabletScroll(s, Hands(0.12f, true, true));
	Check(r.phase == TabletScrollPhase::Unrolling && r.menuKey && r.betweenHands && r.gesture && r.amount == 0.0f,
	      "both grips closed: unrolling from nothing, the menus opened at once");
	r = StepTabletScroll(s, InMenu(Hands(0.30f, true, true)));
	Check(!r.menuKey && Near(r.amount, 0.18f / 0.28f), "pulled apart: unrolled by the pull, to the tablet's width; no second key");
	r = StepTabletScroll(s, InMenu(Hands(0.45f, true, true)));
	Check(r.amount == 1.0f, "past the tablet's width: fully open");
	r = StepTabletScroll(s, InMenu(Hands(0.45f, false, true)));
	Check(r.phase == TabletScrollPhase::Held && r.holderRight && !r.betweenHands && !r.menuKey,
	      "the left let go fully open: held by the right that kept its grip; the menus kept");
	r = StepTabletScroll(s, InMenu(Hands(0.45f, true, true)));
	Check(r.phase == TabletScrollPhase::Held && r.holderRight,
	      "the left's grip closed again (no free end in reach): still held by the right");
	StepTabletScroll(s, InMenu(Hands(0.30f, false, false)));

	// Taken by the free hand - the left - at the free end: in the left from
	// that frame (Nadi, 2026-11-30); rolled up by it as the hands come together.
	TabletScrollFrame f = InMenu(Hands(0.30f, true, false));
	f.freeEndValid = true;
	f.freeEnd = NiPoint3{f.left.x + 0.30f, f.left.y, f.left.z};  // over the page, not the end
	r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::Held, "the free hand's grip over the page: no rolling up (the item there is the inventory's)");
	StepTabletScroll(s, InMenu(Hands(0.30f, false, false)));
	f = InMenu(Hands(0.30f, true, false));
	f.freeEndValid = true;
	f.freeEnd = NiPoint3{f.left.x + 0.05f, f.left.y, f.left.z};
	r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::RollingUp && r.betweenHands && !r.spansHands && r.amount == 1.0f,
	      "the free hand's grip at the free end: in that hand, rolling up as it takes it, from the share shown (no jump)");
	Check(!r.holderRight && r.handedOver, "taken by the left: held by the left from this frame, the handover said");
	r = StepTabletScroll(s, InMenu(Hands(0.30f, false, false)));
	Check(r.phase == TabletScrollPhase::Held && r.amount == 1.0f && !r.holderRight && !r.handedOver,
	      "let go: held by the left, open - the hand that took it keeps it");
	f = InMenu(Hands(0.30f, false, true));
	f.freeEndValid = true;
	f.freeEnd = f.right;
	r = StepTabletScroll(s, f);
	Check(r.holderRight && r.handedOver, "the right takes the free end back: in the right again");
	r = StepTabletScroll(s, InMenu(Hands(0.16f, true, true)));
	Check(r.phase == TabletScrollPhase::RollingUp && !r.menuKey && Near(r.amount, 0.04f / 0.18f),
	      "the hands coming together: still rolling up, by how far from where it was taken");
	r = StepTabletScroll(s, InMenu(Hands(0.13f, true, true)));
	Check(r.phase == TabletScrollPhase::RollingBack && !r.menuKey && r.amount > 0.0f,
	      "back where it began: the rest rolls up by itself, the menus still up");
	r = StepTabletScroll(s, InMenu(Hands(0.13f, true, true)));
	Check(r.phase == TabletScrollPhase::AwaitRelease && r.menuKey, "rolled up: the menus closed");
	r = StepTabletScroll(s, Hands(0.13f, false, false));
	Check(r.phase == TabletScrollPhase::Idle, "both let go, the menus gone: idle");

	// The other hand let go: the off hand that kept its grip holds it.
	TabletScrollState other;
	Begin(other, 0.12f);
	StepTabletScroll(other, InMenu(Hands(0.45f, true, true)));
	r = StepTabletScroll(other, InMenu(Hands(0.45f, true, false)));
	Check(r.phase == TabletScrollPhase::Held && !r.holderRight, "the right let go fully open: held by the off hand");

	TabletScrollState held;
	held.phase = TabletScrollPhase::Held;
	TabletScrollFrame away = InMenu(Hands(1.5f, true, true));
	r = StepTabletScroll(held, away);
	Check(r.phase == TabletScrollPhase::Held, "no free end known: no rolling up");
}

void TestShort() {
	std::printf("Let go short of open, or brought back:\n");
	TabletScrollState s;
	Begin(s, 0.12f);
	StepTabletScroll(s, InMenu(Hands(0.25f, true, true)));
	TabletScrollResult r = StepTabletScroll(s, InMenu(Hands(0.25f, true, false)));
	Check(r.phase == TabletScrollPhase::RollingBack && !r.menuKey && r.spansHands && Near(r.amount, 0.13f / 0.28f),
	      "one hand let go half open: it rolls up by itself from there, between the hands, the menus still up");
	int frames = 0;
	while (r.phase == TabletScrollPhase::RollingBack && frames < 20) {
		r = StepTabletScroll(s, InMenu(Hands(0.25f, true, false)));
		++frames;
	}
	// 0.464 of the share at 0.05 s a frame and 0.35 s for all: four frames.
	Check(frames == 4 && r.phase == TabletScrollPhase::AwaitRelease && r.menuKey,
	      "rolled up after its share of the unroll's time: then the menus closed");
	r = StepTabletScroll(s, Hands(0.25f, true, false));
	Check(r.phase == TabletScrollPhase::AwaitRelease, "a grip still closed: waits for the release");

	TabletScrollState both;
	Begin(both, 0.12f);
	StepTabletScroll(both, InMenu(Hands(0.45f, true, true)));
	r = StepTabletScroll(both, InMenu(Hands(0.45f, false, false)));
	Check(r.phase == TabletScrollPhase::Held && !r.holderRight && !r.menuKey,
	      "both let go at once fully open: no keeper to tell, held by the off hand, the menus kept");

	// The menus not yet up when it rolls back: the close waits for them.
	TabletScrollState early;
	Begin(early, 0.12f);
	r = StepTabletScroll(early, Hands(0.12f, true, false));
	Check(r.phase == TabletScrollPhase::AwaitRelease && !r.menuKey && early.closeOwed >= 0.0f,
	      "let go before the menus came: no key yet, a close owed");
	r = StepTabletScroll(early, InMenu(Hands(0.12f, false, false)));
	Check(r.menuKey && early.closeOwed < 0.0f, "the menus up: the owed close sent");
	TabletScrollState lost;
	Begin(lost, 0.12f);
	StepTabletScroll(lost, Hands(0.12f, false, false));
	for (int i = 0; i < 25; ++i) {
		StepTabletScroll(lost, Hands(0.12f, false, false));
	}
	Check(lost.closeOwed < 0.0f, "menus that never come: the owed close dropped after a second");

	// Pulled, then brought back together while both grips stay closed.
	TabletScrollState back;
	Begin(back, 0.12f);
	StepTabletScroll(back, InMenu(Hands(0.30f, true, true)));
	r = StepTabletScroll(back, InMenu(Hands(0.16f, true, true)));
	Check(r.phase == TabletScrollPhase::Unrolling, "brought part of the way back: still unrolling");
	r = StepTabletScroll(back, InMenu(Hands(0.14f, true, true)));
	Check(r.phase == TabletScrollPhase::RollingBack && !r.menuKey, "back where it began: the rest rolls up by itself");
	r = StepTabletScroll(back, InMenu(Hands(0.14f, true, true)));
	Check(r.phase == TabletScrollPhase::AwaitRelease && r.menuKey,
	      "both grips still closed, no new press: not taken again - rolled up, closed");
	// Not yet pulled: a hand wobbling at the start closes nothing.
	TabletScrollState wobble;
	Begin(wobble, 0.12f);
	StepTabletScroll(wobble, Hands(0.16f, true, true));
	r = StepTabletScroll(wobble, Hands(0.08f, true, true));
	Check(r.phase == TabletScrollPhase::Unrolling && r.amount == 0.0f, "a wobble before the pull: still unrolling, nothing shown");
}

void TestRefused() {
	std::printf("What keeps the gesture away:\n");
	TabletScrollState s;
	TabletScrollFrame f = Hands(0.12f, true, true);
	f.handsEmpty = false;
	TabletScrollResult r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::Idle && !r.menuKey && r.refused == TabletScrollRefusal::HandsHold,
	      "a weapon or anything in a hand: refused");
	s = TabletScrollState{};
	f = Hands(0.12f, true, true);
	f.allowed = false;
	r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::Idle && r.refused == TabletScrollRefusal::NotAllowed,
	      "not allowed (the tablet off, a menu of OBVR's): refused");
	s = TabletScrollState{};
	r = StepTabletScroll(s, Hands(0.30f, true, true));
	Check(r.phase == TabletScrollPhase::Idle && r.refused == TabletScrollRefusal::Apart && Near(r.refusedBy, 0.30f),
	      "the controllers 30 cm apart: refused, by their distance");
	s = TabletScrollState{};
	f = Hands(0.12f, true, true);
	f.leftController.x = -0.10f;  // the palms together, the controllers 21 cm apart
	f.rightController.x = 0.11f;
	r = StepTabletScroll(s, f);
	Check(r.refused == TabletScrollRefusal::Apart && Near(r.refusedBy, 0.21f), "measured on the controllers, not the palms");

	// Where the hands are: the ring and its margin.
	const float heights[3] = {0.25f, -0.80f, -0.33f};
	const float aheads[3] = {-0.17f, -0.17f, -0.70f};
	const char* where[3] = {"above the eyes: out of the ring", "together at the hip: out of the ring",
	                        "together half a metre further out: out of the ring"};
	for (int i = 0; i < 3; ++i) {
		s = TabletScrollState{};
		f = Hands(0.12f, true, true);
		f.left.y = f.right.y = f.leftController.y = f.rightController.y = heights[i];
		f.left.z = f.right.z = f.leftController.z = f.rightController.z = aheads[i];
		r = StepTabletScroll(s, f);
		Check(r.phase == TabletScrollPhase::Idle && !r.menuKey && r.refused == TabletScrollRefusal::OutOfRing, where[i]);
	}
	s = TabletScrollState{};
	f = Hands(0.12f, true, true);
	f.left.y = f.right.y = 0.25f;
	r = StepTabletScroll(s, f);
	Check(Near(r.refusedBy, 0.32f), "  by how far the hands' middle is past the reach and its 10 cm");
	s = TabletScrollState{};
	f = Hands(0.12f, true, true);
	f.left.y = f.right.y = -0.33f + 0.25f;  // 25 cm over the ring's centre: past 16 cm, within 26
	r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::Unrolling, "the hands' middle just past the ring's reach, within the margin: begins");
	s = TabletScrollState{};
	f = Hands(0.24f, true, true);
	f.left.x = -0.30f;  // the left palm 30 cm aside, out of the ring; the middle still at it
	f.right.x = 0.0f;
	f.leftController.x = -0.08f;
	f.rightController.x = 0.08f;
	r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::Unrolling, "one palm out of the ring, the hands' middle at it: begins");

	// When the grips close.
	TabletScrollState late;
	StepTabletScroll(late, Hands(0.12f, true, false));
	for (int i = 0; i < 20; ++i) {
		StepTabletScroll(late, Hands(0.12f, true, false));
	}
	r = StepTabletScroll(late, Hands(0.12f, true, true));
	Check(r.phase == TabletScrollPhase::Idle && !r.menuKey && r.refused == TabletScrollRefusal::Late && Near(r.refusedBy, 1.05f),
	      "one grip held a second, then the other: refused - the second came 1.05 s late");
	TabletScrollState soon;
	StepTabletScroll(soon, Hands(0.12f, false, true));
	for (int i = 0; i < 7; ++i) {
		StepTabletScroll(soon, Hands(0.12f, false, true));
	}
	r = StepTabletScroll(soon, Hands(0.12f, true, true));
	Check(r.phase == TabletScrollPhase::Unrolling && r.menuKey, "the right first, the left 0.4 s after: begins");
	TabletScrollState again;
	for (int i = 0; i < 20; ++i) {
		StepTabletScroll(again, Hands(0.12f, true, false));
	}
	StepTabletScroll(again, Hands(0.12f, false, false));
	StepTabletScroll(again, Hands(0.12f, true, false));
	r = StepTabletScroll(again, Hands(0.12f, true, true));
	Check(r.phase == TabletScrollPhase::Unrolling, "a grip opened and closed again: its time starts anew");
	TabletScrollState carried;
	StepTabletScroll(carried, Hands(0.60f, true, true));
	StepTabletScroll(carried, Hands(0.30f, true, true));
	r = StepTabletScroll(carried, Hands(0.12f, true, true));
	Check(r.phase == TabletScrollPhase::Idle && !r.menuKey && r.refused == TabletScrollRefusal::None,
	      "grips closed elsewhere, brought to the ring closed: nothing opens, nothing said");

	TabletScrollState one;
	r = StepTabletScroll(one, Hands(0.12f, true, false));
	Check(r.phase == TabletScrollPhase::Idle && !r.menuKey, "one grip only: nothing opens");
	TabletScrollState untracked;
	f = Hands(0.12f, true, true);
	f.tracked = false;
	r = StepTabletScroll(untracked, f);
	Check(r.phase == TabletScrollPhase::Idle && !r.menuKey, "the hands lost: nothing opens");
	TabletScrollState lostMid;
	Begin(lostMid, 0.12f);
	StepTabletScroll(lostMid, InMenu(Hands(0.30f, true, true)));
	f = InMenu(Hands(0.30f, true, true));
	f.tracked = false;
	r = StepTabletScroll(lostMid, f);
	Check(r.phase == TabletScrollPhase::Unrolling && !r.menuKey && Near(r.amount, 0.18f / 0.28f),
	      "a hand or the head lost for a frame while unrolling: kept as it is (TAB-9)");
	for (int i = 0; i < 10; ++i) {
		r = StepTabletScroll(lostMid, f);
	}
	Check(r.phase == TabletScrollPhase::RollingBack && !r.menuKey,
	      "lost past the hold (0.55 s): it rolls up by itself, the menus still up");
	TabletScrollState offMid;
	Begin(offMid, 0.12f);
	f = InMenu(Hands(0.30f, true, true));
	f.allowed = false;
	r = StepTabletScroll(offMid, f);
	Check(r.phase == TabletScrollPhase::AwaitRelease && r.menuKey, "no longer allowed while unrolling: closed");
	TabletScrollState menu;
	r = StepTabletScroll(menu, InMenu(Hands(0.12f, true, true)));
	Check(menu.phase == TabletScrollPhase::Idle && !r.menuKey, "another menu up: nothing opens");
}

// Both grips closed with the hands together and the scroll does not begin:
// it says why, with the measure (the headset run of 2026-11-20: five tries,
// nothing, and nothing in the log to say what was missing).
void TestSaysWhy() {
	std::printf("Why a try did not begin it:\n");
	TabletScrollState s;
	TabletScrollFrame f = Hands(0.30f, true, true);
	TabletScrollResult r = StepTabletScroll(s, f);
	Check(r.refused == TabletScrollRefusal::Apart, "refused: said");
	r = StepTabletScroll(s, f);
	Check(r.refused == TabletScrollRefusal::None, "said once, on the frame the grips closed");
	TabletScrollFrame turned = Hands(0.12f, false, false);
	turned.headForward = NiPoint3{1.0f, 0.0f, 0.0f};  // facing +x: the ring 17 cm along +x
	turned.left = turned.leftController = NiPoint3{0.17f, -0.33f, -0.06f};
	turned.right = turned.rightController = NiPoint3{0.17f, -0.33f, 0.06f};
	float by = 0.0f;
	Check(ScrollPoseRefusal(turned, TabletScrollLimits{}, by) == TabletScrollRefusal::None,
	      "the head turned: the ring turns with its heading");

	// What is no try at the scroll says nothing.
	s = TabletScrollState{};
	r = StepTabletScroll(s, Hands(0.60f, true, true));
	Check(r.refused == TabletScrollRefusal::None && r.refusedBy == 0.0f,
	      "the controllers 60 cm apart: a two-handed grab, nothing said");
	s = TabletScrollState{};
	f = Hands(0.12f, true, true);
	f.tracked = false;
	r = StepTabletScroll(s, f);
	Check(r.refused == TabletScrollRefusal::None, "a hand lost: nothing said");
	s = TabletScrollState{};
	r = StepTabletScroll(s, InMenu(Hands(0.12f, true, true)));
	Check(r.refused == TabletScrollRefusal::None, "another menu up: nothing said");
	s = TabletScrollState{};
	r = StepTabletScroll(s, Hands(0.12f, true, false));
	Check(r.refused == TabletScrollRefusal::None, "one grip: nothing said");
	by = 1.0f;
	f = Hands(0.12f, false, false);
	f.tracked = false;
	Check(ScrollPoseRefusal(f, TabletScrollLimits{}, by) == TabletScrollRefusal::NotTracked && by == 0.0f,
	      "the pose asked of lost hands: not tracked");
}

void TestByButton() {
	std::printf("Opened by the left B:\n");
	TabletScrollState s;
	TabletScrollFrame f = InMenu(Hands(0.40f, false, false));
	f.handsEmpty = false;
	f.tabletUp = true;
	TabletScrollResult r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::Held && !r.holderRight && !r.menuKey, "held by the left hand, no key");
	f = Hands(0.40f, false, false);
	r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::AwaitRelease, "closed by the B again: the scroll lets it go");
	r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::Idle, "and is idle");

	// Rolled up before any scroll has measured the hands together.
	TabletScrollState b;
	f = InMenu(Hands(0.34f, false, false));
	f.tabletUp = true;
	StepTabletScroll(b, f);
	f = InMenu(Hands(0.34f, false, true));
	f.freeEndValid = true;
	f.freeEnd = f.right;
	r = StepTabletScroll(b, f);
	Check(r.phase == TabletScrollPhase::RollingUp && r.amount == 1.0f && r.holderRight,
	      "opened by the B, the right takes its free end: in the right, rolling up towards the palms 0.24 m apart, "
	      "from open");
	r = StepTabletScroll(b, InMenu(Hands(0.26f, true, true)));
	Check(r.phase == TabletScrollPhase::RollingUp && Near(r.amount, 0.02f / 0.10f), "not yet there");
	r = StepTabletScroll(b, InMenu(Hands(0.248f, true, true)));
	Check(r.phase == TabletScrollPhase::RollingBack && !r.menuKey, "the palms 0.248 m apart: the rest by itself");
	r = StepTabletScroll(b, InMenu(Hands(0.248f, true, true)));
	Check(r.phase == TabletScrollPhase::AwaitRelease && r.menuKey, "rolled up: closed");

	Check(TabletUnrollShare(0.0f) == 0.0f && TabletUnrollShare(-1.0f) == 0.0f, "not up: rolled");
	Check(Near(TabletUnrollShare(0.5f * kTabletUnrollSeconds), 0.5f), "half the time: half unrolled");
	Check(TabletUnrollShare(1.0f) == 1.0f, "after the time: open");
	TabletScrollLimits l;
	Check(UnrollAmount(0.05f, 0.12f, 0.40f, l) == 0.0f && UnrollAmount(1.0f, 0.12f, 0.40f, l) == 1.0f, "the amount clamped");
	Check(Near(UnrollAmount(0.30f, 0.12f, 0.40f, l), 0.18f / 0.28f), "open when the palms stand the tablet's width apart");
	Check(Near(UnrollAmount(0.35f, 0.29f, 0.34f, l), 0.06f / 0.12f),
	      "begun nearly the tablet's width apart: open after a pull of 12 cm");
}

// The free hand's grip at the page's free end hands it over (Nadi,
// 2026-11-30: "das inv menu tablet soll ich auch an die andere hand geben
// können wenn ich mit der freien hand die freie seite des tablets grip mache
// dann wechselt es rüber"; asked the same day: the grip hands it over, and
// rolling it up stays - that grip kept and the hands brought together).
TabletScrollFrame TakeAt(float apart, bool leftTakes) {
	TabletScrollFrame f = InMenu(Hands(apart, leftTakes, !leftTakes));
	f.tabletUp = true;
	f.freeEndValid = true;
	f.freeEnd = leftTakes ? f.left : f.right;
	return f;
}

void TestHandover() {
	std::printf("Handed to the other hand by its grip at the free end:\n");
	for (int near = 0; near < 2; ++near) {
		// Far out as the old tests had it; or as it is held now, at its middle
		// in the palm: the free end half the page's width off, the palms about
		// 0.17 m apart - closer than where a scroll begins (0.24).
		const float apart = near == 1 ? 0.17f : 0.34f;
		TabletScrollState s;
		TabletScrollFrame f = InMenu(Hands(apart, false, false));
		f.tabletUp = true;
		f.handsEmpty = false;
		TabletScrollResult r = StepTabletScroll(s, f);
		Check(r.phase == TabletScrollPhase::Held && !r.holderRight, near == 1 ? "near: held by the left (the B)"
		                                                                       : "far: held by the left (the B)");
		r = StepTabletScroll(s, TakeAt(apart, false));
		Check(r.holderRight && r.handedOver && r.amount == 1.0f && !r.menuKey && r.phase == TabletScrollPhase::RollingUp,
		      "  the right's grip at the free end: in the right that frame, fully open, nothing closed");
		bool kept = true;
		for (int i = 0; i < 40; ++i) {
			r = StepTabletScroll(s, InMenu(Hands(apart, false, true)));
			kept = kept && r.holderRight && r.amount == 1.0f && !r.menuKey && !r.handedOver;
		}
		Check(kept, "  the grip kept, the hands still for 2 s: in the right, open (taking it closes nothing)");
		r = StepTabletScroll(s, InMenu(Hands(apart, false, false)));
		Check(r.phase == TabletScrollPhase::Held && r.holderRight && r.amount == 1.0f, "  let go: held by the right");
		r = StepTabletScroll(s, TakeAt(apart, true));
		Check(!r.holderRight && r.handedOver, "  the left takes it back the same way");
		r = StepTabletScroll(s, InMenu(Hands(apart, false, false)));
		Check(!r.holderRight && r.phase == TabletScrollPhase::Held, "  and keeps it");
		// Rolled up by the hand that took it: the hands brought together.
		StepTabletScroll(s, TakeAt(apart, false));
		const float to = near == 1 ? apart - 0.10f : 0.24f;  // at least 10 cm to roll, down to where a scroll begins
		r = StepTabletScroll(s, InMenu(Hands(0.5f * (apart + to), false, true)));
		Check(r.phase == TabletScrollPhase::RollingUp && Near(r.amount, 0.5f) && r.holderRight,
		      near == 1 ? "  the right's grip kept, the hands 5 cm closer: half rolled up, in the right"
		                : "  the right's grip kept, the hands halfway to 0.24 m: half rolled up, in the right");
		r = StepTabletScroll(s, InMenu(Hands(to - 0.005f, false, true)));
		Check(r.phase == TabletScrollPhase::RollingBack && !r.menuKey, "  together: the rest rolls up by itself");
		r = StepTabletScroll(s, InMenu(Hands(to - 0.005f, false, true)));
		Check(r.phase == TabletScrollPhase::AwaitRelease && r.menuKey, "  rolled up: the menus closed");
	}

	// Up and down: held at its bottom edge, the free end is its top - the hand
	// that takes it holds the top.
	TabletScrollState up;
	TabletScrollFrame f = InMenu(Hands(0.30f, false, false));
	f.tabletUp = true;
	f.handsEmpty = false;
	StepTabletScroll(up, f);
	TabletScrollResult r = StepTabletScroll(up, TakeAt(0.30f, false));
	Check(r.holderRight && r.holderTop, "up and down: taken at the top, held at the top");

	// A book read from the hand that held it: handed over the same way, and
	// not pulled back to the hand that held the book (the A's hand is read at
	// the open only).
	TabletScrollState book;
	f = InMenu(Hands(0.30f, false, false));
	f.tabletUp = true;
	f.heldBook = 1;
	r = StepTabletScroll(book, f);
	Check(r.holderRight, "a book read from the right: in the right");
	TabletScrollFrame take = TakeAt(0.30f, true);
	take.heldBook = 1;
	r = StepTabletScroll(book, take);
	Check(!r.holderRight && r.handedOver, "the left takes it: in the left");
	f.grip[0] = false;
	bool stays = true;
	for (int i = 0; i < 20; ++i) {
		r = StepTabletScroll(book, f);
		stays = stays && !r.holderRight;
	}
	Check(stays, "and stays there, the book's hand of the open notwithstanding");

	// No free end known, or the grip over the page: no handover.
	TabletScrollState page;
	f = InMenu(Hands(0.30f, false, false));
	f.tabletUp = true;
	StepTabletScroll(page, f);
	take = TakeAt(0.30f, false);
	take.freeEnd = NiPoint3{take.right.x - 0.25f, take.right.y, take.right.z};
	r = StepTabletScroll(page, take);
	Check(!r.holderRight && !r.handedOver, "the grip over the page, not at its end: no handover");
}

// A book read from the hand that holds it (vr/HeldBookRead.h, spec section
// 36), frame by frame: the page is placed in that hand on the very first
// frame the menus are up - never in the off hand first and then moved (a
// jump between the hands would be the flicker Nadi forbade, 2026-11-29).
void TestHeldBook() {
	std::printf("Opened by a book held in a hand:\n");
	for (int heldBy = 0; heldBy < 2; ++heldBy) {
		const bool weapon = heldBy == 1;
		for (int swapped = 0; swapped < 2; ++swapped) {
			TabletScrollState s;
			TabletScrollFrame f = Hands(0.40f, weapon ? false : true, weapon ? true : false);
			f.handsEmpty = false;
			f.heldBook = static_cast<signed char>(heldBy);
			f.rolesSwapped = swapped == 1;
			// Frame 0: the A pressed, no menu yet.
			TabletScrollResult r = StepTabletScroll(s, f);
			Check(r.phase == TabletScrollPhase::Idle && !r.menuKey, "frame 0: the A, no menu yet - idle, no key sent");
			// Frame 1: the book menu up and the tablet placed.
			f = InMenu(f);
			f.tabletUp = true;
			r = StepTabletScroll(s, f);
			Check(r.phase == TabletScrollPhase::Held && r.holderRight == weapon && !r.menuKey,
			      weapon ? "frame 1: held by the weapon hand on its first frame up, no key sent"
			             : "frame 1: held by the off hand on its first frame up, no key sent");
			bool same = true;
			for (int frame = 2; frame < 60; ++frame) {
				r = StepTabletScroll(s, f);
				same = same && r.phase == TabletScrollPhase::Held && r.holderRight == weapon && !r.menuKey;
			}
			Check(same, "frames 2-59: the same hand on every frame");
			f.heldBook = -1;  // the held read ended (Take, or the hold opened) while the menus are still up
			r = StepTabletScroll(s, f);
			Check(r.holderRight == weapon, "the read's end under the menus: the holder stays - decided once");
			f = Hands(0.40f, false, false);
			r = StepTabletScroll(s, f);
			Check(r.phase == TabletScrollPhase::AwaitRelease && !r.menuKey, "the menus closed: let go, no key sent");
		}
	}
	TabletScrollState b;
	TabletScrollFrame f = InMenu(Hands(0.40f, false, true));
	f.handsEmpty = false;
	f.tabletUp = true;
	TabletScrollResult r = StepTabletScroll(b, f);
	Check(!r.holderRight, "no held book (heldBook -1): the B's rule, the off hand, grips or not");

	// Read twice without letting go: the first read's close leaves the scroll
	// waiting for both grips to open (AwaitRelease) - the hand still holds the
	// book. The second read's page must still be in that hand on its first frame.
	TabletScrollState twice;
	f = Hands(0.40f, false, true);
	f.handsEmpty = false;
	f.heldBook = 1;
	StepTabletScroll(twice, f);
	f = InMenu(f);
	f.tabletUp = true;
	StepTabletScroll(twice, f);  // the first read, held by the weapon hand
	f = Hands(0.40f, false, true);
	f.handsEmpty = false;
	f.heldBook = 1;
	r = StepTabletScroll(twice, f);  // closed, the grip still closed on the book
	Check(r.phase == TabletScrollPhase::AwaitRelease, "the first read closed, the grip closed: waiting for release");
	f.heldBook = -1;
	r = StepTabletScroll(twice, f);
	Check(r.phase == TabletScrollPhase::AwaitRelease, "the read over, the grip still closed: still waiting");
	f.heldBook = 1;  // the A again
	r = StepTabletScroll(twice, f);
	Check(r.phase == TabletScrollPhase::AwaitRelease, "the A again, no menu yet: waiting");
	f = InMenu(f);
	f.tabletUp = true;
	r = StepTabletScroll(twice, f);
	Check(r.phase == TabletScrollPhase::Held && r.holderRight && !r.menuKey,
	      "the second read's first frame up: held by the weapon hand again, no key sent");
	TabletScrollState waitB;
	f = Hands(0.40f, false, true);
	f.handsEmpty = false;
	waitB.phase = TabletScrollPhase::AwaitRelease;
	f = InMenu(f);
	f.tabletUp = true;
	r = StepTabletScroll(waitB, f);
	Check(r.phase == TabletScrollPhase::AwaitRelease, "waiting, the menus up by the B (no held book): as before");
}

// Nadi's five tries of the Windows run of 2026-11-27 (OBVR.log 5815-5868):
// each the controllers where the Holster line at the same grips put them
// (right, forward, up from the eyes, metres), the drawn palms as far apart as
// the refusal said. His ring: 2 cm right, 2 cm behind the eyes' plane, 23 cm
// down, 20 cm across (his live INI). The palms' middle 10 cm back towards him
// and 8 cm under the controllers' [G - the log has the palms' distance, not
// their place]; the second grip 0.1 s after the first [G - not logged]. The
// rules before this change refused these five frames as the run did: 0.24,
// 0.06 out of the ring, 0.24, 0.29, 0.00 s.
struct LoggedTry {
	const char* what;
	NiPoint3 leftController;  // right, forward, up from the eyes
	NiPoint3 rightController;
	float palmLeftRight;      // the palms' right (body frame), left hand
	float palmRightRight;     // and right hand
	float palmsApart;         // the drawn palms' distance as logged
};

NiPoint3 FromEyes(const NiPoint3& body) { return NiPoint3{body.x, body.z, -body.y}; }

TabletScrollFrame TryFrame(const LoggedTry& t, bool leftGrip, bool rightGrip, float pull = 0.0f) {
	TabletScrollFrame f = Hands(0.0f, leftGrip, rightGrip);
	f.ring = NiPoint3{0.02f, -0.02f, -0.23f};
	f.ringRadius = 0.20f;
	f.fullMetres = 0.34f;
	f.dt = 0.1f;
	f.leftController = FromEyes(t.leftController + NiPoint3{-0.5f * pull, 0.0f, 0.0f});
	f.rightController = FromEyes(t.rightController + NiPoint3{0.5f * pull, 0.0f, 0.0f});
	const NiPoint3 mid = (t.leftController + t.rightController) * 0.5f;
	f.left = FromEyes(NiPoint3{t.palmLeftRight - 0.5f * pull, mid.y - 0.10f, mid.z - 0.08f});
	f.right = FromEyes(NiPoint3{t.palmRightRight + 0.5f * pull, mid.y - 0.10f, mid.z - 0.08f});
	return f;
}

const LoggedTry kHisTries[5] = {
	{"try 1 (refused: the palms 0.24 m apart)", {-0.04f, -0.01f, -0.23f}, {0.05f, -0.03f, -0.24f}, -0.115f, 0.125f, 0.24f},
	{"try 2 (refused: a palm 0.06 m outside the ring)", {0.04f, 0.31f, -0.24f}, {0.10f, 0.29f, -0.23f}, -0.05f, 0.13f, 0.18f},
	{"try 3 (refused: the palms 0.24 m apart)", {-0.04f, -0.07f, -0.22f}, {0.03f, -0.04f, -0.22f}, -0.125f, 0.115f, 0.24f},
	{"try 4 (refused: the palms 0.29 m apart)", {-0.03f, 0.07f, -0.37f}, {-0.02f, 0.08f, -0.38f}, -0.17f, 0.12f, 0.29f},
	{"try 5 (refused: 0.00 s with open grips)", {-0.03f, 0.01f, -0.17f}, {0.01f, 0.03f, -0.18f}, -0.09f, 0.07f, 0.16f},
};

void TestHisTries() {
	std::printf("Nadi's five tries of 2026-11-27 begin it:\n");
	for (const LoggedTry& t : kHisTries) {
		const TabletScrollFrame open = TryFrame(t, false, false);
		Check(Near(Distance(open.left, open.right), t.palmsApart, 0.005f), "  the palms as far apart as logged");
		TabletScrollState s;
		StepTabletScroll(s, open);
		StepTabletScroll(s, TryFrame(t, true, false));
		TabletScrollResult r = StepTabletScroll(s, TryFrame(t, true, true));
		Check(r.phase == TabletScrollPhase::Unrolling && r.menuKey && r.refused == TabletScrollRefusal::None, t.what);
		r = StepTabletScroll(s, InMenu(TryFrame(t, true, true, 0.20f)));
		Check(r.phase == TabletScrollPhase::Unrolling && r.amount == 1.0f, "  pulled 20 cm further apart: fully open");
	}
	// Try 2's palms as the run refused them: the right one 6 cm outside the ring.
	const TabletScrollFrame two = TryFrame(kHisTries[1], true, true);
	const float l = OutsideRing(two, two.left);
	const float r = OutsideRing(two, two.right);
	Check(Near(l > r ? l : r, 0.06f, 0.005f), "try 2's further palm 0.06 m outside the ring, as logged");
}

// What the handover's gate reads of the scroll (vr/GripClaim.h): where the
// gesture can begin, the frame it began, both grips open.
void TestZone() {
	std::printf("The gesture's zone, for the handover's gate:\n");
	TabletScrollState s;
	TabletScrollResult r = StepTabletScroll(s, Hands(0.12f, false, false));
	Check(r.zone && r.gripsOpen && !r.began, "empty hands together at the ring, grips open: in the zone");
	r = StepTabletScroll(s, Hands(0.12f, true, false));
	Check(r.zone && !r.gripsOpen && !r.began, "one grip closed there: in the zone, waiting for the other");
	r = StepTabletScroll(s, Hands(0.12f, true, true));
	Check(r.began && r.phase == TabletScrollPhase::Unrolling, "the second grip: began, this frame only");
	r = StepTabletScroll(s, InMenu(Hands(0.20f, true, true)));
	Check(!r.began && !r.zone, "unrolling, the menus up: no begin, no zone");

	const char* what[5] = {"the tablet off: out of the zone", "a hand holding something: out of the zone",
	                       "the controllers 30 cm apart: out of the zone", "together at the hip: out of the zone",
	                       "another menu up: out of the zone"};
	for (int i = 0; i < 5; ++i) {
		TabletScrollState o;
		TabletScrollFrame f = Hands(i == 2 ? 0.30f : 0.12f, true, false);
		f.allowed = i != 0;
		f.handsEmpty = i != 1;
		if (i == 3) {
			f.left.y = f.right.y = f.leftController.y = f.rightController.y = -0.80f;
		}
		f.menuMode = i == 4;
		Check(!StepTabletScroll(o, f).zone, what[i]);
	}
	TabletScrollState lost;
	TabletScrollFrame f = Hands(0.12f, true, false);
	f.tracked = false;
	Check(!StepTabletScroll(lost, f).zone, "a hand lost: out of the zone");
}

// The sides switched during the gesture (a handover that slipped through):
// the grips are read in the frame's roles, so the hand that keeps its grip
// holds it whichever role it has now (2026-11-28, the second run's rule).
void TestSidesSwitched() {
	std::printf("The sides switched during the gesture:\n");
	TabletScrollState s;
	StepTabletScroll(s, Hands(0.12f, false, false));
	StepTabletScroll(s, Hands(0.12f, false, true));
	TabletScrollFrame f = Hands(0.12f, true, true);
	f.rolesSwapped = true;  // the sides switched in between: the frame's hands swapped
	StepTabletScroll(s, f);
	f = InMenu(Hands(0.45f, true, true));
	f.rolesSwapped = true;
	StepTabletScroll(s, f);
	f = InMenu(Hands(0.45f, false, true));
	f.rolesSwapped = true;
	TabletScrollResult r = StepTabletScroll(s, f);
	Check(r.phase == TabletScrollPhase::Held && r.holderRight,
	      "the frame's right role kept its grip: held by it - the hand that kept its grip, whatever the switch");

	TabletScrollState left;
	f = Hands(0.12f, false, false);
	f.rolesSwapped = true;  // left-handed all along
	StepTabletScroll(left, f);
	f = Hands(0.12f, true, true);
	f.rolesSwapped = true;
	StepTabletScroll(left, f);
	f = InMenu(Hands(0.45f, true, true));
	f.rolesSwapped = true;
	StepTabletScroll(left, f);
	f = InMenu(Hands(0.45f, true, false));
	f.rolesSwapped = true;
	r = StepTabletScroll(left, f);
	Check(r.phase == TabletScrollPhase::Held && !r.holderRight, "left-handed, the off hand kept its grip: the off hand");
}
// Rolled up or back with its close sent: nothing of it shown while the menus
// are still up (vr::TabletDrawnShare), until menu mode is over.
void TestRolledUp() {
	std::printf("Rolled up, the close sent:\n");
	TabletScrollState s;
	Begin(s, 0.12f);
	TabletScrollResult r = StepTabletScroll(s, InMenu(Hands(0.45f, true, true)));
	Check(!r.rolledUp, "unrolling: not rolled up");
	r = StepTabletScroll(s, InMenu(Hands(0.45f, true, false)));
	Check(!r.rolledUp && r.phase == TabletScrollPhase::Held, "held: not rolled up");
	TabletScrollFrame f = InMenu(Hands(0.30f, true, true));
	f.freeEndValid = true;
	f.freeEnd = f.right;
	StepTabletScroll(s, f);
	r = StepTabletScroll(s, InMenu(Hands(0.13f, true, true)));
	Check(!r.menuKey && !r.rolledUp && r.amount > 0.0f, "back where it began: rolling up by itself, still shown");
	r = StepTabletScroll(s, InMenu(Hands(0.13f, true, true)));
	Check(r.menuKey && r.rolledUp, "rolled up and the key sent: rolled up, the same frame");
	r = StepTabletScroll(s, InMenu(Hands(0.13f, true, true)));
	Check(r.rolledUp, "the menus still up (their fade): still rolled up");
	r = StepTabletScroll(s, Hands(0.13f, true, true));
	Check(!r.rolledUp, "menu mode over: no longer");

	TabletScrollState back;
	Begin(back, 0.12f);
	StepTabletScroll(back, InMenu(Hands(0.25f, true, true)));
	r = StepTabletScroll(back, InMenu(Hands(0.25f, true, false)));
	Check(!r.rolledUp && r.betweenHands && r.amount > 0.4f, "let go half open: still shown, rolling up by itself");
	for (int i = 0; i < 4; ++i) {
		r = StepTabletScroll(back, InMenu(Hands(0.25f, true, false)));
	}
	Check(r.rolledUp && r.menuKey, "rolled up: the key sent, nothing shown");

	TabletScrollState owed;
	Begin(owed, 0.12f);
	r = StepTabletScroll(owed, Hands(0.12f, true, false));
	Check(r.rolledUp, "rolled back before the menus came: rolled up");
	r = StepTabletScroll(owed, InMenu(Hands(0.12f, true, false)));
	Check(r.menuKey && r.rolledUp, "the menus come and the owed close goes: still nothing shown");

	TabletScrollState b;
	f = InMenu(Hands(0.40f, false, false));
	f.tabletUp = true;
	r = StepTabletScroll(b, f);
	Check(!r.rolledUp, "opened by the B: not rolled up");
	r = StepTabletScroll(b, Hands(0.40f, false, false));
	Check(!r.rolledUp, "closed by the B: not rolled up (the B's close is its own)");
}

void TestPracticePage() {
	HandModeFrame f;
	f.left.valid = f.right.valid = f.headValid = true;
	f.left.position = {-0.14f, -0.3f, -0.45f};
	f.right.position = {0.14f, -0.3f, -0.45f};
	HandSettings settings;
	settings.handGripUpMetres = settings.handGripForwardMetres = 0;
	settings.tablet.widthMetres = 0.4f;
	settings.tablet.tiltDegrees = 0;
	InventoryPractice s;
	for (auto step : {PracticeStep::Ready, PracticeStep::Retry, PracticeStep::Done}) {
		s.step = step;
		s.scroll.amount = 1;
		Check(!PlacePracticePage(s, f, settings).visible, "no stale page on entry, retry or completion");
	}
	s.step = PracticeStep::Pull;
	s.scroll.amount = 0;
	Check(PlacePracticePage(s, f, settings).visible, "the first grip shows a sliver of paper");
	s.scroll.amount = 0.5f;
	auto p = PlacePracticePage(s, f, settings);
	Check(p.visible && Near(p.width, 0.2f) && Near(p.bounds.uMin, .25f) && Near(p.bounds.uMax, .75f) &&
	          Near(p.bounds.vMin, 0) && Near(p.bounds.vMax, 1), "half open uncovers the middle without squeezing the page");
	Check(Near(p.pose.m[0][3], 0) && Near(p.pose.m[1][3], -.3f) && Near(p.pose.m[2][3], -.45f) &&
	          Near(p.pose.m[2][2], 1), "absolute pose between the palms, facing the player");
	f.rolesSwapped = true;
	const auto left = f.left;
	f.left = f.right;
	f.right = left;
	s.step = PracticeStep::Open;
	s.scroll.amount = 1;
	p = PlacePracticePage(s, f, settings);
	Check(p.visible && Near(p.width, .4f) && Near(p.bounds.uMin, 0) && Near(p.bounds.uMax, 1) &&
	          Near(p.pose.m[0][0], 1), "full page stays readable with roles swapped");
	s.scroll.amount = .5f;
	settings.tablet.unroll = TabletUnroll::Vertical;
	f.left.position = {0, -.1f, -.4f};
	f.right.position = {0, -.4f, -.4f};
	p = PlacePracticePage(s, f, settings);
	Check(p.visible && Near(p.width, .4f) && Near(p.bounds.vMin, .25f) && Near(p.bounds.vMax, .75f) &&
	          Near(p.pose.m[1][3], -.25f), "vertical close crops top and bottom");
	f.headValid = false;
	Check(!PlacePracticePage(s, f, settings).visible, "tracking loss hides the paper immediately");
}

void TestPractice() {
	using P = PracticeStep;
	InventoryPractice s;
	auto step = [&](float distance, bool left, bool right) {
		auto f = Hands(distance, left, right);
		f.allowed = f.handsEmpty = false;
		f.menuMode = true;
		return StepPractice(s, f);
	};
	Check(step(.1f, true, true) == P::Retry, "grips carried over from placement need releasing");
	Check(step(.1f, false, false) == P::Ready, "empty hands ready");
	Check(step(.5f, true, true) == P::Retry, "too far apart");
	step(.1f, false, false);
	auto outside = Hands(.1f, true, true);
	outside.ring.x = 1;
	Check(StepPractice(s, outside) == P::Retry, "use the saved ring");
	step(.1f, false, false);
	Check(step(.1f, true, false) == P::Ready && step(.1f, true, true) == P::Pull, "both grips needed");
	Check(step(.24f, true, true) == P::Pull && step(.1f, true, true) == P::Retry, "short pull cannot finish");
	step(.1f, false, false);
	step(.1f, true, true);
	Check(step(.6f, true, true) == P::Open && step(.6f, true, false) == P::Retry, "release cannot fake a close");
	step(.1f, false, false);
	step(.1f, true, true);
	auto lost = Hands(.1f, true, true);
	lost.tracked = false;
	Check(StepPractice(s, lost) == P::Retry && step(.1f, true, true) == P::Retry, "tracking loss needs a fresh grip");
	step(.1f, false, false);
	step(.1f, true, true);
	Check(step(.6f, true, true) == P::Open && step(.24f, true, true) == P::Open, "fully open, then closing");
	step(.1f, true, true);
	for (int i = 0; i < 20; ++i) step(.1f, true, true);
	Check(step(.1f, false, false) == P::Done, "closed and ready to advance");
}

}  // namespace

int main() {
	TestPracticePage();
	TestPractice();
	TestRolledUp();
	TestOpen();
	TestShort();
	TestRefused();
	TestSaysWhy();
	TestByButton();
	TestHeldBook();
	TestHandover();
	TestHisTries();
	TestZone();
	TestSidesSwitched();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
