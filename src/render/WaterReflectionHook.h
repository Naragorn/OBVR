#pragma once

namespace obvr::render {
bool InstallWaterReflectionHook();
// Debug.WaterCaptureTrace: the reflection map as the water reads it, written as
// OBVR-WaterMap-<mark>.bmp beside the game, every texel - its edges are what a bigger map or
// several samples a texel change. A file write: at a mark of a test run only.
void DumpWaterReflectionMapAtMark(const char* mark);
}