#include "camera/LoadEdgeProbe.h"

#include "camera/ViewFade.h"
#include "core/Log.h"
#include "game/MenuMode.h"
#include "game/MenuPause.h"
#include "game/MenuType.h"
#include "platform/Win32Min.h"
#include "render/D3D9Types.h"
#include "render/EyeRecorder.h"
#include "render/HeadsetRenderer.h"
#include "render/HudLayer.h"
#include "test/LoadEdgeProbePlan.h"
#include "test/RecordingPlan.h"
#include "vr/OpenVRBackend.h"
#include "vr/ScreenFade.h"

namespace obvr::camera {
namespace {

constexpr UInt32 kFilmWidth = 256;
constexpr char kFolder[] = "OBVR-LoadEdge";

struct ProbeLive {
	test::LoadEdgeProbe plan;
	UInt32 frame = 0;           // presented frames this session, the probe's own count
	bool folderMade = false;
	bool drain = false;         // films still to read back after a window
	UInt32 drainFrames = 0;
};

ProbeLive& Live() {
	static ProbeLive s_live;
	return s_live;
}

test::RecordSettings FilmSettings(bool on) {
	test::RecordSettings s;
	s.enabled = on;
	s.seconds = test::kRecordMaxSeconds;  // the window, not the time, ends the film
	s.every = 1;
	s.width = kFilmWidth;
	s.prefix = "OBVR-LoadEdge\\";
	return s;
}

// The three films of the probe, a frame each: started with the window, off
// after it (the channel then only reads back what it copied before).
void Film(const render::HeadsetRenderer& renderer, const render::HudLayer& hud, void* device, bool on, bool started,
          UInt32 slot, float dt) {
	const test::RecordSettings settings = FilmSettings(on);
	const test::LoadEdgeChannel eyes[2] = {test::LoadEdgeChannel::kLeftEye, test::LoadEdgeChannel::kRightEye};
	char mark[16];
	for (UInt32 eye = 0; eye < 2; ++eye) {
		void* surface = nullptr;
		UInt32 width = 0;
		UInt32 height = 0;
		UInt32 format = 0;
		const bool have = renderer.EyeForRecording(eye, surface, width, height, format);
		test::LoadEdgeMark(slot, eyes[eye], mark, sizeof(mark));
		render::StepEyeRecorder(static_cast<UInt32>(eyes[eye]), device, have ? surface : nullptr, width, height, format,
		                        settings, started, mark, dt);
	}
	test::LoadEdgeMark(slot, test::LoadEdgeChannel::kHudLayer, mark, sizeof(mark));
	render::StepEyeRecorder(static_cast<UInt32>(test::LoadEdgeChannel::kHudLayer), device, hud.CaptureSurface(),
	                        hud.CaptureWidth(), hud.CaptureHeight(), render::d3d9::kFormatA8R8G8B8, settings, started,
	                        mark, dt);
}

void SayFrame(const test::LoadEdgeStep& step, vr::OpenVRBackend& backend, bool worldFrame, UInt32 frame) {
	vr::openvr::CompositorFrameTiming timing{};
	timing.size = static_cast<UInt32>(sizeof(timing));
	const bool timed = backend.GetFrameTiming(timing, 1);
	const bool menu = game::IsMenuMode();
	const float fade = ViewFadeNow();
	const render::EyeRecorderStats films = render::EyeRecorderTotals();
	OBVR_LOG("Load edge: load %u frame %u (+%u) - world %d, menu %d top 0x%03X, the view's fade %.2f, the HUD at %.2f; "
	         "the compositor's last frame %u%s: presents %u, mispresented %u, dropped %u, reprojection 0x%X; films "
	         "dropped so far %u (the writer behind), %u refused",
	         step.load, frame, step.index, worldFrame ? 1 : 0, menu ? 1 : 0, menu ? game::TopVisibleMenu() : 0u,
	         static_cast<double>(fade), static_cast<double>(vr::HudFadeScale(fade)), timing.frameIndex,
	         timed ? "" : " (not read)", timing.numFramePresents, timing.numMisPresented, timing.numDroppedFrames,
	         timing.reprojectionFlags, films.skippedSlots, films.failed);
}

}  // namespace

void StepLoadEdgeProbe(const render::HeadsetRenderer& renderer, vr::OpenVRBackend& backend,
                       const render::HudLayer& hud, void* gameDevice, UInt32 keep, bool worldFrame, float dt) {
	ProbeLive& live = Live();
	++live.frame;
	if (keep == 0 && !live.drain) {
		return;
	}
	const bool loading = game::LoadingThreadActive() ||
	                     (game::IsMenuMode() && game::TopVisibleMenu() == game::kMenuIdLoading);
	const test::LoadEdgeStep step = test::StepLoadEdge(live.plan, test::LoadEdgeKeep(keep), loading);
	if (step.started) {
		if (!live.folderMade) {
			live.folderMade = true;
			CreateDirectoryA(kFolder, nullptr);
		}
		OBVR_LOG("Load edge: load %u (slot %u) at frame %u - %u frames filmed from here, both eyes and the HUD layer, "
		         "in %s\\%u-L, -R and -H",
		         step.load, step.slot, live.frame, test::kLoadEdgeFrames, kFolder, step.slot);
	}
	if (step.open) {
		live.drain = true;
		live.drainFrames = test::kRecordLagFrames + 2;
		Film(renderer, hud, gameDevice, true, step.started, step.slot, dt);
		SayFrame(step, backend, worldFrame, live.frame);
		return;
	}
	if (live.drain) {
		// The window closed: the films off, the read-back slots emptied over the next frames.
		Film(renderer, hud, gameDevice, false, false, 0, dt);
		live.drain = --live.drainFrames > 0;
	}
}

}  // namespace obvr::camera
