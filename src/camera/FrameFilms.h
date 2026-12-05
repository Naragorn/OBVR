#pragma once

// The frame's picture instruments, run from the Present hook once the eye
// pictures are final (camera/CameraHook.cpp OnPresent): Debug.EyeDumpFrames'
// series of whole eyes, the harness's film of the right eye ([Debug] Record)
// and the load-edge probe ([Debug] LoadEdgeProbe, camera/LoadEdgeProbe.h).
// Kept out of CameraHook.cpp, which is over the file limit.

#include "camera/LoadEdgeProbe.h"
#include "game/NiMath.h"

namespace obvr {
struct Config;
}
namespace obvr::render {
class HeadsetRenderer;
}  // namespace obvr::render
namespace obvr::vr {
class OpenVRBackend;
}

namespace obvr::camera {

// Debug.EyeDumpFrames: the right eye every frame from the mark's on, at half size (test/EyeDumpSeries.h),
// for what one frame does to the next - the water's reflection under a turning head; with Debug.WaterCaptureTrace
// a line per frame (the head's yaw, the feet, the camera's base `menuBase`) and the reflection map at the run's
// last frame.
void DumpEyeFrames(const Config& config, bool marked, render::HeadsetRenderer& renderer, const NiPoint3& menuBase);

// The harness's film of the right eye (render::HeadsetRenderer::RecordRightEye), then the load-edge probe's
// step. `worldlessStreak`: the frames in a row without a camera pass or a menu, this one included (0: this
// frame drew the world or a menu).
void RecordFrameFilms(const render::HeadsetRenderer& renderer, vr::OpenVRBackend& backend, void* gameDevice,
                      const Config& config, UInt32 worldlessStreak, bool marked, const char* markName, float dt);

}  // namespace obvr::camera
