#include "camera/hands/ViewAfterLoad.h"

#include "camera/hands/ViewBack.h"
#include "core/AddressSpace.h"
#include "core/AtomicFlag.h"
#include "core/Log.h"
#include "game/GameAddresses.h"
#include "game/MeleeHits.h"
#include "game/MenuPause.h"
#include "game/MenuType.h"
#include "game/PlayerAim.h"
#include "game/PlayerLookAt.h"
#include "game/PlayerTeleport.h"

namespace obvr::camera::hands {

namespace {

// The request of the settings' row, owned here until the first frame without
// a menu; and the notice of the last refusal, until it is taken.
AtomicFlag& ViewBackRequested() {
	static AtomicFlag requested;
	return requested;
}

const char*& ViewBackPendingNotice() {
	static const char* notice = nullptr;
	return notice;
}

ViewBackInput ReadViewBackInput(bool thirdPerson) {
	ViewBackInput in;
	in.inWorld = game::PlayerInWorld();
	in.thirdPerson = thirdPerson;
	in.dead = game::PlayerIsDead();
	in.sitMountBytes = game::PlayerSitMountBytes();
	in.sitSleepState = game::PlayerSitSleepState();
	in.knockState = game::PlayerKnockState();
	return in;
}

bool PlayerThirdPersonByte() {
	const auto* const player = *reinterpret_cast<UInt8* const*>(addr::kPlayerPointer);
	return mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(player)) &&
	       player[addr::kPlayerIsThirdPersonOffset] != 0;
}

// The request of the settings' row, run on the first frame without a menu:
// the same ToggleCamera(1) as the after-load and after-knockdown switches.
void StepFirstPersonRequest(bool menuIsUp, const ViewAfterLoadLinks& links) {
	if (menuIsUp || !ViewBackRequested().Take()) {
		return;
	}
	const ViewBackInput in = ReadViewBackInput(links.thirdPerson());
	const ViewBackVerdict verdict = DecideViewBack(in);
	if (verdict != ViewBackVerdict::Switch) {
		OBVR_LOG("Hands: Back to first person - not switched, %s (third person %d, sit/mount bytes %04X, "
		         "sit/sleep state %u, knock state %d, dead %d, in world %d; frame %u)",
		         ViewBackName(verdict), in.thirdPerson ? 1 : 0, in.sitMountBytes, in.sitSleepState, in.knockState,
		         in.dead ? 1 : 0, in.inWorld ? 1 : 0, links.frameCount);
		return;
	}
	auto* const player = *reinterpret_cast<UInt8* const*>(addr::kPlayerPointer);
	if (!mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(player))) {
		return;
	}
	using ToggleCameraFn = void(__fastcall*)(UInt8* self, void* edx, UInt8 firstPerson);
	reinterpret_cast<ToggleCameraFn>(addr::kToggleCamera)(player, nullptr, 1);
	OBVR_LOG("Hands: Back to first person - put into first person (sit/mount bytes %04X, sit/sleep state %u, "
	         "knock state %d, riding %d; the view now %s, frame %u)",
	         in.sitMountBytes, in.sitSleepState, in.knockState, game::PlayerRiding() ? 1 : 0,
	         links.thirdPerson() ? "third person" : "first person", links.frameCount);
}

