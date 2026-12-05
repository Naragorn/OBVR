// Every flow of the spell orb's guard against the engine's interpolator strip (game/SpellOrbRevertLogic.h):
// whether the orb lies under the node the engine strips, what the hook does about it, whether the
// detour is made, and the log's budget. The crash it is for: 2026-12-03 and harness 2026-12-04, an
// access violation at 0x006C6E0E in the first frames after a load, the orb's "SpecialIdle_Projectile"
// writing through blend interpolators Animation::Revert had let go.

#include <cstdio>
#include <map>

#include "game/SpellOrbRevertLogic.h"

using namespace obvr::game::orb_revert;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// A first-person skeleton as parents: the orb on the left hand, the hand up to the root.
struct Tree {
	std::map<UInt32, UInt32> parent;
	UInt32 operator()(UInt32 node) const {
		auto it = parent.find(node);
		return it != parent.end() ? it->second : 0;
	}
};

constexpr UInt32 kRoot = 0x8AB6FC04;     // "Player1stPerson"
constexpr UInt32 kBip01 = 0x8A9DB440;    // "Bip01"
constexpr UInt32 kForearm = 0x8A9DC000;  // "Bip01 L Forearm"
constexpr UInt32 kHand = 0x8A9DC100;     // "Bip01 L Hand"
constexpr UInt32 kOrb = 0x8A921600;      // OBVR's copy of Fireball.NIF
constexpr UInt32 kOther = 0x8C000000;    // a node of another skeleton

Tree Skeleton() {
	Tree t;
	t.parent[kOrb] = kHand;
	t.parent[kHand] = kForearm;
	t.parent[kForearm] = kBip01;
	t.parent[kBip01] = kRoot;
	return t;
}

void TestUnder() {
	std::printf("Whether the orb lies under the stripped node\n");
	const Tree t = Skeleton();
	Check(LiesUnder(kOrb, kRoot, t), "the first-person root: the orb is under it");
	Check(LiesUnder(kOrb, kHand, t), "the hand it hangs on");
	Check(LiesUnder(kOrb, kOrb, t), "the orb itself");
	Check(!LiesUnder(kOrb, kOther, t), "another skeleton: not under it");
	Check(!LiesUnder(kHand, kOrb, t), "the hand is not under the orb");
	Check(!LiesUnder(0, kRoot, t), "no orb: nothing under anything");
	Check(!LiesUnder(kOrb, 0, t), "no node stripped: nothing");
	Tree detached = Skeleton();
	detached.parent.erase(kOrb);  // a copy no longer hung anywhere
	Check(!LiesUnder(kOrb, kRoot, detached), "an orb hung nowhere: not under the root");
	Tree loop;
	loop.parent[0x10] = 0x20;
	loop.parent[0x20] = 0x10;
	Check(!LiesUnder(0x10, kRoot, loop), "a parent loop: given up at the depth cap, not under");
}

void TestAct() {
	std::printf("What the hook does\n");
	Check(ActFor(true, true) == Act::DropOrb, "an orb under the stripped node: let go before the strip");
	Check(ActFor(true, false) == Act::Leave, "an orb elsewhere (another actor's strip, another subtree): left");
	Check(ActFor(false, false) == Act::Leave, "no orb: nothing to do");
	Check(ActFor(false, true) == Act::Leave, "no orb, whatever the walk said: nothing to do");
}

void TestPatch() {
	std::printf("The detour\n");
	Check(PatchFor(true, false) == Patch::Install, "the entry as read: made");
	Check(PatchFor(false, true) == Patch::Foreign, "another plugin's jump at the entry: left alone, said");
	Check(PatchFor(false, false) == Patch::Unknown, "other bytes: left alone, said");
	Check(PatchFor(true, true) == Patch::Install, "as read wins over a jump (as read has no jump)");
	Check(kEntryLength == 5 && kEntryBytes[0] == 0x57 && kEntryBytes[1] == 0x8B,
	      "five displaced bytes: push edi; mov edi,[esp+8] - whole, nothing relative");
}

void TestLines() {
	std::printf("The log's budget\n");
	Lines lines;
	unsigned said = 0;
	for (unsigned i = 0; i < kLinesAtMost + 5; ++i) {
		said += lines.Take() ? 1u : 0u;
	}
	Check(said == kLinesAtMost, "at most the budget's lines a session");
	Check(lines.Left() == 0, "none left after");
}

}  // namespace

int main() {
	TestUnder();
	TestAct();
	TestPatch();
	TestLines();
	std::printf(g_failures == 0 ? "SpellOrbRevertTest: all passed\n" : "SpellOrbRevertTest: %d failed\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
