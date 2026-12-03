#pragma once

// The words the game's alchemy menu writes for a potion, rebuilt over plain
// values (docs/alchemy-bench-spec.md "The card's prediction"): the name it
// gives (EffectItem::GetEffectName(char*) 0x00413A90 on the first effect,
// sNamePotion with none) and each effect's line (EffectItem::GetEffectString
// 0x00413BE0 as AddEffecttoList 0x00593B20 calls it for the potion: spell
// type potion, effectiveness 1, neither worn nor weapon enchantment, "on
// <range>" left out for a poison). The strings come from the game at run
// time (game/AlchemyPredict.cpp); pure, for the tests.

#include <cstdio>
#include <cstring>

#include "core/Types.h"
#include "game/AlchemyPredictLogic.h"

namespace obvr::game::alchemy {

// The game's own words (the GMSTs of the same name; vanilla's as defaults).
struct PotionWords {
	const char* namePotion = "Name Potion";   // sNamePotion
	const char* fortify = "Fortify";          // sMagicEffectItemFortify
	const char* restore = "Restore";          // sMagicEffectItemRestore
	const char* drain = "Drain";              // sMagicEffectItemDrain
	const char* absorb = "Absorb";            // sMagicEffectItemAbsorb
	const char* damage = "Damage";            // sMagicEffectItemDamage
	const char* createLock = "Lock";          // sMagicEffectItemCreateLock
	const char* percent = "%";                // sMagicEffectItemPercent
	const char* upToLevel = "up to level";    // sMagicEffectItemUpToLevel
	const char* feet = "ft";                  // sMagicEffectItemFeet
	const char* pointSingular = "pt";         // sMagicEffectItemPointsSingular
	const char* pointPlural = "pts";          // sMagicEffectItemPointsPlural
	const char* forWord = "for";              // sMagicEffectItemFor
	const char* secondSingular = "sec";       // sMagicEffectItemSecondsSingular
	const char* secondPlural = "secs";        // sMagicEffectItemSecondsPlural
	const char* on = "on";                    // sMagicEffectItemOn
	const char* range[3] = {"Self", "Touch", "Target"};  // sMagicRange*, MagicSystem::GetMagicRangeName
	float levelMagnitudeMult = 0.25f;         // fMagicLevelMagnitudeMult
};

// An effect's own names: its setting's full name (or the script effect's
// own name) and the name of its actor value (ActorValue::GetActorValueName).
struct EffectNames {
	const char* name = "";
	const char* actorValueName = "";
};

inline bool Safe(const char* s) { return s != nullptr; }
inline const char* Text(const char* s) { return Safe(s) ? s : ""; }

// EffectItem::GetEffectName(char*): the attribute and skill families take a
// prefix and the actor value's name ("Restore Strength").
inline void EffectNameFor(const IngredientEffect& e, const EffectNames& n, const PotionWords& w, char* out,
                          UInt32 size) {
	const char* prefix = nullptr;
	if (e.code == EffectCode("FOSK") || e.code == EffectCode("FOAT")) {
		prefix = w.fortify;
	} else if (e.code == EffectCode("REAT")) {
		prefix = w.restore;
	} else if (e.code == EffectCode("DRSK") || e.code == EffectCode("DRAT")) {
		prefix = w.drain;
	} else if (e.code == EffectCode("ABSK") || e.code == EffectCode("ABAT")) {
		prefix = w.absorb;
	} else if (e.code == EffectCode("DGAT")) {
		prefix = w.damage;
	}
	if (prefix != nullptr) {
		std::snprintf(out, size, "%s %s", Text(prefix), Text(n.actorValueName));
	} else {
		std::snprintf(out, size, "%s", Text(n.name));
	}
}

// The menu's name for the potion: the first effect's name, sNamePotion with
// no effect (a name typed by the player is not a case here: the bench never
// asks for one).
inline void PotionNameFor(const PredictInput& in, const Prediction& p, const EffectNames* names,
                          const PotionWords& w, char* out, UInt32 size) {
	if (p.count == 0) {
		std::snprintf(out, size, "%s", Text(w.namePotion));
		return;
	}
	EffectNameFor(EffectOf(in, p.effect[0]), names[0], w, out, size);
}

inline void Append(char* out, UInt32 size, const char* piece) {
	const size_t used = std::strlen(out);
	if (used + 1 < size) {
		std::snprintf(out + used, size - used, "%s", piece);
	}
}

// EffectItem::GetEffectString for the potion's effect `k`.
inline void EffectLineFor(const PredictInput& in, const Prediction& p, UInt32 k, const EffectNames& n,
                          const PotionWords& w, char* out, UInt32 size) {
	const IngredientEffect& e = EffectOf(in, p.effect[k]);
	const UInt32 avFlags = kEffectAssociatedSkill | kEffectAssociatedAttribute | kEffectFixedActorValue;
	out[0] = '\0';
	if ((e.flags & avFlags) != 0 && (e.flags & kEffectFixedActorValue) == 0) {
		if ((e.flags & (kEffectAssociatedSkill | kEffectAssociatedAttribute)) == 0) {
			std::snprintf(out, size, "%s %s", Text(n.name), Text(n.actorValueName));
		} else {
			EffectNameFor(e, n, w, out, size);
		}
	} else if (e.code == EffectCode("LOCK")) {
		std::snprintf(out, size, "%s", Text(w.createLock));
	} else {
		std::snprintf(out, size, "%s", Text(n.name));
	}
	char piece[96];
	const SInt32 mag = p.effect[k].magnitude;
	if ((e.flags & kEffectNoMagnitude) == 0 && mag != 0) {
		// Open and Lock name a lock level; no ingredient carries them (Oblivion.esm read 2026-12-03).
		if ((e.flags & kEffectPercent) != 0) {
			std::snprintf(piece, sizeof(piece), " %d %s", mag, Text(w.percent));
		} else if ((e.flags & kEffectMagnitudeLevel) != 0) {
			std::snprintf(piece, sizeof(piece), " %s %d", Text(w.upToLevel),
			              static_cast<SInt32>(static_cast<float>(mag) * w.levelMagnitudeMult));
		} else if ((e.flags & kEffectMagnitudeFeet) != 0) {
			std::snprintf(piece, sizeof(piece), " %d %s", mag, Text(w.feet));
		} else {
			std::snprintf(piece, sizeof(piece), " %d %s", mag, mag == 1 ? Text(w.pointSingular) : Text(w.pointPlural));
		}
		Append(out, size, piece);
	}
	const SInt32 dur = p.effect[k].duration;
	if ((e.flags & kEffectNoDuration) == 0 && dur > 0) {
		std::snprintf(piece, sizeof(piece), " %s %d %s", Text(w.forWord), dur,
		              dur == 1 ? Text(w.secondSingular) : Text(w.secondPlural));
		Append(out, size, piece);
	}
	if (!p.poison) {
		std::snprintf(piece, sizeof(piece), " %s %s", Text(w.on), Text(w.range[e.range < 3 ? e.range : 0]));
		Append(out, size, piece);
	}
}

}  // namespace obvr::game::alchemy
