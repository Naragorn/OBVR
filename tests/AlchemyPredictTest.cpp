// Checks the card's prediction (game/AlchemyPredictLogic.h, AlchemyPredictText.h)
// against the game's alchemy menu rule: the skill gates, the pair order, the
// actor-value rule, the master's single ingredient, poison, the apparatus sets,
// the formulas and the menu's words - with vanilla's settings and Oblivion.esm's
// effects (read 2026-12-03). The cases the game's own menu worked out in the
// harness are in AlchemyPredictFixtures.inc (tools/alchemy-predict-fixtures.py).

#include <limits>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "game/AlchemyPredictLogic.h"
#include "game/AlchemyPredictText.h"

using namespace obvr;
using namespace obvr::game::alchemy;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// Oblivion.esm's effect settings (flags, base cost) for the effects used.
struct Mgef {
	const char* code;
	UInt32 flags;
	float cost;
	const char* name;
};
const Mgef kMgef[] = {
	{"REFA", 0x01000870, 2.0f, "Restore Fatigue"},   {"DGHE", 0x21001C75, 12.0f, "Damage Health"},
	{"DGSP", 0x01001475, 2.45f, "Damage Magicka"},   {"PARA", 0x01000D73, 475.0f, "Paralyze"},
	{"REAT", 0x00100870, 38.0f, "Restore Attribute"}, {"DGAT", 0x00101C75, 100.0f, "Damage Attribute"},
	{"FOAT", 0x00101C72, 0.6f, "Fortify Attribute"}, {"CUDI", 0x000009F0, 1400.0f, "Cure Disease"},
	{"DSPL", 0x000018F0, 3.6f, "Dispel"},            {"NEYE", 0x01001912, 22.0f, "Night-Eye"},
	{"RSPO", 0x0100187A, 0.5f, "Resist Poison"},     {"LGHT", 0x80001872, 0.051f, "Light"},
	{"BRDN", 0x01001C73, 0.21f, "Burden"},           {"FOSP", 0x01001C72, 0.15f, "Fortify Magicka"},
	{"SHLD", 0x01001C7A, 0.45f, "Shield"},           {"FRSH", 0x01001C7A, 0.95f, "Frost Shield"},
	{"SLNC", 0x01001D73, 60.0f, "Silence"},          {"LISH", 0x01001C7A, 0.95f, "Shock Shield"},
	{"DTCT", 0x81001812, 0.08f, "Detect Life"},      {"FRDG", 0x07001C75, 7.4f, "Frost Damage"},
	{"DGFA", 0x01001C75, 4.4f, "Damage Fatigue"},    {"RFLC", 0x0100087A, 3.5f, "Reflect Spell"},
	{"REHE", 0x01000870, 10.0f, "Restore Health"},
};

const Mgef& MgefOf(const char* code) {
	for (const Mgef& m : kMgef) {
		if (std::strcmp(m.code, code) == 0) {
			return m;
		}
	}
	return kMgef[0];
}

// "REFA" or "REAT/1" (with its actor value).
IngredientEffect E(const char* spec) {
	char code[5] = {spec[0], spec[1], spec[2], spec[3], '\0'};
	const Mgef& m = MgefOf(code);
	IngredientEffect e;
	e.code = EffectCode(code);
	e.flags = m.flags;
	e.baseCost = m.cost;
	e.actorValue = spec[4] == '/' ? static_cast<UInt32>(spec[5] - '0') : kActorValueNone;
	return e;
}

IngredientEffects Ingredient(const char* a, const char* b = nullptr, const char* c = nullptr, const char* d = nullptr) {
	IngredientEffects i;
	for (const char* s : {a, b, c, d}) {
		if (s != nullptr) {
			i.effect[i.count++] = E(s);
		}
	}
	return i;
}

