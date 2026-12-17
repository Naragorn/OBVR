#pragma once

#include "game/ShapeGripLogic.h"

namespace obvr {
struct NiAVObject;
}

namespace obvr::game {

// The shape of the model under `node` in its own space (ShapeGripLogic.h's
// ObjectShape): two walks over its vertices (game/NearbyItems.h,
// ForEachVertexUnder), the first for the main axes, the second for the size
// along them. Run once when a hold begins, never per frame. `vertices` and
// `microseconds` say what it read and what it cost, for the log. False when
// no vertex could be read or a read failed its checks; the thing is then held
// as it lay.
bool ReadObjectShape(const NiAVObject* node, ObjectShape& out, UInt32& vertices, double& microseconds);

// Whether held things take the grip their shape asks for ([Hands] FitGrip),
// and the game units a metre to size them by.
bool ShapeGripWanted(float& perMetre);

}  // namespace obvr::game
