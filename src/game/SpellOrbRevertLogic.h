#pragma once

// The spell orb (game/SpellOrb.h) let go before the engine strips the interpolators of the skeleton
// it hangs in - the decisions over plain values; game/SpellOrbRevert.cpp makes the detour and
// SpellOrbRevertTest covers every flow.
//
// The crash (Windows 2026-12-03 22:28, Nadi's session; reproduced by the harness 2026-12-04 09:52,
// tools/hand-scripts/crash-fire-load.txt, the first load after a charged Flare): an access violation
// at 0x006C6E0E in NiControllerSequence::SetInterpsWeightAndTime 0x006C6DC0, in the first frames
// after the load, the first-person skeleton's update. EngineCrashFixes' probe StaleBlendInterpolator
// named the sequence: the orb's "SpecialIdle_Projectile" on "BASE MagicEffects\Fireball.NIF", every
// stale item's controller (NiVisController, NiPSysEmitterCtlr, NiPSysModifierActiveCtlr,
// NiPSysGravityStrengthCtlr) in the orb's own model and holding no interpolator at all.
//
// Read in Oblivion.exe 1.2.0.416 (2026-12-04; tes4decomp-public names):
// - Animation::ClearControllersInterpolators 0x00473120 (cdecl, one node, ret): for every controller
//   of the node that is an NiSingleInterpController it calls SetInterpolator(0, 0) (vtable +0x84,
//   NiSingleInterpController::SetInterpolator 0x006CE210 releases the old one), an
//   NiMultiTargetTransformController it clears (0x006CFF00); then the same for each child, through
//   its own entry (the call at 0x004731D8).
// - Its callers walk a whole animation root: Animation::Revert 0x00473AA0 (from PlayerCharacter::
//   Revert 0x0066CF80 with flag 0x2000000 on the first-person animation data +0x5CC - a save's
//   load - and from MiddleHighProcess::Revert 0x00651880), TESObjectREFR::ClearInterpolators
//   0x004DC550 (from Actor::Update 0x00603CA0 and HighProcess::FinishDying 0x0063CFB0 at a death),
//   PlayerCharacter::CloneInventory3D 0x00668D00 (the inventory's copy).
// - The orb is a clone with a controller manager of its own (OwnedNode.h LoadModelCopy), its
//   "SpecialIdle_Projectile" active (PlayNodeSequence). The sequence's items keep raw pointers to the
//   blend interpolators its controllers hold (NiControllerSequence InterpArrayItem::m_pkBlendInterp,
//   no reference). The strip lets them go - the blend float/bool interpolators are freed, their pool
//   blocks handed out again (the crash's held a KF file name) - while the sequence stays active, and
//   the orb's manager updates it with the first-person skeleton: 0x006C6E0E writes into freed memory.
//   The engine only ever strips roots whose models it rebinds itself (Revert's ReloadTargets); OBVR's
//   orb is the one model with its own active sequences under the first-person root.
//
// The fix: a detour at 0x00473120's entry. When the orb lies under the node about to be stripped, the
// orb is let go first (taken off its bone, OBVR's reference given back - SpellOrb's Drop): nothing of
// it is left for the strip, and the next charge makes a new copy with its own interpolators. The
// recursion through the entry meets the orb only at the call whose node holds it; once it is gone
// every later call leaves at the first check.

#include "core/Types.h"

namespace obvr::game::orb_revert {

constexpr UInt32 kClearControllersInterpolators = 0x00473120;
// push edi; mov edi,[esp+8]; test edi,edi; je ... - the first five bytes whole, nothing relative.
constexpr UInt8 kEntryBytes[] = {0x57, 0x8B, 0x7C, 0x24, 0x08, 0x85, 0xFF, 0x0F, 0x84, 0xC2};
constexpr UInt32 kEntryLength = 5;

// How far up the orb's parents are followed looking for the stripped node (a first-person hand bone
// lies some 8 to 12 levels under the root).
constexpr UInt32 kParentDepth = 64;
constexpr unsigned kLinesAtMost = 8;

// Whether `node` is `root` or lies under it; `parentOf(handle)` gives a node's parent (0 for none).
template <class ParentOf>
bool LiesUnder(UInt32 node, UInt32 root, const ParentOf& parentOf) {
	if (node == 0 || root == 0) {
		return false;
	}
	for (UInt32 depth = 0; depth < kParentDepth && node != 0; ++depth) {
		if (node == root) {
			return true;
		}
		node = parentOf(node);
	}
	return false;
}

enum class Act { Leave, DropOrb };

inline Act ActFor(bool orbHeld, bool orbUnderStripped) {
	return orbHeld && orbUnderStripped ? Act::DropOrb : Act::Leave;
}

enum class Patch { Install, Foreign, Unknown };

// The entry as read: the detour is made. Another plugin's jump there, or other bytes: left alone (the
// orb then stays exposed to the strip, and the log says so).
inline Patch PatchFor(bool entryAsRead, bool foreignJump) {
	if (entryAsRead) {
		return Patch::Install;
	}
	return foreignJump ? Patch::Foreign : Patch::Unknown;
}

// The lines a session may write about letting the orb go.
class Lines {
public:
	bool Take() {
		if (left_ == 0) {
			return false;
		}
		--left_;
		return true;
	}
	unsigned Left() const { return left_; }

private:
	unsigned left_ = kLinesAtMost;
};

}  // namespace obvr::game::orb_revert
