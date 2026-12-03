#pragma once

// The thin engine readers behind the card's prediction (game/AlchemyPredict.h):
// the ingredients' effect lists as their records hold them, the player's
// Alchemy skill as the menu reads it, the apparatus' qualities and the game's
// settings and words - all read at run time, nothing of the game's numbers
// written into OBVR. Every entry the readers call is checked against the
// bytes read in Oblivion.exe 1.2.0.416 before its first call.

#include "core/Types.h"
#include "game/AlchemyPredictLogic.h"
#include "game/AlchemyPredictText.h"

namespace obvr::game::alchemy {

// The four slots' ingredients (base forms, 0 for an empty slot) and the
// apparatus (mortar, alembic, calcinator, retort base forms; 0 for none, the
// mortar required) into the rule's input. False when the code is not as read,
// the player is not there, or a form is not what it should be.
bool ReadPredictInput(const UInt32 (&ingredients)[kSlots], const UInt32 (&apparatus)[4], PredictInput& in);

// The game's settings the rule and the words read (GameSettingCollection
// entries, each checked by its own name beside its value). False when one is
// not where it was read.
bool ReadPotionSettings(PotionSettings& settings, PotionWords& words);

// An effect's own name (its setting's, or the script effect's) into `buffer`
// and its actor value's name (the game's ActorValue::GetActorValueName).
void ReadEffectNames(const IngredientEffect& e, char* buffer, UInt32 size, EffectNames& out);

// One line per ingredient effect, the player's values and the settings, for
// the check table's fixtures (tools/alchemy-predict-fixtures.py reads them).
void LogPredictInput(const char* when, const PredictInput& in, const UInt32 (&ingredientIds)[kSlots]);
void LogPotionSettingsOnce(const PotionSettings& s);

}  // namespace obvr::game::alchemy
