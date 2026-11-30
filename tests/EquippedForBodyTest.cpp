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
// frames listed in `noRender` have no world render (a Present alone). Counts
// the drawn frames whose body does not show the engine's slot, and prints
// the first few.
struct Run {
	const char* what;
	int frames;
	int equipAt[8];
	UInt8* equipTo[8];
	int equips;
	int noRender[4];
	int noRenders;
};

UInt32 WrongFrames(World w, const Run& r) {
	EquippedView present = Read(w);
	UInt32 wrong = 0;
	std::printf("    %s:", r.what);
	for (int f = 0; f < r.frames; ++f) {
		bool rendered = true;
		for (int k = 0; k < r.noRenders; ++k) {
			rendered = rendered && r.noRender[k] != f;
		}
		if (rendered) {
			const EquippedView now = Read(w);
			if (!(Decide(w, EquippedForBodyFrame(present, now)) == Decide(w, now))) {
				++wrong;
				if (wrong <= 6) {
					std::printf(" %d", f);
				}
			}
		}
		present = Read(w);  // Present: the hands' step reads the slot
		for (int k = 0; k < r.equips; ++k) {
			if (r.equipAt[k] == f) {
				w.equipped = r.equipTo[k];  // then a reach equips a place's weapon
			}
		}
	}
	std::printf("%s\n", wrong == 0 ? " every frame as the engine has it" : " drawn from the old slot");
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
	Check(WrongFrames(w, Run{"one reach at frame 10, frames 0-19", 20, {10}, {&g_ironForm}, 1, {}, 0}) == 0,
	      "one reach: every frame drawn as the engine has the slot");
	World mace = w;
	mace.places[Index(HolsterSlot::HipLeft)] = kMace;
	mace.equipped = &g_ironForm;
	Check(WrongFrames(mace, Run{"the other hand draws the mace at the left hip (frame 5024)", 20, {10}, {&g_maceForm}, 1,
	                            {}, 0}) == 0,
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
	                         8, {}, 0}) == 0,
	      "a reach every frame: every frame as the engine has it");
	Check(WrongFrames(w, Run{"a reach before two frames with no render", 20, {9}, {&g_ironForm}, 1, {10, 11}, 2}) == 0,
	      "the reach's frame not drawn, nor the next: the first drawn frame as the engine has it");
	World back = w;
	back.places[Index(HolsterSlot::BackRight)] = kClaymore;
	Check(WrongFrames(back, Run{"the claymore drawn from the right shoulder", 20, {10}, {&g_claymoreForm}, 1, {}, 0}) == 0,
	      "a two-hander from a shoulder: the hip's copy back on the frame it leaves the hip");
	World shoulder = w;
	shoulder.places[Index(HolsterSlot::HipRight)] = 0;
	shoulder.places[Index(HolsterSlot::BackLeft)] = kIron;
	Check(WrongFrames(shoulder, Run{"a one-hander kept at a shoulder drawn", 20, {10}, {&g_ironForm}, 1, {}, 0}) == 0,
	      "a one-hander from a shoulder: the hip's sheath hidden on its first frame");
	World left = w;
	left.leftHanded = true;
	Check(WrongFrames(left, Run{"left-handed, the Iron sword from the right hip", 20, {10}, {&g_ironForm}, 1, {}, 0}) == 0,
	      "left-handed: the same");
	World load = w;
	load.inWorld = false;
	Check(WrongFrames(load, Run{"a load's frames (no player in the world)", 10, {4}, {&g_ironForm}, 1, {}, 0}) == 0,
	      "out of the world: nothing, before and after the slot changes");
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
	std::printf(g_failures == 0 ? "all ok\n" : "%d FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
