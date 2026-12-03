#pragma once

#include "game/BodyStepLogic.h"

namespace obvr::game {

// Logs each step a foot begins (the first sixty of a game: what the harness
// counts) and hands the verdict on.
const FeetPlantVerdict& SayFootSteps(const FeetPlantVerdict& v, const FeetPlantState& s, const FeetPlantInput& in);

// The kicking foot turned with its shin (BodyIkLogic.h FootWithShin), and
// whether it kept the shin's size said - its world matrix's determinant
// against the shin's (the race's build, game/ActorBuildLogic.h) - at the first
// kick and whenever that changes, six times a game at most.
NiMatrix33 KickedFoot(const NiMatrix33& calfBefore, const NiMatrix33& footBefore, const NiMatrix33& calfNow);

}  // namespace obvr::game
