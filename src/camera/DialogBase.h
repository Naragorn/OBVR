#pragma once

// The engine's camera base held through a conversation (the camera pass,
// camera/CameraHook.cpp): taken from a pass before the conversation was seen,
// because the engine lowers its base by the first pass after SetDialogCamera
// (the tester's log of 2026-10-07: the eyes at 148.3 as the call came, the
// base 107.0 one pass later). Pure; dialog_base_test.

#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::camera {

// One pass outside a conversation: the engine's camera base and its view.
struct DialogBaseSample {
	bool valid = false;
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
	bool thirdPerson = false;
};

// The base for a conversation seen first in this pass (`now`, `nowThirdPerson`)
// from the last two passes before it (`history[0]` the last, `[1]` the one
// before): the older one in this pass's view, else the newer, else this
// pass's own. Taken from either view until 2026-11-30, a conversation begun
// in third person - the dialogue flips the view to first person, after a
// knockdown or for a player in third person - held the chase camera's base
// all through: drawn 0.9 m over the eyes, the body lifted 68 units at the
// close (Nadi's log of 2026-11-28, lines 15275 and 15601;
// docs/flicker-inventory.md SCAN-10). G: whether this pass's own base is
// already lowered by the engine in that case; it is the nearest known.
inline NiPoint3 DialogBaseFor(const NiPoint3& now, bool nowThirdPerson, const DialogBaseSample (&history)[2]) {
	for (int i = 1; i >= 0; --i) {
		if (history[i].valid && history[i].thirdPerson == nowThirdPerson) {
			return history[i].pos;
		}
	}
	return now;
}

}  // namespace obvr::camera
