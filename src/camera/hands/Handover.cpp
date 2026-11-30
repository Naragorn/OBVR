#include "camera/hands/Handover.h"

#include "camera/hands/Swim.h"
#include "core/Log.h"
#include "core/MathFns.h"
#include "game/InventoryGrab.h"
#include "game/FirstPersonHide.h"
#include "game/HandBones.h"
#include "game/HeldObject.h"
#include "game/MeleeHits.h"
#include "game/NearbyItems.h"
#include "game/TakeItem.h"
#include "test/HandScriptRuntime.h"
#include "vr/GripClaim.h"
#include "vr/HandSides.h"
#include "vr/TabletScroll.h"

namespace obvr::camera::hands {

namespace {

// At a hand script's mark, a thing held as an object: where it hangs against
// each hand - from its bound's surface to each controller's tracked origin
// (what the handover's reach measures from), the weapon hand's Weapon node
// (where that hand holds it) and each palm (where the other hand holds it,
// game::PalmPoint). The pass back to the weapon hand closed at 8.1 units of
// the reach's 8.4 (handover-item, 2026-11-22) with the controllers 2 cm apart.
void LogHeldThingAtMark(const HandShared& shared, const vr::HandModeResult& hand, const InventoryHold& held,
                        float upm, float heldObjectMetres) {
	const UInt32 ref = held.ref;
	NiPoint3 centre{};
	float radius = 0.0f;
	if (!test::HandScriptMarkedThisFrame() || ref == 0 || !shared.cyclopeanCameraValid ||
	    !game::RefWorldBound(ref, centre, radius)) {
		return;
	}
	const auto gap = [&](const NiPoint3& p) { return math::Sqrt((centre - p).LengthSquared()) - radius; };
	const NiPoint3 rightOrigin = shared.cyclopeanCamera.pos + shared.cyclopeanCamera.rot * hand.rightHandOffsetUnits;
	const NiPoint3 leftOrigin = shared.cyclopeanCamera.pos + shared.cyclopeanCamera.rot * hand.leftHandOffsetUnits;
	float palm[2] = {-1.0f, -1.0f};
	for (int i = 0; i < 2; ++i) {
		NiMatrix33 rot;
		NiPoint3 pos;
		if (game::ReadHandBoneWorld(i == 0, rot, pos)) {
			palm[i] = gap(game::PalmPoint(rot, pos, (game::kPalmAlongMetres + heldObjectMetres) * upm));
		}
	}
	const NiAVObject* const weaponNode = game::FindFirstPersonNode("Weapon");
	OBVR_LOG("Handover: at the mark - %08X held by the %s hand, its bound at %.1f %.1f %.1f, %.1f round; from its "
	         "surface: the weapon hand's controller %.1f units, its Weapon node %.1f, its palm %.1f; the other "
	         "hand's controller %.1f, its palm %.1f; the controllers %.1f apart",
	         ref, held.left ? "other" : "weapon", static_cast<double>(centre.x),
	         static_cast<double>(centre.y), static_cast<double>(centre.z), static_cast<double>(radius),
	         static_cast<double>(gap(rightOrigin)),
	         static_cast<double>(weaponNode != nullptr ? gap(weaponNode->worldTransform.pos) : -1.0f),
	         static_cast<double>(palm[0]), static_cast<double>(gap(leftOrigin)), static_cast<double>(palm[1]),
	         static_cast<double>(math::Sqrt((rightOrigin - leftOrigin).LengthSquared())));
}

// What a hand-back's verdict does this frame: the other hand's hold let go,
// the thing taken and equipped (moved out of StepHandover, 2026-11-20).
void ActOnHandBack(HandoverState& state, const game::HandBackVerdict& hv, const game::HandBackInput& hb,
                   vr::HandModeResult& handResult, HandoverLinks& links, const Config& config) {
	// The taking hand's own grab kept off it too, till it is taken: a
	// grab started on it makes the activation refuse it (the shield,
	// handover-shield.txt 2026-10-28 12:01: "refused by the game").
	if (hv.releaseHold || hv.takeRef != 0) {
		handResult.grabWanted = false;
		handResult.controls.grab = false;
	}
	if (hv.releaseHold) {
		if (links.inventoryHold.ref != 0) {
			OBVR_LOG("Handover: the %s hand closed %.1f units from %08X - the other hand lets go of it, the %s "
			         "hand takes it",
			         state.handBackLeft ? "other" : "weapon", static_cast<double>(hb.wearHandToThingUnits),
			         links.inventoryHold.ref, state.handBackLeft ? "other" : "weapon");
		}
		links.inventoryHold = InventoryHold{};
		handResult.grabWanted = false;
		handResult.controls.grab = false;
	}
	if (hv.takeRef != 0) {
		const UInt32 base = game::RefBaseForm(hv.takeRef);
		const SInt32 type = game::RefWeaponType(hv.takeRef);
		UInt32 owner = 0;
		links.forgetTaken(hv.takeRef);
		const game::TakeResult taken = game::TakeIntoInventoryQuietly(hv.takeRef, &owner);
		bool equip = false;
		if (taken == game::TakeResult::Taken && base != 0) {
			if (state.handBackKind == game::InventoryItemKind::Weapon || state.handBackKind == game::InventoryItemKind::Bow) {
				if (type >= 0 && links.weaponTake.phase == game::WeaponTakePhase::Idle) {
					const game::WeaponGrabSettings& wg = config.hands.weaponGrab;
					game::BeginWeaponTake(links.weaponTake, base, vr::KindOfWeaponType(type), wg.waitSeconds,
					                      wg.drawAtOnce);
					game::LatchWeaponHold(links.weaponHoldLatch);
					equip = true;
				}
			} else {
				equip = game::EquipItemForm(reinterpret_cast<UInt8*>(base), false);
			}
		}
		OBVR_LOG("Handover: %08X %s by the %s hand (%s; the engine's grab on %08X)%s", hv.takeRef,
		         taken == game::TakeResult::Taken ? "taken back" : "NOT taken back",
		         state.handBackLeft ? "other" : "weapon", game::TakeResultName(taken), game::GrabbedRef(),
		         equip ? " - equipping" : " - not equipped");
	}
	if (hv.gaveUp) {
		OBVR_LOG("Handover: the engine's grab kept it a second - not taken back");
	}
}

// A hand closing on what the other hand holds, beyond the reach or where the
// thing is not known: said, a few times - a pass that does not come was
// silent (handover-item.txt 2026-10-30: "passed to the weapon hand" never
// came, nothing said why).
void SayClosingMissed(bool left, UInt32 ref, float toThing, float reach) {
	static UInt32 s_lines = 8;
	if (s_lines == 0) {
		return;
	}
	--s_lines;
	OBVR_LOG("Handover: the %s hand closed %s from %08X - beyond the reach of %.1f, nothing passed", left ? "other" : "weapon",
	         toThing < 0.0f ? "with the thing's place unread" : "farther", ref, static_cast<double>(reach));
	if (toThing >= 0.0f) {
		OBVR_LOG("Handover: (the hand %.1f units from the thing's bound)", static_cast<double>(toThing));
	}
}

// The shield worn on the other hand, the weapon hand closing on it (a ball of
// HandoverThingMetres round that hand), not at a holster place: the shield to
// that hand. The shield has no let go of its own - the arm wears it - so the
// closing is the hand-over. Where the tablet's gesture can begin it waits for
// the gesture's second grip first (vr/GripClaim.h; 2026-11-28: the gesture's
// own closing switched the sides). Not while the player swims with the arms
// (vr/SwimQuiet.h): a breaststroke closes the weapon hand by the shield arm -
// Nadi's swim of 2026-11-27 23:34 switched the sides five times so.
void StepShieldHandover(HandoverState& state, const HandShared& shared, const HandoverLinks& links, const Config& config,
                        bool usable, float dt) {
	const vr::HandModeResult& hand = shared.hand;
	const float upm = config.tracker.unitsPerMetre;
	const float reach = config.hands.handoverReachMetres * upm;
	bool wanted = false;
	if (usable && links.inventoryHold.ref == 0 && state.handBack.ref == 0 && hand.rightHoldClosed && game::GrabbedRef() == 0 &&
	    !PlayerSwimsWithArms(config, true) &&
	    hand.holster.rightSlot == vr::HolsterSlot::None && hand.rightHandValid && hand.leftHandValid &&
	    shared.cyclopeanCameraValid && reach > 0.0f && game::WornShieldForm() != nullptr) {
		const NiPoint3 leftWorld = shared.cyclopeanCamera.pos + shared.cyclopeanCamera.rot * hand.leftHandOffsetUnits;
		const NiPoint3 rightWorld = shared.cyclopeanCamera.pos + shared.cyclopeanCamera.rot * hand.rightHandOffsetUnits;
		const float toThing = game::NearHeldInHandUnits(math::Sqrt((rightWorld - leftWorld).LengthSquared()),
		                                                config.hands.handoverThingMetres * upm);
		wanted = game::HandOverAtLetGo(true, true, toThing, reach);
		if (wanted) {
			state.shieldToThing = toThing;
		}
	}
	vr::GripClaimFrame claim;
	claim.usable = usable;
	claim.zone = hand.tabletZone;
	claim.gestureBegan = hand.tabletBegan;
	claim.gripsOpen = hand.tabletGripsOpen;
	claim.handoverWanted = wanted;
	claim.dt = dt;
	const bool waiting = state.gripClaim.waited >= 0.0f;
	const vr::GripClaimer who = vr::StepGripClaim(state.gripClaim, claim, vr::TabletScrollLimits{}.pairSeconds);
	if (who == vr::GripClaimer::Gesture && (waiting || wanted)) {
		OBVR_LOG("Handover: the weapon hand closed %.1f units from the worn shield - the tablet's gesture took the grips, "
		         "no handover", static_cast<double>(state.shieldToThing));
	} else if (who == vr::GripClaimer::Nobody && wanted && state.gripClaim.waited == 0.0f) {
		OBVR_LOG("Handover: the weapon hand closed %.1f units from the worn shield at the inventory ring - waiting for "
		         "the tablet's other grip", static_cast<double>(state.shieldToThing));
	}
	const bool late = who == vr::GripClaimer::HandoverAfterWait;
	if (who != vr::GripClaimer::HandoverNow && !(late && game::WornShieldForm() != nullptr)) {
		return;
	}
	// free-weapons-spec 5.16 step 4: the shield to that hand - the sides switch.
	const bool switches = game::HandOverSwitchesSides(game::HandoverThing::Shield, links.weaponDrawn);
	vr::WeaponSideNow().flip = vr::WeaponSideNow().flip || switches;
	OBVR_LOG("Handover: the weapon hand closed %.1f units from the worn shield - %s%s", static_cast<double>(state.shieldToThing),
	         switches ? "the sides switch, the shield to that hand" : "it holds its weapon, nothing",
	         late ? " (after the tablet's wait, no other grip)" : "");
}

}  // namespace

void StepHandover(HandoverState& state, const HandStep& step, const HandShared& shared, HandoverLinks& links) {
	const Config& config = step.config;
	const bool active = step.active;
	const bool menuIsUp = step.menuIsUp;
	const float dt = step.dt;
	vr::HandModeResult& handResult = shared.hand;
	const bool rightClosedNow = handResult.rightHoldClosed;
	const bool leftClosedNow = handResult.leftHoldClosed;
	const bool usable = active && !menuIsUp;
	// The ordinary grab's thing, the other hand closing: ours from here.
	if (usable && links.inventoryHold.ref == 0 && state.handBack.ref == 0 && !links.weaponPullGrab && !links.weaponPullTaking) {
		const UInt32 grabbed = game::GrabbedRef();
		const bool grabLeft = handResult.grabWithLeftHand;
		if (grabbed != 0 && (grabLeft ? rightClosedNow : leftClosedNow)) {
			links.inventoryHold = InventoryHold{};
			links.inventoryHold.ref = grabbed;
			links.inventoryHold.left = grabLeft;
			links.inventoryHold.grabbedSaid = true;
		}
	}
	const float upm = config.tracker.unitsPerMetre;
	const float reach = config.hands.handoverReachMetres * upm;
	LogHeldThingAtMark(shared, handResult, links.inventoryHold, upm, config.hands.heldObjectMetres);
	StepShieldHandover(state, shared, links, config, usable, dt);
	const auto handToRef = [&](UInt32 ref, bool left) {
		NiPoint3 centre{};
		float radius = 0.0f;
		const bool valid = left ? handResult.leftHandValid : handResult.rightHandValid;
		if (ref == 0 || !valid || !shared.cyclopeanCameraValid || !game::RefWorldBound(ref, centre, radius)) {
			return -1.0f;
		}
		const NiPoint3 hand = shared.cyclopeanCamera.pos +
		                      shared.cyclopeanCamera.rot *
		                          (left ? handResult.leftHandOffsetUnits : handResult.rightHandOffsetUnits);
		const float gap = math::Sqrt((centre - hand).LengthSquared()) - radius;
		return gap > 0.0f ? gap : 0.0f;
	};
	game::HandBackInput hb;
	hb.reachUnits = reach;
	hb.grabbedRef = game::GrabbedRef();
	hb.dt = dt;
	if (state.handBack.ref == 0 && usable && links.inventoryHold.ref != 0) {
		const bool closingLeft = !links.inventoryHold.left;
		const bool closedNow = closingLeft ? leftClosedNow : rightClosedNow;
		const float toThing = closedNow ? handToRef(links.inventoryHold.ref, closingLeft) : -1.0f;
		// reach 0: the handover off, here too (a hand exactly on the
		// thing's line measures 0).
		if (closedNow && reach > 0.0f && !(toThing >= 0.0f && toThing <= reach)) {
			SayClosingMissed(closingLeft, links.inventoryHold.ref, toThing, reach);
		} else if (closedNow && reach > 0.0f) {
			SInt32 weaponType = -1;
			const UInt32 base = game::RefBaseForm(links.inventoryHold.ref);
			const game::InventoryItemKind kind = game::InventoryItemKindOfForm(base, weaponType);
			const game::HandoverAct act = game::ActOnClosing(game::ChooseInventoryTake(
				kind, closingLeft ? game::InventoryHand::Left : game::InventoryHand::Right));
			if (act == game::HandoverAct::Pass) {
				links.inventoryHold.left = closingLeft;
				links.inventoryHold.seconds = 0.0f;
				OBVR_LOG("Handover: %08X passed to the %s hand (it closed %.1f units from it) - held there", links.inventoryHold.ref,
				         closingLeft ? "other" : "weapon", static_cast<double>(toThing));
			} else if (act == game::HandoverAct::EquipBack) {
				hb.heldRef = links.inventoryHold.ref;
				hb.wearHandClosedNow = true;
				hb.wearHandToThingUnits = toThing;
				state.handBackLeft = closingLeft;
				state.handBackKind = kind;
			}
		}
	}
	game::HandBackVerdict hv{};
	if (hb.heldRef != 0 || state.handBack.ref != 0) {
		hv = game::StepHandBack(state.handBack, hb);
		ActOnHandBack(state, hv, hb, handResult, links, config);
	}
	// Every frame: the ordinary take keeps off while it is under way, and it
	// ends with the take (game::HandBackUnderWay).
	links.handBackTaking = game::HandBackUnderWay(state.handBack, hv);
}

}  // namespace obvr::camera::hands
