#include "camera/FrameFilms.h"

#include "camera/LoadEdgeProbe.h"
#include "core/Config.h"
#include "core/Log.h"
#include "game/PlayerTeleport.h"
#include "render/GameDevice.h"
#include "render/HeadsetRenderer.h"
#include "render/HudLayer.h"
#include "render/SceneRenderHook.h"
#include "render/WaterReflectionHook.h"
#include "test/EyeDumpSeries.h"
#include "test/HandScriptRuntime.h"
#include "vr/OpenVRBackend.h"

namespace obvr::camera {

void DumpEyeFrames(const Config& config, bool marked, render::HeadsetRenderer& renderer, const NiPoint3& menuBase) {
	static test::EyeDumpSeries s_eyeSeries;
	char seriesName[96];
	if (!config.eyeDump ||
	    !test::StepEyeDumpSeries(s_eyeSeries, marked, test::HandScriptMarkName(), config.eyeDumpFrames,
	                             seriesName, sizeof(seriesName))) {
		return;
	}
	// Both eyes: the left beside the right, for what the two eyes disagree on at the same frame
	// (the grass, 2026-11-02); the log names the right. With Stereo=none the eye pictures are a
	// flat frame OBVR does not refresh, so the back buffer stands in for the right eye - the world
	// as the engine drew it once a frame, the control for the dual pass.
	const bool mono = config.tracker.stereo == vr::StereoMode::None;
	if (!mono) {
		renderer.DumpEye(render::GetGameDevice(), 0, seriesName, 2);
	}
	const bool written = mono ? renderer.DumpBackBuffer(render::GetGameDevice(), seriesName, 2)
	                          : renderer.DumpEye(render::GetGameDevice(), 1, seriesName, 2);
	if (config.waterCaptureTrace) {
		NiPoint3 feet{0.0f, 0.0f, 0.0f};
		const bool feetRead = game::ReadPlayerFeet(feet);
		OBVR_LOG("Water capture trace: the eye frame %s at scene call %u, the head's yaw %.3f, the feet %.2f %.2f %.2f (%s), the base %.2f %.2f %.2f",
		         seriesName, render::CurrentSceneCall(), static_cast<double>(test::HandScriptHeadYaw()),
		         static_cast<double>(feet.x), static_cast<double>(feet.y), static_cast<double>(feet.z),
		         feetRead ? "read" : "unread", static_cast<double>(menuBase.x),
		         static_cast<double>(menuBase.y), static_cast<double>(menuBase.z));
	}
	if (config.waterCaptureTrace && s_eyeSeries.left == 0) render::DumpWaterReflectionMapAtMark(s_eyeSeries.mark);
	if (!written || s_eyeSeries.left == 0) {
		OBVR_LOG("Render: the right eye's frames in a row %s %s (%u frames asked)", written ? "written up to" : "refused at",
		         seriesName, config.eyeDumpFrames);
	}
}

void RecordFrameFilms(const render::HeadsetRenderer& renderer, vr::OpenVRBackend& backend, const render::HudLayer& hud,
                      void* gameDevice, const Config& config, bool worldFrame, bool marked, const char* markName,
                      float dt) {
	renderer.RecordRightEye(gameDevice, config.record, marked, markName, dt);
	StepLoadEdgeProbe(renderer, backend, hud, gameDevice, config.loadEdgeProbe, worldFrame, dt);
}

}  // namespace obvr::camera
