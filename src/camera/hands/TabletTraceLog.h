#pragma once

// The tablet's per-frame trace in the log ([Debug] TabletTrace, vr/TabletTrace.h;
// docs/flicker-inventory.md TAB-15). A frame is said once its submit is
// known: the hand step of frame N starts its record (the eyes' captures of
// frame N, the tablet's state the step decided), the next step finishes it
// with what frame N's submit did with the overlay (render::HudSubmitSeen) and
// hands it to the trace, which says the frames around each change. Off, it
// costs a flag's read a frame.

#include "core/Types.h"
#include "render/HudLayer.h"
#include "vr/TabletTrace.h"

namespace obvr::camera::hands {

struct TabletTraceLogState {
	vr::TabletTraceState trace;
	vr::TabletTraceFrame pending;  // this frame's, its overlay still to come
	bool havePending = false;
	UInt32 submitsBefore = 0;  // the submits counted when it was started
};

// The record started last frame finished with that frame's submit, judged and
// said as the trace plans; at a hand-script mark, the session's count so far.
void FinishTabletTrace(TabletTraceLogState& s, bool on, const render::HudSubmitSeen& submit, bool mark);

// This frame's record, its overlay to come.
void StartTabletTrace(TabletTraceLogState& s, bool on, const vr::TabletTraceFrame& frame, UInt32 submits);

}  // namespace obvr::camera::hands
