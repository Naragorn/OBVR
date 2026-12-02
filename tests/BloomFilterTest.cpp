// Checks the plan of the bloom's filtered first pass (render/BloomFilterLogic.h): every way the
// engine's single-tap pass is kept, and the chain of sizes when it is replaced (2026-12-01, the
// brightness shimmer under a turning head).

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

#include "render/BloomFilterLogic.h"

using namespace obvr::render;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// texRatio0 as the engine writes it for a frame-sized source: 1, 1, half a texel.
void EngineRatio(float out[4], float width, float height) {
	out[0] = 1.0f;
	out[1] = 1.0f;
	out[2] = 0.5f / width + 0.0f;
	out[3] = 0.5f / height + 0.0f;
}

bool Is(BloomSize s, unsigned w, unsigned h) { return s.width == w && s.height == h; }

void TestKept() {
	std::printf("The engine's own pass is kept\n");
	float r[4];
	EngineRatio(r, 8072.0f, 3376.0f);
	BloomPlan p = PlanBloomFilter(false, r, 256, {256, 256});
	Check(p.action == BloomAction::Engine && p.reason == BloomReason::Off, "switched off");

	float zero[4] = {1.0f, 1.0f, 0.0f, 0.0f};
	p = PlanBloomFilter(true, zero, 256, {256, 256});
	Check(p.action == BloomAction::Engine && p.reason == BloomReason::NoSourceSize, "no half texel: no source size");
	float nan[4] = {1.0f, 1.0f, std::nanf(""), 0.001f};
	p = PlanBloomFilter(true, nan, 256, {256, 256});
	Check(p.reason == BloomReason::NoSourceSize, "a half texel that is not a number");
	float negative[4] = {1.0f, 1.0f, -0.0001f, 0.0001f};
	p = PlanBloomFilter(true, negative, 256, {256, 256});
	Check(p.reason == BloomReason::NoSourceSize, "a negative half texel");
	float huge[4] = {1.0f, 1.0f, 2.0f, 2.0f};
	p = PlanBloomFilter(true, huge, 256, {256, 256});
	Check(p.reason == BloomReason::NoSourceSize, "a half texel over half the texture: a source under one texel");
	float tiny[4] = {1.0f, 1.0f, 1e-9f, 1e-9f};
	p = PlanBloomFilter(true, tiny, 256, {256, 256});
	Check(p.reason == BloomReason::NoSourceSize, "a half texel of a source past 65536 texels");

	float scaled[4];
	EngineRatio(scaled, 8192.0f, 4096.0f);
	scaled[0] = 8072.0f / 8192.0f;
	p = PlanBloomFilter(true, scaled, 256, {256, 256});
	Check(p.reason == BloomReason::NotFrameSized, "a source larger than the frame (texRatio0.x not 1)");
	scaled[0] = 1.0f;
	scaled[1] = 0.5f;
	p = PlanBloomFilter(true, scaled, 256, {256, 256});
	Check(p.reason == BloomReason::NotFrameSized, "texRatio0.y not 1");

	p = PlanBloomFilter(true, r, 256, {512, 512});
	Check(p.reason == BloomReason::NotTheBuffer, "a target other than the buffer's size");
	p = PlanBloomFilter(true, r, 256, {256, 128});
	Check(p.reason == BloomReason::NotTheBuffer, "a target not square");
	p = PlanBloomFilter(true, r, 0, {256, 256});
	Check(p.reason == BloomReason::NotTheBuffer, "no buffer size read");

	EngineRatio(r, 512.0f, 400.0f);
	p = PlanBloomFilter(true, r, 256, {256, 256});
	Check(p.action == BloomAction::Engine && p.reason == BloomReason::AlreadyDense,
	      "a source at most twice the buffer: every pixel already reaches it");
	EngineRatio(r, 8072.0f, 3376.0f);
	p = PlanBloomFilter(true, r, 4096, {4096, 4096});
	Check(p.reason == BloomReason::AlreadyDense, "iBlurTexSize raised to 4096: left to the engine");

	float far[4] = {1.0f, 1.0f, 0.5f / 65536.0f, 0.5f / 65536.0f};
	p = PlanBloomFilter(true, far, 1, {1, 1});
	Check(p.action == BloomAction::Engine && p.reason == BloomReason::TooManyLevels && p.levelCount == 0,
	      "a chain past eight levels: the engine's pass");
}

