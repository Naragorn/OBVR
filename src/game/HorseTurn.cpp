#include "game/HorseTurn.h"

#include "core/Log.h"
#include "core/Memory.h"
#include "vr/Reins.h"

namespace obvr::game {
namespace {

constexpr UInt32 kTurnBy = 0x00659B90;
constexpr UInt32 kTurnCalls[2] = {0x0067247B, 0x006724FF};

// thiscall (actor, delta), `ret 4`.
using TurnByFn = void(__fastcall*)(void* actor, void* edx, float delta);

struct HorseTurnState {
	UInt32 next[2] = {0, 0};  // what each call held before OBVR took it
	float share = 1.0f;
	UInt32 turns = 0;
	float turned = 0.0f;
};

HorseTurnState& State() {
	static HorseTurnState state;
	return state;
}

void Turn(int site, void* actor, void* edx, float delta) {
	HorseTurnState& s = State();
	const float handed = vr::HorseTurnDelta(delta, s.share);
	++s.turns;
	s.turned += handed;
	reinterpret_cast<TurnByFn>(s.next[site])(actor, edx, handed);
}

void __fastcall OBVR_HorseTurnLeft(void* actor, void* edx, float delta) { Turn(0, actor, edx, delta); }
void __fastcall OBVR_HorseTurnRight(void* actor, void* edx, float delta) { Turn(1, actor, edx, delta); }

}  // namespace

void InstallHorseTurn() {
	static bool s_tried = false;
	if (s_tried) {
		return;
	}
	s_tried = true;
	const UInt32 wraps[2] = {reinterpret_cast<UInt32>(&OBVR_HorseTurnLeft),
	                         reinterpret_cast<UInt32>(&OBVR_HorseTurnRight)};
	// Both or none: a horse that turns by the reins' share to one side only would circle.
	UInt32 next[2] = {0, 0};
	for (int i = 0; i < 2; ++i) {
		const UInt8* const site = reinterpret_cast<const UInt8*>(kTurnCalls[i]);
		if (site[0] != 0xE8) {
			OBVR_LOG("Horse turn: no call at %08X - the reins steer at the game's full turn", kTurnCalls[i]);
			return;
		}
		next[i] = kTurnCalls[i] + 5 + *reinterpret_cast<const UInt32*>(site + 1);
	}
	for (int i = 0; i < 2; ++i) {
		const UInt32 to = wraps[i] - (kTurnCalls[i] + 5);
		State().next[i] = next[i];
		if (!mem::SafeWrite(kTurnCalls[i] + 1, &to, sizeof(to))) {
			OBVR_LOG("Horse turn: the call at %08X could not be written", kTurnCalls[i]);
			if (i == 1) {
				const UInt32 back = next[0] - (kTurnCalls[0] + 5);
				mem::SafeWrite(kTurnCalls[0] + 1, &back, sizeof(back));
			}
			return;
		}
	}
	OBVR_LOG("Horse turn: the rider's two turns of the horse (%08X, %08X; chained to %08X, %08X; the game's %08X) go "
	         "through OBVR - the reins turn it by their share",
	         kTurnCalls[0], kTurnCalls[1], next[0], next[1], kTurnBy);
}

void SetHorseTurnShare(float share) { State().share = share; }

UInt32 TakeHorseTurns(float& radians) {
	HorseTurnState& s = State();
	const UInt32 turns = s.turns;
	radians = s.turned;
	s.turns = 0;
	s.turned = 0.0f;
	return turns;
}

}  // namespace obvr::game
