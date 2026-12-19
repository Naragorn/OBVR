#pragma once

#include "core/Types.h"

namespace obvr::game {

// The ridden horse's step at the dismount, dropped (riding-reins-spec.md section 9.7).
//
// Measured (the dismount trace of [Debug] HorseTurnProbe, 2026-12-07 and -09): a ridden horse's animation keeps the
// whole ride's root motion as its accumulated root translate (ActorAnimData +0x18; 3268 to 18600 units in the harness
// rides), and on the third frame of the dismount, as the dismount's idle starts, its movement delta (+0x0C) comes out
// as that whole pile once. The engine holds a person's delta to four times the frame's own way in
// Animation::GetDelta (0x004723A0, tes4decomp Animation.cpp 2462-2500) and leaves creatures out of that, so the horse
// is moved by all of it: 1585 units in horse-body-seat.txt, 2700 to 6350 in Nadi's rides, the player then put beside
// it at the dismount's end - "sicht 100 m in der luft", a fall, a load that never ended. Zeroing the accumulation
// with the engine's ZeroGlobalTransform, once or on every frame of the dismount, did not keep the delta from coming
// (2a7b7b89; its harness check only looked at horses standing against a fence).
//
// So the delta itself is dropped where the engine takes it: the calls of GetDelta go through OBVR, and for the
// player's mount, while the player dismounts and a moment after, a delta longer than kDismountDeltaMaxUnits is
// handed on as none. A standing horse's own delta is nothing; a gallop's is 6.6 units a frame at 90 Hz. What piles
// the delta up is OBNG's [Route] ActorFarWhole up to 0.1.1 (riding-reins-spec.md section 9.9; fixed there in 0.1.2):
// this stays for players with an older OBNG, it keeps the horse where it stands and does not empty the pile.
//
// Plain values; game/DismountDelta.cpp reads the game and patches the calls.

inline constexpr float kDismountDeltaMaxUnits = 30.0f;
inline constexpr float kDismountGuardAfterSeconds = 1.0f;

struct DismountGuardState {
	UInt32 horse = 0;          // the horse last ridden
	float afterSeconds = 0.0f; // what is left of the moment after the dismount
};

// Once a frame: `mountedHorse` the horse ridden now (0 off it), `dismounting` the player's dismount byte.
inline void StepDismountGuard(DismountGuardState& s, UInt32 mountedHorse, bool dismounting, float dtSeconds) {
	if (mountedHorse != 0) {
		s.horse = mountedHorse;
	}
	if (dismounting) {
		s.afterSeconds = kDismountGuardAfterSeconds;
	} else if (s.afterSeconds > 0.0f) {
		const float dt = dtSeconds > 0.0f ? dtSeconds : 0.0f;
		s.afterSeconds = s.afterSeconds > dt ? s.afterSeconds - dt : 0.0f;
	}
}

// Whether `ref`'s delta is watched right now: the horse last ridden, while the player dismounts (`dismountingNow`,
// read at the call itself - the byte comes on before the frame's step above) or in the moment after.
inline bool DismountGuardOn(const DismountGuardState& s, UInt32 ref, bool dismountingNow) {
	return ref != 0 && ref == s.horse && (dismountingNow || s.afterSeconds > 0.0f);
}

// Whether a watched delta is dropped: longer than the bound, or no number.
inline bool DismountDeltaDropped(float x, float y, float z) {
	const float lengthSquared = x * x + y * y + z * z;
	return !(lengthSquared <= kDismountDeltaMaxUnits * kDismountDeltaMaxUnits);
}

}  // namespace obvr::game
