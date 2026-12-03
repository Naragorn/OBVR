#pragma once

// The potion a bowl's ingredients would make, worked out as the game's own
// alchemy menu works it out (docs/alchemy-bench-spec.md "The card's
// prediction"): AlchemyMenu::UpdateListofEffects (Oblivion.exe 1.2.0.416,
// 0x00593CD0) and the functions it calls, rebuilt over plain values so the
// card can ask it on every change for microseconds instead of the menu's
// 4-6 ms. Pure: the engine readers (game/AlchemyPredict.h) hand it the
// records' values, the player's skill as the game reads it and the game's
// settings read at run time.
//
// Read (the reconstructed source tes4decomp-public, for understanding only,
// and the shipped bytes OBNG re/export/rea-all/functions/0x00593cd0.c):
// - The known effects per ingredient: MagicSystem::GetWortcraftEffectCount
//   0x0041BA00 over the Alchemy skill's BASE value (0x005F1910) through
//   SkillLevel::GetSkillLevel 0x0056A300 (iSkill*Min) to iWortcraftMaxEffects*.
// - A master (skill level 4, the base value) with one ingredient: its first
//   effect. Otherwise every present pair of slots in a fixed order (below),
//   for i, j under the known count: the first's effect i and the second's
//   effect j match (EffectItem::MatchesEffect 0x00412EF0: the same effect id,
//   and the same actor value when the FIRST's setting has flag 0x180000), a
//   copy of the first's effect i is added unless the potion has the effect
//   already (EffectItemList::HasEffect 0x00414F00, with its own actor-value
//   rule and its disabled check).
// - Strength: CalculatePotionStrength 0x00548400 = fPotionMortPestleMult *
//   mortar quality + the luck-modified skill (Actor 0x005E0430). Qualities are
//   TESQualityForm::GetFormQuality 0x0046E3F0: the record's float truncated
//   to a byte (10, 25, 50, 75, 100 in Oblivion.esm).
// - Poison: EffectItemList::CanBePoison 0x00414EB0 - every enabled effect
//   hostile.
// - Per effect, in the potion's order: the apparatus set (eSet, kept from the
//   effect before when this one changes nothing - the shipped bytes set it to
//   0 once before the loop), then by the setting's NO_DURATION (0x80) and
//   NO_MAGNITUDE (0x100) one of CalculatePotionDurationMagnitude 0x00548420,
//   GamePlayFormulas::CalculatePotionDuration 0x005486A0,
//   CalculatePotionMagnitude 0x005487F0, or none (both stay 1); each rounded
//   half up, at least 1.
// - Value: (int)(strength * fPotionGoldValueMult) as the cost override.
//
// The game's arithmetic is x87 (24-bit precision under Direct3D 9's FPU
// state, G); this one is float per step and double where the reconstructed
// source keeps a double. They can differ only at a .5 boundary of a rounding;
// the self-check at every Create (game/AlchemyPredict.h) logs any difference.

#include "core/MathFns.h"
#include "core/Types.h"

