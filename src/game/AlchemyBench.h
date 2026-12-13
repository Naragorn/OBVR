#pragma once

// The physical alchemy bench, stage 1 (docs/alchemy-bench-spec.md): every
// mortar within reach is a bench. An ingredient let go over its bowl goes in
// (into the pack the game's way, a copy of it lying in the bowl), the pestle
// taken from the bowl - or, at a bowl without one of its own, the closed hand -
// worked round grinds it, and all ground the game makes the potion through its
// own menu (made unseen for one call). Its bottle rises out of the bowl to be
// taken; left there it is in the pack already. [Alchemy] Enabled.
//
// The state machine is game/AlchemyBenchLogic.h, the gesture vr/AlchemyGrind.h,
// the potion's menu game/AlchemyUnseenMenu.h, the bowl's copies and the pestle
// game/AlchemyBenchScene.h; this is the frame that ties them to the engine.
// What the card reads is game/AlchemyBenchView.h.

#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::game {

struct AlchemyBenchHand {
	bool valid = false;
	NiPoint3 pos = {0.0f, 0.0f, 0.0f};  // the controller's place in the world, units (the hand bone is pinned there)
	NiMatrix33 rot = NiMatrix33::Identity();  // the controller's turn in the world (x right, y forward, z up)
	bool grip = false;                  // the grip is closed
	bool busy = false;                  // it holds something already (the engine's grab, the inventory's)
};

// What the hands give the bench each frame (camera/hands/AlchemyBenchHands.cpp).
struct AlchemyBenchFrame {
	float dt = 0.0f;
	bool enabled = false;  // [Alchemy] Enabled, Full VR running, no fit
	bool inWorld = false;  // the player stands in a cell (false through a load)
	bool menuUp = false;
	bool cameraValid = false;
	bool viewBlack = false;  // the view faded to black (camera/ViewFade.h), a long frame unseen
	bool loading = false;    // a load runs (its thread, or the loading screen on top)
	NiPoint3 eyes = {0.0f, 0.0f, 0.0f};  // the camera between the eyes, world
	NiMatrix33 eyesRot = NiMatrix33::Identity();
	AlchemyBenchHand hand[2];  // 0 the main (weapon) hand, 1 the other
	float unitsPerMetre = 70.0f;
	const char* mark = nullptr;  // the hand script's mark this frame (null with none)
	bool placeAtMark = false;    // [Debug] AlchemyBenchPlace: the harness's bench placed at "alchemy-place"
	UInt32 traceFrames = 0;      // [Debug] AlchemyBenchTrace: per-frame lines after each mark
	void (*forgetTaken)(UInt32 ref) = nullptr;  // a reference forgotten everywhere before it is taken
};

struct AlchemyBenchOut {
	bool claim[2] = {false, false};  // that hand's grip is the bench's: no engine grab for it
	UInt32 dropIntoHand = 0;         // a reference dropped from the pack, to be held by...
	int dropHand = -1;               // ...this hand (0 main, 1 other)
	float buzz[2] = {0.0f, 0.0f};    // a haptic pulse this frame: amplitude 0..1
	float buzzSeconds[2] = {0.0f, 0.0f};
	bool doubleBuzz[2] = {false, false};  // a short double buzz: refused
};

void StepAlchemyBench(const AlchemyBenchFrame& f, AlchemyBenchOut& out);

// Whether a hand (0 main, 1 other) stands out of the world this frame - no
// Havok body, no ray push - for working at the bench's mortar
// (vr::StepKeepOut); the hands' bodies read it after the bench's step.
bool AlchemyBenchKeepsHandOut(int hand);

// The bench's mortar's rigid body while a hand stands out at it (0 else): the
// hands' pushes and kicks leave it alone (game/WorldPush.cpp, as the held
// body) - the hand's contact kick lifted it with the open hand rising out of
// the bowl (alchemy-bench-grind 20261203-205002-slot2).
UInt32 AlchemyBenchStillBody();

}  // namespace obvr::game
