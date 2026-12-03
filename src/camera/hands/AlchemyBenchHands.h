#pragma once

// The alchemy bench in the hand update (game/AlchemyBench.h): the hands given
// to it - the weapon hand is its main hand (the pestle), the other the free
// one -, and what it answers carried out: a grip it claims is no engine grab
// (so a hand in the bowl does not lift the mortar), a thing it drops from the
// pack is held as the inventory's grab holds one (InventoryHold), its buzzes.
// Also Debug.AlchemyProbe at a mark (game/AlchemyProbe.h), which ran here.

#include "camera/hands/HandStep.h"
#include "camera/hands/Handover.h"
#include "vr/HandModeFrame.h"

namespace obvr::camera::hands {

struct AlchemyBenchLinks {
	InventoryHold& inventoryHold;
	bool rolesSwapped;
	bool fitting;                       // the weapon places are being fitted: the bench does nothing
	void (*forgetTaken)(UInt32 ref);
};

void StepAlchemyBenchHands(const HandStep& step, const HandShared& shared, const vr::HandModeFrame& frame,
                           const AlchemyBenchLinks& links);

}  // namespace obvr::camera::hands