namespace obvr::game::alchemy {

inline constexpr UInt32 kSlots = 4;
inline constexpr UInt32 kEffectsPerIngredient = 8;  // Oblivion.esm's ingredients hold 1 to 4
inline constexpr UInt32 kPotionEffectsMax = 16;
inline constexpr UInt32 kActorValueNone = 72;  // ActorValue::ACTOR_VALUE_COUNT

// EffectSetting::EffectFlag (the record's DATA flags), the bits used here.
inline constexpr UInt32 kEffectHostile = 0x1;
inline constexpr UInt32 kEffectPercent = 0x8;
inline constexpr UInt32 kEffectNoDuration = 0x80;
inline constexpr UInt32 kEffectNoMagnitude = 0x100;
inline constexpr UInt32 kEffectNoArea = 0x200;
inline constexpr UInt32 kEffectAssociatedSkill = 0x80000;
inline constexpr UInt32 kEffectAssociatedAttribute = 0x100000;
inline constexpr UInt32 kEffectDisabled = 0x400000;
inline constexpr UInt32 kEffectFixedActorValue = 0x1000000;
inline constexpr UInt32 kEffectMagnitudeLevel = 0x40000000;
inline constexpr UInt32 kEffectMagnitudeFeet = 0x80000000;

// An effect's id as the engine keeps it: the record's four characters
// little-endian ("REFA" = the engine's 'AFER').
constexpr UInt32 EffectCode(const char (&c)[5]) {
	return static_cast<UInt32>(static_cast<UInt8>(c[0])) | static_cast<UInt32>(static_cast<UInt8>(c[1])) << 8 |
	       static_cast<UInt32>(static_cast<UInt8>(c[2])) << 16 | static_cast<UInt32>(static_cast<UInt8>(c[3])) << 24;
}

// One effect of an ingredient, as its EffectItem and EffectSetting hold it.
struct IngredientEffect {
	UInt32 code = 0;                       // data.iEffectID (+0x00)
	UInt32 actorValue = kActorValueNone;   // data.iActorValue (+0x14)
	UInt32 range = 0;                      // data.iRange (+0x10): 0 self, 1 touch, 2 target
	UInt32 flags = 0;                      // its setting's data.iFlags (+0x58)
	float baseCost = 0.0f;                 // its setting's data.fBaseCost (+0x5C)
	bool scripted = false;                 // pScriptEffectData set: hostility from it
	bool scriptHostile = false;
	UInt32 setting = 0;                    // the setting's address, for names and icons (not a rule)
	UInt32 item = 0;                       // the EffectItem's address, for a script effect's name (not a rule)
};

struct IngredientEffects {
	UInt32 count = 0;
	IngredientEffect effect[kEffectsPerIngredient];
};

// The game settings the rules read (names as the game's; vanilla's values
// as defaults, used only by the tests).
struct PotionSettings {
	float mortPestleMult = 0.25f;     // fPotionMortPestleMult
	float goldValueMult = 1.0f;       // fPotionGoldValueMult
	float costScale = 1.25f;          // fMagicCostScale
	float durMagBaseCostMult = 0.1f;  // fMagicDurMagBaseCostMult
	float t1MagMult = 2.5f;           // fPotionT1MagMult
	float t1AleMagMult = -0.01f;      // fPotionT1AleMagMult
	float t1AleDurMult = -0.01f;      // fPotionT1AleDurMult
	float t1RetMagMult = 0.005f;      // fPotionT1RetMagMult
	float t1RetDurMult = 0.003f;      // fPotionT1RetDurMult
	float t1CalMagMult = 0.0035f;     // fPotionT1CalMagMult
	float t2RetDurMult = 0.0035f;     // fPotionT2RetDurMult
	float t2AleDurMult = -0.02f;      // fPotionT2AleDurMult
	float t2CalDurMult = 0.0025f;     // fPotionT2CalDurMult
	float t3RetMagMult = 0.005f;      // fPotionT3RetMagMult
	float t3AleMagMult = -0.01f;      // fPotionT3AleMagMult
	float t3CalMagMult = 0.003f;      // fPotionT3CalMagMult
	SInt32 maxEffects[5] = {1, 2, 3, 4, 5};  // iWortcraftMaxEffects Novice..Master
	SInt32 skillMin[4] = {25, 50, 75, 100};  // iSkill Apprentice, Journeyman, Expert, Master Min
};

// What the menu has: four slots (a slot may be empty), the player's skill
// two ways, the apparatus' qualities (a byte each; `has*` false when the
// player has none of that kind).
struct PredictInput {
	bool present[kSlots] = {};
	IngredientEffects slot[kSlots];
	SInt32 baseAlchemy = 0;          // GetBaseActorValue(ALCHEMY)
	float luckModifiedSkill = 0.0f;  // Actor::GetLuckModifiedSkillValue(ALCHEMY)
	float mortarQuality = 0.0f;      // a byte's value
	bool hasAlembic = false;
	bool hasCalcinator = false;
	bool hasRetort = false;
	float alembicQuality = 0.0f;
	float calcinatorQuality = 0.0f;
	float retortQuality = 0.0f;
};

struct PotionEffect {
	UInt8 slot = 0;    // the ingredient slot it was copied from
	UInt8 index = 0;   // its effect index there
	SInt32 magnitude = 1;
	SInt32 duration = 1;
	UInt8 equipment = 0;  // the apparatus set it was worked out with (0..5)
};

struct Prediction {
	UInt32 count = 0;
	PotionEffect effect[kPotionEffectsMax];
	bool poison = false;
	float strength = 0.0f;
	SInt32 value = 0;     // the cost override; 0 with no effect
	SInt32 known = 0;     // effects known per ingredient at this skill
};

// SkillLevel::GetSkillLevel 0x0056A300: 0 novice .. 4 master.
inline SInt32 SkillLevelOf(SInt32 baseSkill, const PotionSettings& s) {
	SInt32 level = 0;
	while (level < 4 && baseSkill >= s.skillMin[level]) {
		++level;
	}
	return level;
}

inline SInt32 KnownEffects(SInt32 baseSkill, const PotionSettings& s) { return s.maxEffects[SkillLevelOf(baseSkill, s)]; }

inline bool EffectIsHostile(const IngredientEffect& e) {
	return e.scripted ? e.scriptHostile : (e.flags & kEffectHostile) != 0;
}

// EffectItem::MatchesEffect 0x00412EF0, on the first.
inline bool EffectsMatch(const IngredientEffect& first, const IngredientEffect& second) {
	if (second.code != first.code) {
		return false;
	}
	return (first.flags & (kEffectAssociatedSkill | kEffectAssociatedAttribute)) == 0 ||
	       second.actorValue == first.actorValue;
}

inline const IngredientEffect& EffectOf(const PredictInput& in, const PotionEffect& p) {
	return in.slot[p.slot].effect[p.index];
}

// EffectItemList::HasEffect 0x00414F00 over the potion made so far.
inline bool PotionHas(const PredictInput& in, const Prediction& out, UInt32 code, UInt32 actorValue) {
	for (UInt32 k = 0; k < out.count; ++k) {
		const IngredientEffect& e = EffectOf(in, out.effect[k]);
		bool avMatch = true;
		if (actorValue != kActorValueNone && (e.flags & (kEffectAssociatedSkill | kEffectAssociatedAttribute)) != 0) {
			avMatch = e.actorValue == actorValue;
		}
		if (e.code == code && (e.flags & kEffectDisabled) == 0 && avMatch) {
			return true;
		}
	}
	return false;
}

// One pair of slots: the first's effects against the second's, under the
// known count; matches added in the first's order.
inline void MatchPair(const PredictInput& in, Prediction& out, UInt32 a, UInt32 b, SInt32 known) {
	const IngredientEffects& first = in.slot[a];
	const IngredientEffects& second = in.slot[b];
	for (SInt32 i = 0; i < known; ++i) {
		if (static_cast<UInt32>(i) >= first.count) {
			break;
		}
		for (SInt32 j = 0; j < known && static_cast<UInt32>(j) < second.count; ++j) {
			const IngredientEffect& e = first.effect[i];
			if (EffectsMatch(e, second.effect[j]) && !PotionHas(in, out, e.code, e.actorValue) &&
			    out.count < kPotionEffectsMax) {
				PotionEffect& p = out.effect[out.count++];
				p.slot = static_cast<UInt8>(a);
				p.index = static_cast<UInt8>(i);
			}
		}
	}
}

// The pairs in the order the menu's nested blocks visit them (the shipped
// bytes, lines 171-469 of rea-all's 0x593cd0.c): a pair inside slot 0's
// block needs slot 0 too, so (1,2) (1,3) (2,3) come again in slot 1's block
// and (2,3) once more at the end. Repeats find their effects already in.
inline void MatchAllPairs(const PredictInput& in, Prediction& out, SInt32 known) {
	const bool* p = in.present;
	if (p[0]) {
		if (p[1]) {
			MatchPair(in, out, 0, 1, known);
			if (p[2]) MatchPair(in, out, 1, 2, known);
			if (p[3]) MatchPair(in, out, 1, 3, known);
		}
		if (p[2]) {
			MatchPair(in, out, 0, 2, known);
			if (p[3]) MatchPair(in, out, 2, 3, known);
		}
		if (p[3]) MatchPair(in, out, 0, 3, known);
	}
	if (p[1]) {
		if (p[2]) {
			MatchPair(in, out, 1, 2, known);
			if (p[3]) MatchPair(in, out, 2, 3, known);
		}
		if (p[3]) MatchPair(in, out, 1, 3, known);
	}
	if (p[2] && p[3]) MatchPair(in, out, 2, 3, known);
}

// EffectItemList::CanBePoison 0x00414EB0.
inline bool PotionIsPoison(const PredictInput& in, const Prediction& out) {
	if (out.count == 0) {
		return false;
	}
	for (UInt32 k = 0; k < out.count; ++k) {
		const IngredientEffect& e = EffectOf(in, out.effect[k]);
		if ((e.flags & kEffectDisabled) == 0 && !EffectIsHostile(e)) {
			return false;
		}
	}
	return true;
}

// The apparatus' qualities as the formulas take them.
struct Apparatus {
	float retort = 0.0f;
	float alembic = 0.0f;
	float calcinator = 0.0f;
};

// CalculatePotionDurationMagnitude 0x00548420, case by case as written
// (case 5 falls through into case 3: the calcinator's term twice).
inline void PotionDurationMagnitude(float& mag, float& dur, float cost, float strength, int set, bool hostile,
                                    const Apparatus& a, bool poison, const PotionSettings& s) {
	float base = s.t1MagMult * strength / cost;
	const float exponent = 1.0f / (s.costScale + 1.0f);
	base = static_cast<float>(math::Pow(static_cast<double>(base), static_cast<double>(exponent)));
	mag = base;
	dur = base / s.t1MagMult / s.durMagBaseCostMult;
	switch (set) {
	case 1:
		if (hostile) {
			if (poison) return;
			mag += s.t1AleMagMult * a.alembic * mag;
			dur += a.alembic * s.t1AleDurMult * dur;
			return;
		}
		if (!poison) {
			mag += s.t1RetMagMult * a.retort * mag;
			dur += s.t1RetDurMult * a.retort * dur;
		}
		return;
	case 2:
		if (!hostile || poison) return;
		mag += s.t1AleMagMult * a.alembic * mag;
		dur += a.alembic * s.t1AleDurMult * dur;
		return;
	case 5:
		if (hostile && !poison) {
			double cal = static_cast<double>(s.t1CalMagMult * a.calcinator * mag);
			mag = static_cast<float>(static_cast<double>(s.t1AleMagMult * a.alembic * mag) + cal + mag);
			cal = static_cast<double>(s.t1CalMagMult * a.calcinator * dur);
			dur = static_cast<float>(static_cast<double>(s.t1AleDurMult * a.alembic * dur) + cal + dur);
		} else {
			mag += s.t1CalMagMult * a.calcinator * mag;
			dur += s.t1CalMagMult * a.calcinator * dur;
		}
		[[fallthrough]];
	case 3:
		mag += s.t1CalMagMult * a.calcinator * mag;
		dur += a.calcinator * s.t1CalMagMult * dur;
		return;
	case 4:
		if (!hostile && !poison) {
			double ret = static_cast<double>(s.t1RetMagMult * (mag * a.retort));
			mag = static_cast<float>(static_cast<double>(dur * a.calcinator * s.t1CalMagMult) + ret + mag);
			ret = static_cast<double>(s.t1RetDurMult * (dur * a.retort));
			dur = static_cast<float>(static_cast<double>(dur * a.calcinator * s.t1CalMagMult) + ret + dur);
		} else {
			mag += s.t1CalMagMult * a.calcinator * mag;
			dur += a.calcinator * s.t1CalMagMult * dur;
		}
		return;
	default:
		return;
	}
}

// GamePlayFormulas::CalculatePotionDuration 0x005486A0 (case 1 with a
// hostile effect falls into case 2).
inline void PotionDuration(float& dur, float cost, float strength, int set, bool hostile, const Apparatus& a,
                           bool poison, const PotionSettings& s) {
	const float value = strength / cost / s.durMagBaseCostMult;
	dur = value;
	switch (set) {
	case 1:
		if (!hostile) {
			if (!poison) dur = dur * a.retort * s.t2RetDurMult + dur;
			break;
		}
		[[fallthrough]];
	case 2:
		if (hostile && !poison) dur = value + value * a.alembic * s.t2AleDurMult;
		break;
	case 3:
		dur = value + value * a.calcinator * s.t2CalDurMult;
		break;
	case 5:
		if (hostile && !poison) {
			const double first = static_cast<double>(s.t2AleDurMult) * static_cast<double>(dur * a.alembic);
			dur = static_cast<float>(first + static_cast<double>(dur * a.calcinator * s.t2CalDurMult) + dur);
		} else {
			dur = value + value * a.calcinator * s.t2CalDurMult;
		}
		break;
	case 4:
		if (!hostile && !poison) {
			const double first = static_cast<double>(s.t2RetDurMult) * static_cast<double>(dur * a.retort);
			dur = static_cast<float>(first + static_cast<double>(dur * a.calcinator * s.t2CalDurMult) + dur);
		} else {
			dur = value + value * a.calcinator * s.t2CalDurMult;
		}
		break;
	default:
		break;
	}
}

// CalculatePotionMagnitude 0x005487F0 (cases 4 and 5 without their
// conditions take case 3's line).
inline void PotionMagnitude(float& mag, float cost, float strength, int set, bool hostile, const Apparatus& a,
                            bool poison, const PotionSettings& s) {
	const float base = strength / cost / s.durMagBaseCostMult;
	const float m = static_cast<float>(math::Pow(static_cast<double>(base), static_cast<double>(1.0f / s.costScale)));
	mag = m;
	switch (set) {
	case 1:
		if (!hostile) {
			if (!poison) mag = mag * a.retort * s.t3RetMagMult + mag;
			return;
		}
		if (!poison) mag = m + m * a.alembic * s.t3AleMagMult;
		return;
	case 2:
		if (hostile && !poison) mag = m + m * a.alembic * s.t3AleMagMult;
		return;
	case 3:
		mag = m + m * a.calcinator * s.t3CalMagMult;
		return;
	case 5:
		if (hostile && !poison) {
			const double ale = static_cast<double>(mag * a.alembic * s.t3AleMagMult * a.calcinator);
			mag = static_cast<float>(static_cast<double>(s.t3CalMagMult) * ale + mag);
			return;
		}
		break;
	case 4:
		if (!hostile && !poison) {
			const double ret = static_cast<double>(mag * a.retort * s.t3RetMagMult * a.calcinator);
			mag = static_cast<float>(static_cast<double>(s.t3CalMagMult) * ret + mag);
			return;
		}
		break;
	default:
		return;
	}
	mag = m + m * a.calcinator * s.t3CalMagMult;
}

// The menu's rounding: truncated, plus one when the rest is at least a half;
// then at least 1. A value out of an int's range (a script effect's base cost
// of 0 makes the duration infinite) truncates as x86 does, to the "integer
// indefinite" 0x80000000, which the rule then lifts to 1 - as the game's menu
// shows it (Felldew + Greenmote, the check table) - without the undefined
// conversion in C++.
inline SInt32 RoundHalfUpAtLeastOne(float value) {
	if (!(value > -2147483648.0f && value < 2147483648.0f)) {  // NaN too
		return 1;
	}
	SInt32 whole = static_cast<SInt32>(value);
	whole += static_cast<double>(value) - static_cast<double>(whole) < 0.5 ? 0 : 1;
	return whole < 1 ? 1 : whole;
}

// The apparatus set for an effect (the menu's eSet): changed only when an
// apparatus applies, else the last effect's stays.
inline int NextEquipmentSet(int set, bool hostile, const PredictInput& in) {
	if (hostile) {
		if (in.hasAlembic) return in.hasCalcinator ? 5 : 2;
		return in.hasCalcinator ? 3 : set;
	}
	if (in.hasRetort) return in.hasCalcinator ? 4 : 1;
	return in.hasCalcinator ? 3 : set;
}

inline void WorkOutStrengths(const PredictInput& in, Prediction& out, const PotionSettings& s) {
	out.poison = PotionIsPoison(in, out);
	out.strength = s.mortPestleMult * in.mortarQuality + in.luckModifiedSkill;
	const Apparatus a{in.hasRetort ? in.retortQuality : 0.0f, in.hasAlembic ? in.alembicQuality : 0.0f,
	                  in.hasCalcinator ? in.calcinatorQuality : 0.0f};
	int set = 0;
	for (UInt32 k = 0; k < out.count; ++k) {
		PotionEffect& p = out.effect[k];
		const IngredientEffect& e = EffectOf(in, p);
		const bool hostile = EffectIsHostile(e);
		set = NextEquipmentSet(set, hostile, in);
		float mag = 1.0f;
		float dur = 1.0f;
		const bool noDuration = (e.flags & kEffectNoDuration) != 0;
		const bool noMagnitude = (e.flags & kEffectNoMagnitude) != 0;
		if (!noDuration && !noMagnitude) {
			PotionDurationMagnitude(mag, dur, e.baseCost, out.strength, set, hostile, a, out.poison, s);
		} else if (!noDuration) {
			PotionDuration(dur, e.baseCost, out.strength, set, hostile, a, out.poison, s);
		} else if (!noMagnitude) {
			PotionMagnitude(mag, e.baseCost, out.strength, set, hostile, a, out.poison, s);
		}
		p.duration = RoundHalfUpAtLeastOne(dur);
		p.magnitude = RoundHalfUpAtLeastOne(mag);
		p.equipment = static_cast<UInt8>(set);
	}
	out.value = out.count > 0 ? static_cast<SInt32>(out.strength * s.goldValueMult) : 0;
}

// The whole menu rule: which effects, in what order, how strong.
inline Prediction PredictPotion(const PredictInput& in, const PotionSettings& s) {
	Prediction out;
	out.known = KnownEffects(in.baseAlchemy, s);
	UInt32 ingredients = 0;
	UInt32 firstPresent = kSlots;
	for (UInt32 i = 0; i < kSlots; ++i) {
		if (in.present[i]) {
			++ingredients;
			firstPresent = firstPresent == kSlots ? i : firstPresent;
		}
	}
	if (SkillLevelOf(in.baseAlchemy, s) >= 4 && ingredients == 1) {
		if (in.slot[firstPresent].count > 0) {
			out.effect[0].slot = static_cast<UInt8>(firstPresent);
			out.effect[0].index = 0;
			out.count = 1;
		}
	} else {
		MatchAllPairs(in, out, out.known);
	}
	WorkOutStrengths(in, out, s);
	return out;
}

}  // namespace obvr::game::alchemy
