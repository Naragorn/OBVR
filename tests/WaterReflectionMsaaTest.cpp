#include <cstdio>

#include "render/WaterReflectionMsaa.h"

using namespace obvr::render;

namespace {

unsigned g_failures = 0;
unsigned g_checks = 0;

void Check(bool condition, const char* message) {
	++g_checks;
	if (!condition) {
		++g_failures;
		std::printf("FAIL: %s\n", message);
	}
}

// The call that is substituted: the map bound for the capture, four samples asked.
WaterMsaaTargetCall MapForCapture() {
	WaterMsaaTargetCall call;
	call.index = 0;
	call.capturing = true;
	call.samples = 4;
	call.candidate = true;
	call.surfaceSamples = 0;
	return call;
}

}  // namespace

int main() {
	// The setting.
	Check(WaterReflectionSamplesFor(0) == 0, "0 is off");
	Check(WaterReflectionSamplesFor(1) == 0, "1 sample is what the engine does: off");
	Check(WaterReflectionSamplesFor(2) == 2 && WaterReflectionSamplesFor(4) == 4 &&
	      WaterReflectionSamplesFor(8) == 8, "2, 4 and 8 are taken");
	Check(WaterReflectionSamplesFor(3) == 0 && WaterReflectionSamplesFor(6) == 0 &&
	      WaterReflectionSamplesFor(16) == 0 && WaterReflectionSamplesFor(0xFFFFFFFFu) == 0,
	      "anything else is off");

	// The target calls.
	Check(ChooseWaterMsaaTargetStep(MapForCapture()) == WaterMsaaTargetStep::Substitute,
	      "the map bound for the capture gets the stand-in");
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.index = 1;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Pass, "a second target is not ours");
		call.standing = true;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Pass,
		      "a second target is not ours while the stand-in stands either");
	}
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.capturing = false;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Pass,
		      "outside the reflection render nothing is substituted");
	}
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.samples = 0;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Pass, "off: the engine's own map");
	}
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.candidate = false;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Pass,
		      "the back buffer, the HUD's layer or an unreadable surface is no map");
	}
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.surfaceSamples = 4;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Pass,
		      "a map multisampled already needs no stand-in");
		call.surfaceSamples = 1;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Substitute,
		      "multisample type 1 is one sample: substituted");
	}
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.refused = true;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Pass,
		      "a stand-in the device refused is not asked for again");
	}
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.otherStoodFor = true;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Pass,
		      "a second surface in one reflection render gets no stand-in");
		call.standing = true;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Resolve,
		      "and it resolves the first one's stand-in");
	}
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.standing = true;
		call.isStoodFor = true;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Keep,
		      "the map bound again while the stand-in stands keeps the stand-in");
		call.capturing = false;
		call.samples = 0;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Keep,
		      "and that holds after the render ended and with the setting off: the picture is in the stand-in");
	}
	{
		WaterMsaaTargetCall call = MapForCapture();
		call.standing = true;
		call.isStoodFor = false;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Resolve,
		      "another target while the stand-in stands resolves it");
		call.capturing = false;
		call.candidate = false;
		call.samples = 0;
		call.refused = true;
		Check(ChooseWaterMsaaTargetStep(call) == WaterMsaaTargetStep::Resolve,
		      "whatever the other target is and whatever else says: a standing stand-in is resolved");
	}

	// The stand-in's surfaces.
	{
		const WaterMsaaStandIn made{1024, 1024, 21, 4};
		Check(WaterMsaaStandInFits(made, WaterMsaaStandIn{1024, 1024, 21, 4}), "the same map and samples fit");
		Check(!WaterMsaaStandInFits(made, WaterMsaaStandIn{2048, 1024, 21, 4}), "another width does not");
		Check(!WaterMsaaStandInFits(made, WaterMsaaStandIn{1024, 2048, 21, 4}), "another height does not");
		Check(!WaterMsaaStandInFits(made, WaterMsaaStandIn{1024, 1024, 22, 4}), "another format does not");
		Check(!WaterMsaaStandInFits(made, WaterMsaaStandIn{1024, 1024, 21, 8}), "other samples do not");
		Check(!WaterMsaaStandInFits(WaterMsaaStandIn{}, WaterMsaaStandIn{}), "nothing made fits nothing");
	}

	std::printf("%u checks, %u failures\n", g_checks, g_failures);
	return g_failures == 0 ? 0 : 1;
}