// Oblivion.esm's ingredients (form ids in the comments).
const IngredientEffects kApple = Ingredient("REFA", "DGAT/7", "FOAT/2", "DGHE");        // 0003365D
const IngredientEffects kCarrot = Ingredient("REFA", "NEYE", "FOAT/1", "DGAT/5");       // 00033666
const IngredientEffects kPear = Ingredient("REFA", "DGAT/4", "FOAT/4", "DGHE");         // 0003368B
const IngredientEffects kHarrada = Ingredient("DGHE", "DGSP", "SLNC", "PARA");          // 0003367D
const IngredientEffects kBoneMarrow = Ingredient("DGHE", "FRDG", "DGSP", "PARA");       // 00044E61
const IngredientEffects kAlkanet = Ingredient("REAT/1", "RSPO", "LGHT", "DGFA");        // 0003365C
const IngredientEffects kArrowroot = Ingredient("REAT/3", "DGAT/7", "FOAT/0", "BRDN");  // 0003365E
const IngredientEffects kWatchersEye = Ingredient("REAT/1", "FOSP", "LGHT", "RFLC");    // 0001B6AF
const IngredientEffects kHumanHeart = Ingredient("REHE", "LISH", "DGSP", "SLNC");       // 000CD51C
const IngredientEffects kOrange = Ingredient("REFA", "DTCT", "BRDN", "SHLD");           // 0007588E

PredictInput Bowl(SInt32 skill, std::initializer_list<const IngredientEffects*> ingredients) {
	PredictInput in;
	UInt32 i = 0;
	for (const IngredientEffects* g : ingredients) {
		in.present[i] = true;
		in.slot[i++] = *g;
	}
	in.baseAlchemy = skill;
	in.luckModifiedSkill = static_cast<float>(skill);
	in.mortarQuality = 25.0f;
	return in;
}

// Every effect known (base skill 100) at the strength of a skill of 50.
PredictInput Known5(std::initializer_list<const IngredientEffects*> ingredients) {
	PredictInput in = Bowl(100, ingredients);
	in.luckModifiedSkill = 50.0f;
	return in;
}

bool Is(const PredictInput& in, const Prediction& p, UInt32 k, const char* code) {
	char c[5] = {code[0], code[1], code[2], code[3], '\0'};
	return k < p.count && EffectOf(in, p.effect[k]).code == EffectCode(c);
}

void Line(const PredictInput& in, const Prediction& p, UInt32 k, const char* name, const char* av, char* out) {
	EffectNames n;
	n.name = name;
	n.actorValueName = av;
	EffectLineFor(in, p, k, n, PotionWords{}, out, 112);
}

void TestSkillGates() {
	std::printf("skill gates: the effects known per ingredient\n");
	const PotionSettings s;
	Check(KnownEffects(0, s) == 1 && KnownEffects(24, s) == 1, "novice knows one");
	Check(KnownEffects(25, s) == 2 && KnownEffects(49, s) == 2, "apprentice two");
	Check(KnownEffects(50, s) == 3 && KnownEffects(74, s) == 3, "journeyman three");
	Check(KnownEffects(75, s) == 4 && KnownEffects(99, s) == 4, "expert four");
	Check(KnownEffects(100, s) == 5, "master five");
	PredictInput in = Bowl(10, {&kApple, &kPear});
	Prediction p = PredictPotion(in, s);
	Check(p.count == 1 && Is(in, p, 0, "REFA"), "Apple + Pear at novice: Restore Fatigue only");
	in = Bowl(74, {&kApple, &kPear});
	p = PredictPotion(in, s);
	Check(p.count == 1, "at journeyman the fourth effects stay unknown");
	in = Bowl(75, {&kApple, &kPear});
	p = PredictPotion(in, s);
	Check(p.count == 2 && Is(in, p, 0, "REFA") && Is(in, p, 1, "DGHE"), "at expert Damage Health joins, second");
	Check(!p.poison, "mixed: not a poison");
	Check(p.known == 4, "the known count is said");
}

void TestNothingShared() {
	std::printf("nothing shared\n");
	const PotionSettings s;
	PredictInput in = Bowl(100, {&kHumanHeart, &kOrange});
	Prediction p = PredictPotion(in, s);
	Check(p.count == 0 && p.value == 0 && !p.poison, "Human Heart + Orange: nothing, value 0, no poison");
	char name[64];
	PotionNameFor(in, p, nullptr, PotionWords{}, name, sizeof(name));
	Check(std::strcmp(name, "Name Potion") == 0, "the menu's name is sNamePotion");
	in = Bowl(99, {&kApple});
	p = PredictPotion(in, s);
	Check(p.count == 0, "one ingredient below master: nothing");
	in = Bowl(0, {});
	p = PredictPotion(in, s);
	Check(p.count == 0, "an empty bowl: nothing");
}

