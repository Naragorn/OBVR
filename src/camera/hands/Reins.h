#pragma once

// Riding by the reins, the hands' side of it (vr/Reins.h, game/HorseTurn.h,
// docs/riding-reins-spec.md): reads the hands, the head and the horse each
// frame, steps the reins' logic, gives the game its keys (forward, back, the
// turns, the run for the gallop) beside the stick's, the horse's turn its
// share, and the hands a tick for a rein taken, a spur and a slowing. Called
// from the controls' step (ControlsOut.cpp) after the analog walk, which has
// laid the stick's keys into `controls`.

#include "camera/hands/HandStep.h"
#include "vr/HandInput.h"
#include "vr/HandModeFrame.h"
#include "vr/Reins.h"

namespace obvr::camera::hands {

struct ReinsRideState {
	vr::ReinsState reins;
	NiPoint3 anchor{0.0f, 0.0f, 0.0f};  // the head in tracking space when the first rein was taken, metres
	bool wasRiding = false;
	bool wasBacking = false;
	UInt32 lines = 400;
	UInt32 taken = 0;                // reins taken so far, for the hints' deeds (vr/HintLogic.h)
	UInt32 flicks = 0;               // spurs by a flick
	UInt32 pulls = 0;                // pulls that slowed the horse
	bool moving = false;             // the reins' gait not a stand
	UInt32 turnsSinceMark = 0;       // the game's turns of the horse handed on since the last mark
	float turnedSinceMark = 0.0f;    // their sum, radians
};

// This frame's reins. `flying`: the console's fly camera is on.
// `rolesSwapped`: the hands' roles swapped (a buzz goes to the physical hand).
void StepReins(ReinsRideState& state, const HandStep& step, const HandShared& shared, const vr::HandModeFrame& frame,
               bool flying, bool rolesSwapped, vr::HandControlsWanted& controls);

// The hand controls do not run: the horse's turn is the game's own again.
void ReleaseReins(ReinsRideState& state);

// The reins drawn (game/ReinsDrawn.h): each frame before the scene is drawn,
// after the hands are pinned (CameraHook BeforeFirstScenePass), from the
// reins' state the controls' step left - whether they ride, which hand holds
// a rein. `rolesSwapped`: the hands' roles swapped; `dt` the frame's seconds.
void DrawReins(const ReinsRideState& state, const Config& config, bool rolesSwapped, float dt);

}  // namespace obvr::camera::hands
