// OBVR's own models let go when the game quits (game/QuitRelease.cpp): the call
// it goes in at is the one read, and what each holder is told there takes its
// model off - never hangs one.

#include <cstdio>

#include "core/AroundCall.h"
#include "core/BranchDecode.h"
#include "game/KeptOnBodyLogic.h"
#include "game/QuitReleaseLogic.h"
#include "game/ReinsDrawn.h"
#include "vr/ReinsDrawn.h"

namespace {

using namespace obvr;
namespace quit = obvr::game::quit_release;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

vr::ReinsDrawnAct ReinsAt(UInt32 heldRoot) {
	vr::ReinsDrawnHeld held;
	held.root = heldRoot;
	const game::ReinsDrawnInput none;
	return vr::ReinsDrawnActFor(held, none.enabled, none.riding, 0);
}

}  // namespace

int main() {
	mem::RelativeBranch call;
	Check(mem::DecodeRelativeBranch(quit::kShutdownCallBytes, quit::kShutdownCall, call) && call.isCall &&
	          call.target == quit::kMovieShutdown,
	      "the bytes read are the call of the movie player's shutdown, which OBVR calls on");

	constexpr UInt32 kStub = 0x10012340;
	UInt8 patch[5];
	Check(mem::BuildCallSitePatch(patch, sizeof(patch), quit::kShutdownCall, kStub) == sizeof(patch) &&
	          sizeof(patch) == sizeof(quit::kShutdownCallBytes),
	      "the patch is as long as the call it replaces");
	Check(mem::DecodeRelativeBranch(patch, quit::kShutdownCall, call) && call.isCall && call.target == kStub,
	      "the patched call goes to OBVR");

	const game::KeptOnBody none;
	for (UInt32 hip = 0; hip < game::kKeptHipCount; ++hip) {
		Check(none.form[hip] == 0, "a hip is told to keep nothing");
	}
	Check(ReinsAt(0x2A000000) == vr::ReinsDrawnAct::Drop, "reins on a horse are taken off");
	Check(ReinsAt(0) == vr::ReinsDrawnAct::Nothing, "no reins: nothing is done");

	std::printf(g_failures == 0 ? "all passed\n" : "%d failed\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
