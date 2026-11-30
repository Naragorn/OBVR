#pragma once

// The tablet's transitions said in the log, a bounded number of times a
// session (docs/flicker-inventory.md) - what a headset run reads to see each
// happen:
// - its state as it changes (moved out of camera/hands/ControlsOut.cpp)

#include "core/Types.h"
#include "vr/HandMode.h"

namespace obvr::camera::hands {

struct TabletLinesState {
	// The tab shown, the scroll between the hands, kept by the right hand, the
	// tablet up - each as last said - and the scroll's refusals left to say.
	vr::TabletTab showedTab = vr::TabletTab::Page;
	bool wasBetween = false;
	bool wasRight = false;
	bool wasUp = false;
	UInt32 refusalLines = 40;
};

// The tablet as it changes: the tab chosen, the scroll's refusals and its
// key, between the hands or not, the weapon hand keeping it, up or put down
// (and on which controller).
void SayTabletState(TabletLinesState& s, const vr::HandModeResult& hand, const vr::HandModeFrame& frame, bool inScene,
                    bool rolesSwapped);


}  // namespace obvr::camera::hands
