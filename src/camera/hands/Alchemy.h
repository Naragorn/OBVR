#pragma once

// The alchemy bench's frame in the hand update (docs/alchemy-bench-spec.md):
// the probe at its marks (game/AlchemyProbe.h), the prediction's check table
// at its marks (game/AlchemyPredict.h) and the card over the mortar
// (ui/AlchemyCard.h). One call from UpdateHandMode, so the bench's parts grow
// here and not there.

#include "camera/hands/HandStep.h"
#include "ui/AlchemyCard.h"  // the card's overlay, warmed with the others
#include "vr/HandModeFrame.h"

namespace obvr::camera::hands {

void StepAlchemy(const HandStep& step, const HandShared& shared, const vr::HandModeFrame& frame);

}  // namespace obvr::camera::hands
