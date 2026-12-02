#include "render/BloomFilter.h"

#include <cstdio>

#include "core/Config.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "render/BloomFilterLogic.h"
#include "render/D3D11Types.h"
#include "render/D3D9Types.h"
#include "render/GameDevice.h"

namespace obvr::render {
namespace {

// The screen quad's draw (0x00709C60), thiscall with one argument: as
// __fastcall with a dead edx, the callee pops the argument either way.
using QuadDrawFn = void(__fastcall*)(void* quad, void* unusedEdx, void* renderer);
const QuadDrawFn kOriginalDraw = reinterpret_cast<QuadDrawFn>(kScreenQuadDraw);

// The filter's state, one owner (function_sizes_test: no loose globals).
struct State {
	bool installed = false;
	void* device = nullptr;
	BloomPlan made;  // the plan the level textures were made for
	UInt32 madeFormat = 0;
	void* textures[kBloomMaxLevels]{};
	void* surfaces[kBloomMaxLevels]{};
	int loggedReason = -1;
	bool loggedChain = false;
};

State& S() {
	static State s;
	return s;
}

void ReleaseLevels() {
	for (UInt32 i = 0; i < kBloomMaxLevels; ++i) {
		d3d11::Release(S().surfaces[i]);
		d3d11::Release(S().textures[i]);
	}
	S().made = BloomPlan{};
	S().madeFormat = 0;
}

bool EnsureLevels(void* device, const BloomPlan& plan, UInt32 format) {
	if (device != S().device) {
		ReleaseLevels();
		S().device = device;
	}
	if (S().made.levelCount != 0 && BloomLevelsMatch(S().made, plan) && S().madeFormat == format) {
		return true;
	}
	ReleaseLevels();
	auto create = d3d9::Method<d3d9::CreateTextureFn>(device, d3d9::kDeviceCreateTexture);
	if (create == nullptr) {
		return false;
	}
	for (UInt32 i = 0; i < plan.levelCount; ++i) {
		if (create(device, plan.levels[i].width, plan.levels[i].height, 1, d3d9::kUsageRenderTarget, format,
		           d3d9::kPoolDefault, &S().textures[i], nullptr) < 0 ||
		    S().textures[i] == nullptr) {
			ReleaseLevels();
			return false;
		}
		auto level = d3d9::Method<d3d9::GetSurfaceLevelFn>(S().textures[i], d3d9::kTextureGetSurfaceLevel);
		if (level == nullptr || level(S().textures[i], 0, &S().surfaces[i]) < 0 || S().surfaces[i] == nullptr) {
			ReleaseLevels();
			return false;
		}
	}
	S().made = plan;
	S().madeFormat = format;
	return true;
}

void LogReason(const BloomPlan& plan) {
	const int reason = static_cast<int>(plan.reason);
	if (reason == S().loggedReason) {
		return;
	}
	S().loggedReason = reason;
	if (plan.action == BloomAction::Engine) {
		OBVR_LOG("Bloom filter: the engine's own first pass (one tap a buffer texel) - %s (source %u x %u, buffer "
		         "%u x %u)",
		         BloomReasonText(plan.reason), plan.source.width, plan.source.height, plan.target.width,
		         plan.target.height);
	}
}

void LogChain(const BloomPlan& plan) {
	if (S().loggedChain) {
		return;
	}
	S().loggedChain = true;
	char chain[160] = "";
	int used = 0;
	for (UInt32 i = 1; i < plan.levelCount && used >= 0 && used < static_cast<int>(sizeof(chain)); ++i) {
		used += std::snprintf(chain + used, sizeof(chain) - static_cast<UInt32>(used), "%s%u x %u", i > 1 ? ", " : "",
		                      plan.levels[i].width, plan.levels[i].height);
	}
	OBVR_LOG("Bloom filter: the first pass reads every pixel - the frame %u x %u drawn at %u x %u (each tap the mean "
	         "of 2 x 2 pixels), copied down through %s into the %u x %u buffer; the engine read one tap a %.1f x %.1f "
	         "block",
	         plan.source.width, plan.source.height, plan.levels[0].width, plan.levels[0].height,
	         used > 0 ? chain : "nothing more", plan.target.width, plan.target.height,
	         static_cast<double>(plan.source.width) / plan.target.width,
	         static_cast<double>(plan.source.height) / plan.target.height);
}

// The pass drawn into level 0 and copied down into the buffer. False when it
// could not be made; the caller then draws the engine's own pass.
bool DrawFiltered(void* device, const BloomPlan& plan, void* target, void* quad, void* edx, void* renderer) {
	auto getViewport = d3d9::Method<d3d9::GetViewportFn>(device, d3d9::kDeviceGetViewport);
	auto setViewport = d3d9::Method<d3d9::SetViewportFn>(device, d3d9::kDeviceSetViewport);
	auto setTarget = d3d9::Method<d3d9::SetRenderTargetFn>(device, d3d9::kDeviceSetRenderTarget);
	auto getDepth = d3d9::Method<d3d9::GetDepthStencilSurfaceFn>(device, d3d9::kDeviceGetDepthStencilSurface);
	auto setDepth = d3d9::Method<d3d9::SetDepthStencilSurfaceFn>(device, d3d9::kDeviceSetDepthStencilSurface);
	auto stretch = d3d9::Method<d3d9::StretchRectFn>(device, d3d9::kDeviceStretchRect);
	d3d9::Viewport viewport{};
	if (getViewport == nullptr || setViewport == nullptr || setTarget == nullptr || getDepth == nullptr ||
	    setDepth == nullptr || stretch == nullptr || getViewport(device, &viewport) < 0) {
		return false;
	}
	void* depth = nullptr;
	if (getDepth(device, &depth) < 0) {
		depth = nullptr;  // none bound
	}
	// No depth while drawing into the level: the pass tests none, and a depth
	// surface smaller than the level would cut the draw to its size.
	bool ok = setDepth(device, nullptr) >= 0 && setTarget(device, 0, S().surfaces[0]) >= 0;
	if (ok) {
		const d3d9::Viewport full{0, 0, plan.levels[0].width, plan.levels[0].height, 0.0f, 1.0f};
		ok = setViewport(device, &full) >= 0;
	}
	if (ok) {
		float* const ratio = reinterpret_cast<float*>(kBloomTexRatio0);
		const float engineU = ratio[2];
		const float engineV = ratio[3];
		ratio[2] = plan.offsetU;
		ratio[3] = plan.offsetV;
		kOriginalDraw(quad, edx, renderer);
		ratio[2] = engineU;
		ratio[3] = engineV;
		for (UInt32 i = 1; ok && i < plan.levelCount; ++i) {
			ok = stretch(device, S().surfaces[i - 1], nullptr, S().surfaces[i], nullptr, d3d9::kTexFilterLinear) >= 0;
		}
		ok = ok && stretch(device, S().surfaces[plan.levelCount - 1], nullptr, target, nullptr,
		                   d3d9::kTexFilterLinear) >= 0;
	}
	setTarget(device, 0, target);
	setDepth(device, depth);
	setViewport(device, &viewport);
	d3d11::Release(depth);
	return ok;
}

void __fastcall FilteredFirstPass(void* quad, void* edx, void* renderer) {
	void* const device = GetGameDevice();
	auto getTarget = device != nullptr ? d3d9::Method<d3d9::GetRenderTargetFn>(device, d3d9::kDeviceGetRenderTarget)
	                                   : nullptr;
	void* target = nullptr;
	if (getTarget == nullptr || getTarget(device, 0, &target) < 0 || target == nullptr) {
		kOriginalDraw(quad, edx, renderer);
		return;
	}
	auto describe = d3d9::Method<d3d9::GetDescFn>(target, d3d9::kSurfaceGetDesc);
	d3d9::SurfaceDesc desc{};
	if (describe == nullptr || describe(target, &desc) < 0) {
		d3d11::Release(target);
		kOriginalDraw(quad, edx, renderer);
		return;
	}
	const BloomPlan plan = PlanBloomFilter(GetConfig().bloomFilter, reinterpret_cast<const float*>(kBloomTexRatio0),
	                                       *reinterpret_cast<const UInt32*>(kBloomBufferSide),
	                                       {desc.width, desc.height});
	LogReason(plan);
	bool drawn = false;
	if (plan.action == BloomAction::Filtered) {
		if (EnsureLevels(device, plan, desc.format)) {
			drawn = DrawFiltered(device, plan, target, quad, edx, renderer);
		}
		if (drawn) {
			LogChain(plan);
		} else if (S().loggedReason != -2) {
			S().loggedReason = -2;
			OBVR_LOG("Bloom filter: the filtered pass could not be made (textures or device calls refused) - the "
			         "engine's own pass draws");
		}
	}
	d3d11::Release(target);
	if (!drawn) {
		kOriginalDraw(quad, edx, renderer);
	}
}

}  // namespace

void InstallBloomFilter() {
	if (S().installed) {
		return;
	}
	if (!mem::Verify(kBloomFirstPassDrawCall, kBloomFirstPassDrawBytes, sizeof(kBloomFirstPassDrawBytes))) {
		OBVR_LOG("Bloom filter: the bytes at %08X are not the bloom's first-pass draw as read - left alone, the "
		         "bloom keeps its one tap a buffer texel",
		         kBloomFirstPassDrawCall);
		mem::ReportForeignCode("Bloom filter", kBloomFirstPassDrawCall);
		return;
	}
	UInt8 call[5] = {0xE8, 0, 0, 0, 0};
	const UInt32 relative = reinterpret_cast<UInt32>(&FilteredFirstPass) - (kBloomFirstPassDrawCall + 5);
	for (int i = 0; i < 4; ++i) {
		call[1 + i] = static_cast<UInt8>(relative >> (8 * i));
	}
	if (!mem::SafeWrite(kBloomFirstPassDrawCall, call, sizeof(call))) {
		OBVR_LOG("Bloom filter: the write to %08X failed - left alone", kBloomFirstPassDrawCall);
		return;
	}
	S().installed = true;
	OBVR_LOG("Bloom filter: the bloom's first-pass draw (%08X) goes through OBVR - Render.BloomFilter=%d",
	         kBloomFirstPassDrawCall, GetConfig().bloomFilter ? 1 : 0);
}

}  // namespace obvr::render
