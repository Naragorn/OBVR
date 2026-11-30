#pragma once

// Dynamic resolution for the single pass ([Render] DynamicResolution): when
// the GPU's last frame took more than its share of the headset's period, the
// world is drawn into a smaller part of each eye's half of the frame, and the
// eye copy stretches that part over the eye's picture. The decisions over
// plain values, so every flow runs in a test (tests/DynamicResolutionLogicTest.cpp):
// the scale from the GPU time, the port and the pixel extents it means.
//
// Where the scale takes effect, each read once per frame (render/
// DynamicResolution.h holds the frame's value):
//   - the world camera's port (SceneRenderHook.cpp WorldPortScope): the left
//     half's width times the scale, the height times the scale from the top;
//   - the eye data for OBNG (ObngStereo.h EyesFor): both eyes' viewports with
//     the scaled extents, eye 1 at the right half's left edge;
//   - the eye copy (EyeMirror::CopyBackBuffer): the source crop with the
//     scaled extents, stretched over the eye's whole picture - so nothing
//     downstream (the submit, the HUD layer, the held eyes) changes.
// The GPU time is the compositor's: Compositor_FrameTiming.preSubmitGpuMs of
// the frame finished one back ("gpu work submitted between WaitGetPoses and
// second Submit", openvr.h), read in HeadsetRenderer::BeginFrame.

#include <cmath>
#include <cstdint>

