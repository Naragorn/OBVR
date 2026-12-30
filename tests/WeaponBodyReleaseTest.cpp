// The weapon body let go of by the engine (game/WeaponBodyReleaseLogic.h):
// when it has to leave the Havok world first, so nobody hangs from it.

#include <cstdio>

#include "game/WeaponBodyReleaseLogic.h"

namespace {

using namespace obvr;
using namespace obvr::game;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

WeaponBodyAtRelease At(UInt32 vtable, UInt32 body, UInt32 world) {
	WeaponBodyAtRelease w;
	w.collisionVtable = vtable;
	w.body = body;
	w.world = world;
	return w;
}

}  // namespace

int main() {
	constexpr UInt32 kBone = 0x00A9643C;  // a bone's blend collision object
	Check(WeaponBodyLeavesFirst(At(kWeaponObjectVtable, 0x1C9825B0, 0x18000000)),
	      "a weapon body counted into the world by a touch leaves it first");
	Check(!WeaponBodyLeavesFirst(At(kWeaponObjectVtable, 0x1C9825B0, 0)),
	      "one that never was in the world is the engine's alone");
	Check(!WeaponBodyLeavesFirst(At(kWeaponObjectVtable, 0, 0x18000000)), "no body: nothing to take out");
	Check(!WeaponBodyLeavesFirst(At(kBone, 0x1C9825B0, 0x18000000)), "another collision object is left alone");
	Check(!WeaponBodyLeavesFirst(WeaponBodyAtRelease{}), "a node without a collision object is left alone");
	std::printf(g_failures == 0 ? "all passed\n" : "%d failed\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
