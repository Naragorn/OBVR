#include "game/HorseAccum.h"

#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/PlayerTeleport.h"

namespace obvr::game {

namespace {

constexpr UInt32 kZeroGlobalTransform = 0x004728C0;  // Animation::ZeroGlobalTransform, thiscall(Animation*)
// mov eax, ecx; mov ecx, [eax+8]; test ecx, ecx - read in Oblivion.exe 1.2.0.416 (.text file offset 0x71CC0).
constexpr UInt8 kZeroGlobalTransformBytes[7] = {0x8B, 0xC1, 0x8B, 0x48, 0x08, 0x85, 0xC9};
constexpr UInt32 kRefProcessOffset = 0x58;           // the actor's process
constexpr UInt32 kProcessAnimDataOffset = 0x17C;     // the process's ActorAnimData (game/AttackTempo.cpp)

using ZeroFn = void(__fastcall*)(void* animation, void* edx);

struct AccumState {
	int checked = 0;          // 1 when the function reads as expected, -1 when not (said once), 0 before the first look
	bool wasDismounting = false;
};

AccumState& State() {
	static AccumState s_state;
	return s_state;
}

}  // namespace

void ClearHorseAccumulationAtDismount(UInt32 horse) {
	AccumState& st = State();
	const bool dismounting = horse != 0 && (PlayerSitMountBytes() & 0xFF00u) != 0;
	const bool begins = dismounting && !st.wasDismounting;
	st.wasDismounting = dismounting;
	if (!dismounting) {
		return;
	}
	int& checked = st.checked;
	if (checked == 0) {
		checked = std::memcmp(reinterpret_cast<const void*>(kZeroGlobalTransform), kZeroGlobalTransformBytes,
		                      sizeof(kZeroGlobalTransformBytes)) == 0
		              ? 1
		              : -1;
		OBVR_LOG("Horse: the ridden horse's animation accumulation %s (ZeroGlobalTransform at %08X)",
		         checked > 0 ? "zeroed on every frame of a dismount - no pile of the ride handed out"
		                     : "left alone - the function's bytes are not 1.2.0.416's",
		         kZeroGlobalTransform);
	}
	if (checked < 0 || !mem::LooksLikeObjectAddress(horse)) {
		return;
	}
	const UInt32 process = *reinterpret_cast<const UInt32*>(horse + kRefProcessOffset);
	if (!mem::LooksLikeObjectAddress(process)) {
		return;
	}
	const UInt32 animation = *reinterpret_cast<const UInt32*>(process + kProcessAnimDataOffset);
	if (!mem::LooksLikeObjectAddress(animation)) {
		return;
	}
	reinterpret_cast<ZeroFn>(kZeroGlobalTransform)(reinterpret_cast<void*>(animation), nullptr);
	if (begins) {
		OBVR_LOG("Horse: the dismount begins - the horse's animation accumulation zeroed on each of its frames");
	}
}

}  // namespace obvr::game