void TestMasterSingle() {
	std::printf("a master's single ingredient\n");
	const PotionSettings s;
	PredictInput in = Bowl(100, {&kHarrada});
	Prediction p = PredictPotion(in, s);
	Check(p.count == 1 && Is(in, p, 0, "DGHE") && p.poison, "Harrada alone at master: its first effect, a poison");
	PredictInput gap;
	gap.present[2] = true;
	gap.slot[2] = kApple;
	gap.baseAlchemy = 100;
	gap.luckModifiedSkill = 100.0f;
	p = PredictPotion(gap, s);
	Check(p.count == 1 && p.effect[0].slot == 2, "the first present slot, wherever it is");
}

void TestActorValues() {
	std::printf("the actor-value rule\n");
	const PotionSettings s;
	PredictInput in = Bowl(10, {&kAlkanet, &kArrowroot});
	Prediction p = PredictPotion(in, s);
	Check(p.count == 0, "Restore Intelligence and Restore Agility do not match");
	in = Bowl(60, {&kAlkanet, &kWatchersEye});
	p = PredictPotion(in, s);
	Check(p.count == 2 && Is(in, p, 0, "REAT") && Is(in, p, 1, "LGHT"), "the same attribute matches; Light third");
	IngredientEffect fixedA = E("REFA");
	IngredientEffect fixedB = E("REFA");
	fixedA.actorValue = 9;
	fixedB.actorValue = 10;
	Check(EffectsMatch(fixedA, fixedB), "a fixed actor value is not compared");
	IngredientEffect attrA = E("FOAT/2");
	IngredientEffect attrB = E("FOAT/3");
	Check(!EffectsMatch(attrA, attrB), "an associated attribute is compared");
	attrA.flags = 0;
	Check(EffectsMatch(attrA, attrB), "only the first's flags decide (MatchesEffect on the first)");
}

void TestPairOrder() {
	std::printf("four ingredients: the menu's pair order\n");
	const PotionSettings s;
	PredictInput in = Bowl(100, {&kApple, &kPear, &kBoneMarrow, &kHarrada});
	Prediction p = PredictPotion(in, s);
	Check(p.count == 4, "four shared effects, each once");
	Check(Is(in, p, 0, "REFA") && Is(in, p, 1, "DGHE") && Is(in, p, 2, "DGSP") && Is(in, p, 3, "PARA"),
	      "Restore Fatigue, Damage Health (0-1), then Damage Magicka, Paralyze (2-3)");
	Check(p.effect[2].slot == 2 && p.effect[2].index == 2, "copied from the pair's first (Bone Marrow's third)");
	in = Bowl(100, {&kCarrot, &kHarrada, &kApple});
	p = PredictPotion(in, s);
	Check(p.count == 2 && Is(in, p, 0, "DGHE") && Is(in, p, 1, "REFA"),
	      "Carrot, Harrada, Apple: pair 1-2 (Damage Health) comes before pair 0-2 (Restore Fatigue)");
	in = Bowl(100, {&kApple, &kPear, &kBoneMarrow, &kHarrada});
	PredictInput noFirst = in;
	noFirst.present[0] = false;
	p = PredictPotion(noFirst, s);
	Check(p.count == 3 && Is(noFirst, p, 0, "DGHE"), "slot 0 empty: slot 1's block finds the rest");
	Check(p.poison, "all hostile: a poison");
}

void TestPoisonAndDisabled() {
	std::printf("poison, disabled effects\n");
	const PotionSettings s;
	PredictInput in = Bowl(80, {&kBoneMarrow, &kHarrada});
	Prediction p = PredictPotion(in, s);
	Check(p.poison && p.count == 3, "Bone Marrow + Harrada at expert: three hostile, a poison");
	in.slot[0].effect[0].flags |= kEffectDisabled;
	in.slot[1].effect[0].flags |= kEffectDisabled;
	p = PredictPotion(in, s);
	Check(p.count == 3, "a disabled effect still matches (MatchesEffect does not look)");
	IngredientEffect scripted = E("REFA");
	scripted.scripted = true;
	scripted.scriptHostile = true;
	Check(EffectIsHostile(scripted), "a script effect's own hostility counts");
}

