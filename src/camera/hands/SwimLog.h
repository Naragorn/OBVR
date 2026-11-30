#pragma once

// The swimmer's log lines (vr/SwimLog.h decides what to say): a line a
// stroke, one when a closed grip holds no water and why, a summary on leaving
// the water. Each kind with a budget for the run; nothing a frame.

#include "core/Types.h"
#include "game/NiMath.h"
#include "vr/SwimLog.h"

namespace obvr::camera::hands {

struct SwimLogPrint {
	vr::SwimLogState tally;
	NiPoint3 feetIn{0.0f, 0.0f, 0.0f};  // where the swim began
	bool feetInKnown = false;
	UInt32 strokeNumber = 0;
	UInt32 strokeLines = 400;
	UInt32 refusalLines = 60;
	UInt32 summaryLines = 60;
};

// One frame, after the stroke's step: `in` the hands as the stroke read them,
// `busy` what they hold, `stroke` the stroke's state after it.
void LogSwimFrame(SwimLogPrint& p, bool swimming, const vr::SwimInput& in, const vr::SwimBusyInput& busy,
                  const vr::SwimState& stroke, const vr::SwimVerdict& verdict, float unitsPerMetre);

}  // namespace obvr::camera::hands
