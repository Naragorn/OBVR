#pragma once

// The card's part of the alchemy bench in the hand update
// (docs/alchemy-bench-spec.md), after the bench's own step
// (camera/hands/AlchemyBenchHands.h, which also runs the probe): the
// prediction's check table at its marks (game/AlchemyPredict.h) and the card
// over the mortar (ui/AlchemyCard.h).

#include "camera/hands/HandStep.h"
#include "ui/AlchemyCard.h"  // the card's overlay, warmed with the others
#include "vr/HandModeFrame.h"

namespace obvr::camera::hands {

void StepAlchemy(const HandStep& step, const HandShared& shared, const vr::HandModeFrame& frame);

}  // namespace obvr::camera::hands