void TestFormulas() {
	std::printf("the formulas (vanilla settings)\n");
	const PotionSettings s;
	PredictInput in = Bowl(50, {&kApple, &kCarrot});
	Prediction p = PredictPotion(in, s);
	Check(p.strength == 56.25f, "strength 0.25 x 25 + 50");
	Check(p.effect[0].magnitude == 7 && p.effect[0].duration == 26, "Restore Fatigue 7 pts for 26 secs");
	Check(p.value == 56, "value: the strength truncated");
	in.hasRetort = true;
	in.retortQuality = 100.0f;
	p = PredictPotion(in, s);
	Check(p.effect[0].equipment == 1 && p.effect[0].magnitude == 10 && p.effect[0].duration == 34,
	      "a master retort: 10 pts for 34 secs");
	in = Bowl(50, {&kBoneMarrow, &kHarrada});
	in.slot[0].effect[0] = E("DSPL");
	in.slot[1].effect[0] = E("DSPL");
	p = PredictPotion(in, s);
	Check(p.effect[0].magnitude == 57 && p.effect[0].duration == 1, "Dispel (magnitude only) 57");
	in = Known5({&kHarrada, &kBoneMarrow});
	p = PredictPotion(in, s);
	Check(p.count == 3 && Is(in, p, 2, "PARA") && p.effect[2].magnitude == 1 && p.effect[2].duration == 1,
	      "Paralyze (duration only) 1 sec at 56.25");
	Check(RoundHalfUpAtLeastOne(2.5f) == 3 && RoundHalfUpAtLeastOne(2.49f) == 2 && RoundHalfUpAtLeastOne(0.3f) == 1,
	      "half up, at least 1");
	Check(RoundHalfUpAtLeastOne(std::numeric_limits<float>::infinity()) == 1 &&
	          RoundHalfUpAtLeastOne(-std::numeric_limits<float>::infinity()) == 1 &&
	          RoundHalfUpAtLeastOne(3e9f) == 1,
	      "out of an int's range (a script effect's cost of 0): 1, as x86's truncation makes it");
}

void TestEquipmentSets() {
	std::printf("the apparatus sets\n");
	PredictInput in;
	Check(NextEquipmentSet(0, false, in) == 0 && NextEquipmentSet(0, true, in) == 0, "none: 0");
	in.hasRetort = true;
	Check(NextEquipmentSet(0, false, in) == 1, "retort, beneficial: 1");
	Check(NextEquipmentSet(1, true, in) == 1, "retort only, hostile: the last set stays");
	in.hasCalcinator = true;
	Check(NextEquipmentSet(0, false, in) == 4 && NextEquipmentSet(0, true, in) == 3, "retort + calcinator: 4, 3");
	in.hasAlembic = true;
	Check(NextEquipmentSet(0, true, in) == 5, "alembic + calcinator, hostile: 5");
	in.hasCalcinator = false;
	Check(NextEquipmentSet(0, true, in) == 2, "alembic, hostile: 2");
	const PotionSettings s;
	const Apparatus a{0.0f, 0.0f, 100.0f};
	float mag3 = 0.0f, dur3 = 0.0f, mag5 = 0.0f, dur5 = 0.0f;
	PotionDurationMagnitude(mag3, dur3, 2.0f, 56.25f, 3, true, a, false, s);
	PotionDurationMagnitude(mag5, dur5, 2.0f, 56.25f, 5, true, a, false, s);
	Check(mag5 > mag3, "set 5 adds the calcinator's term again (it falls into case 3)");
	float dur1 = 0.0f;
	const Apparatus alembic{0.0f, 100.0f, 0.0f};
	PotionDuration(dur1, 475.0f, 56.25f, 1, true, alembic, false, s);
	Check(dur1 < 56.25f / 475.0f / 0.1f, "duration set 1, hostile: the alembic's case");
}

