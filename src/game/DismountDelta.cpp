#include "game/DismountDelta.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/DismountDeltaLogic.h"
#include "game/GameTypes.h"
#include "game/PlayerTeleport.h"

namespace obvr::game {

namespace {

// Animation::GetDelta, thiscall(NiPoint3* delta, TESObjectREFR* ref, bool applyRot, bool zeroZ), ret 0x10; its calls
// from Actor (tes4decomp Actor.cpp 15760), HighProcess::Move (HighProcess.cpp 4826) and MiddleHighProcess
// (MiddleHighProcess.cpp 4715) - read in Oblivion.exe 1.2.0.416; the debug text's call (0x0040A3E8) is left.
constexpr UInt32 kGetDelta = 0x004723A0;
constexpr UInt32 kCalls[3] = {0x0060445A, 0x0063C872, 0x00654725};
constexpr UInt32 kAnimAccumRootOffset = 0x18;

using GetDeltaFn = bool(__fastcall*)(void* animation, void* edx, NiPoint3* delta, void* ref, UInt32 applyRot,
                                     UInt32 zeroZ);

struct DeltaState {
	DismountGuardState guard;
	UInt32 next[3] = {0, 0, 0};  // what each call held before OBVR took it
	int installed = 0;           // 1 routed, -1 refused, 0 not tried
	UInt32 lines = 24;
};

DeltaState& State() {
	static DeltaState s_state;
	return s_state;
}

bool Watched(int site, void* animation, void* edx, NiPoint3* delta, void* ref, UInt32 applyRot, UInt32 zeroZ) {
	DeltaState& s = State();
	const bool got = reinterpret_cast<GetDeltaFn>(s.next[site])(animation, edx, delta, ref, applyRot, zeroZ);
	const UInt32 who = reinterpret_cast<UInt32>(ref);
	if (who != s.guard.horse || delta == nullptr) {  // the one compare every other actor pays
		return got;
	}
	if (!DismountGuardOn(s.guard, who, (PlayerSitMountBytes() & 0xFF00u) != 0) ||
	    !DismountDeltaDropped(delta->x, delta->y, delta->z)) {
		return got;
	}
	if (s.lines > 0) {
		--s.lines;
		const NiPoint3 accum = *reinterpret_cast<const NiPoint3*>(reinterpret_cast<UInt32>(animation) +
		                                                         kAnimAccumRootOffset);
		OBVR_LOG("Horse: at the dismount the horse's animation handed out a step of %.1f %.1f %.1f units (call %08X, "
		         "its accumulated root %.1f %.1f %.1f) - dropped, the horse stays where it stands",
		         static_cast<double>(delta->x), static_cast<double>(delta->y), static_cast<double>(delta->z),
		         kCalls[site], static_cast<double>(accum.x), static_cast<double>(accum.y),
		         static_cast<double>(accum.z));
	}
	*delta = NiPoint3{0.0f, 0.0f, 0.0f};
	return got;
}

bool __fastcall OBVR_GetDelta0(void* a, void* edx, NiPoint3* d, void* r, UInt32 rot, UInt32 z) {
	return Watched(0, a, edx, d, r, rot, z);
}
bool __fastcall OBVR_GetDelta1(void* a, void* edx, NiPoint3* d, void* r, UInt32 rot, UInt32 z) {
	return Watched(1, a, edx, d, r, rot, z);
}
bool __fastcall OBVR_GetDelta2(void* a, void* edx, NiPoint3* d, void* r, UInt32 rot, UInt32 z) {
	return Watched(2, a, edx, d, r, rot, z);
}

// All three calls or none: each has to be a call, and of GetDelta itself or of another plugin's wrap of it.
void Install(DeltaState& s) {
	const UInt32 wraps[3] = {reinterpret_cast<UInt32>(&OBVR_GetDelta0), reinterpret_cast<UInt32>(&OBVR_GetDelta1),
	                         reinterpret_cast<UInt32>(&OBVR_GetDelta2)};
	for (int i = 0; i < 3; ++i) {
		const UInt8* const site = reinterpret_cast<const UInt8*>(kCalls[i]);
		if (site[0] != 0xE8) {
			s.installed = -1;
			OBVR_LOG("Horse: no call at %08X - the horse's step at the dismount is not watched", kCalls[i]);
			return;
		}
		s.next[i] = kCalls[i] + 5 + *reinterpret_cast<const UInt32*>(site + 1);
	}
	for (int i = 0; i < 3; ++i) {
		const UInt32 to = wraps[i] - (kCalls[i] + 5);
		if (!mem::SafeWrite(kCalls[i] + 1, &to, sizeof(to))) {
			for (int k = 0; k < i; ++k) {  // back as they were
				const UInt32 back = s.next[k] - (kCalls[k] + 5);
				mem::SafeWrite(kCalls[k] + 1, &back, sizeof(back));
			}
			s.installed = -1;
			OBVR_LOG("Horse: the call at %08X could not be written - the horse's step at the dismount is not watched",
			         kCalls[i]);
			return;
		}
	}
	s.installed = 1;
	OBVR_LOG("Horse: the animation's step of the horse the player rides is watched at the dismount (GetDelta's calls "
	         "%08X %08X %08X, chained to %08X %08X %08X; the game's %08X) - a step over %.0f units is dropped",
	         kCalls[0], kCalls[1], kCalls[2], s.next[0], s.next[1], s.next[2], kGetDelta,
	         static_cast<double>(kDismountDeltaMaxUnits));
}

}  // namespace

void StepDismountDelta(UInt32 mountedHorse, float dtSeconds) {
	DeltaState& s = State();
	if (mountedHorse != 0 && s.installed == 0) {
		Install(s);
	}
	StepDismountGuard(s.guard, mountedHorse, (PlayerSitMountBytes() & 0xFF00u) != 0, dtSeconds);
}

}  // namespace obvr::game