namespace obvr::render::dynres {

struct Settings {
	bool enabled = false;
	float minScale = 0.5f;     // the world never drawn smaller than this share of the eye's width and height
	float targetShare = 0.85f; // the GPU's budget as a share of the headset's period
};

// The scale moves in steps of 1/32: a step is 80 pixels of a 2568-wide eye,
// enough that the quantised value does not flicker between two neighbours on
// GPU noise.
inline constexpr float kScaleStep = 1.0f / 32.0f;
inline constexpr float kMaxScale = 1.0f;
inline constexpr float kMinScaleFloor = 0.25f;  // below this the picture is not worth showing; the setting is clamped to it
// Down at once, by as much as the GPU time asks for (pixels scale with the
// square of the scale) - in steps of one kScaleStep a frame while the GPU
// still makes the headset's period (over the budget, the frames on time: no
// hurry, and a step of a 32nd a frame changes the sharpness by no more than
// the controller's own resolution), and up to kMaxDownPerFrame a frame once
// it takes longer than the period (frames are being missed: fewer pixels
// fast). Until 2026-11-30 every move down took up to an eighth in one frame
// (DR-2 in docs/flicker-inventory.md). Up one step after kUpHoldFrames
// frames under three quarters of the budget.
inline constexpr float kMaxDownPerFrame = 0.125f;
inline constexpr float kOnTimeDownPerFrame = kScaleStep;
inline constexpr unsigned kUpHoldFrames = 15;
inline constexpr float kUpBelowShare = 0.75f;

// The most the scale may go down this frame for a GPU time against the period.
inline float MostDownPerFrame(float gpuMs, float periodMs) {
	return gpuMs > periodMs ? kMaxDownPerFrame : kOnTimeDownPerFrame;
}

inline float ClampMinScale(float minScale) {
	if (!(minScale > kMinScaleFloor)) {
		return kMinScaleFloor;
	}
	return minScale > kMaxScale ? kMaxScale : minScale;
}

inline float ClampTargetShare(float share) {
	if (!(share > 0.1f)) {
		return 0.1f;
	}
	return share > 1.0f ? 1.0f : share;
}

// The nearest multiple of the step inside [minScale, 1].
inline float Quantize(float scale, float minScale) {
	const float low = ClampMinScale(minScale);
	float q = std::round(scale / kScaleStep) * kScaleStep;
	if (q < low) {
		q = low;
	}
	return q > kMaxScale ? kMaxScale : q;
}

// The compositor's GPU time of one frame jumps: a frame that drew nothing
// (a load, a menu) reads 0.1 ms, a hitch 40 ms. The scale follows the median
// of the last kSamples plausible readings; a reading under kMinPlausibleMs or
// over kMaxPlausiblePeriods periods is left out.
inline constexpr unsigned kSamples = 5;
inline constexpr float kMinPlausibleMs = 0.5f;
inline constexpr float kMaxPlausiblePeriods = 3.0f;

struct State {
	float scale = 1.0f;
	unsigned underBudgetFrames = 0;
	float samples[kSamples] = {};
	unsigned sampleCount = 0;  // filled so far, up to kSamples
	unsigned sampleNext = 0;   // the slot the next reading takes
};

// Feeds one reading; false when it is not plausible (or the period unknown)
// and was left out.
inline bool Feed(State& state, float gpuMs, float periodMs) {
	if (!(periodMs > 0.0f) || !(gpuMs >= kMinPlausibleMs) || gpuMs > periodMs * kMaxPlausiblePeriods) {
		return false;
	}
	state.samples[state.sampleNext] = gpuMs;
	state.sampleNext = (state.sampleNext + 1) % kSamples;
	if (state.sampleCount < kSamples) {
		++state.sampleCount;
	}
	return true;
}

// The median of the readings so far; 0 before the window is full.
inline float MedianGpuMs(const State& state) {
	if (state.sampleCount < kSamples) {
		return 0.0f;
	}
	float sorted[kSamples];
	for (unsigned i = 0; i < kSamples; ++i) {
		sorted[i] = state.samples[i];
	}
	for (unsigned i = 1; i < kSamples; ++i) {
		for (unsigned j = i; j > 0 && sorted[j - 1] > sorted[j]; --j) {
			const float t = sorted[j];
			sorted[j] = sorted[j - 1];
			sorted[j - 1] = t;
		}
	}
	return sorted[kSamples / 2];
}

enum class Move : std::uint8_t { kNone, kDown, kUp, kReset };

// One frame's decision from the median GPU time (0: not enough readings yet,
// the scale stays); periodMs is the headset's period (0 or less: unknown, the
// scale stays). Off: the scale is 1 and stays there.
inline Move Decide(State& state, const Settings& settings, float gpuMs, float periodMs) {
	if (!settings.enabled) {
		const bool was = state.scale != 1.0f;
		state.scale = 1.0f;
		state.underBudgetFrames = 0;
		return was ? Move::kReset : Move::kNone;
	}
	if (!(gpuMs > 0.0f) || !(periodMs > 0.0f)) {
		return Move::kNone;
	}
	const float budget = periodMs * ClampTargetShare(settings.targetShare);
	const float before = state.scale;
	if (gpuMs > budget) {
		// Pixels, and with them the GPU's time, go with the square of the scale.
		const float wanted = state.scale * std::sqrt(budget / gpuMs);
		const float floor = state.scale - MostDownPerFrame(gpuMs, periodMs);
		state.scale = Quantize(wanted > floor ? wanted : floor, settings.minScale);
		state.underBudgetFrames = 0;
		// A scale already at its floor cannot go down: no move.
		return state.scale < before ? Move::kDown : Move::kNone;
	}
	if (gpuMs < budget * kUpBelowShare) {
		if (++state.underBudgetFrames < kUpHoldFrames) {
			return Move::kNone;
		}
		state.underBudgetFrames = 0;
		state.scale = Quantize(state.scale + kScaleStep, settings.minScale);
		return state.scale > before ? Move::kUp : Move::kNone;
	}
	state.underBudgetFrames = 0;
	return Move::kNone;
}

// One frame: the reading fed, the decision from the median.
inline Move Update(State& state, const Settings& settings, float gpuMs, float periodMs) {
	if (settings.enabled) {
		Feed(state, gpuMs, periodMs);
	}
	return Decide(state, settings, settings.enabled ? MedianGpuMs(state) : 0.0f, periodMs);
}

// One frame, its reading taken only when it is of a frame drawn at the scale
// (`lastAtScale`: the world render before this one was a single-pass frame).
// A dual or plain frame draws the whole half whatever the scale (DR-1), so its
// GPU time says nothing about the scale: fed in, a stretch of dual frames
// (OBNG refusing the eyes) would carry the scale down to its minimum while no
// frame used it, and the single pass would come back that much softer. Such a
// reading leaves the scale and the readings as they were.
inline Move UpdateFromFrame(State& state, const Settings& settings, float gpuMs, float periodMs, bool lastAtScale) {
	if (settings.enabled && !lastAtScale) {
		return Move::kNone;
	}
	return Update(state, settings, gpuMs, periodMs);
}

// Where the world lands in the frame at a scale: the eye's extents in pixels
// and the camera port that makes the engine set exactly them. Do_SetCameraData
// 0x00762640 builds the viewport as X = trunc(port.left * W), Y = trunc((1 -
// port.top) * H), Width = trunc((port.right - port.left) * W), Height =
// trunc((port.top - port.bottom) * H), the top edge port.top = 1 (read,
// ../OBNG/re/functions/0x00762640.md C7). The port's edges are put half a
// pixel past the wanted extent, so the truncation lands on it whatever the
// rounding of the products (an edge exactly on a pixel could truncate one
// short). At the full scale the engine's own left-half port is kept, so the
// path is the one of today.
struct Layout {
	std::uint32_t width = 0;   // the world's width in pixels, per eye
	std::uint32_t height = 0;  // its height
	float portRight = 0.5f;    // the camera port's right edge (left 0)
	float portBottom = 0.0f;   // its bottom edge (top 1)
	bool full = true;          // the whole half: the engine's port as it stands
};

inline std::uint32_t ScaledExtent(std::uint32_t full, float scale) {
	const float scaled = std::round(static_cast<float>(full) * scale);
	if (!(scaled >= 1.0f)) {
		return full == 0 ? 0u : 1u;
	}
	return scaled > static_cast<float>(full) ? full : static_cast<std::uint32_t>(scaled);
}

inline Layout LayoutFor(std::uint32_t frameWidth, std::uint32_t frameHeight, float scale) {
	Layout layout;
	const std::uint32_t half = frameWidth / 2;
	layout.width = ScaledExtent(half, scale);
	layout.height = ScaledExtent(frameHeight, scale);
	layout.full = layout.width == half && layout.height == frameHeight;
	if (layout.full || frameWidth == 0 || frameHeight == 0) {
		layout.portRight = 0.5f;
		layout.portBottom = 0.0f;
		return layout;
	}
	layout.portRight = (static_cast<float>(layout.width) + 0.5f) / static_cast<float>(frameWidth);
	layout.portBottom = 1.0f - (static_cast<float>(layout.height) + 0.5f) / static_cast<float>(frameHeight);
	return layout;
}

// What the engine's truncation makes of a port edge (for the tests and the log).
inline std::uint32_t EngineExtent(float portSpan, std::uint32_t full) {
	const float product = portSpan * static_cast<float>(full);
	return product <= 0.0f ? 0u : static_cast<std::uint32_t>(product);
}

// The frame's one scale decision (docs/flicker-inventory.md DR-1): the layout
// every reader takes - the world camera's port, the eyes handed to OBNG, both
// eye copies' crops and the eye rectangle OBVR draws its own things into. Only
// a single-pass frame draws the world at the scale; every other world render
// (the dual pass, OBNG refusing the eyes, a plain render under a menu) draws
// and is read as the whole half. Before 2026-11-30 the port took the scale on
// every side-by-side world render and the crop only on single-pass frames: a
// dual or menu frame under a scale below one drew the world into the half's
// top-left corner and showed it there, shrunk, with old pixels around it.
inline Layout FrameLayoutFor(bool singlePassFrame, std::uint32_t frameWidth, std::uint32_t frameHeight, float scale) {
	return LayoutFor(frameWidth, frameHeight, singlePassFrame ? scale : kMaxScale);
}

// An edge of the whole half moved into the part of it the world was drawn
// into: its distance from the half's top-left corner times the drawn extent
// over the whole extent, rounded to the pixel.
inline std::int32_t ScaledEdge(std::int32_t edge, std::int32_t origin, std::uint32_t drawn, std::uint32_t whole) {
	if (whole == 0) {
		return edge;
	}
	const double from = static_cast<double>(edge - origin) * static_cast<double>(drawn) / static_cast<double>(whole);
	return origin + static_cast<std::int32_t>(std::floor(from + 0.5));
}

// An eye's crop (RECT order: left, top, right, bottom) of the whole half, as
// it lies in the part the world was drawn into at `layout`: every edge moved
// toward the half's top-left corner (`originX`, the half's left edge in the
// frame: 0, or the half's width for the right eye of a single pass; the top
// is 0) in the share the drawn extents have of the whole half (`half` wide,
// `height` high). So the crop shows the same view it shows at the full scale,
// from fewer pixels - the eyes' crops are not the whole half (each eye's is
// cut at the opposite side, render/EyeMirror.cpp), so cutting the crop to the
// drawn extents from its own corner (CroppedTo before 2026-11-30) showed
// another part of the view, and the crop's extents were taken from half the
// half's width. The full layout leaves the crop as it is.
template <typename Rect>
Rect ScaledCrop(const Rect& crop, std::int32_t originX, std::uint32_t half, std::uint32_t height, const Layout& layout) {
	if (layout.full || half == 0 || height == 0) {
		return crop;
	}
	using Edge = decltype(crop.left);
	Rect cut = crop;
	cut.left = static_cast<Edge>(ScaledEdge(static_cast<std::int32_t>(crop.left), originX, layout.width, half));
	cut.right = static_cast<Edge>(ScaledEdge(static_cast<std::int32_t>(crop.right), originX, layout.width, half));
	cut.top = static_cast<Edge>(ScaledEdge(static_cast<std::int32_t>(crop.top), 0, layout.height, height));
	cut.bottom = static_cast<Edge>(ScaledEdge(static_cast<std::int32_t>(crop.bottom), 0, layout.height, height));
	return cut;
}

}  // namespace obvr::render::dynres
