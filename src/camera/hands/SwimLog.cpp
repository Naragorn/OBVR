#include "camera/hands/SwimLog.h"

#include "core/Log.h"
#include "core/MathFns.h"
#include "game/PlayerTeleport.h"
#include "game/SwimStep.h"

namespace obvr::camera::hands {

namespace {

void LogStroke(SwimLogPrint& p, const vr::SwimStrokeTally& t) {
	++p.strokeNumber;
	if (p.strokeLines == 0) {
		return;
	}
	--p.strokeLines;
	OBVR_LOG("Swim: stroke %u - %s, %.2f s (its pull counted %.2f s), the hands up to %.2f m/s, the pull asked up to "
	         "%.0f units a second; the glide %.0f before, %.0f after; the player's move given %.0f units by the arms, "
	         "%.0f by the game's own step, %.0f applied (%u moves)",
	         p.strokeNumber, vr::SwimHandsName(t.hands), static_cast<double>(t.seconds),
	         static_cast<double>(t.pullSeconds), static_cast<double>(t.handPeak), static_cast<double>(t.pullPeak),
	         static_cast<double>(t.glideBefore), static_cast<double>(t.glideAfter), static_cast<double>(t.move.arms),
	         static_cast<double>(t.move.engine), static_cast<double>(t.move.applied), t.move.moves);
}

void LogSummary(SwimLogPrint& p, const vr::SwimSessionTally& s, float unitsPerMetre) {
	if (p.summaryLines == 0) {
		return;
	}
	--p.summaryLines;
	const float k = unitsPerMetre > 0.0f ? 1.0f / unitsPerMetre : 0.0f;
	NiPoint3 feet{0.0f, 0.0f, 0.0f};
	const bool feetKnown = p.feetInKnown && game::ReadPlayerFeet(feet);
	const NiPoint3 d = feet - p.feetIn;
	OBVR_LOG("Swim: out of the water after %.1f s - %u stroke(s), %u with both hands; the arms asked %.1f m, the game's "
	         "own step %.1f m (the stick, or the push that shows the game a swimmer), %.1f m applied in %u moves; the "
	         "feet %.1f m from where the swim began%s",
	         static_cast<double>(s.seconds), s.strokes, s.bothHands, static_cast<double>(s.move.arms * k),
	         static_cast<double>(s.move.engine * k), static_cast<double>(s.move.applied * k), s.move.moves,
	         static_cast<double>(feetKnown ? math::Sqrt(d.LengthSquared()) * k : -1.0f),
	         feetKnown ? "" : " (not read: -1)");
}

}  // namespace

void LogSwimFrame(SwimLogPrint& p, bool swimming, const vr::SwimInput& in, const vr::SwimBusyInput& busy,
                  const vr::SwimState& stroke, const vr::SwimVerdict& verdict, float unitsPerMetre) {
	const vr::SwimMoveTotals move = game::TakeSwimMoveTotals();
	bool closedBusy[2];
	for (int i = 0; i < 2; ++i) {
		closedBusy[i] = swimming && in.hand[i].tracked && in.hand[i].grip && in.hand[i].busy;
	}
	const vr::SwimLogEvents e =
		vr::StepSwimLog(p.tally, swimming, vr::SwimHeldMask(stroke), verdict, move, closedBusy, in.dt);
	if (e.entered) {
		p.feetInKnown = game::ReadPlayerFeet(p.feetIn);
		p.strokeNumber = 0;
	}
	if (e.strokeEnded) {
		LogStroke(p, e.stroke);
	}
	for (int i = 0; i < 2; ++i) {
		if (e.refused[i] && p.refusalLines > 0) {
			--p.refusalLines;
			OBVR_LOG("Swim: the %s's grip closed but holds no water - %s",
			         i == 0 ? "weapon hand" : "other hand", vr::SwimBusyWhyText(vr::SwimBusyReason(busy, i == 1)));
		}
	}
	if (e.left) {
		LogSummary(p, e.session, unitsPerMetre);
	}
}

}  // namespace obvr::camera::hands
