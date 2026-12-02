#pragma once

// The weapon slot the body's frame is decided from: the side the game's own
// sheath hangs at (vr::SheathMirrorFor) and what the hips' copies show
// (game::KeptShownAt), both decided as the world's render begins
// (BeforeFirstScenePass). Pure; equipped_for_body_test.

#include "core/Types.h"
#include "game/HolsterSlotRecord.h"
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

// The place the slot's weapon (`id`, of `kind`) is given when no place keeps
// it yet - a weapon equipped from the inventory or the console: its kind's
// place on its side, or another free one (vr::PlaceForUnkept over the items
// the places keep, `keptItems(kept)` filling them - asked only then). None
// when a place keeps it, or for no weapon; `places` holds the place given.
template <typename KeptItemsFn>
vr::HolsterSlot PlaceUnkept(UInt32 id, vr::EquippedKind kind, UInt32 (&places)[vr::kHolsterSlotCount],
                            KeptItemsFn&& keptItems, const vr::HolsterSettings& holster, bool leftHanded) {
	if (id == 0 || kind == vr::EquippedKind::Nothing || game::SlotKeeping(places, id) != vr::HolsterSlot::None) {
		return vr::HolsterSlot::None;
	}
	vr::SlotItem kept[vr::kHolsterSlotCount] = {};
	keptItems(kept);
	const vr::SlotItem item = vr::SlotItemOf(kind);
	const vr::HolsterSlot home = vr::PlaceForUnkept(item, vr::DefaultSlotFor(item, holster, leftHanded), kept);
	if (home != vr::HolsterSlot::None) {
		game::KeepAtSlot(places, home, id);
	}
	return home;
}

// The body's frame as the render begins (RefreshEquippedForBody's pure
// part): the slot it takes (EquippedForBodyFrame), and the place for a weapon
// no place keeps yet given there and then (`placed`, None when none was) - not
// a frame later by the hands' step at Present. Equipped from the inventory or
// the console in the engine's update, such a weapon's model hangs by this
// render; with no place yet its sheath stood a frame at the game's own hip,
// the copy there hidden for it, then moved to its place (the harness's
// arm-flicker-equip.txt, frames 262-263; docs/flicker-inventory.md SCAN-31).
// `nowId` is now's base form id (0 for none: no place given).
template <typename KeptItemsFn>
EquippedView BodyFrameSlot(const EquippedView& present, const EquippedView& now, UInt32 nowId,
                           UInt32 (&places)[vr::kHolsterSlotCount], KeptItemsFn&& keptItems,
                           const vr::HolsterSettings& holster, bool leftHanded, vr::HolsterSlot& placed) {
	const EquippedView used = EquippedForBodyFrame(present, now);
	placed = used.form != nullptr ? PlaceUnkept(nowId, used.kind, places, keptItems, holster, leftHanded)
	                              : vr::HolsterSlot::None;
	return used;
}

}  // namespace obvr::camera::hands
