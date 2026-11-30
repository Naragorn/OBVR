// Checks the weapon slot the body's frame is decided from
// (camera/hands/EquippedForBody.h), frame by frame in CameraHook.cpp's order:
// the render (BeforeFirstScenePass: the game's sheath's side, vr::SheathMirrorFor,
// and each hip's copy, game::KeptShownAt), then Present (the hands' step reads
// the slot, then a reach at a place may equip that place's weapon - the engine
// hangs its model at once). Against the engine's slot as each frame is drawn:
// no frame with a sword shown twice, at the other hip, or nowhere
// (docs/flicker-inventory.md SCAN-5; Nadi's OBVR.log of 2026-11-29, frames
// 4680 and 5024, and of 2026-11-28, frame 21251).

#include <cstdio>

#include "camera/hands/EquippedForBody.h"
#include "game/HolsterSlotRecord.h"
#include "game/KeptOnBodyLogic.h"
#include "vr/SheathMirror.h"

using namespace obvr;
using obvr::camera::hands::EquippedForBodyFrame;
using obvr::camera::hands::EquippedView;
using obvr::camera::hands::EquippedViewOf;
using vr::HolsterSlot;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// The engine's forms stand in as addresses of these; the places keep base ids.
UInt8 g_elvenForm = 0;
UInt8 g_ironForm = 0;
UInt8 g_maceForm = 0;
UInt8 g_claymoreForm = 0;
constexpr UInt32 kElven = 0x000229B3;
constexpr UInt32 kIron = 0x00000C0C;
constexpr UInt32 kMace = 0x000229AE;
constexpr UInt32 kClaymore = 0x0001C6CD;

UInt32 IdOf(const UInt8* form) {
	return form == &g_elvenForm ? kElven : form == &g_ironForm ? kIron : form == &g_maceForm ? kMace
	       : form == &g_claymoreForm                            ? kClaymore
	                                                            : 0u;
}

// The engine's weapon types (vr::KindOfWeaponType): 0 blade one hand, 2 blunt one hand, 1 blade two hands.
SInt32 TypeOf(const UInt8* form) { return form == &g_maceForm ? 2 : form == &g_claymoreForm ? 1 : 0; }

UInt32 Index(HolsterSlot slot) { return static_cast<UInt32>(slot); }

struct World {
	UInt32 places[vr::kHolsterSlotCount] = {};
	bool leftHanded = false;
	UInt8* equipped = nullptr;  // the engine's slot
	bool inWorld = true;
};

// What the body's frame shows for a slot: the game's sheath's side and each hip's copy.
struct BodyShows {
	bool sideMirrored = false;
	bool sideHidden = false;
	game::KeptShown left = game::KeptShown::Off;
	game::KeptShown right = game::KeptShown::Off;
	bool operator==(const BodyShows& o) const {
		return sideMirrored == o.sideMirrored && sideHidden == o.sideHidden && left == o.left && right == o.right;
	}
};

BodyShows Decide(const World& w, const EquippedView& slot) {
	const vr::HolsterSettings holster;
	const vr::HolsterSlot keptAt = game::SlotKeeping(w.places, IdOf(slot.form));
	const vr::SheathMirror m = vr::SheathMirrorFor(holster, -0.15f, w.leftHanded, slot.kind, keptAt);
	game::KeptOnBodyInput in;
	in.enabled = true;
	for (UInt32 i = 0; i < vr::kHolsterSlotCount; ++i) {
		in.kept[i] = w.places[i];
		in.item[i] = w.places[i] == 0 ? vr::SlotItem::Nothing
		             : w.places[i] == kClaymore ? vr::SlotItem::TwoHand
		                                        : vr::SlotItem::OneHand;
		in.inPack[i] = w.places[i] != 0;  // an equipped weapon is in the pack too
	}
	in.equippedWeapon = IdOf(slot.form);
	in.gameSheathHip = game::GameSheathHip(slot.kind, m.side, m.hideSide);
	BodyShows s;
	s.sideMirrored = m.side;
	s.sideHidden = m.hideSide;
	s.left = game::KeptShownAt(in, HolsterSlot::HipLeft);
	s.right = game::KeptShownAt(in, HolsterSlot::HipRight);
	return s;
}

