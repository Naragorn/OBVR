#pragma once

// The multisampled stand-in for the water's reflection map, at the device
// (render/WaterReflectionMsaa.h says why and holds the decisions).
//
// The SetRenderTarget hook sends the engine's call through here. While the
// engine renders the reflection, the map's surface is answered with a
// multisampled surface of the map's size and a depth buffer of the same
// samples; the engine's SetDepthStencilSurface calls are held back meanwhile
// (one sample a texel cannot be drawn with a multisampled target) and the
// last one is handed on afterwards. When the engine binds its next target, or
// its reflection render ends, the stand-in is resolved into the map
// (StretchRect), so the water's pixel shader reads the engine's own texture
// as ever.
//
// Cost outside the reflection render: two flags read a SetRenderTarget call,
// one a SetDepthStencilSurface call.
//
// Not handled: a device reset. The surfaces live in the default pool, like
// OBVR's other surfaces on the game's device, and the game in the headset
// does not reset its device.

#include "core/Types.h"

namespace obvr::render {

using WaterStandInSetTargetFn = SInt32(__stdcall*)(void* self, UInt32 index, void* surface);

// The engine's reflection render begins (WaterReflectionHook.cpp, before the
// engine's own function). `setting` is [Render] WaterReflectionSamples.
void BeginWaterReflectionCapture(UInt32 setting);

// It ended: a stand-in still standing is resolved and the map bound in its
// place, so what follows reads and draws the map itself.
void EndWaterReflectionCapture();

// The engine's SetRenderTarget(index, surface) through the stand-in:
// `original` is the device's own method.
SInt32 SetRenderTargetThroughWaterStandIn(WaterStandInSetTargetFn original, void* device, UInt32 index,
                                          void* surface, bool isBackBuffer, bool isHudSubstitute);

// Whether the stand-in is bound in the map's place right now.
bool WaterStandInStanding();

// How many captures were resolved into the map since the start.
UInt32 WaterStandInResolves();

// The stand-in's surfaces let go and its state forgotten (a test's end; the
// depth hook stays in the device's table).
void ReleaseWaterStandIn();

struct WaterReflectionCaptureScope {
	explicit WaterReflectionCaptureScope(UInt32 setting) { BeginWaterReflectionCapture(setting); }
	~WaterReflectionCaptureScope() { EndWaterReflectionCapture(); }
	WaterReflectionCaptureScope(const WaterReflectionCaptureScope&) = delete;
	WaterReflectionCaptureScope& operator=(const WaterReflectionCaptureScope&) = delete;
};

}  // namespace obvr::render
