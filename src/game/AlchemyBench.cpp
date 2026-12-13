#include "game/AlchemyBench.h"

#include <windows.h>

#include <cstdio>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/MathFns.h"
#include "core/Memory.h"
#include "game/AlchemyBenchLogic.h"
#include "game/AlchemyBenchScene.h"
#include "game/AlchemyBenchWorld.h"
#include "game/AlchemyUnseenMenu.h"
#include "game/FirstPersonHide.h"
#include "game/GameAddresses.h"
#include "game/GameLoadCount.h"
#include "game/GameSound.h"
#include "game/GrabPhysics.h"
#include "game/KeptOnBody.h"
#include "game/MeleeHits.h"
#include "game/NearbyItems.h"
#include "game/PlayerTeleport.h"
#include "game/TakeItem.h"
#include "vr/AlchemyGrind.h"

namespace obvr::game {
namespace {

using alchemy::BenchInput;
using alchemy::BenchRecord;
using alchemy::BenchVerdict;
using alchemy::MakeAnswer;
using alchemy_scene::BenchModel;

// Reach and the rest (spec "States and transitions"; G until the headset).
// A mortar this near the eyes is a bench. The spec's 150 cm left a mortar on
// the floor at a standing player's feet out (1.66 m from the eyes, the
// harness 2026-12-03, 20261203-124427-slot2): 2 m (G).
constexpr float kReachMetres = 2.0f;
constexpr float kBlackWaitSeconds = 3.0f;  // after a load, the fade's black awaited this long (G)
constexpr float kWarmMetres = 4.0f;   // mortars this near are found, and the unseen menu warmed (G)
constexpr float kScanSeconds = 1.0f;  // the cell walked for mortars once a second
constexpr float kPestleReachMetres = 0.10f;
constexpr float kBottleReachMetres = 0.10f;
constexpr float kMissingCheckSeconds = 1.0f;
constexpr float kGrindBuzzSeconds = 0.1f;
// Oblivion.esm's sounds (its SOUN records, read 2026-12-03): ITMIngredientDown
// "fx\itm\itm_ingredient_down.wav"; COrganicSmall, the organic collisions.
constexpr UInt32 kSoundIngredientDown = 0x00089772;
constexpr UInt32 kSoundGrindStroke = 0x00097C61;

struct Bench {
	BenchRecord record;
	alchemy::BenchSettings settings;
	vr::GrindState grind;
	vr::LiftState lift[2];
	vr::LiftSettings liftSettings;
	vr::KeepOutSettings keepOut;
	alchemy_world::Candidates candidates;
	float scanIn = 0.0f;
	UInt32 cell = 0;
	BenchModel model;  // the bench in reach this frame (when haveModel)
	bool haveModel = false;
	UInt32 recordRef = 0;  // the record's mortar reference and its 3D when the content went in
	NiAVObject* recordRoot = nullptr;
	alchemy_world::Held held;
	bool gripWas[2] = {false, false};
	bool keptOut[2] = {false, false};  // vr::StepKeepOut's, per hand
	UInt32 stillBody = 0;              // the mortar's body while a hand is kept out
	int liftHand = 0;
	int bottleHand = 0;
	MakeAnswer answer = MakeAnswer::None;  // the make's answer, for the next frame's step
	UInt32 answerPotion = 0;
	bool warmed = false;
	float blackWait = 0.0f;  // seconds left after a load in which only the fade's black warms
	float missingIn = 0.0f;
	float buzzIn = 0.0f;
	UInt32 trace = 0;
	UInt32 frame = 0;
	UInt32 lines = 80;
	AlchemyBenchView view;
	vr::GrindVerdict grindVerdict;
	NiPoint3 tip = {0.0f, 0.0f, 0.0f};  // the tool's tip in the bowl, metres
	bool tipValid = false;
	UInt32 lastSeenRef = 0;  // the last bench in reach, for the log
	UInt32 lastForgotten = 0;  // a kind whose bowl was forgotten, for the log
	UInt32 loads = 0;          // GameLoadCount() as last seen
	// The harness's feed: the reference dropped from the pack, let go once its
	// 3D is attached (FeedForHarness), and whether a menu was up when it was fed.
	UInt32 feedRef = 0;
	NiPoint3 feedAt = {0.0f, 0.0f, 0.0f};
	float feedWaited = 0.0f;
	bool feedInMenu = false;
	// The bench's own cost per frame since the last mark (QueryPerformanceCounter
	// round the step): frames, the sum and the worst, apart for frames that made a
	// potion or warmed the menu (the game's own work, 4-60 ms).
	UInt32 costFrames = 0;
	double costSumUs = 0.0;
	double costWorstUs = 0.0;
	UInt32 heavyFrames = 0;
	double heavyWorstUs = 0.0;
	bool heavyNow = false;  // this frame called the game's menu
};

Bench& State() {
	static Bench b;
	return b;
}

bool Budget(Bench& b) {
	if (b.lines == 0) {
		return false;
	}
	--b.lines;
	return true;
}

float Metres(const NiPoint3& a, const NiPoint3& b, float upm) {
	return upm > 0.0f ? math::Sqrt((a - b).LengthSquared()) / upm : 1e9f;
}

bool BenchHere(const Bench& b) { return b.haveModel && b.record.bench == b.model.formId; }

int NearestHand(const AlchemyBenchFrame& f, const NiPoint3& at) {
	if (!f.hand[1].valid) {
		return 0;
	}
	if (!f.hand[0].valid) {
		return 1;
	}
	return (f.hand[0].pos - at).LengthSquared() <= (f.hand[1].pos - at).LengthSquared() ? 0 : 1;
}

void Buzz(AlchemyBenchOut& out, int hand, float amplitude, float seconds) {
	if (hand >= 0 && hand < 2 && amplitude > out.buzz[hand]) {
		out.buzz[hand] = amplitude;
		out.buzzSeconds[hand] = seconds;
	}
}

// The record forgotten said, each kind with its count in the pack (nothing lost).
void SayForgotten(Bench& b, const char* why) {
	if (Budget(b)) {
		OBVR_LOG("Alchemy bench: the bowl's record forgotten (%s) - %u ingredients stay in the pack", why,
		         b.record.count);
	}
	for (UInt32 i = 0; i < b.record.count; ++i) {
		b.lastForgotten = b.record.slots[i].form;
		if (Budget(b)) {
			OBVR_LOG("Alchemy bench: forgotten %08X - x%u in the pack", b.record.slots[i].form,
			         PlayerItemCount(reinterpret_cast<UInt8*>(alchemy_menu::LookupForm(b.record.slots[i].form))));
		}
	}
}

// Everything of the bench's out of the world, the record forgotten (its items
// are in the pack): the bench off, a load, a cell change.
void Forget(Bench& b, const char* why) {
	if (b.record.count > 0 || b.record.state == alchemy::BenchState::PotionReady || alchemy_scene::PestleHeld()) {
		SayForgotten(b, why);
	}
	alchemy_scene::DropAll();
	const UInt32 revision = b.record.revision + 1;
	b.record = BenchRecord{};
	b.record.revision = revision;
	b.grind = vr::GrindState{};
	b.lift[0] = b.lift[1] = vr::LiftState{};
	b.recordRef = 0;
	b.recordRoot = nullptr;
	b.answer = MakeAnswer::None;
	b.haveModel = false;
	b.model = BenchModel{};
	b.view = AlchemyBenchView{};
	b.view.revision = revision;
}

// ---- The hands: the pestle, the closed hand in the bowl, the bottle ----

void StepPestle(Bench& b, const AlchemyBenchFrame& f, const bool (&closedNow)[2]) {
	const AlchemyBenchHand& main = f.hand[0];
	if (alchemy_scene::PestleHeld()) {
		if (!main.grip || !main.valid || !b.haveModel) {
			alchemy_scene::PutPestleBack();
		}
		return;
	}
	if (!b.haveModel || b.model.tool != alchemy::GrindTool::Pestle || !closedNow[0] || main.busy || !main.valid ||
	    Metres(main.pos, alchemy_scene::PestleGripWorld(b.model), f.unitsPerMetre) > kPestleReachMetres) {
		return;
	}
	const char* why = "";
	if (alchemy_scene::TakePestle(b.model, why)) {
		return;
	}
	if (Budget(b)) {
		OBVR_LOG("Alchemy bench: the pestle not taken - %s", why);
	}
}

// The tool's tip this frame, in the bowl: the pestle's, or a closed hand's
// that closed in the bowl (a bowl without its own pestle). -1 for none.
int ToolTip(Bench& b, const AlchemyBenchFrame& f, vr::GrindInput& g) {
	g.tool = false;
	g.tipValid = false;
	if (alchemy_scene::PestleHeld()) {
		if (!f.hand[0].valid) {
			return -1;
		}
		// Held upright in the fist: its top along the controller's up (z), its
		// tip out under the little finger (G, the headset decides). The
		// first-person "Weapon" node was tried first and stood 25 cm from the
		// hand in Full VR (the drawn arms are the body's, 20261203-200700-slot2).
		static const NiMatrix33 kYOntoZ = [] {
			NiMatrix33 r{};
			r.data[0][0] = 1.0f;
			r.data[1][2] = -1.0f;
			r.data[2][1] = 1.0f;
			return r;
		}();
		NiPoint3 tip{};
		alchemy_scene::PlacePestle(b.model, f.hand[0].rot * kYOntoZ, f.hand[0].pos, tip);
		g.tool = true;
		g.tipValid = true;
		g.tip = alchemy_scene::ToBowl(b.model, tip, f.unitsPerMetre);
		return 0;
	}
	if (b.model.tool != alchemy::GrindTool::Fist) {
		return -1;
	}
	for (int i = 0; i < 2; ++i) {
		if (f.hand[i].grip && b.lift[i].closedInBowl) {
			g.tool = true;
			g.tipValid = f.hand[i].valid;
			g.tip = alchemy_scene::ToBowl(b.model, f.hand[i].pos, f.unitsPerMetre);
			return i;
		}
	}
	return -1;
}

void StepGrinding(Bench& b, const AlchemyBenchFrame& f, BenchInput& in, AlchemyBenchOut& out) {
	vr::GrindSettings gs;
	const float scale = b.model.root->worldTransform.scale;
	gs.floorMetres = alchemy::BowlFloorMetres(b.model.bowl, scale, f.unitsPerMetre);
	gs.innerRadiusMetres = alchemy::BowlInnerMetres(b.model.bowl, scale, f.unitsPerMetre);
	vr::GrindInput g;
	g.dt = f.dt;
	const int toolHand = ToolTip(b, f, g);
	b.grindVerdict = vr::StepGrind(b.grind, g, gs);
	b.tip = g.tip;
	b.tipValid = g.tipValid;
	const bool content = BenchHere(b) && b.record.count > 0;
	in.strokes = content ? b.grindVerdict.strokes : 0;
	b.buzzIn -= f.dt;
	if (in.strokes > 0 && toolHand >= 0) {
		Buzz(out, toolHand, 0.8f, 0.03f);
		PlaySoundFormAt(kSoundGrindStroke, b.model.ref, alchemy_scene::BowlTopWorld(b.model));
	} else if (content && b.grindVerdict.grinding && toolHand >= 0 && b.buzzIn <= 0.0f) {
		const float speed = b.grindVerdict.speed / 0.8f;
		Buzz(out, toolHand, 0.15f + 0.35f * (speed < 1.0f ? speed : 1.0f), 0.02f);
		b.buzzIn = kGrindBuzzSeconds;
	}
	// A closed hand in a bowl with content, lifted out without grinding, takes
	// the top one back (vr::StepLift); while closed in the bowl its grip is the
	// bench's, so the engine's grab does not take the mortar up.
	const bool closedNow[2] = {f.hand[0].grip && !b.gripWas[0], f.hand[1].grip && !b.gripWas[1]};
	for (int i = 0; i < 2; ++i) {
		const AlchemyBenchHand& h = f.hand[i];
		vr::LiftInput li;
		li.closed = h.grip && content && !(i == 0 && alchemy_scene::PestleHeld());
		li.closedNow = closedNow[i] && !h.busy;
		li.handValid = h.valid;
		li.hand = alchemy_scene::ToBowl(b.model, h.pos, f.unitsPerMetre);
		li.strokes = toolHand == i ? b.grindVerdict.strokes : 0;
		li.pathNow = b.grind.path;
		if (vr::StepLift(b.lift[i], li, gs.innerRadiusMetres, gs, b.liftSettings)) {
			in.liftOut = true;
			b.liftHand = i;
		}
		out.claim[i] = out.claim[i] || b.lift[i].closedInBowl;
	}
}

// The pack, read once a second and at a take: the kinds in the bowl still
// carried, and the waiting bottle's potion still there. A mod can take a made
// potion away - Ascension's failed brew does, about 5 s after the make
// (ascEvOnCreatePotion rolls it, ascCraftedPotionQuestSCRIPT runs RemoveItemNS
// on its first pass) - and the bench must not show or hand over a bottle the
// pack no longer holds.
void ReadPack(Bench& b, const AlchemyBenchFrame& f, BenchInput& in) {
	b.missingIn -= f.dt;
	const bool due = b.missingIn <= 0.0f && !f.menuUp;
	const bool waiting = b.record.state == alchemy::BenchState::PotionReady && b.record.potion != 0;
	if (due && b.record.count > 0) {
		in.missing = alchemy_world::MissingMask(b.record);
	}
	if (waiting && (due || in.bottleTaken)) {
		UInt8* const form = reinterpret_cast<UInt8*>(alchemy_menu::LookupForm(b.record.potion));
		in.potionGone = form == nullptr || PlayerItemCount(form) == 0;
		if (in.potionGone) {
			OBVR_LOG("Alchemy bench: the potion %08X is no longer in the pack (a mod took it - a failed brew?) - its "
			         "bottle goes, nothing to hand over",
			         b.record.potion);
		}
	}
	if (due && (b.record.count > 0 || waiting)) {
		b.missingIn = kMissingCheckSeconds;
	}
}

void StepBottleReach(Bench& b, const AlchemyBenchFrame& f, BenchInput& in, AlchemyBenchOut& out,
                     const bool (&closedNow)[2]) {
	NiPoint3 bottle{};
	if (b.record.state != alchemy::BenchState::PotionReady || !alchemy_scene::BottleWorld(bottle)) {
		return;
	}
	for (int i = 0; i < 2; ++i) {
		const AlchemyBenchHand& h = f.hand[i];
		if (closedNow[i] && !h.busy && h.valid && Metres(h.pos, bottle, f.unitsPerMetre) <= kBottleReachMetres) {
			in.bottleTaken = true;
			b.bottleHand = i;
			out.claim[i] = true;
			return;
		}
	}
}

void StepHands(Bench& b, const AlchemyBenchFrame& f, BenchInput& in, AlchemyBenchOut& out) {
	const bool closedNow[2] = {f.hand[0].grip && !b.gripWas[0], f.hand[1].grip && !b.gripWas[1]};
	if (!b.haveModel || f.menuUp) {
		alchemy_scene::PutPestleBack();
		b.lift[0] = b.lift[1] = vr::LiftState{};
		b.grind.anchored = false;
		b.tipValid = false;
	} else {
		StepPestle(b, f, closedNow);
		out.claim[0] = out.claim[0] || alchemy_scene::PestleHeld();
		StepGrinding(b, f, in, out);
		StepBottleReach(b, f, in, out, closedNow);
	}
	for (int i = 0; i < 2; ++i) {
		const AlchemyBenchHand& h = f.hand[i];
		b.keptOut[i] = b.haveModel && h.valid &&
		               vr::StepKeepOut(b.keptOut[i], alchemy_scene::ToBowl(b.model, h.pos, f.unitsPerMetre), b.keepOut);
	}
	b.stillBody = b.keptOut[0] || b.keptOut[1] ? RefBodyOf(b.model.ref) : 0;
	b.gripWas[0] = f.hand[0].grip;
	b.gripWas[1] = f.hand[1].grip;
}

// ---- The verdict carried out ----

void TakeIn(Bench& b, const AlchemyBenchFrame& f, UInt32 ref, const alchemy_world::Held& last, AlchemyBenchOut& out) {
	BenchRecord& r = b.record;
	const char* why = "";
	if (f.forgetTaken != nullptr) {
		f.forgetTaken(ref);
	}
	// The copy first, from the model the engine has loaded: then the take, in
	// the same call - the bowl shows it on the frame the world loses it.
	const bool shown = alchemy_scene::ShowSlot(b.model, r.count - 1, last.base, last.radius, why);
	UInt32 owner = 0;
	const TakeResult taken = shown ? TakeIntoInventoryQuietly(ref, &owner) : TakeResult::NotAnItem;
	if (!shown || taken != TakeResult::Taken) {
		alchemy::RemoveSlot(r, r.count - 1);
		++r.revision;
		r.state = alchemy::ContentState(r);
		alchemy_scene::SyncSlots(b.model, r);
		OBVR_LOG("Alchemy bench: %08X not taken into the bowl - %s", ref,
		         shown ? TakeResultName(taken) : why);
		return;
	}
	b.recordRef = b.model.ref;
	b.recordRoot = b.model.root;
	PlaySoundFormAt(kSoundIngredientDown, b.model.ref, alchemy_scene::BowlTopWorld(b.model));
	Buzz(out, NearestHand(f, alchemy_scene::BowlTopWorld(b.model)), 0.5f, 0.04f);
	if (Budget(b)) {
		OBVR_LOG("Alchemy bench: %08X (form %08X) let go over the bowl of %08X - into the pack quietly (%s), its "
		         "copy in the bowl; %u in it now",
		         ref, r.slots[r.count - 1].form, b.model.formId,
		         owner != 0 ? "owned: the game's activation decides any crime" : "no owner", r.count);
	}
}

void GiveIntoHand(Bench& b, const AlchemyBenchFrame& f, UInt32 formId, int hand, const char* what,
                  AlchemyBenchOut& out) {
	UInt8* const form = reinterpret_cast<UInt8*>(alchemy_menu::LookupForm(formId));
	// The pack's count before the drop: the engine's RemoveItem hands back no reference when it finds none
	// (InventoryChanges::RemoveItem), the grind run of 2026-12-05 21:02 dropped nothing once.
	const UInt32 inPack = form != nullptr ? PlayerItemCount(form) : 0;
	const UInt32 ref = form != nullptr && f.hand[hand].valid ? DropItemForm(form, f.hand[hand].pos) : 0;
	if (ref != 0) {
		out.dropIntoHand = ref;
		out.dropHand = hand;
	}
	if (Budget(b)) {
		OBVR_LOG("Alchemy bench: %s %08X %s the %s hand (%08X; the form %s, %u in the pack before, the hand %s)", what,
		         formId, ref != 0 ? "dropped from the pack into" : "NOT dropped into", hand == 0 ? "main" : "other", ref,
		         form != nullptr ? "found" : "NOT found", inPack, f.hand[hand].valid ? "tracked" : "NOT tracked");
	}
}

void Apply(Bench& b, const AlchemyBenchFrame& f, const BenchVerdict& v, UInt32 released,
           const alchemy_world::Held& last, AlchemyBenchOut& out) {
	if (v.forgotten) {
		alchemy_scene::DropSlots();
		if (Budget(b)) {
			OBVR_LOG("Alchemy bench: the bowl of %08X forgotten - another bowl started (its items are in the pack)",
			         v.forgottenBench);
		}
	}
	if (v.take) {
		TakeIn(b, f, released, last, out);
	}
	if (v.refuse) {
		out.doubleBuzz[NearestHand(f, alchemy_scene::BowlTopWorld(b.model))] = true;
		if (Budget(b)) {
			OBVR_LOG("Alchemy bench: %08X not into the bowl - %s; it drops as let go", released,
			         v.why == alchemy::BowlVerdict::Full        ? "the bowl holds four kinds"
			         : v.why == alchemy::BowlVerdict::AlreadyIn ? "that kind is in it already"
			                                                    : "not an ingredient");
		}
	}
	if (v.giveBack != 0) {
		GiveIntoHand(b, f, v.giveBack, b.liftHand, "taken back out:", out);
	}
	if (v.makeNow) {
		b.answer = alchemy_world::MakePotion(b.model.baseForm, b.record, b.answerPotion);
		b.heavyNow = true;
	}
	if (v.bottleGone) {
		alchemy_scene::DropBottle();
	}
	if (v.bottle != 0) {
		const char* why = "";
		const UInt32 potion = alchemy_menu::LookupForm(v.bottle);
		if (!alchemy_scene::ShowBottle(b.model, potion, why) && Budget(b)) {
			OBVR_LOG("Alchemy bench: the bottle of %08X not shown - %s (the potion is in the pack)", v.bottle, why);
		}
	}
	if (v.bottleToHand != 0) {
		GiveIntoHand(b, f, v.bottleToHand, b.bottleHand, "the bottle", out);
	}
}

// ---- The trace (harness evidence, [Debug] AlchemyBenchTrace) ----

// A world point in the hand script's frame: metres from the eyes, x right, y
// up, z back, about the camera's heading only (tools/hand-scripts: "right pos").
NiPoint3 InScriptFrame(const AlchemyBenchFrame& f, const NiPoint3& world) {
	NiPoint3 forward = f.eyesRot * NiPoint3{0.0f, 1.0f, 0.0f};
	forward.z = 0.0f;
	const float l = math::Sqrt(forward.LengthSquared());
	forward = l > 1e-4f ? forward * (1.0f / l) : NiPoint3{0.0f, 1.0f, 0.0f};
	const NiPoint3 right{forward.y, -forward.x, 0.0f};
	const NiPoint3 d = (world - f.eyes) * (f.unitsPerMetre > 0.0f ? 1.0f / f.unitsPerMetre : 0.0f);
	return NiPoint3{d.x * right.x + d.y * right.y, d.z, -(d.x * forward.x + d.y * forward.y)};
}

void SayAtMark(const Bench& b, const AlchemyBenchFrame& f) {
	if (b.lastForgotten != 0) {
		OBVR_LOG("Alchemy bench: at mark %s - %08X (of a bowl forgotten) x%u in the pack", f.mark, b.lastForgotten,
		         PlayerItemCount(reinterpret_cast<UInt8*>(alchemy_menu::LookupForm(b.lastForgotten))));
	}
	if (!b.haveModel) {
		const UInt32 ref = b.candidates.count > 0 ? b.candidates.refs[0] : 0;
		const auto* const node =
			ref != 0 ? reinterpret_cast<const NiAVObject*>(*reinterpret_cast<const UInt32*>(ref + addr::kRefNiNodeOffset))
			         : nullptr;
		const NiPoint3 at = node != nullptr ? InScriptFrame(f, node->worldTransform.pos) : NiPoint3{};
		OBVR_LOG("Alchemy bench: at mark %s - no bench in reach (%u mortars within %.0f m; the first's root at %.3f "
		         "%.3f %.3f in the hand script's frame)",
		         f.mark, b.candidates.count, static_cast<double>(kWarmMetres), static_cast<double>(at.x),
		         static_cast<double>(at.y), static_cast<double>(at.z));
		const UInt32 last = b.lastSeenRef;
		if (mem::LooksLikeObjectAddress(last)) {
			const UInt32 lastNode = *reinterpret_cast<const UInt32*>(last + addr::kRefNiNodeOffset);
			const NiPoint3 lastAt = mem::LooksLikeObjectAddress(lastNode)
			                            ? InScriptFrame(f, reinterpret_cast<const NiAVObject*>(lastNode)->worldTransform.pos)
			                            : NiPoint3{};
			OBVR_LOG("Alchemy bench: the last bench seen (%08X): flags %08X, 3D %08X at %.3f %.3f %.3f, its cell %08X, "
			         "the player's %08X",
			         *reinterpret_cast<const UInt32*>(last + addr::kFormIdOffset),
			         *reinterpret_cast<const UInt32*>(last + addr::kFormFlagsOffset), lastNode,
			         static_cast<double>(lastAt.x), static_cast<double>(lastAt.y), static_cast<double>(lastAt.z),
			         *reinterpret_cast<const UInt32*>(last + addr::kRefParentCellOffset), alchemy_world::PlayerCell());
		}
		return;
	}
	const NiPoint3 top = InScriptFrame(f, alchemy_scene::BowlTopWorld(b.model));
	const NiPoint3 grip = InScriptFrame(f, alchemy_scene::PestleGripWorld(b.model));
	const NiPoint3 main = InScriptFrame(f, f.hand[0].pos);
	OBVR_LOG("Alchemy bench: at mark %s - bench %08X (%s, %s), the bowl's top at %.3f %.3f %.3f in the hand script's "
	         "frame, the pestle's grip at %.3f %.3f %.3f, the main hand at %.3f %.3f %.3f; state %u, %u in the bowl, "
	         "ground %.3f, %u of the first kind in the pack",
	         f.mark, b.model.formId, b.model.path != nullptr ? b.model.path : "?",
	         b.model.tool == alchemy::GrindTool::Pestle ? "pestle" : "hand", static_cast<double>(top.x),
	         static_cast<double>(top.y), static_cast<double>(top.z), static_cast<double>(grip.x),
	         static_cast<double>(grip.y), static_cast<double>(grip.z), static_cast<double>(main.x),
	         static_cast<double>(main.y), static_cast<double>(main.z), static_cast<UInt32>(b.record.state),
	         b.record.count, static_cast<double>(alchemy::GroundShare(b.record)),
	         b.record.count > 0
	             ? PlayerItemCount(reinterpret_cast<UInt8*>(alchemy_menu::LookupForm(b.record.slots[0].form)))
	             : 0);
}

void Trace(Bench& b, const AlchemyBenchFrame& f) {
	if (f.mark != nullptr) {
		b.trace = f.traceFrames;
		SayAtMark(b, f);
		if (b.haveModel && alchemy::MarkStartsWith(f.mark, "alchemy-split")) {
			alchemy_scene::ProbeSplit(b.model);
		}
	}
	const bool here = BenchHere(b);
	const UInt32 shown = alchemy_scene::SlotsShown();
	// The copies and the record agree on every frame (the no-flicker rule): a
	// frame where they do not is said whatever the trace.
	if (here && shown != b.record.count && b.lines > 0) {
		--b.lines;
		OBVR_LOG("Alchemy bench: MISMATCH frame %u - %u in the record, %u copies shown", b.frame, b.record.count, shown);
	}
	if (b.trace == 0) {
		return;
	}
	--b.trace;
	NiPoint3 bottle{};
	const bool haveBottle = alchemy_scene::BottleWorld(bottle);
	const NiPoint3 bottleIn = haveBottle && b.haveModel ? alchemy_scene::ToBowl(b.model, bottle, f.unitsPerMetre) : NiPoint3{};
	OBVR_LOG("Alchemy bench trace: frame %u, bench %08X (%s), state %u, %u in the bowl, %u copies, ground %.3f, "
	         "revision %u, pestle %d, tip %d %.3f %.3f %.3f, in band %d, path %.3f, bottle %d at %.3f m, claims %d %d",
	         b.frame, b.haveModel ? b.model.formId : 0,
	         b.haveModel ? (b.model.tool == alchemy::GrindTool::Pestle ? "pestle" : "hand") : "none",
	         static_cast<UInt32>(b.record.state), b.record.count, shown, static_cast<double>(alchemy::GroundShare(b.record)),
	         b.record.revision, alchemy_scene::PestleHeld() ? 1 : 0, b.tipValid ? 1 : 0, static_cast<double>(b.tip.x),
	         static_cast<double>(b.tip.y), static_cast<double>(b.tip.z), b.grindVerdict.inBowl ? 1 : 0,
	         static_cast<double>(b.grind.path), haveBottle ? 1 : 0, static_cast<double>(bottleIn.z),
	         b.lift[0].closedInBowl ? 1 : 0, b.lift[1].closedInBowl ? 1 : 0);
	// Where the mortar and the hands are (the hand script's frame): what moved it.
	const NiPoint3 root = b.haveModel ? InScriptFrame(f, b.model.root->worldTransform.pos) : NiPoint3{};
	const NiPoint3 right = InScriptFrame(f, f.hand[0].pos);
	const NiPoint3 left = InScriptFrame(f, f.hand[1].pos);
	OBVR_LOG("Alchemy bench trace: frame %u, the mortar's root at %.3f %.3f %.3f, the main hand at %.3f %.3f %.3f, "
	         "the other at %.3f %.3f %.3f",
	         b.frame, static_cast<double>(root.x), static_cast<double>(root.y), static_cast<double>(root.z),
	         static_cast<double>(right.x), static_cast<double>(right.y), static_cast<double>(right.z),
	         static_cast<double>(left.x), static_cast<double>(left.y), static_cast<double>(left.z));
}

// ---- The frame ----

// The harness ([Debug] AlchemyBenchPlace, a mark "alchemy-feed-<form id>"):
// one of that kind dropped from the pack 10 cm over the bowl's mouth (the
// inventory grab's own drop, game::DropItemForm) and taken as let go there,
// still - the rest of its way (the bowl's rules, the take, the copy) is the
// real one. A scripted pull of a second thing lying beside the mortar took the
// mortar (20261203-131146-slot2), and a carrot dropped by the console landed
// 14.9 m off (20261203-200650-slot1); the hand's own release is proven by the
// first ingredient of each scenario.
// Let go only once its 3D is attached: the drop queues the model's load, and
// a reference taken into the pack in the frame it was dropped left the queue
// attaching to a reference no more (the crash in TES::IsCellLoaded from
// QueuedReference::Attach, 0x0043F8C0 from 0x0043B000, 20261203-201217-slot2).
void StartFeed(Bench& b, const AlchemyBenchFrame& f) {
	const UInt32 formId = alchemy::FeedFormOfMark(f.mark);
	UInt8* const form = reinterpret_cast<UInt8*>(alchemy_menu::LookupForm(formId));
	const NiTransform& w = b.model.root->worldTransform;
	b.feedAt = alchemy_scene::BowlTopWorld(b.model) + w.rot * NiPoint3{0.0f, 0.0f, 0.10f * f.unitsPerMetre};
	b.feedRef = form != nullptr && PlayerItemCount(form) > 0 ? DropItemForm(form, b.feedAt) : 0;
	b.feedWaited = 0.0f;
	b.feedInMenu = f.menuUp;
	if (b.feedRef == 0) {
		OBVR_LOG("Alchemy bench: fed - nothing: %08X not in the pack or not dropped", formId);
	}
}

// The fed reference once its 3D is attached (0 before, and after 3 s without).
UInt32 FeedForHarness(Bench& b, const AlchemyBenchFrame& f, alchemy_world::Held& last) {
	constexpr float kFeedWaitSeconds = 3.0f;
	const UInt32 ref = b.feedRef;
	NiPoint3 centre{};
	float radius = 0.0f;
	if (!RefWorldBound(ref, centre, radius)) {
		b.feedWaited += f.dt;
		if (b.feedWaited >= kFeedWaitSeconds) {
			OBVR_LOG("Alchemy bench: fed - %08X dropped, its 3D not attached after %.1f s: left where it lies", ref,
			         static_cast<double>(b.feedWaited));
			b.feedRef = 0;
		}
		return 0;
	}
	b.feedRef = 0;
	last = alchemy_world::Held{};
	last.ref = ref;
	last.base = RefBaseForm(ref);
	last.item = true;
	last.ingredient = RefBaseFormType(ref) == addr::kFormTypeIngredient;
	last.radius = radius > 0.0f ? radius : 5.0f;
	last.pos = b.feedAt;
	OBVR_LOG("Alchemy bench: fed - %08X (form %08X) dropped from the pack, its 3D attached after %.2f s, taken as let "
	         "go 10 cm over the bowl%s",
	         ref, alchemy_menu::FormIdOfForm(last.base), static_cast<double>(b.feedWaited),
	         b.feedInMenu ? " (fed under a menu)" : "");
	return ref;
}

void FindBench(Bench& b, const AlchemyBenchFrame& f, BenchInput& in) {
	const UInt32 cell = alchemy_world::PlayerCell();
	const bool cellChanged = cell != b.cell;
	b.cell = cell;
	b.scanIn -= f.dt;
	if (cellChanged || b.scanIn <= 0.0f) {
		alchemy_world::Scan(b.candidates, f.eyes, kWarmMetres, f.unitsPerMetre);
		b.scanIn = kScanSeconds;
	}
	b.haveModel = f.cameraValid &&
	              alchemy_world::FindInReach(b.candidates, f.eyes, kReachMetres, f.unitsPerMetre, b.model);
	in.inReach = b.haveModel ? b.model.formId : 0;
	b.lastSeenRef = b.haveModel ? b.model.ref : b.lastSeenRef;
	// A load can bring back the same reference and 3D with the saved state laid
	// over them (20261203-200043-slot1): the load itself ends the record.
	const UInt32 loads = GameLoadCount();
	const bool loaded = loads != b.loads;
	b.loads = loads;
	if (loaded && b.warmed) {
		OBVR_LOG("Alchemy bench: a game loaded (load %u) - the alchemy menu to be warmed again", loads);
	}
	b.warmed = b.warmed && !loaded;  // a load drops what the warm kept (WarmMenuNow)
	// The game's fade to black comes a few frames after the load; until it has
	// (or for kBlackWaitSeconds) a bench near does not warm: those frames show
	// the world (20261213-213344-slot2 warmed there, 0.1 s before the black).
	// A frame's dt counts at most 0.1 s: the first frames after a load carry the load's own seconds.
	const float waited = f.dt < 0.1f ? f.dt : 0.1f;
	b.blackWait = loaded ? kBlackWaitSeconds : (b.blackWait > waited ? b.blackWait - waited : 0.0f);
	b.feedRef = loaded ? 0 : b.feedRef;  // a fed reference does not outlive a load
	in.recordGone = b.record.bench != 0 &&
	                (cellChanged || loaded || !alchemy_world::StillTheSame(b.recordRef, b.record.bench, b.recordRoot));
	if (in.recordGone) {
		SayForgotten(b, loaded       ? "a game loaded"
		                : cellChanged ? "the cell changed"
		                              : "the mortar or its 3D is no more");
	}
}

void FeedView(Bench& b) {
	b.view = alchemy::ViewOf(b.record, b.haveModel ? b.model.formId : 0,
	                         b.haveModel ? alchemy_scene::BowlTopWorld(b.model) : NiPoint3{0.0f, 0.0f, 0.0f});
	if (!b.haveModel) {
		b.view.up = false;
	}
}

double Microseconds(LARGE_INTEGER from, LARGE_INTEGER to) {
	static const double perSecond = [] {
		LARGE_INTEGER q;
		QueryPerformanceFrequency(&q);
		return static_cast<double>(q.QuadPart);
	}();
	return static_cast<double>(to.QuadPart - from.QuadPart) * 1.0e6 / perSecond;
}

void SayCost(Bench& b, const char* mark) {
	OBVR_LOG("Alchemy bench: cost before mark %s - %u frames, mean %.1f us, worst %.1f us; %u frames with the game's "
	         "menu (a potion made or the menu warmed), worst %.0f us",
	         mark, b.costFrames, b.costFrames > 0 ? b.costSumUs / b.costFrames : 0.0, b.costWorstUs, b.heavyFrames,
	         b.heavyWorstUs);
	b.costFrames = 0;
	b.costSumUs = 0.0;
	b.costWorstUs = 0.0;
	b.heavyFrames = 0;
	b.heavyWorstUs = 0.0;
}

// LookupFormByID (xOBSE obse/GameAPI.cpp: 0x0046B250, cdecl, the form or null),
// as CampKill.cpp and GameSound.cpp call it.
constexpr UInt32 kLookupFormById = 0x0046B250;

// The apprentice mortar 0006E312 (spec, Probe 1), the warm's mortar with none
// near: any mortar does, the cost is the menu's. 0 when it cannot be found.
UInt32 ApprenticeMortar() {
	using LookupFn = UInt32(__cdecl*)(UInt32);
	const UInt32 form = reinterpret_cast<LookupFn>(kLookupFormById)(0x0006E312);
	return mem::LooksLikeObjectAddress(form) ? form : 0;
}

void StepBenchFrame(Bench& b, const AlchemyBenchFrame& f, AlchemyBenchOut& out, bool& heavy) {
	++b.frame;
	if (!f.inWorld || !f.enabled) {
		b.keptOut[0] = b.keptOut[1] = false;
		b.stillBody = 0;
		if (b.record.bench != 0 || b.haveModel || alchemy_scene::PestleHeld()) {
			Forget(b, f.inWorld ? "the bench switched off" : "out of the world: a load");
		}
		b.cell = 0;
		return;
	}
	if (f.placeAtMark && f.mark != nullptr && alchemy::MarkStartsWith(f.mark, "alchemy-place")) {
		alchemy_world::PlaceForHarness(f.eyes, f.eyesRot, 0.40f, 0.60f, f.unitsPerMetre);
	}
	BenchInput in;
	in.dt = f.dt;
	in.live = true;
	in.menuUp = f.menuUp;
	in.answer = b.answer;
	in.madePotion = b.answerPotion;
	b.answer = MakeAnswer::None;
	FindBench(b, f, in);
	alchemy_world::Held last = b.held;
	UInt32 released = alchemy_world::FollowHeld(b.held, b.haveModel ? b.model.ref : 0, f.dt, f.unitsPerMetre);
	if (b.haveModel && f.placeAtMark && f.mark != nullptr && alchemy::MarkStartsWith(f.mark, "alchemy-feed")) {
		StartFeed(b, f);
	}
	const bool fed = released == 0 && b.feedRef != 0 && b.haveModel;
	released = fed ? FeedForHarness(b, f, last) : released;
	const bool menuAtRelease = f.menuUp || (fed && b.feedInMenu);
	if (released != 0 && b.haveModel && released != b.model.ref && last.item && !menuAtRelease) {
		const NiPoint3 at = alchemy_scene::ToBowl(b.model, last.pos, f.unitsPerMetre);
		const float inner =
			alchemy::BowlInnerMetres(b.model.bowl, b.model.root->worldTransform.scale, f.unitsPerMetre);
		if (alchemy::OverMouth(at, inner, last.speed, alchemy::MouthSettings{})) {
			in.drop = alchemy_menu::FormIdOfForm(last.base);
			in.dropIsIngredient = last.ingredient;
		} else if (at.z < 0.5f && at.x * at.x + at.y * at.y < 0.09f && Budget(b)) {
			OBVR_LOG("Alchemy bench: %08X let go near the bowl, not over its mouth - at %.3f %.3f %.3f m from the rim's "
			         "middle (inner radius %.3f), %.2f m/s",
			         released, static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z),
			         static_cast<double>(inner), static_cast<double>(last.speed));
		}
	}
	StepHands(b, f, in, out);
	ReadPack(b, f, in);
	in.inCombat = PlayerInCombat();
	const BenchVerdict v = alchemy::StepBench(b.record, in, b.settings);
	if (v.forgotten || in.recordGone) {
		alchemy_scene::DropSlots();
	}
	Apply(b, f, v, released, last, out);
	if (BenchHere(b)) {
		alchemy_scene::SyncSlots(b.model, b.record);
		alchemy_scene::PlaceBottle(b.model, b.record.bottleSeconds, b.settings.bottleRiseSeconds, f.unitsPerMetre);
	} else if (b.record.bench == 0 && alchemy_scene::SlotsShown() > 0) {
		alchemy_scene::DropSlots();
	}
	const bool benchNear = b.candidates.count > 0;
	b.blackWait = f.viewBlack ? 0.0f : b.blackWait;
	if (alchemy::WarmMenuNow(b.warmed, benchNear && b.blackWait <= 0.0f, f.viewBlack, f.menuUp, f.loading, true)) {
		BenchModel nearest;
		const UInt32 mortar = benchNear && alchemy_scene::ReadBenchModel(b.candidates.refs[0], nearest)
		                          ? nearest.baseForm
		                          : ApprenticeMortar();
		if (mortar != 0) {
			OBVR_LOG("Alchemy bench: warming the game's alchemy menu %s",
			         f.viewBlack ? "while the view is black" : "on the way to a mortar");
			alchemy_world::WarmMenu(mortar);
			b.heavyNow = true;
		}
		b.warmed = true;  // tried once until the next load; a refusal is in the log
	}
	FeedView(b);
	Trace(b, f);
	heavy = b.heavyNow;
	b.heavyNow = false;
}

}  // namespace

const AlchemyBenchView& CurrentAlchemyBenchView() { return State().view; }

bool AlchemyBenchKeepsHandOut(int hand) { return hand >= 0 && hand < 2 && State().keptOut[hand]; }

UInt32 AlchemyBenchStillBody() { return State().stillBody; }

void StepAlchemyBench(const AlchemyBenchFrame& f, AlchemyBenchOut& out) {
	Bench& b = State();
	LARGE_INTEGER t0, t1;
	QueryPerformanceCounter(&t0);
	bool heavy = false;
	StepBenchFrame(b, f, out, heavy);
	QueryPerformanceCounter(&t1);
	const double us = Microseconds(t0, t1);
	if (heavy) {
		++b.heavyFrames;
		b.heavyWorstUs = us > b.heavyWorstUs ? us : b.heavyWorstUs;
	} else {
		++b.costFrames;
		b.costSumUs += us;
		b.costWorstUs = us > b.costWorstUs ? us : b.costWorstUs;
	}
	if (f.mark != nullptr && f.enabled) {
		SayCost(b, f.mark);
	}
}

}  // namespace obvr::game
