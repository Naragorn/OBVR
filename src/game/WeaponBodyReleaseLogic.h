#pragma once

#include "core/Types.h"

namespace obvr::game {

// WeaponObject's vtable: the invisible capsule Actor::SetHavokWeapon hangs on
// the "Weapon" node, hinged to the hand (constructor 0x0053A130, destructor
// 0x00539A60).
constexpr UInt32 kWeaponObjectVtable = 0x00A565D4;

// What the node holds when the engine takes its collision object off.
struct WeaponBodyAtRelease {
	UInt32 collisionVtable = 0;  // 0: the node has no collision object
	UInt32 body = 0;             // its bhkRigidBody, 0 for none
	UInt32 world = 0;            // the hkWorld that body is in, 0 for none
};

// Whether the body has to leave the Havok world before the engine lets go of
// it. The engine only drops its reference. In a cell with water that is not the
// last one: a body still in the world stays there, keyframed where it was, and
// its hinge holds the hand - whoever dies then hangs from it.
inline bool WeaponBodyLeavesFirst(const WeaponBodyAtRelease& w) {
	return w.collisionVtable == kWeaponObjectVtable && w.body != 0 && w.world != 0;
}

}  // namespace obvr::game
