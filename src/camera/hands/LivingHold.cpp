#include "camera/hands/LivingHold.h"

#include "core/Log.h"
#include "core/MathFns.h"
#include "game/BladeBodies.h"
#include "game/BodyShapes.h"
#include "game/GameAddresses.h"
#include "game/GameTypes.h"
#include "game/HoldClaims.h"
#include "game/Lead.h"
#include "game/LivingBodies.h"
#include "game/PlayerTeleport.h"
#include "game/Shove.h"
#include "vr/TwoHandLogic.h"

namespace obvr::camera::hands {
namespace {

struct Held {
	game::LimbHoldState state;
	const NiAVObject* root = nullptr;
	game::RagdollPart body;  // the part's body pulled after the hand
	game::RagdollDrive drive;
	float pull = 0.0f;       // the hand's pull (GrapplePullBudget)
	float sincePulse = 0.0f;
	float sinceSaid = 0.0f;
	float drained = 0.0f;
	UInt32 refused = 0;
};

struct Memory {
	Held held;
	UInt32 lines = 60;
};

Memory& Mem() {
	static Memory s_memory;
	return s_memory;
}

UInt32 RefId(UInt32 actor) { return *reinterpret_cast<const UInt32*>(actor + addr::kFormIdOffset); }

// The skeleton's root of `actor`, as the walk of the living has it.
const NiAVObject* RootOf(UInt32 actor, const NiPoint3& near) {
	game::LivingRef living[16];
	const UInt32 people = game::LivingNear(near, 150.0f, living, 16);
	for (UInt32 i = 0; i < people; ++i) {
		if (living[i].actor == actor) {
			return living[i].root;
		}
	}
	return nullptr;
}

// The body pulled after the hand: an arm's or a leg's nearest, the chest's
// for the torso, the head and the neck (RagdollHold's bones of the part).
bool BodyFor(UInt32 actor, game::BodyPart part, const NiPoint3& hand, game::RagdollPart& out) {
	const char* why = "";
	const game::BodyPart pulled =
		part == game::BodyPart::Head || part == game::BodyPart::Neck ? game::BodyPart::Torso : part;
	return game::FindRagdollPart(actor, pulled, hand, out, &why);
}

void ClearGrapple(game::GrappleState& g) {
	g = game::GrappleState{};
	g.gripWas = true;
	g.closedFor = game::kGrappleTakeGraceSeconds + 1.0f;  // the next hold wants the grip closed anew
}

// A grip closing at someone standing: taken here, or left to the old hold.
bool Take(const LivingHoldLinks& l) {
	static game::BladeBodies s_bodies;
	game::CollectBladeBodies(l.hand, 60.0f, s_bodies);
	game::GrappleTake take = game::GrappleTakeAt(s_bodies, l.hand, game::kGrappleReachUnits);
	if (!take.found) {
		return false;
	}
	void* const a = reinterpret_cast<void*>(take.actor);
	const bool standing = game::ActorKnockState(a) == 0;
	const bool fights = standing && game::ActorInCombat(a);
	if (!game::LimbHoldTakes(true, standing, fights, !l.handFree, take.gap, game::kGrappleReachUnits, take.part)) {
		return false;
	}
	const NiAVObject* const root = RootOf(take.actor, l.hand);
	// The torso reaches up to the neck: a grip by its bone is on the throat.
	const NiAVObject* const neck =
		root != nullptr ? game::ActorBoneNode(take.actor, reinterpret_cast<UInt32>(root), game::kBoneNeck) : nullptr;
	const float fromNeck = neck != nullptr ? math::Sqrt((l.hand - neck->worldTransform.pos).LengthSquared()) : -1.0f;
	if (take.part == game::BodyPart::Torso && neck != nullptr && game::OnTheThroat(l.hand, neck->worldTransform.pos)) {
		take.part = game::BodyPart::Neck;
	}
	game::RagdollPart body;
	NiPoint3 centre{0.0f, 0.0f, 0.0f};
	UInt32 type = 0;
	if (root == nullptr || !BodyFor(take.actor, take.part, l.hand, body) || !game::ReadRagdollPart(body, centre, type) ||
	    !game::SoftenLivingBones(take.actor, root, game::HoldGainsFor(take.part, game::BladeSkeletonBones()), true)) {
		return false;
	}
	Mem().held = Held{};
	Mem().held.root = root;
	Mem().held.body = body;
	game::StartLimbHold(Mem().held.state, take.actor, take.part, fights, l.hand, centre);
	float mass = 0.0f;
	float gravity = 0.0f;
	game::ReadRagdollMass(body, &mass, &gravity);
	Mem().held.pull = game::GrapplePullBudget(static_cast<float>(game::PlayerStrength()), l.weight, gravity);
	l.grapple = game::GrappleState{};
	l.grapple.actor = take.actor;
	l.grapple.part = take.part;
	l.grapple.hold = game::GrappleHold::Limb;
	l.grapple.gripWas = true;
	game::ClaimHold(game::HoldOwner::Grab, take.actor, fights && game::GrappleStopsBlows(take.part));
	if (l.fatigue > 0.0f && l.fatigue < 1000.0f) {
		game::SpendPlayerFatigue(l.fatigue, vr::FatigueCostKind::Grab);
	}
	l.pulse(l.offHandDevice, 0.06f, 120.0f, 1.0f);
	if (Mem().lines > 0) {
		--Mem().lines;
		OBVR_LOG("Living hold: the off hand takes %08X by the %s (%.1f units off it, %s) - the limb Havok's, the rest "
		         "animated; the %s body pulled with a budget of %.0f; the hand %.1f units from the neck's bone",
		         RefId(take.actor), game::BodyPartName(take.part), static_cast<double>(take.gap),
		         fights ? "fighting" : "not fighting", game::BladeBoneName(body.bone), static_cast<double>(Mem().held.pull),
		         static_cast<double>(fromNeck));
	}
	return true;
}

// Down they go: the engine's knockdown with no push from the hand, the hold
// handed to the ragdoll hold by the body under the hand.
void KnockIntoRagdoll(const LivingHoldLinks& l, game::LimbHoldEnd end, UInt32 actor, game::BodyPart part) {
	void* const a = reinterpret_cast<void*>(actor);
	const bool alreadyDown = end == game::LimbHoldEnd::ChokedOut;
	// Choked out: taken a whole fatigue below nothing, so they stay out a
	// while (their own regain had them up 0.3 s after the game's collapse,
	// living-hold-choke.txt 2026-12-10; Chasm does the same).
	float now = 0.0f;
	float base = 0.0f;
	if (alreadyDown && game::ReadActorFatigue(actor, now, base)) {
		game::DrainActorFatigue(actor, now + base);
	}
	const bool knocked = alreadyDown || (l.ragdoll && game::KnockActorDown(a, l.hand, 0.0f));
	game::RagdollPart body;
	const char* why = "";
	const game::BodyPart taken = part == game::BodyPart::Neck ? game::BodyPart::Head : part;
	const bool found = knocked && game::FindRagdollPart(actor, taken, l.hand, body, &why);
	if (!Mem().held.state.fights && knocked) {
		game::TellAttackedByPlayer(a);
	}
	const bool begun = found && l.beginRagdoll(actor, part, body, l.hand);
	if (Mem().lines > 0) {
		--Mem().lines;
		OBVR_LOG("Living hold: %08X %s - %s", RefId(actor), game::LimbHoldEndName(end),
		         begun ? "the ragdoll hold has them" : knocked ? "down, not held" : "the knockdown refused, let go");
	}
	if (!begun) {
		game::LetLivingBodiesGo(actor);
	}
}

void End(const LivingHoldLinks& l, const game::LimbHoldVerdict& v, UInt32 actor, game::BodyPart part) {
	game::ReleaseHold(game::HoldOwner::Grab);
	ClearGrapple(l.grapple);
	if (game::LimbHoldEndKnocks(v.end) || v.end == game::LimbHoldEnd::ChokedOut) {
		KnockIntoRagdoll(l, v.end, actor, part);
	} else {
		game::LetLivingBodiesGo(actor);
		if (Mem().lines > 0) {
			--Mem().lines;
			OBVR_LOG("Living hold: %08X %s after %.1f s, the hand at %.1f m/s, %.0f fatigue taken", RefId(actor),
			         game::LimbHoldEndName(v.end), static_cast<double>(Mem().held.state.seconds),
			         static_cast<double>(v.speed), static_cast<double>(Mem().held.drained));
		}
	}
	Mem().held = Held{};
}

void Hold(const LivingHoldLinks& l) {
	game::LimbHoldInput in;
	const UInt32 actor = Mem().held.state.actor;
	void* const a = reinterpret_cast<void*>(actor);
	UInt32 type = 0;
	in.allowed = l.enabled && l.inPlace && l.handValid && l.grapple.actor == actor;
	in.grip = l.grip;
	in.hand = l.hand;
	in.handVelocity = l.handVelocity;
	in.bodyValid = game::ReadRagdollPart(Mem().held.body, in.bodyAt, type);
	in.knockState = game::ActorKnockState(a);
	in.holdSeconds = game::GrappleHoldSeconds(l.holdSeconds);
	in.dtSeconds = l.dtSeconds;
	in.playerStrength = static_cast<float>(game::PlayerStrength());
	game::ReadActorFatigue(actor, in.theirFatigue, in.theirFatigueBase);
	const game::BodyPart part = Mem().held.state.part;
	const game::LimbHoldVerdict v = game::StepLimbHold(Mem().held.state, in);
	if (v.end != game::LimbHoldEnd::None) {
		End(l, v, actor, part);
		return;
	}
	l.grapple.seconds = Mem().held.state.seconds;
	if (l.drawnHandOffset != nullptr) {
		const NiPoint3 drawn = game::DrawnHandAt(Mem().held.state, l.hand, in.bodyAt, in.bodyValid);
		*l.drawnHandOffset = vr::Transposed(l.camera.rot) * (drawn - l.camera.pos);
	}
	game::RagdollDriveReport report;
	const char* why = "";
	if (!game::DriveRagdollPart(Mem().held.body, v.driveTo, l.dtSeconds, Mem().held.pull, Mem().held.drive, report, &why)) {
		++Mem().held.refused;  // the first frame or two the body is still keyframed
	}
	NiPoint3 at{0.0f, 0.0f, 0.0f};
	if ((v.drag.x != 0.0f || v.drag.y != 0.0f) && game::ActorPosition(a, &at)) {
		game::PlaceActorAt(a, at + v.drag);
	}
	if (v.fatigueDrain > 0.0f) {
		game::DrainActorFatigue(actor, v.fatigueDrain);
		Mem().held.drained += v.fatigueDrain;
	}
	if (v.tellAttacked) {
		game::TellAttackedByPlayer(a);
	}
	Mem().held.sincePulse += l.dtSeconds;
	if (v.strain > 0.0f && Mem().held.sincePulse >= 0.1f) {
		Mem().held.sincePulse = 0.0f;
		l.pulse(l.offHandDevice, 0.05f, 60.0f, 0.2f + 0.8f * v.strain);
	}
	Mem().held.sinceSaid += l.dtSeconds;
	if (Mem().held.sinceSaid >= 0.25f && Mem().lines > 0) {
		Mem().held.sinceSaid = 0.0f;
		--Mem().lines;
		OBVR_LOG("Living hold: holding %08X by the %s %.1f s - the body %.1f units from where the hand wants it, "
		         "strain %.2f, moved %.1f units across the ground this frame, fatigue %.0f of %.0f (-%.0f), the drive "
		         "refused %u frames%s",
		         RefId(actor), game::BodyPartName(part), static_cast<double>(Mem().held.state.seconds),
		         static_cast<double>(v.gap), static_cast<double>(v.strain),
		         static_cast<double>(math::Sqrt(v.drag.LengthSquared())), static_cast<double>(in.theirFatigue),
		         static_cast<double>(in.theirFatigueBase), static_cast<double>(Mem().held.drained), Mem().held.refused,
		         why[0] != '\0' ? " (last refusal: see the ragdoll hold's reasons)" : "");
	}
}

}  // namespace

bool StepLivingHold(const LivingHoldLinks& l) {
	if (Mem().held.state.actor != 0) {
		Hold(l);
		return true;
	}
	if (l.grapple.hold == game::GrappleHold::Limb && l.grapple.actor != 0) {
		ClearGrapple(l.grapple);  // a hold this side no longer knows: dropped
		return true;
	}
	const bool closing = l.grip && !l.grapple.gripWas;
	if (!l.enabled || !closing || l.grapple.actor != 0 || !l.inPlace || !l.handValid || !l.handFree) {
		return false;
	}
	return Take(l);
}

void EndLivingHold(game::GrappleState& grapple) {
	if (Mem().held.state.actor != 0) {
		game::LetLivingBodiesGo(Mem().held.state.actor);
		Mem().held = Held{};
	}
	if (grapple.hold == game::GrappleHold::Limb) {
		game::ReleaseHold(game::HoldOwner::Grab);
	}
}

void StepLivingTouch(bool enabled, const game::GivePusher* pushers, UInt32 count, const game::BladeBodies* bodies,
                     float dtSeconds, bool mark) {
	if (!enabled) {
		game::ReleaseAllLivingBodies();
		return;
	}
	if (bodies != nullptr) {
		const game::SkeletonBones skeleton = game::BladeSkeletonBones();
		for (UInt32 i = 0; i < bodies->count; ++i) {
			const game::BladeBodyCapsule& c = bodies->cap[i];
			if (c.part == game::BodyPart::Column || c.part == game::BodyPart::Head || c.part == game::BodyPart::Neck) {
				continue;
			}
			bool touched = false;
			for (UInt32 p = 0; p < count && !touched; ++p) {
				const game::GivePusher& g = pushers[p];
				touched = g.valid && game::BodySegmentGap(c, g.a, g.b, g.radius + 1.0f) <= g.radius + 1.0f;
			}
			void* const a = reinterpret_cast<void*>(c.actor);
			if (touched && game::ActorKnockState(a) == 0) {
				const NiAVObject* const root = RootOf(c.actor, c.a);
				if (root != nullptr) {
					game::SoftenLivingBones(c.actor, root, game::TouchGainsFor(c.part, skeleton, game::ActorInCombat(a)), false);
				}
			}
		}
	}
	game::StepLivingBodies(dtSeconds, mark);
}

}  // namespace obvr::camera::hands
