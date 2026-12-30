#include "game/WeaponBodyRelease.h"

#include "core/AddressSpace.h"
#include "core/AroundCall.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/GrabPhysics.h"
#include "game/WeaponBodyReleaseLogic.h"

namespace obvr::game {
namespace {

constexpr UInt32 kReleaseCall = 0x005EFABF;         // in Actor::SetHavokWeapon: ecx the node, 0 pushed
constexpr UInt32 kSetCollisionObject = 0x00435CE0;  // NiAVObject::SetCollisionObject, thiscall, ret 4
constexpr UInt32 kRemoveBody = 0x008B0020;          // bhkRigidBody vtable +0x60, thiscall(this) -> bool
constexpr UInt8 kRemoveBodyBytes[] = {0x53, 0x56, 0x8B, 0xF1, 0x8B, 0x06, 0x8B, 0x50, 0x58};
constexpr UInt8 kLockBytes[] = {0x56, 0x8B, 0xF1, 0x56};
constexpr UInt32 kRemoveBodySlot = 0x60;
constexpr UInt32 kNodeCollision = 0xA8;   // NiAVObject -> its collision object
constexpr UInt32 kCollisionBody = 0x10;   // collision object -> bhkRigidBody
constexpr UInt32 kWrapperBody = 0x08;     // bhkRigidBody -> hkRigidBody
constexpr UInt32 kBodyWorld = 0x08;       // hkRigidBody -> hkWorld

UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }

// What `address` + `offset` points to, 0 when either is no object.
UInt32 Follow(UInt32 address, UInt32 offset) {
	if (!mem::LooksLikeObjectAddress(address)) {
		return 0;
	}
	const UInt32 next = Read(address + offset);
	return mem::LooksLikeObjectAddress(next) ? next : 0;
}

struct HavokLock {
	using LockFn = void(__thiscall*)(void* lock);
	HavokLock() { reinterpret_cast<LockFn>(kHavokLockEnter)(reinterpret_cast<void*>(kHavokLock)); }
	~HavokLock() { reinterpret_cast<LockFn>(kHavokLockLeave)(reinterpret_cast<void*>(kHavokLock)); }
};

WeaponBodyAtRelease ReadRelease(UInt32 node) {
	WeaponBodyAtRelease w;
	const UInt32 collision = Follow(node, kNodeCollision);
	if (collision == 0) {
		return w;
	}
	w.collisionVtable = Read(collision);
	w.body = Follow(collision, kCollisionBody);
	w.world = Follow(Follow(w.body, kWrapperBody), kBodyWorld);
	return w;
}

void TakeOut(UInt32 node) {
	HavokLock lock;
	const WeaponBodyAtRelease w = ReadRelease(node);
	if (!WeaponBodyLeavesFirst(w) || Read(Read(w.body) + kRemoveBodySlot) != kRemoveBody) {
		return;
	}
	using RemoveFn = bool(__thiscall*)(void* body);
	reinterpret_cast<RemoveFn>(kRemoveBody)(reinterpret_cast<void*>(w.body));
	static UInt32 s_lines = 40;
	if (s_lines > 0) {
		--s_lines;
		OBVR_LOG("Weapon body: let go of while in the world - taken out first, with its hinge to the hand");
	}
}

void __fastcall OnRelease(void* node, void*, void* collision) {
	if (collision == nullptr) {
		TakeOut(reinterpret_cast<UInt32>(node));
	}
	using SetFn = void(__thiscall*)(void* node, void* collision);
	reinterpret_cast<SetFn>(kSetCollisionObject)(node, collision);
}

}  // namespace

bool InstallWeaponBodyRelease() {
	const UInt32 d = mem::CallRelativeDisplacement(kReleaseCall, kSetCollisionObject);
	const UInt8 expected[5] = {0xE8, static_cast<UInt8>(d & 0xFF), static_cast<UInt8>((d >> 8) & 0xFF),
	                           static_cast<UInt8>((d >> 16) & 0xFF), static_cast<UInt8>((d >> 24) & 0xFF)};
	if (!mem::Verify(kReleaseCall, expected, sizeof(expected)) ||
	    !mem::Verify(kRemoveBody, kRemoveBodyBytes, sizeof(kRemoveBodyBytes)) ||
	    !mem::Verify(kHavokLockEnter, kLockBytes, sizeof(kLockBytes))) {
		OBVR_LOG("Weapon body: the release at %08X is not the one read - left alone", kReleaseCall);
		mem::ReportForeignCode("Weapon body", kReleaseCall);
		return false;
	}
	UInt8 patch[5];
	if (mem::BuildCallSitePatch(patch, sizeof(patch), kReleaseCall, reinterpret_cast<UInt32>(&OnRelease)) != sizeof(patch) ||
	    !mem::SafeWrite(kReleaseCall, patch, sizeof(patch))) {
		OBVR_LOG("Weapon body: could not reroute the release at %08X", kReleaseCall);
		return false;
	}
	return true;
}

}  // namespace obvr::game
