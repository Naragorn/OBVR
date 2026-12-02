#include "render/WaterReflectionStandIn.h"

#include "core/Log.h"
#include "core/Memory.h"
#include "render/D3D9Types.h"
#include "render/WaterReflection.h"
#include "render/WaterReflectionMsaa.h"

namespace obvr::render {
namespace {

using AddRefFn = UInt32(__stdcall*)(void* self);

// IDirect3DDevice9::CreateRenderTarget (entry 28, d3d9.h): width, height,
// format, multisample type and quality, lockable, the surface out, a shared
// handle. The one way to a multisampled colour target - a texture cannot be one.
using CreateRenderTargetFn = SInt32(__stdcall*)(void* self, UInt32 width, UInt32 height, UInt32 format,
                                               UInt32 multiSample, UInt32 multiSampleQuality, int lockable,
                                               void** surface, void* sharedHandle);

// D3DRS_MULTISAMPLEANTIALIAS (d3d9types.h): with it off a multisampled target
// takes every sample from the texel's middle - no gain at all.
constexpr UInt32 kRenderStateMultisampleAntialias = 161;

struct StandIn {
	bool capturing = false;  // the engine's reflection render is running
	UInt32 samples = 0;      // the setting, as samples a texel
	void* color = nullptr;
	void* depth = nullptr;
	WaterMsaaStandIn made{};     // what color and depth were made for
	WaterMsaaStandIn refused{};  // what the device would not make, bind or resolve
	bool standing = false;       // color is bound in the map's place
	void* device = nullptr;
	void* map = nullptr;          // the engine's surface stood for (a reference held)
	const void* captureMap = nullptr;  // the surface this reflection render's stand-in stood for (never read through)
	void* engineDepth = nullptr;  // the depth buffer the engine last asked for (a reference held)
	bool antialiasWasOff = false; // the render state turned on for the stand-in
	WaterStandInSetTargetFn originalSetTarget = nullptr;
	d3d9::SetDepthStencilSurfaceFn originalSetDepth = nullptr;
	bool depthHookRefused = false;
	UInt32 resolves = 0;
};
StandIn g;

void Release(void*& object) {
	if (object != nullptr) {
		if (auto release = d3d9::Method<d3d9::ReleaseFn>(object, d3d9::kUnknownRelease)) release(object);
	}
	object = nullptr;
}

void AddRef(void* object) {
	if (object != nullptr) {
		if (auto addRef = d3d9::Method<AddRefFn>(object, 1)) addRef(object);
	}
}

// While the stand-in stands the engine's depth buffer is only remembered.
SInt32 __stdcall HookedSetDepth(void* self, void* surface) {
	if (!g.standing) return g.originalSetDepth(self, surface);
	AddRef(surface);
	Release(g.engineDepth);
	g.engineDepth = surface;
	return 0;
}

bool EnsureDepthHook(void* device) {
	if (g.originalSetDepth != nullptr) return true;
	if (g.depthHookRefused) return false;
	auto** vtable = *reinterpret_cast<void***>(device);
	auto original = vtable != nullptr
		? reinterpret_cast<d3d9::SetDepthStencilSurfaceFn>(vtable[d3d9::kDeviceSetDepthStencilSurface])
		: nullptr;
	void* hook = reinterpret_cast<void*>(&HookedSetDepth);
	// The original before the patch: a call can come through the entry at once.
	g.originalSetDepth = original;
	if (original == nullptr ||
	    !mem::SafeWrite(reinterpret_cast<UInt32>(&vtable[d3d9::kDeviceSetDepthStencilSurface]), &hook,
	                    sizeof(hook))) {
		g.originalSetDepth = nullptr;
		g.depthHookRefused = true;
		OBVR_LOG("Water reflection samples: the device's SetDepthStencilSurface could not be hooked - "
		         "the map keeps one sample a texel");
		return false;
	}
	return true;
}

bool MakeStandIn(void* device, const WaterMsaaStandIn& want) {
	Release(g.color);
	Release(g.depth);
	g.made = {};
	auto createTarget = d3d9::Method<CreateRenderTargetFn>(device, d3d9::kDeviceCreateRenderTarget);
	auto createDepth =
		d3d9::Method<d3d9::CreateDepthStencilSurfaceFn>(device, d3d9::kDeviceCreateDepthStencilSurface);
	const SInt32 colorResult = createTarget != nullptr
		? createTarget(device, want.width, want.height, want.format, want.samples, 0, 0, &g.color, nullptr)
		: -1;
	const SInt32 depthResult = colorResult >= 0 && createDepth != nullptr
		? createDepth(device, want.width, want.height, d3d9::kFormatD24S8, want.samples, 0, 0, &g.depth, nullptr)
		: -1;
	if (colorResult < 0 || depthResult < 0 || g.color == nullptr || g.depth == nullptr) {
		Release(g.color);
		Release(g.depth);
		g.refused = want;
		OBVR_LOG("Water reflection samples: %u samples a texel refused for the %u x %u map (format %u; "
		         "colour %08X, depth %08X) - the map keeps one sample a texel",
		         want.samples, want.width, want.height, want.format, static_cast<UInt32>(colorResult),
		         static_cast<UInt32>(depthResult));
		return false;
	}
	g.made = want;
	OBVR_LOG("Water reflection samples: a stand-in of %u x %u texels with %u samples each made for the map "
	         "(format %u, depth D24S8)",
	         want.width, want.height, want.samples, want.format);
	return true;
}

void SetAntialias(void* device, UInt32 value) {
	if (auto setState = d3d9::Method<d3d9::SetRenderStateFn>(device, d3d9::kDeviceSetRenderState)) {
		setState(device, kRenderStateMultisampleAntialias, value);
	}
}

// The stand-in's depth buffer bound and the engine's kept for afterwards; the
// caller binds the colour.
bool Substitute(void* device, void* surface, const WaterMsaaStandIn& want) {
	if (!EnsureDepthHook(device)) {
		g.refused = want;
		return false;
	}
	if (!WaterMsaaStandInFits(g.made, want) && !MakeStandIn(device, want)) return false;
	void* current = nullptr;
	auto getDepth = d3d9::Method<d3d9::GetDepthStencilSurfaceFn>(device, d3d9::kDeviceGetDepthStencilSurface);
	if (getDepth == nullptr || getDepth(device, &current) < 0) current = nullptr;
	Release(g.engineDepth);
	g.engineDepth = current;  // GetDepthStencilSurface handed a reference
	if (g.originalSetDepth(device, g.depth) < 0) {
		g.originalSetDepth(device, g.engineDepth);
		Release(g.engineDepth);
		g.refused = want;
		OBVR_LOG("Water reflection samples: the stand-in's depth buffer was not taken - the map keeps one "
		         "sample a texel");
		return false;
	}
	UInt32 antialias = 1;
	auto getState = d3d9::Method<d3d9::GetRenderStateFn>(device, d3d9::kDeviceGetRenderState);
	if (getState == nullptr || getState(device, kRenderStateMultisampleAntialias, &antialias) < 0) antialias = 1;
	g.antialiasWasOff = antialias == 0;
	if (g.antialiasWasOff) SetAntialias(device, 1);
	AddRef(surface);
	g.map = surface;
	g.captureMap = surface;
	g.device = device;
	g.standing = true;
	return true;
}

// The engine's depth buffer and render state back, the references let go.
void StandDown(void* device) {
	g.originalSetDepth(device, g.engineDepth);
	if (g.antialiasWasOff) SetAntialias(device, 0);
	g.antialiasWasOff = false;
	Release(g.engineDepth);
	Release(g.map);
	g.standing = false;
}

// The stand-in's picture into the map. A resolve that fails leaves the map
// old, so that stand-in is not used again.
void Resolve(void* device) {
	auto stretch = d3d9::Method<d3d9::StretchRectFn>(device, d3d9::kDeviceStretchRect);
	const SInt32 result = stretch != nullptr
		? stretch(device, g.color, nullptr, g.map, nullptr, d3d9::kTexFilterNone)
		: -1;
	if (result < 0) {
		g.refused = g.made;
		OBVR_LOG("Water reflection samples: the stand-in could not be resolved into the map (%08X) - the map "
		         "keeps one sample a texel from now on",
		         static_cast<UInt32>(result));
		return;
	}
	if (g.resolves++ == 0) {
		OBVR_LOG("Water reflection samples: the capture rendered with %u samples a texel and resolved into "
		         "the %u x %u map%s",
		         g.made.samples, g.made.width, g.made.height,
		         g.antialiasWasOff ? " (the device's multisample antialiasing was off and is on for the capture)"
		                           : "");
	}
}

// The surface to bind for the engine's call.
void* SurfaceFor(void* device, UInt32 index, void* surface, bool isBackBuffer, bool isHudSubstitute) {
	d3d9::SurfaceDesc desc{};
	auto getDesc = surface != nullptr ? d3d9::Method<d3d9::GetDescFn>(surface, d3d9::kSurfaceGetDesc) : nullptr;
	const bool readable = getDesc != nullptr && getDesc(surface, &desc) >= 0;
	const WaterMsaaStandIn want{desc.width, desc.height, desc.format, g.samples};
	WaterMsaaTargetCall call;
	call.index = index;
	call.capturing = g.capturing;
	call.samples = g.samples;
	call.standing = g.standing;
	call.isStoodFor = g.standing && surface == g.map;
	call.candidate = IsWaterReflectionTargetCandidate(index, surface != nullptr, isBackBuffer, isHudSubstitute,
	                                                  readable, desc.width, desc.height);
	call.surfaceSamples = readable ? desc.multiSampleType : 0;
	call.refused = WaterMsaaStandInFits(g.refused, want);
	call.otherStoodFor = g.captureMap != nullptr && g.captureMap != surface;
	switch (ChooseWaterMsaaTargetStep(call)) {
		case WaterMsaaTargetStep::Substitute:
			return Substitute(device, surface, want) ? g.color : surface;
		case WaterMsaaTargetStep::Keep:
			return g.color;
		case WaterMsaaTargetStep::Resolve:
			Resolve(device);
			StandDown(device);
			return surface;
		case WaterMsaaTargetStep::Pass:
			break;
	}
	return surface;
}

}  // namespace

void BeginWaterReflectionCapture(UInt32 setting) {
	g.capturing = true;
	g.captureMap = nullptr;
	g.samples = WaterReflectionSamplesFor(setting);
}

void EndWaterReflectionCapture() {
	g.capturing = false;
	if (!g.standing) return;
	// The engine left its reflection render with the map still bound. What
	// follows may read the map at once (the stable capture's copy) or draw
	// into it, so the map takes the stand-in's place now. SetRenderTarget
	// sets the viewport to the whole target; the engine's own is put back.
	void* device = g.device;
	d3d9::Viewport viewport{};
	auto getViewport = d3d9::Method<d3d9::GetViewportFn>(device, d3d9::kDeviceGetViewport);
	const bool viewportKnown = getViewport != nullptr && getViewport(device, &viewport) >= 0;
	Resolve(device);
	g.originalSetTarget(device, 0, g.map);
	if (viewportKnown) {
		if (auto setViewport = d3d9::Method<d3d9::SetViewportFn>(device, d3d9::kDeviceSetViewport)) {
			setViewport(device, &viewport);
		}
	}
	StandDown(device);
}

SInt32 SetRenderTargetThroughWaterStandIn(WaterStandInSetTargetFn original, void* device, UInt32 index,
                                          void* surface, bool isBackBuffer, bool isHudSubstitute) {
	// Every other SetRenderTarget of the frame: two flags read.
	if (!g.standing && !g.capturing) return original(device, index, surface);
	g.originalSetTarget = original;
	void* bound = SurfaceFor(device, index, surface, isBackBuffer, isHudSubstitute);
	const SInt32 result = original(device, index, bound);
	if (bound == surface || result >= 0) return result;
	// The device did not take the stand-in: the engine's own surface after all.
	g.refused = g.made;
	OBVR_LOG("Water reflection samples: the device did not take the stand-in as its target (%08X) - the map "
	         "keeps one sample a texel",
	         static_cast<UInt32>(result));
	StandDown(device);
	return original(device, index, surface);
}

bool WaterStandInStanding() { return g.standing; }

UInt32 WaterStandInResolves() { return g.resolves; }

void ReleaseWaterStandIn() {
	Release(g.color);
	Release(g.depth);
	Release(g.engineDepth);
	Release(g.map);
	g.made = {};
	g.refused = {};
	g.standing = false;
	g.capturing = false;
	g.antialiasWasOff = false;
	g.samples = 0;
	g.resolves = 0;
	g.device = nullptr;
	g.captureMap = nullptr;
}

}  // namespace obvr::render