void TestWords() {
	std::printf("the menu's words\n");
	const PotionSettings s;
	char line[112];
	PredictInput in = Bowl(50, {&kApple, &kCarrot});
	Prediction p = PredictPotion(in, s);
	Line(in, p, 0, "Restore Fatigue", "", line);
	Check(std::strcmp(line, "Restore Fatigue 7 pts for 26 secs on Self") == 0, line);
	char name[64];
	EffectNames n;
	n.name = "Restore Fatigue";
	PotionNameFor(in, p, &n, PotionWords{}, name, sizeof(name));
	Check(std::strcmp(name, "Restore Fatigue") == 0, "the name: the first effect's");
	in = Bowl(60, {&kAlkanet, &kWatchersEye});
	p = PredictPotion(in, s);
	Line(in, p, 0, "Restore Attribute", "Intelligence", line);
	Check(std::strncmp(line, "Restore Intelligence ", 21) == 0, line);
	Line(in, p, 1, "Light", "", line);
	Check(std::strstr(line, " ft for ") != nullptr, line);
	in = Known5({&kBoneMarrow, &kHarrada});
	p = PredictPotion(in, s);
	Line(in, p, 2, "Paralyze", "", line);
	Check(std::strcmp(line, "Paralyze for 1 sec") == 0, line);
	in.slot[0].effect[0] = E("CUDI");
	in.slot[1].effect[0] = E("CUDI");
	p = PredictPotion(in, s);
	Line(in, p, 0, "Cure Disease", "", line);
	Check(std::strcmp(line, "Cure Disease on Self") == 0, line);
	in.slot[0].effect[0] = E("RSPO");
	in.slot[1].effect[0] = E("RSPO");
	p = PredictPotion(in, s);
	Line(in, p, 0, "Resist Poison", "", line);
	Check(std::strstr(line, " % for ") != nullptr, line);
	PotionWords w;
	w.pointSingular = "pt";
	Prediction one = p;
	one.effect[0].magnitude = 1;
	one.poison = true;
	in.slot[0].effect[0] = E("DGHE");
	EffectLineFor(in, one, 0, n, w, line, sizeof(line));
	Check(std::strstr(line, " 1 pt ") != nullptr && std::strstr(line, " on ") == nullptr, "1 pt, a poison has no range");
}

// ---- The cases the game's own menu worked out (tools/alchemy-predict-fixtures.py) ----

struct FixtureEffect {
	UInt32 slot;
	UInt32 index;
	const char* code;
	UInt32 actorValue;
	UInt32 range;
	UInt32 flags;
	float cost;
	bool scripted;
	bool hostile;
	const char* name;
	const char* actorValueName;
};

struct FixtureCase {
	const char* label;
	UInt32 settings;
	SInt32 skill;
	float luck;
	float mortar;
	bool hasAlembic;
	float alembic;
	bool hasCalcinator;
	float calcinator;
	bool hasRetort;
	float retort;
	UInt32 effectCount;
	FixtureEffect effects[32];
	const char* menuName;
	UInt32 menuCount;
	SInt32 value;
	bool createOn;
	const char* lines[16];
};

PotionSettings MakeSettings(float mortar, float gold, float costScale, float durMagBase, float t1Mag, float t1AleMag,
                            float t1AleDur, float t1RetMag, float t1RetDur, float t1CalMag, float t2RetDur,
                            float t2AleDur, float t2CalDur, float t3RetMag, float t3AleMag, float t3CalMag,
                            const SInt32 (&effects)[5], const SInt32 (&skillMin)[4]) {
	PotionSettings s;
	s.mortPestleMult = mortar;
	s.goldValueMult = gold;
	s.costScale = costScale;
	s.durMagBaseCostMult = durMagBase;
	s.t1MagMult = t1Mag;
	s.t1AleMagMult = t1AleMag;
	s.t1AleDurMult = t1AleDur;
	s.t1RetMagMult = t1RetMag;
	s.t1RetDurMult = t1RetDur;
	s.t1CalMagMult = t1CalMag;
	s.t2RetDurMult = t2RetDur;
	s.t2AleDurMult = t2AleDur;
	s.t2CalDurMult = t2CalDur;
	s.t3RetMagMult = t3RetMag;
	s.t3AleMagMult = t3AleMag;
	s.t3CalMagMult = t3CalMag;
	for (UInt32 i = 0; i < 5; ++i) {
		s.maxEffects[i] = effects[i];
	}
	for (UInt32 i = 0; i < 4; ++i) {
		s.skillMin[i] = skillMin[i];
	}
	return s;
}

#if __has_include("AlchemyPredictFixtures.inc")
#include "AlchemyPredictFixtures.inc"
#define OBVR_HAVE_FIXTURES 1
#endif

