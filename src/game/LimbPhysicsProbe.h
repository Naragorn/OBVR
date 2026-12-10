#pragma once

// [Debug] LimbProbe: whether a limb of someone standing can be given to
// Havok while the rest of them stays the animation's, through the engine's
// own blend between the two (docs/physical-combat-spec.md, "The engine's own
// blend"). A harness probe, steered by a hand script's marks:
//   limb-in    the bone bodies of the nearest of the living into the world
//   limb-arm   their right arm's gains to 0: Havok's
//   limb-pull  the right arm pulled 40 units up from where it hangs
//   limb-drop  the pull ended, the arm left hanging
//   limb-soft  their left arm's gains to 0.2 and 0.1, its forearm pushed once
//   limb-back  every gain eased back to the animation's over 0.4 s, then the
//              bodies out of the world
// Nothing here runs with the key off.

#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::game {

struct LimbProbeFrame {
	bool enabled = false;  // the key, in the world, no menu
	NiPoint3 around{0.0f, 0.0f, 0.0f};
	float dtSeconds = 0.0f;
	const char* mark = nullptr;  // the mark passed this frame, else null
};

void StepLimbProbe(const LimbProbeFrame& frame);

}  // namespace obvr::game
