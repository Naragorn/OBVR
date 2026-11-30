#pragma once

// The tablet's transitions said in the log, a bounded number of times a
// session (docs/flicker-inventory.md) - what a headset run reads to see each
// happen:
// - its state as it changes (moved out of camera/hands/ControlsOut.cpp)
// - the overlay standing in the frame the eyes miss the tablet (NEW-1)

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
	// The overlay standing in for the eyes' tablet.
	bool standIn = false;
	UInt32 standFrames = 0;
	UInt32 standLines = 12;
};

// The tablet as it changes: the tab chosen, the scroll's refusals and its
// key, between the hands or not, the weapon hand keeping it, up or put down
// (and on which controller).
void SayTabletState(TabletLinesState& s, const vr::HandModeResult& hand, const vr::HandModeFrame& frame, bool inScene,
                    bool rolesSwapped);

// The overlay standing in for a tablet the eyes missed (`standIn`), at the
// tablet's frame `serial`: its start and how long.
void SayStandIn(TabletLinesState& s, bool standIn, UInt32 serial);

}  // namespace obvr::camera::hands
