#include "game/AlchemyProbe.h"

#include <windows.h>

#include "core/AddressSpace.h"
#include "core/Config.h"
#include "core/Log.h"
#include "core/MathFns.h"
#include "core/Memory.h"
#include "game/AlchemyProbeLogic.h"
#include "game/AlchemyUnseenMenu.h"
#include "game/FirstPersonHide.h"
#include "game/GameAddresses.h"
#include "game/GameTypes.h"
#include "game/HandBodies.h"
#include "game/HudTiles.h"
#include "game/KeptOnBody.h"
#include "game/NodeName.h"
#include "test/HandScriptRuntime.h"

namespace obvr::game {
namespace {

using alchemy::InterfaceState;
using alchemy_menu::FormIdOfForm;
using alchemy_menu::LookupForm;
using alchemy_menu::ReadInterface;
using alchemy_menu::TileText;
using namespace alchemy_menu;  // the menu's field offsets

// Tile traits (xOBSE GameTiles.h; game/HudTiles.cpp): user3, string.
constexpr UInt16 kTraitUser3 = 0x0FB1;
constexpr UInt16 kTraitString = 0x0FDE;
constexpr UInt32 kTileChildListStart = 0x34;

constexpr UInt32 kAppaTypeOffset = 0x78;  // TESObjectAPPA::data.eType (TESObjectAPPA.h)
constexpr UInt8 kFormTypeApparatus = 0x13;
constexpr UInt32 kCollisionObject = 0xA8;  // NiAVObject's collision object (KeptOnBody.cpp)
constexpr UInt32 kGeometryData = 0xB4;     // NiGeometry's data (NearbyItems.cpp)
constexpr float kTreeReachUnits = 300.0f;
constexpr UInt32 kTreeLines = 60;

bool Looks(UInt32 address) { return mem::LooksLikeObjectAddress(address); }
UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }

void LogInterface(const char* what, const InterfaceState& s) {
	OBVR_LOG("Alchemy probe: interface %s - menu mode %u, fade lock %u, background %u, stack %d %d %d (depth %u), "
	         "over tile %08X menu %08X, top menu %08X, %u timers, alchemy menu %s",
	         what, s.menuMode, s.lockForFade, s.menuBackground, s.stack[0], s.stack[1], s.stack[2],
	         alchemy::StackDepth(s), s.overTile, s.overMenu, s.topMenu, s.timers,
	         s.alchemyMenuLoaded ? "loaded" : "none");
}

InterfaceState& LastBefore() {
	static InterfaceState s_before;
	return s_before;
}

// ---- Probe 1: the apparatus' node trees ----

const NiAVObject* PlayerNode() {
	const UInt32 player = Read(addr::kPlayerPointer);
	const UInt32 node = Looks(player) ? Read(player + addr::kRefNiNodeOffset) : 0;
	return Looks(node) ? reinterpret_cast<const NiAVObject*>(node) : nullptr;
}

void LogNode(UInt32 node, UInt32 depth, UInt32& lines) {
	if (lines == 0 || depth > 6 || !Looks(node)) {
		return;
	}
	--lines;
	const auto* const o = reinterpret_cast<const NiAVObject*>(node);
	const char* const cls = NiClassNameOf(o);
	const bool isNode = NiClassIsNode(cls);
	const UInt32 collision = Read(node + kCollisionObject);
	UInt32 vertices = 0;
	float dataBound[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	const UInt32 data = isNode ? 0 : Read(node + kGeometryData);
	if (Looks(data)) {
		vertices = *reinterpret_cast<const UInt16*>(data + 0x08);
		for (UInt32 i = 0; i < 4; ++i) {
			dataBound[i] = *reinterpret_cast<const float*>(data + 0x0C + i * 4);
		}
	}
	const NiPoint3& at = o->localTransform.pos;
	const NiBound& b = o->worldBound;
	OBVR_LOG("Alchemy probe: tree %u %s \"%s\" flags %04X, local %.2f %.2f %.2f scale %.2f, world bound %.2f %.2f "
	         "%.2f r %.2f, collision %s, %u vertices, data bound %.2f %.2f %.2f r %.2f",
	         depth, cls, node_name::SafeName(o), o->flags, static_cast<double>(at.x), static_cast<double>(at.y),
	         static_cast<double>(at.z), static_cast<double>(o->localTransform.scale), static_cast<double>(b.center.x),
	         static_cast<double>(b.center.y), static_cast<double>(b.center.z), static_cast<double>(b.radius),
	         Looks(collision) ? NiClassNameOf(reinterpret_cast<const void*>(collision)) : "none", vertices,
	         static_cast<double>(dataBound[0]), static_cast<double>(dataBound[1]), static_cast<double>(dataBound[2]),
	         static_cast<double>(dataBound[3]));
	if (!isNode) {
		return;
	}
	UInt32 count = 0;
	NiAVObject* const* const children = NodeChildren(o, count);
	for (UInt32 i = 0; children != nullptr && i < count; ++i) {
		LogNode(reinterpret_cast<UInt32>(children[i]), depth + 1, lines);
	}
}

// Calls `visit(ref, base, node, distance)` for every apparatus reference of
// the player's cell within `reach` units of the player, nearest unsorted.
template <class Visit>
void ForEachApparatus(float reach, Visit visit) {
	const UInt32 player = Read(addr::kPlayerPointer);
	const NiAVObject* const me = PlayerNode();
	const UInt32 cell = Looks(player) ? Read(player + 0x40) : 0;
	if (me == nullptr || !Looks(cell)) {
		return;
	}
	UInt32 entry = cell + 0x48;
	for (UInt32 walked = 0; entry != 0 && walked < 8192; ++walked) {
		const UInt32 ref = Read(entry);
		const UInt32 next = Read(entry + 4);
		entry = Looks(next) ? next : 0;
		const UInt32 base = Looks(ref) ? Read(ref + addr::kRefBaseFormOffset) : 0;
		const UInt32 node = Looks(base) ? Read(ref + addr::kRefNiNodeOffset) : 0;
		if (!Looks(node) || (Read(ref + 0x08) & (0x20 | 0x800)) != 0 ||
		    *reinterpret_cast<const UInt8*>(base + 0x04) != kFormTypeApparatus) {
			continue;
		}
		const NiPoint3 d = reinterpret_cast<const NiAVObject*>(node)->worldTransform.pos - me->worldTransform.pos;
		const float distance = math::Sqrt(d.LengthSquared());
		if (distance <= reach) {
			visit(ref, base, node, distance);
		}
	}
}

void LogApparatusTrees() {
	UInt32 found = 0;
	ForEachApparatus(kTreeReachUnits, [&found](UInt32 ref, UInt32 base, UInt32 node, float distance) {
		++found;
		const auto* const o = reinterpret_cast<const NiAVObject*>(node);
		OBVR_LOG("Alchemy probe: apparatus %08X, base %08X type %u, %.0f units from the player, scale %.2f",
		         FormIdOfForm(ref), FormIdOfForm(base), *reinterpret_cast<const UInt8*>(base + kAppaTypeOffset),
		         static_cast<double>(distance), static_cast<double>(o->worldTransform.scale));
		UInt32 lines = kTreeLines;
		LogNode(node, 0, lines);
		NiPoint3 low{0.0f, 0.0f, 0.0f};
		NiPoint3 high{0.0f, 0.0f, 0.0f};
		if (HavokWorldBoxOf(node, low, high)) {
			OBVR_LOG("Alchemy probe: its Havok body's world box %.2f %.2f %.2f to %.2f %.2f %.2f",
			         static_cast<double>(low.x), static_cast<double>(low.y), static_cast<double>(low.z),
			         static_cast<double>(high.x), static_cast<double>(high.y), static_cast<double>(high.z));
		} else {
			OBVR_LOG("Alchemy probe: its Havok body could not be read");
		}
	});
	OBVR_LOG("Alchemy probe: %u apparatus within %.0f units", found, static_cast<double>(kTreeReachUnits));
}

// ---- Probe 2: the potion through the game's own menu ----

struct Bench {
	UInt32 mortar = 0;  // the mortar's base form
	UInt32 ingredients[alchemy::kBowlSlots] = {};
	UInt32 count = 0;
};

bool GatherBench(Bench& b, bool needMortar) {
	float best = -1.0f;
	ForEachApparatus(kTreeReachUnits, [&](UInt32, UInt32 base, UInt32, float distance) {
		if (*reinterpret_cast<const UInt8*>(base + kAppaTypeOffset) == 0 && (best < 0.0f || distance < best)) {
			best = distance;
			b.mortar = base;
		}
	});
	UInt32 ids[alchemy::kBowlSlots] = {};
	const UInt32 n = alchemy::ParseFormIds(GetConfig().alchemyProbeIngredients, ids, alchemy::kBowlSlots);
	for (UInt32 i = 0; i < n; ++i) {
		const UInt32 form = LookupForm(ids[i]);
		const bool ingredient = Looks(form) && *reinterpret_cast<const UInt8*>(form + 0x04) == addr::kFormTypeIngredient;
		const alchemy::BowlVerdict v = alchemy::BowlTakes(b.ingredients, b.count, form, ingredient);
		if (v == alchemy::BowlVerdict::Takes && PlayerItemCount(reinterpret_cast<UInt8*>(form)) > 0) {
			b.ingredients[b.count++] = form;
		} else {
			OBVR_LOG("Alchemy probe: ingredient %08X left out (verdict %u, %u in the pack)", ids[i],
			         static_cast<UInt32>(v), Looks(form) ? PlayerItemCount(reinterpret_cast<UInt8*>(form)) : 0);
		}
	}
	OBVR_LOG("Alchemy probe: mortar %08X, %u ingredients", FormIdOfForm(b.mortar), b.count);
	return b.count > 0 && (b.mortar != 0 || !needMortar);
}

void LogMenuPotion(UInt32 menu, const char* label) {
	const float createState = CreateButtonState(menu);
	OBVR_LOG("Alchemy probe: %s - \"%s\", %d ingredients, weight %.3f, Create %s (user1 %.0f), new potion %08X",
	         label, TileText(Read(menu + kMenuNameText), kTraitString),
	         *reinterpret_cast<const SInt32*>(menu + kMenuIngredientCount),
	         static_cast<double>(*reinterpret_cast<const float*>(menu + kMenuWeight)),
	         createState == 2.0f ? "on" : "off", static_cast<double>(createState), Read(menu + kMenuNewPotion));
	const UInt32 list = Read(menu + kMenuEffectList);
	UInt32 node = Looks(list) ? Read(list + kTileChildListStart) : 0;
	for (UInt32 i = 0; Looks(node) && i < 16; ++i, node = Read(node)) {
		const UInt32 tile = Read(node + 0x08);
		OBVR_LOG("Alchemy probe: %s effect %u - \"%s\": \"%s\"", label, i,
		         Looks(tile) ? Read(tile + addr::kTileNameOffset) != 0 ? reinterpret_cast<const char*>(
		                                                                   Read(tile + addr::kTileNameOffset))
		                                                             : ""
		                     : "",
		         TileText(tile, kTraitUser3));
	}
}

void LogCounts(const char* when, const Bench& b) {
	for (UInt32 i = 0; i < b.count; ++i) {
		OBVR_LOG("Alchemy probe: %s, ingredient %08X x%u in the pack", when, FormIdOfForm(b.ingredients[i]),
		         PlayerItemCount(reinterpret_cast<UInt8*>(b.ingredients[i])));
	}
}

void MakePotion(UInt32 menu, const Bench& b) {
	LogCounts("before Create", b);
	const UInt32 made = alchemy_menu::CreatePotion(menu);
	LogCounts("after Create", b);
	OBVR_LOG("Alchemy probe: Create made %08X, x%u in the pack", FormIdOfForm(made),
	         PlayerItemCount(reinterpret_cast<UInt8*>(made)));
}

double Microseconds(const LARGE_INTEGER& from, const LARGE_INTEGER& to) {
	LARGE_INTEGER f;
	QueryPerformanceFrequency(&f);
	return static_cast<double>(to.QuadPart - from.QuadPart) * 1.0e6 / static_cast<double>(f.QuadPart);
}

void LogRestore(const InterfaceState& before) {
	const InterfaceState after = ReadInterface();
	LogInterface("after the take-down", after);
	OBVR_LOG("Alchemy probe: the take-down left differences %03X", alchemy::InterfaceDifferences(before, after));
	RestoreInterface(before);
	const InterfaceState restored = ReadInterface();
	LogInterface("restored", restored);
	OBVR_LOG("Alchemy probe: after the restore, differences %03X", alchemy::InterfaceDifferences(before, restored));
}

void RunUnseenMenu(bool create) {
	Bench b;
	if (!GatherBench(b, true)) {
		OBVR_LOG("Alchemy probe: no mortar within reach or no ingredient in the pack - nothing made");
		return;
	}
	const InterfaceState before = ReadInterface();
	LastBefore() = before;
	LogInterface("before", before);
	const alchemy::UnseenVerdict verdict = alchemy::UnseenMenuAllowed(before, true, b.count);
	if (verdict != alchemy::UnseenVerdict::Go) {
		OBVR_LOG("Alchemy probe: the unseen menu refused (verdict %u)", static_cast<UInt32>(verdict));
		return;
	}
	LARGE_INTEGER t0, t1, t2;
	QueryPerformanceCounter(&t0);
	UnseenMenu made = MakeUnseen(b.mortar);
	const UInt32 menu = made.menu;
	if (menu == 0) {
		return;
	}
	LogInterface("with the menu made", ReadInterface());
	FillIngredients(menu, b.ingredients, b.count);
	QueryPerformanceCounter(&t1);
	LogMenuPotion(menu, create ? "to make" : "predicted");
	const float button = CreateButtonState(menu);
	if (create && alchemy::CreateAllowed(button)) {
		MakePotion(menu, b);
	} else if (create) {
		OBVR_LOG("Alchemy probe: no effect shared - Create not pressed (the game's button is off)");
		LogCounts("not made", b);
	}
	QueryPerformanceCounter(&t2);
	TakeDown(made);
	LARGE_INTEGER t3;
	QueryPerformanceCounter(&t3);
	OBVR_LOG("Alchemy probe: made and filled in %.0f us, %s %.0f us, taken down in %.0f us", Microseconds(t0, t1),
	         create ? "read and made" : "read", Microseconds(t1, t2), Microseconds(t2, t3));
	LogRestore(before);
}

void ReadOpenMenu() {
	const UInt32 menu = OpenAlchemyMenu();
	if (menu == 0) {
		OBVR_LOG("Alchemy probe: no alchemy menu open");
		return;
	}
	Bench b;
	GatherBench(b, false);
	UInt32 apparatus[4] = {};
	for (UInt32 i = 0; i < 4; ++i) {
		const UInt32 change = Read(menu + kMenuMortar + i * 4);
		apparatus[i] = Looks(change) ? FormIdOfForm(Read(change + 0x08)) : 0;
	}
	OBVR_LOG("Alchemy probe: the open menu's mortar %08X, alembic %08X, calcinator %08X, retort %08X", apparatus[0],
	         apparatus[1], apparatus[2], apparatus[3]);
	LogInterface("with the open menu", ReadInterface());
	FillIngredients(menu, b.ingredients, b.count);
	LogMenuPotion(menu, "open menu");
}

}  // namespace

void ProbeAlchemyAtMark(const char* mark) {
	if (!GetConfig().alchemyProbe || !test::HandScriptMarkedThisFrame()) {
		return;
	}
	const alchemy::ProbeAction action = alchemy::ActionOfMark(mark);
	if (action == alchemy::ProbeAction::None) {
		return;
	}
	if (!EntriesAsRead()) {
		return;
	}
	switch (action) {
	case alchemy::ProbeAction::Tree:
		LogApparatusTrees();
		break;
	case alchemy::ProbeAction::Predict:
		RunUnseenMenu(false);
		break;
	case alchemy::ProbeAction::Create:
		RunUnseenMenu(true);
		break;
	case alchemy::ProbeAction::ReadOpenMenu:
		ReadOpenMenu();
		break;
	case alchemy::ProbeAction::After: {
		const InterfaceState now = ReadInterface();
		LogInterface("now", now);
		OBVR_LOG("Alchemy probe: against before the last probe, differences %03X",
		         alchemy::InterfaceDifferences(LastBefore(), now));
		break;
	}
	default:
		break;
	}
}

}  // namespace obvr::game
