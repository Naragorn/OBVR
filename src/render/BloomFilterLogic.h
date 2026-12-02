#pragma once
// The bloom's first pass, filtered (2026-12-01, Nadi: the picture's brightness
// shimmers whenever the head turns, since OBVR's beginning).
//
// What the engine does (read, tes4decomp BlurShader_P20::Render 0x007E9DB0,
// the shaders in shaderpackage004.sdp): the bloom reduces the frame to a
// square buffer of iBlurTexSize texels a side (256, BSTextureManager type 16)
// in ONE draw - ISBLUR2000.pso takes a single bilinear tap per buffer texel
// (the colour times (luminance x y)^2 + alpha x z + alphaAdd) - then blurs
// that buffer and adds it back over the frame. On a 1280-wide monitor a tap
// stands for 5 x 4 pixels. On OBVR's side-by-side frame (8072 x 3376) it
// stands for 31.5 x 13.2: the bilinear tap reads 4 of ~416 pixels, so the
// bloom is made from about 1 % of the picture. With the head still the same
// pixels are read every frame; with the head turning other pixels fall under
// the taps every frame, a bright highlight is in the bloom or not, and the
// blurred glow over the whole picture pulses - the shimmer.
//
// The fix at that pass: the same draw (the engine's shader, its constants)
// into a target half the frame's size, its taps placed on the corners of
// 2 x 2 pixel blocks so each reads exactly four pixels, then halved by linear
// copies (StretchRect) until each side is at most twice the buffer's, and the
// last copy into the buffer itself. Every pixel of the frame reaches the
// bloom; what the engine averages over time is now there in every frame.
//
// Pure: the plan from plain values (the engine's texRatio0 constant, the
// buffer's size), so every decision is tested without the game.

#include <cmath>
#include <cstdint>