EquippedView Read(const World& w) { return EquippedViewOf(w.inWorld, w.equipped, TypeOf(w.equipped)); }

// The frames: at frame `equipAt[k]`'s Present a reach equips `equipTo[k]`;
// with `inUpdate` the equip is the engine update's instead (the inventory, the
// console), before that frame's render. Frames listed in `noRender` have no
// world render (a Present alone). Counts the drawn frames whose body does not
// show the engine's slot at its place, and prints the first few.
struct Run {
	const char* what;
	int frames;
	int equipAt[8];
	UInt8* equipTo[8];
	int equips;
	int noRender[4];
	int noRenders;
	bool inUpdate;
};

// The items the places keep (game::SlotItemOfForm over their forms).
void KeptItemsOf(const UInt32 (&places)[vr::kHolsterSlotCount], vr::SlotItem (&kept)[vr::kHolsterSlotCount]) {
	for (UInt32 i = 0; i < vr::kHolsterSlotCount; ++i) {
		kept[i] = places[i] == 0          ? vr::SlotItem::Nothing
		          : places[i] == kClaymore ? vr::SlotItem::TwoHand
		                                   : vr::SlotItem::OneHand;
	}
}

// Where the body's frame should have the slot: the engine's, at the place it has or is given.
BodyShows Truth(const World& w, const EquippedView& now) {
	World t = w;
	const vr::HolsterSettings holster;
	camera::hands::PlaceUnkept(IdOf(now.form), now.kind, t.places,
	                           [&t](vr::SlotItem (&kept)[vr::kHolsterSlotCount]) { KeptItemsOf(t.places, kept); },
	                           holster, t.leftHanded);
	return Decide(t, now);
}

bool Rendered(const Run& r, int f) {
	for (int k = 0; k < r.noRenders; ++k) {
		if (r.noRender[k] == f) {
			return false;
		}
	}
	return true;
}

void Equip(World& w, const Run& r, int f, bool inUpdate) {
	for (int k = 0; k < r.equips; ++k) {
		if (r.equipAt[k] == f && r.inUpdate == inUpdate) {
			w.equipped = r.equipTo[k];
		}
	}
}

UInt32 WrongFrames(World w, const Run& r) {
	const vr::HolsterSettings holster;
	const auto keptItems = [&w](vr::SlotItem (&kept)[vr::kHolsterSlotCount]) { KeptItemsOf(w.places, kept); };
	EquippedView present = Read(w);
	UInt32 wrong = 0;
	std::printf("    %s:", r.what);
	for (int f = 0; f < r.frames; ++f) {
		Equip(w, r, f, true);  // the engine's update: an inventory's or the console's equip
		if (Rendered(r, f)) {
			const EquippedView now = Read(w);
			vr::HolsterSlot placed = vr::HolsterSlot::None;
			const EquippedView used = camera::hands::BodyFrameSlot(present, now, IdOf(now.form), w.places, keptItems,
			                                                       holster, w.leftHanded, placed);
			if (!(Decide(w, used) == Truth(w, now))) {
				++wrong;
				if (wrong <= 6) {
					std::printf(" %d", f);
				}
			}
		}
		present = Read(w);  // Present: the hands' step reads the slot and gives an unkept weapon its place
		camera::hands::PlaceUnkept(IdOf(present.form), present.kind, w.places, keptItems, holster, w.leftHanded);
		Equip(w, r, f, false);  // then a reach equips a place's weapon
	}
	std::printf("%s\n", wrong == 0 ? " every frame as the engine has it" : " drawn from the old slot or place");
	return wrong;
}

