#include "core/ConfigDebug.h"

#include "core/Config.h"
#include "core/ConfigRead.h"
#include "core/Log.h"
#include "game/ScriptClockLogic.h"
#include "stage/DomeLook.h"
#include "vr/SneakIndicator.h"

namespace obvr {

namespace {

// The alchemy card's and prediction's [Debug] keys (ui/AlchemyCard.h, game/AlchemyPredict.h).
void ReadAlchemyCardDebug(Config& config, const char* path) {
	config.alchemyPredictCheck = config_read::ReadBool("Debug", "AlchemyPredictCheck", config.alchemyPredictCheck, path);
	config_read::ReadText("Debug", "AlchemyPredictCases", config.alchemyPredictCases,
	                      sizeof(config.alchemyPredictCases), path);
	config_read::ReadText("Debug", "AlchemyCardTest", config.alchemyCardTest, sizeof(config.alchemyCardTest), path);
	config.alchemyCardTrace = config_read::ReadBool("Debug", "AlchemyCardTrace", config.alchemyCardTrace, path);
}

}  // namespace

void ReadRecordStep(Config& config, const char* path) {
	using config_read::ReadBool;
	using config_read::ReadFloat;
	using config_read::ReadUInt;
	test::RecordSettings& r = config.record;
	r.enabled = ReadBool("Debug", "Record", r.enabled, path);
	config.loadEdgeProbe = ReadUInt("Debug", "LoadEdgeProbe", config.loadEdgeProbe, path);
	r.seconds = ReadFloat("Debug", "RecordSeconds", r.seconds, path);
	r.every = ReadUInt("Debug", "RecordEvery", r.every, path);
	r.width = ReadUInt("Debug", "RecordWidth", r.width, path);
	r.cropLeft = ReadFloat("Debug", "RecordCropLeft", r.cropLeft, path);
	r.cropTop = ReadFloat("Debug", "RecordCropTop", r.cropTop, path);
	r.cropRight = ReadFloat("Debug", "RecordCropRight", r.cropRight, path);
	r.cropBottom = ReadFloat("Debug", "RecordCropBottom", r.cropBottom, path);
}

void ReadDebugTracesStep(Config& config, const char* path) {
	config.scriptTimeTraceMs = game::ScriptClockThresholdMs(
		config_read::ReadFloat("Debug", "ScriptTimeTraceMs", config.scriptTimeTraceMs, path));
	config.flameTrace = config_read::ReadBool("Debug", "FlameTrace", config.flameTrace, path);
	config.tabletTrace = config_read::ReadBool("Debug", "TabletTrace", config.tabletTrace, path);
	config_read::ReadText("Debug", "PretendNews", config.pretendNews, sizeof(config.pretendNews), path);
	config.handLagTraceFrames = config_read::ReadUInt("Debug", "HandLagTrace", config.handLagTraceFrames, path);
	config.handFitProbeFrames = config_read::ReadUInt("Debug", "HandFitProbe", config.handFitProbeFrames, path);
	config.limbProbe = config_read::ReadBool("Debug", "LimbProbe", config.limbProbe, path);
	config.physicsStepTimes = config_read::ReadBool("Debug", "PhysicsStepTimes", config.physicsStepTimes, path);
	config.showHandBodies = config_read::ReadBool("Debug", "ShowHandBodies", config.showHandBodies, path);
	config.hands.weaponSide = config_read::ReadUInt("Debug", "WeaponSide", config.hands.weaponSide, path);
	config.body.wearCheckAsPlayer =
		config_read::ReadBool("Debug", "WearCheckAsPlayer", config.body.wearCheckAsPlayer, path);
	config.nativeMenuTrace = config_read::ReadBool("Debug", "NativeMenuTrace", config.nativeMenuTrace, path);
	config.mirrorMouthTest = config_read::ReadUInt("Debug", "MirrorMouthTest", config.mirrorMouthTest, path);
	config.alchemyProbe = config_read::ReadBool("Debug", "AlchemyProbe", config.alchemyProbe, path);
	config_read::ReadText("Debug", "AlchemyProbeIngredients", config.alchemyProbeIngredients,
	                      sizeof(config.alchemyProbeIngredients), path);
	config.alchemyBenchPlace = config_read::ReadBool("Debug", "AlchemyBenchPlace", config.alchemyBenchPlace, path);
	config.alchemyBenchTrace = config_read::ReadUInt("Debug", "AlchemyBenchTrace", config.alchemyBenchTrace, path);
	ReadAlchemyCardDebug(config, path);
}

void ReadLoadingStageLookStep(Config& config, const char* path) {
	char word[32] = {};
	config_read::ReadText("Render", "LoadingStageLook", word, sizeof(word), path);
	if (word[0] != 0 && !stage::ParseDomeLook(word, config.loadingStageLook)) {
		OBVR_LOG("Config: [Render] LoadingStageLook=%s is not sky or dark - kept %s", word,
		         stage::kDomeLookNames[static_cast<UInt32>(config.loadingStageLook)]);
	}
}

void ReadSneakIndicatorStep(Config& config, const char* path) {
	vr::HandSettings& h = config.hands;
	char sneakWord[32] = {};
	config_read::ReadText("Hands", "SneakIndicator", sneakWord, sizeof(sneakWord), path);
	if (sneakWord[0] != 0 && !vr::ParseSneakIndicator(sneakWord, h.sneakIndicator)) {
		OBVR_LOG("Config: [Hands] SneakIndicator=%s is not vignette or eye - kept %s", sneakWord,
		         vr::kSneakIndicatorNames[static_cast<UInt32>(h.sneakIndicator)]);
	}
}

void ReadLetGoAndThrowStep(Config& config, const char* path) {
	using config_read::ReadBool;
	using config_read::ReadFloat;
	game::WeaponReleaseSettings& wr = config.hands.weaponRelease;
	wr.enabled = ReadBool("Hands", "WeaponHold", wr.enabled, path);
	wr.releaseSeconds = ReadFloat("Hands", "WeaponReleaseSeconds", wr.releaseSeconds, path);
	wr.throwStrength = ReadFloat("Hands", "WeaponThrowStrength", wr.throwStrength, path);
	wr.sheatheAtOnce = ReadBool("Hands", "SheatheAtOnce", wr.sheatheAtOnce, path);
	config.hands.brace.enabled = ReadBool("Hands", "BraceOnSurfaces", config.hands.brace.enabled, path);
	game::ThrowHitSettings& th = config.hands.throwHit;
	th.enabled = ReadBool("Hands", "ThrowHits", th.enabled, path);
	th.bounceBack.enabled = ReadBool("Hands", "BounceBack", th.bounceBack.enabled, path);
	th.bounceBack.returnShare = ReadFloat("Hands", "BounceBackShare", th.bounceBack.returnShare, path);
	th.bounceBack.guideSeconds = ReadFloat("Hands", "BounceBackGuideSeconds", th.bounceBack.guideSeconds, path);
}

void TorchReleaseFollowsWeaponStep(Config& config, const char*) {
	vr::HandSettings& h = config.hands;
	h.torchRelease.releaseSeconds = h.weaponRelease.releaseSeconds;
	h.torchRelease.throwStrength = h.weaponRelease.throwStrength;
}

void HandsFollowFullVrStep(Config& config, const char*) { config.hands.enabled = config.fullVrMode; }

// The headset turning the view only (Nexus, imoody, 2026-11-02: the mouse and
// the stick aim, the headset turns and tilts the camera on top, not the aim):
// seated, with the headset steering the view, the aim follows no gaze, the
// source aim is off and the vertical look is the mouse's - the three that
// would hand the aim to the head. Full VR (the hands aim) leaves them be.
void HeadTurnsViewOnlyStep(Config& config, const char*) {
	if (!config.headTurnsViewOnly || !config.tracker.headLook || config.fullVrMode) {
		return;
	}
	if (config.aimFollowsGaze || config.aimAtSource || config.look.blockVerticalLook) {
		OBVR_LOG("Config: Look.HeadTurnsViewOnly=1 - the headset turns the view only: AimFollowsGaze, AimAtSource "
		         "and BlockVerticalLook are off with it (were %d %d %d)",
		         config.aimFollowsGaze ? 1 : 0, config.aimAtSource ? 1 : 0, config.look.blockVerticalLook ? 1 : 0);
	}
	config.aimFollowsGaze = false;
	config.aimAtSource = false;
	config.look.blockVerticalLook = false;
}

void TorchSpinFollowsWeaponStep(Config& config, const char*) {
	config.hands.torchRelease.throwSpinStrength = config.hands.weaponRelease.throwSpinStrength;
}

}  // namespace obvr
