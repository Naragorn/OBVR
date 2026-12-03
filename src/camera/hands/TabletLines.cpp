#include "camera/hands/TabletLines.h"

#include <cstdio>

#include "core/Log.h"
#include "vr/HandInput.h"
#include "vr/TabletScroll.h"
#include "vr/TabletTabs.h"

namespace obvr::camera::hands {

namespace {

// What a hand holds, as the scroll's gate read it (vr::ScrollFrameOf).
const char* HeldWords(const vr::HandModeFrame& frame) {
	if (vr::WeaponInHand(frame)) {
		return "the weapon drawn";
	}
	if (frame.torchHeld) {
		return "a torch";
	}
	if (frame.holdingObject) {
		return "a thing held";
	}
	return frame.bothHandsOnHandle ? "both hands on a handle" : "not read";
}

// Both grips closed with the hands together and the scroll not begun: why,
// with the measure that refused it (vr/TabletScroll.h, ScrollRefusal) - a
// gesture that does nothing and says nothing cannot be learned or tuned.
void LogScrollRefusal(TabletLinesState& s, const vr::HandModeResult& hand, const vr::HandModeFrame& frame) {
	const auto why = static_cast<vr::TabletScrollRefusal>(hand.tabletRefusal);
	if (why == vr::TabletScrollRefusal::None || s.refusalLines == 0) {
		return;
	}
	--s.refusalLines;
	const vr::TabletScrollLimits l;
	const double by = static_cast<double>(hand.tabletRefusedBy);
	char reason[160];
	switch (why) {
	case vr::TabletScrollRefusal::NotAllowed:
		std::snprintf(reason, sizeof(reason), "the tablet is off, the player not in the world, or OBVR's own menu up");
		break;
	case vr::TabletScrollRefusal::HandsHold:
		std::snprintf(reason, sizeof(reason), "a hand holds something (%s)", HeldWords(frame));
		break;
	case vr::TabletScrollRefusal::Apart:
		std::snprintf(reason, sizeof(reason), "the controllers %.2f m apart (at most %.2f)", by,
		              static_cast<double>(l.togetherMetres));
		break;
	case vr::TabletScrollRefusal::OutOfRing:
		std::snprintf(reason, sizeof(reason), "the hands' middle %.2f m past the inventory ring (its reach and %.2f)", by,
		              static_cast<double>(l.ringMarginMetres));
		break;
	case vr::TabletScrollRefusal::Late:
		std::snprintf(reason, sizeof(reason), "the second grip %.2f s after the first (at most %.2f)", by,
		              static_cast<double>(l.pairSeconds));
		break;
	default:
		std::snprintf(reason, sizeof(reason), "the hands not tracked");
		break;
	}
	OBVR_LOG("Tablet: both grips closed with the hands together, the scroll not begun - %s", reason);
}

}  // namespace

void SayTabletState(TabletLinesState& s, const vr::HandModeResult& hand, const vr::HandModeFrame& frame, bool inScene,
                    bool rolesSwapped) {
	if (hand.menuOnTablet && hand.tabletTab != s.showedTab) {
		OBVR_LOG("Tablet: the %s tab chosen", vr::TabletTabName(hand.tabletTab));
	}
	s.showedTab = hand.menuOnTablet ? hand.tabletTab : vr::TabletTab::Page;
	// The scroll (vr/TabletScroll.h), said as it changes.
	LogScrollRefusal(s, hand, frame);
	if (hand.tabletMenuKey) {
		OBVR_LOG("Tablet: the scroll sends the menu key (%s)", frame.menuMode ? "the menus close" : "the menus open");
		// The fists up count as empty hands (vr::WeaponInHand): said, so a run shows the gate let them through.
		if (!frame.menuMode && frame.meleeHeld && !vr::WeaponInHand(frame) && s.fistLines > 0) {
			--s.fistLines;
			OBVR_LOG("Tablet: the scroll began with the fists drawn - the hands hold nothing");
		}
	}
	const bool between = hand.tabletSpansHands;
	if (between != s.wasBetween) {
		OBVR_LOG("Tablet: %s", between ? "unrolling between the hands" : "no longer between the hands");
	}
	s.wasBetween = between;
	// Taken by the free hand at its free end (vr/TabletScroll.h): in that hand now.
	if (hand.tabletHandedOver) {
		OBVR_LOG("Tablet: handed over - the %s hand's grip took its free end, in that hand now (on the %s controller), "
		         "the other points and taps",
		         hand.tabletHolderRight ? "weapon" : "off",
		         vr::PhysicalLeftOf(!hand.tabletHolderRight, rolesSwapped) ? "left" : "right");
	}
	// The hand that kept its grip as the other let go holds it (vr/TabletHolder.h):
	// said when that is the weapon hand, with its controller.
	if (hand.tabletHolderRight != s.wasRight) {
		OBVR_LOG("Tablet: %s",
		         !hand.tabletHolderRight                  ? "not in the weapon hand"
		         : vr::PhysicalLeftOf(false, rolesSwapped) ? "kept by the weapon hand - on the left controller"
		                                                  : "kept by the weapon hand - on the right controller");
	}
	s.wasRight = hand.tabletHolderRight;
	if (hand.menuOnTablet != s.wasUp) {
		s.wasUp = hand.menuOnTablet;
		// Which controller holds it, said with the open (vr/TabletHolder.h).
		const bool onLeft = vr::PhysicalLeftOf(!hand.tabletHolderRight, rolesSwapped);
		OBVR_LOG("Tablet: %s%s", hand.menuOnTablet ? (inScene ? "in the off hand, drawn into the eyes"
		                                                     : "in the off hand, as an overlay")
		                                           : "put down - the menus as before",
		         !hand.menuOnTablet ? "" : (onLeft ? " - on the left controller" : " - on the right controller"));
	}
}

void SayRollUp(TabletLinesState& s, const vr::HandModeResult& hand, float dt) {
	const bool rolling = hand.tabletRollingBack;
	if (rolling && !s.rolling && s.rollLines > 0) {
		--s.rollLines;
		OBVR_LOG("Tablet: rolling up by itself from %.2f open - over %.2f s, the menus kept up until it is rolled up",
		         static_cast<double>(hand.tabletShare),
		         static_cast<double>(hand.tabletShare * vr::kTabletUnrollSeconds));
	}
	if (!rolling && s.rolling && s.rollLines > 0) {
		--s.rollLines;
		if (hand.tabletMenuKey) {
			OBVR_LOG("Tablet: rolled up by itself in %u frame(s) (%.0f ms) - only now the menus' close sent", s.rollFrames,
			         1000.0 * static_cast<double>(s.rollSeconds));
		} else if (hand.tabletShare >= 0.0f && !hand.tabletRolledUp) {
			OBVR_LOG("Tablet: taken again at %.2f open after %u frame(s) of rolling up - on from there, no jump",
			         static_cast<double>(hand.tabletShare), s.rollFrames);
		} else {
			OBVR_LOG("Tablet: the roll-up ended after %u frame(s) - the menus closed another way", s.rollFrames);
		}
	}
	s.rollFrames = rolling ? s.rollFrames + 1 : 0;
	s.rollSeconds = rolling ? s.rollSeconds + dt : 0.0f;
	s.rolling = rolling;
}

void SayStandIn(TabletLinesState& s, bool standIn, UInt32 serial) {
	if (standIn && !s.standIn && s.standLines > 0) {
		--s.standLines;
		OBVR_LOG("Tablet: the eyes missed it at the tablet's frame %u - the overlay stands in this same frame, with the "
		         "menus' picture it was handed all along",
		         serial);
	}
	if (!standIn && s.standIn && s.standLines > 0) {
		--s.standLines;
		OBVR_LOG("Tablet: the overlay stood in for %u frame(s), up to the tablet's frame %u", s.standFrames, serial);
	}
	s.standFrames = standIn ? s.standFrames + 1 : 0;
	s.standIn = standIn;
}

void SayBookWait(TabletLinesState& s, bool waiting, bool unread, bool placed, float dt) {
	if (!waiting && s.bookWaiting && s.bookLines > 0) {
		--s.bookLines;
		if (placed) {
			OBVR_LOG("Tablet: the book's page read after %u frame(s) (%.0f ms) - nothing of it shown before, not the "
			         "room's panel either",
			         s.bookFrames, 1000.0 * static_cast<double>(s.bookSeconds));
		} else if (unread) {
			OBVR_LOG("Tablet: the book's page not read in %.0f ms (%u frame(s)) - the menus' panel takes it",
			         1000.0 * static_cast<double>(s.bookSeconds), s.bookFrames);
		} else {
			OBVR_LOG("Tablet: the book closed before its page was read (%u frame(s))", s.bookFrames);
		}
	}
	s.bookFrames = waiting ? s.bookFrames + 1 : 0;
	s.bookSeconds = waiting ? s.bookSeconds + dt : 0.0f;
	s.bookWaiting = waiting;
}

void SayUnrollKept(TabletLinesState& s, const vr::UnrollClockState& before, bool inHand) {
	if (inHand && before.gapSeconds > 0.0f && before.seconds > 0.0f && s.unrollLines > 0) {
		--s.unrollLines;
		OBVR_LOG("Tablet: back in the hand after %.0f ms without it - its unroll kept (%.2f s up), not run again",
		         1000.0 * static_cast<double>(before.gapSeconds), static_cast<double>(before.seconds));
	}
}

void SayCursorKept(TabletLinesState& s, bool keptByLatch, bool menuUp) {
	if (keptByLatch && !s.cursorSaid && s.cursorLines > 0) {
		--s.cursorLines;
		OBVR_LOG("Menu cursor: the beam gone with the menu up - the game's cursor kept hidden until the menu closes "
		         "(it showed again on such frames before)");
	}
	s.cursorSaid = menuUp && (s.cursorSaid || keptByLatch);
}

}  // namespace obvr::camera::hands
