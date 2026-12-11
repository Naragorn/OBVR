#pragma once

// A world that stops drawing (Nadi's Linux session of 2026-12-10: after an
// apple eaten at the mouth the world stayed black, only the hands drew, until
// the game was quit; the session's GPU capture had the scene pass at 0.35 ms
// against 2.99 before - the world was not drawn at all, nothing dimmed it).
// Not reproduced in the harness (eat-at-mouth.txt, pause-return-world.txt,
// 2026-12-11), so this watch writes down what the frame looked like the first
// time it happens: render/EmptyWorldWatch.h.
//
// The rule: with no menu up, a world render whose draw calls fall under a
// fifth of the usual for kEmptyFrames frames in a row is "empty". The usual
// is a slow average of the renders that were not empty; menus neither feed it
// nor count (the game draws its snapshot behind them). Said at most
// kEmptyReportsMost times a session, and again only after the world drew.
//
// Pure; empty_world_test.

#include "core/Types.h"

namespace obvr::render {

inline constexpr float kEmptyShare = 0.2f;        // under this share of the usual: empty
inline constexpr float kUsualLeast = 150.0f;      // a usual under this is no world to judge
inline constexpr UInt32 kEmptyFrames = 90;        // about a second at 72-90 Hz
inline constexpr UInt32 kEmptyReportsMost = 3;
inline constexpr float kUsualFollow = 0.02f;      // the average's step towards a new render

struct EmptyWorldWatch {
	float usual = 0.0f;
	UInt32 emptyFrames = 0;
	UInt32 reports = 0;
	bool said = false;  // said for this stretch; re-armed when the world draws again
};

// One world render: its draw calls and whether a menu is up. True on the
// frame the stretch is to be written down.
inline bool StepEmptyWorld(EmptyWorldWatch& w, UInt32 draws, bool menuUp) {
	if (menuUp) {
		w.emptyFrames = 0;
		return false;
	}
	const float d = static_cast<float>(draws);
	const bool judged = w.usual >= kUsualLeast;
	if (judged && d < w.usual * kEmptyShare) {
		++w.emptyFrames;
		if (w.emptyFrames >= kEmptyFrames && !w.said && w.reports < kEmptyReportsMost) {
			w.said = true;
			++w.reports;
			return true;
		}
		return false;
	}
	w.usual = w.usual <= 0.0f ? d : w.usual + (d - w.usual) * kUsualFollow;
	w.emptyFrames = 0;
	w.said = false;
	return false;
}

}  // namespace obvr::render