namespace obvr::render {

// The call of the screen quad's draw for the first pass (uiMode 0) inside
// BlurShader_P20::Render: `call 0x00709C60` at 0x007EA198, thiscall (ecx the
// quad, one argument the renderer). The debug pass's call at 0x007EA0C1
// comes before it only with g_bBlurP20Debug set and is left alone.
inline constexpr std::uint32_t kBloomFirstPassDrawCall = 0x007EA198;
inline constexpr std::uint8_t kBloomFirstPassDrawBytes[5] = {0xE8, 0xC3, 0xFA, 0xF1, 0xFF};
inline constexpr std::uint32_t kScreenQuadDraw = 0x00709C60;
// g_afBlurP20Constant0, the vertex shader's texRatio0 (c6): x, y the source's
// share of the frame, z, w half a source texel (0.5 / width, 0.5 / height).
inline constexpr std::uint32_t kBloomTexRatio0 = 0x00B2D898;
// g_uiBlurTexSize, iBlurTexSize: the side of the bloom's square buffer.
inline constexpr std::uint32_t kBloomBufferSide = 0x00B2C2B8;

inline constexpr std::uint32_t kBloomMaxLevels = 8;

struct BloomSize {
	std::uint32_t width = 0;
	std::uint32_t height = 0;
};

enum class BloomAction {
	Engine,    // the engine's own single-tap pass, unchanged
	Filtered,  // the pass drawn at half the frame and copied down
};

enum class BloomReason {
	Filtered,      // the plan below
	Off,           // [Render] BloomFilter=0
	NoSourceSize,  // texRatio0's half texel is not a finite positive number
	NotFrameSized, // the source is not read 1:1 (texRatio0.xy not 1)
	NotTheBuffer,  // the target is not the bloom's square buffer
	AlreadyDense,  // a buffer texel reads at most 2 x 2 source pixels anyway
	TooManyLevels, // a source so large the chain would pass kBloomMaxLevels
};

struct BloomPlan {
	BloomAction action = BloomAction::Engine;
	BloomReason reason = BloomReason::Off;
	BloomSize source;  // the frame the pass reads
	BloomSize target;  // the bloom's buffer
	// levels[0] the first pass's own target (half the source); each next one
	// the one before halved on every side still over twice the target's.
	BloomSize levels[kBloomMaxLevels];
	std::uint32_t levelCount = 0;
	// texRatio0.zw for the first pass: one source texel. A tap at a target
	// pixel then lands on the corner between source texels 2i and 2i+1 under
	// either pixel-centre convention (D3D9's pixel centres on integers, so
	// u = i / Wt + 1 / Ws = (2i + 1) / Ws; centres at half integers,
	// (2i + 2) / Ws) - a bilinear tap there is the plain mean of a 2 x 2
	// block. The engine's own 0.5 / Ws lands on a texel's centre at half
	// size: one pixel in four.
	float offsetU = 0.0f;
	float offsetV = 0.0f;
};

inline const char* BloomReasonText(BloomReason r) {
	switch (r) {
	case BloomReason::Filtered: return "filtered";
	case BloomReason::Off: return "off (Render.BloomFilter=0)";
	case BloomReason::NoSourceSize: return "the source's size could not be read from the pass's constants";
	case BloomReason::NotFrameSized: return "the source is not read 1:1";
	case BloomReason::NotTheBuffer: return "the target is not the bloom's buffer";
	case BloomReason::AlreadyDense: return "every source pixel already reaches the buffer";
	case BloomReason::TooManyLevels: return "the source is too large for the chain";
	}
	return "unknown";
}

// The source's side from texRatio0's half texel (0.5 / side), 0 when it is no
// size at all.
inline std::uint32_t BloomSideFromHalfTexel(float halfTexel) {
	if (!std::isfinite(halfTexel) || !(halfTexel > 0.0f)) {
		return 0;
	}
	const double side = 0.5 / static_cast<double>(halfTexel);
	if (!(side >= 1.0) || side > 65536.0) {
		return 0;
	}
	return static_cast<std::uint32_t>(side + 0.5);
}

// One side of the next level: halved (rounded up) while over twice the
// target's, else kept.
inline std::uint32_t BloomNextSide(std::uint32_t side, std::uint32_t target) {
	return side > 2u * target ? (side + 1u) / 2u : side;
}

inline bool BloomOverTwice(BloomSize s, BloomSize t) {
	return s.width > 2u * t.width || s.height > 2u * t.height;
}

// texRatio: the engine's texRatio0 as it stands at the first pass's draw.
// bufferSide: g_uiBlurTexSize. target: the render target bound for the draw.
inline BloomPlan PlanBloomFilter(bool enabled, const float texRatio[4], std::uint32_t bufferSide, BloomSize target) {
	BloomPlan plan;
	plan.target = target;
	if (!enabled) {
		plan.reason = BloomReason::Off;
		return plan;
	}
	plan.source = {BloomSideFromHalfTexel(texRatio[2]), BloomSideFromHalfTexel(texRatio[3])};
	if (plan.source.width == 0 || plan.source.height == 0) {
		plan.reason = BloomReason::NoSourceSize;
		return plan;
	}
	if (!(std::fabs(texRatio[0] - 1.0f) < 1e-4f) || !(std::fabs(texRatio[1] - 1.0f) < 1e-4f)) {
		plan.reason = BloomReason::NotFrameSized;
		return plan;
	}
	if (bufferSide == 0 || target.width != bufferSide || target.height != bufferSide) {
		plan.reason = BloomReason::NotTheBuffer;
		return plan;
	}
	if (!BloomOverTwice(plan.source, target)) {
		plan.reason = BloomReason::AlreadyDense;
		return plan;
	}
	BloomSize level{plan.source.width / 2u, plan.source.height / 2u};
	if (level.width == 0) level.width = 1;
	if (level.height == 0) level.height = 1;
	for (;;) {
		if (plan.levelCount == kBloomMaxLevels) {
			plan.levelCount = 0;
			plan.reason = BloomReason::TooManyLevels;
			return plan;
		}
		plan.levels[plan.levelCount++] = level;
		if (!BloomOverTwice(level, target)) {
			break;
		}
		level = {BloomNextSide(level.width, target.width), BloomNextSide(level.height, target.height)};
	}
	plan.offsetU = 1.0f / static_cast<float>(plan.source.width);
	plan.offsetV = 1.0f / static_cast<float>(plan.source.height);
	plan.action = BloomAction::Filtered;
	plan.reason = BloomReason::Filtered;
	return plan;
}

// Whether the textures made for one plan serve another: the same levels.
inline bool BloomLevelsMatch(const BloomPlan& a, const BloomPlan& b) {
	if (a.levelCount != b.levelCount) {
		return false;
	}
	for (std::uint32_t i = 0; i < a.levelCount; ++i) {
		if (a.levels[i].width != b.levels[i].width || a.levels[i].height != b.levels[i].height) {
			return false;
		}
	}
	return true;
}

}  // namespace obvr::render
