#include "game/AlchemyPredictRead.h"

#include <cstdio>
#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/GameAddresses.h"
#include "game/QuickKeys.h"

namespace obvr::game::alchemy {
namespace {

// The engine's entries the readers call (Oblivion.exe 1.2.0.416; names from
// the reconstructed source, the first bytes read in the EXE 2026-12-03):
//   0x00565CC0 ActorValue::GetActorValueName(index), cdecl
//   0x005F1910 Actor::GetBaseActorValue(index), thiscall (KnockdownRoll.cpp too)
//   0x005E0430 Actor::GetLuckModifiedSkillValue(index), thiscall, float
//   0x0046E3F0 TESQualityForm::GetFormQuality(form), cdecl, a byte (0xFF: none)
//   0x009832E6 the dynamic cast (GameAddresses.h kDynamicCast)
constexpr UInt32 kActorValueName = 0x00565CC0;
constexpr UInt32 kBaseActorValue = 0x005F1910;
constexpr UInt32 kLuckModifiedSkill = 0x005E0430;
constexpr UInt32 kFormQuality = 0x0046E3F0;
constexpr UInt32 kAvAlchemy = 0x13;
constexpr UInt8 kFormTypeApparatus = 0x13;

// EffectItem (+0x00 id, +0x10 range, +0x14 actor value, +0x18 script data,
// +0x1C setting), ScriptEffectItemData (+0x08 its name, +0x14 hostile) and
// EffectSetting (+0x58 flags, +0x5C base cost): the reconstructed source's
// EffectItem.h and EffectSetting.h, the setting's offsets as the shipped
// UpdateListofEffects reads them.
constexpr UInt32 kItemRange = 0x10;
constexpr UInt32 kItemActorValue = 0x14;
constexpr UInt32 kItemScriptData = 0x18;
constexpr UInt32 kScriptName = 0x08;
constexpr UInt32 kScriptHostile = 0x14;
constexpr UInt32 kSettingFlags = 0x58;
constexpr UInt32 kSettingBaseCost = 0x5C;

struct Entry {
	UInt32 address;
	UInt8 bytes[6];
};
const Entry kEntries[] = {
	{kActorValueName, {0x8B, 0x44, 0x24, 0x04, 0x83, 0xF8}},
	{kBaseActorValue, {0x8B, 0x44, 0x24, 0x04, 0x50, 0xE8}},
	{kLuckModifiedSkill, {0x53, 0x55, 0x56, 0x8B, 0xF1, 0x8B}},
	{kFormQuality, {0x8B, 0x44, 0x24, 0x04, 0x83, 0xEC}},
};

bool Looks(UInt32 a) { return mem::LooksLikeObjectAddress(a); }
UInt32 Read(UInt32 a) { return *reinterpret_cast<const UInt32*>(a); }

// Only called, never patched: another plugin's jump at an entry is the game's
// function as the game itself now calls it (AddActorValues.dll hooks
// GetActorValueName in Nadi's Linux load order, 2026-12-03), so it is taken;
// anything else is not the code read.
bool EntriesAsRead() {
	static int s_verified = 0;
	if (s_verified == 0) {
		s_verified = 1;
		for (const Entry& e : kEntries) {
			const bool hooked = *reinterpret_cast<const UInt8*>(e.address) == 0xE9;
			if (hooked) {
				OBVR_LOG("Alchemy predict: %08X starts with another plugin's jump - called as the game calls it",
				         e.address);
			} else if (!mem::Verify(e.address, e.bytes, sizeof(e.bytes))) {
				OBVR_LOG("Alchemy predict: the code at %08X is not as read - the card has no prediction", e.address);
				s_verified = -1;
			}
		}
	}
	return s_verified > 0;
}

UInt32 Cast(UInt32 form, UInt32 toType) {
	using DynamicCastFn = void*(__cdecl*)(void*, UInt32, const void*, const void*, UInt32);
	return reinterpret_cast<UInt32>(reinterpret_cast<DynamicCastFn>(addr::kDynamicCast)(
		reinterpret_cast<void*>(form), 0, reinterpret_cast<const void*>(addr::kRttiTESForm),
		reinterpret_cast<const void*>(toType), 0));
}

// An ingredient's effect list, in its record's order.
bool ReadIngredient(UInt32 form, IngredientEffects& out) {
	out = IngredientEffects{};
	if (!Looks(form) || *reinterpret_cast<const UInt8*>(form + 0x04) != addr::kFormTypeIngredient) {
		return false;
	}
	const UInt32 list = Cast(form, addr::kRttiEffectItemList);
	if (!Looks(list)) {
		return false;
	}
	UInt32 item = Read(list + addr::kEffectListFirstItemOffset);
	UInt32 next = Read(list + addr::kEffectListFirstNextOffset);
	for (UInt32 walked = 0; walked < 32; ++walked) {
		const UInt32 setting = Looks(item) ? Read(item + addr::kEffectItemSettingOffset) : 0;
		if (Looks(setting) && out.count < kEffectsPerIngredient) {
			IngredientEffect& e = out.effect[out.count++];
			e.code = Read(item);
			e.range = Read(item + kItemRange);
			e.actorValue = Read(item + kItemActorValue);
			e.flags = Read(setting + kSettingFlags);
			e.baseCost = *reinterpret_cast<const float*>(setting + kSettingBaseCost);
			const UInt32 script = Read(item + kItemScriptData);
			e.scripted = Looks(script);
			e.scriptHostile = e.scripted && *reinterpret_cast<const UInt8*>(script + kScriptHostile) != 0;
			e.setting = setting;
			e.item = item;
		}
		if (!Looks(next)) {
			break;
		}
		item = Read(next);
		next = Read(next + 4);
	}
	return true;
}

float Quality(UInt32 form) {
	using QualityFn = UInt8(__cdecl*)(UInt32);
	return static_cast<float>(reinterpret_cast<QualityFn>(kFormQuality)(form));
}

bool IsApparatus(UInt32 form) { return Looks(form) && *reinterpret_cast<const UInt8*>(form + 0x04) == kFormTypeApparatus; }

}  // namespace

bool ReadPredictInput(const UInt32 (&ingredients)[kSlots], const UInt32 (&apparatus)[4], PredictInput& in) {
	in = PredictInput{};
	const UInt32 player = Read(addr::kPlayerPointer);
	if (!EntriesAsRead() || !Looks(player) || !IsApparatus(apparatus[0])) {
		return false;
	}
	for (UInt32 i = 0; i < kSlots; ++i) {
		if (ingredients[i] == 0) {
			continue;
		}
		if (!ReadIngredient(ingredients[i], in.slot[i])) {
			return false;
		}
		in.present[i] = true;
	}
	using BaseFn = SInt32(__thiscall*)(void*, UInt32);
	using LuckFn = float(__thiscall*)(void*, UInt32);
	in.baseAlchemy = reinterpret_cast<BaseFn>(kBaseActorValue)(reinterpret_cast<void*>(player), kAvAlchemy);
	in.luckModifiedSkill = reinterpret_cast<LuckFn>(kLuckModifiedSkill)(reinterpret_cast<void*>(player), kAvAlchemy);
	in.mortarQuality = Quality(apparatus[0]);
	in.hasAlembic = IsApparatus(apparatus[1]);
	in.hasCalcinator = IsApparatus(apparatus[2]);
	in.hasRetort = IsApparatus(apparatus[3]);
	in.alembicQuality = in.hasAlembic ? Quality(apparatus[1]) : 0.0f;
	in.calcinatorQuality = in.hasCalcinator ? Quality(apparatus[2]) : 0.0f;
	in.retortQuality = in.hasRetort ? Quality(apparatus[3]) : 0.0f;
	return true;
}

void ReadEffectNames(const IngredientEffect& e, char* buffer, UInt32 size, EffectNames& out) {
	buffer[0] = '\0';
	const UInt32 script = Looks(e.item) ? Read(e.item + kItemScriptData) : 0;
	const UInt32 scriptName = Looks(script) ? Read(script + kScriptName) : 0;
	if (Looks(scriptName)) {
		std::snprintf(buffer, size, "%s", reinterpret_cast<const char*>(scriptName));
	} else {
		ReadFormFullName(e.setting, buffer, size);
	}
	out.name = buffer;
	using NameFn = const char*(__cdecl*)(UInt32);
	const char* av = e.actorValue < kActorValueNone && EntriesAsRead()
	                     ? reinterpret_cast<NameFn>(kActorValueName)(e.actorValue)
	                     : nullptr;
	out.actorValueName = av != nullptr && Looks(reinterpret_cast<UInt32>(av)) ? av : "";
}

void LogPredictInput(const char* when, const PredictInput& in, const UInt32 (&ingredientIds)[kSlots]) {
	OBVR_LOG("Alchemy predict: %s - input skill %d, luck-modified %.9g, mortar %.0f, alembic %d %.0f, calcinator %d "
	         "%.0f, retort %d %.0f",
	         when, in.baseAlchemy, static_cast<double>(in.luckModifiedSkill), static_cast<double>(in.mortarQuality),
	         in.hasAlembic ? 1 : 0, static_cast<double>(in.alembicQuality), in.hasCalcinator ? 1 : 0,
	         static_cast<double>(in.calcinatorQuality), in.hasRetort ? 1 : 0, static_cast<double>(in.retortQuality));
	for (UInt32 i = 0; i < kSlots; ++i) {
		for (UInt32 j = 0; in.present[i] && j < in.slot[i].count; ++j) {
			const IngredientEffect& e = in.slot[i].effect[j];
			char name[64];
			EffectNames names;
			ReadEffectNames(e, name, sizeof(name), names);
			OBVR_LOG("Alchemy predict: %s - slot %u %08X effect %u: %.4s av %u range %u flags %08X cost %.9g "
			         "script %d hostile %d \"%s\" \"%s\"",
			         when, i, ingredientIds[i], j, reinterpret_cast<const char*>(&e.code), e.actorValue, e.range,
			         e.flags, static_cast<double>(e.baseCost), e.scripted ? 1 : 0, e.scriptHostile ? 1 : 0,
			         names.name, names.actorValueName);
		}
	}
}

}  // namespace obvr::game::alchemy
