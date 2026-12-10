#include "camera/ViewFade.h"

#include "core/Config.h"
#include "core/Log.h"
#include "game/GameAddresses.h"
#include "game/MenuMode.h"
#include "game/MenuPause.h"
#include "game/MenuType.h"
#include "game/ScreenFaders.h"
#include "platform/Win32Min.h"
#include "vr/OpenVRBackend.h"
#include "vr/ScreenFade.h"

namespace obvr::camera {
namespace {

// The per-frame trace ([Debug] LoadTrace): a few loads' worth.
constexpr UInt32 kTraceLinesMax = 600;

// What the fade keeps from frame to frame, owned here.
struct ViewFadeLive {
	vr::ScreenFadeState fade;
	bool heldBlack = false;  // the held pair is the load's black (vr::HeldPairBlackAfter)
	float now = 0.0f;        // what the compositor holds from OBVR
	float picture = 0.0f;    // what the fresh eye pair carries
	bool wasLoadingBlack = false;  // last step's
	long long lastCounter = 0;
};
ViewFadeLive& Live() {
	static ViewFadeLive s_live;
	return s_live;
}

float SecondsSinceLastStep() {
	const long long now = ReadPerformanceCounter();
	const long long frequency = ReadPerformanceFrequency();
	const long long last = Live().lastCounter;
	Live().lastCounter = now;
	return last == 0 || frequency <= 0 ? 0.0f
	                                   : static_cast<float>(static_cast<double>(now - last) /
	                                                        static_cast<double>(frequency));
}

// The change lines, the first several times each.
// A load's black said where it starts (the load's black whole from below) and where it starts to lift.
void SayChanges(const ViewFadeFrame& frame, float viewBefore, float viewAfter, float pictureBefore,
                float pictureAfter, const float (&opacities)[3], bool loadingBlack, float carriedBefore,
                float carriedAfter) {
	static UInt32 s_pictureLines = 12;
	if (pictureAfter >= vr::kWholeFade && pictureBefore < vr::kWholeFade && s_pictureLines > 0) {
		--s_pictureLines;
		OBVR_LOG("Screen fade: the eye pictures black too (frame %u) - nothing of the world in them for the "
		         "headset to show past the compositor's fade",
		         frame.frame);
	}
	static UInt32 s_blackLines = 12;
	static UInt32 s_fadeLines = 16;
	if (carriedAfter >= 1.0f && carriedBefore < 1.0f && s_blackLines > 0) {
		--s_blackLines;
		OBVR_LOG("Render: the held eyes blacked out behind a loading screen (frame %u) - not the last world frame "
		         "frozen with the hands in it; the whole view black with the compositor's fade",
		         frame.frame);
	}
	if (carriedBefore >= 1.0f && carriedAfter < 1.0f && s_blackLines > 0) {
		--s_blackLines;
		OBVR_LOG("Screen fade: the load's black let go (frame %u) - the world shown again, the view lifts over at "
		         "least %.2f s",
		         frame.frame, static_cast<double>(vr::kLoadBlackLiftSeconds));
	}
	const bool black = viewAfter >= 0.99f && viewBefore < 0.99f;
	const bool back = viewAfter == 0.0f && viewBefore > 0.0f;
	if ((black || back) && s_fadeLines > 0 && !loadingBlack) {
		--s_fadeLines;
		OBVR_LOG("Screen fade: the view %s (the faders at %.2f %.2f %.2f)",
		         black ? "black with the game's fade" : "back from the game's fade",
		         static_cast<double>(opacities[0]), static_cast<double>(opacities[1]),
		         static_cast<double>(opacities[2]));
	}
}

}  // namespace

float StepViewFade(const Config& config, const vr::OpenVRBackend& backend, const ViewFadeFrame& frame) {
	ViewFadeLive& live = Live();
	const bool menuMode = game::IsMenuMode();
	const UInt32 top = menuMode ? game::TopVisibleMenu() : game::kMenuIdNone;
	const bool loading = game::LoadingThreadActive() || (menuMode && top == game::kMenuIdLoading);
	float opacities[addr::kScreenFaderCount] = {};
	game::ReadScreenFaderOpacities(opacities);

	const bool wasLoadingBlack = live.wasLoadingBlack;
	live.heldBlack = vr::HeldPairBlackAfter(live.heldBlack, frame.held, frame.heldBlacked);
	vr::ScreenFadeInput in;
	in.enabled = config.look.fadesInView;
	in.worldFrame = vr::ViewFadeWorldFrame(frame.worldShown, loading, menuMode, top);
	in.worldUnderMenu = vr::WorldUnderMenuFrame(frame.worldShown && !frame.held, loading, menuMode, top);
	in.teleportFading = frame.teleportFading;
	in.opacity = vr::ViewFadeOpacity(opacities, addr::kScreenFaderCount);  // not the letterbox
	in.loadingBlack = frame.held && live.heldBlack;
	in.frameSeconds = SecondsSinceLastStep();
	in.pictureFades = frame.pictureCanFade;
	in.pictureShaded = frame.pictureShaded;
	const float carriedBefore = live.fade.carried;
	const float pictureBefore = live.picture;
	const float viewBefore = ViewFadeNow();
	const vr::ScreenFadeStep step = vr::StepScreenFade(live.fade, in);
	live.now = live.fade.owned ? live.fade.sent : 0.0f;
	live.picture = step.picture;
	if (step.send) {
		backend.FadeToColor(0.0f, 0.0f, 0.0f, 0.0f, step.alpha);
	}
	SayChanges(frame, viewBefore, ViewFadeNow(), pictureBefore, live.picture, opacities, in.loadingBlack,
	           carriedBefore, live.fade.carried);
	live.wasLoadingBlack = in.loadingBlack;

	static UInt32 s_traceLines = 0;
	// The frames where something is decided: the load's black, a fade held or sent, a fader up.
	const bool tracing = config.loadTrace && (in.loadingBlack || wasLoadingBlack || live.fade.carried > 0.0f ||
	                                          live.now > 0.0f || live.picture > 0.0f || step.send ||
	                                          in.opacity > 0.0f);
	if (tracing && s_traceLines < kTraceLinesMax) {
		++s_traceLines;
		OBVR_LOG("View fade trace: frame %u - held %d, held black %d, loading %d, menu mode %d top 0x%03X, world's "
		         "%d, faders %.2f, the load's black %.2f, the compositor %.2f, the picture %.2f%s",
		         frame.frame, frame.held ? 1 : 0, in.loadingBlack ? 1 : 0, loading ? 1 : 0, menuMode ? 1 : 0, top,
		         in.worldFrame ? 1 : 0, static_cast<double>(in.opacity), static_cast<double>(live.fade.carried),
		         static_cast<double>(live.now), static_cast<double>(live.picture), step.send ? " (sent)" : "");
	}
	return live.picture;
}

float ViewFadeNow() { return Live().now > Live().picture ? Live().now : Live().picture; }

}  // namespace obvr::camera