// One case: the prediction from what OBVR read against what the menu showed.
bool FixtureMatches(const FixtureCase& f, const PotionSettings& s, char* why, UInt32 size) {
	PredictInput in;
	in.baseAlchemy = f.skill;
	in.luckModifiedSkill = f.luck;
	in.mortarQuality = f.mortar;
	in.hasAlembic = f.hasAlembic;
	in.alembicQuality = f.alembic;
	in.hasCalcinator = f.hasCalcinator;
	in.calcinatorQuality = f.calcinator;
	in.hasRetort = f.hasRetort;
	in.retortQuality = f.retort;
	const FixtureEffect* source[kSlots][kEffectsPerIngredient] = {};
	for (UInt32 k = 0; k < f.effectCount; ++k) {
		const FixtureEffect& fe = f.effects[k];
		IngredientEffects& g = in.slot[fe.slot];
		in.present[fe.slot] = true;
		IngredientEffect& e = g.effect[fe.index];
		char code[5] = {fe.code[0], fe.code[1], fe.code[2], fe.code[3], '\0'};
		e.code = EffectCode(code);
		e.actorValue = fe.actorValue;
		e.range = fe.range;
		e.flags = fe.flags;
		e.baseCost = fe.cost;
		e.scripted = fe.scripted;
		e.scriptHostile = fe.hostile;
		g.count = fe.index + 1 > g.count ? fe.index + 1 : g.count;
		source[fe.slot][fe.index] = &fe;
	}
	const Prediction p = PredictPotion(in, s);
	EffectNames names[kPotionEffectsMax];
	for (UInt32 k = 0; k < p.count; ++k) {
		const FixtureEffect* fe = source[p.effect[k].slot][p.effect[k].index];
		names[k].name = fe != nullptr ? fe->name : "";
		names[k].actorValueName = fe != nullptr ? fe->actorValueName : "";
	}
	char name[64];
	PotionNameFor(in, p, names, PotionWords{}, name, sizeof(name));
	if ((p.count > 0) != f.createOn || p.count != f.menuCount || std::strcmp(name, f.menuName) != 0) {
		std::snprintf(why, size, "predicted \"%s\" %u effects, the menu \"%s\" %u", name, p.count, f.menuName,
		              f.menuCount);
		return false;
	}
	for (UInt32 k = 0; k < p.count; ++k) {
		char line[112];
		EffectLineFor(in, p, k, names[k], PotionWords{}, line, sizeof(line));
		if (std::strcmp(line, f.lines[k]) != 0) {
			std::snprintf(why, size, "effect %u predicted \"%s\", the menu \"%s\"", k, line, f.lines[k]);
			return false;
		}
	}
	if (p.count > 0 && p.value != f.value) {
		std::snprintf(why, size, "value predicted %d, the menu %d", p.value, f.value);
		return false;
	}
	std::snprintf(why, size, "\"%s\", %u effects", name, p.count);
	return true;
}

void TestGameMenuCases() {
	std::printf("the cases the game's own menu worked out\n");
#if defined(OBVR_HAVE_FIXTURES)
	UInt32 matched = 0;
	const UInt32 total = sizeof(kFixtureCases) / sizeof(kFixtureCases[0]);
	for (const FixtureCase& f : kFixtureCases) {
		char why[256];
		const bool ok = FixtureMatches(f, kFixtureSettings[f.settings], why, sizeof(why));
		matched += ok ? 1 : 0;
		char what[400];
		std::snprintf(what, sizeof(what), "%s: %s", f.label, why);
		Check(ok, what);
	}
	std::printf("  %u of %u cases of the game's menu reproduced\n", matched, total);
#else
	std::printf("  (no fixtures yet: tests/AlchemyPredictFixtures.inc)\n");
#endif
}

}  // namespace

int main() {
	TestGameMenuCases();
	TestSkillGates();
	TestNothingShared();
	TestMasterSingle();
	TestActorValues();
	TestPairOrder();
	TestPoisonAndDisabled();
	TestFormulas();
	TestEquipmentSets();
	TestWords();
	std::printf("%s (%d failures)\n", g_failures == 0 ? "PASS" : "FAIL", g_failures);
	return g_failures == 0 ? 0 : 1;
}
