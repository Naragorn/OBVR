#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/AlchemyPredictRead.h"

namespace obvr::game::alchemy {
namespace {

// The game settings (GameSettingCollection entries: the value at +0, the
// name at +4, as game/KnockdownRoll.cpp reads them), each address from the
// reconstructed source's GLOBAL line for PC 1.2.0416 and checked by its name
// before it is read. Read on every prediction, so a setting changed in the
// game (a mod, the console's setgs) counts at once.
struct Slot {
	UInt32 address;
	const char* name;
};

constexpr Slot kFloats[] = {
	{0x00B379D8, "fPotionMortPestleMult"}, {0x00B37A48, "fPotionGoldValueMult"},
	{0x00B38270, "fMagicCostScale"},       {0x00B37DD8, "fMagicDurMagBaseCostMult"},
	{0x00B379E0, "fPotionT1MagMult"},      {0x00B37A08, "fPotionT1AleMagMult"},
	{0x00B37A10, "fPotionT1AleDurMult"},   {0x00B379E8, "fPotionT1RetMagMult"},
	{0x00B379F0, "fPotionT1RetDurMult"},   {0x00B379F8, "fPotionT1CalMagMult"},
	{0x00B37A18, "fPotionT2RetDurMult"},   {0x00B37A28, "fPotionT2AleDurMult"},
	{0x00B37A20, "fPotionT2CalDurMult"},   {0x00B37A30, "fPotionT3RetMagMult"},
	{0x00B37A40, "fPotionT3AleMagMult"},   {0x00B37A38, "fPotionT3CalMagMult"},
	{0x00B380D0, "fMagicLevelMagnitudeMult"},
};
constexpr UInt32 kFloatCount = sizeof(kFloats) / sizeof(kFloats[0]);

constexpr Slot kInts[] = {
	{0x00B336CC, "iWortcraftMaxEffectsNovice"},     {0x00B336D4, "iWortcraftMaxEffectsApprentice"},
	{0x00B336DC, "iWortcraftMaxEffectsJourneyman"}, {0x00B336E4, "iWortcraftMaxEffectsExpert"},
	{0x00B336EC, "iWortcraftMaxEffectsMaster"},     {0x00B3A4F8, "iSkillApprenticeMin"},
	{0x00B3A500, "iSkillJourneymanMin"},            {0x00B3A508, "iSkillExpertMin"},
	{0x00B3A510, "iSkillMasterMin"},
};
constexpr UInt32 kIntCount = sizeof(kInts) / sizeof(kInts[0]);

constexpr Slot kStrings[] = {
	{0x00B38900, "sNamePotion"},
	{0x00B334C0, "sMagicEffectItemFortify"},
	{0x00B334C8, "sMagicEffectItemRestore"},
	{0x00B334D0, "sMagicEffectItemDrain"},
	{0x00B334E0, "sMagicEffectItemAbsorb"},
	{0x00B334D8, "sMagicEffectItemDamage"},
	{0x00B33480, "sMagicEffectItemPercent"},
	{0x00B334B8, "sMagicEffectItemUpToLevel"},
	{0x00B334A0, "sMagicEffectItemFeet"},
	{0x00B33488, "sMagicEffectItemPointsSingular"},
	{0x00B33498, "sMagicEffectItemPointsPlural"},
	{0x00B33460, "sMagicEffectItemFor"},
	{0x00B33478, "sMagicEffectItemSecondsSingular"},
	{0x00B33490, "sMagicEffectItemSecondsPlural"},
	{0x00B33468, "sMagicEffectItemOn"},
	{0x00B33654, "sMagicRangeSelf"},
	{0x00B3365C, "sMagicRangeTouch"},
	{0x00B33664, "sMagicRangeTarget"},
};
constexpr UInt32 kStringCount = sizeof(kStrings) / sizeof(kStrings[0]);

bool Looks(UInt32 a) { return mem::LooksLikeObjectAddress(a); }
UInt32 Read(UInt32 a) { return *reinterpret_cast<const UInt32*>(a); }

bool SlotIs(const Slot& s) {
	const UInt32 name = Read(s.address + 4);
	return Looks(name) && std::strcmp(reinterpret_cast<const char*>(name), s.name) == 0;
}

bool AllAre(const Slot* list, UInt32 count) {
	bool all = true;
	for (UInt32 i = 0; i < count; ++i) {
		if (!SlotIs(list[i])) {
			OBVR_LOG("Alchemy predict: the game setting %s is not at %08X - the card has no prediction", list[i].name,
			         list[i].address);
			all = false;
		}
	}
	return all;
}

// Every slot's name checked once; -1 when one is not where it was read.
int SlotsChecked() {
	static int s_checked = 0;
	if (s_checked == 0) {
		const bool floats = AllAre(kFloats, kFloatCount);
		const bool ints = AllAre(kInts, kIntCount);
		const bool strings = AllAre(kStrings, kStringCount);
		s_checked = floats && ints && strings ? 1 : -1;
	}
	return s_checked;
}

float F(UInt32 i) { return *reinterpret_cast<const float*>(kFloats[i].address); }
SInt32 I(UInt32 i) { return *reinterpret_cast<const SInt32*>(kInts[i].address); }
const char* S(UInt32 i) {
	const UInt32 text = Read(kStrings[i].address);
	return Looks(text) ? reinterpret_cast<const char*>(text) : "";
}

}  // namespace

bool ReadPotionSettings(PotionSettings& s, PotionWords& w) {
	if (SlotsChecked() < 0) {
		return false;
	}
	float* const floats[kFloatCount] = {&s.mortPestleMult, &s.goldValueMult, &s.costScale,    &s.durMagBaseCostMult,
	                                    &s.t1MagMult,      &s.t1AleMagMult,  &s.t1AleDurMult, &s.t1RetMagMult,
	                                    &s.t1RetDurMult,   &s.t1CalMagMult,  &s.t2RetDurMult, &s.t2AleDurMult,
	                                    &s.t2CalDurMult,   &s.t3RetMagMult,  &s.t3AleMagMult, &s.t3CalMagMult,
	                                    &w.levelMagnitudeMult};
	for (UInt32 i = 0; i < kFloatCount; ++i) {
		*floats[i] = F(i);
	}
	for (UInt32 i = 0; i < 5; ++i) {
		s.maxEffects[i] = I(i);
	}
	for (UInt32 i = 0; i < 4; ++i) {
		s.skillMin[i] = I(5 + i);
	}
	const char** const strings[kStringCount] = {
		&w.namePotion, &w.fortify,       &w.restore,     &w.drain,          &w.absorb,       &w.damage,
		&w.percent,    &w.upToLevel,     &w.feet,        &w.pointSingular,  &w.pointPlural,  &w.forWord,
		&w.secondSingular, &w.secondPlural, &w.on,      &w.range[0],       &w.range[1],     &w.range[2]};
	for (UInt32 i = 0; i < kStringCount; ++i) {
		*strings[i] = S(i);
	}
	LogPotionSettingsOnce(s);
	return true;
}

void LogPotionSettingsOnce(const PotionSettings& s) {
	static bool s_said = false;
	if (s_said) {
		return;
	}
	s_said = true;
	OBVR_LOG("Alchemy predict: settings mortar %.9g gold %.9g costScale %.9g durMagBase %.9g T1 %.9g %.9g %.9g %.9g "
	         "%.9g %.9g T2 %.9g %.9g %.9g T3 %.9g %.9g %.9g effects %d %d %d %d %d skillMin %d %d %d %d",
	         static_cast<double>(s.mortPestleMult), static_cast<double>(s.goldValueMult),
	         static_cast<double>(s.costScale), static_cast<double>(s.durMagBaseCostMult),
	         static_cast<double>(s.t1MagMult), static_cast<double>(s.t1AleMagMult), static_cast<double>(s.t1AleDurMult),
	         static_cast<double>(s.t1RetMagMult), static_cast<double>(s.t1RetDurMult),
	         static_cast<double>(s.t1CalMagMult), static_cast<double>(s.t2RetDurMult),
	         static_cast<double>(s.t2AleDurMult), static_cast<double>(s.t2CalDurMult),
	         static_cast<double>(s.t3RetMagMult), static_cast<double>(s.t3AleMagMult),
	         static_cast<double>(s.t3CalMagMult), s.maxEffects[0], s.maxEffects[1], s.maxEffects[2], s.maxEffects[3],
	         s.maxEffects[4], s.skillMin[0], s.skillMin[1], s.skillMin[2], s.skillMin[3]);
}

}  // namespace obvr::game::alchemy