void TestChain() {
	std::printf("The chain when the pass is filtered\n");
	float r[4];
	EngineRatio(r, 8072.0f, 3376.0f);
	BloomPlan p = PlanBloomFilter(true, r, 256, {256, 256});
	Check(p.action == BloomAction::Filtered && p.reason == BloomReason::Filtered, "the side-by-side frame is filtered");
	Check(Is(p.source, 8072, 3376), "the source's size read back from the half texel: 8072 x 3376");
	Check(p.levelCount == 4, "four levels");
	Check(Is(p.levels[0], 4036, 1688), "the first pass at half the frame: 4036 x 1688");
	Check(Is(p.levels[1], 2018, 844), "halved: 2018 x 844");
	Check(Is(p.levels[2], 1009, 422), "halved: 1009 x 422");
	Check(Is(p.levels[3], 505, 422), "only the width still over 512: 505 x 422");
	Check(std::fabs(p.offsetU - 1.0f / 8072.0f) < 1e-9f && std::fabs(p.offsetV - 1.0f / 3376.0f) < 1e-9f,
	      "the first pass's taps a whole source texel in: the corner of a 2 x 2 block");

	EngineRatio(r, 4036.0f, 3376.0f);
	p = PlanBloomFilter(true, r, 256, {256, 256});
	Check(p.action == BloomAction::Filtered && p.levelCount == 3 && Is(p.levels[0], 2018, 1688) &&
	          Is(p.levels[1], 1009, 844) && Is(p.levels[2], 505, 422),
	      "one eye's frame (the dual pass): 2018 x 1688, 1009 x 844, 505 x 422");

	EngineRatio(r, 2041.0f, 600.0f);
	p = PlanBloomFilter(true, r, 256, {256, 256});
	Check(p.action == BloomAction::Filtered && p.levelCount == 2 && Is(p.levels[0], 1020, 300) &&
	          Is(p.levels[1], 510, 300),
	      "an odd source: halved down (1020 x 300), then 510 x 300");

	EngineRatio(r, 600.0f, 256.0f);
	p = PlanBloomFilter(true, r, 256, {256, 256});
	Check(p.action == BloomAction::Filtered && p.levelCount == 1 && Is(p.levels[0], 300, 128),
	      "only one side over twice the buffer is enough to filter");

	EngineRatio(r, 3.0f, 3.0f);
	p = PlanBloomFilter(true, r, 1, {1, 1});
	Check(p.action == BloomAction::Filtered && Is(p.levels[0], 1, 1), "a level never shrinks to zero");
}

void TestHelpers() {
	std::printf("The helpers\n");
	Check(BloomSideFromHalfTexel(0.5f / 8072.0f) == 8072, "the half texel of 8072 reads 8072");
	Check(BloomSideFromHalfTexel(0.5f / 3376.0f) == 3376, "the half texel of 3376 reads 3376");
	Check(BloomSideFromHalfTexel(std::numeric_limits<float>::infinity()) == 0, "infinity is no size");
	Check(BloomNextSide(1009, 256) == 505 && BloomNextSide(512, 256) == 512 && BloomNextSide(513, 256) == 257,
	      "a side halves (up) only while over twice the target's");
	float r[4];
	EngineRatio(r, 8072.0f, 3376.0f);
	const BloomPlan a = PlanBloomFilter(true, r, 256, {256, 256});
	const BloomPlan b = PlanBloomFilter(true, r, 256, {256, 256});
	EngineRatio(r, 4036.0f, 3376.0f);
	const BloomPlan c = PlanBloomFilter(true, r, 256, {256, 256});
	Check(BloomLevelsMatch(a, b) && !BloomLevelsMatch(a, c), "the same plan keeps its textures, another does not");
	Check(std::string(BloomReasonText(BloomReason::AlreadyDense)).size() > 0, "every reason has words for the log");
}

}  // namespace

int main() {
	TestKept();
	TestChain();
	TestHelpers();
	std::printf("%s (%d failed)\n", g_failures == 0 ? "PASS" : "FAIL", g_failures);
	return g_failures == 0 ? 0 : 1;
}