// The knockdown's step, its switch and its lines, each said at its event
// (never per frame) while the budget lasts.
void StepViewAfterKnockdown(ViewAfterLoadState& state, const FirstPersonAfterKnockdownInput& knock,
                            const ViewAfterLoadLinks& links, UInt16 sitMountBytes, UInt8 sitSleepState) {
	FirstPersonAfterKnockdownState& s = state.afterKnockdown;
	const bool switchBack = StepFirstPersonAfterKnockdown(s, knock);
	if (switchBack) {
		auto* const player = *reinterpret_cast<UInt8* const*>(addr::kPlayerPointer);
		if (mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(player))) {
			using ToggleCameraFn = void(__fastcall*)(UInt8* self, void* edx, UInt8 firstPerson);
			reinterpret_cast<ToggleCameraFn>(addr::kToggleCamera)(player, nullptr, 1);
		}
	}
	if (s.event == KnockdownViewEvent::None || state.afterKnockdownLines == 0) {
		return;
	}
	--state.afterKnockdownLines;
	const char* const view = knock.thirdPerson ? "third person" : "first person";
	const char* const now = links.thirdPerson() ? "third person" : "first person";
	switch (s.event) {
		case KnockdownViewEvent::None: break;
		case KnockdownViewEvent::Down:
			OBVR_LOG("Hands: knocked down (knock state %d) - begun in %s, the view now %s (frame %u)", knock.knockState,
			         s.beganFirstPerson ? "first person" : "third person", view, links.frameCount);
			break;
		case KnockdownViewEvent::UpUnderMenu:
			OBVR_LOG("Hands: up after the knockdown into a %s, the view first person - that is the %s's own; waited "
			         "for its close (dead %d; frame %u)",
			         knock.menuIsUp ? "menu" : "conversation's approach", knock.menuIsUp ? "menu" : "conversation",
			         knock.dead ? 1 : 0, links.frameCount);
			break;
		case KnockdownViewEvent::UpLeft:
			OBVR_LOG("Hands: up after the knockdown - left as it is, the view %s (dead %d, the setting %d; frame %u)",
			         view, knock.dead ? 1 : 0, knock.enabled ? 1 : 0, links.frameCount);
			break;
		case KnockdownViewEvent::PlayerTook:
			OBVR_LOG("Hands: knockdown - the player pressed switch view, the view is theirs from here (the view %s, "
			         "knock state %d; frame %u)", view, knock.knockState, links.frameCount);
			break;
		case KnockdownViewEvent::SwitchedBack:
			OBVR_LOG("Hands: up after the knockdown and still in third person %.1f s on - put into first person "
			         "(sit/mount bytes %04X, sit/sleep state %u; the view now %s, frame %u)",
			         static_cast<double>(kFirstPersonAfterKnockdownSeconds), sitMountBytes, sitSleepState, now,
			         links.frameCount);
			break;
		case KnockdownViewEvent::SwitchedAfterMenu:
			OBVR_LOG("Hands: up after the knockdown, the menu closed and gave back third person - put into first "
			         "person on that frame (sit/mount bytes %04X, sit/sleep state %u, knock state %d; the view now %s, "
			         "frame %u)",
			         sitMountBytes, sitSleepState, knock.knockState, now, links.frameCount);
			break;
		case KnockdownViewEvent::TakenBack:
			OBVR_LOG("Hands: after the knockdown's switch back the view went to third person again within %.1f s - "
			         "not by the player, no menu, nothing of the engine's (sit/mount bytes %04X, sit/sleep state %u, "
			         "knock state %d): something holds it on purpose, not fought; Back to first person is the "
			         "player's (frame %u)",
			         static_cast<double>(kFirstPersonAfterKnockdownSeconds), sitMountBytes, sitSleepState,
			         knock.knockState, links.frameCount);
			break;
	}
}

}  // namespace

bool RequestFirstPersonView() {
	const ViewBackInput in = ReadViewBackInput(PlayerThirdPersonByte());
	const ViewBackVerdict verdict = DecideViewBack(in);
	OBVR_LOG("Native settings: Back to first person pressed - %s (third person %d, sit/mount bytes %04X, "
	         "sit/sleep state %u, knock state %d, dead %d, in world %d)",
	         verdict == ViewBackVerdict::Switch ? "queued for the first frame without a menu" : ViewBackName(verdict),
	         in.thirdPerson ? 1 : 0, in.sitMountBytes, in.sitSleepState, in.knockState, in.dead ? 1 : 0,
	         in.inWorld ? 1 : 0);
	ViewBackPendingNotice() = ViewBackNotice(verdict);
	if (verdict == ViewBackVerdict::Switch) {
		ViewBackRequested().Set(true);
	}
	return verdict == ViewBackVerdict::Switch;
}

