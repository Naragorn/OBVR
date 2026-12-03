#include "game/AlchemyPredict.h"

#include <cstdio>
#include <cstring>

#include "core/AddressSpace.h"
#include "core/Config.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/AlchemyPredictRead.h"
#include "game/AlchemyPredictText.h"
#include "game/GameAddresses.h"
#include "game/HudTiles.h"
#include "game/ItemIcons.h"
#include "game/QuickKeys.h"

namespace obvr::game::alchemy {
namespace {

// The AlchemyMenu's fields (the reconstructed source's AlchemyMenu.h; the
// apparatus and ingredient slots also read by game/AlchemyProbe.cpp's runs).
constexpr UInt32 kMenuNameText = 0x2C;
constexpr UInt32 kMenuEffectList = 0x50;
constexpr UInt32 kMenuCreateButton = 0x58;
constexpr UInt32 kMenuApparatus = 0x78;  // mortar, alembic, calcinator, retort: ItemChange*
constexpr UInt32 kMenuNewPotion = 0x94;
constexpr UInt32 kMenuIngredients = 0xB0;
constexpr UInt32 kItemChangeForm = 0x08;
constexpr UInt32 kPotionCostOverride = 0x78;  // AlchemyItem data.iCostOverride (the shipped bytes' store)
constexpr UInt16 kTraitUser0 = 0x0FAE;
constexpr UInt16 kTraitUser1 = 0x0FAF;
constexpr UInt16 kTraitUser3 = 0x0FB1;
constexpr UInt16 kTraitString = 0x0FDE;
constexpr UInt32 kTileChildListStart = 0x34;

bool Looks(UInt32 a) { return mem::LooksLikeObjectAddress(a); }
UInt32 Read(UInt32 a) { return *reinterpret_cast<const UInt32*>(a); }

UInt32 FormIdOf(UInt32 form) { return Looks(form) ? Read(form + addr::kFormIdOffset) : 0; }

UInt32 LookupForm(UInt32 id) {
	using LookupFn = UInt32(__cdecl*)(UInt32);
	return id != 0 ? reinterpret_cast<LookupFn>(0x0046B250)(id) : 0;
}

// The difference lines left this session (a bound of 16).
UInt32& DiffLinesLeft() {
	static UInt32 s_left = 16;
	return s_left;
}

// The names, icons and lines of the potion's effects, in the game's words.
void WriteText(const PredictInput& in, const Prediction& p, const PotionWords& words, PotionText& out) {
	char names[kPotionEffectsMax][64];
	EffectNames effectNames[kPotionEffectsMax];
	for (UInt32 k = 0; k < p.count; ++k) {
		const IngredientEffect& e = EffectOf(in, p.effect[k]);
		ReadEffectNames(e, names[k], sizeof(names[k]), effectNames[k]);
		EffectLineFor(in, p, k, effectNames[k], words, out.line[k], kPotionLineSize);
		ReadIconPath(e.setting, out.icon[k], kPotionIconSize);
	}
	PotionNameFor(in, p, effectNames, words, out.name, kPotionNameSize);
	out.count = p.count;
	out.poison = p.poison;
	out.value = p.value;
	out.valid = true;
}

}  // namespace

bool PredictBowl(const UInt32* ingredientIds, UInt32 count, UInt32 mortarId, UInt32 alembicId, UInt32 calcinatorId,
                 UInt32 retortId, PotionText& out) {
	std::memset(&out, 0, sizeof(out));  // every field's default is zero; no 3 KB temporary on the stack
	UInt32 ingredients[kSlots] = {};
	for (UInt32 i = 0; i < count && i < kSlots; ++i) {
		ingredients[i] = LookupForm(ingredientIds[i]);
	}
	const UInt32 apparatus[4] = {LookupForm(mortarId), LookupForm(alembicId), LookupForm(calcinatorId),
	                             LookupForm(retortId)};
	PredictInput in;
	PotionSettings settings;
	PotionWords words;
	if (!ReadPredictInput(ingredients, apparatus, in) || !ReadPotionSettings(settings, words)) {
		return false;
	}
	const Prediction p = PredictPotion(in, settings);
	WriteText(in, p, words, out);
	return true;
}

namespace {

// What the menu shows: its name, its effect lines in their index order, the
// Create button and the potion's value.
struct MenuShows {
	char name[kPotionNameSize] = {};
	UInt32 count = 0;
	char line[kPotionEffectsMax][kPotionLineSize] = {};
	bool createOn = false;
	SInt32 value = 0;
};

void CopyText(const void* tile, UInt16 trait, char* out, UInt32 size) {
	float number = 0.0f;
	const char* text = nullptr;
	out[0] = '\0';
	if (Looks(reinterpret_cast<UInt32>(tile)) && ReadTileTrait(tile, trait, number, text) && text != nullptr) {
		std::snprintf(out, size, "%s", text);
	}
}

void ReadMenu(UInt32 menu, MenuShows& m) {
	std::memset(&m, 0, sizeof(m));
	CopyText(reinterpret_cast<const void*>(Read(menu + kMenuNameText)), kTraitString, m.name, sizeof(m.name));
	float create = 0.0f;
	ReadTileNumber(reinterpret_cast<const void*>(Read(menu + kMenuCreateButton)), kTraitUser1, create);
	m.createOn = create == 2.0f;
	const UInt32 potion = Read(menu + kMenuNewPotion);
	m.value = Looks(potion) ? *reinterpret_cast<const SInt32*>(potion + kPotionCostOverride) : 0;
	const UInt32 list = Read(menu + kMenuEffectList);
	UInt32 node = Looks(list) ? Read(list + kTileChildListStart) : 0;
	for (UInt32 n = 0; Looks(node) && n < 32; ++n, node = Read(node)) {
		const void* const tile = reinterpret_cast<const void*>(Read(node + 0x08));
		float index = -1.0f;
		if (!Looks(reinterpret_cast<UInt32>(tile)) || !ReadTileNumber(tile, kTraitUser0, index) || index < 0.0f ||
		    index >= static_cast<float>(kPotionEffectsMax)) {
			continue;
		}
		const UInt32 k = static_cast<UInt32>(index);
		CopyText(tile, kTraitUser3, m.line[k], kPotionLineSize);
		m.count = k + 1 > m.count ? k + 1 : m.count;
	}
}

UInt32 FormIdInSlot(UInt32 menu, UInt32 offset) {
	const UInt32 change = Read(menu + offset);
	return Looks(change) ? FormIdOf(Read(change + kItemChangeForm)) : 0;
}

// What differs, as a short word for the line; nullptr when all agree.
const char* Difference(const PotionText& p, const MenuShows& m, UInt32& at) {
	at = 0;
	if (!p.valid) {
		return "the prediction could not be read";
	}
	if ((p.count > 0) != m.createOn) {
		return "the Create button";
	}
	if (std::strcmp(p.name, m.name) != 0) {
		return "the name";
	}
	if (p.count != m.count) {
		return "the number of effects";
	}
	for (UInt32 k = 0; k < p.count; ++k) {
		if (std::strcmp(p.line[k], m.line[k]) != 0) {
			at = k;
			return "an effect line";
		}
	}
	return p.count > 0 && p.value != m.value ? "the value" : nullptr;
}

}  // namespace

bool CheckMenuAgainstPrediction(UInt32 menu, const char* when) {
	if (!Looks(menu)) {
		return false;
	}
	UInt32 ids[kSlots] = {};
	UInt32 count = 0;
	for (UInt32 i = 0; i < kSlots; ++i) {
		const UInt32 id = FormIdInSlot(menu, kMenuIngredients + i * 4);
		if (id != 0) {
			ids[count++] = id;
		}
	}
	UInt32 apparatus[4] = {};
	for (UInt32 i = 0; i < 4; ++i) {
		apparatus[i] = FormIdInSlot(menu, kMenuApparatus + i * 4);
	}
	// Kept off the stack (5 KB together); a check runs on the game's thread only.
	static PotionText predicted;
	static MenuShows shown;
	PredictBowl(ids, count, apparatus[0], apparatus[1], apparatus[2], apparatus[3], predicted);
	ReadMenu(menu, shown);
	UInt32 at = 0;
	const char* const differs = Difference(predicted, shown, at);
	const bool verbose = GetConfig().alchemyPredictCheck;
	if (verbose) {
		OBVR_LOG("Alchemy predict: %s - the menu \"%s\", %u effects, value %d, Create %s", when, shown.name, shown.count,
		         shown.value, shown.createOn ? "on" : "off");
		for (UInt32 k = 0; k < shown.count; ++k) {
			OBVR_LOG("Alchemy predict: %s - the menu's effect %u \"%s\"", when, k, shown.line[k]);
		}
	}
	if (differs != nullptr && (verbose || DiffLinesLeft() > 0)) {
		if (!verbose) {
			--DiffLinesLeft();
		}
		OBVR_LOG("Alchemy predict: %s - DIFFERS from the game's menu in %s: predicted \"%s\" (%u effects, value %d), "
		         "the menu \"%s\" (%u, value %d, Create %s); effect %u predicted \"%s\", the menu \"%s\"",
		         when, differs, predicted.name, predicted.count, predicted.value, shown.name, shown.count, shown.value,
		         shown.createOn ? "on" : "off", at, predicted.line[at], shown.line[at]);
	} else if (differs == nullptr && verbose) {
		OBVR_LOG("Alchemy predict: %s - matches the game's menu", when);
	}
	return differs == nullptr;
}

}  // namespace obvr::game::alchemy
