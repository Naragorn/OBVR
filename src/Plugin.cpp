#include "camera/CameraHook.h"
#include "core/Config.h"
#include "core/CrashHandler.h"
#include "core/Log.h"
#include "game/GameAddresses.h"
#include "game/ConsoleLine.h"
#include "game/GuideReturn.h"
#include "game/HandControls.h"
#include "game/OsCursor.h"
#include "game/NativeMenuPrototype.h"
#include "game/VRMenuBridge.h"
#include "game/PlayerBody.h"
#include "game/QuickKeyPages.h"
#include "game/SelfCheck.h"
#include "game/SkillCredit.h"
#include "game/StrikeRules.h"
#include "obse/OpcodeBase.h"
#include "obse/PluginInterface.h"
#include "platform/PluginPath.h"
#include "platform/UpdateFetch.h"
#include "platform/Win32Min.h"
#include "perf/Profiler.h"
#include "test/WaterVRTestRuntime.h"

namespace {

constexpr const char* kPluginName = "OBVR";

// Reported to OBSE. Still 1, unchanged since 0.0.1 - it identifies the
// plugin, not the milestone.
constexpr UInt32 kPluginVersion = 1;

// xOBSE reports itself as version 22. Older OBSE revisions do not know some
// fields of the interface struct, none of which OBVR touches - so the check
// is only a coarse lower bound.
constexpr UInt32 kMinimumObseVersion = 20;

}  // namespace

extern "C" {

__declspec(dllexport) bool OBSEPlugin_Query(const obvr::obse::Interface* obse,
                                            obvr::obse::Info* info) {
	info->infoVersion = obvr::obse::Info::kInfoVersion;
	info->name = kPluginName;
	info->version = kPluginVersion;

	obvr::log::Open("OBVR.log");
	OBVR_LOG("OBVR %s (plugin version %u) - Query", OBVR_VERSION_STRING, kPluginVersion);
	// Branch beta10-diag only: beta 10 for one tester whose game crashed in the sound loop
	// (0x006AE93E), with the crash report that walks the sound map (from d74f7378).
	OBVR_LOG("OBVR build: beta 10 with the sound-loop crash report - a diagnostic build");

	if (obse->isEditor != 0) {
		// There is no game camera to hook in the Construction Set. The plugin
		// still loads, but does nothing.
		OBVR_LOG("Editor detected, OBVR stays inactive");
		return true;
	}

	OBVR_LOG("OBSE version %u, Oblivion version %08X", obse->obseVersion, obse->oblivionVersion);
	obvr::game::NoteSelfCheckObse(obse->oblivionVersion);

	if (obse->obseVersion < kMinimumObseVersion) {
		OBVR_LOG("OBSE too old: %u, needs at least %u", obse->obseVersion, kMinimumObseVersion);
		return false;
	}

	if (obse->oblivionVersion != obvr::addr::kOblivionVersion_1_2_416) {
		// Every hook address applies to 1.2.0.416 and nothing else.
		OBVR_LOG("Wrong Oblivion version: %08X, needs %08X",
		         obse->oblivionVersion, obvr::addr::kOblivionVersion_1_2_416);
		return false;
	}

	return true;
}

__declspec(dllexport) bool OBSEPlugin_Load(const obvr::obse::Interface* obse) {
	OBVR_LOG("OBVR %u - Load", kPluginVersion);

	if (obse->isEditor != 0) {
		return true;
	}

	// The co-save's key: without a base of its own xOBSE never calls the
	// save callback (obse/OpcodeBase.h), and the quick-key pages are lost.
	if (obvr::obse::ClaimOpcodeBase(obse, obvr::obse::kOpcodeBase) == obvr::obse::OpcodeBaseVerdict::Own) {
		OBVR_LOG("OBSE: opcode base %04X claimed - the key of OBVR's co-save chunk", obvr::obse::kOpcodeBase);
	} else {
		OBVR_LOG("OBSE: no opcode base claimed - xOBSE will skip OBVR's co-save, the quick-key pages stay unsaved");
	}

	obvr::GetConfig().Load("OBVR.ini");
	// A newer start guide than the player's OBVR.ini has seen: once more (ui/GuideRevision.h).
	obvr::game::ReturnGuideForNewRevision();
	obvr::perf::Profiler::Instance().Configure(obvr::GetConfig().performance);
	// A crash writes the performance ring before the crash loggers run.
	obvr::crash::SetCrashSaver(+[] { obvr::perf::Profiler::Instance().SaveOnCrash(); });
	// Before the camera hook can refuse anything: the install is checked
	// whatever else is switched off.
	obvr::game::InstallSelfCheck(obse);
	if (obvr::GetConfig().checkForUpdates) {
		obvr::platform::StartUpdateCheck();
	} else {
		OBVR_LOG("Update check: switched off in OBVR.ini ([Updates] CheckForUpdates=0)");
	}
	if (obvr::GetConfig().nativeMenuLifecycleProbe) {
		if (!obvr::game::vrbridge::InstallNativeMenuLifecycleProbe()) {
			OBVR_LOG("Native menu lifecycle probe was not installed; runtime diagnostics disabled");
		}
	}

	if (!obvr::GetConfig().cameraHookEnabled) {
		OBVR_LOG("Camera hook disabled by configuration");
		return true;
	}

	if (!obvr::camera::Install()) {
		// The hook fails softly on purpose: Oblivion should stay startable
		// without the VR camera rather than die while loading.
		OBVR_LOG("Camera hook not installed, OBVR stays inactive");
		return true;
	}

	// The body's POV-switch patches, only with the body on at start: they
	// are Enhanced Camera's way of having the third-person body present
	// after a load in first person, and there is no reason to change the
	// engine for a feature that is off. Failing softly, like everything
	// else: the body then shows up after one view switch instead.
	if (obvr::GetConfig().body.visible && obvr::GetConfig().body.povSwitchPatch) {
		obvr::game::InstallPlayerBodyPatches();
	}

	obvr::game::InstallOsCursorAnswer();
	obvr::test::InstallWaterVRTest();
	obvr::game::InstallNativeMenuPrototype(obse);
	obvr::game::InstallQuickKeyPages(obse);
	obvr::game::InstallConsoleLine(obse);
	obvr::game::InstallSkillMessages(obse);
	obvr::game::InstallQuietHitSound();
	OBVR_LOG("OBVR ready");
	return true;
}

}  // extern "C"

extern "C" int __stdcall DllMain(void* module, unsigned long reason, void* /*reserved*/) {
	constexpr unsigned long kProcessDetach = 0;
	constexpr unsigned long kProcessAttach = 1;

	if (reason == kProcessAttach) {
		// The only point at which OBVR is handed its own module handle.
		// Everything that locates a file next to OBVR.dll depends on it, so it
		// is stored before any of that can run.
		obvr::platform::SetPluginModule(module);
	} else if (reason == kProcessDetach) {
		// Keys and mouse buttons the hands put down stay down in Windows after
		// the game has gone: a right button (block) left held by a game that
		// quit mid-block stayed down for every later program (2026-09-27, the
		// hand-script runs). A game that ends normally lets them go here; one
		// that is killed cannot, which the test runner covers itself.
		obvr::game::ReleaseHandControls(obvr::GetConfig().handKeys);
		obvr::perf::Profiler::Instance().Shutdown();
		obvr::log::Close();
	}

	return 1;
}
