#include "game/QuitRelease.h"

#include "core/AroundCall.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/AlchemyBenchScene.h"
#include "game/BowVisual.h"
#include "game/KeptOnBody.h"
#include "game/QuitReleaseLogic.h"
#include "game/ReinsDrawn.h"
#include "game/SpellOrb.h"

namespace obvr::game {
namespace {

namespace quit = quit_release;

// Each by its own way of taking its models off: a step that wants nothing.
void ReleaseModels() {
	StepKeptOnBody(KeptOnBody{});
	StepBowVisual(BowVisualInput{});
	StepReinsDrawn(ReinsDrawnInput{});
	DropSpellOrb();
	alchemy_scene::DropAll();
}

void __cdecl OnShutdown() {
	OBVR_LOG("Quit: the main loop has ended - OBVR's own models let go before the game takes its scene apart");
	ReleaseModels();
	using ShutdownFn = void(__cdecl*)();
	reinterpret_cast<ShutdownFn>(quit::kMovieShutdown)();
}

}  // namespace

void InstallQuitRelease() {
	static bool s_tried = false;
	if (s_tried) {
		return;
	}
	s_tried = true;
	UInt8 patch[sizeof(quit::kShutdownCallBytes)];
	if (!mem::Verify(quit::kShutdownCall, quit::kShutdownCallBytes, sizeof(quit::kShutdownCallBytes))) {
		mem::ReportForeignCode("Quit", quit::kShutdownCall);
		OBVR_LOG("Quit: the call at %08X is not the one read - left alone; the game may crash after it has closed",
		         quit::kShutdownCall);
		return;
	}
	if (mem::BuildCallSitePatch(patch, sizeof(patch), quit::kShutdownCall, reinterpret_cast<UInt32>(&OnShutdown)) !=
	        sizeof(patch) ||
	    !mem::SafeWrite(quit::kShutdownCall, patch, sizeof(patch))) {
		OBVR_LOG("Quit: could not reroute the call at %08X", quit::kShutdownCall);
	}
}

}  // namespace obvr::game
