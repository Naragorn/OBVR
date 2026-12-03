#include <cstdio>

#include "core/AddressSpace.h"
#include "core/Config.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/AlchemyPredict.h"
#include "game/AlchemyPredictRead.h"
#include "game/AlchemyProbeLogic.h"
#include "game/GameAddresses.h"
#include "game/KeptOnBody.h"
#include "test/HandScriptRuntime.h"

namespace obvr::game::alchemy {
namespace {

// The check table (Debug.AlchemyPredictCheck, docs/alchemy-bench-spec.md
// "How exactly it matches"): the game's own alchemy menu, opened the game's
// way by the scenario, filled with each case's ingredients as its own
// selection fills it (RepairMenu::SelectIngredient 0x005D0A20: the slot's
// ItemChange replaced, the slot in 0x00B3B270, UpdateIngredient 0x00594F00,
// the last with `full`, which runs UpdateListofEffects) and read. The same
// entries game/AlchemyProbe.cpp calls, checked here by their own bytes.
constexpr UInt32 kUpdateIngredient = 0x00594F00;
constexpr UInt32 kMenuByClass = 0x00589B70;
constexpr UInt32 kTileGetMenu = 0x005898F0;
constexpr UInt32 kItemChangeMake = 0x00484420;
constexpr UInt32 kItemChangeEnd = 0x00484470;
constexpr UInt32 kHeapAllocate = 0x00401F00;
constexpr UInt32 kHeapFree = 0x00401F20;
constexpr UInt32 kAlchemySlot = 0x00B3B270;
constexpr UInt32 kAlchemyMenuVtable = 0x00A6B1B4;
constexpr UInt32 kAlchemyMenuClass = 0x410;
constexpr UInt32 kMenuIngredients = 0xB0;
constexpr UInt32 kCasesMax = 24;

struct Entry {
	UInt32 address;
	UInt8 bytes[6];
};
const Entry kEntries[] = {
	{kUpdateIngredient, {0x81, 0xEC, 0x0C, 0x01, 0x00, 0x00}}, {kItemChangeMake, {0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B}},
	{kItemChangeEnd, {0x56, 0x8B, 0xF1, 0x8B, 0x0E, 0x85}},    {kHeapAllocate, {0x8B, 0x44, 0x24, 0x04, 0x6A, 0x01}},
	{kHeapFree, {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0}},          {kMenuByClass, {0x8B, 0x44, 0x24, 0x04, 0x8D, 0x88}},
	{kTileGetMenu, {0x56, 0x8B, 0xF1, 0x85, 0xF6, 0x74}},
};

bool Looks(UInt32 a) { return mem::LooksLikeObjectAddress(a); }
UInt32 Read(UInt32 a) { return *reinterpret_cast<const UInt32*>(a); }

bool EntriesAsRead() {
	for (const Entry& e : kEntries) {
		if (!mem::Verify(e.address, e.bytes, sizeof(e.bytes))) {
			OBVR_LOG("Alchemy predict: the code at %08X is not as read - no check table", e.address);
			return false;
		}
	}
	return true;
}

UInt32 OpenAlchemyMenu() {
	const UInt32 tile = reinterpret_cast<UInt32(__cdecl*)(UInt32)>(kMenuByClass)(kAlchemyMenuClass);
	using GetMenuFn = UInt32(__fastcall*)(UInt32, void*);
	const UInt32 menu = Looks(tile) ? reinterpret_cast<GetMenuFn>(kTileGetMenu)(tile, nullptr) : 0;
	return Looks(menu) && Read(menu) == kAlchemyMenuVtable ? menu : 0;
}

UInt32 LookupForm(UInt32 id) {
	using LookupFn = UInt32(__cdecl*)(UInt32);
	return id != 0 ? reinterpret_cast<LookupFn>(0x0046B250)(id) : 0;
}

void EndItemChange(UInt32 change) {
	if (change != 0) {
		reinterpret_cast<void(__fastcall*)(UInt32, void*)>(kItemChangeEnd)(change, nullptr);
		reinterpret_cast<void(__cdecl*)(UInt32)>(kHeapFree)(change);
	}
}

UInt32 MakeItemChange(UInt32 form, SInt32 count) {
	const UInt32 memory = reinterpret_cast<UInt32(__cdecl*)(UInt32)>(kHeapAllocate)(0x0C);
	if (memory != 0) {
		using MakeFn = void(__fastcall*)(UInt32, void*, UInt32, SInt32);
		reinterpret_cast<MakeFn>(kItemChangeMake)(memory, nullptr, form, count);
	}
	return memory;
}

// The four slots set to `forms` (0 empties one), the last update the full one.
void FillMenu(UInt32 menu, const UInt32 (&forms)[kSlots]) {
	using UpdateFn = void(__fastcall*)(UInt32, void*, bool);
	for (UInt32 i = 0; i < kSlots; ++i) {
		UInt32* const slot = reinterpret_cast<UInt32*>(menu + kMenuIngredients + i * 4);
		EndItemChange(*slot);
		*slot = 0;
		if (forms[i] != 0) {
			const UInt32 have = PlayerItemCount(reinterpret_cast<UInt8*>(forms[i]));
			*slot = MakeItemChange(forms[i], static_cast<SInt32>(have > 0 ? have : 1));
		}
		*reinterpret_cast<SInt32*>(kAlchemySlot) = static_cast<SInt32>(i);
		reinterpret_cast<UpdateFn>(kUpdateIngredient)(menu, nullptr, i + 1 == kSlots);
	}
}

// The cases of Debug.AlchemyPredictCases: ';' between cases, the ids of a
// case as AlchemyProbeLogic's ParseFormIds reads them.
UInt32 ParseCases(const char* text, UInt32 (*ids)[kSlots], UInt32* counts) {
	UInt32 cases = 0;
	char one[128];
	while (text != nullptr && *text != '\0' && cases < kCasesMax) {
		UInt32 n = 0;
		while (text[n] != '\0' && text[n] != ';' && n + 1 < sizeof(one)) {
			one[n] = text[n];
			++n;
		}
		one[n] = '\0';
		counts[cases] = ParseFormIds(one, ids[cases], kSlots);
		cases += counts[cases] > 0 ? 1 : 0;
		text += n;
		text += *text == ';' ? 1 : 0;
	}
	return cases;
}

bool CheckOneCase(UInt32 menu, const char* mark, UInt32 index, const UInt32 (&ids)[kSlots], UInt32 count) {
	UInt32 forms[kSlots] = {};
	for (UInt32 i = 0; i < count; ++i) {
		forms[i] = LookupForm(ids[i]);
	}
	FillMenu(menu, forms);
	char when[96];
	std::snprintf(when, sizeof(when), "%s case %u", mark, index);
	// The menu's mortar, alembic, calcinator and retort (ItemChange* at +0x78..+0x84, the form at +8).
	UInt32 apparatus[4] = {};
	for (UInt32 i = 0; i < 4; ++i) {
		const UInt32 change = Read(menu + 0x78 + i * 4);
		apparatus[i] = Looks(change) ? Read(change + 0x08) : 0;
	}
	PredictInput in;
	if (ReadPredictInput(forms, apparatus, in)) {
		LogPredictInput(when, in, ids);
	}
	return CheckMenuAgainstPrediction(menu, when);
}

}  // namespace

void CheckPredictionAtMark(const char* mark) {
	const Config& config = GetConfig();
	if (!config.alchemyPredictCheck || !test::HandScriptMarkedThisFrame() || !MarkStartsWith(mark, "alchemy-check")) {
		return;
	}
	if (!EntriesAsRead()) {
		return;
	}
	const UInt32 menu = OpenAlchemyMenu();
	if (menu == 0) {
		OBVR_LOG("Alchemy predict: %s - no alchemy menu open, no check", mark);
		return;
	}
	static UInt32 s_ids[kCasesMax][kSlots];
	static UInt32 s_counts[kCasesMax];
	const UInt32 cases = ParseCases(config.alchemyPredictCases, s_ids, s_counts);
	UInt32 matched = 0;
	for (UInt32 c = 0; c < cases; ++c) {
		matched += CheckOneCase(menu, mark, c, s_ids[c], s_counts[c]) ? 1 : 0;
	}
	const UInt32 empty[kSlots] = {};
	FillMenu(menu, empty);
	OBVR_LOG("Alchemy predict: %s - %u of %u cases match the open menu", mark, matched, cases);
}

}  // namespace obvr::game::alchemy
