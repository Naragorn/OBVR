#pragma once

// The thing a hand holds by the engine's grab (game::GrabPhysics):
// - its physics: through the player's body while held, thrown with the
//   hand's speed (v + w x r at the held point) when let go;
// - the stow (vr::StepStow): let go at the chest or the belly it goes into
//   the inventory, taken as activating it would take it; the stow spot's
//   ring while it is held, and its placing (vr/StowPlace.h);
// - eating at the mouth: let go there, food is eaten and a potion drunk as
//   the inventory does it; a poison is refused.
//
// Moved out of camera/CameraHook.cpp on 2026-11-01 (docs/god-functions-plan.md,
// phase 2 step 2.7): the code as it was, its file globals and function
// static now HeldState's members. The holster sign that stood in the middle
// of the block runs just before it now: it reads only the hand mode's
// result, the frame and its own state, none of which this step changes.
// Harness: stow*.txt, eat-at-mouth.txt, throw*.txt, grab*.txt.

#include "camera/hands/HandStep.h"
#include "ui/CanvasOverlay.h"
#include "ui/StowSpotPainter.h"
#include "vr/HandInput.h"
#include "vr/PlaceNear.h"
#include "vr/PracticePage.h"
#include "vr/Stow.h"
#include "vr/StowPlace.h"

namespace obvr::camera::hands {

struct HeldState {
	// For the hints (camera/hands/Hints.h): an item held now (edible or not),
	// and the stows and meals so far.
	bool holdingItem = false;
	bool holdingEdible = false;
	bool holdingPotion = false;  // a potion, no poison
	UInt32 stows = 0;
	UInt32 meals = 0;
	// The hand that held it, kept past the grip opening: the engine lets go
	// a frame or two after the key, and the throw is that hand's speed.
	bool holdLeft = false;
	vr::StowState stow;
	bool stowWasAtBody = false;
	UInt32 stowLinesLeft = 40;
	// The spot at the chest an item is let go in (ui::PaintStowSpot).
	ui::CanvasOverlay stowSpotLayer{"obvr.stowspot", "OBVR Stow Spot", ui::kStowSpotCanvas, ui::kStowSpotCanvas};
	ui::StowSpotView stowSpotView;
	float stowNearAlpha = 0.0f;  // the ring's opacity while a held item is near it (vr/PlaceNear.h)
	bool stowNearSaid = false;   // the log's last word on the ring's showing
	UInt32 stowNearLines = 8;
	UInt32 stowSpotRevision = 1;
	// Placing the stow spot: stepped every frame of the hand mode, the
	// window's commands taken as they come.
	vr::StowPlaceState stowPlace;
	bool practicing = false;
	ui::CanvasOverlay practiceLayer{"obvr.inventory.practice", "OBVR Practice Inventory", vr::kPracticeWidth,
	                                vr::kPracticeHeight};
	bool practiceReady = false;
	bool eatWasAtMouth = false;
	UInt32 eatPoisonRef = 0;
	UInt32 eatLinesLeft = 40;
	float eatAfterSeconds = -1.0f;
};

// What the held object's step shares with the rest of the frame.
struct HeldLinks {
	bool grabKey;              // the grab key down this frame (the grab reach's verdict)
	bool haveHoldPoint;        // where the hand holds it, when known
	NiPoint3 holdPoint;
	bool weaponPullTaking;     // a pulled weapon is being taken: the grab physics stands back
	// A handed-over thing is taken back: likewise, and no stow at all (issue #6,
	// pgratz1's patch): the hand-back lets the holding hand go, and with that hand
	// at the chest the stow took the reference as a let-go at the body; the
	// hand-back's own take a frame later met the deleted reference
	// (Oblivion.exe+DB6C3). Not allowed forgets the stow's held and waiting one.
	bool handBackTaking;
	bool rolesSwapped;         // the hands' roles swapped (left-handed)
	float deltaSeconds;        // the frame's (g_deltaSeconds)
	void (*forgetTaken)(UInt32 ref);
	// The thrown thing's hits (CameraHook StepThrowHits).
	void (*throwHits)(const Config& config, float dt, bool inWorld);
	// Out, may be null: the potion held, for the places' circles (camera/hands/HolsterNear.cpp).
	vr::PotionHeld* potionHeld;
};

void StepHeldObject(HeldState& state, const HandStep& step, const HandShared& shared,
                    const vr::HandModeFrame& frame, const HeldLinks& links);

// A second after a meal: what the player's health and fatigue became.
void StepMealAfter(HeldState& state, float deltaSeconds);

// The inventory ring and the guide's practice page, both hidden: the hand features end.
void HideStowLayers(HeldState& state, vr::OpenVRBackend& backend);
// Placing the stow spot (vr/StowPlace.h): while its window is open the ring
// shows at the spot, lit while a grip drags it. `deltaSeconds`: the frame's
// (g_deltaSeconds).
void UpdateStowPlacing(HeldState& state, Config& config, vr::OpenVRBackend& backend, const vr::HandModeFrame& frame,
                       float deltaSeconds);

}  // namespace obvr::camera::hands
