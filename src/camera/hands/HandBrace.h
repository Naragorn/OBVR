#pragma once

// The free hands brace on the surfaces they come to (game/HandBraceLogic.h;
// Nadi, 2026-12-18): each frame, before the hands' contact with the world, a
// few rays from each empty hand find the nearest fixed surface; within 8 cm
// the hand turns its palm onto it and settles on it, and its fingers close on
// the surface as a slab - flat on a wall, round a table's edge
// (game::SetBraceSlab, posed in game::StepHandFingers). The pose is written
// into the hand mode's drawn pose (the weapon hand's, the off hand's), which
// the contact, the Havok bodies and the pins read after it.
// Harness: hand-brace.txt, hand-brace-film.txt.

#include "core/Config.h"
#include "game/HandBraceLogic.h"
#include "game/NiMath.h"
#include "vr/HandMode.h"

namespace obvr::camera::hands {

struct HandBraceSide {
	float weight = 0.0f;       // how much it braces, 0 to 1, eased
	bool surface = false;      // a surface is kept (met this frame, or easing out from the last)
	NiPoint3 point{0.0f, 0.0f, 0.0f};
	NiPoint3 normal{0.0f, 0.0f, 1.0f};
	float edgeUnits = -1.0f;   // the edge along the fingers, below 0 none
	float height = 0.0f;       // the palm's (or the fingertips') height over it, units
	bool bracing = false;      // weight over a half, for the log's line when it changes
	UInt32 layer = 0;          // what it met, for the log
	// This frame's two rays, for the mark's line: what each met (0 nothing, 1 a fixed surface the palm can
	// brace on, 2 something else or a surface it faces away from) and how high over it the hand was.
	UInt8 palmRay = 0;
	UInt8 tipsRay = 0;
	float palmRayHeight = 0.0f;
	game::BraceSide side = game::BraceSide::Palm;  // which side goes onto it, chosen as the brace begins
	float facing = 0.0f;
	float alignDeg = 0.0f;  // the controller's hand against the surface, degrees (game::AlignAngle), for the log  // the braced palm's way against the surface's normal: -1 flat on it, for the mark's line
	float tipsRayHeight = 0.0f;
};

struct HandBraceState {
	HandBraceSide side[2];  // 0 the weapon hand (the right bones), 1 the other
	UInt32 lines = 40;
	UInt32 rays = 0;  // cast this frame, for the mark's line
};

// `rightFist`, `leftFist`: the hands made fists (WorldPushState, last frame) - a fist does not brace.
void StepHandBrace(HandBraceState& state, const Config& config, bool inPlace, const NiTransform& camera,
                   bool cameraValid, vr::HandModeResult& hand, float dtSeconds, bool rightFist, bool leftFist);

}  // namespace obvr::camera::hands
