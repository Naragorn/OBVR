#pragma once

#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::camera {

// The Target row's first three frames on a thing, for the jump the tester
// still saw ("der text erscheint erst mittig oder woanders und dann an der
// position", 2026-10-07): where the hit, the hang and the row were, next to
// the pick's lines of the same frames. Moved out of CameraHook.cpp's Target
// row on 2026-11-29 (the size ratchet), the line as it was, the hang's source
// named ("the held thing's bound" for a hold's name, camera/HeldNameRow.h).
struct TargetRowTrace {
	UInt32 ref = 0;
	const char* from = "";  // where the wanted point came from
	NiPoint3 hit{0.0f, 0.0f, 0.0f};
	bool haveHitBound = false;
	NiPoint3 hitCentre{0.0f, 0.0f, 0.0f};
	float hitRadius = 0.0f;
	bool withinSlack = false;
	UInt32 pickFrames = 0;
	NiPoint3 wanted{0.0f, 0.0f, 0.0f};
	NiPoint3 hang{0.0f, 0.0f, 0.0f};
	float metres = 0.0f;
};

void LogTargetRowFrame(const TargetRowTrace& t);

}  // namespace obvr::camera
