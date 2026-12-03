#include "game/AlchemyBenchWorld.h"

#include <windows.h>

#include <cstdio>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/MathFns.h"
#include "core/Memory.h"
#include "game/AlchemyPredict.h"
#include "game/AlchemyUnseenMenu.h"
#include "game/ConsoleLine.h"
#include "game/GameAddresses.h"
#include "game/KeptOnBody.h"
#include "game/NearbyItems.h"
#include "game/PlayerAim.h"
#include "game/TakeItem.h"

namespace obvr::game::alchemy_world {
namespace {

constexpr UInt32 kAppaTypeOffset = 0x78;  // TESObjectAPPA::data.eType, 0 the mortar (TESObjectAPPA.h)
constexpr UInt8 kFormTypeApparatus = 0x13;
constexpr UInt32 kRefFlagsDisabledOrDeleted = 0x20 | 0x800;
constexpr UInt32 kCellObjectList = 0x48;  // the cell's object list (game/AlchemyProbe.cpp walks it so)
constexpr UInt32 kCellWalkLimit = 8192;

bool Looks(UInt32 a) { return mem::LooksLikeObjectAddress(a); }
UInt32 Read(UInt32 a) { return *reinterpret_cast<const UInt32*>(a); }

float Metres(const NiPoint3& a, const NiPoint3& b, float upm) {
	return upm > 0.0f ? math::Sqrt((a - b).LengthSquared()) / upm : 1e9f;
}

double Microseconds(const LARGE_INTEGER& from, const LARGE_INTEGER& to) {
	LARGE_INTEGER f;
	QueryPerformanceFrequency(&f);
	return static_cast<double>(to.QuadPart - from.QuadPart) * 1.0e6 / static_cast<double>(f.QuadPart);
}

}  // namespace

UInt32 PlayerCell() {
	const UInt32 player = Read(addr::kPlayerPointer);
	return Looks(player) ? Read(player + addr::kRefParentCellOffset) : 0;
}

bool IsMortarRef(UInt32 ref) {
	if (!Looks(ref) || (Read(ref + addr::kFormFlagsOffset) & kRefFlagsDisabledOrDeleted) != 0) {
		return false;
	}
	const UInt32 base = Read(ref + addr::kRefBaseFormOffset);
	return Looks(base) && *reinterpret_cast<const UInt8*>(base + 0x04) == kFormTypeApparatus &&
	       *reinterpret_cast<const UInt8*>(base + kAppaTypeOffset) == 0 && Looks(Read(ref + addr::kRefNiNodeOffset));
}

void Scan(Candidates& c, const NiPoint3& eyes, float metres, float unitsPerMetre) {
	c.count = 0;
	const UInt32 cell = PlayerCell();
	if (!Looks(cell)) {
		return;
	}
	UInt32 entry = cell + kCellObjectList;
	for (UInt32 walked = 0; entry != 0 && walked < kCellWalkLimit && c.count < kMaxCandidates; ++walked) {
		const UInt32 ref = Read(entry);
		const UInt32 next = Read(entry + 4);
		entry = Looks(next) ? next : 0;
		if (!IsMortarRef(ref)) {
			continue;
		}
		const auto* const node = reinterpret_cast<const NiAVObject*>(Read(ref + addr::kRefNiNodeOffset));
		if (Metres(node->worldTransform.pos, eyes, unitsPerMetre) <= metres) {
			c.refs[c.count++] = ref;
		}
	}
}

bool FindInReach(const Candidates& c, const NiPoint3& eyes, float metres, float unitsPerMetre,
                 alchemy_scene::BenchModel& out) {
	float best = metres;
	UInt32 bestRef = 0;
	const UInt32 grabbed = GrabbedRef();
	for (UInt32 i = 0; i <= c.count; ++i) {
		const UInt32 ref = i < c.count ? c.refs[i] : grabbed;
		if (!IsMortarRef(ref)) {
			continue;
		}
		const auto* const node = reinterpret_cast<const NiAVObject*>(Read(ref + addr::kRefNiNodeOffset));
		const float d = ref == grabbed ? 0.0f : Metres(node->worldTransform.pos, eyes, unitsPerMetre);
		if (d <= best) {
			best = d;
			bestRef = ref;
		}
	}
	if (bestRef == 0) {
		return false;
	}
	// The model read again only when it is another mortar or its 3D was made anew.
	if (out.ref == bestRef && out.root == reinterpret_cast<NiAVObject*>(Read(bestRef + addr::kRefNiNodeOffset))) {
		return true;
	}
	alchemy_scene::BenchModel m;
	if (!alchemy_scene::ReadBenchModel(bestRef, m)) {
		return false;
	}
	out = m;
	return true;
}

bool StillTheSame(UInt32 ref, UInt32 formId, const NiAVObject* root) {
	return IsMortarRef(ref) && Read(ref + addr::kFormIdOffset) == formId &&
	       reinterpret_cast<const NiAVObject*>(Read(ref + addr::kRefNiNodeOffset)) == root;
}

UInt32 FollowHeld(Held& held, UInt32 ignore, float dt, float unitsPerMetre) {
	const UInt32 now = GrabbedRef();
	const Held last = held;
	held = Held{};
	if (now != 0 && now != ignore) {
		NiPoint3 centre{};
		float radius = 0.0f;
		held.ref = now;
		held.base = RefBaseForm(now);
		held.item = RefIsItem(now, nullptr);
		held.ingredient = RefBaseFormType(now) == addr::kFormTypeIngredient;
		if (RefWorldBound(now, centre, radius)) {
			held.pos = centre;
			held.radius = radius;
		}
		held.speed = last.ref == now && dt > 0.0f ? Metres(held.pos, last.pos, unitsPerMetre) / dt : 0.0f;
	}
	return last.ref != 0 && last.ref != now ? last.ref : 0;
}

UInt32 MissingMask(const alchemy::BenchRecord& r) {
	UInt32 mask = 0;
	for (UInt32 i = 0; i < r.count; ++i) {
		const UInt32 form = alchemy_menu::LookupForm(r.slots[i].form);
		if (!Looks(form) || PlayerItemCount(reinterpret_cast<UInt8*>(form)) == 0) {
			mask |= 1u << i;
		}
	}
	return mask;
}

alchemy::MakeAnswer MakePotion(UInt32 mortarBase, const alchemy::BenchRecord& r, UInt32& potionId) {
	potionId = 0;
	if (!alchemy_menu::EntriesAsRead()) {
		return alchemy::MakeAnswer::Refused;
	}
	const alchemy::InterfaceState before = alchemy_menu::ReadInterface();
	const alchemy::UnseenVerdict verdict = alchemy::UnseenMenuAllowed(before, mortarBase != 0, r.count);
	if (verdict != alchemy::UnseenVerdict::Go) {
		OBVR_LOG("Alchemy bench: the potion not made now - the unseen menu refused (verdict %u)",
		         static_cast<UInt32>(verdict));
		return alchemy::MakeAnswer::Refused;
	}
	UInt32 forms[alchemy::kBowlSlots] = {};
	for (UInt32 i = 0; i < r.count; ++i) {
		forms[i] = alchemy_menu::LookupForm(r.slots[i].form);
	}
	LARGE_INTEGER t0, t1, t2;
	QueryPerformanceCounter(&t0);
	alchemy_menu::UnseenMenu menu = alchemy_menu::MakeUnseen(mortarBase);
	if (menu.menu == 0) {
		return alchemy::MakeAnswer::Refused;
	}
	alchemy_menu::FillIngredients(menu.menu, forms, r.count);
	// The card's prediction against the game's own menu, the slots in the
	// bowl's order (the effects' order follows it): a line when they differ.
	alchemy::CheckMenuAgainstPrediction(menu.menu, "create");
	const char* const name = alchemy_menu::TileText(Read(menu.menu + alchemy_menu::kMenuNameText), 0x0FDE);
	char named[64];
	std::snprintf(named, sizeof(named), "%s", name);
	const bool shared = alchemy::CreateAllowed(alchemy_menu::CreateButtonState(menu.menu));
	QueryPerformanceCounter(&t1);
	const UInt32 potion = shared ? alchemy_menu::CreatePotion(menu.menu) : 0;
	QueryPerformanceCounter(&t2);
	alchemy_menu::TakeDown(menu);
	alchemy_menu::RestoreInterface(before);
	const UInt32 left = alchemy::InterfaceDifferences(before, alchemy_menu::ReadInterface());
	potionId = alchemy_menu::FormIdOfForm(potion);
	LARGE_INTEGER t3;
	QueryPerformanceCounter(&t3);
	OBVR_LOG("Alchemy bench: %s \"%s\" of %u ingredients through the game's menu (made and filled %.0f us, %s %.0f "
	         "us, all %.0f us), the interface after %03X, %u of the potion in the pack",
	         shared ? "made" : "nothing shared, nothing made -", named, r.count, Microseconds(t0, t1),
	         shared ? "Create" : "read", Microseconds(t1, t2), Microseconds(t0, t3), left,
	         potion != 0 ? PlayerItemCount(reinterpret_cast<UInt8*>(potion)) : 0);
	if (!shared) {
		return alchemy::MakeAnswer::NothingShared;
	}
	return potionId != 0 ? alchemy::MakeAnswer::Made : alchemy::MakeAnswer::Refused;
}

bool WarmMenu(UInt32 mortarBase) {
	if (!alchemy_menu::EntriesAsRead()) {
		return false;
	}
	const alchemy::InterfaceState before = alchemy_menu::ReadInterface();
	if (alchemy::UnseenMenuAllowed(before, mortarBase != 0, 1) != alchemy::UnseenVerdict::Go) {
		return false;
	}
	LARGE_INTEGER t0, t1;
	QueryPerformanceCounter(&t0);
	alchemy_menu::UnseenMenu menu = alchemy_menu::MakeUnseen(mortarBase);
	const bool made = menu.menu != 0;
	alchemy_menu::TakeDown(menu);
	alchemy_menu::RestoreInterface(before);
	QueryPerformanceCounter(&t1);
	OBVR_LOG("Alchemy bench: the game's alchemy menu warmed (made unseen and taken down, %s) in %.0f us, the "
	         "interface after %03X",
	         made ? "made" : "NOT made", Microseconds(t0, t1),
	         alchemy::InterfaceDifferences(before, alchemy_menu::ReadInterface()));
	return made;
}

bool PlaceForHarness(const NiPoint3& eyes, const NiMatrix33& eyesRot, float forwardMetres, float rightMetres,
                     float unitsPerMetre) {
	Candidates c;
	Scan(c, eyes, 6.0f, unitsPerMetre);
	NiPoint3 feet{};
	if (c.count == 0 || !PlayerWorldPosition(feet)) {
		OBVR_LOG("Alchemy bench: placed - nothing: no mortar within 6 m");
		return false;
	}
	NiPoint3 forward = eyesRot * NiPoint3{0.0f, 1.0f, 0.0f};
	forward.z = 0.0f;
	const float l = math::Sqrt(forward.LengthSquared());
	forward = l > 1e-4f ? forward * (1.0f / l) : NiPoint3{0.0f, 1.0f, 0.0f};
	const NiPoint3 right{forward.y, -forward.x, 0.0f};
	const NiPoint3 at = eyes + forward * (forwardMetres * unitsPerMetre) + right * (rightMetres * unitsPerMetre);
	const UInt32 id = Read(c.refs[0] + addr::kFormIdOffset);
	char line[96];
	const char* const axes[3] = {"x", "y", "z"};
	const float values[3] = {at.x, at.y, feet.z + 6.0f};
	// The console's answer is no proof either way (additem answers 0 and
	// works); the mortar's place at the next mark is.
	for (UInt32 i = 0; i < 3; ++i) {
		std::snprintf(line, sizeof(line), "%08X.setpos %s %.1f", id, axes[i], static_cast<double>(values[i]));
		RunConsoleLineNow(line);
	}
	for (UInt32 i = 0; i < 2; ++i) {
		std::snprintf(line, sizeof(line), "%08X.setangle %s 0", id, axes[i]);
		RunConsoleLineNow(line);
	}
	OBVR_LOG("Alchemy bench: placed - the mortar %08X set at %.1f %.1f %.1f (%.2f m before the eyes, %.2f m right, on "
	         "the floor at %.1f)",
	         id, static_cast<double>(values[0]), static_cast<double>(values[1]), static_cast<double>(values[2]),
	         static_cast<double>(forwardMetres), static_cast<double>(rightMetres), static_cast<double>(feet.z));
	return true;
}

UInt32 NearestLooseIngredient(const NiPoint3& eyes, float metres, float unitsPerMetre) {
	const UInt32 cell = PlayerCell();
	UInt32 entry = Looks(cell) ? cell + kCellObjectList : 0;
	UInt32 best = 0;
	float bestMetres = metres;
	for (UInt32 walked = 0; entry != 0 && walked < kCellWalkLimit; ++walked) {
		const UInt32 ref = Read(entry);
		const UInt32 next = Read(entry + 4);
		entry = Looks(next) ? next : 0;
		if (!Looks(ref) || (Read(ref + addr::kFormFlagsOffset) & kRefFlagsDisabledOrDeleted) != 0 ||
		    RefBaseFormType(ref) != addr::kFormTypeIngredient || !Looks(Read(ref + addr::kRefNiNodeOffset))) {
			continue;
		}
		const auto* const node = reinterpret_cast<const NiAVObject*>(Read(ref + addr::kRefNiNodeOffset));
		const float d = Metres(node->worldTransform.pos, eyes, unitsPerMetre);
		if (d <= bestMetres) {
			bestMetres = d;
			best = ref;
		}
	}
	return best;
}

}  // namespace obvr::game::alchemy_world
