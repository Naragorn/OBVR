#include "ui/AlchemyCardSource.h"

#include <windows.h>

#include <cstring>

#include "core/AddressSpace.h"
#include "core/Config.h"
#include "core/MathFns.h"
#include "core/Memory.h"
#include "game/AlchemyPredict.h"
#include "game/AlchemyProbeLogic.h"
#include "game/GameAddresses.h"
#include "game/GameTypes.h"
#include "game/ItemIcons.h"
#include "ui/AlchemyCardLogic.h"

namespace obvr::ui::alchemy_card {
namespace {

constexpr UInt8 kFormTypeApparatus = 0x13;
constexpr UInt32 kAppaTypeOffset = 0x78;     // TESObjectAPPA data.eType: 0 the mortar
constexpr float kStandInReachUnits = 210.0f;  // 3 m
// The bowl's top in the mortar model's own space (Probe 1, the five vanilla
// NIFs: the bowl's axis at x -0.43, its rim at z 2.37).
constexpr NiPoint3 kBowlTopLocal{-0.43f, 0.0f, 2.37f};

bool Looks(UInt32 a) { return mem::LooksLikeObjectAddress(a); }
UInt32 Read(UInt32 a) { return *reinterpret_cast<const UInt32*>(a); }

UInt32 LookupForm(UInt32 id) {
	using LookupFn = UInt32(__cdecl*)(UInt32);
	return id != 0 ? reinterpret_cast<LookupFn>(0x0046B250)(id) : 0;
}

const NiAVObject* NodeOf(UInt32 ref) {
	const UInt32 node = Looks(ref) ? Read(ref + addr::kRefNiNodeOffset) : 0;
	return Looks(node) ? reinterpret_cast<const NiAVObject*>(node) : nullptr;
}

NiPoint3 BowlTopOf(const NiAVObject* node) {
	const NiTransform& t = node->worldTransform;
	return t.pos + (t.rot * kBowlTopLocal) * t.scale;
}

// The nearest mortar reference of the player's cell within reach (the
// probe's cell walk, game/AlchemyProbe.cpp), 0 without one.
UInt32 NearestMortar() {
	const UInt32 player = Read(addr::kPlayerPointer);
	const NiAVObject* const me = NodeOf(player);
	const UInt32 cell = Looks(player) ? Read(player + 0x40) : 0;
	if (me == nullptr || !Looks(cell)) {
		return 0;
	}
	UInt32 best = 0;
	float bestDistance = kStandInReachUnits;
	UInt32 entry = cell + 0x48;
	for (UInt32 walked = 0; entry != 0 && walked < 8192; ++walked) {
		const UInt32 ref = Read(entry);
		const UInt32 next = Read(entry + 4);
		entry = Looks(next) ? next : 0;
		const UInt32 base = Looks(ref) ? Read(ref + addr::kRefBaseFormOffset) : 0;
		const NiAVObject* const node = Looks(base) ? NodeOf(ref) : nullptr;
		if (node == nullptr || (Read(ref + 0x08) & (0x20 | 0x800)) != 0 ||
		    *reinterpret_cast<const UInt8*>(base + 0x04) != kFormTypeApparatus ||
		    *reinterpret_cast<const UInt8*>(base + kAppaTypeOffset) != 0) {
			continue;
		}
		const NiPoint3 d = node->worldTransform.pos - me->worldTransform.pos;
		const float distance = math::Sqrt(d.LengthSquared());
		if (distance <= bestDistance) {
			bestDistance = distance;
			best = ref;
		}
	}
	return best;
}

struct StandIn {
	game::AlchemyBenchView view;
	float sinceSearch = 1.0f;
	char ids[sizeof(Config::alchemyCardTest)] = {};
	UInt32 mortar = 0;
};

StandIn& TheStandIn() {
	static StandIn s;
	return s;
}

const game::AlchemyBenchView& StepStandIn(float seconds) {
	StandIn& s = TheStandIn();
	const char* const text = GetConfig().alchemyCardTest;
	s.sinceSearch += seconds > 0.0f ? seconds : 0.0f;
	const bool idsChanged = std::strcmp(text, s.ids) != 0;
	if (s.sinceSearch >= 1.0f || idsChanged) {
		s.sinceSearch = 0.0f;
		const UInt32 mortar = text[0] != '\0' ? NearestMortar() : 0;
		if (mortar != s.mortar || idsChanged) {
			std::memcpy(s.ids, text, sizeof(s.ids));
			s.mortar = mortar;
			UInt32 ids[4] = {};
			const UInt32 count = game::alchemy::ParseFormIds(text, ids, 4);
			s.view.count = static_cast<UInt8>(count);
			for (UInt32 i = 0; i < 4; ++i) {
				s.view.ingredientForms[i] = ids[i];
			}
			s.view.benchRef = Looks(mortar) ? Read(mortar + addr::kFormIdOffset) : 0;
			s.view.state = static_cast<UInt8>(count > 0 ? game::AlchemyBenchViewState::Filled
			                                            : game::AlchemyBenchViewState::Empty);
			++s.view.revision;
		}
	}
	const NiAVObject* const node = NodeOf(s.mortar);
	s.view.up = node != nullptr && s.view.benchRef != 0;
	if (s.view.up) {
		s.view.bowlTop = BowlTopOf(node);
	}
	return s.view;
}

double Since(const LARGE_INTEGER& from) {
	LARGE_INTEGER now;
	LARGE_INTEGER f;
	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&f);
	return static_cast<double>(now.QuadPart - from.QuadPart) * 1.0e6 / static_cast<double>(f.QuadPart);
}

}  // namespace

const game::AlchemyBenchView& SourceView(float seconds) {
	const game::AlchemyBenchView& bench = game::CurrentAlchemyBenchView();
	if (bench.up || GetConfig().alchemyCardTest[0] == '\0') {
		return bench;
	}
	return StepStandIn(seconds);
}

bool BuildCardView(const game::AlchemyBenchView& bench, AlchemyCardView& view, double& predictMicroseconds,
                   double& iconMicroseconds) {
	LARGE_INTEGER start;
	QueryPerformanceCounter(&start);
	const UInt32 ref = LookupForm(bench.benchRef);
	const UInt32 base = Looks(ref) ? Read(ref + addr::kRefBaseFormOffset) : 0;
	const UInt32 mortarId = Looks(base) ? Read(base + addr::kFormIdOffset) : 0;
	static game::alchemy::PotionText s_potion;  // 2 KB: kept off the stack, filled on a change only
	const UInt32 count = bench.count < 4 ? bench.count : 4;
	if (mortarId == 0 ||
	    !game::alchemy::PredictBowl(bench.ingredientForms, count, mortarId, 0, 0, 0, s_potion)) {
		predictMicroseconds = Since(start);
		iconMicroseconds = 0.0;
		return false;
	}
	CardWordsFor(s_potion, count, view);
	view.groundSteps = GroundSteps(bench.groundShare);
	predictMicroseconds = Since(start);
	QueryPerformanceCounter(&start);
	for (UInt32 k = 0; k < kAlchemyCardLines; ++k) {
		const render::Pixel* const icon = k < view.lines ? game::ItemIcon(s_potion.icon[k]) : nullptr;
		view.hasIcon[k] = icon != nullptr;
		if (icon != nullptr) {
			ShrinkIcon(icon, view.icon[k]);
		}
	}
	iconMicroseconds = Since(start);
	return true;
}

}  // namespace obvr::ui::alchemy_card
