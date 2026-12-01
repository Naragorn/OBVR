#include "game/NativeMenuTrace.h"

#include "core/Config.h"
#include "core/Log.h"
#include "game/GuideTrack.h"
#include "game/HudTiles.h"
#include "game/NativeMenuHost.h"
#include "game/NativeMenuTraceLogic.h"

namespace obvr::game {
namespace {

// What the trace keeps: its budget, what it watches, and the host's state at its last tick (for the frame's line).
struct TraceState {
	NativeTraceBudget budget;
	NativeTraceWatch watch;
	NativeMenuTraceState last;
};
TraceState& Trace() {
	static TraceState s_trace;
	return s_trace;
}

// What the game holds now, read for a line.
struct Reading {
	const void* root = nullptr;
	UInt32 state = 0;
	UInt32 top = 0;
	UInt8 mode = 0;
	UInt8 fading = 0;
	bool modeRead = false;
};

Reading Read() {
	Reading r;
	r.root = native::GenericRoot();
	r.state = native::GenericMenuState(r.root);
	r.top = native::TopMenu();
	r.modeRead = native::InterfaceMode(r.mode, r.fading);
	return r;
}

bool OursInvolved(const Reading& r) {
	return Trace().last.ours != nullptr || (r.root != nullptr && r.root == Trace().last.released);
}

// The main menu's visible trait (0xFA1: 2 shown, 1 hidden), -1 with no main menu.
float MainMenuVisible() {
	const void* const tile = reinterpret_cast<const void*>(MainMenuRootTile());
	float value = -1.0f;
	if (tile == nullptr || !ReadTileNumber(tile, 0x0FA1, value)) {
		return -1.0f;
	}
	return value;
}

void Line(const char* where, const Reading& r) {
	const NativeMenuTraceState& l = Trace().last;
	OBVR_LOG("Native menus trace: frame %u %s - top 0x%03X, generic %08X state %u, ours %08X, let go %08X, interface "
	         "mode %d%s, main menu visible %.0f; settings %s, card %d, guide %d page %d window %d, comfort pending %d",
	         Trace().budget.frame, where, r.top, reinterpret_cast<UInt32>(r.root), r.state,
	         reinterpret_cast<UInt32>(l.ours), reinterpret_cast<UInt32>(l.released), r.modeRead ? r.mode : -1,
	         r.fading != 0 ? " (a menu fading)" : "", static_cast<double>(MainMenuVisible()),
	         l.settingsClosing ? "closing" : (l.settingsOpen ? "open" : "shut"), l.cardOpen ? 1 : 0, l.guideActive ? 1 : 0,
	         l.guidePage, l.guideWindowUp ? 1 : 0, l.comfortPending ? 1 : 0);
}

}  // namespace

void NoteNativeMenuChange(const char* what) {
	if (StartNativeTrace(Trace().budget, GetConfig().nativeMenuTrace)) {
		OBVR_LOG("Native menus trace: frame %u - %s", Trace().budget.frame, what != nullptr ? what : "a change");
	}
}

void TraceNativeMenuTick(const NativeMenuTraceState& state) {
	if (!GetConfig().nativeMenuTrace) {
		return;
	}
	Trace().last = state;
	const Reading r = Read();
	if (NativeTraceWatchChanged(Trace().watch, r.root, r.state, r.top, OursInvolved(r))) {
		StartNativeTrace(Trace().budget, true);
	}
	if (NativeTraceOn(Trace().budget)) {
		Line("tick", r);
	}
}

void TraceNativeMenuFrame() {
	if (!GetConfig().nativeMenuTrace) {
		return;
	}
	const Reading r = Read();
	if (NativeTraceWatchChanged(Trace().watch, r.root, r.state, r.top, OursInvolved(r))) {
		StartNativeTrace(Trace().budget, true);
	}
	if (NativeTraceOn(Trace().budget)) {
		Line("drawn", r);
	}
	EndNativeTraceFrame(Trace().budget);
}

}  // namespace obvr::game
