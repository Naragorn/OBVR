#include "render/DynamicResolution.h"

#include <cstdio>

#include "camera/CameraHook.h"
#include "core/Config.h"
#include "core/Log.h"
#include "render/ObngStereo.h"
#include "render/ResolutionHook.h"
#include "render/SceneRenderHook.h"
#include "render/SubmitPacing.h"
#include "vr/HeadTracker.h"
#include "vr/OpenVRBackend.h"
#include "vr/OpenVRTypes.h"

namespace obvr::render {

namespace {

// How the last world render into the back buffer was drawn: the layout its
// port was set from (FrameLayoutFor), the frame's half and height it is a part
// of, and the scene call. What every reader of that picture takes - the eye
// copies' crops and the eye rectangle - so they read what was drawn, on any
// path and at any moment of the frame (DR-1 in docs/flicker-inventory.md).
struct Drawn {
	dynres::Layout layout;
	std::uint32_t half = 0;
	std::uint32_t height = 0;
	UInt32 sceneCall = 0;
	bool singlePass = false;  // a single-pass frame's render: drawn at the scale
};

// The one owner of the state (the size ratchet allows this file no globals).
struct DynamicResolutionState {
	bool configured = false;
	dynres::Settings settings;
	dynres::State state;
	std::uint32_t moves = 0;
	std::uint32_t linesLeft = 40;  // moves logged in full; after them one line in twenty
	Drawn drawn;
	std::uint32_t switchLinesLeft = 12;  // the drawn layout changing between scaled and whole
};

DynamicResolutionState& Owner() {
	static DynamicResolutionState s_state;
	return s_state;
}

void ConfigureOnce() {
	DynamicResolutionState& d = Owner();
	if (d.configured) {
		return;
	}
	d.configured = true;
	const Config& config = GetConfig();
	d.settings.enabled = config.dynamicResolution;
	d.settings.minScale = dynres::ClampMinScale(config.dynamicResolutionMin);
	d.settings.targetShare = dynres::ClampTargetShare(config.dynamicResolutionTarget);
	OBVR_LOG("Dynamic resolution: %s - the world drawn at %.2f to 1.00 of the eye, the GPU's budget %.0f %% of the headset's period",
	         d.settings.enabled ? "on" : "off", static_cast<double>(d.settings.minScale),
	         static_cast<double>(d.settings.targetShare) * 100.0);
}

// The compositor's GPU time of the frame finished one back (preSubmitGpuMs:
// the work between WaitGetPoses and the submits) against the headset's
// period moves the scale - taken only when the world render before was drawn
// at the scale, a single-pass frame (DynamicResolutionLogic.h
// UpdateFromFrame); a move is logged.
void AdvanceFromCompositor() {
	DynamicResolutionState& d = Owner();
	if (!d.settings.enabled) {
		return;
	}
	vr::OpenVRBackend& backend = camera::GetHeadTracker().GetBackendForFrame();
	vr::openvr::CompositorFrameTiming last{};
	if (!backend.GetFrameTiming(last, 1)) {
		return;
	}
	const float periodMs = static_cast<float>(PeriodMsFromDisplayHz(backend.DisplayFrequencyHz()));
	const float before = d.state.scale;
	const dynres::Move move = dynres::UpdateFromFrame(d.state, d.settings, last.preSubmitGpuMs, periodMs, d.drawn.singlePass);
	if (move == dynres::Move::kNone) {
		return;
	}
	++d.moves;
	if (d.linesLeft > 0 || d.moves % 20 == 0) {
		if (d.linesLeft > 0) {
			--d.linesLeft;
		}
		OBVR_LOG("Dynamic resolution: scale %.3f -> %.3f (%s) - the GPU's median %.2f ms of a %.2f ms budget (last frame %.2f ms, period "
		         "%.2f ms); move %u",
		         static_cast<double>(before), static_cast<double>(d.state.scale),
		         move == dynres::Move::kDown ? "down" : move == dynres::Move::kUp ? "up" : "reset",
		         static_cast<double>(dynres::MedianGpuMs(d.state)), static_cast<double>(periodMs * d.settings.targetShare),
		         static_cast<double>(last.preSubmitGpuMs), static_cast<double>(periodMs), d.moves);
	}
}

// A world render drawn with `layout`: kept for the readers, and said when it
// turns from the scale to the whole half or back (a path switch with the
// scale below one), 12 lines a session.
void NoteDrawn(const dynres::Layout& layout, std::uint32_t half, std::uint32_t height, bool singlePass) {
	DynamicResolutionState& d = Owner();
	const bool wasScaled = !d.drawn.layout.full;
	d.drawn.layout = layout;
	d.drawn.half = half;
	d.drawn.height = height;
	d.drawn.sceneCall = CurrentSceneCall();
	d.drawn.singlePass = singlePass;
	if (wasScaled == !layout.full || !d.settings.enabled || d.switchLinesLeft == 0) {
		return;
	}
	--d.switchLinesLeft;
	if (layout.full) {
		OBVR_LOG("Dynamic resolution: the world drawn whole into the eye's half from scene call %u (not a single-pass "
		         "frame: port and crops whole together; the scale %.3f waits for the single pass)",
		         d.drawn.sceneCall, static_cast<double>(d.state.scale));
	} else {
		OBVR_LOG("Dynamic resolution: the world drawn at %.3f from scene call %u (a single-pass frame: %ux%u of the "
		         "%ux%u half, port, eyes and crops from that one layout)",
		         static_cast<double>(d.state.scale), d.drawn.sceneCall, layout.width, layout.height, half, height);
	}
}

}  // namespace

float DynamicResolutionScale() {
	const DynamicResolutionState& d = Owner();
	return d.settings.enabled ? d.state.scale : 1.0f;
}

ObngEyes DynamicResolutionEyes(std::uint32_t frameWidth, std::uint32_t frameHeight, const float offset[3]) {
	ConfigureOnce();
	AdvanceFromCompositor();
	// The eyes are handed over only for a frame that is to be drawn once
	// through OBNG: the single pass's layout. A refusal makes it a dual
	// frame, which the port then draws whole (DynamicResolutionWorldPort).
	const dynres::Layout layout = dynres::FrameLayoutFor(true, frameWidth, frameHeight, DynamicResolutionScale());
	return layout.full ? EyesFor(frameWidth, frameHeight, offset) : EyesFor(frameWidth, frameHeight, offset, layout.width, layout.height);
}

CameraPort DynamicResolutionWorldPort() {
	UInt32 frameWidth = 0;
	UInt32 frameHeight = 0;
	const bool singlePass = IsSinglePassFrame();
	if (!WasDeviceCreated(frameWidth, frameHeight)) {
		NoteDrawn(dynres::Layout{}, 0, 0, singlePass);
		return WorldPortFor(true);
	}
	const dynres::Layout layout = dynres::FrameLayoutFor(singlePass, frameWidth, frameHeight, DynamicResolutionScale());
	NoteDrawn(layout, WorldPictureWidth(frameWidth, true), frameHeight, singlePass);
	return layout.full ? WorldPortFor(true) : WorldPortCut(layout.portRight, layout.portBottom);
}

void NoteWorldDrawnWhole() {
	NoteDrawn(dynres::Layout{}, 0, 0, false);
}

void DescribeDrawnWorld(char* out, std::uint32_t size) {
	const Drawn& d = Owner().drawn;
	if (d.layout.full) {
		std::snprintf(out, size, "whole (scene call %u)", d.sceneCall);
		return;
	}
	std::snprintf(out, size, "at %ux%u of the %ux%u half (scene call %u)", d.layout.width, d.layout.height, d.half,
	              d.height, d.sceneCall);
}

d3d9::Rect DynamicResolutionCrop(const d3d9::Rect& crop, SInt32 originX) {
	const Drawn& drawn = Owner().drawn;
	return dynres::ScaledCrop(crop, originX, drawn.half, drawn.height, drawn.layout);
}

bool DynamicResolutionEyeRect(int eyeIndex, bool singlePassFrame, EyeRect& out) {
	UInt32 frameWidth = 0;
	UInt32 frameHeight = 0;
	if (!WasDeviceCreated(frameWidth, frameHeight)) {
		return false;
	}
	const Drawn& drawn = Owner().drawn;
	const bool scaled = !drawn.layout.full && drawn.half == WorldPictureWidth(frameWidth, true) && drawn.height == frameHeight;
	return scaled ? EyeRectFor(eyeIndex, singlePassFrame, frameWidth, frameHeight, drawn.layout.width, drawn.layout.height, out)
	              : EyeRectFor(eyeIndex, singlePassFrame, frameWidth, frameHeight, out);
}

}  // namespace obvr::render
