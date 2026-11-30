#pragma once

// The weapon slot the body's frame is decided from: the side the game's own
// sheath hangs at (vr::SheathMirrorFor) and what the hips' copies show
// (game::KeptShownAt), both decided as the world's render begins
// (BeforeFirstScenePass). Pure; equipped_for_body_test.

#include "core/Types.h"
#include "vr/Holster.h"

namespace obvr::camera::hands {

// The weapon slot as one read sees it: its form and its kind. Nothing out of
// the world, with no weapon, or for a weapon type no hand holds
// (vr::KindOfWeaponType) - the hands' step's own rule (StepWeaponFrame).
struct EquippedView {
	UInt8* form = nullptr;
	vr::EquippedKind kind = vr::EquippedKind::Nothing;
};

inline EquippedView EquippedViewOf(bool inWorld, UInt8* form, SInt32 weaponType) {
	EquippedView v;
	if (!inWorld || form == nullptr) {
		return v;
	}
	v.kind = vr::KindOfWeaponType(weaponType);
	v.form = v.kind != vr::EquippedKind::Nothing ? form : nullptr;
	return v;
}

inline bool SameEquipped(const EquippedView& a, const EquippedView& b) { return a.form == b.form && a.kind == b.kind; }

// The slot the body's frame takes, from the hands' step's read at the last
// Present (`present`) and the engine's slot as the render begins (`now`):
// the engine's. A reach at a place equips that place's weapon at Present,
// after the hands' step read the slot, and the engine hangs the new model by
// the next render; decided from the read before it, that frame showed the
// game's sheath at the other hip and the hips' copies a frame behind - the
// drawn sword twice, or the one put back nowhere (Nadi's OBVR.log of
// 2026-11-29, frames 4680 and 5024; docs/flicker-inventory.md SCAN-5).
inline EquippedView EquippedForBodyFrame(const EquippedView& present, const EquippedView& now) {
	(void)present;
	return now;
}

}  // namespace obvr::camera::hands