void TestReachEquips() {
	std::printf("A reach equips a place's weapon\n");
	World w;
	w.places[Index(HolsterSlot::HipLeft)] = kElven;
	w.places[Index(HolsterSlot::HipRight)] = kIron;
	w.equipped = &g_elvenForm;
	// The log's frame 4680: the Iron sword drawn from the right hip with the Elven one equipped.
	const BodyShows truth = Decide(w, EquippedView{&g_ironForm, vr::EquippedKind::OneHand});
	Check(truth.sideMirrored && truth.left == game::KeptShown::Shown && truth.right == game::KeptShown::Equipped,
	      "the engine's slot after the reach: its sheath at the right hip, the Elven copy at the left");
	const BodyShows stale = Decide(w, EquippedView{&g_elvenForm, vr::EquippedKind::OneHand});
	Check(!stale.sideMirrored && stale.right == game::KeptShown::Shown && stale.left == game::KeptShown::Equipped,
	      "... drawn from the slot before it: the Iron sword at both hips, the Elven one nowhere (the logged frame)");
	Check(WrongFrames(w, Run{"one reach at frame 10, frames 0-19", 20, {10}, {&g_ironForm}, 1, {}, 0, false}) == 0,
	      "one reach: every frame drawn as the engine has the slot");
	World mace = w;
	mace.places[Index(HolsterSlot::HipLeft)] = kMace;
	mace.equipped = &g_ironForm;
	Check(WrongFrames(mace, Run{"the other hand draws the mace at the left hip (frame 5024)", 20, {10}, {&g_maceForm}, 1,
	                            {}, 0, false}) == 0,
	      "the mace drawn from the left hip: no frame with it twice");
}

void TestStress() {
	std::printf("Spam, frames with no render, a two-hander, a shoulder, left-handed, a load\n");
	World w;
	w.places[Index(HolsterSlot::HipLeft)] = kElven;
	w.places[Index(HolsterSlot::HipRight)] = kIron;
	w.equipped = &g_elvenForm;
	Check(WrongFrames(w, Run{"reaches on eight frames in a row, frames 0-19", 20, {4, 5, 6, 7, 8, 9, 10, 11},
	                         {&g_ironForm, &g_elvenForm, &g_ironForm, &g_elvenForm, &g_ironForm, &g_elvenForm,
	                          &g_ironForm, &g_elvenForm},
	                         8, {}, 0, false}) == 0,
	      "a reach every frame: every frame as the engine has it");
	Check(WrongFrames(w, Run{"a reach before two frames with no render", 20, {9}, {&g_ironForm}, 1, {10, 11}, 2, false}) == 0,
	      "the reach's frame not drawn, nor the next: the first drawn frame as the engine has it");
	World back = w;
	back.places[Index(HolsterSlot::BackRight)] = kClaymore;
	Check(WrongFrames(back, Run{"the claymore drawn from the right shoulder", 20, {10}, {&g_claymoreForm}, 1, {}, 0, false}) == 0,
	      "a two-hander from a shoulder: the hip's copy back on the frame it leaves the hip");
	World shoulder = w;
	shoulder.places[Index(HolsterSlot::HipRight)] = 0;
	shoulder.places[Index(HolsterSlot::BackLeft)] = kIron;
	Check(WrongFrames(shoulder, Run{"a one-hander kept at a shoulder drawn", 20, {10}, {&g_ironForm}, 1, {}, 0, false}) == 0,
	      "a one-hander from a shoulder: the hip's sheath hidden on its first frame");
	World left = w;
	left.leftHanded = true;
	Check(WrongFrames(left, Run{"left-handed, the Iron sword from the right hip", 20, {10}, {&g_ironForm}, 1, {}, 0, false}) == 0,
	      "left-handed: the same");
	World load = w;
	load.inWorld = false;
	Check(WrongFrames(load, Run{"a load's frames (no player in the world)", 10, {4}, {&g_ironForm}, 1, {}, 0, false}) == 0,
	      "out of the world: nothing, before and after the slot changes");
}

