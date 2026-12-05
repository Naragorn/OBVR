#pragma once

// The load-edge probe ([Debug] LoadEdgeProbe; camera/LoadEdgeProbe.cpp): the
// frames right after a load, pictured and traced. Nadi saw a band of a texture
// or a colour across the top of the view for a few frames on entering The
// Count's Arms (2026-12-05, docs/flicker-inventory.md NEW-12); no run without
// SteamVR showed it, and it may be in either eye, in the HUD's overlay or in
// what the compositor made of the first late frames. So in the player's own
// session, from the first frame after every load, a window of kLoadEdgeFrames
// presented frames: both eyes and the HUD layer filmed small (the recorder's
// channels) into OBVR-LoadEdge\<slot>-<L|R|H>-NNNN.bmp, and one log line a
// frame of what the view, the HUD and the compositor did. The last `keep`
// loads are kept - a load's films go to slot load % keep - so a long session's
// disk use stays bounded.
//
// Pure: the window, the slots and the names - covered by load_edge_probe_test.

#include <cstddef>
#include <cstdio>

#include "core/Types.h"

namespace obvr::test {

inline constexpr UInt32 kLoadEdgeFrames = 45;  // about half a second at 90 Hz: the fade-in and past it
inline constexpr UInt32 kLoadEdgeMaxKeep = 8;

struct LoadEdgeProbe {
	bool wasLoading = false;
	UInt32 loads = 0;  // windows opened this session
	UInt32 load = 0;   // the running window's load
	UInt32 left = 0;   // frames still in it
	UInt32 next = 0;   // its next frame's index
};

struct LoadEdgeStep {
	bool open = false;     // this frame is in a window
	bool started = false;  // and the window opened with it
	UInt32 load = 0;
	UInt32 slot = 0;
	UInt32 index = 0;  // 0 .. kLoadEdgeFrames - 1
};

// The INI's value: 0 off, else the loads kept, at most kLoadEdgeMaxKeep.
inline UInt32 LoadEdgeKeep(UInt32 iniValue) { return iniValue > kLoadEdgeMaxKeep ? kLoadEdgeMaxKeep : iniValue; }

// One presented frame. A window opens on the first frame that does not load
// after one that did; a load closes a running window at once (its own window
// comes after it); keep 0 forgets the probe.
inline LoadEdgeStep StepLoadEdge(LoadEdgeProbe& p, UInt32 keep, bool loading) {
	LoadEdgeStep s;
	if (keep == 0) {
		p = LoadEdgeProbe{};
		return s;
	}
	if (loading) {
		p.wasLoading = true;
		p.left = 0;
		return s;
	}
	if (p.wasLoading) {
		p.wasLoading = false;
		p.load = p.loads++;
		p.left = kLoadEdgeFrames;
		p.next = 0;
		s.started = true;
	}
	if (p.left == 0) {
		return s;
	}
	s.open = true;
	s.load = p.load;
	s.slot = p.load % keep;
	s.index = p.next++;
	--p.left;
	return s;
}

// What a film of the probe shows: the recorder's channel and the letter in its
// mark ("<slot>-<letter>").
enum class LoadEdgeChannel : UInt32 { kLeftEye = 1, kRightEye = 2, kHudLayer = 3 };

inline char LoadEdgeLetter(LoadEdgeChannel c) {
	return c == LoadEdgeChannel::kLeftEye ? 'L' : c == LoadEdgeChannel::kRightEye ? 'R' : 'H';
}

inline void LoadEdgeMark(UInt32 slot, LoadEdgeChannel channel, char* out, std::size_t size) {
	if (out == nullptr || size == 0) {
		return;
	}
	std::snprintf(out, size, "%u-%c", slot, LoadEdgeLetter(channel));
}

}  // namespace obvr::test