const char* TakeViewBackNotice() {
	const char* const notice = ViewBackPendingNotice();
	ViewBackPendingNotice() = nullptr;
	return notice;
}

void StepViewAfterLoad(ViewAfterLoadState& state, const HandStep& step, const ViewAfterLoadLinks& links) {
	const Config& config = step.config;
	const float dt = step.dt;
	const bool menuIsUp = step.menuIsUp;
		const UInt16 sitMountBytes = game::PlayerSitMountBytes();
		const UInt8 sitSleepState = game::PlayerSitSleepState();
		const SInt32 knockState = game::PlayerKnockState();
		FirstPersonAfterLoadInput in;
		in.enabled = config.hands.firstPersonAfterLoad;
		in.fullVr = true;
		in.loading = game::LoadingThreadActive() || (menuIsUp && game::TopVisibleMenu() == game::kMenuIdLoading);
		in.inWorld = game::PlayerInWorld();
		in.menuIsUp = menuIsUp;
		in.thirdPerson = links.thirdPerson();
		in.engineOwned = EngineOwnsThirdPerson(sitMountBytes, sitSleepState, knockState);
		in.dead = game::PlayerIsDead();
		// Said once per load, at the frame the view is read (the first in
		// the world without a menu): every input, for the run that found
		// no switch where one was due (load-third-person.txt, 13:51).
		{
			if (in.loading) {
				state.loadSaid = false;
			} else if (state.afterLoad.pending && in.inWorld && !in.menuIsUp && !state.loadSaid &&
			           state.afterLoadLines > 0) {
				state.loadSaid = true;
				--state.afterLoadLines;
				// The chargen byte for the record only: it read 1 on the
				// harness save (13:55), a character long past the chargen.
				OBVR_LOG("Hands: after the load - the view read: third person %d, the engine's own %d (sit/mount bytes "
				         "%04X, sit/sleep state %u, knock state %d), dead %d, the setting %d, the chargen byte %d "
				         "(frame %u)",
				         in.thirdPerson ? 1 : 0, in.engineOwned ? 1 : 0, sitMountBytes, sitSleepState, knockState,
				         in.dead ? 1 : 0, in.enabled ? 1 : 0, game::PlayerInChargen() ? 1 : 0, links.frameCount);
			}
		}
		if (StepFirstPersonAfterLoad(state.afterLoad, in)) {
			auto* const player = *reinterpret_cast<UInt8* const*>(addr::kPlayerPointer);
			if (mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(player))) {
				using ToggleCameraFn = void(__fastcall*)(UInt8* self, void* edx, UInt8 firstPerson);
				reinterpret_cast<ToggleCameraFn>(addr::kToggleCamera)(player, nullptr, 1);
				if (state.afterLoadLines > 0) {
					--state.afterLoadLines;
					OBVR_LOG("Hands: the save was made in third person - put into first person once after the load "
					         "(sit/mount bytes %04X, sit/sleep state %u, knock state %d; the view now %s, frame %u)",
					         sitMountBytes, sitSleepState, knockState,
					         links.thirdPerson() ? "third person" : "first person", links.frameCount);
				}
			}
		}
		// A knockdown begun in first person ends in first person
		// (camera/ViewAfterKnockdown.h).
		FirstPersonAfterKnockdownInput knock;
		knock.enabled = config.hands.firstPersonAfterKnockdown;
		knock.fullVr = true;
		knock.knockState = knockState;
		knock.thirdPerson = in.thirdPerson;
		knock.engineOwned = EngineOwnsThirdPerson(sitMountBytes, sitSleepState, 0);
		knock.menuIsUp = menuIsUp;
		knock.approach = game::PlayerDialogApproaching();
		knock.dead = in.dead;
		knock.playerSwitch = links.playerSwitch;
		knock.dtSeconds = dt;
		StepViewAfterKnockdown(state, knock, links, sitMountBytes, sitSleepState);
		StepFirstPersonRequest(menuIsUp, links);
}

}  // namespace obvr::camera::hands
