#pragma once

#include "render/D3D9Types.h"
#include "render/ObngStereoLogic.h"

#include "core/Types.h"

namespace obvr::render {

// Makes Oblivion draw the world twice per frame, once per eye, by detouring
// the engine's own render function - addr::kRenderScene, the function that
// draws culling, both scene graph passes, water and the image space shaders,
// and returns with the finished picture in the back buffer and the 2D layer
// not yet on it.
//
// This is the pattern the two nearest relatives use. bo1-vr describes itself
// as "two scene renders per frame"; FEAR2VR hooks "the one call that decides
// what the next DrawScene sees". The function that sets up a view is the
// function you call twice - and here the view setup and the drawing share one
// function, so calling it twice with the camera moved in between is the whole
// mechanism.
//
// What makes this safe to do at all: rendering does not advance the
// simulation. The game advanced physics, animation and particles in its
// update step, before this function runs; drawing reads that state. The
// second call re-renders water reflections and re-runs the image space
// shaders, which costs GPU time and nothing else. Whether any per-frame
// render state objects to being read twice is what the in-game run answers.
//
// The decisions - whether this frame gets a second pass, and what happens
// between and after the passes - belong to the caller. This module owns only
// the detour and the sequence, so the callbacks arrive as three functions.

struct ScenePassCallbacks {
	// Called once per world render, before anything is drawn and before the
	// pass count is decided.
	//
	// This is the LATEST moment anything can change what the picture will show,
	// and the only one late enough for parts of the player's skeleton: the
	// engine advances animation in its update step, which is after the camera
	// hook runs, so a bone turned there is overwritten before it is ever drawn.
	// That is not a theory - the first person arms were turned from the camera
	// hook and the headset saw no difference at all.
	//
	// Runs whether or not the frame gets a second pass, so it must not depend
	// on there being one.
	void (*beforeFirstPass)() = nullptr;

	// Asked once per world render, before anything is drawn. True runs the
	// render twice; false passes the call through untouched.
	bool (*wantsSecondPass)() = nullptr;

	// After the first pass: the finished first-eye picture is in the back
	// buffer, and the camera can be moved for the second.
	void (*betweenPasses)() = nullptr;

	// After the second pass: the second eye's picture is in the back buffer,
	// and the camera should go back where the game left it.
	void (*afterSecondPass)() = nullptr;

	// After a world render, one pass or two, before anything else is drawn:
	// what beforeFirstPass changed for the draw only goes back. Optional.
	void (*afterWorldRender)() = nullptr;

	// Which rung of the dual pass this frame is running - see
	// camera::SweepProbeStage. Optional, and used for nothing but the trace:
	// the rung has to appear beside what the 2D pass drew in that frame, or
	// the sweep says nothing.
	UInt32 (*probeStage)() = nullptr;

	// Single-pass stereo (render/ObngStereoLogic.h): the offset from the
	// pass camera to the second eye in world units, this frame's - what the
	// second pass would move the camera by. Asked after wantsSecondPass.
	// Optional; without it the dual pass runs.
	void (*secondEyeOffset)(float out[3]) = nullptr;
};

// Verifies the entry bytes, builds the way back in, and patches the entry.
// False when the bytes differ - a different game version, or another mod got
// there first - or when memory cannot be written. Install once.
bool InstallSceneRenderHook(const ScenePassCallbacks& callbacks);

bool IsSceneRenderHooked();

// World renders so far. The probe sweep needs a clock that ticks once per
// frame whatever the frame does, and this is the only one there is: the
// interface pass is skipped on some frames, and Present is hooked later
// than this.
UInt32 CurrentSceneCall();

// Which eye's pass of a dual frame is running: 0 the first, 1 the second,
// -1 none (outside the scene render, or a single-pass mode).
int CurrentScenePassIndex();

// Whether the engine's scene render is running right now (inside the hooked
// call, either pass).
bool SceneRenderRunning();

// True while a world render runs as single-pass stereo through OBNG: one
// render draws both eyes, so betweenPasses and afterSecondPass capture and
// draw the 2D layer but must not move the camera.
bool IsSinglePassFrame();

// Dynamic resolution (render/DynamicResolution.cpp): an eye's source crop of
// the back buffer moved into the part of the eye's half the last world render
// was drawn into (its port's layout, DynamicResolutionLogic.h ScaledCrop);
// `originX` is the half's left edge in the frame. The crop as given when that
// render drew the whole half - every frame that is not a single pass.
d3d9::Rect DynamicResolutionCrop(const d3d9::Rect& crop, SInt32 originX);

// The eye's rectangle OBVR draws its own things into on a single-pass frame
// (ObngStereoLogic.h EyeRectFor): the part of the eye's half the last world
// render was drawn into. False on any other frame (the device's viewport is
// right there) or before the device.
bool DynamicResolutionEyeRect(int eyeIndex, bool singlePassFrame, EyeRect& out);

// One self-initiated world render, for the menu-world probe: calls the
// engine's render function - through the trampoline, so no second pass and
// no callbacks run - on the renderer instance remembered from the last real
// render, with the frame clock zeroed, and reports how many draw calls it
// produced. False when there is nothing to call yet (no hook, no render seen
// so far) or a render is already running; drawsOut is 0 then.
//
// The caller owns the moment and the scene bracket: this is meant to run on
// a held menu frame, after the frame's own EndScene, wrapped in a
// BeginScene/EndScene pair of the caller's making. What it answers is
// whether a render Oblivion did not schedule draws at all - the question
// behind keeping the world live behind pause menus.
// vertexSetupOut separates the two ways a render can produce no draws, and
// they point at opposite fixes. A render that returns early does no vertex
// setup either: something upstream refuses, and the work is finding that
// gate. A render that sets up the pipeline and still draws nothing walked its
// scene and found it empty: the work is then filling the list it walks, which
// the engine's update step builds and which does not run while a menu is up.
// Counted from the same always-on totals the dual pass compares its passes
// with - transforms, declarations, FVFs, vertex shaders and constant uploads,
// summed, because here only "did any of it happen" is being asked.
bool RunMenuWorldProbe(UInt32& drawsOut, UInt32& vertexSetupOut);

// Why the probe would refuse right now, as a phrase for the log. "Refused"
// on its own reads as a fact about self-initiated renders when it is usually
// a fact about the run: a probe that fires in the main menu has never seen a
// world render, so there is no renderer instance to call and nothing has been
// learnt. Naming the reason keeps the two apart. Valid only alongside a
// RunMenuWorldProbe that returned false; on the successful path it says so.
const char* MenuWorldProbeRefusal();

// The mirror's world render (render/MirrorGlassPass.cpp, docs/mirror-spec.md
// 12): the engine's ordinary world render once more, through the trampoline
// (no callbacks, no scene-call tick), with the frame clock zeroed, on the
// renderer remembered from the frame's own render. Called from inside that
// render (afterWorldRender), with the main camera already set to the
// mirror's by the caller, who also puts it back. drawsOut: the draw calls it
// made. False when there is nothing to call yet or it is already running.
bool RunMirrorWorldRender(UInt32& drawsOut);

// Whether the mirror's render is running now (the actor shadow share keeps the
// frame's maps for it: render/ShadowShare.h).
bool MirrorRenderRunning();

// Whether the frame's world render, which is running now, recorded its bone
// rows for a later render to replace from (the bone lock's Capture): a dual
// frame's first pass always, a single-pass frame when the mirror asked
// (MirrorWantsBones). False outside a frame's world render.
bool BonesKeptThisFrame();

}  // namespace obvr::render
