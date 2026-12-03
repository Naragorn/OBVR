#pragma once

// The card's prediction (docs/alchemy-bench-spec.md "The card's
// prediction"): what potion a bowl's ingredients would make, from OBVR's own
// copy of the game's alchemy rules (game/AlchemyPredictLogic.h,
// AlchemyPredictText.h) fed by thin readers of the records, the player's
// skill and the game's settings - microseconds, where asking the game's own
// menu costs 4-6 ms (Probe 2). Checked against the game's menu at every
// Create (CheckMenuAgainstPrediction): a line when they differ.

#include "core/Types.h"
#include "game/AlchemyPredictLogic.h"

namespace obvr::game::alchemy {

inline constexpr UInt32 kPotionNameSize = 64;
inline constexpr UInt32 kPotionLineSize = 112;
inline constexpr UInt32 kPotionIconSize = 96;

// The potion in the game's words, for the card.
struct PotionText {
	bool valid = false;     // the readers worked; false: nothing could be read
	UInt32 count = 0;       // effects; 0: nothing in common
	bool poison = false;
	SInt32 value = 0;
	char name[kPotionNameSize] = {};
	char line[kPotionEffectsMax][kPotionLineSize] = {};
	char icon[kPotionEffectsMax][kPotionIconSize] = {};  // under Textures\Menus\Icons\, the effect's own
};

// The potion of the ingredients (base form ids, the first `count`, in the
// menu's slot order) with the given apparatus (base form ids, 0 for none; a
// mortar is required) at the player's skill now. False (and `out.valid`
// false) when the code or a record is not as read.
bool PredictBowl(const UInt32* ingredientIds, UInt32 count, UInt32 mortarId, UInt32 alembicId, UInt32 calcinatorId,
                 UInt32 retortId, PotionText& out);

// The prediction for the game's alchemy menu `menu` (an AlchemyMenu, its
// slots and apparatus as set) against what the menu shows: name, every
// effect line, the Create button and the value. Logs a line when they differ
// (at most 16 a session), and every comparison under Debug.AlchemyPredictCheck.
// For the bench's Create (route a), called before CreatePotion. Answers
// whether they matched.
bool CheckMenuAgainstPrediction(UInt32 menu, const char* when);

// Debug.AlchemyPredictCheck at a hand script mark named alchemy-check*: the
// game's alchemy menu that is open filled with each case of
// Debug.AlchemyPredictCases in turn and checked (the table of
// docs/alchemy-bench-spec.md "How exactly it matches").
void CheckPredictionAtMark(const char* mark);

}  // namespace obvr::game::alchemy