void TestUnkeptEquip() {
	std::printf("An equip from the inventory or the console of a weapon no place keeps (SCAN-31)\n");
	// The harness's arm-flicker-equip.txt: the Elven sword equipped and kept at the left hip, the Iron
	// one bought or given - kept at no place - equipped by the console (frame 262 of its run).
	World w;
	w.places[Index(HolsterSlot::HipLeft)] = kElven;
	w.equipped = &g_elvenForm;
	Check(WrongFrames(w, Run{"the Iron sword equipped in the update of frame 10", 20, {10}, {&g_ironForm}, 1, {}, 0,
	                         true}) == 0,
	      "its first frame at the place it is given, not at the game's own hip");
	Check(WrongFrames(w, Run{"... and back to the Elven one at frame 14", 20, {10, 14}, {&g_ironForm, &g_elvenForm}, 2,
	                         {}, 0, true}) == 0,
	      "and the one kept already back: every frame");
	World left = w;
	left.leftHanded = true;
	Check(WrongFrames(left, Run{"left-handed", 20, {10}, {&g_ironForm}, 1, {}, 0, true}) == 0, "left-handed: the same");
	World full = w;
	full.places[Index(HolsterSlot::HipRight)] = kMace;
	full.places[Index(HolsterSlot::BackRight)] = kClaymore;
	Check(WrongFrames(full, Run{"every hip taken: the Iron sword to the free shoulder", 20, {10}, {&g_ironForm}, 1, {},
	                            0, true}) == 0,
	      "both hips kept: the shoulder it is given, its hip sheath hidden from its first frame");
	vr::HolsterSlot placed = vr::HolsterSlot::None;
	UInt32 places[vr::kHolsterSlotCount] = {0, kElven, 0, 0, 0};
	const auto none = [](vr::SlotItem (&kept)[vr::kHolsterSlotCount]) {
		for (auto& k : kept) {
			k = vr::SlotItem::Nothing;
		}
		kept[Index(HolsterSlot::HipLeft)] = vr::SlotItem::OneHand;
	};
	const vr::HolsterSettings holster;
	camera::hands::BodyFrameSlot(EquippedView{&g_elvenForm, vr::EquippedKind::OneHand},
	                             EquippedView{&g_elvenForm, vr::EquippedKind::OneHand}, kElven, places, none, holster,
	                             false, placed);
	Check(placed == vr::HolsterSlot::None && places[Index(HolsterSlot::HipLeft)] == kElven,
	      "a weapon a place keeps: no place given, the places as they were");
	camera::hands::BodyFrameSlot(EquippedView{}, EquippedView{}, 0, places, none, holster, false, placed);
	Check(placed == vr::HolsterSlot::None, "no weapon: no place");
}

void TestView() {
	std::printf("The slot as one read sees it\n");
	Check(EquippedViewOf(true, &g_ironForm, 0).kind == vr::EquippedKind::OneHand, "a blade: one hand");
	Check(EquippedViewOf(true, &g_claymoreForm, 1).kind == vr::EquippedKind::TwoHand, "a two-hander");
	Check(EquippedViewOf(true, nullptr, 0).form == nullptr, "no weapon: nothing");
	Check(EquippedViewOf(false, &g_ironForm, 0).form == nullptr, "out of the world: nothing");
	const EquippedView odd = EquippedViewOf(true, &g_ironForm, 9);
	Check(odd.form == nullptr && odd.kind == vr::EquippedKind::Nothing, "a type no hand holds: nothing, its form too");
}

}  // namespace

int main() {
	TestView();
	TestReachEquips();
	TestStress();
	TestUnkeptEquip();
	std::printf(g_failures == 0 ? "all ok\n" : "%d FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
