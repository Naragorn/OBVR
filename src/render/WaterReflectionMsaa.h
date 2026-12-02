#pragma once

// The water's reflection map rendered with several samples a texel.
//
// The engine renders its reflection map with one sample a texel, anew every
// frame (WaterReflectionMap.h). A reflected wall's edge is therefore a
// staircase of whole texels, and under a turning head the staircase lands on
// other texels every frame: the edges crawl (Nadi in the headset, 2026-12-02,
// at 1024 texels a side; 2048 stopped it - four times the texels, and at
// Anvil's harbour 0.4 to 3.2 ms of GPU time, docs/performance-spec.md).
// What the bigger map buys is four samples of the edge where there was one.
// Multisampling buys the same at the edge alone: the map stays as it is, the
// capture is rendered into a multisampled stand-in of the map's size, and the
// stand-in is resolved into the map when the engine leaves it. A texel on an
// edge then holds the share of it the wall covers, and the edge moves in
// steps of a part of a texel.
//
// Reading the map with four taps in the water's pixel shader - what was
// first planned - would only blur the staircase: the edge would still move
// by a whole texel a step.
//
// [Render] WaterReflectionSamples: 0 off, 2, 4 or 8 samples a texel.
//
// The decisions of the device calls live here, as pure functions; the calls
// themselves are render/WaterReflectionStandIn.cpp.

#include "core/Types.h"

namespace obvr::render {

// The samples a texel for the INI's value: 2, 4 and 8 are what Direct3D 9
// names as multisample types and the cards make; 0 and 1 are off, and so is
// everything else.
inline UInt32 WaterReflectionSamplesFor(UInt32 wanted) {
	return (wanted == 2 || wanted == 4 || wanted == 8) ? wanted : 0;
}

// What to do with one SetRenderTarget call of the engine.
enum class WaterMsaaTargetStep : UInt8 {
	Pass,        // not ours: the call goes through as it is
	Substitute,  // the map is bound for the capture: the stand-in is bound instead
	Keep,        // the map bound again while the stand-in stands: the stand-in again
	Resolve,     // another target while the stand-in stands: resolve into the map, then pass
};

struct WaterMsaaTargetCall {
	UInt32 index = 0;          // the render target's index in the call
	bool capturing = false;    // the engine's reflection render is running
	UInt32 samples = 0;        // WaterReflectionSamplesFor of the setting
	bool standing = false;     // the stand-in is bound in the map's place
	bool isStoodFor = false;   // the call's surface is the map the stand-in stands for
	bool candidate = false;    // IsWaterReflectionTargetCandidate of the call's surface
	UInt32 surfaceSamples = 0; // the call's surface's own multisample type
	bool refused = false;      // a stand-in for this very map could not be made before
	bool otherStoodFor = false; // this reflection render already had a stand-in for another surface
};

inline WaterMsaaTargetStep ChooseWaterMsaaTargetStep(const WaterMsaaTargetCall& call) {
	// The engine draws into target 0 only; another index is none of this.
	if (call.index != 0) return WaterMsaaTargetStep::Pass;
	if (call.standing) {
		return call.isStoodFor ? WaterMsaaTargetStep::Keep : WaterMsaaTargetStep::Resolve;
	}
	if (!call.capturing || call.samples == 0 || !call.candidate) return WaterMsaaTargetStep::Pass;
	// A map that is multisampled already (another plugin's) needs no stand-in,
	// and one whose stand-in the device refused is not asked for every frame.
	if (call.surfaceSamples > 1 || call.refused) return WaterMsaaTargetStep::Pass;
	// One surface a reflection render: a second target of another size would
	// have the stand-in made anew twice a frame. The same surface bound again
	// after another target goes on in the stand-in, which still holds its
	// picture and depth.
	if (call.otherStoodFor) return WaterMsaaTargetStep::Pass;
	return WaterMsaaTargetStep::Substitute;
}

// The stand-in's surfaces as they were made, and whether they still fit a map.
struct WaterMsaaStandIn {
	UInt32 width = 0;
	UInt32 height = 0;
	UInt32 format = 0;
	UInt32 samples = 0;
};

inline bool WaterMsaaStandInFits(const WaterMsaaStandIn& have, const WaterMsaaStandIn& want) {
	return have.samples != 0 && have.width == want.width && have.height == want.height &&
	       have.format == want.format && have.samples == want.samples;
}

}  // namespace obvr::render
