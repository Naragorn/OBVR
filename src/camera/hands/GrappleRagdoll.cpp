#include "camera/hands/GrappleRagdoll.h"

#include "core/Log.h"
#include "game/BladeContactLogic.h"
#include "game/PlayerTeleport.h"

namespace obvr::camera::hands {

void StartRagdollHold(RagdollHoldRun& run, const game::GrappleSettings& g, UInt32 actor, const game::RagdollPart& body) {
	run = RagdollHoldRun{};
	run.body = body;
	game::ReadRagdollMass(body, &run.partMass, &run.gravity);
	run.mass = game::RagdollMassOf(actor, &run.massBodies);
	run.strength = game::PlayerStrength();
	run.pull = game::GrapplePullBudget(static_cast<float>(run.strength), g.weight, run.gravity);
}

void SayRagdollPull(const RagdollHoldRun& run, const game::GrappleSettings& g, UInt32 actor, const game::RagdollPart& body,
                    UInt32& lines) {
	if (lines == 0) {
		return;
	}
	--lines;
	OBVR_LOG("Grapple: the pull on %08X - the %s body's mass %.1f, the ragdoll %.0f in %u bodies (Havok's "
	         "masses), gravity %.1f; Strength %d, GrabWeight x%.2f: a budget of %.0f, which lifts %.0f "
	         "(0: no limit)",
	         actor, game::BladeBoneName(body.bone), static_cast<double>(run.partMass), static_cast<double>(run.mass),
	         run.massBodies, static_cast<double>(run.gravity), run.strength,
	         static_cast<double>(game::GrappleWeight(g.weight)), static_cast<double>(run.pull),
	         static_cast<double>(game::GrappleLiftMass(run.pull, run.gravity)));
}

void NoteRagdollKnockState(RagdollHoldRun& run, UInt32 actor, SInt32 state, UInt32& lines) {
	if (state == run.knockState) {
		return;
	}
	if (lines > 0) {
		--lines;
		OBVR_LOG("Grapple: %08X's knock state %d -> %d after %.2f s (0 standing, 2 the lead-in, 1 down, 5-6 the "
		         "get-up)",
		         actor, run.knockState, state, static_cast<double>(run.knockSeconds));
	}
	run.knockState = state;
}

}  // namespace obvr::camera::hands
