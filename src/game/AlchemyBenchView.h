#pragma once

// What the physical alchemy bench (docs/alchemy-bench-spec.md) shows the rest
// of the plugin each frame: the bench in reach, where its bowl's top is, the
// ingredients lying in it and how far they are ground. The card over the
// mortar (the prediction, src/game/AlchemyPredict*, src/ui/AlchemyCard*) reads
// it; the bench (src/game/AlchemyBench*) is its only writer.
//
// Plain values only, so a reader needs no engine type beyond UInt32 and
// NiPoint3. `revision` bumps whenever the bowl's content changes (an
// ingredient in or out, the bench changing, a potion made), so a reader can
// keep its last answer until the content really moved.

#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::game {

// The bench's states as the view carries them (alchemy::BenchState in
// game/AlchemyBenchLogic.h has the same values).
enum class AlchemyBenchViewState : UInt8 {
	None = 0,         // no bench in reach
	Empty = 1,        // a bench in reach, the bowl empty
	Filled = 2,       // ingredients in the bowl, nothing ground yet
	Grinding = 3,     // the pestle has ground a share of them
	PotionReady = 4,  // a potion made, its bottle waiting over the bowl
	Ground = 5,       // all ground and nothing shared: nothing made, the ingredients stay
	                  // (the game's rule: nothing made, nothing lost)
};

struct AlchemyBenchView {
	bool up = false;          // a bench is in reach and the view is valid
	UInt32 benchRef = 0;      // the mortar reference's form id (0 = none)
	NiPoint3 bowlTop = {0.0f, 0.0f, 0.0f};  // the bowl's top centre, world units
	UInt32 ingredientForms[4] = {0, 0, 0, 0};  // base form ids, the first count used
	UInt8 count = 0;          // ingredients in the bowl, 0..4
	float groundShare = 0.0f; // 0 nothing ground .. 1 ground through
	UInt8 state = 0;          // an AlchemyBenchViewState
	UInt32 revision = 0;      // bumps whenever the bowl's content changes
};

// The bench's view this frame. A default one (up false) until the bench feeds it.
const AlchemyBenchView& CurrentAlchemyBenchView();

}  // namespace obvr::game
