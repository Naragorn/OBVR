#include "camera/hands/TabletTraceLog.h"

#include <cstdio>

#include "core/Log.h"
#include "game/MenuType.h"

namespace obvr::camera::hands {

namespace {

// Where the overlay hung at the frame's submit: none when no submit came
// since the record was started.
vr::TraceOverlay OverlayOf(const render::HudSubmitSeen& seen, UInt32 submitsBefore) {
	if (seen.submits == submitsBefore) {
		return vr::TraceOverlay::None;
	}
	if (!seen.shown) {
		return seen.primed ? vr::TraceOverlay::Primed : vr::TraceOverlay::Hidden;
	}
	return seen.onTablet ? vr::TraceOverlay::Tablet : (seen.onWrist ? vr::TraceOverlay::Wrist : vr::TraceOverlay::Room);
}

const char* EyesText(UInt8 eyes) {
	return eyes == 3 ? "both" : (eyes == 1 ? "the left only" : (eyes == 2 ? "the right only" : "none"));
}

void Say(const vr::TabletTraceFrame& f, vr::TraceChange why) {
	const vr::TraceWrong wrong = vr::JudgeTabletFrame(f);
	char what[192] = {};
	if (wrong != vr::TraceWrong::None) {
		std::snprintf(what, sizeof(what), "WRONG at frame %u - %s", f.frame, vr::TraceWrongText(wrong));
	} else {
		std::snprintf(what, sizeof(what), "frame %u", f.frame);
	}
	OBVR_LOG("Tablet trace: %s - %s%s%s%s%s%s, its share %.2f%s, in the eyes: %s, the overlay %s%s%s",
	         what, f.menuMode ? "menu mode" : "no menu",
	         f.menus ? ", the tablet's menus up (" : "", f.menus ? game::MenuIdName(f.page) : "", f.menus ? ")" : "",
	         f.placed ? ", in a hand" : "", f.closing ? ", closing" : (f.holds ? ", kept off" : ""),
	         static_cast<double>(f.share), f.whole ? " (whole)" : "", EyesText(f.eyes), vr::TraceOverlayText(f.overlay),
	         why != vr::TraceChange::None ? " - changed: " : "", why != vr::TraceChange::None ? vr::TraceChangeText(why) : "");
}

}  // namespace

void FinishTabletTrace(TabletTraceLogState& s, bool on, const render::HudSubmitSeen& submit, bool mark) {
	if (!on) {
		s.havePending = false;
		return;
	}
	if (s.havePending) {
		s.havePending = false;
		s.pending.overlay = OverlayOf(submit, s.submitsBefore);
		const vr::TraceSay say = vr::StepTabletTrace(s.trace, s.pending);
		for (UInt32 i = 0; i < say.count; ++i) {
			const UInt32 back = say.count - 1 - i;
			Say(vr::TraceFrameBack(s.trace, back), back == 0 ? say.why : vr::TraceChange::None);
		}
	}
	if (mark) {
		OBVR_LOG("Tablet trace: at the mark - %u frame(s) traced, %u of them wrong, %u line(s) of the session left",
		         s.trace.frames, s.trace.wrong, s.trace.linesLeft);
	}
}

void StartTabletTrace(TabletTraceLogState& s, bool on, const vr::TabletTraceFrame& frame, UInt32 submits) {
	if (!on) {
		return;
	}
	s.pending = frame;
	s.havePending = true;
	s.submitsBefore = submits;
}

}  // namespace obvr::camera::hands
