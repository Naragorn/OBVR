#pragma once

// The card over the mortar (docs/alchemy-bench-spec.md "The card"): what the
// bowl's content would make, in the game's words, hung 12 cm over the bowl
// and turned to the eyes. It reads the bench through game/AlchemyBenchView.h
// (or Debug.AlchemyCardTest's stand-in until the bench feeds it), asks the
// prediction (game/AlchemyPredict.h) only when the content changes, paints
// into its own overlay only when what it says changes, and fades by
// ui/AlchemyCardLogic.h. Nothing allocates per frame; nothing runs per eye.

#include "camera/hands/HandStep.h"
#include "ui/CanvasOverlay.h"
#include "vr/HandModeFrame.h"

namespace obvr::ui {

// The card's overlay, for the warm-up at a load (CameraHook's BuildWarmList).
CanvasOverlay& AlchemyCardLayer();

// Every frame from the hand update.
void StepAlchemyCard(const camera::hands::HandStep& step, const camera::hands::HandShared& shared,
                     const vr::HandModeFrame& frame);

}  // namespace obvr::ui
