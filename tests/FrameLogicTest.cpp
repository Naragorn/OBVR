// Checks the per-frame bookkeeping of the camera hook.
//
// The callback these belong to cannot be tested - it needs a live CameraNode
// and reads the player through a hard-coded address - so the decisions it makes
// are kept in FrameLogic.h where they can be. All three are small enough to
// look obviously correct, which is exactly why they are worth pinning down: the
// recenter edge and the point-of-view transition were each written once, read
// once, and would break silently. A recenter that fires every frame while the
// key is held would re-zero the view continuously, and the only symptom would
// be a camera that refuses to move.
//
// No Windows API here, so this one builds and runs on Linux as well.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

#include "camera/FrameLogic.h"
#include "camera/RidingBase.h"
#include "camera/MenuStandIn.h"
#include "camera/MovieScreen.h"
#include "game/VanityCamera.h"
#include "game/GrabPhysics.h"
#include "game/HandGrip.h"
#include "game/HeldObject.h"
#include "game/NearbyItems.h"
#include "game/PlayerLookAt.h"
#include "game/DialogFocus.h"
#include "game/BlockCone.h"
#include "game/HitShader.h"
#include "game/PlayerStagger.h"
#include "core/MathFns.h"

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

void TestKeyEdge() {
	std::printf("Recenter key edge\n");

	obvr::camera::KeyEdge edge;

	Check(!edge.IsDown(), "a fresh edge starts up");
	Check(!edge.Update(false), "a key that stays up is no edge");
	Check(!edge.Update(false), "and still is not on the next frame");

	Check(edge.Update(true), "pressing the key is an edge");
	Check(edge.IsDown(), "and the key is remembered as down");

	// The one that matters. At 60 frames per second a held key would otherwise
	// recenter 60 times a second, taking the current pose as the new zero every
	// time - the camera would appear frozen for as long as the key is held.
	Check(!edge.Update(true), "holding it is not an edge again");
	Check(!edge.Update(true), "however long it is held");

	Check(!edge.Update(false), "releasing it is not an edge");
	Check(!edge.IsDown(), "and the key is remembered as up");

	Check(edge.Update(true), "pressing it again is an edge");
}

void TestKeyEdgeReset() {
	std::printf("Recenter switched off while the key is held\n");

	// RecenterKey=0 in the INI takes this path, and the INI can be reloaded
	// while the game runs. Without the reset, a key held across the change
	// would count as still down and the next poll would see no edge - the first
	// press after switching the feature back on would be swallowed.
	obvr::camera::KeyEdge edge;

	Check(edge.Update(true), "the key goes down");
	edge.Reset();
	Check(!edge.IsDown(), "reset forgets that it was down");
	Check(edge.Update(true), "so the next press counts as an edge again");
}

void TestPointOfView() {
	std::printf("Point of view\n");

	using obvr::camera::PovEvent;
	obvr::camera::State state;

	Check(!state.sawCameraNode, "nothing has been seen yet");

	Check(state.ObservePointOfView(false) == PovEvent::FirstPass,
	      "the first pass reports itself as the first pass");
	Check(state.sawCameraNode, "and is recorded");
	Check(!state.isThirdPerson, "with the point of view it saw");

	Check(state.ObservePointOfView(false) == PovEvent::Unchanged,
	      "the same point of view again is no event");

	Check(state.ObservePointOfView(true) == PovEvent::Switched,
	      "a change is reported");
	Check(state.isThirdPerson, "and the new point of view is recorded");

	Check(state.ObservePointOfView(true) == PovEvent::Unchanged,
	      "staying in third person is no event");
	Check(state.ObservePointOfView(false) == PovEvent::Switched,
	      "switching back is reported as well");
	Check(!state.isThirdPerson, "and recorded");
}

void TestFirstPassInThirdPerson() {
	std::printf("First pass in third person\n");

	// The default of the field is first person, so a game loaded in third
	// person has to be reported as a first pass and not as a switch - there
	// was nothing to switch from.
	using obvr::camera::PovEvent;
	obvr::camera::State state;

	Check(state.ObservePointOfView(true) == PovEvent::FirstPass,
	      "starting in third person is a first pass, not a switch");
	Check(state.isThirdPerson, "and the point of view is taken over");
	Check(state.ObservePointOfView(true) == PovEvent::Unchanged,
	      "the frame after it is quiet");
}

void TestFirstPersonAfterLoad() {
	std::printf("First person once after a load\n");

	using obvr::camera::FirstPersonAfterLoadInput;
	using obvr::camera::FirstPersonAfterLoadState;
	using obvr::camera::StepFirstPersonAfterLoad;
	using obvr::camera::EngineOwnsThirdPerson;

	// The engine's own third person: its animations, the furniture, a knock.
	Check(!EngineOwnsThirdPerson(0, 0, 0), "nothing set: not the engine's");
	Check(EngineOwnsThirdPerson(0x0001, 0, 0), "the sit/mount byte: the engine's");
	Check(EngineOwnsThirdPerson(0x0100, 0, 0), "the get-up/dismount byte: the engine's");
	Check(EngineOwnsThirdPerson(0, 4, 0), "seated: the engine's");
	Check(EngineOwnsThirdPerson(0, 0, 3), "knocked down: the engine's");
	Check(!EngineOwnsThirdPerson(0, 0, -1), "no high process (-1): not a knock");

	// A save made in third person: the load, then the first world frame in
	// third person - one switch, and no second.
	FirstPersonAfterLoadInput in;
	in.enabled = true;
	in.fullVr = true;
	in.loading = true;
	in.inWorld = false;
	in.menuIsUp = true;
	in.thirdPerson = false;
	in.engineOwned = false;
	in.dead = false;
	FirstPersonAfterLoadState s;
	Check(!StepFirstPersonAfterLoad(s, in), "while the game loads: nothing");
	Check(s.pending, "but the load is noted");
	in.loading = false;
	Check(!StepFirstPersonAfterLoad(s, in), "the loading menu still up: wait");
	in.menuIsUp = false;
	in.inWorld = true;
	in.thirdPerson = true;
	Check(StepFirstPersonAfterLoad(s, in), "the first world frame in third person: the switch");
	Check(!s.pending, "and the load is done with");
	Check(!StepFirstPersonAfterLoad(s, in), "third person again later (the POV key, a mod): left alone");
	in.loading = true;
	Check(!StepFirstPersonAfterLoad(s, in) && s.pending, "the next load notes itself again");
	in.loading = false;
	Check(StepFirstPersonAfterLoad(s, in), "and switches once more");

	// A save made in first person: nothing to do, and the load done with.
	FirstPersonAfterLoadState f;
	in.loading = true;
	StepFirstPersonAfterLoad(f, in);
	in.loading = false;
	in.thirdPerson = false;
	Check(!StepFirstPersonAfterLoad(f, in) && !f.pending, "first person after the load: nothing, the load done with");
	in.thirdPerson = true;
	Check(!StepFirstPersonAfterLoad(f, in), "a third person chosen later: left alone");

	// Not yet in the world: wait. The engine's own third person at the load
	// (a save made seated, mid-mount, knocked down): wait until it is over.
	FirstPersonAfterLoadState w;
	in.loading = true;
	StepFirstPersonAfterLoad(w, in);
	in.loading = false;
	in.inWorld = false;
	Check(!StepFirstPersonAfterLoad(w, in) && w.pending, "not in the world yet: wait");
	in.inWorld = true;
	in.engineOwned = true;
	Check(!StepFirstPersonAfterLoad(w, in) && w.pending, "the engine's own third person: wait");
	in.engineOwned = false;
	Check(StepFirstPersonAfterLoad(w, in), "over: the switch");

	// A new game: the race menu switches the game to third person as it
	// opens and is up on every frame of it, so the view is read only once
	// it has closed and restored first person - nothing. Dead: nothing.
	FirstPersonAfterLoadState c;
	in.loading = true;
	StepFirstPersonAfterLoad(c, in);
	in.loading = false;
	in.menuIsUp = true;
	in.thirdPerson = true;
	Check(!StepFirstPersonAfterLoad(c, in) && c.pending, "the race menu up in third person: wait");
	in.menuIsUp = false;
	in.thirdPerson = false;
	Check(!StepFirstPersonAfterLoad(c, in) && !c.pending, "the menu gone and first person restored: nothing, done with");
	in.thirdPerson = true;
	FirstPersonAfterLoadState d;
	in.loading = true;
	StepFirstPersonAfterLoad(d, in);
	in.loading = false;
	in.dead = true;
	Check(!StepFirstPersonAfterLoad(d, in) && !d.pending, "dead: nothing");
	in.dead = false;

	// The setting off, or VR View rather than Full VR: never.
	FirstPersonAfterLoadState o;
	in.loading = true;
	StepFirstPersonAfterLoad(o, in);
	in.loading = false;
	in.enabled = false;
	Check(!StepFirstPersonAfterLoad(o, in) && !o.pending, "the setting off: nothing");
	in.enabled = true;
	FirstPersonAfterLoadState v;
	in.loading = true;
	StepFirstPersonAfterLoad(v, in);
	in.loading = false;
	in.fullVr = false;
	Check(!StepFirstPersonAfterLoad(v, in) && !v.pending, "VR View: third person is a choice there, nothing");
	in.fullVr = true;

	// No load seen since the start: nothing, whatever the view.
	FirstPersonAfterLoadState n;
	Check(!StepFirstPersonAfterLoad(n, in), "no load seen: nothing");
}

void TestFirstPersonAfterKnockdown() {
	std::printf("First person again after a knockdown\n");

	using obvr::camera::FirstPersonAfterKnockdownInput;
	using obvr::camera::FirstPersonAfterKnockdownState;
	using obvr::camera::StepFirstPersonAfterKnockdown;
	using obvr::camera::kFirstPersonAfterKnockdownSeconds;
	using obvr::camera::kKnockdownViewToleranceSeconds;

	const float frame = 0.011f;
	const float past = kFirstPersonAfterKnockdownSeconds + 0.1f;
	FirstPersonAfterKnockdownInput in;
	in.enabled = true;
	in.fullVr = true;
	in.knockState = 0;
	in.thirdPerson = false;
	in.dtSeconds = frame;

	// Standing in first person, knocked down (the engine's switch to third
	// person with it), up again and left in third person: after the grace,
	// one switch, and none again.
	FirstPersonAfterKnockdownState s;
	Check(!StepFirstPersonAfterKnockdown(s, in), "standing in first person: nothing");
	in.knockState = 4;
	in.thirdPerson = true;
	Check(!StepFirstPersonAfterKnockdown(s, in) && s.down && s.beganFirstPerson,
	      "knocked down: noted, begun in first person");
	in.knockState = 3;
	Check(!StepFirstPersonAfterKnockdown(s, in), "lying: nothing");
	in.knockState = 6;
	Check(!StepFirstPersonAfterKnockdown(s, in), "getting up: nothing");
	in.knockState = 0;
	Check(!StepFirstPersonAfterKnockdown(s, in), "up, the first frame: the engine gets its grace");
	in.dtSeconds = past;
	Check(StepFirstPersonAfterKnockdown(s, in), "up and still in third person after the grace: the switch");
	Check(!s.down, "and the knockdown done with");
	Check(!StepFirstPersonAfterKnockdown(s, in), "third person on (the POV key, a mod): left alone");
	in.dtSeconds = frame;

	// An essential player at no health reads as dead while unconscious, the
	// engine's death view in third person, the knock state 0 (Look.Exhaustion
	// spares the fatigue collapse; Oblivion Combat Extender, OBVR.log.prev of
	// 2026-10-28: "switched to third person", "the death view is held
	// still", fatigue -999). Alive again and left in third person: the switch.
	// The engine's switch can come a frame before the player reads dead: the
	// view a moment before counts.
	FirstPersonAfterKnockdownState u;
	in.thirdPerson = false;
	StepFirstPersonAfterKnockdown(u, in);
	in.thirdPerson = true;
	Check(!StepFirstPersonAfterKnockdown(u, in) && !u.down, "third person a frame before: not a knockdown yet");
	in.dead = true;
	Check(!StepFirstPersonAfterKnockdown(u, in) && u.down && u.beganFirstPerson,
	      "reads dead a frame after the switch: noted, begun in first person");
	in.dtSeconds = past;
	Check(!StepFirstPersonAfterKnockdown(u, in) && u.down, "unconscious: nothing");
	in.dead = false;
	in.dtSeconds = frame;
	Check(!StepFirstPersonAfterKnockdown(u, in), "alive again: the grace");
	in.dtSeconds = past;
	Check(StepFirstPersonAfterKnockdown(u, in), "and the switch after it");
	in.dtSeconds = frame;

	// The engine's own fall comes back by itself (fall-third-person.txt):
	// nothing to do, done with.
	FirstPersonAfterKnockdownState e;
	in.thirdPerson = false;
	StepFirstPersonAfterKnockdown(e, in);
	in.knockState = 3;
	in.thirdPerson = true;
	StepFirstPersonAfterKnockdown(e, in);
	in.knockState = 0;
	in.thirdPerson = false;
	Check(!StepFirstPersonAfterKnockdown(e, in) && !e.down, "the engine back in first person by itself: nothing, done");
	in.thirdPerson = true;
	in.dtSeconds = past;
	Check(!StepFirstPersonAfterKnockdown(e, in), "a third person chosen after it: left alone");
	in.dtSeconds = frame;

	// Knocked down in third person, standing there longer than the
	// tolerance: the view was a choice, nothing after.
	FirstPersonAfterKnockdownState t;
	in.thirdPerson = true;
	in.dtSeconds = kKnockdownViewToleranceSeconds + 0.1f;
	StepFirstPersonAfterKnockdown(t, in);
	in.dtSeconds = frame;
	in.knockState = 3;
	Check(!StepFirstPersonAfterKnockdown(t, in) && t.down && !t.beganFirstPerson,
	      "knocked down in third person: noted as begun there");
	in.knockState = 0;
	in.dtSeconds = past;
	Check(!StepFirstPersonAfterKnockdown(t, in) && !t.down, "up in third person: nothing, done");
	in.dtSeconds = frame;

	// No high process (-1) is no knock: the view is read as standing.
	FirstPersonAfterKnockdownState h;
	in.knockState = -1;
	in.thirdPerson = false;
	Check(!StepFirstPersonAfterKnockdown(h, in) && !h.down && h.thirdPersonSeconds == 0.0f,
	      "no high process: not a knock");

	// While the grace or the switch waits: a menu (the mod's message box, the
	// dialogue it starts), the engine's own third person (on furniture, a
	// mount), the next knockdown - wait, and the time up counts only standing.
	FirstPersonAfterKnockdownState w;
	in.knockState = 0;
	in.thirdPerson = false;
	StepFirstPersonAfterKnockdown(w, in);
	in.knockState = 4;
	in.thirdPerson = true;
	StepFirstPersonAfterKnockdown(w, in);
	in.knockState = 0;
	in.menuIsUp = true;
	in.dtSeconds = past;
	Check(!StepFirstPersonAfterKnockdown(w, in) && w.down, "a menu up: wait");
	in.menuIsUp = false;
	in.engineOwned = true;
	Check(!StepFirstPersonAfterKnockdown(w, in) && w.down, "the engine's own third person: wait");
	in.engineOwned = false;
	in.knockState = 3;
	Check(!StepFirstPersonAfterKnockdown(w, in) && w.down && w.upSeconds == 0.0f,
	      "down again: the time up starts over");
	in.knockState = 0;
	in.dtSeconds = frame;
	Check(!StepFirstPersonAfterKnockdown(w, in), "up again: the grace again");
	in.dtSeconds = past;
	Check(StepFirstPersonAfterKnockdown(w, in), "and the switch after it");
	in.dtSeconds = frame;

	// The setting off, or VR View rather than Full VR: never, and what was
	// noted is dropped.
	FirstPersonAfterKnockdownState o;
	in.thirdPerson = false;
	StepFirstPersonAfterKnockdown(o, in);
	in.knockState = 3;
	in.thirdPerson = true;
	StepFirstPersonAfterKnockdown(o, in);
	in.enabled = false;
	in.knockState = 0;
	in.dtSeconds = past;
	Check(!StepFirstPersonAfterKnockdown(o, in) && !o.down, "the setting off: nothing, dropped");
	in.enabled = true;
	FirstPersonAfterKnockdownState v;
	in.thirdPerson = false;
	StepFirstPersonAfterKnockdown(v, in);
	in.knockState = 3;
	in.thirdPerson = true;
	StepFirstPersonAfterKnockdown(v, in);
	in.fullVr = false;
	in.knockState = 0;
	Check(!StepFirstPersonAfterKnockdown(v, in) && !v.down, "VR View: third person is a choice there, nothing");
	in.fullVr = true;
	in.dtSeconds = frame;
}

void TestIsDue() {
	std::printf("Periodic actions\n");

	using obvr::camera::IsDue;

	// 0 means off. Reaching the modulo with it would divide by zero, which is
	// the whole reason this is a function rather than an expression.
	Check(!IsDue(0, 0), "an interval of 0 is never due");
	Check(!IsDue(1, 0), "not on any frame");
	Check(!IsDue(120, 0), "however far the game has run");

	Check(IsDue(1, 1), "an interval of 1 is due every frame");
	Check(IsDue(2, 1), "really every frame");

	Check(!IsDue(119, 120), "an interval of 120 is not due at 119");
	Check(IsDue(120, 120), "is due at 120");
	Check(!IsDue(121, 120), "is not due at 121");
	Check(IsDue(240, 120), "and is due again at 240");

	// The callback counts from 1, so this case never occurs there. It is
	// checked anyway because the function is written to be usable on its own,
	// and a caller counting from 0 would get an action on its very first frame.
	Check(IsDue(0, 120), "frame 0 counts as due, which is why counting starts at 1");
}

void TestEyeAlternation() {
	std::printf("Which eye a frame belongs to\n");

	// Two places have to agree: the camera hook moves the camera to an eye,
	// and the renderer gives the finished frame to that eye. If they ever
	// disagreed the wearer would see each eye showing the other's viewpoint,
	// which is worse than no depth at all - so both ask this one function
	// rather than each deciding what "every other frame" means.
	Check(obvr::camera::IsLeftEyeFrame(0), "frame 0 is the left eye");
	Check(!obvr::camera::IsLeftEyeFrame(1), "frame 1 is the right");
	Check(obvr::camera::IsLeftEyeFrame(2), "and it alternates");

	// It has to keep alternating, including where a counter would wrap. A
	// frame count is 32 bits and a long session reaches large numbers.
	bool alternates = true;
	for (UInt32 frame = 0; frame < 1000; ++frame) {
		if (obvr::camera::IsLeftEyeFrame(frame) == obvr::camera::IsLeftEyeFrame(frame + 1)) {
			alternates = false;
			break;
		}
	}
	Check(alternates, "no two consecutive frames go to the same eye");

	// Across the wrap, where an implementation using division or a signed
	// counter would stumble.
	Check(obvr::camera::IsLeftEyeFrame(0xFFFFFFFEu) !=
	          obvr::camera::IsLeftEyeFrame(0xFFFFFFFFu),
	      "it still alternates at the top of the counter");
	Check(obvr::camera::IsLeftEyeFrame(0xFFFFFFFFu) != obvr::camera::IsLeftEyeFrame(0u),
	      "and across the wrap to zero");
}


void TestScaledEyeSeparation() {
	std::printf("Eye separation scaling\n");

	using obvr::camera::kMaxEyeSeparationScale;
	using obvr::camera::kMinEyeSeparationScale;
	using obvr::camera::ScaledEyeHalfSeparation;

	// 2.17 Oblivion units is what the 62 mm headset this was built against
	// reports as half its separation, so the numbers below read as the real
	// thing rather than as round inventions.
	constexpr float kHalf = 2.17f;

	// The default. Exactly the figure the tracker reported, untouched - the
	// geometrically true case almost every session runs in.
	Check(ScaledEyeHalfSeparation(kHalf, 1.0f) == kHalf, "a scale of 1 changes nothing");

	// The depth boost this exists for, and the flattening below 1. Both are
	// plain multiplication once the value has passed the checks.
	Check(ScaledEyeHalfSeparation(kHalf, 2.0f) == kHalf * 2.0f, "a scale of 2 doubles it");
	Check(ScaledEyeHalfSeparation(kHalf, 1.1f) == kHalf * 1.1f,
	      "the popular mild boost multiplies through");
	Check(ScaledEyeHalfSeparation(kHalf, 0.5f) == kHalf * 0.5f,
	      "below 1 flattens rather than being rejected");

	// The clamps. A positive number is a deliberate choice, so it is pulled to
	// the nearest sane value rather than ignored.
	Check(ScaledEyeHalfSeparation(kHalf, 0.1f) == kHalf * kMinEyeSeparationScale,
	      "a tiny positive scale is clamped up to the floor");
	Check(ScaledEyeHalfSeparation(kHalf, 10.0f) == kHalf * kMaxEyeSeparationScale,
	      "a huge scale is clamped down to the ceiling");
	Check(ScaledEyeHalfSeparation(kHalf, std::numeric_limits<float>::infinity()) ==
	          kHalf * kMaxEyeSeparationScale,
	      "infinity is just a huge scale and gets the ceiling");

	// The values nobody can have meant. Zero would stack both eyes in one
	// place, a negative scale would cross them, and NaN is what arithmetic on
	// garbage produces - all of them keep the measured truth instead. Zero is
	// also what ReadFloat returns for a word in the INI, so a typo lands here
	// and not on the floor clamp.
	Check(ScaledEyeHalfSeparation(kHalf, 0.0f) == kHalf, "zero falls back to the truth");
	Check(ScaledEyeHalfSeparation(kHalf, -1.0f) == kHalf, "a negative scale falls back too");
	Check(ScaledEyeHalfSeparation(kHalf, -std::numeric_limits<float>::infinity()) == kHalf,
	      "negative infinity likewise");
	Check(ScaledEyeHalfSeparation(kHalf, std::numeric_limits<float>::quiet_NaN()) == kHalf,
	      "NaN falls back to the truth rather than poisoning the offset");

	// No headset yet means no separation to scale. The caller's fallback is
	// the flat picture, and no multiplier may invent depth out of it.
	Check(ScaledEyeHalfSeparation(0.0f, 2.0f) == 0.0f,
	      "a separation of 0 stays 0 whatever the scale");
}

void TestBackBufferEye() {
	std::printf("Which eye the back buffer's picture belongs to\n");

	using obvr::camera::BackBufferEyeIsLeft;

	// From the camera hook, which runs before the frame is drawn. The back
	// buffer holds the previous frame, drawn from the previous camera
	// position, which under alternate eyes is the other eye.
	Check(!BackBufferEyeIsLeft(true, false),
	      "before drawing, a left-eye frame finds the right eye's picture waiting");
	Check(BackBufferEyeIsLeft(false, false), "and a right-eye frame finds the left eye's");

	// From a hook at the end of the frame, where the picture is the one just
	// drawn.
	Check(BackBufferEyeIsLeft(true, true), "after drawing, a left-eye frame holds the left");
	Check(!BackBufferEyeIsLeft(false, true), "and a right-eye frame holds the right");

	// The whole point of the function, said as one property: moving the
	// submit from one end of the frame to the other inverts the answer. That
	// is why this is a named function rather than an expression at the call
	// site - the expression was written once, and when the submit moved it
	// would have kept quietly meaning the opposite.
	//
	// The failure is not a lost depth cue but an inverted one: each eye shown
	// the other eye's viewpoint, which the eyes cannot fuse. It was reported
	// from a headset as a picture that would not hold still.
	for (int eye = 0; eye < 2; ++eye) {
		const bool isLeft = eye == 0;
		Check(BackBufferEyeIsLeft(isLeft, true) != BackBufferEyeIsLeft(isLeft, false),
		      "moving the submit across the frame inverts which eye the picture is for");
	}
}

void TestFrameClock() {
	std::printf("Frame clock\n");

	// A counter that ticks a million times a second, so one tick is one
	// microsecond and every number below reads directly as a duration.
	constexpr long long kPerSecond = 1000000;
	obvr::camera::FrameClock clock;

	// Nothing to measure against on the first call. Returning some invented
	// frame time would be worse than saying so: the caller treats 0 as "no
	// timing" and skips smoothing for that one frame.
	Check(clock.Tick(5000000, kPerSecond) == 0.0f, "the first reading reports no frame time");

	const float sixtyFps = clock.Tick(5000000 + 16667, kPerSecond);
	Check(sixtyFps > 0.0166f && sixtyFps < 0.0167f, "16667 microseconds is about a 60 fps frame");

	const float thirtyFps = clock.Tick(5000000 + 16667 + 33333, kPerSecond);
	Check(thirtyFps > 0.0333f && thirtyFps < 0.0334f, "and 33333 is about a 30 fps one");

	// A frequency of 0 would divide by zero. It should not happen, but the
	// value comes from an API call rather than from OBVR.
	Check(clock.Tick(6000000, 0) == 0.0f, "a frequency of 0 reports no frame time");
}

void TestFrameClockGaps() {
	std::printf("Frame clock, pauses and oddities\n");

	constexpr long long kPerSecond = 1000000;
	obvr::camera::FrameClock clock;
	clock.Tick(0, kPerSecond);

	// A loading screen, an alt-tab or a breakpoint. Fed unclamped into an
	// exponential approach, a gap of seconds covers the whole remaining
	// distance in one step - so the smoothing would vanish precisely on the
	// first frame back, which is the one frame where a jump is most visible.
	const float afterPause = clock.Tick(30 * kPerSecond, kPerSecond);
	Check(afterPause == obvr::camera::FrameClock::kMaxDeltaSeconds,
	      "a pause of 30 seconds is reported as the maximum, not as 30 seconds");

	// Recovery has to be immediate: the frame after the pause is measured
	// against the pause, not against the frame before it.
	const float next = clock.Tick(30 * kPerSecond + 16667, kPerSecond);
	Check(next > 0.0166f && next < 0.0167f, "the frame after a pause is measured normally");

	// The counter is monotonic, so this means a stale reading rather than
	// time running backwards. A negative frame time would run the smoothing
	// the wrong way.
	Check(clock.Tick(0, kPerSecond) == 0.0f, "a reading that went backwards reports nothing");

	// Two frames so close together that the counter has not moved.
	clock.Tick(40 * kPerSecond, kPerSecond);
	Check(clock.Tick(40 * kPerSecond, kPerSecond) == 0.0f,
	      "two readings at the same tick report nothing");

	// After a reset the next call is a first call again.
	obvr::camera::FrameClock reset;
	reset.Tick(1000, kPerSecond);
	reset.Reset();
	Check(reset.Tick(2000, kPerSecond) == 0.0f, "after a reset the next reading is a first one");
}

}  // namespace

void TestDeliverFrame() {
	std::printf("How a frame reaches the headset\n");

	using obvr::camera::DeliverFrame;
	using obvr::camera::FrameDelivery;

	using obvr::camera::kWorldlessBridgeFrames;

	// Nothing drew the world for long enough that this is a presentation, not
	// a stray frame. Videos, loading screens and the main menu are this case,
	// and the menu setting must not reach them: there is no world behind them
	// for a menu to hang in front of.
	for (int world = 0; world < 2; ++world) {
		for (int held = 0; held < 2; ++held) {
			Check(DeliverFrame(false, false, world != 0, held != 0,
			                   kWorldlessBridgeFrames) == FrameDelivery::Cinema,
			      "a sustained flat presentation is the cinema screen, whatever the setting");
		}
	}

	// The world is being drawn and nothing is in front of it.
	for (int world = 0; world < 2; ++world) {
		Check(DeliverFrame(true, false, world != 0, true, 0) == FrameDelivery::Stereo,
		      "a camera pass with no menu is stereo, whatever the setting");
	}

	// Menus=cinema, which is what OBVR has always done and stays the default.
	// The case the old flicker came from: Oblivion keeps drawing the world
	// behind an open menu but not on every frame, so before the menu was asked
	// about, the delivery changed with the camera - full stereo world one
	// frame, a small flat rectangle in black the next.
	Check(DeliverFrame(true, true, false, true, 0) == FrameDelivery::Cinema,
	      "a menu on the cinema screen stays there even when the world was drawn");
	Check(DeliverFrame(false, true, false, true, 0) == FrameDelivery::Cinema,
	      "and on the frames it was not");

	// Menus=world. The world is delivered in stereo and the menu reaches the
	// headset as its own overlay.
	Check(DeliverFrame(true, true, true, true, 0) == FrameDelivery::Stereo,
	      "a menu in the world is a stereo frame when the world was drawn");

	// The flow that makes it possible at all. Falling back to the cinema
	// screen here is the flicker, in its new clothes.
	Check(DeliverFrame(false, true, true, true, 0) == FrameDelivery::HeldStereo,
	      "and holds the last pair on the frames the world was not drawn");

	// Nothing captured yet - the main menu, or a menu opened before the first
	// dual frame. A picture beats the test pattern.
	Check(DeliverFrame(false, true, true, false, 0) == FrameDelivery::Cinema,
	      "with no pair to hold, the cinema screen is the only honest picture");

	// The same frame with a menu the laser works (the main menu, not a
	// loading screen): the eyes black on the held pose, the menu on the
	// overlay quad (2026-10-21, the buttons after a step).
	Check(DeliverFrame(false, true, true, false, 0, true) == FrameDelivery::CinemaOverlay,
	      "the main menu with nothing to hold goes to the overlay quad when asked");
	Check(DeliverFrame(false, true, true, true, 0, true) == FrameDelivery::HeldStereo,
	      "with a pair to hold, the overlay ask changes nothing - the pair is held, the menu on the quad already");
	Check(DeliverFrame(false, true, false, false, 0, true) == FrameDelivery::Cinema,
	      "menus on the cinema screen by setting stay there whatever the ask");
	Check(DeliverFrame(true, true, true, false, 0, true) == FrameDelivery::Stereo,
	      "a camera pass under the menu is stereo whatever the ask");
	for (int held = 0; held < 2; ++held) {
		Check(DeliverFrame(false, false, true, held != 0, kWorldlessBridgeFrames, true) == FrameDelivery::Cinema,
		      "no menu at all: the ask means nothing, a video or a loading screen keeps the cinema screen");
	}
	Check(DeliverFrame(false, true, true, false, 0, false) == FrameDelivery::Cinema,
	      "the loading menu (the caller's no) keeps the cinema screen");

	// The properties, said once rather than case by case, with the streak past
	// the bridge so no stray-frame grace muddies them.
	for (int pass = 0; pass < 2; ++pass) {
		for (int menu = 0; menu < 2; ++menu) {
			for (int world = 0; world < 2; ++world) {
				for (int held = 0; held < 2; ++held) {
					const FrameDelivery delivery =
						DeliverFrame(pass != 0, menu != 0, world != 0, held != 0,
					                 kWorldlessBridgeFrames);

					// Holding requires something held. This is the one that
					// keeps the main menu off the held path.
					if (delivery == FrameDelivery::HeldStereo) {
						Check(held != 0, "a held delivery never happens with nothing held");
						Check(menu != 0 && world != 0,
						      "and only ever for a menu asked to hang in the world");
					}

					// The setting reaches menu frames and nothing else, so
					// turning it on cannot change what a video does.
					if (menu == 0) {
						Check(delivery == DeliverFrame(pass != 0, false, !(world != 0),
						                               held != 0, kWorldlessBridgeFrames),
						      "with no menu open the setting changes nothing");
					}
				}
			}
		}
	}
}

void TestWorldlessBridge() {
	std::printf("The stray frames with no world in them\n");

	using obvr::camera::DeliverFrame;
	using obvr::camera::FrameDelivery;
	using obvr::camera::kWorldlessBridgeFrames;

	// A stray frame with the world simply not drawn - the seam that closes a
	// menu, the gap a dialogue's exit transition leaves. By every other rule
	// that is the cinema screen, and it flashed up as exactly that: black bars
	// mid-close once, a split-second grey flash at every dialogue's end later.
	for (UInt32 streak = 0; streak < kWorldlessBridgeFrames; ++streak) {
		Check(DeliverFrame(false, false, true, true, streak) == FrameDelivery::HeldStereo,
		      "a stray worldless frame inside the bridge holds the pair");
	}

	// The bridge ends where a flat presentation begins - a video or a loading
	// screen reached this way must still be shown, not held over forever.
	Check(DeliverFrame(false, false, true, true, kWorldlessBridgeFrames) ==
	          FrameDelivery::Cinema,
	      "the frame past the bridge is the screen, so a video still shows");
	Check(DeliverFrame(false, false, true, true, kWorldlessBridgeFrames + 5) ==
	          FrameDelivery::Cinema,
	      "and it stays the screen from then on");

	// Nothing to hold: a stray falls back to the screen like any other frame.
	Check(DeliverFrame(false, false, true, false, 0) == FrameDelivery::Cinema,
	      "a stray with no pair held is still the screen");

	// The bridge does not reach a frame that drew a world - that is stereo on
	// its own merits and needs no help.
	Check(DeliverFrame(true, false, true, true, 0) == FrameDelivery::Stereo,
	      "a world render outranks the bridge");

	// Nor does it change a menu frame, which is decided before it.
	Check(DeliverFrame(false, true, true, true, kWorldlessBridgeFrames) ==
	          FrameDelivery::HeldStereo,
	      "a menu still held is held for its own reason, streak or no streak");
	Check(DeliverFrame(false, true, false, true, 0) == FrameDelivery::Cinema,
	      "and a menu on the cinema screen stays there, bridge or not");

	// The sequences as the game actually runs them, with the streak threaded
	// the way CameraHook threads it: read before the frame, advanced after.
	// First the menu close, then the dialogue exit, then a video - the two
	// bridged flows and the one that must not be.
	struct Step {
		bool cameraPass;
		bool menuIsUp;
		FrameDelivery expected;
		const char* what;
	};
	const Step steps[] = {
		{true, false, FrameDelivery::Stereo, "playing"},
		{true, true, FrameDelivery::Stereo, "the frame the menu opens on still drew a world"},
		{false, true, FrameDelivery::HeldStereo, "then the menu holds"},
		{false, true, FrameDelivery::HeldStereo, "and keeps holding"},
		{false, false, FrameDelivery::HeldStereo, "the closing seam holds rather than flashes"},
		{true, false, FrameDelivery::Stereo, "and the world is back"},
		{false, false, FrameDelivery::HeldStereo,
		 "a dialogue's exit gap is bridged rather than flashed"},
		{false, false, FrameDelivery::HeldStereo, "even two frames of it"},
		{true, false, FrameDelivery::Stereo, "and play resumes"},
		{false, false, FrameDelivery::HeldStereo, "a video's first frame is bridged"},
		{false, false, FrameDelivery::HeldStereo, "its second too"},
		{false, false, FrameDelivery::HeldStereo, "its third too"},
		{false, false, FrameDelivery::Cinema, "then the video takes the screen"},
		{false, false, FrameDelivery::Cinema, "and keeps it"},
	};
	UInt32 streak = 0;
	for (const Step& step : steps) {
		const FrameDelivery delivery =
			DeliverFrame(step.cameraPass, step.menuIsUp, true, true, streak);
		const bool worldless = !step.cameraPass && !step.menuIsUp;
		streak = worldless ? streak + 1 : 0;
		Check(delivery == step.expected, step.what);
	}
}

void TestMenuDressingWindow() {
	std::printf("Which held menus wear the pause dressing\n");

	using obvr::camera::kMenuDressingWindowFrames;
	using obvr::camera::MenuDressingWanted;

	// A pause menu stops the world on the spot: its held frames begin within
	// a frame or two of the menu opening.
	Check(MenuDressingWanted(0), "a menu holding on its opening frame is dressed");
	Check(MenuDressingWanted(1), "and one frame later");
	Check(MenuDressingWanted(kMenuDressingWindowFrames), "up to the window's edge");

	// A dialogue is also a menu, but its held frames are the exit fade, long
	// after the DialogMenu opened - dressing those painted the fade sepia,
	// seen as a washed-grey half second at the end of every conversation.
	Check(!MenuDressingWanted(kMenuDressingWindowFrames + 1),
	      "held frames past the window go undressed");
	Check(!MenuDressingWanted(3600), "a dialogue's exit fade, minutes in, goes undressed");
}

void TestLiveMenuAvailability() {
	std::printf("When the live 3D pause-menu world is complete enough to run\n");

	using obvr::camera::LiveMenuBackgroundCanRun;

	// Nine independent gates means 512 possible combinations. Exercise
	// all of them: only the all-on combination may clear Oblivion's static
	// background byte and cause two extra world renders per menu frame.
	for (int bits = 0; bits < 512; ++bits) {
		const bool enabled = (bits & 1) != 0;
		const bool rendering = (bits & 2) != 0;
		const bool showMenus = (bits & 4) != 0;
		const bool headset = (bits & 8) != 0;
		const bool dual = (bits & 16) != 0;
		const bool world = (bits & 32) != 0;
		const bool overlay = (bits & 64) != 0;
		const bool between = (bits & 128) != 0;
		const bool standIn = (bits & 256) != 0;
		const bool expected = enabled && rendering && showMenus && headset && dual && world &&
		                      overlay && between && standIn;
		if (LiveMenuBackgroundCanRun(enabled, rendering, showMenus, headset, dual, world,
		                                 overlay, between, standIn) !=
		    expected) {
			Check(false, "one of the 512 live-menu gate combinations disagrees");
			return;
		}
	}
	Check(true, "all 512 live-menu gate combinations agree");
}

void TestMenuFrameDressing() {
	std::printf("How held and live-stereo menu frames are dressed\n");

	using obvr::camera::FrameDelivery;
	using obvr::camera::kMenuDressingWindowFrames;
	using obvr::camera::MenuDressingForFrame;

	const FrameDelivery deliveries[] = {
		FrameDelivery::Stereo,
		FrameDelivery::Cinema,
		FrameDelivery::HeldStereo,
	};
	const UInt32 ages[] = {0, kMenuDressingWindowFrames + 1};

	// Every combination is meaningful here. In particular, a fresh live pair
	// takes the sepia shader for the whole menu - every new capture replaces
	// it - but must always refuse the held pair's black border.
	for (FrameDelivery delivery : deliveries) {
		for (int menu = 0; menu < 2; ++menu) {
			for (int live = 0; live < 2; ++live) {
				for (UInt32 age : ages) {
					for (int shade = 0; shade < 2; ++shade) {
						for (int border = 0; border < 2; ++border) {
							for (int dialog = 0; dialog < 2; ++dialog) {
							const auto decision = MenuDressingForFrame(
								delivery, menu != 0, live != 0, age, shade != 0,
								border != 0, dialog != 0);
							const bool menuUp = menu != 0;
							const bool mayDress = menuUp && dialog == 0;
							const bool held = delivery == FrameDelivery::HeldStereo;
							const bool liveStereo = delivery == FrameDelivery::Stereo && live != 0;
							const bool heldEligible = held && age <= kMenuDressingWindowFrames;
							const bool expectedShade =
								mayDress && (heldEligible || liveStereo) && shade != 0;
							const bool expectedBorder = mayDress && heldEligible && border != 0;
							if (decision.shade != expectedShade ||
							    decision.singleBorder != expectedBorder) {
								Check(false, "one menu-dressing flow disagrees");
								return;
							}
							}
						}
					}
				}
			}
		}
	}
	Check(true, "all held, live, flat, stale and disabled dressing flows agree");
}

void TestCinemaLoadingShade() {
	std::printf("Which flat presentations receive the loading-screen shade\n");

	using obvr::camera::CinemaLoadingShadeWanted;
	using obvr::camera::FrameDelivery;
	const FrameDelivery deliveries[] = {
		FrameDelivery::Stereo,
		FrameDelivery::Cinema,
		FrameDelivery::HeldStereo,
	};

	for (FrameDelivery delivery : deliveries) {
		for (int loading = 0; loading < 2; ++loading) {
			for (int enabled = 0; enabled < 2; ++enabled) {
				const bool expected = delivery == FrameDelivery::Cinema && loading != 0 &&
				                      enabled != 0;
				Check(CinemaLoadingShadeWanted(delivery, loading != 0, enabled != 0) ==
				          expected,
				      "every delivery, loading-state and INI-switch flow agrees");
			}
		}
	}
}

void TestHeldLoadingBlack() {
	std::printf("Which held frames go black behind a loading screen\n");

	using obvr::camera::FrameDelivery;
	using obvr::camera::HeldLoadingBlackWanted;
	const FrameDelivery deliveries[] = {
		FrameDelivery::Stereo,
		FrameDelivery::Cinema,
		FrameDelivery::HeldStereo,
		FrameDelivery::CinemaOverlay,
	};
	bool agree = true;
	for (FrameDelivery delivery : deliveries) {
		for (int loading = 0; loading < 2; ++loading) {
			for (int enabled = 0; enabled < 2; ++enabled) {
				const bool expected = delivery == FrameDelivery::HeldStereo && loading != 0 && enabled != 0;
				agree = agree && HeldLoadingBlackWanted(delivery, loading != 0, enabled != 0) == expected;
			}
		}
	}
	Check(agree, "only a held pair during a load with the switch on: the frozen world (and the hand in it) "
	             "never behind the loading art; the cinema's flat copy carries the art itself and is left");
}

void TestDialogMenuEpisode() {
	std::printf("Dialogue identity through its exit transition\n");
	using obvr::camera::DialogMenuEpisode;
	for (UInt32 mask = 0; mask < 8; ++mask) {
		const bool previous = (mask & 1) != 0;
		const bool menu = (mask & 2) != 0;
		const bool observed = (mask & 4) != 0;
		Check(DialogMenuEpisode(previous, menu, observed) ==
		          (menu && (previous || observed)),
		      "every prior-state, menu-mode and observed-dialog flow agrees");
	}
	Check(!DialogMenuEpisode(false, false, true),
	      "outside menu mode even a stale dialogue id is not an episode");
	Check(!DialogMenuEpisode(false, true, false),
	      "an ordinary menu does not become a dialogue");
	Check(DialogMenuEpisode(false, true, true),
	      "seeing DialogMenu begins the episode");
	Check(DialogMenuEpisode(true, true, false),
	      "a transient empty active-menu reading keeps the episode");
	Check(DialogMenuEpisode(true, true, false),
	      "a child or exit menu cannot reclassify the dialogue as a pause menu");
	Check(!DialogMenuEpisode(true, false, false),
	      "leaving menu mode ends the episode");
}

void TestMenuWorldProbe() {
	std::printf("When the menu-world probe runs its self-initiated render\n");

	using obvr::camera::FrameDelivery;
	using obvr::camera::kMenuWorldProbeAttempts;
	using obvr::camera::MenuWorldProbeWanted;

	// The flows that run: the probe is asked for, the engine's own render is
	// stopped - a held menu frame, or the cinema fallback a headless run
	// lands in when a sleeping headset never arms stereo - and the episode's
	// budget is not spent.
	Check(MenuWorldProbeWanted(true, FrameDelivery::HeldStereo, true, kMenuWorldProbeAttempts),
	      "a held menu frame with budget runs the probe");
	Check(MenuWorldProbeWanted(true, FrameDelivery::HeldStereo, true, 1),
	      "down to the last attempt");
	Check(MenuWorldProbeWanted(true, FrameDelivery::Cinema, true, kMenuWorldProbeAttempts),
	      "a cinema menu frame sits on the same stopped render - the headless case");

	// Off means off, whatever the frame looks like.
	Check(!MenuWorldProbeWanted(false, FrameDelivery::HeldStereo, true, kMenuWorldProbeAttempts),
	      "switched off, nothing runs");

	// A stereo frame's world was just drawn by the engine - there is nothing
	// to ask a self-initiated render.
	Check(!MenuWorldProbeWanted(true, FrameDelivery::Stereo, true, kMenuWorldProbeAttempts),
	      "a stereo frame has a world already");

	// A held frame can also be a bridged stray with no menu near it - the
	// seam that closes a menu, a dialogue's exit gap. Probing those would
	// draw over a back buffer mid-transition for a question about menus.
	Check(!MenuWorldProbeWanted(true, FrameDelivery::HeldStereo, false, kMenuWorldProbeAttempts),
	      "a bridged stray frame with no menu is left alone");

	// The budget is the difference between a measurement and a mechanism.
	Check(!MenuWorldProbeWanted(true, FrameDelivery::HeldStereo, true, 0),
	      "a spent budget ends the episode's probing");
}

void TestWorldControlProbe() {
	std::printf("When the probe runs its control on an ordinary world frame\n");

	using obvr::camera::WorldControlProbeWanted;

	// The one flow that runs: asked for, no menu, the engine drew this frame,
	// and the budget is not spent.
	Check(WorldControlProbeWanted(true, false, true, 3), "a world frame with budget runs it");
	Check(WorldControlProbeWanted(true, false, true, 1), "down to the last attempt");

	// Off means off.
	Check(!WorldControlProbeWanted(false, false, true, 3), "switched off, nothing runs");

	// A menu frame is the thing being controlled FOR, so it can never be the
	// control - that is the whole point of the pairing.
	Check(!WorldControlProbeWanted(true, true, true, 3),
	      "a menu frame is the measurement, not its control");

	// Without a camera pass the engine did not draw this frame either, so a
	// zero here would prove nothing about the moment the call is made from.
	Check(!WorldControlProbeWanted(true, false, false, 3),
	      "a frame the engine did not draw cannot control for one it did");

	// Each control costs an entire wasted world render.
	Check(!WorldControlProbeWanted(true, false, true, 0), "a spent budget stops it");
}

void TestMenuLiveBackground() {
	std::printf("When a menu frame needs OBVR to stand in for the camera pass\n");

	using obvr::camera::MenuFrameNeedsCameraStandIn;

	// The one flow that runs, and the persuasion minigame is measured to be
	// exactly it: dual pass, a menu is up, a headset is delivering poses, the
	// camera hook has left a base to build on, this frame has not armed one
	// already, and no camera pass ran - so the world the engine is drawing as
	// this is called would otherwise be discarded for a held still.
	Check(MenuFrameNeedsCameraStandIn(true, true, true, true, true, false, false),
	      "a menu frame the engine is drawing, with no camera pass, is armed");

	// Switched off from the INI. Not a matter of taste - this is the newest
	// code in the plugin, and taking it out of the picture without a rebuild
	// is what turns a bad session into a bisection.
	Check(!MenuFrameNeedsCameraStandIn(false, true, true, true, true, false, false),
	      "switched off, the held still comes back and nothing is armed");

	// Alternate eyes has no second capture to fill - it would submit one fresh
	// eye beside one stale one.
	Check(!MenuFrameNeedsCameraStandIn(true, false, true, true, true, false, false),
	      "only the dual pass captures a pair this way");

	// An ordinary world frame has a camera pass of its own.
	Check(!MenuFrameNeedsCameraStandIn(true, true, false, true, true, false, false),
	      "a frame with no menu needs no stand-in");

	// Without poses there is no head to draw from, and drawing from where the
	// head now is was the entire point.
	Check(!MenuFrameNeedsCameraStandIn(true, true, true, false, true, false, false),
	      "no headset, no pose to arm the frame with");

	// The main menu is exactly this: a menu before the first world render, so
	// no transform the game wrote has ever been seen.
	Check(!MenuFrameNeedsCameraStandIn(true, true, true, true, false, false, false),
	      "no camera base yet - the main menu - falls back");

	// The 2D pass runs more than once per frame; each entry would otherwise
	// arm its own frame.
	Check(!MenuFrameNeedsCameraStandIn(true, true, true, true, true, true, false),
	      "once per frame, however often the 2D pass runs");

	// A menu frame whose camera pass did run is already an ordinary stereo
	// frame. A dialogue is measured to be one, which is why dialogues always
	// looked right while the persuasion menu did not.
	Check(!MenuFrameNeedsCameraStandIn(true, true, true, true, true, false, true),
	      "the camera pass ran already - stand aside");
}

void TestStereoEyeStep() {
	std::printf("Where each eye sits, and how far apart they end up\n");

	using obvr::camera::EyeStep;
	using obvr::camera::StereoEyeStep;

	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	// Left first: the camera steps left, then the whole separation back right.
	const EyeStep left = StereoEyeStep(2.0f, true);
	Check(Near(left.toFirstEye, -2.0f), "the left eye sits left of centre");
	Check(Near(left.toSecondEye, 4.0f), "and the step to the right eye crosses the whole gap");

	// Right first is the mirror of it.
	const EyeStep right = StereoEyeStep(2.0f, false);
	Check(Near(right.toFirstEye, 2.0f), "the right eye sits right of centre");
	Check(Near(right.toSecondEye, -4.0f), "and the step to the left eye crosses back");

	// The invariant, and the reason this function exists at all. The second
	// eye must land exactly opposite the first - a copy of this arithmetic
	// with the shift's sign backwards put both eyes on the same side, the
	// second three half-separations out, and it was months before anything
	// switched that path on and showed it.
	Check(Near(left.toFirstEye + left.toSecondEye, -left.toFirstEye),
	      "left first: the second eye lands opposite the first");
	Check(Near(right.toFirstEye + right.toSecondEye, -right.toFirstEye),
	      "right first: the second eye lands opposite the first");

	// However far apart they are, they are that far apart both ways round.
	Check(Near(left.toSecondEye, -right.toSecondEye),
	      "the two orders are mirror images, not different separations");

	// No separation is a valid answer - it is what an eye scale of zero asks
	// for - and it must not become a step to somewhere else.
	const EyeStep none = StereoEyeStep(0.0f, true);
	Check(Near(none.toFirstEye, 0.0f) && Near(none.toSecondEye, 0.0f),
	      "no separation moves neither eye");
}

void TestCrosshair() {
	std::printf("Where the crosshair hangs, and how big it is there\n");

	using obvr::camera::CrosshairPlacement;
	using obvr::camera::CrosshairCaptureWanted;
	using obvr::camera::CrosshairOnlyWhenNeededApplies;
	using obvr::camera::CrosshairWanted;
	using obvr::camera::PlaceCrosshair;

	// Not called "near": windef.h defines that as an empty macro, and the
	// calls below then expand to nothing at all.
	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	using obvr::camera::CrosshairVisibility;

	// The plain case, spelled out once: switched on, the world was drawn, no
	// menu over it, and the "only when needed" option off.
	const auto Plain = [](bool enabled, bool worldFrame, bool menuIsUp) {
		CrosshairVisibility v;
		v.enabled = enabled;
		v.worldFrame = worldFrame;
		v.menuIsUp = menuIsUp;
		return v;
	};

	Check(CrosshairWanted(Plain(true, true, false)),
	      "on, on a world frame, the crosshair is shown");

	// Off is off - and off is the default, because Oblivion draws its own
	// unless bCrossHair is 0 and two crosshairs are worse than one.
	Check(!CrosshairWanted(Plain(false, true, false)), "switched off, nothing is shown");

	// The world was not redrawn: over a held picture an aiming point lies.
	Check(!CrosshairWanted(Plain(true, false, false)), "no world frame, no crosshair");
	Check(!CrosshairWanted(Plain(false, false, false)), "off and no world frame agree");

	// A menu is up. This is the flow the first version got wrong by folding it
	// into worldFrame: with Menus=world a dialogue is delivered in stereo, so
	// the world frame is real and the menu is real at the same time, and the
	// crosshair hung there through every conversation.
	Check(!CrosshairWanted(Plain(true, true, true)),
	      "a menu over a live world hides the crosshair");
	Check(!CrosshairWanted(Plain(true, false, true)), "a menu over a held world hides it too");
	Check(!CrosshairWanted(Plain(false, true, true)), "off and a menu agree");

	// ---- only when needed ---------------------------------------------------
	//
	// A crosshair is an aiming aid, and also a small bright thing permanently in
	// the middle of the view. This option keeps it out of the way until it is
	// doing its job.
	const auto Needed = [](bool thirdPerson, bool aimedAt, bool weapon) {
		CrosshairVisibility v;
		v.enabled = true;
		v.worldFrame = true;
		v.menuIsUp = false;
		v.onlyWhenNeeded = true;
		v.thirdPerson = thirdPerson;
		v.somethingAimedAt = aimedAt;
		v.weaponDrawn = weapon;
		return v;
	};

	Check(!CrosshairWanted(Needed(false, false, false)),
	      "walking around in first person with nothing to aim at hides it");
	Check(CrosshairWanted(Needed(false, true, false)),
	      "something activatable under it brings it back");
	Check(CrosshairWanted(Needed(false, false, true)), "so does drawing a weapon");
	Check(CrosshairWanted(Needed(false, true, true)), "and both at once, without arguing");
	{
		CrosshairVisibility arrow = Needed(false, false, false);
		arrow.aiming = true;
		Check(CrosshairWanted(arrow), "an arrow on the string by hand brings it back");
		arrow.enabled = false;
		Check(!CrosshairWanted(arrow), "but not with the crosshair switched off");
		arrow.enabled = true;
		arrow.menuIsUp = true;
		Check(!CrosshairWanted(arrow), "nor under a menu");
	}

	// Full VR in first person (Nadi, 2026-10-28: "das soll nurnoch kommen bei
	// bogen und pfeil gezogen ... oder wenn target spells ausgerüstet ...
	// tooltips sind davon nicht beeinflusst"): only an aim asks for it - an
	// arrow on the string, a target spell at the raised casting hand.
	{
		CrosshairVisibility hands = Needed(false, false, true);
		hands.handMode = true;
		Check(!CrosshairWanted(hands), "Full VR: a drawn weapon alone no longer brings it");
		hands.somethingAimedAt = true;
		Check(!CrosshairWanted(hands),
		      "Full VR: nor something under the laser (its tooltip comes on its own, CrosshairContentWanted)");
		Check(obvr::camera::CrosshairContentWanted(CrosshairWanted(hands), true, true, false, false, false) ==
		          obvr::camera::CrosshairContent::CapturedHudCentre,
		      "Full VR: the tooltip over a target is still shown");
		hands.aiming = true;
		Check(CrosshairWanted(hands), "Full VR: an aim brings it - the bow drawn or a target spell raised");
		hands.aiming = false;
		hands.somethingAimedAt = false;
		hands.sneaking = true;
		Check(!CrosshairWanted(hands),
		      "Full VR: sneaking no longer brings it (Nadi, 2026-10-28: \"auch hier crosshair WEG\") - the vignette tells it");
		hands.sneakAsEye = true;
		Check(CrosshairWanted(hands), "Full VR, SneakIndicator=eye: the quad carries the game's eye, above the view");
		hands.sneaking = false;
		Check(!CrosshairWanted(hands), "and only while sneaking");
		hands.sneakAsEye = false;
		hands.sneaking = false;
		hands.thirdPerson = true;
		hands.weaponDrawn = true;
		Check(CrosshairWanted(hands), "Full VR in third person keeps the rule it had: a drawn weapon shows it");
		CrosshairVisibility always = Needed(false, false, false);
		always.handMode = true;
		always.onlyWhenNeeded = false;
		Check(CrosshairWanted(always), "only-when-needed switched off: always, Full VR or not");
	}

	// Sneaking: the centre is the game's sneak eye, which must stay in view
	// with the weapon away and nothing aimed at - in either view.
	for (UInt32 mask = 0; mask < 8; ++mask) {
		CrosshairVisibility v = Needed((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0);
		v.sneaking = true;
		Check(CrosshairWanted(v), "sneaking always shows the centre, whatever else is true");
		v.menuIsUp = true;
		Check(!CrosshairWanted(v), "but not over a menu");
		v.menuIsUp = false;
		v.enabled = false;
		Check(!CrosshairWanted(v), "and not with the crosshair switched off");
	}

	// The visible main setting applies to both points of view.
	Check(!CrosshairWanted(Needed(true, false, false)),
	      "the main only-when-needed switch also restricts third person");

	const auto NeededThird = [](bool aimedAt, bool weapon) {
		CrosshairVisibility v;
		v.enabled = true;
		v.worldFrame = true;
		v.menuIsUp = false;
		v.onlyWhenNeeded = false;
		v.onlyWhenNeededThirdPerson = true;
		v.thirdPerson = true;
		v.somethingAimedAt = aimedAt;
		v.weaponDrawn = weapon;
		return v;
	};

	Check(!CrosshairWanted(NeededThird(false, false)),
	      "with its own switch on, third person hides it too");
	Check(CrosshairWanted(NeededThird(true, false)), "and a target brings it back");
	Check(CrosshairWanted(NeededThird(false, true)), "and so does a drawn weapon");

	// The legacy third-person switch can add a restriction, but never cancels
	// the main restriction selected in the settings menu.
	CrosshairVisibility firstOnly;
	firstOnly.enabled = true;
	firstOnly.worldFrame = true;
	firstOnly.onlyWhenNeeded = true;
	firstOnly.onlyWhenNeededThirdPerson = false;

	firstOnly.thirdPerson = false;
	Check(!CrosshairWanted(firstOnly), "restricted in first person");
	firstOnly.thirdPerson = true;
	Check(!CrosshairWanted(firstOnly), "and still restricted in third person");

	CrosshairVisibility thirdOnly = firstOnly;
	thirdOnly.onlyWhenNeeded = false;
	thirdOnly.onlyWhenNeededThirdPerson = true;

	thirdOnly.thirdPerson = true;
	Check(!CrosshairWanted(thirdOnly), "restricted in third person");
	thirdOnly.thirdPerson = false;
	Check(CrosshairWanted(thirdOnly), "while the added third-person switch leaves first alone");

	for (UInt32 mask = 0; mask < 256; ++mask) {
		CrosshairVisibility all;
		all.enabled = (mask & 1) != 0;
		all.worldFrame = (mask & 2) != 0;
		all.menuIsUp = (mask & 4) != 0;
		all.onlyWhenNeeded = (mask & 8) != 0;
		all.onlyWhenNeededThirdPerson = (mask & 16) != 0;
		all.thirdPerson = (mask & 32) != 0;
		all.somethingAimedAt = (mask & 64) != 0;
		all.weaponDrawn = (mask & 128) != 0;
		const bool restricted = all.onlyWhenNeeded ||
		                        (all.thirdPerson && all.onlyWhenNeededThirdPerson);
		Check(CrosshairOnlyWhenNeededApplies(all) == restricted,
		      "every view and restriction combination chooses the same weapon-read policy");
		const bool expected = all.enabled && all.worldFrame && !all.menuIsUp &&
		                      (!restricted || all.somethingAimedAt || all.weaponDrawn);
		Check(CrosshairWanted(all) == expected,
		      "every crosshair visibility flag combination follows the shared restriction");
	}

	// The three original conditions still come first. Something aimed at during
	// a conversation must not put a crosshair over the dialogue.
	CrosshairVisibility duringMenu = Needed(false, true, true);
	duringMenu.menuIsUp = true;
	Check(!CrosshairWanted(duringMenu), "a menu still hides it, target or no target");

	CrosshairVisibility switchedOff = Needed(false, true, true);
	switchedOff.enabled = false;
	Check(!CrosshairWanted(switchedOff), "and switched off still means off");

	CrosshairVisibility heldFrame = Needed(true, true, true);
	heldFrame.worldFrame = false;
	Check(!CrosshairWanted(heldFrame), "and a held picture still means no crosshair");

	// Visibility and capture are separate decisions.  In particular, the
	// hidden branch of only-when-needed still has to erase Oblivion's original
	// from the flat HUD; otherwise that original is exactly the always-visible
	// centre crosshair the option promises to remove.
	for (UInt32 mask = 0; mask < 8; ++mask) {
		CrosshairVisibility capture;
		capture.enabled = (mask & 1) != 0;
		capture.worldFrame = (mask & 2) != 0;
		capture.menuIsUp = (mask & 4) != 0;
		capture.onlyWhenNeeded = true;
		capture.thirdPerson = (mask & 1) != 0;
		capture.somethingAimedAt = (mask & 4) != 0;
		capture.weaponDrawn = (mask & 2) == 0;
		const bool expected = capture.enabled && capture.worldFrame && !capture.menuIsUp;
		Check(CrosshairCaptureWanted(capture) == expected,
		      "every capture gate combination ignores visibility but protects non-play frames");
	}

	// Ordinary values pass through, and the width is the size at one metre
	// carried out to the distance: 0.025 at ten metres is a quarter of a metre
	// wide, which subtends the same angle as 0.025 at one.
	const CrosshairPlacement plain = PlaceCrosshair(10.0f, 0.025f);
	Check(Near(plain.distanceMetres, 10.0f), "a sane distance is left alone");
	Check(Near(plain.widthMetres, 0.25f), "the width is the size carried to the distance");

	// Closer than the eyes can comfortably converge on. Clamped, and the width
	// follows the clamped distance rather than the asked-for one - otherwise a
	// rejected distance would still change the size.
	const CrosshairPlacement tooNear = PlaceCrosshair(0.05f, 0.025f);
	Check(Near(tooNear.distanceMetres, 0.3f), "a distance inside the near limit is clamped");
	Check(Near(tooNear.widthMetres, 0.0075f), "the width follows the clamped distance");

	// Past the far end the depth stops meaning anything: the sight lines are
	// parallel long before this.
	const CrosshairPlacement tooFar = PlaceCrosshair(5000.0f, 0.025f);
	Check(Near(tooFar.distanceMetres, 100.0f), "a distance past the far limit is clamped");
	Check(Near(tooFar.widthMetres, 2.5f), "the width follows the far clamp too");

	// A size small enough to be invisible, and one large enough to be a wall.
	const CrosshairPlacement tiny = PlaceCrosshair(10.0f, 0.0f);
	Check(Near(tiny.widthMetres, 0.02f), "a vanishing size is clamped to something visible");

	const CrosshairPlacement huge = PlaceCrosshair(10.0f, 40.0f);
	Check(Near(huge.widthMetres, 5.0f), "an absurd size is clamped before it fills the view");

	// Both ends at once, which is the flow where one clamp could quietly undo
	// the other.
	const CrosshairPlacement both = PlaceCrosshair(-3.0f, 900.0f);
	Check(Near(both.distanceMetres, 0.3f) && Near(both.widthMetres, 0.15f),
	      "a nonsense pair clamps in both directions independently");
}

void TestAimTurnMode() {
	std::printf("When the body is turned to the gaze\n");

	using obvr::camera::AimTurnDue;
	using obvr::camera::AimTurnMode;

	// Arguments: mode, attackHeld, attackWasHeld, attackInProgress.

	// WhileAiming - the original. The control decides it, and nothing else.
	Check(AimTurnDue(AimTurnMode::WhileAiming, true, false, false),
	      "held is turning, in the original mode");
	Check(AimTurnDue(AimTurnMode::WhileAiming, true, true, false), "and stays turning while held");
	Check(!AimTurnDue(AimTurnMode::WhileAiming, false, true, false),
	      "and stops the moment it is let go");
	Check(!AimTurnDue(AimTurnMode::WhileAiming, false, false, true),
	      "the attack running does not extend it");

	// OnShot - the point of the mode. THE DRAW IS LEFT ALONE, which is what
	// keeps walking under the mouse's control while somebody aims anywhere they
	// like, for as long as they like.
	Check(!AimTurnDue(AimTurnMode::OnShot, true, false, false),
	      "drawing the bow does not turn the body");
	Check(!AimTurnDue(AimTurnMode::OnShot, true, true, false),
	      "and holding it drawn still does not");

	// The release, which is when the arrow starts being made.
	Check(AimTurnDue(AimTurnMode::OnShot, false, true, false),
	      "letting go turns the body for the shot");

	// And held through the attack, because the arrow is created some frames
	// after the release and leaves along the heading of that moment.
	Check(AimTurnDue(AimTurnMode::OnShot, false, false, true),
	      "and stays turned while the attack is still running");

	// Once the attack is over, nothing - which is what leaves nothing standing.
	Check(!AimTurnDue(AimTurnMode::OnShot, false, false, false),
	      "and lets go again once the shot is done");

	// Held wins over everything in OnShot: an attack still showing as in
	// progress while the control is down again is somebody starting the next
	// shot, and their draw should be as free as the last one.
	Check(!AimTurnDue(AimTurnMode::OnShot, true, false, true),
	      "a new draw is free even if the last attack is still finishing");
}

void TestAimReturn() {
	std::printf("Giving the aimed turn back when the shot goes\n");

	using obvr::camera::AimReturnWanted;
	using obvr::camera::kAimReturnLimitSeconds;

	// Arguments in order: enabled, headset, menuIsUp, attackHeld,
	// secondsSinceRelease, attackInProgress, bodyOffset.

	// THE FLOW THIS WAS REBUILT FOR. The control is released and the attack has
	// finished, so the arrow has gone and the heading is free to move again.
	Check(AimReturnWanted(true, true, false, false, 0.2f, false, true),
	      "once the shot is done, the body comes back round");

	// THE FAULT THE FIRST VERSION HAD, and the reason for the rebuild. Letting
	// go of the control STARTS the shot; the arrow spawns several frames later.
	// Straightening here would send it forwards instead of at what was aimed
	// at - breaking the aiming this whole feature serves.
	Check(!AimReturnWanted(true, true, false, false, 0.0f, true, true),
	      "the frame the control is released, the arrow has not left yet");
	Check(!AimReturnWanted(true, true, false, false, 0.1f, true, true),
	      "and it still has not a few frames later");

	// The safety limit, which is what keeps a wrong action value from disabling
	// the feature rather than merely delaying it. If the attack never appears
	// to end, the turn is still given back.
	Check(AimReturnWanted(true, true, false, false, kAimReturnLimitSeconds, true, true),
	      "an attack that never ends still lets go at the limit");
	Check(!AimReturnWanted(true, true, false, false, kAimReturnLimitSeconds - 0.1f, true, true),
	      "but not one moment before it");

	// Held is still aiming. The body is being handed the turn on these frames,
	// and taking it back at the same time would have the two fight.
	Check(!AimReturnWanted(true, true, false, true, 0.5f, false, true),
	      "still held, still aiming");
	Check(!AimReturnWanted(true, true, false, true, -1.0f, false, true),
	      "held with no clock running either");

	// A negative count is "not waiting for anything" - the control is held, or
	// this release was already settled. Without a value of its own, settled
	// would be indistinguishable from released-this-instant and the heading
	// would be written every frame for as long as nobody pressed anything.
	Check(!AimReturnWanted(true, true, false, false, -1.0f, false, true),
	      "nothing being waited for, nothing to do");

	// Nothing to give back. The ordinary case for nearly every frame.
	Check(!AimReturnWanted(true, true, false, false, 0.5f, false, false),
	      "no turn standing, nothing to do");

	// The third person's borrowed pitch counts as something standing on its
	// own - the caller folds it into the same flag, so a shot aimed with the
	// head level sideways is still given back.
	Check(AimReturnWanted(true, true, false, false, 0.5f, false, true),
	      "anything standing - a turn or a borrowed pitch - is given back");

	// Switched off, which is what somebody reaches for if the sickness comes
	// back. It has to actually stop it.
	Check(!AimReturnWanted(false, true, false, false, 0.5f, false, true),
	      "switched off, nothing happens");

	// No headset means the vanilla game, and OBVR does not touch the player's
	// heading there at all.
	Check(!AimReturnWanted(true, false, false, false, 0.5f, false, true),
	      "no headset, no interference");

	// Not into a paused world. The engine will not rebuild the camera from the
	// heading until play resumes, so the write and the compensation would sit
	// disagreeing until it did.
	Check(!AimReturnWanted(true, true, true, false, 0.5f, false, true),
	      "not while a menu is up");
}

void TestBorrowedCrosshair() {
	std::printf("When third person borrows the crosshair from first person\n");

	using obvr::camera::BorrowedCrosshairWanted;

	// The gap it fills: third person, switched on, nothing under the crosshair
	// and not sneaking. Oblivion draws no plain crosshair here, so the copy is
	// the only one there will be.
	Check(BorrowedCrosshairWanted(true, true, false, false),
	      "third person with nothing drawn borrows the crosshair");

	// THE TWO FLOWS THE FIRST VERSION GOT WRONG, both reported from the
	// headset. It pasted the copy in unconditionally, on the belief that
	// Oblivion draws nothing at all in the middle of the layer in third person.
	// It draws no plain crosshair - but it does draw these two.
	Check(!BorrowedCrosshairWanted(true, true, true, false),
	      "something aimed at is the game's icon, and the copy stays out of the way");
	Check(!BorrowedCrosshairWanted(true, true, false, true),
	      "sneaking is the game's eye, and the copy stays out of the way");
	Check(!BorrowedCrosshairWanted(true, true, true, true),
	      "and both at once, without arguing");

	// First person never borrows: it is where the crosshair comes FROM.
	Check(!BorrowedCrosshairWanted(false, true, false, false),
	      "first person has its own and never borrows");
	Check(!BorrowedCrosshairWanted(false, true, true, true), "whatever else is going on");

	// Switched off is off.
	Check(!BorrowedCrosshairWanted(true, false, false, false), "and off is off");
}

void TestCrosshairTargetRead() {
	std::printf("Crosshair target read consumers\n");
	using obvr::camera::CrosshairTargetReadWanted;

	for (UInt32 mask = 0; mask < 16; ++mask) {
		const bool dynamicDepth = (mask & 1) != 0;
		const bool onlyWhenNeeded = (mask & 2) != 0;
		const bool probe = (mask & 4) != 0;
		const bool thirdPersonBorrowing = (mask & 8) != 0;
		const bool expected =
			dynamicDepth || onlyWhenNeeded || probe || thirdPersonBorrowing;
		Check(CrosshairTargetReadWanted(dynamicDepth, onlyWhenNeeded, probe,
		                                      thirdPersonBorrowing) == expected,
		      "every consumer combination reads exactly when at least one needs it");
	}
}

void TestHudCrosshairView() {
	std::printf("Which POV the isolated HUD draw uses for the crosshair\n");
	using obvr::camera::HudCrosshairNeedsFirstPersonView;

	for (UInt32 mask = 0; mask < 8; ++mask) {
		const bool tooltipsInThirdPerson = (mask & 1) != 0;
		const bool target = (mask & 2) != 0;
		const bool isThirdPerson = (mask & 4) != 0;
		const bool expected = isThirdPerson && tooltipsInThirdPerson && target;
		Check(HudCrosshairNeedsFirstPersonView(tooltipsInThirdPerson, target,
		                                          isThirdPerson) == expected,
		      "only a live third-person tooltip borrows first-person HUD drawing");
	}
}

void TestHudReticleForce() {
	std::printf("When third-person HUDReticle is exposed\n");
	using obvr::camera::HudReticleForceWanted;
	for (UInt32 mask = 0; mask < 4; ++mask) {
		const bool tooltipThird = (mask & 1) != 0;
		const bool target = (mask & 2) != 0;
		Check(HudReticleForceWanted(tooltipThird, target) == (tooltipThird && target),
		      "an uninitialised plain reticle is never forced at third-person startup");
	}
}

void TestHudReticleUpdateThirdPersonSpoof() {
	std::printf("When HUDReticle opacity briefly uses first person\n");
	using obvr::camera::HudReticleUpdateFirstPersonSpoofWanted;
	for (UInt32 mask = 0; mask < 8; ++mask) {
		const bool enabled = (mask & 1) != 0;
		const bool thirdPerson = (mask & 2) != 0;
		const bool target = (mask & 4) != 0;
		Check(HudReticleUpdateFirstPersonSpoofWanted(enabled, thirdPerson, target) ==
		          (enabled && thirdPerson && target),
		      "only an enabled live third-person tooltip bypasses vanilla opacity zero");
	}
}

void TestCrosshairTooltipPolicy() {
	std::printf("Crosshair and contextual tooltip independence\n");
	using obvr::camera::CrosshairCentreCaptureWanted;
	using obvr::camera::CrosshairContent;
	using obvr::camera::CrosshairContentWanted;
	using obvr::camera::PixelRectangle;
	using obvr::camera::TooltipAboveNameRectangle;
	using obvr::camera::TooltipAboveNameWanted;

	for (UInt32 mask = 0; mask < 16; ++mask) {
		const bool setting = (mask & 1) != 0;
		const bool third = (mask & 2) != 0;
		const bool target = (mask & 4) != 0;
		const bool tooltips = (mask & 8) != 0;
		Check(TooltipAboveNameWanted(setting, third, target, tooltips) ==
		          (setting && third && target && tooltips),
		      "every above-name gate keeps first-person tooltips in the reticle");
	}

	for (UInt32 mask = 0; mask < 64; ++mask) {
		const bool crosshair = (mask & 1) != 0;
		const bool target = (mask & 2) != 0;
		const bool tooltips = (mask & 4) != 0;
		const bool above = (mask & 8) != 0;
		const bool third = (mask & 16) != 0;
		const bool sneaking = (mask & 32) != 0;
		// Sneaking in third person: the live centre is the sneak eye, not a
		// remembered plain crosshair.
		const CrosshairContent expected =
			target && tooltips && !above
				? CrosshairContent::CapturedHudCentre
				: (!target && crosshair && (!third || sneaking)
				       ? CrosshairContent::CapturedHudCentre
				       : (crosshair ? CrosshairContent::RememberedCrosshair
				                    : CrosshairContent::Hidden));
		Check(CrosshairContentWanted(crosshair, target, tooltips, above, third, sneaking) ==
		          expected,
		      "every reticle, target, tooltip, placement and sneak combination chooses one picture");
	}


	{
		using obvr::camera::CameraLineageChanged;
		int a = 0;
		int b = 0;
		Check(!CameraLineageChanged(&a, &a, false, false), "the same parent, on foot both frames: nothing to log");
		Check(!CameraLineageChanged(&a, &a, true, true), "the same parent, riding both frames: nothing to log");
		Check(CameraLineageChanged(&a, &b, false, false), "another parent under the camera: logged");
		Check(CameraLineageChanged(&a, &a, false, true), "mounted this frame: logged");
		Check(CameraLineageChanged(&a, &a, true, false), "dismounted this frame: logged");
		Check(CameraLineageChanged(&a, &b, false, true), "both at once: logged");
		Check(CameraLineageChanged(nullptr, &a, false, false), "a parent where there was none: logged");
	}

	{
		using obvr::camera::HandsAwayForMenus;
		using obvr::camera::MenuTakesTheHands;
		using namespace obvr::game;
		Check(MenuTakesTheHands(kMenuIdPause) && MenuTakesTheHands(kMenuIdOptions) && MenuTakesTheHands(kMenuIdSave) &&
		          MenuTakesTheHands(kMenuIdLoad) && MenuTakesTheHands(kMenuIdMain) && MenuTakesTheHands(kMenuIdLoading) &&
		          MenuTakesTheHands(kMenuIdCredits),
		      "the Esc menu, its options, saving, loading, the main menu, a loading screen and the credits take the hands");
		Check(!MenuTakesTheHands(kMenuIdInventory) && !MenuTakesTheHands(kMenuIdBigFour) &&
		          !MenuTakesTheHands(kMenuIdContainer) && !MenuTakesTheHands(kMenuIdDialog) &&
		          !MenuTakesTheHands(kMenuIdMap) && !MenuTakesTheHands(kMenuIdBook) && !MenuTakesTheHands(kMenuIdMessage) &&
		          !MenuTakesTheHands(kMenuIdLockPick) && !MenuTakesTheHands(kMenuIdSleepWait) &&
		          !MenuTakesTheHands(kMenuIdLevelUp) && !MenuTakesTheHands(kMenuIdPersuasion) &&
		          !MenuTakesTheHands(kMenuIdNone),
		      "the game's own menus keep them");
		const UInt32 inventory[] = {kMenuIdBigFour, kMenuIdInventory};
		Check(!HandsAwayForMenus(true, true, inventory, 2), "the inventory: the hands stay");
		Check(!HandsAwayForMenus(true, false, inventory, 2), "no menu mode: never away, whatever the stack says");
		Check(HandsAwayForMenus(false, true, inventory, 2), "the setting off: any menu takes them");
		Check(!HandsAwayForMenus(false, false, inventory, 2), "and off, out of menus: not away");
		const UInt32 pause[] = {kMenuIdPause};
		Check(HandsAwayForMenus(true, true, pause, 1), "the Esc menu: away");
		const UInt32 options[] = {kMenuIdPause, kMenuIdOptions};
		Check(HandsAwayForMenus(true, true, options, 2), "the options over it: away");
		const UInt32 quit[] = {kMenuIdPause, kMenuIdMessage};
		Check(HandsAwayForMenus(true, true, quit, 2), "a quit box over the Esc menu: away - the Esc menu is beneath it");
		const UInt32 box[] = {kMenuIdMessage};
		Check(!HandsAwayForMenus(true, true, box, 1), "a message box in the world: the hands stay");
		const UInt32 talk[] = {kMenuIdDialog};
		Check(!HandsAwayForMenus(true, true, talk, 1), "a conversation: they stay");
		const UInt32 chest[] = {kMenuIdContainer, kMenuIdQuantity};
		Check(!HandsAwayForMenus(true, true, chest, 2), "a container and its quantity box: they stay");
		Check(!HandsAwayForMenus(true, true, nullptr, 0), "menu mode with an empty stack read: they stay");
		const UInt32 main[] = {kMenuIdMain};
		Check(HandsAwayForMenus(true, true, main, 1), "the main menu: away");
	}

	{
		using obvr::camera::BodyAwayForMenus;
		using obvr::camera::MenuTakesTheBody;
		using namespace obvr::game;
		Check(MenuTakesTheBody(kMenuIdPause) && MenuTakesTheBody(kMenuIdMain) && MenuTakesTheBody(kMenuIdLoading),
		      "what takes the hands takes the body");
		Check(MenuTakesTheBody(kMenuIdRaceSex), "the race menu takes the body: its face view is the engine's camera");
		Check(!MenuTakesTheBody(kMenuIdInventory) && !MenuTakesTheBody(kMenuIdBigFour) &&
		          !MenuTakesTheBody(kMenuIdContainer) && !MenuTakesTheBody(kMenuIdMap) && !MenuTakesTheBody(kMenuIdBook) &&
		          !MenuTakesTheBody(kMenuIdMessage) && !MenuTakesTheBody(kMenuIdSleepWait) &&
		          !MenuTakesTheBody(kMenuIdQuantity) && !MenuTakesTheBody(kMenuIdDialog) &&
		          !MenuTakesTheBody(kMenuIdPersuasion) && !MenuTakesTheBody(kMenuIdNone),
		      "the inventory, a container, the map, a book, a box, waiting, a conversation, persuasion keep it");
		const UInt32 inventory[] = {kMenuIdBigFour, kMenuIdInventory};
		Check(!BodyAwayForMenus(true, true, true, inventory, 2), "Full VR, the hands staying, the inventory: it stays");
		Check(!BodyAwayForMenus(false, false, false, inventory, 2), "no menu mode: never away");
		Check(BodyAwayForMenus(false, true, true, inventory, 2), "not Full VR (no hands in menus): away as before");
		Check(BodyAwayForMenus(true, false, true, inventory, 2), "HandsInMenus off: away with the hands");
		const UInt32 pause[] = {kMenuIdPause};
		Check(BodyAwayForMenus(true, true, true, pause, 1), "the Esc menu: away");
		const UInt32 talk[] = {kMenuIdDialog};
		Check(!BodyAwayForMenus(true, true, true, talk, 1), "a conversation: it stays with the hands (body_in_conversation_test)");
		const UInt32 chest[] = {kMenuIdContainer, kMenuIdQuantity};
		Check(!BodyAwayForMenus(true, true, true, chest, 2), "a container and its quantity box: it stays");
		Check(!BodyAwayForMenus(true, true, true, nullptr, 0), "menu mode with an empty stack read: it stays");
	}

	{
		using obvr::camera::ComposeHandsHideList;
		char list[128];
		Check(ComposeHandsHideList(list, sizeof(list), true, "Arms", true, true, false) &&
		          std::strcmp(list, "Arms,LowerBody,Foot,SideWeapon,BackWeapon,Quiver,Scb,Hand,Weapon,"
		                            "Torch,Bip01 L ForearmTwist") == 0,
		      "everything: arms, legs, sheaths, and the hands with what they hold");
		Check(ComposeHandsHideList(list, sizeof(list), false, "Arms", false, true, false) &&
		          std::strcmp(list, "Hand,Weapon,Torch,Bip01 L ForearmTwist") == 0,
		      "hands away alone: the held weapon goes with the hands");
		Check(ComposeHandsHideList(list, sizeof(list), false, "Arms", false, true, true) &&
		          std::strcmp(list, "Hand,Weapon,Torch,Bip01 L ForearmTwist") == 0,
		      "hands away while sheathing: the weapon is named once");
		Check(ComposeHandsHideList(list, sizeof(list), true, "Arms", false, false, false) &&
		          std::strcmp(list, "Arms,LowerBody,Foot") == 0,
		      "in the world: the arms, the greaves and the boots, the weapon in hand stays");
		Check(ComposeHandsHideList(list, sizeof(list), true, "Arms", true, false, true) &&
		          std::strcmp(list, "Arms,LowerBody,Foot,SideWeapon,BackWeapon,Quiver,Scb,Weapon") == 0,
		      "sheathing: the weapon goes from the hand at once");
		Check(ComposeHandsHideList(list, sizeof(list), false, "Arms", false, false, true) &&
		          std::strcmp(list, "Weapon") == 0,
		      "sheathing alone: just the weapon");
		Check(ComposeHandsHideList(list, sizeof(list), false, "Arms", false, false, false) &&
		          list[0] == '\0',
		      "nothing to hide: an empty list");
		Check(ComposeHandsHideList(list, sizeof(list), true, "", true, false, false) &&
		          std::strcmp(list, "LowerBody,Foot,SideWeapon,BackWeapon,Quiver,Scb") == 0,
		      "an empty arm list adds no stray comma");
		Check(ComposeHandsHideList(list, sizeof(list), true, "Arms", false, false, false, true) &&
		          std::strcmp(list, "LowerBody,Foot") == 0,
		      "a forearm stump: the arms stay, the legs and boots still go");
		Check(ComposeHandsHideList(list, sizeof(list), true, "Arms", false, true, false, true) &&
		          std::strcmp(list, "LowerBody,Foot,Hand,Weapon,Torch,Bip01 L ForearmTwist") == 0,
		      "a stump with the hands away: the hands go, the arm mesh is the stump's to give back");
		Check(!ComposeHandsHideList(list, 8, true, "Arms", true, true, true) && std::strlen(list) < 8,
		      "too long: refused, still terminated");
		Check(!ComposeHandsHideList(nullptr, 8, true, "Arms", true, true, false) &&
		          !ComposeHandsHideList(list, 0, true, "Arms", true, true, false),
		      "no room at all: refused");
	}

	{
		using obvr::camera::DecideMonitorPicture;
		using obvr::camera::MonitorPicture;
		// menusOnly, drivesHeadset, backBufferInHeadset, menuIsUp, layerCaptured, mirrorMenus, overlayFrame
		MonitorPicture p = DecideMonitorPicture(true, true, false, false, false, true, false);
		Check(p.blackOut && !p.copyMenu, "menus only, the world up: the monitor goes black");
		p = DecideMonitorPicture(true, true, false, true, true, false, false);
		Check(p.blackOut && p.copyMenu, "menus only, a menu up: black, the menu on it - even with the mirror off");
		p = DecideMonitorPicture(true, true, false, true, false, true, false);
		Check(p.blackOut && !p.copyMenu, "a menu with no captured layer: black, nothing to copy");
		p = DecideMonitorPicture(true, true, false, true, true, false, true);
		Check(p.blackOut && p.copyMenu, "the main menu on the quad: black, the menu on it");
		p = DecideMonitorPicture(true, false, false, false, false, true, false);
		Check(!p.blackOut && !p.copyMenu, "no headset driven: the monitor is the game, untouched");
		p = DecideMonitorPicture(true, true, true, true, true, true, false);
		Check(!p.blackOut && p.copyMenu, "the back buffer is the headset's picture (mono): never blacked, the mirror as set");
		p = DecideMonitorPicture(false, true, false, false, false, true, false);
		Check(!p.blackOut && !p.copyMenu, "off, the world up: as before");
		p = DecideMonitorPicture(false, true, false, true, true, true, false);
		Check(!p.blackOut && p.copyMenu, "off, a menu up with the mirror on: copied as before");
		p = DecideMonitorPicture(false, true, false, true, true, false, false);
		Check(!p.blackOut && !p.copyMenu, "off, the mirror off: not copied");
		p = DecideMonitorPicture(false, true, false, true, true, false, true);
		Check(!p.blackOut && p.copyMenu, "off, the main menu on the quad: copied whatever the mirror says");
	}

	{
		using obvr::camera::ComposeCuirassKeepList;
		char keep[64];
		Check(ComposeCuirassKeepList(keep, sizeof(keep), true, "Arms") && std::strcmp(keep, "Hand,Arms") == 0,
		      "the arms hidden: the cuirass keeps its hands and its arm meshes");
		Check(ComposeCuirassKeepList(keep, sizeof(keep), true, "") && std::strcmp(keep, "Hand") == 0,
		      "an empty arm list: only the hands, no stray comma");
		Check(ComposeCuirassKeepList(keep, sizeof(keep), true, nullptr) && std::strcmp(keep, "Hand") == 0,
		      "no arm list: only the hands");
		Check(!ComposeCuirassKeepList(keep, sizeof(keep), false, "Arms") && keep[0] == '\0',
		      "the arms not hidden: no cuirass rule");
		Check(!ComposeCuirassKeepList(keep, 6, true, "Arms") && std::strlen(keep) < 6,
		      "too long: refused, still terminated");
		Check(!ComposeCuirassKeepList(nullptr, 8, true, "Arms") && !ComposeCuirassKeepList(keep, 0, true, "Arms"),
		      "no room at all: refused");
	}

	{
		using obvr::camera::DeathViewState;
		using obvr::camera::StepDeathView;
		auto same = [](const obvr::NiPoint3& p, const obvr::NiPoint3& q) {
			return p.x == q.x && p.y == q.y && p.z == q.z;
		};
		DeathViewState s;
		const obvr::NiPoint3 a{1.0f, 2.0f, 3.0f};
		const obvr::NiPoint3 b{1.0f, 2.0f, -5.0f};
		const obvr::NiPoint3 chase{-40.0f, 2.0f, 30.0f};
		Check(same(StepDeathView(s, true, false, a), a) && !s.held, "alive: the camera as it is");
		Check(same(StepDeathView(s, true, true, chase), a) && s.held,
		      "the first dead frame, already in the chase camera: held where the living eyes were");
		Check(same(StepDeathView(s, true, true, b), a), "the sinking death view is held off");
		Check(same(StepDeathView(s, true, false, b), b) && !s.held, "alive again: released");
		Check(same(StepDeathView(s, false, true, chase), chase) && !s.held,
		      "switched off: the game's view");
		{
			using obvr::camera::StepDeathTurn;
			DeathViewState t;
			obvr::NiMatrix33 alive = obvr::NiMatrix33::Identity();
			alive.data[0][1] = 0.5f;
			obvr::NiMatrix33 rot = alive;
			float vertical = 3.0f;
			StepDeathView(t, true, false, a);
			StepDeathTurn(t, rot, vertical);
			Check(rot.data[0][1] == 0.5f && vertical == 3.0f, "alive: the turn and height as they are");
			obvr::NiMatrix33 swung = obvr::NiMatrix33::Identity();
			swung.data[0][1] = -0.7f;
			rot = swung;
			vertical = -20.0f;
			StepDeathView(t, true, true, chase);
			StepDeathTurn(t, rot, vertical);
			Check(rot.data[0][1] == 0.5f && vertical == 3.0f,
			      "dead: the chase camera's swing and drop held off, the living turn kept");
			rot = swung;
			vertical = -40.0f;
			StepDeathView(t, true, true, chase);
			StepDeathTurn(t, rot, vertical);
			Check(rot.data[0][1] == 0.5f && vertical == 3.0f, "and kept while dead");
			rot = swung;
			vertical = 1.0f;
			StepDeathView(t, true, false, a);
			StepDeathTurn(t, rot, vertical);
			Check(rot.data[0][1] == -0.7f && vertical == 1.0f && !t.turnHeld,
			      "alive again: released");
			DeathViewState off;
			StepDeathView(off, false, true, chase);
			rot = swung;
			vertical = -5.0f;
			StepDeathTurn(off, rot, vertical);
			Check(rot.data[0][1] == -0.7f && vertical == -5.0f, "switched off: the game's turn");
		}
		{
			using obvr::camera::DeathStepBack;
			obvr::NiMatrix33 facingNorth = obvr::NiMatrix33::Identity();  // forward is +y
			const obvr::NiPoint3 back = DeathStepBack(facingNorth, 56.0f);
			Check(back.x == 0.0f && back.y == -56.0f && back.z == 0.0f,
			      "the step back: behind the living heading, level");
			obvr::NiMatrix33 lookingDown = obvr::NiMatrix33::Identity();
			lookingDown.data[1][1] = 0.6f;
			lookingDown.data[2][1] = -0.8f;  // forward tipped down
			const obvr::NiPoint3 level = DeathStepBack(lookingDown, 56.0f);
			Check(level.z == 0.0f && level.y < -55.9f && level.y > -56.1f,
			      "looking down does not lift or sink it: the heading's level part only");
			obvr::NiMatrix33 straightDown = obvr::NiMatrix33::Identity();
			straightDown.data[0][1] = 0.0f;
			straightDown.data[1][1] = 0.0f;
			straightDown.data[2][1] = -1.0f;
			const obvr::NiPoint3 none = DeathStepBack(straightDown, 56.0f);
			const obvr::NiPoint3 zero = DeathStepBack(facingNorth, 0.0f);
			Check(none.LengthSquared() == 0.0f && zero.LengthSquared() == 0.0f,
			      "no heading, or no step: none");
			using obvr::camera::DeathBodyAhead;
			const obvr::NiPoint3 ahead = DeathBodyAhead(lookingDown, 35.0f);
			Check(ahead.x == 0.0f && ahead.y > 34.9f && ahead.y < 35.1f && ahead.z == 0.0f,
			      "the body ahead: along the living heading, level");
			Check(DeathBodyAhead(straightDown, 35.0f).LengthSquared() == 0.0f &&
			          DeathBodyAhead(facingNorth, 0.0f).LengthSquared() == 0.0f,
			      "no heading, or switched off (0): the body where it falls");
			using obvr::camera::HudHiddenForDeath;
			using obvr::camera::HudOverlayShown;
			Check(HudHiddenForDeath(true, true, false), "dead: the HUD and crosshair go");
			Check(!HudHiddenForDeath(true, true, true), "dead, the load menu open: it shows");
			Check(HudOverlayShown(true, false, false), "a world frame, alive, nothing loading: the 2D layer shows");
			Check(!HudOverlayShown(false, false, false), "not a world frame: hidden");
			Check(!HudOverlayShown(true, true, false), "hidden for death: hidden");
			Check(!HudOverlayShown(true, false, true), "a world frame while the game loads: hidden - no black frame");
			Check(!HudHiddenForDeath(true, false, false) && !HudHiddenForDeath(false, true, false),
			      "alive, or switched off: as before");
			DeathViewState stepped;
			StepDeathView(stepped, true, false, a);
			Check(same(StepDeathView(stepped, true, true, chase, back),
			           obvr::NiPoint3{a.x, a.y - 56.0f, a.z}),
			      "held a step behind where the living eyes were");
			Check(same(StepDeathView(stepped, true, true, b, back),
			           obvr::NiPoint3{a.x, a.y - 56.0f, a.z}),
			      "and the step is taken once, not every frame");
		}
		DeathViewState never;
		Check(same(StepDeathView(never, true, true, chase), chase) && never.held,
		      "dead from the first frame seen (a load into death): held where it is");
		using obvr::camera::MenuCameraBase;
		DeathViewState held;
		StepDeathView(held, true, true, a);
		Check(same(MenuCameraBase(b, held, false), a),
		      "the load menu at the end of a death: the held place, not the game's death camera");
		Check(same(MenuCameraBase(b, held, true), b), "the body view asked for: the game's camera");
		Check(same(MenuCameraBase(b, DeathViewState{}, false), b) &&
		          same(MenuCameraBase(b, DeathViewState{}, true), b),
		      "nothing held: the game's camera either way");
		using obvr::camera::kDeathGreyShade;
		using obvr::camera::ShadeForFrame;
		Check(ShadeForFrame(0x80112233u, true, true) == kDeathGreyShade &&
		          ShadeForFrame(0x80112233u, false, true) == 0x80112233u &&
		          ShadeForFrame(0x80112233u, true, false) == 0x80112233u &&
		          ShadeForFrame(0u, true, true) == kDeathGreyShade,
		      "dead and grey on: the grey shade over whatever the menus wanted");
		Check(ShadeForFrame(0u, true, true, true, 0x12FFE3B2u) == 0xFFFFE3B2u &&
		          ShadeForFrame(0x80112233u, true, false, true, 0xFFE3B2u) == 0x80112233u &&
		          ShadeForFrame(0x80112233u, false, true, true, 0xFFE3B2u) == 0x80112233u,
		      "the menu tone instead: full strength in the menus' colour, only when dead and on");
	}

	for (UInt32 mask = 0; mask < 32; ++mask) {
		const bool crosshair = (mask & 1) != 0;
		const bool target = (mask & 2) != 0;
		const bool tooltips = (mask & 4) != 0;
		const bool world = (mask & 8) != 0;
		const bool menu = (mask & 16) != 0;
		const bool expected = world && !menu && (crosshair || (target && tooltips));
		Check(CrosshairCentreCaptureWanted(crosshair, target, tooltips, world, menu) ==
		          expected,
		      "all tooltip capture flows erase the centre only on a playable frame");
	}

	// The crosshair and its tooltip on the controller ([Hands] TooltipScale).
	Check(obvr::camera::HandTooltipWidth(0.1f, false, 3.0f) == 0.1f,
	      "not on the hand: the seated width, whatever the scale");
	Check(std::fabs(obvr::camera::HandTooltipWidth(0.1f, true, 2.0f) - 0.2f) < 1e-6f,
	      "on the hand: the seated width times the scale");
	Check(std::fabs(obvr::camera::HandTooltipWidth(0.1f, true, 0.1f) - 0.05f) < 1e-6f &&
	          std::fabs(obvr::camera::HandTooltipWidth(0.1f, true, 9.0f) - 0.5f) < 1e-6f,
	      "the scale is held within 0.5 to 5");

	const PixelRectangle normal = TooltipAboveNameRectangle(800, 600, 60);
	Check(normal.left == 700 && normal.right == 760 && normal.top == 420 &&
	          normal.bottom == 480,
	      "the normal icon sits above the lower-right target-name area");
	const PixelRectangle clipped = TooltipAboveNameRectangle(20, 10, 50);
	Check(clipped.left == 9 && clipped.right == 19 && clipped.top == 0 &&
	          clipped.bottom == 10,
	      "a tiny HUD clips the icon without leaving its bounds");
	const PixelRectangle empty = TooltipAboveNameRectangle(0, 600, 60);
	Check(empty.left == 0 && empty.top == 0 && empty.right == 0 && empty.bottom == 0,
	      "an unknown HUD width refuses a destination");
}

void TestRecenterPlan() {
	std::printf("Recenter ownership across frame delivery modes\n");
	using obvr::camera::FrameDelivery;
	using obvr::camera::PlanRecenter;
	for (unsigned raw = 0; raw < 4; ++raw) {
		const FrameDelivery delivery = static_cast<FrameDelivery>(raw);
		const auto idle = PlanRecenter(false, delivery);
		Check(!idle.tracker && !idle.freshPoseBeforeTracker && !idle.flatAnchor &&
		          !idle.hudAnchor && !idle.lookControl,
		      "an unpressed recenter changes no reference or anchor");
		const auto pressed = PlanRecenter(true, delivery);
		Check(pressed.tracker && pressed.hudAnchor && pressed.lookControl,
		      "every explicit recenter updates the persistent gameplay reference");
		Check(pressed.freshPoseBeforeTracker == (delivery != FrameDelivery::Stereo),
		      "a non-camera menu obtains its current pose before storing the reference");
		Check(pressed.flatAnchor ==
		          (delivery == FrameDelivery::Cinema || delivery == FrameDelivery::CinemaOverlay),
		      "only cinema delivery (the overlay menu's black eyes included) also retakes the flat-screen anchor");
	}
}

void TestCrosshairTargetDepthArrival() {
	std::printf("When a tooltip takes its target depth immediately\n");
	using obvr::camera::CrosshairTargetNeedsImmediateDepth;

	Check(!CrosshairTargetNeedsImmediateDepth(0, 0),
	      "no target before or now has nothing to snap to");
	Check(CrosshairTargetNeedsImmediateDepth(0, 0x1000),
	      "a newly appearing tooltip snaps to its target depth");
	Check(!CrosshairTargetNeedsImmediateDepth(0x1000, 0x1000),
	      "the same target keeps the configured depth easing");
	Check(CrosshairTargetNeedsImmediateDepth(0x1000, 0x2000),
	      "moving directly to a different target snaps there too");
	Check(!CrosshairTargetNeedsImmediateDepth(0x1000, 0),
	      "losing a target may ease back to the fallback distance");
}

void TestWorldPickGaze() {
	std::printf("The third-person world-pick gaze gate\n");
	using obvr::camera::WorldPickOverrideWanted;
	for (int bits = 0; bits < 8; ++bits) {
		const bool third = (bits & 1) != 0;
		const bool gaze = (bits & 2) != 0;
		const bool hook = (bits & 4) != 0;
		const bool expected = third && gaze && hook;
		const auto policy = WorldPickOverrideWanted(third, gaze, hook);
		Check(policy.replaceDirection == expected,
		      "one of all eight direction/fallback combinations");
		Check(!policy.replaceOrigin,
		      "every combination retains Oblivion's player-safe activation origin");
	}
	for (int bits = 0; bits < 8; ++bits) {
		const bool third = (bits & 1) != 0;
		const bool gaze = (bits & 2) != 0;
		const bool hook = (bits & 4) != 0;
		const auto policy = WorldPickOverrideWanted(third, gaze, hook, true);
		Check(policy.replaceDirection == hook && policy.replaceOrigin == hook,
		      "the hand's laser takes origin and direction in either view, with the hook in");
	}
}

void TestCrosshairCutout() {
	std::printf("How much of the flat layer the crosshair takes with it\n");

	using obvr::camera::CrosshairSourcePixels;
	using obvr::camera::kCrosshairSourceLargestShare;
	using obvr::camera::kCrosshairSourceSmallestShare;

	// The measurement this replaced a constant with. A run at 5696x3164 lifted
	// a 96-pixel square - three per cent of the height, where the same 96 had
	// been over ten per cent on the ordinary picture it was chosen against. The
	// game's own crosshair had grown with the frame and the square had not,
	// which is why fragments were left behind while sneaking.
	Check(CrosshairSourcePixels(3164, 3.03f) == 94,
	      "the old fixed 96 was about three per cent of that reported height");

	// Six per cent of that same height is nearly twice the square.
	const UInt32 wide = CrosshairSourcePixels(3164, 6.0f);
	Check(wide == 188, "six per cent of 3164 is 188 pixels");
	Check(wide > 96 * 2 - 10, "which is roughly twice what was being lifted before");

	// THE POINT OF THE CHANGE: the same setting gives the same fraction of the
	// picture at any resolution, so a value found once stays right.
	//
	// Within a couple of pixels rather than exactly: the size is floored and
	// then pulled to an even number, so doubling the height gives 378 where
	// twice 188 is 376. That is rounding, not drift - the fraction is what is
	// being held fixed, and two pixels of a 380-pixel square is nothing.
	const auto NearPixels = [](UInt32 a, UInt32 b) { return a > b ? a - b <= 2 : b - a <= 2; };

	Check(NearPixels(CrosshairSourcePixels(1582, 6.0f), wide / 2),
	      "half the height, half the square - the share is what is fixed now");
	Check(NearPixels(CrosshairSourcePixels(6328, 6.0f), wide * 2),
	      "and twice the height, twice the square");

	// Even, because the square is centred by halving it. An odd size sits half a
	// pixel off centre, which is exactly how a one-pixel line gets left behind.
	for (UInt32 height = 1000; height < 1010; ++height) {
		Check((CrosshairSourcePixels(height, 6.0f) & 1u) == 0, "the square is always even");
	}

	// A height of zero means the size is not known yet, and the caller reads
	// zero as "lift nothing".
	Check(CrosshairSourcePixels(0, 6.0f) == 0, "an unknown height lifts nothing");

	// Both clamps. Below the low end the lift stops covering the crosshair;
	// above the high end it starts taking the name of whatever is being looked
	// at, which is drawn just underneath.
	Check(CrosshairSourcePixels(3164, 0.0f) ==
	          CrosshairSourcePixels(3164, kCrosshairSourceSmallestShare),
	      "a share of nothing is clamped to the smallest useful one");
	Check(CrosshairSourcePixels(3164, -5.0f) ==
	          CrosshairSourcePixels(3164, kCrosshairSourceSmallestShare),
	      "and a negative share with it");
	Check(CrosshairSourcePixels(3164, 90.0f) ==
	          CrosshairSourcePixels(3164, kCrosshairSourceLargestShare),
	      "an absurd share is clamped before it lifts half the screen");

	// NaN fails every comparison it appears in, so the clamp is written to
	// catch it rather than let it through into the rectangle.
	Check(CrosshairSourcePixels(3164, std::numeric_limits<float>::quiet_NaN()) ==
	          CrosshairSourcePixels(3164, kCrosshairSourceSmallestShare),
	      "a NaN share is clamped rather than passed on");

	// A tiny picture still lifts something. Zero is reserved for "not known".
	Check(CrosshairSourcePixels(40, 1.0f) >= 8, "a small picture still lifts a usable square");
	Check(CrosshairSourcePixels(40, 1.0f) != 0, "and specifically not nothing");
}

void TestCrosshairDepth() {
	std::printf("How deep the crosshair sits\n");

	using obvr::NiPoint3;
	using obvr::camera::CrosshairDepth;
	using obvr::camera::CrosshairDepthInput;

	const auto Near = [](float a, float b) { return a - b < 1e-3f && b - a < 1e-3f; };

	// Oblivion's own scale, and a camera at eye height above the origin looking
	// level along +Y. Every case below is built on this one arrangement so that
	// the numbers can be compared with each other.
	constexpr float kUnits = 69.99125f;
	const NiPoint3 eye{0.0f, 0.0f, 120.0f};
	const NiPoint3 level{0.0f, 1.0f, 0.0f};

	const auto Base = [&]() {
		CrosshairDepthInput input;
		input.haveTarget = true;
		input.cameraPosition = eye;
		input.gazeDirection = level;
		input.unitsPerMetre = kUnits;
		input.fallbackMetres = 3.0f;
		return input;
	};

	// Nothing under the crosshair. The ordinary case, not a failure - most of
	// what anyone looks at cannot be activated and records no reference.
	CrosshairDepthInput none = Base();
	none.haveTarget = false;
	none.targetPosition = NiPoint3{0.0f, 70.0f, 0.0f};
	Check(Near(CrosshairDepth(none), 3.0f), "no target falls back to the fixed distance");

	// THE CASE THIS FUNCTION EXISTS FOR. An actor standing one metre ahead: its
	// origin is between its feet, so it is 70 units along the gaze and 120
	// units below the eye. The straight line to that origin is 139 units, which
	// is 1.99 m - and placing the crosshair there while the eyes are converged
	// on a face one metre away would put back most of the doubling this whole
	// feature is meant to remove. The projection answers the metre.
	CrosshairDepthInput atFace = Base();
	atFace.targetPosition = NiPoint3{0.0f, 70.0f, 0.0f};
	const float faceDepth = CrosshairDepth(atFace);
	Check(Near(faceDepth, 1.0f), "an actor a metre ahead reads as a metre, not as its origin");
	Check(faceDepth < 1.5f, "and specifically not as the 1.99 m straight-line distance");

	// No scene-bound near edge is applied. Such a broad sphere starts in front
	// of doors and actors, then flips back to the origin when the camera enters
	// it; the measured symptom was a doubled middle range which suddenly merged
	// again at touching distance. The view-axis origin projection stays one
	// continuous metre here.
	Check(Near(CrosshairDepth(atFace), 1.0f),
	      "target depth stays continuous instead of following a broad bound");

	// The same actor, looked at down at its feet. Now the gaze really does
	// point at the origin, and the projection agrees with the straight line -
	// which is what says the projection is not simply throwing height away.
	CrosshairDepthInput atFeet = Base();
	atFeet.targetPosition = NiPoint3{0.0f, 70.0f, 0.0f};
	atFeet.gazeDirection = NiPoint3{0.0f, 70.0f, -120.0f};

	// The expected value is computed rather than written down. A hand-typed
	// slant distance was wrong by 0.07 units the first time and still passed,
	// because the error happened to sit just inside the tolerance - which is
	// the exact way a test stops testing anything.
	const float slant = std::sqrt(70.0f * 70.0f + 120.0f * 120.0f) / kUnits;
	Check(Near(CrosshairDepth(atFeet), slant),
	      "looking down at the same feet gives the true slant distance");
	Check(slant > 1.9f, "which is nearly two metres, and so not the same answer as the face");

	// Sideways offset falls out the same way: something a metre ahead and half
	// a metre to the side is still a metre deep, because depth is measured
	// along the gaze and not to the object.
	CrosshairDepthInput beside = Base();
	beside.targetPosition = NiPoint3{35.0f, 70.0f, 0.0f};
	Check(Near(CrosshairDepth(beside), 1.0f), "a target off to one side keeps its depth");

	// Behind the camera. Reachable in third person, and for a frame whenever a
	// reference outlives the look that found it. A negative depth would hang
	// the quad behind the wearer's head.
	CrosshairDepthInput behind = Base();
	behind.targetPosition = NiPoint3{0.0f, -70.0f, 0.0f};
	Check(Near(CrosshairDepth(behind), 3.0f), "a target behind the camera falls back");

	// Exactly in the eye plane: a depth of zero is not a depth either.
	CrosshairDepthInput edgeOn = Base();
	edgeOn.targetPosition = NiPoint3{70.0f, 0.0f, 120.0f};
	Check(Near(CrosshairDepth(edgeOn), 3.0f), "a target level with the eyes falls back");

	// A gaze with no direction - an identity-shaped world transform on the
	// first frames of a load, before the scene graph has computed one.
	CrosshairDepthInput noGaze = Base();
	noGaze.targetPosition = NiPoint3{0.0f, 70.0f, 0.0f};
	noGaze.gazeDirection = NiPoint3{0.0f, 0.0f, 0.0f};
	Check(Near(CrosshairDepth(noGaze), 3.0f), "a gaze of no length falls back");

	// An unnormalised gaze must not scale the answer. This is the fault that
	// would be hardest to see from inside a headset: the crosshair would sit at
	// a plausible depth that is consistently wrong.
	CrosshairDepthInput longGaze = Base();
	longGaze.targetPosition = NiPoint3{0.0f, 70.0f, 0.0f};
	longGaze.gazeDirection = NiPoint3{0.0f, 5.0f, 0.0f};
	Check(Near(CrosshairDepth(longGaze), 1.0f), "a gaze five units long answers the same metre");

	// Units that are not a scale. The INI is written by hand, and dividing by
	// these would give a depth in nothing at all.
	CrosshairDepthInput zeroUnits = Base();
	zeroUnits.targetPosition = NiPoint3{0.0f, 70.0f, 0.0f};
	zeroUnits.unitsPerMetre = 0.0f;
	Check(Near(CrosshairDepth(zeroUnits), 3.0f), "units of zero fall back");

	CrosshairDepthInput negativeUnits = Base();
	negativeUnits.targetPosition = NiPoint3{0.0f, 70.0f, 0.0f};
	negativeUnits.unitsPerMetre = -70.0f;
	Check(Near(CrosshairDepth(negativeUnits), 3.0f), "negative units fall back");

	// The units really are applied, rather than the answer happening to be
	// right at Oblivion's scale.
	CrosshairDepthInput halfScale = Base();
	halfScale.targetPosition = NiPoint3{0.0f, 70.0f, 0.0f};
	halfScale.unitsPerMetre = 35.0f;
	Check(Near(CrosshairDepth(halfScale), 2.0f), "half the units per metre gives twice the depth");

	// The fallback is whatever the caller says, not a constant hidden in here.
	CrosshairDepthInput otherFallback = Base();
	otherFallback.haveTarget = false;
	otherFallback.fallbackMetres = 7.5f;
	Check(Near(CrosshairDepth(otherFallback), 7.5f), "the fallback is the caller's value");

	// The near end of the pick, where the vergence error is worst and this
	// feature earns its place: something at arm's length reads as arm's length.
	CrosshairDepthInput close = Base();
	close.targetPosition = NiPoint3{0.0f, 35.0f, 0.0f};
	Check(Near(CrosshairDepth(close), 0.5f), "half a metre ahead reads as half a metre");
}

void TestLayoutProbeDue() {
	std::printf("When the layout probe takes its next measurement\n");

	using obvr::camera::kLayoutProbeFrameGap;
	using obvr::camera::LayoutProbeDue;

	// The flow that measures: asked for, and the last measurement is at
	// least the gap ago.
	Check(LayoutProbeDue(true, kLayoutProbeFrameGap, 0),
	      "the gap has passed, so this frame measures");
	Check(LayoutProbeDue(true, 1000 + kLayoutProbeFrameGap, 1000),
	      "exactly at the gap counts as due");

	// Off means off, however long it has been.
	Check(!LayoutProbeDue(false, 100000, 0), "switched off, nothing measures");

	// Between measurements the probe waits - one readback stall every couple
	// of seconds, not one per frame.
	Check(!LayoutProbeDue(true, 1000 + kLayoutProbeFrameGap - 1, 1000),
	      "one frame short of the gap waits");

	// The frame counter wrapping around must not freeze the probe: the
	// difference arithmetic keeps working across the wrap.
	Check(LayoutProbeDue(true, kLayoutProbeFrameGap - 5, 0xFFFFFFFFu - 4),
	      "a wrapped frame counter still measures");
}

void TestMenusCanReachTheWorld() {
	std::printf("When a menu asked to hang in the world actually can\n");

	using obvr::camera::DeliverFrame;
	using obvr::camera::FrameDelivery;
	using obvr::camera::MenusCanReachTheWorld;

	Check(MenusCanReachTheWorld(true, true), "asked for, and the overlay is there to carry it");
	Check(!MenusCanReachTheWorld(false, true), "not asked for");

	// The fault this exists to prevent, and it is not a cosmetic one: the eyes
	// are captured before the 2D pass draws, so without the overlay the world
	// goes out in stereo with the menu neither in it nor in front of it. The
	// wearer would be looking at a menu that is simply not there, with nothing
	// on screen to say why.
	Check(!MenusCanReachTheWorld(true, false),
	      "asked for, but with no overlay the menu would arrive nowhere at all");
	Check(!MenusCanReachTheWorld(false, false), "neither");

	// And the consequence, said through the decision it feeds: with the
	// overlay off, a menu frame goes to the cinema screen, where the menu is
	// part of the picture and therefore visible.
	for (int pass = 0; pass < 2; ++pass) {
		Check(DeliverFrame(pass != 0, true, MenusCanReachTheWorld(true, false), true, 0) ==
		          FrameDelivery::Cinema,
		      "with the overlay off a menu falls back to the screen, where it can be seen");
	}
}

void TestWantsSecondScenePass() {
	std::printf("When the world render runs twice\n");

	using obvr::camera::DeliverFrame;
	using obvr::camera::FrameDelivery;
	using obvr::camera::WantsSecondScenePass;

	// A frame the compositor accepted, a camera the hook actually moved to an
	// eye, and no menu in front.
	Check(WantsSecondScenePass(true, true, false, false),
	      "an open frame with an armed camera and no menu draws twice");

	// Every other flow stays single-pass, each for its own reason.
	Check(!WantsSecondScenePass(false, true, false, false),
	      "no open frame means nobody is waiting for the pictures");
	Check(!WantsSecondScenePass(true, false, false, false),
	      "an unarmed camera has no second viewpoint to draw from");
	Check(!WantsSecondScenePass(true, true, true, false),
	      "a menu on the cinema screen ignores the captures, so a second pass is waste");
	Check(!WantsSecondScenePass(false, false, false, false), "neither open nor armed");
	Check(!WantsSecondScenePass(false, true, true, false), "menu up and no open frame");
	Check(!WantsSecondScenePass(true, false, true, false), "menu up and unarmed");
	Check(!WantsSecondScenePass(false, false, true, false), "all three against it");

	// A menu in the world is a stereo frame like any other, so it wants both
	// eyes - this is the flow that pays for the setting.
	Check(WantsSecondScenePass(true, true, true, true),
	      "a menu asked to hang in the world draws twice like any stereo frame");
	Check(!WantsSecondScenePass(false, true, true, true),
	      "but not on a frame nobody is waiting for");
	Check(!WantsSecondScenePass(true, false, true, true),
	      "and not with an unarmed camera");

	// The property that keeps the render and the delivery agreeing: whenever
	// this says draw twice, the frame is delivered as stereo - so the captures
	// are always submitted. A second pass for a cinema frame would be two
	// renders for a picture that ignores both.
	for (int menu = 0; menu < 2; ++menu) {
		for (int world = 0; world < 2; ++world) {
			const bool menuIsUp = menu != 0;
			const bool menusInWorld = world != 0;
			if (WantsSecondScenePass(true, true, menuIsUp, menusInWorld)) {
				Check(DeliverFrame(true, menuIsUp, menusInWorld, true, 0) ==
				          FrameDelivery::Stereo,
				      "a frame that draws twice is always delivered as stereo");
			}
		}
	}
}

void TestFirstPassDrawsLeftEye() {
	std::printf("Which eye the first world render draws\n");

	using obvr::camera::FirstPassDrawsLeftEye;

	// Both flows, because the whole value of the switch is that the three
	// places reading it move together - and a constant that only ever
	// returned one answer would look exactly like a working switch until
	// somebody swapped the order and found the pair unchanged.
	Check(FirstPassDrawsLeftEye(false), "the left eye is drawn first by default");
	Check(!FirstPassDrawsLeftEye(true), "swapping the order draws the right eye first");
}

void TestWantsHudRedirect() {
	std::printf("When the 2D pass leaves the frame\n");

	using obvr::camera::DeliverFrame;
	using obvr::camera::FrameDelivery;
	using obvr::camera::WantsHudRedirect;

	// The three deliveries, each said once.
	Check(WantsHudRedirect(FrameDelivery::Stereo),
	      "a stereo frame sends the layer to its own texture, because the overlay shows it");
	Check(WantsHudRedirect(FrameDelivery::HeldStereo),
	      "so does a held frame - the overlay is exactly what is still live on those");
	Check(!WantsHudRedirect(FrameDelivery::Cinema),
	      "the cinema screen shows the frame itself, so the layer has to stay in it");
	Check(WantsHudRedirect(FrameDelivery::CinemaOverlay),
	      "the overlay menu shows black eyes and the layer on the quad, so the layer leaves the frame");

	// Now the same question asked the way the game asks it, over every input
	// the decision has - camera pass, menu, setting, and whether a pair is held.
	//
	// That last one is why this loop is written out rather than trusted. It was
	// pinned to true in an earlier version of this test, and the case it left
	// out is the main menu: a menu, no camera pass, no captured pair. That
	// falls back to the cinema screen while the redirect went on taking the
	// layer away, so the title screen had its menu in neither place and the
	// game looked hung. Sixteen combinations cost nothing; the one that was
	// missing cost a session.
	for (int bits = 0; bits < 16; ++bits) {
		const bool hadCameraPass = (bits & 1) != 0;
		const bool menuIsUp = (bits & 2) != 0;
		const bool menusInWorld = (bits & 4) != 0;
		const bool haveHeldEyes = (bits & 8) != 0;

		const FrameDelivery delivery =
			DeliverFrame(hadCameraPass, menuIsUp, menusInWorld, haveHeldEyes, 0);

		// The invariant, both ways round: the layer leaves the frame if and
		// only if something other than the frame is being shown. A menu that
		// is in neither place is what breaking it looks like.
		Check(WantsHudRedirect(delivery) == (delivery != FrameDelivery::Cinema),
		      "the layer leaves the frame exactly when the frame is not what is shown");
	}

	// The main menu on its own, named rather than left inside the loop, because
	// it is the flow that broke and the one a future change would break again.
	Check(DeliverFrame(false, true, true, false, 0) == FrameDelivery::Cinema,
	      "the main menu asked to hang in the world has no pair, so it takes the screen");
	Check(!WantsHudRedirect(DeliverFrame(false, true, true, false, 0)),
	      "and therefore keeps its layer, which is the only copy of it there is");

	// The in-game menu, which is the case the setting exists for: no camera
	// pass either, but a pair is held, so the overlay is live and the layer
	// should leave.
	Check(DeliverFrame(false, true, true, true, 0) == FrameDelivery::HeldStereo,
	      "an in-game menu in the world is held rather than screened");
	Check(WantsHudRedirect(DeliverFrame(false, true, true, true, 0)),
	      "so its layer leaves the frame and arrives as the overlay");

	// The main menu asked onto the quad (2026-10-21): no pair, no camera
	// pass, the laser's menu - CinemaOverlay, and the layer leaves the frame
	// for the quad, the eyes going black. The invariant above holds for it:
	// the frame is not what is shown.
	Check(DeliverFrame(false, true, true, false, 0, true) == FrameDelivery::CinemaOverlay,
	      "the main menu asked onto the quad is delivered as the overlay menu");
	Check(WantsHudRedirect(DeliverFrame(false, true, true, false, 0, true)),
	      "and its layer leaves the frame for the quad");
	for (int bits = 0; bits < 16; ++bits) {
		const FrameDelivery delivery =
			DeliverFrame((bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0, 0, true);
		Check(WantsHudRedirect(delivery) == (delivery != FrameDelivery::Cinema),
		      "with the ask on, the layer still leaves the frame exactly when the frame is not what is shown");
	}
}

// A film the engine plays (the new game's OblivionIntro.bik) is drawn into
// the back buffer while a menu is up (Loading, then RaceSex hidden behind
// it): the held pair or the overlay quad showed nothing of it - black in the
// headset, Windows and Linux 2026-11-11. The film takes the cinema screen.
void TestMovieOwnsScreen() {
	std::printf("A film on the screen\n");

	using obvr::camera::DeliverFrame;
	using obvr::camera::FrameDelivery;
	using obvr::camera::MovieOwnsScreen;
	Check(MovieOwnsScreen(true, false), "a film with no main menu in the stack owns the screen");
	Check(!MovieOwnsScreen(true, true), "the main menu's looping map film stays behind the main menu");
	Check(!MovieOwnsScreen(false, false), "no film, nothing owned");
	Check(!MovieOwnsScreen(false, true), "no film under the main menu, nothing owned");

	// Every other input, with the film on and no world: the cinema screen.
	for (int bits = 0; bits < 16; ++bits) {
		const bool menu = (bits & 1) != 0;
		const bool world = (bits & 2) != 0;
		const bool held = (bits & 4) != 0;
		const bool overlay = (bits & 8) != 0;
		Check(DeliverFrame(false, menu, world, held, 0, overlay, true) == FrameDelivery::Cinema,
		      "a film with no world render is the cinema screen whatever else holds");
		Check(DeliverFrame(false, menu, world, held, 0, overlay, false) ==
		          DeliverFrame(false, menu, world, held, 0, overlay),
		      "without a film nothing changes");
	}
	// The intro's two cases as measured: held eyes from a loaded game under
	// Loading/RaceSex (Windows), and the overlay menu with none (Linux).
	Check(DeliverFrame(false, true, true, true, 0, true, true) == FrameDelivery::Cinema,
	      "the intro over held eyes is no longer the held pair");
	Check(DeliverFrame(false, true, true, false, 0, true, true) == FrameDelivery::Cinema,
	      "the intro with no held eyes is no longer the black overlay menu");
	Check(DeliverFrame(false, false, true, true, 0, false, true) == FrameDelivery::Cinema,
	      "a film starting with no menu is not bridged with the old world");
	// A world drawn wins: the film is not what is shown on such a frame.
	Check(DeliverFrame(true, false, true, true, 0, false, true) == FrameDelivery::Stereo,
	      "a world render with a film flag left set stays stereo");
	Check(DeliverFrame(true, true, true, true, 0, true, true) == FrameDelivery::Stereo,
	      "a menu over a drawn world stays stereo");
	Check(!WantsHudRedirect(DeliverFrame(false, true, true, true, 0, true, true)),
	      "the film's menu layer stays in the frame the cinema screen shows");
}

void TestSweepProbeStage() {
	std::printf("When the probe walks its own rungs\n");

	using obvr::camera::kProbeSinglePass;
	using obvr::camera::kProbeSweep;
	using obvr::camera::kSweepFirstBand;
	using obvr::camera::kSweepSecondBand;
	using obvr::camera::kSweepThirdBand;
	using obvr::camera::SweepProbeStage;

	// Anything but the sweep value is the setting the person asked for, and
	// the world render number does not enter into it. This is the flow every
	// ordinary run takes.
	for (UInt32 configured = 0; configured < 3; ++configured) {
		Check(SweepProbeStage(0, configured) == configured,
		      "a configured rung is used as configured");
		Check(SweepProbeStage(1000, configured) == configured,
		      "and stays that rung however long the run goes on");
	}

	// The sweep itself, band by band, each checked at its first and last
	// world render so a band that slipped by one is a failure rather than a
	// surprise in the log.
	//
	// The opening band is the one the first sweep was missing: it has to
	// start at the very first world render, because by render 260 the HUD
	// had already stopped drawing and no later band could tell why.
	Check(SweepProbeStage(0, kProbeSweep) == kProbeSinglePass,
	      "the sweep opens with no dual pass at all, from the first frame");
	Check(SweepProbeStage(kSweepFirstBand - 1, kProbeSweep) == kProbeSinglePass,
	      "and stays there to the last render before the first band");

	Check(SweepProbeStage(kSweepFirstBand, kProbeSweep) == 1,
	      "the first band adds the second render, and nothing else");
	Check(SweepProbeStage(kSweepSecondBand - 1, kProbeSweep) == 1, "for the whole band");

	Check(SweepProbeStage(kSweepSecondBand, kProbeSweep) == kProbeSinglePass,
	      "the second band takes the second render away again");
	Check(SweepProbeStage(kSweepThirdBand - 1, kProbeSweep) == kProbeSinglePass,
	      "for the whole band");

	Check(SweepProbeStage(kSweepThirdBand, kProbeSweep) == 0,
	      "and the last band runs the whole mechanism");
	Check(SweepProbeStage(kSweepThirdBand + 10000, kProbeSweep) == 0,
	      "and leaves it there, however long the person stands still");

	// The property this sweep rests on, and the one the first sweep could
	// not test: the rung it opens with comes back partway through. If the
	// HUD draws in the first band and not in the third, the switch is one
	// way, and that is a different bug from one the rung keeps setting.
	Check(SweepProbeStage(0, kProbeSweep) == SweepProbeStage(kSweepSecondBand, kProbeSweep),
	      "the opening rung returns after the second render has been tried");

	// And every world render has exactly one rung, none of them outside the
	// four the probe knows.
	for (UInt32 call = 0; call <= kSweepThirdBand + 100; ++call) {
		const UInt32 stage = SweepProbeStage(call, kProbeSweep);
		if (stage > kProbeSinglePass) {
			Check(false, "the sweep named a rung the dual pass does not have");
			break;
		}
	}
	Check(true, "every world render maps to a rung the dual pass has");
}

void TestSecondPassUnderProbe() {
	std::printf("When the probe refuses the second pass\n");

	using obvr::camera::kProbeSinglePass;
	using obvr::camera::WantsSecondScenePass;

	// Rung 3 refuses, whatever the frame wanted - that is the whole point of
	// it, and the two flows that would otherwise have run twice.
	Check(!WantsSecondScenePass(true, true, false, false, kProbeSinglePass),
	      "the rung that cuts the second render cuts it on a frame that wanted it");
	Check(!WantsSecondScenePass(true, true, true, true, kProbeSinglePass),
	      "including a menu asked to hang in the world");

	// Every other rung leaves the plain decision exactly as it was, across all
	// sixteen of its input combinations. This is what stops the probe from
	// changing behaviour when nobody asked it to.
	for (UInt32 rung = 0; rung < 3; ++rung) {
		for (int bits = 0; bits < 16; ++bits) {
			const bool frameOpen = (bits & 1) != 0;
			const bool armed = (bits & 2) != 0;
			const bool menuIsUp = (bits & 4) != 0;
			const bool menusInWorld = (bits & 8) != 0;
			if (WantsSecondScenePass(frameOpen, armed, menuIsUp, menusInWorld, rung) !=
			    WantsSecondScenePass(frameOpen, armed, menuIsUp, menusInWorld)) {
				Check(false, "a probe rung changed a decision it has no business changing");
				return;
			}
		}
	}
	Check(true, "every other rung leaves the decision exactly as it was");

	// And the refusal does not resurrect a frame that had no second pass to
	// begin with: rung 3 refuses those too, rather than flipping them.
	for (int bits = 0; bits < 16; ++bits) {
		const bool frameOpen = (bits & 1) != 0;
		const bool armed = (bits & 2) != 0;
		const bool menuIsUp = (bits & 4) != 0;
		const bool menusInWorld = (bits & 8) != 0;
		if (WantsSecondScenePass(frameOpen, armed, menuIsUp, menusInWorld, kProbeSinglePass)) {
			Check(false, "the cutting rung let a second pass through");
			return;
		}
	}
	Check(true, "the cutting rung refuses every frame, however the frame was shaped");
}

// A load replaces the world (docs/release-hardening.md section 4): OBVR's
// second pass stays out of it, as the single-pass rung keeps it out, and the
// frame promises one picture - the engine's own render untouched.
void TestNoSecondPassWhileLoading() {
	std::printf("No second scene pass while the game loads\n");

	using obvr::camera::DeliversDualEyes;
	using obvr::camera::kProbeSinglePass;
	using obvr::camera::PassRungFor;
	using obvr::camera::WantsSecondScenePass;

	Check(PassRungFor(0, true) == kProbeSinglePass, "a loading frame: the single-pass rung");
	Check(PassRungFor(0, false) == 0, "any other frame: the rung as it was");
	Check(PassRungFor(1, false) == 1 && PassRungFor(2, false) == 2 && PassRungFor(kProbeSinglePass, false) == kProbeSinglePass,
	      "the probe's own rungs pass through untouched");
	Check(PassRungFor(1, true) == kProbeSinglePass && PassRungFor(2, true) == kProbeSinglePass,
	      "and a load cuts them too");

	// The property: while loading, no frame shape runs a second pass, and no
	// frame promises two eyes - the two decisions read the same rung.
	for (int bits = 0; bits < 16; ++bits) {
		const bool frameOpen = (bits & 1) != 0;
		const bool armed = (bits & 2) != 0;
		const bool menuIsUp = (bits & 4) != 0;
		const bool menusInWorld = (bits & 8) != 0;
		if (WantsSecondScenePass(frameOpen, armed, menuIsUp, menusInWorld, PassRungFor(0, true))) {
			Check(false, "a loading frame ran a second pass");
			return;
		}
	}
	Check(!DeliversDualEyes(true, true, PassRungFor(0, true)), "a loading frame promises one picture");
	Check(DeliversDualEyes(true, true, PassRungFor(0, false)) &&
	          WantsSecondScenePass(true, true, false, false, PassRungFor(0, false)),
	      "out of the load: both again");
}

void TestDeliversDualEyes() {
	std::printf("When the frame promises two captured eyes\n");

	using obvr::camera::DeliversDualEyes;
	using obvr::camera::kProbeSinglePass;

	// The one flow that promises them: dual stereo, a hooked scene render,
	// and a rung that lets the second render happen.
	Check(DeliversDualEyes(true, true, 0), "dual stereo on a hooked render delivers two eyes");

	// Each refusal on its own, so a change that collapses two of them into
	// one is a failure rather than a subtlety.
	Check(!DeliversDualEyes(false, true, 0), "another stereo mode captures nothing to submit");
	Check(!DeliversDualEyes(true, false, 0),
	      "an unhooked scene render never runs the passes that capture");
	Check(!DeliversDualEyes(true, true, kProbeSinglePass),
	      "the rung that cuts the second render leaves only one picture");

	// The property this exists for: whenever the second pass will not run,
	// the frame must not promise two eyes - or the submit waits on captures
	// that never arrive and the headset holds the last pair it got.
	for (int bits = 0; bits < 16; ++bits) {
		const bool frameOpen = (bits & 1) != 0;
		const bool armed = (bits & 2) != 0;
		const bool menuIsUp = (bits & 4) != 0;
		const bool menusInWorld = (bits & 8) != 0;
		if (obvr::camera::WantsSecondScenePass(frameOpen, armed, menuIsUp, menusInWorld,
		                                       kProbeSinglePass)) {
			Check(false, "the cutting rung ran a second pass after all");
			return;
		}
		if (DeliversDualEyes(true, true, kProbeSinglePass)) {
			Check(false, "a frame promised two eyes on a rung that renders once");
			return;
		}
	}
	Check(true, "a rung that renders once never promises two eyes");

	// And every other rung keeps the promise it always made, so switching
	// the probe off restores exactly the previous behaviour.
	for (UInt32 rung = 0; rung < 3; ++rung) {
		if (!DeliversDualEyes(true, true, rung)) {
			Check(false, "an ordinary rung stopped delivering two eyes");
			return;
		}
	}
	Check(true, "every ordinary rung delivers two eyes exactly as before");
}

void TestAimPitchWanted() {
	std::printf("Aim follows the gaze - when\n");

	using obvr::camera::AimPitchWanted;

	// (enabled, headset, thirdPerson, thirdPersonAllowed, menu, attacking)
	Check(AimPitchWanted(true, true, false, true, false, false),
	      "switched on, headset delivering, first person, no menu: the gaze aims");

	// First person needs no attack - the pitch is written on every frame
	// there, because that camera does not depend on it.
	Check(AimPitchWanted(true, true, false, false, false, false),
	      "first person aims whether or not anything is being aimed, and whatever the "
	      "third person switch says");

	Check(!AimPitchWanted(false, true, false, true, false, true), "switched off, nothing is written");

	// Without a headset the head decides nothing, so the mouse is still the
	// only way to aim. Writing a pitch then would take the player's aim away
	// on a machine that never asked for VR.
	Check(!AimPitchWanted(true, false, false, true, false, true),
	      "no headset: the mouse keeps the aim it has always had");

	// Third person, measured: the engine builds that camera from rotX, so the
	// field is written only while something is aimed, and only with the
	// switch on.
	Check(AimPitchWanted(true, true, true, true, false, true),
	      "third person, allowed, aiming: the pitch is borrowed for the shot");
	Check(!AimPitchWanted(true, true, true, true, false, false),
	      "third person, allowed, not aiming: the mouse keeps its tilt");
	Check(!AimPitchWanted(true, true, true, false, false, true),
	      "third person with the switch off is left alone even while aiming");

	// The trap the crosshair fell into first: with Menus=world a dialogue is a
	// menu over a world that is still being drawn, so "the world is live" is
	// not the same question as "nothing is open".
	Check(!AimPitchWanted(true, true, false, true, true, true),
	      "nothing is aimed while a menu is up");

	// Every combination, so that a gate added later without a test still gets
	// exercised here.
	for (int bits = 0; bits < 64; ++bits) {
		const bool enabled = (bits & 1) != 0;
		const bool headset = (bits & 2) != 0;
		const bool third = (bits & 4) != 0;
		const bool allowed = (bits & 8) != 0;
		const bool menu = (bits & 16) != 0;
		const bool attacking = (bits & 32) != 0;
		const bool expected =
			enabled && headset && !menu && (!third || (allowed && attacking));
		if (AimPitchWanted(enabled, headset, third, allowed, menu, attacking) != expected) {
			Check(false, "one of the sixty-four gate combinations disagrees");
			return;
		}
	}
	Check(true, "all sixty-four combinations of the six gates agree");
}

void TestHandGrip() {
	std::printf("The fingers close around a held object\n");
	using obvr::game::CurledAboutZ;
	using obvr::game::FingerCurlDegrees;
	using obvr::game::HandGripWanted;
	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };
	for (int mask = 0; mask < 8; ++mask) {
		const bool right = (mask & 1) != 0;
		const bool holding = (mask & 2) != 0;
		const bool left = (mask & 4) != 0;
		Check(HandGripWanted(right, holding, left) == (holding && right != left),
		      "only the hand that grabbed, only while the engine holds");
	}
	Check(FingerCurlDegrees("Bip01 R Finger1", 40.0f) == 40.0f &&
	          FingerCurlDegrees("Bip01 R Finger12", 40.0f) == 40.0f,
	      "a finger's links bend the full curl");
	Check(FingerCurlDegrees("Bip01 R Finger0", 40.0f) == 20.0f &&
	          FingerCurlDegrees("Bip01 L Finger02", 40.0f) == 20.0f,
	      "the thumb's links half of it");
	Check(FingerCurlDegrees("Bip01 R Hand", 40.0f) == 40.0f && FingerCurlDegrees(nullptr, 40.0f) == 40.0f,
	      "no finger in the name: the curl as given");
	const obvr::NiMatrix33 bent = CurledAboutZ(obvr::NiMatrix33::Identity(), 90.0f);
	Check(Near(bent.data[0][0], 0.0f) && Near(bent.data[1][0], 1.0f) && Near(bent.data[2][2], 1.0f),
	      "90 degrees about z takes the link's x (along the finger) to y, z unchanged");
	obvr::NiMatrix33 base = CurledAboutZ(obvr::NiMatrix33::Identity(), 30.0f);
	const obvr::NiMatrix33 twice = CurledAboutZ(base, 30.0f);
	const obvr::NiMatrix33 once = CurledAboutZ(obvr::NiMatrix33::Identity(), 60.0f);
	Check(Near(twice.data[0][0], once.data[0][0]) && Near(twice.data[1][0], once.data[1][0]),
	      "bent on top of the link's own rotation");
	const obvr::NiMatrix33 zero = CurledAboutZ(base, 0.0f);
	Check(Near(zero.data[0][0], base.data[0][0]) && Near(zero.data[0][1], base.data[0][1]),
	      "no curl: the rotation it had");
}

void TestNearItems() {
	std::printf("Items near the hands, by distance\n");
	using namespace obvr::game;
	const auto Near = [](float a, float b) { return a - b < 1e-3f && b - a < 1e-3f; };
	Check(IsHandItemType(0x28) && IsHandItemType(0x1B) && IsHandItemType(0x21) &&
	          IsHandItemType(0x14) && IsHandItemType(0x2A),
	      "potions, misc, weapons, armour, sigil stones can be taken");
	Check(!IsHandItemType(0x17) && !IsHandItemType(0x18) && !IsHandItemType(0x1C) &&
	          !IsHandItemType(0x23) && !IsHandItemType(0x00),
	      "containers, doors, statics, NPCs are not items");
	Check(ReachMarkerWanted(true, 0x28, true, false) && ReachMarkerWanted(true, 0x28, false, true),
	      "the ring and tooltip: an item near either hand");
	Check(!ReachMarkerWanted(true, 0x23, true, true) && !ReachMarkerWanted(true, 0x24, true, true),
	      "an NPC or creature under the pick in a fight: no ring, no tooltip");
	Check(!ReachMarkerWanted(true, 0x28, false, false), "an item out of reach: none");
	Check(!ReachMarkerWanted(false, 0x28, true, true), "nothing under the pick: none");
	Check(Near(NearSideWeight(30.0f, 21.0f, 7.0f), 0.0f) && Near(NearSideWeight(21.0f, 21.0f, 7.0f), 0.0f),
	      "at the marker's distance or beyond: the middle");
	Check(Near(NearSideWeight(7.0f, 21.0f, 7.0f), 1.0f) && Near(NearSideWeight(0.0f, 21.0f, 7.0f), 1.0f),
	      "from the threshold in: the near side wins");
	Check(Near(NearSideWeight(14.0f, 21.0f, 7.0f), 0.5f) &&
	          NearSideWeight(10.0f, 21.0f, 7.0f) > NearSideWeight(18.0f, 21.0f, 7.0f),
	      "between: the closer the hand, the closer the ring - half way there at half way");
	Check(Near(NearSideWeight(36.75f, 70.0f, 3.5f), 0.5f) && Near(NearSideWeight(66.675f, 70.0f, 3.5f), 0.05f),
	      "evenly from a metre to 5 cm: no jump at the start");
	Check(GripTakes(20.0f, false, 21.0f, 70.0f) && GripTakes(20.0f, true, 21.0f, 0.0f),
	      "within the grab's reach: anything, pull or not");
	Check(GripTakes(65.0f, true, 21.0f, 70.0f), "an item 93 cm away with a metre of pull: taken, it floats in");
	Check(!GripTakes(65.0f, false, 21.0f, 70.0f),
	      "a body or anything not an item that far: not pulled");
	Check(!GripTakes(65.0f, true, 21.0f, 0.0f), "pull reach 0: off");
	Check(!GripTakes(90.0f, true, 21.0f, 70.0f), "beyond the pull's reach: nothing");
	Check(!GrabMayTakeTarget(true),
	      "a living person or creature under the hand: the grab key stays up (a mod's snatch is a theft)");
	Check(GrabMayTakeTarget(false), "anything else - an item, a body, a dead one: the grab key as before");
	Check(Near(NearSideWeight(5.0f, 7.0f, 7.0f), 1.0f) && Near(NearSideWeight(9.0f, 7.0f, 7.0f), 0.0f),
	      "a marker distance no larger than the threshold: a step at it");
	const obvr::NiPoint3 middle{0.0f, 0.0f, 0.0f};
	const obvr::NiPoint3 neck{10.0f, 0.0f, 0.0f};
	const obvr::NiPoint3 atMiddle = NearSideAimPoint(middle, neck, 0.0f);
	const obvr::NiPoint3 atNeck = NearSideAimPoint(middle, neck, 1.0f);
	const obvr::NiPoint3 halfway = NearSideAimPoint(middle, neck, 0.5f);
	Check(Near(atMiddle.x, 0.0f) && Near(atNeck.x, 9.0f) && Near(halfway.x, 4.5f),
	      "the aim moves from the middle to just inside the near side");
	Check(VertexInBound(obvr::NiPoint3{3.0f, 4.0f, 0.0f}, middle, 5.0f) &&
	          VertexInBound(obvr::NiPoint3{0.0f, 0.0f, 6.2f}, middle, 5.0f),
	      "a vertex on its bound, with a little slack: the read is trusted");
	Check(!VertexInBound(obvr::NiPoint3{0.0f, 0.0f, 50.0f}, middle, 5.0f) &&
	          !VertexInBound(middle, middle, -1.0f),
	      "a vertex far outside, or a nonsense radius: the read is refused");
	const obvr::NiPoint3 hand{0.0f, 0.0f, 0.0f};
	Check(Near(SurfaceDistance(hand, obvr::NiPoint3{10.0f, 0.0f, 0.0f}, 4.0f), 6.0f),
	      "the distance is to the bound's surface");
	Check(SurfaceDistance(hand, obvr::NiPoint3{2.0f, 0.0f, 0.0f}, 4.0f) == 0.0f,
	      "a hand inside the bound is at no distance");
	const auto Hand = [](const obvr::NiPoint3& at, bool valid) {
		SearchHand h;
		h.position = at;
		h.valid = valid;
		return h;
	};
	const SearchHand right = Hand(obvr::NiPoint3{0.0f, 0.0f, 0.0f}, true);
	const SearchHand left = Hand(obvr::NiPoint3{-40.0f, 0.0f, 0.0f}, true);
	NearItem best;
	ConsiderNearItem(best, 1, obvr::NiPoint3{-45.0f, 0.0f, 0.0f}, 2.0f, right, left, 21.0f, 21.0f);
	Check(best.valid && best.left && best.ref == 1u && Near(best.distance, 3.0f),
	      "an item at the left hand, not pointed at: found for the left hand");
	ConsiderNearItem(best, 2, obvr::NiPoint3{15.0f, 0.0f, 0.0f}, 2.0f, right, left, 21.0f, 21.0f);
	Check(best.ref == 1u, "a farther one does not take its place");
	ConsiderNearItem(best, 3, obvr::NiPoint3{3.0f, 0.0f, 0.0f}, 2.0f, right, left, 21.0f, 21.0f);
	Check(best.ref == 3u && !best.left, "a nearer one at the right hand does");
	NearItem none;
	ConsiderNearItem(none, 4, obvr::NiPoint3{100.0f, 0.0f, 0.0f}, 2.0f, right, left, 21.0f, 21.0f);
	Check(!none.valid, "out of reach of both: nothing");
	NearItem leftOnly;
	ConsiderNearItem(leftOnly, 5, obvr::NiPoint3{3.0f, 0.0f, 0.0f}, 2.0f,
	                 Hand(obvr::NiPoint3{0.0f, 0.0f, 0.0f}, false), left, 21.0f, 21.0f);
	Check(!leftOnly.valid, "a hand that is not looking (untracked, or not the gripping one) finds nothing");
	NearItem tie;
	ConsiderNearItem(tie, 6, obvr::NiPoint3{-20.0f, 0.0f, 0.0f}, 2.0f, right, left, 21.0f, 21.0f);
	Check(tie.valid && !tie.left, "a tie goes to the right hand");
	// Up to a metre, but beyond the grab's reach only where the laser points.
	SearchHand pointing = Hand(obvr::NiPoint3{0.0f, 0.0f, 0.0f}, true);
	pointing.direction = obvr::NiPoint3{0.0f, 1.0f, 0.0f};
	const SearchHand noLeft = Hand(obvr::NiPoint3{0.0f, 0.0f, 0.0f}, false);
	NearItem ahead;
	ConsiderNearItem(ahead, 7, obvr::NiPoint3{5.0f, 60.0f, 0.0f}, 2.0f, pointing, noLeft, 70.0f,
	                 21.0f);
	Check(ahead.valid && ahead.ref == 7u, "90 cm away where the laser points: found, the ring comes");
	NearItem aside;
	ConsiderNearItem(aside, 8, obvr::NiPoint3{60.0f, 0.0f, 0.0f}, 2.0f, pointing, noLeft, 70.0f,
	                 21.0f);
	Check(!aside.valid, "90 cm away off to the side: not reached for, the laser keeps the pick");
	NearItem close;
	ConsiderNearItem(close, 9, obvr::NiPoint3{0.0f, -15.0f, 0.0f}, 2.0f, pointing, noLeft, 70.0f,
	                 21.0f);
	Check(close.valid, "within the grab's reach: found wherever the laser points");
	// The open hand brought to it: the laser elsewhere, the palm towards it.
	SearchHand palmTowards = pointing;
	palmTowards.palm = obvr::NiPoint3{1.0f, 0.0f, 0.0f};
	NearItem byPalm;
	ConsiderNearItem(byPalm, 10, obvr::NiPoint3{60.0f, 0.0f, 0.0f}, 2.0f, palmTowards, noLeft,
	                 70.0f, 21.0f);
	Check(byPalm.valid, "the palm turned to it, the laser elsewhere: found");
	// Before three items, pointing at one: that one, not the nearest (the beta
	// tester, 2026-10-03).
	NearItem three;
	ConsiderNearItem(three, 11, obvr::NiPoint3{-20.0f, 50.0f, 0.0f}, 3.0f, pointing, noLeft, 140.0f, 21.0f);
	ConsiderNearItem(three, 12, obvr::NiPoint3{0.0f, 90.0f, 0.0f}, 3.0f, pointing, noLeft, 140.0f, 21.0f);
	ConsiderNearItem(three, 13, obvr::NiPoint3{20.0f, 40.0f, 0.0f}, 3.0f, pointing, noLeft, 140.0f, 21.0f);
	Check(three.valid && three.ref == 12u && three.rankClass == kPickLaserOn,
	      "three in front, the laser on the farthest: the farthest is taken");
	NearItem twoInCone;
	ConsiderNearItem(twoInCone, 14, obvr::NiPoint3{20.0f, 50.0f, 0.0f}, 2.0f, pointing, noLeft, 140.0f, 21.0f);
	ConsiderNearItem(twoInCone, 15, obvr::NiPoint3{15.0f, 90.0f, 0.0f}, 2.0f, pointing, noLeft, 140.0f, 21.0f);
	Check(twoInCone.ref == 15u && twoInCone.rankClass == kPickLaserCone,
	      "neither on the laser, both in its cone: the one nearer the laser, though farther");
	NearItem reachVsAim;
	ConsiderNearItem(reachVsAim, 16, obvr::NiPoint3{15.0f, 0.0f, 0.0f}, 2.0f, pointing, noLeft, 140.0f, 21.0f);
	ConsiderNearItem(reachVsAim, 17, obvr::NiPoint3{0.0f, 60.0f, 0.0f}, 2.0f, pointing, noLeft, 140.0f, 21.0f);
	Check(reachVsAim.ref == 16u && reachVsAim.rankClass == kPickInReach,
	      "one within the grab's reach, one on the laser: the one in reach (the hand brought to things)");
	NearItem touchVsAim;
	ConsiderNearItem(touchVsAim, 18, obvr::NiPoint3{0.0f, 60.0f, 0.0f}, 2.0f, pointing, noLeft, 140.0f, 21.0f);
	ConsiderNearItem(touchVsAim, 19, obvr::NiPoint3{4.0f, -3.0f, 0.0f}, 2.0f, pointing, noLeft, 140.0f, 21.0f);
	Check(touchVsAim.ref == 19u && touchVsAim.rankClass == kPickTouched, "one touched, one on the laser: the touched");
	// The open palm near a thing against the laser on a far one (the tester,
	// 2026-10-07): the palm's, within 60 cm; farther, the laser's.
	SearchHand palmAside = pointing;
	palmAside.palm = obvr::NiPoint3{1.0f, 0.0f, 0.0f};
	NearItem palmVsAim;
	ConsiderNearItem(palmVsAim, 20, obvr::NiPoint3{0.0f, 90.0f, 0.0f}, 2.0f, palmAside, noLeft, 140.0f, 21.0f);
	ConsiderNearItem(palmVsAim, 21, obvr::NiPoint3{35.0f, 0.0f, 0.0f}, 2.0f, palmAside, noLeft, 140.0f, 21.0f);
	Check(palmVsAim.ref == 21u && palmVsAim.rankClass == kPickPalmNear,
	      "the palm 33 units from a thing, the laser on a far one: the palm's");
	NearItem palmFarVsAim;
	ConsiderNearItem(palmFarVsAim, 22, obvr::NiPoint3{0.0f, 90.0f, 0.0f}, 2.0f, palmAside, noLeft, 140.0f, 21.0f);
	ConsiderNearItem(palmFarVsAim, 23, obvr::NiPoint3{60.0f, 0.0f, 0.0f}, 2.0f, palmAside, noLeft, 140.0f, 21.0f);
	Check(palmFarVsAim.ref == 22u && palmFarVsAim.rankClass == kPickLaserOn,
	      "the palm 58 units from a thing: the laser's far one");
	NearItem twoPalm;
	ConsiderNearItem(twoPalm, 24, obvr::NiPoint3{35.0f, 0.0f, 0.0f}, 2.0f, palmAside, noLeft, 140.0f, 21.0f);
	ConsiderNearItem(twoPalm, 25, obvr::NiPoint3{28.0f, 5.0f, 0.0f}, 2.0f, palmAside, noLeft, 140.0f, 21.0f);
	Check(twoPalm.ref == 25u, "two near the palm: the nearer");
	Check(LaserMissRadians(obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 1, 0}, obvr::NiPoint3{0, 50, 0}, 3.0f) == 0.0f &&
	          LaserMissRadians(obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 50, 0}, 3.0f) <
	              0.0f &&
	          LaserMissRadians(obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 1, 0}, obvr::NiPoint3{0, 1, 0}, 3.0f) <
	              0.0f,
	      "the laser through the bound: no miss; no laser, or the hand inside: none to tell");
	Check(Near(LaserMissRadians(obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 1, 0}, obvr::NiPoint3{50, 50, 0}, 0.0f),
	           0.7854f),
	      "45 degrees off, a point: 45 degrees");
	Check(ReachingForWithHand(palmTowards, obvr::NiPoint3{50.0f, 50.0f, 0.0f}, 50.0f, 21.0f) &&
	          !ReachingForWithHand(palmTowards, obvr::NiPoint3{-60.0f, 0.0f, 0.0f}, 50.0f, 21.0f),
	      "the palm's cone is wider (45 degrees in), and the back of the hand does not count");
	SearchHand palmAway = pointing;
	palmAway.palm = obvr::NiPoint3{-1.0f, 0.0f, 0.0f};
	Check(ReachingForWithHand(palmAway, obvr::NiPoint3{5.0f, 60.0f, 0.0f}, 50.0f, 21.0f),
	      "the palm away but the laser on it: still found");
	Check(!ReachingForWithHand(pointing, obvr::NiPoint3{60.0f, 0.0f, 0.0f}, 50.0f, 21.0f),
	      "no palm direction known: the laser alone, as before");
	Check(ReachingFor(obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{60, 0, 0},
	                  50.0f, 21.0f, kReachingConeCos) &&
	          ReachingFor(obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 1, 0},
	                      obvr::NiPoint3{0, 0, 0}, 50.0f, 21.0f, kReachingConeCos),
	      "no laser direction, or the hand at the middle: no gate");
	Check(ReachingFor(obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 2, 0}, obvr::NiPoint3{30, 50, 0},
	                  50.0f, 21.0f, kReachingConeCos) &&
	          !ReachingFor(obvr::NiPoint3{0, 0, 0}, obvr::NiPoint3{0, 2, 0},
	                       obvr::NiPoint3{50, 50, 0}, 50.0f, 21.0f, kReachingConeCos),
	      "the cone: 31 degrees off is in, 45 is out");
}

void TestFloatToHand() {
	std::printf("A new hold floats to the hand\n");
	using namespace obvr::game;
	using obvr::NiPoint3;
	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };
	Check(Near(FloatSeconds(0.0f, 140.0f), kFloatMinSeconds) && Near(FloatSeconds(-5.0f, 140.0f), kFloatMinSeconds),
	      "an object already in the hand: the shortest float");
	Check(Near(FloatSeconds(21.0f, 140.0f), 0.15f), "30 cm away at 2 m/s: 0.15 s");
	Check(Near(FloatSeconds(70.0f, 0.0f), 0.25f) && Near(FloatSeconds(70.0f, -3.0f), 0.25f),
	      "no speed set: the default 4 m/s, a metre in a quarter second");
	Check(Near(FloatSeconds(70.0f, 140.0f), 0.5f) && Near(FloatSeconds(70.0f, 700.0f), 0.1f),
	      "the speed sets the time: a metre at 2 m/s half a second, at 10 m/s a tenth");
	Check(Near(FloatSeconds(1000.0f, 140.0f), kFloatMaxSeconds), "never longer than the most");
	Check(Near(FloatWeight(0.0f, 0.2f), 0.0f) && Near(FloatWeight(0.2f, 0.2f), 1.0f) &&
	          Near(FloatWeight(5.0f, 0.2f), 1.0f) && Near(FloatWeight(-1.0f, 0.2f), 0.0f),
	      "from where it lay to the grip, and there it stays");
	Check(Near(FloatWeight(0.1f, 0.2f), 0.5f) && FloatWeight(0.02f, 0.2f) < 0.1f,
	      "eased: slow to leave, halfway at half the time");
	Check(Near(FloatWeight(0.0f, 0.0f), 1.0f), "no duration: already there");
	const NiPoint3 p = FloatPoint(NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{10.0f, 20.0f, 0.0f}, 0.25f);
	Check(Near(p.x, 2.5f) && Near(p.y, 5.0f), "the held point along the way");
}

void TestPlayerLookAt() {
	std::printf("Where NPCs look at the player\n");
	using namespace obvr::game;
	Check(LookAtFromEyes(true, true, false), "first person with the headset's eyes known: the eyes");
	Check(!LookAtFromEyes(true, true, true), "third person: the game's own head");
	Check(!LookAtFromEyes(true, false, false), "no eyes this frame: the game's own point");
	Check(!LookAtFromEyes(false, true, false), "no headset: the game's own point");
	const obvr::NiPoint3 p = LookAtPointFromEyes(obvr::NiPoint3{10.0f, 20.0f, 130.0f});
	Check(p.x == 10.0f && p.y == 20.0f && p.z == 124.0f,
	      "six units under the eyes, as the game takes it under Camera01");
	const obvr::NiPoint3 eyes{10, 20, 130};
	const obvr::NiPoint3 raisedHand{40, 50, 300};
	const obvr::NiPoint3 npc{100, 200, 0};
	DialogFocus s;
	s.Step(false);
	Check(!s.active, "an idle frame does not begin a conversation");
	s.Observe(true, true, eyes, true, npc);
	Check(s.active && s.eyesValid && s.speakerValid && s.eyes.z == 130 && s.speaker.x == 100,
	      "NPC approach freezes gameplay eyes and records actual speaker without a pick");
	s.Step(false);
	s.Observe(true, true, raisedHand, true, obvr::NiPoint3{110, 210, 0});
	Check(s.eyes.z == 130 && s.speaker.x == 110,
	      "repeated approach calls update speaker but cannot replace eyes with raised hand");
	s.Step(true);
	for (int frame = 0; frame < 200; ++frame) s.Step(true);
	Check(s.active && s.eyes.z == 130, "menu keeps the original eye position without new camera calls");
	s.Step(false);
	Check(!s.active && !s.eyesValid && !s.speakerValid, "menu exit clears focus even without a null camera call");
	s.Observe(true, true, raisedHand, true, npc);
	Check(s.eyes.z == 300, "a second conversation captures the new gameplay position");
	s.Observe(false, true, eyes, true, npc);
	Check(!s.active && !s.eyesValid && !s.speakerValid, "explicit end clears both anchors");
	s.Observe(false, false, eyes, false, npc);
	Check(!s.active, "repeated end stays clear");
	s.Observe(true, true, eyes, true, npc);
	s.Step(false);
	for (int frame = 0; frame < 3; ++frame) s.Step(false);
	Check(s.active, "approach tolerates the three-frame gap before the menu");
	s.Step(false);
	Check(!s.active && !s.speakerValid, "cancelled approach expires and cannot supply a later speaker");
	s.Observe(true, false, eyes, false, npc);
	s.Observe(true, true, raisedHand, true, npc);
	Check(!s.eyesValid && s.speakerValid, "missing pre-dialogue eyes cannot be replaced by transition camera");
	s.Observe(true, true, eyes, false, npc);
	Check(!s.speakerValid, "an invalid updated speaker clears the previous target");
	bool matrix = true;
	for (int active = 0; active < 2; ++active)
	for (int menu = 0; menu < 2; ++menu)
	for (int frozen = 0; frozen < 2; ++frozen)
	for (int wanted = 0; wanted < 2; ++wanted)
	for (int third = 0; third < 2; ++third)
	for (int live = 0; live < 2; ++live) {
		DialogFocus focus;
		focus.active = active != 0;
		focus.sawMenu = menu != 0;
		focus.eyesValid = frozen != 0;
		// The frozen eyes only with the conversation's menu up; the live ones
		// before it and outside it (the approach follows the player).
		const bool holding = active && menu;
		const bool expected = wanted && (holding ? frozen : (!third && live));
		matrix = matrix && focus.UseEyes(wanted != 0, third != 0, live != 0) == expected;
		matrix = matrix && focus.TakesLiveEyes() == (active && !menu);
	}
	Check(matrix, "all 64 headset, POV, menu, live-eye and frozen-eye selection combinations");
	const float bad[] = {std::numeric_limits<float>::quiet_NaN(),
	                     std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
	                     1.0e7f, -1.0e7f};
	bool refused = true;
	for (float value : bad) {
		for (int axis = 0; axis < 3; ++axis) {
			obvr::NiPoint3 invalid = eyes;
			if (axis == 0) invalid.x = value;
			if (axis == 1) invalid.y = value;
			if (axis == 2) invalid.z = value;
			DialogFocus focus;
			focus.Observe(true, true, invalid, true, invalid);
			refused = refused && !focus.eyesValid && !focus.speakerValid;
		}
	}
	Check(refused, "non-finite and out-of-bounds positions are refused on every axis");
}

void TestAttachesInHand() {
	std::printf("Which holds sit in the hand, as they lay\n");
	using namespace obvr::game;
	Check(AttachesInHand(true, false, false) && AttachesInHand(true, true, true) &&
	          AttachesInHand(true, false, true) && AttachesInHand(true, true, false),
	      "in the hand: every object, touched point or not");
	Check(AttachesInHand(false, true, true), "levitated: a small thing with a touched point");
	Check(!AttachesInHand(false, true, false), "levitated: a small thing with no touched point stays on the spring");
	Check(!AttachesInHand(false, false, true) && !AttachesInHand(false, false, false),
	      "levitated: anything bigger stays on the spring");
	// Kept as it lay: at the moment the grip closes the object is where it was,
	// whatever way the hand is turned; a turn of the wrist turns it from there.
	const auto Near = [](float a, float b) { return a - b < 1e-3f && b - a < 1e-3f; };
	const obvr::NiMatrix33 hand = obvr::EulerToMatrix(20.0f, -35.0f, 70.0f);
	const obvr::NiMatrix33 lay = obvr::EulerToMatrix(0.0f, 90.0f, 10.0f);
	const obvr::NiPoint3 at{40.0f, 5.0f, -3.0f};
	const obvr::NiPoint3 side = at + lay * obvr::NiPoint3{4.0f, 0.0f, 0.0f};
	const HeldAttachment a = CaptureAttachment(hand, lay, at, 1.0f, side);
	const HeldPose first = AttachedPose(hand, side, a, 1.0f);
	bool same = Near(first.pos.x, at.x) && Near(first.pos.y, at.y) && Near(first.pos.z, at.z);
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			same = same && Near(first.rot.data[r][c], lay.data[r][c]);
		}
	}
	Check(same, "the grip closing moves and turns nothing: the object keeps how it lay");
	const HeldPose later = AttachedPose(obvr::NiMatrix33::Identity(), obvr::NiPoint3{0, 0, 0}, a, 1.0f);
	const obvr::NiPoint3 held = later.pos + later.rot * a.pivotLocal;
	Check(Near(held.x, 0.0f) && Near(held.y, 0.0f) && Near(held.z, 0.0f),
	      "the marked side stays in the grip as the hand moves on");
}

void TestHavokQuaternion() {
	std::printf("A rotation as Havok's quaternion\n");
	using obvr::game::QuaternionFromRotation;
	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };
	// Back to a matrix by the standard formula, to compare with the original.
	const auto Back = [](const float q[4]) {
		const float x = q[0], y = q[1], z = q[2], w = q[3];
		obvr::NiMatrix33 m;
		m.data[0][0] = 1 - 2 * (y * y + z * z);
		m.data[0][1] = 2 * (x * y - z * w);
		m.data[0][2] = 2 * (x * z + y * w);
		m.data[1][0] = 2 * (x * y + z * w);
		m.data[1][1] = 1 - 2 * (x * x + z * z);
		m.data[1][2] = 2 * (y * z - x * w);
		m.data[2][0] = 2 * (x * z - y * w);
		m.data[2][1] = 2 * (y * z + x * w);
		m.data[2][2] = 1 - 2 * (x * x + y * y);
		return m;
	};
	const auto Same = [&](const obvr::NiMatrix33& a, const obvr::NiMatrix33& b) {
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 3; ++c) {
				if (!Near(a.data[r][c], b.data[r][c])) {
					return false;
				}
			}
		}
		return true;
	};
	float q[4];
	QuaternionFromRotation(obvr::NiMatrix33::Identity(), q);
	Check(Near(q[0], 0) && Near(q[1], 0) && Near(q[2], 0) && Near(q[3], 1),
	      "no turn: (0, 0, 0, 1), w last as Havok keeps it");
	const obvr::NiMatrix33 turns[] = {
		obvr::EulerToMatrix(0.0f, 0.0f, 90.0f), obvr::EulerToMatrix(30.0f, -50.0f, 120.0f),
		obvr::EulerToMatrix(180.0f, 0.0f, 0.0f), obvr::EulerToMatrix(0.0f, 180.0f, 0.0f),
		obvr::EulerToMatrix(0.0f, 0.0f, 180.0f), obvr::EulerToMatrix(170.0f, 5.0f, -175.0f)};
	bool all = true;
	for (const obvr::NiMatrix33& m : turns) {
		QuaternionFromRotation(m, q);
		const float length = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
		all = all && Near(length, 1.0f) && Same(Back(q), m);
	}
	Check(all, "any turn, the half turns included: a unit quaternion of the same rotation");
}

void TestThrow() {
	std::printf("Letting go: a set-down or a throw\n");
	using namespace obvr::game;
	const auto Near = [](float a, float b) { return a - b < 1e-2f && b - a < 1e-2f; };
	Check(FilterGroup(0x0009000Au) == 9u && FilterGroup(0x0000000Au) == 0u,
	      "the system group is the filter's high half");
	VelocityHistory h;
	Check(ThrowVelocity(h, 1.0f).LengthSquared() == 0.0f, "no samples: no throw");
	for (int i = 0; i < 12; ++i) {
		PushVelocity(h, obvr::NiPoint3{0.0f, 50.0f + 20.0f * static_cast<float>(i), 0.0f});
	}
	Check(h.count == 12, "the history keeps the frames");
	PushVelocity(h, obvr::NiPoint3{0.0f, 80.0f, 0.0f});  // slowing as the grip opens
	obvr::NiPoint3 v = ThrowVelocity(h, 1.0f);
	Check(Near(v.y, 270.0f), "the peak of the last frames, a hand already slowing still throws");
	Check(Near(ThrowVelocity(h, 0.5f).y, 135.0f), "times the strength");
	Check(ThrowVelocity(h, 0.0f).LengthSquared() == 0.0f, "strength 0: nothing given");
	VelocityHistory slow;
	PushVelocity(slow, obvr::NiPoint3{20.0f, 0.0f, 0.0f});
	Check(ThrowVelocity(slow, 1.0f).LengthSquared() == 0.0f,
	      "a hand slower than half a metre a second sets it down");
	Check(Near(ThrowEase(0.0f), 0.1f) && Near(ThrowEase(kThrowFullSpeedUnits), 1.0f) &&
	          Near(ThrowEase(10.0f * kThrowFullSpeedUnits), 1.0f),
	      "the ease: a tenth at rest, all of it from full speed on");
	Check(ThrowEase(70.0f) < 0.4f && ThrowEase(140.0f) > ThrowEase(70.0f),
	      "a quick short flick of a metre a second is damped, and rises with speed");
	VelocityHistory toss;
	PushVelocity(toss, obvr::NiPoint3{70.0f, 0.0f, 0.0f});
	Check(Near(ThrowVelocity(toss, 1.0f).x, 70.0f * ThrowEase(70.0f)), "a toss: eased");
	const obvr::NiPoint3 still = PointVelocity(obvr::NiPoint3{1.0f, 2.0f, 3.0f},
	                                           obvr::NiPoint3{0.0f, 0.0f, 0.0f},
	                                           obvr::NiPoint3{5.0f, 0.0f, 0.0f});
	Check(Near(still.x, 1.0f) && Near(still.y, 2.0f) && Near(still.z, 3.0f),
	      "no turn: the point moves with the controller");
	const obvr::NiPoint3 turning = PointVelocity(obvr::NiPoint3{0.0f, 0.0f, 0.0f},
	                                             obvr::NiPoint3{0.0f, 0.0f, 2.0f},
	                                             obvr::NiPoint3{10.0f, 0.0f, 0.0f});
	Check(Near(turning.x, 0.0f) && Near(turning.y, 20.0f) && Near(turning.z, 0.0f),
	      "a wrist flick: w x r, the point further out moves faster");
}

// The throw's peak is looked for kThrowWindowSeconds back from the opening,
// in time, not in frames (Nadi, Windows 2026-10-27: torches thrown often,
// not always - two let go as a fall at 0.10 and 0.21 m/s; the window was
// the last 8 frames, 89 ms at 90 Hz).
void TestThrowWindow() {
	std::printf("The throw's peak, looked for back in time\n");
	using namespace obvr::game;
	const auto Near = [](float a, float b, float eps = 1e-2f) { return a - b < eps && b - a < eps; };
	const float f90 = 1.0f / 90.0f;
	const obvr::NiPoint3 peak{0.0f, 300.0f, 0.0f};
	const obvr::NiPoint3 slowing{0.0f, 50.0f, 0.0f};

	obvr::game::VelocityHistory late;  // the hand opened 0.11 s after the peak
	PushVelocity(late, peak, f90);
	for (int i = 0; i < 10; ++i) {
		PushVelocity(late, slowing, f90);
	}
	Check(Near(ThrowVelocity(late, 1.0f).y, 300.0f), "opened 0.11 s after the peak: still the peak (8 frames missed it)");

	VelocityHistory later;  // 0.22 s after the peak: the follow-through
	PushVelocity(later, peak, f90);
	for (int i = 0; i < 20; ++i) {
		PushVelocity(later, slowing, f90);
	}
	Check(Near(ThrowVelocity(later, 1.0f).y, 50.0f * ThrowEase(50.0f)), "0.22 s after the peak: no longer the throw");

	VelocityHistory fast;  // 144 Hz: 18 frames are 0.125 s
	PushVelocity(fast, peak, 1.0f / 144.0f);
	for (int i = 0; i < 18; ++i) {
		PushVelocity(fast, slowing, 1.0f / 144.0f);
	}
	Check(Near(ThrowVelocity(fast, 1.0f).y, 300.0f), "at 144 Hz the same time back, not the same frames");

	VelocityHistory unknown;  // no frame time given: a 90 Hz frame each
	PushVelocity(unknown, peak);
	for (int i = 0; i < 10; ++i) {
		PushVelocity(unknown, slowing);
	}
	Check(Near(ThrowVelocity(unknown, 1.0f).y, 300.0f), "no frame time: a 90 Hz frame each");

	VelocityHistory full;  // more frames than it keeps: the oldest go
	for (UInt32 i = 0; i < kThrowHistory + 5; ++i) {
		PushVelocity(full, i == 0 ? peak : slowing, f90);
	}
	Check(full.count == kThrowHistory && Near(full.v[0].y, 50.0f), "full: the oldest frames dropped");

	// What the log tells: the window's peak, and the fastest in the half
	// second before the opening with how long before it was.
	const ThrowPeaks p = ThrowPeaksOf(later);
	Check(Near(p.windowUnits, 50.0f) && Near(p.lookUnits, 300.0f) && Near(p.lookAgeSeconds, 20.0f * f90, 1e-3f),
	      "the peaks: 50 in the window, 300 0.22 s before the opening");
	const ThrowPeaks none = ThrowPeaksOf(VelocityHistory{});
	Check(none.windowUnits == 0.0f && none.lookUnits == 0.0f && none.lookAgeSeconds == 0.0f, "no samples: no peaks");
	VelocityHistory old;
	PushVelocity(old, peak, f90);
	for (int i = 0; i < 60; ++i) {
		PushVelocity(old, slowing, f90);
	}
	Check(Near(ThrowPeaksOf(old).lookUnits, 50.0f), "older than the half second: not looked at");
}

void TestHeldDrive() {
	std::printf("The held object's body driven to the hand\n");
	using namespace obvr::game;
	const auto Near = [](float a, float b) { return a - b < 1e-3f && b - a < 1e-3f; };
	const float dt = 1.0f / 90.0f;

	// Straight.
	obvr::NiPoint3 v = DriveLinearVelocity(obvr::NiPoint3{0.0f, 0.0f, 0.0f},
	                                       obvr::NiPoint3{0.1f, 0.0f, 0.0f}, dt);
	Check(Near(v.x, 0.1f * kDriveGain * 90.0f) && Near(v.y, 0.0f) && Near(v.z, 0.0f),
	      "the gap closed by the gain in one frame");
	v = DriveLinearVelocity(obvr::NiPoint3{1.0f, 2.0f, 3.0f}, obvr::NiPoint3{1.0f, 2.0f, 3.0f}, dt);
	Check(v.LengthSquared() == 0.0f, "at the hand: still");
	v = DriveLinearVelocity(obvr::NiPoint3{0.0f, 0.0f, 0.0f}, obvr::NiPoint3{0.0f, 0.0f, -50.0f}, dt);
	Check(Near(v.z, -kDriveMaxHavokPerSecond) && Near(v.x, 0.0f),
	      "a jump of the hand: clamped, in its direction");
	const obvr::NiPoint3 hitch = DriveLinearVelocity(obvr::NiPoint3{0.0f, 0.0f, 0.0f},
	                                                 obvr::NiPoint3{0.1f, 0.0f, 0.0f}, 0.5f);
	const obvr::NiPoint3 none = DriveLinearVelocity(obvr::NiPoint3{0.0f, 0.0f, 0.0f},
	                                                obvr::NiPoint3{0.1f, 0.0f, 0.0f}, 0.0f);
	Check(Near(hitch.x, none.x) && Near(none.x, 0.1f * kDriveGain * 90.0f),
	      "a hitch or no frame time: the headset's frame instead");
	Check(Near(DriveSeconds(0.02f), 0.02f) && Near(DriveSeconds(0.2f), kDriveNominalSeconds) &&
	          Near(DriveSeconds(-1.0f), kDriveNominalSeconds),
	      "the frame time trusted between 1 ms and 100 ms");

	// Havok's columns.
	const float columns[12] = {1.0f, 2.0f, 3.0f, 0.0f, 4.0f, 5.0f, 6.0f, 0.0f, 7.0f, 8.0f, 9.0f, 0.0f};
	const obvr::NiMatrix33 m = RotationFromColumns(columns);
	Check(m.data[0][0] == 1.0f && m.data[1][0] == 2.0f && m.data[2][0] == 3.0f &&
	          m.data[0][1] == 4.0f && m.data[2][2] == 9.0f,
	      "column j of the motion is column j of the matrix; the fourth floats are padding");

	// Turning.
	const obvr::NiMatrix33 identity = obvr::NiMatrix33::Identity();
	obvr::NiPoint3 w = DriveAngularVelocity(identity, identity, dt);
	Check(w.LengthSquared() == 0.0f, "no turn to make: still");
	const auto AboutZ = [](float angle) {
		obvr::NiMatrix33 r = obvr::NiMatrix33::Identity();
		r.data[0][0] = std::cos(angle);
		r.data[0][1] = -std::sin(angle);
		r.data[1][0] = std::sin(angle);
		r.data[1][1] = std::cos(angle);
		return r;
	};
	const float small = 0.1f;
	w = DriveAngularVelocity(identity, AboutZ(small), dt);
	Check(Near(w.z, small * kDriveGain * 90.0f) && Near(w.x, 0.0f) && Near(w.y, 0.0f),
	      "a tenth of a radian about z: that angle over the frame, about +z");
	w = DriveAngularVelocity(AboutZ(small), identity, dt);
	Check(Near(w.z, -small * kDriveGain * 90.0f), "and back the other way");
	w = DriveAngularVelocity(AboutZ(0.3f), AboutZ(0.4f), dt);
	Check(Near(w.z, 0.1f * kDriveGain * 90.0f),
	      "the error between the two, not the target's own angle");
	w = DriveAngularVelocity(identity, AboutZ(2.0f), dt);
	Check(Near(w.z, kDriveMaxRadiansPerSecond) && Near(w.x, 0.0f),
	      "a large turn: clamped, about its axis");
	w = DriveAngularVelocity(identity, AboutZ(-0.2f * 3.14159265f + 2.0f * 3.14159265f), dt);
	Check(w.z < 0.0f, "past half a turn one way is the short way round the other");

	// When.
	Check(!MotionTypeDrivable(kMotionTypeKeyframed) && !MotionTypeDrivable(kMotionTypeFixed) &&
	          !MotionTypeDrivable(0) && !MotionTypeDrivable(200),
	      "keyframed, fixed, invalid and unknown motions are not driven");
	Check(MotionTypeDrivable(1) && MotionTypeDrivable(4) && MotionTypeDrivable(5),
	      "the dynamic ones are");
	Check(DriveTakesGap(0.0f) && DriveTakesGap(kDriveMaxGapUnits) &&
	          !DriveTakesGap(kDriveMaxGapUnits + 1.0f),
	      "near the hand driven; further out left to the spring");
}

void TestPlayerCapsule() {	std::printf("Letting go inside the player's capsule\n");
	using obvr::game::InsidePlayerCapsule;
	const obvr::NiPoint3 player{100.0f, 200.0f, 0.0f};
	Check(InsidePlayerCapsule(obvr::NiPoint3{110.0f, 200.0f, 90.0f}, 5.0f, player, 25.0f),
	      "a flick at the chest: inside, the group waits");
	Check(!InsidePlayerCapsule(obvr::NiPoint3{150.0f, 200.0f, 90.0f}, 5.0f, player, 25.0f),
	      "an arm's length out: clear, the group goes back");
	Check(InsidePlayerCapsule(obvr::NiPoint3{128.0f, 200.0f, 90.0f}, 5.0f, player, 25.0f) &&
	          !InsidePlayerCapsule(obvr::NiPoint3{128.0f, 200.0f, 90.0f}, 0.0f, player, 25.0f),
	      "the object's own size counts");
	Check(InsidePlayerCapsule(obvr::NiPoint3{100.0f, 200.0f, 500.0f}, 1.0f, player, 25.0f),
	      "on the horizontal only, as the grab update measures it");
	Check(!InsidePlayerCapsule(obvr::NiPoint3{130.0f, 200.0f, 0.0f}, -4.0f, player, 25.0f),
	      "a negative radius counts as none");
}

void TestHeldObject() {
	std::printf("A held object in the palm\n");
	using namespace obvr::game;
	const auto Near = [](float a, float b) { return a - b < 1e-3f && b - a < 1e-3f; };
	const auto NearP = [&](const obvr::NiPoint3& a, const obvr::NiPoint3& b) {
		return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z);
	};
	const obvr::NiMatrix33 identity = obvr::NiMatrix33::Identity();
	const obvr::NiMatrix33 quarter = obvr::EulerToMatrix(0.0f, 0.0f, 90.0f);
	Check(NearP(PalmPoint(identity, obvr::NiPoint3{1, 2, 3}, 5.0f), obvr::NiPoint3{6, 2, 3}),
	      "the palm: along the hand bone's x from the wrist");
	Check(NearP(PalmPoint(quarter, obvr::NiPoint3{0, 0, 0}, 5.0f), quarter * obvr::NiPoint3{5, 0, 0}),
	      "and turned with the hand");

	const UInt8 small[] = {kFormApparatus, kFormBook, kFormIngredient, kFormMisc, kFormAmmo,
	                       kFormSoulGem, kFormKey, kFormPotion, kFormSigilStone};
	bool allSmall = true;
	for (UInt8 type : small) {
		allSmall = allSmall && IsSmallHeldObject(type, 5.0f) &&
		           IsSmallHeldObject(type, kSmallObjectMaxRadiusUnits) &&
		           !IsSmallHeldObject(type, kSmallObjectMaxRadiusUnits + 0.1f) &&
		           !IsSmallHeldObject(type, 0.0f);
	}
	Check(allSmall, "the one-hand types are small up to the radius, and need a bound");
	Check(!IsSmallHeldObject(0x21, 5.0f) && !IsSmallHeldObject(0x14, 5.0f) &&
	          !IsSmallHeldObject(0x1A, 5.0f),
	      "weapons, armour and lights stay on the spring whatever their size");

	// An object 10 units ahead of the hand, turned a quarter, touched 2 units
	// along its own x from its origin.
	const obvr::NiPoint3 objectPos{10.0f, 0.0f, 0.0f};
	const obvr::NiPoint3 touched = objectPos + quarter * obvr::NiPoint3{2.0f, 0.0f, 0.0f};
	const HeldAttachment a = CaptureAttachment(identity, quarter, objectPos, 1.0f, touched);
	Check(NearP(a.pivotLocal, obvr::NiPoint3{2.0f, 0.0f, 0.0f}), "the touched point in the object's own space");
	HeldPose p = AttachedPose(identity, obvr::NiPoint3{0.0f, 0.0f, 0.0f}, a, 1.0f);
	Check(NearP(p.pos + p.rot * a.pivotLocal, obvr::NiPoint3{0.0f, 0.0f, 0.0f}),
	      "the touched point lands on the palm");
	Check(Near(p.rot.data[0][0], quarter.data[0][0]) && Near(p.rot.data[1][0], quarter.data[1][0]),
	      "turned against the hand as it was when taken");
	p = AttachedPose(quarter, obvr::NiPoint3{5.0f, 5.0f, 5.0f}, a, 1.0f);
	const obvr::NiMatrix33 both = quarter * quarter;
	Check(Near(p.rot.data[0][0], both.data[0][0]) && Near(p.rot.data[1][0], both.data[1][0]) &&
	          NearP(p.pos + p.rot * a.pivotLocal, obvr::NiPoint3{5.0f, 5.0f, 5.0f}),
	      "a turned wrist turns the object with it, the touched point still in the palm");
	const HeldAttachment scaled = CaptureAttachment(identity, identity, objectPos, 2.0f,
	                                                objectPos + obvr::NiPoint3{4.0f, 0.0f, 0.0f});
	p = AttachedPose(identity, obvr::NiPoint3{0.0f, 0.0f, 0.0f}, scaled, 2.0f);
	Check(NearP(scaled.pivotLocal, obvr::NiPoint3{2.0f, 0.0f, 0.0f}) &&
	          NearP(p.pos, obvr::NiPoint3{-4.0f, 0.0f, 0.0f}),
	      "a scaled object: the point kept unscaled, placed scaled");
}

void TestNoPlayerStagger() {
	std::printf("No stagger for the player\n");
	using obvr::game::SkipForPlayer;
	Check(SkipForPlayer(true, 0x1000u, 0x1000u), "on, the player: skipped");
	Check(!SkipForPlayer(false, 0x1000u, 0x1000u), "off, the player: staggered as in the game");
	Check(!SkipForPlayer(true, 0x2000u, 0x1000u), "on, an NPC: staggered as in the game");
	Check(!SkipForPlayer(true, 0u, 0u), "no player yet: nothing skipped");
}

void TestNoHitBlur() {
	std::printf("No hit blur\n");
	Check(!obvr::game::HitShaderRuns(true), "on: the hit blur does not start");
	Check(obvr::game::HitShaderRuns(false), "off: it starts as in the game");
}

void TestBlockCone() {
	std::printf("The block looks along the view\n");
	using obvr::game::BlockConeUsesGaze;
	Check(BlockConeUsesGaze(true, 0x1000u, 0x1000u, true), "on, the player, a headset heading: the view's");
	Check(!BlockConeUsesGaze(false, 0x1000u, 0x1000u, true), "off: the body's, as in the game");
	Check(!BlockConeUsesGaze(true, 0x2000u, 0x1000u, true), "an NPC blocking: its own");
	Check(!BlockConeUsesGaze(true, 0x1000u, 0x1000u, false), "no headset heading: the body's");
	Check(!BlockConeUsesGaze(true, 0u, 0u, true), "no player yet: nothing changed");
}

void TestGrabStartRotation() {
	std::printf("The grab's start looks at the point the pick hit\n");
	using obvr::camera::GrabStartRotation;
	using obvr::camera::kAimPitchLimitRadians;
	const auto Near = [](float a, float b) { return a - b < 1e-3f && b - a < 1e-3f; };
	const obvr::NiPoint3 eye{100.0f, 200.0f, 50.0f};
	float z = -1.0f;
	float x = -1.0f;
	Check(GrabStartRotation(eye, obvr::NiPoint3{100.0f, 260.0f, 50.0f}, z, x) && Near(z, 0.0f) &&
	          Near(x, 0.0f),
	      "straight north, level: heading 0, pitch 0");
	Check(GrabStartRotation(eye, obvr::NiPoint3{160.0f, 200.0f, 50.0f}, z, x) &&
	          Near(z, 1.5707963f),
	      "east is a quarter turn clockwise");
	Check(GrabStartRotation(eye, obvr::NiPoint3{40.0f, 200.0f, 50.0f}, z, x) &&
	          Near(z, 4.7123890f),
	      "west is three quarters, kept in 0..2pi");
	Check(GrabStartRotation(eye, obvr::NiPoint3{100.0f, 230.0f, 20.0f}, z, x) && Near(z, 0.0f) &&
	          Near(x, 0.7853982f),
	      "down at 45 degrees: rotX positive, looking down");
	Check(GrabStartRotation(eye, obvr::NiPoint3{100.0f, 200.0f, 10.0f}, z, x) &&
	          Near(x, kAimPitchLimitRadians),
	      "straight down: held at the aim's limit");
	Check(!GrabStartRotation(eye, eye, z, x), "the same point: no direction");

	using obvr::camera::GrabHoldTarget;
	float d = -1.0f;
	Check(GrabHoldTarget(eye, obvr::NiPoint3{100.0f, 240.0f, 20.0f}, 17.5f, z, x, d) &&
	          Near(d, 50.0f) && Near(z, 0.0f) && Near(x, 0.6435011f),
	      "held: looking at the hand from the engine's origin, as far as the hand is");
	Check(GrabHoldTarget(eye, obvr::NiPoint3{100.0f, 205.0f, 50.0f}, 17.5f, z, x, d) &&
	          Near(d, 17.5f),
	      "a hand nearer than the floor: the object stays out of the body");
	Check(!GrabHoldTarget(eye, eye, 17.5f, z, x, d), "the hand at the origin: nothing to aim at");
}

void TestPlayerPitchForGaze() {
	std::printf("Aim follows the gaze - how far\n");

	using obvr::camera::kAimPitchLimitRadians;
	using obvr::camera::PlayerPitchForGaze;

	const auto Near = [](float a, float b) { return a - b < 1e-3f && b - a < 1e-3f; };

	Check(Near(PlayerPitchForGaze(0.0f), 0.0f), "a level view aims level");

	// THE test of this whole piece of work. OBVR's pitch is positive looking
	// up; Oblivion's rotX is positive looking DOWN, from two sources found
	// separately. So the signs must come out opposite, and getting this
	// backwards aims at the floor when the wearer looks at the sky - which is
	// worse than not aiming at all, and is why the write waited for evidence.
	Check(PlayerPitchForGaze(0.5f) < 0.0f, "looking up gives Oblivion a negative pitch");
	Check(PlayerPitchForGaze(-0.5f) > 0.0f, "looking down gives Oblivion a positive pitch");

	// The magnitude, against a sine anybody can check: 0.5 is 30 degrees, and
	// 30 degrees is 0.5236 radians.
	Check(Near(PlayerPitchForGaze(0.5f), -0.5235988f), "a sine of 0.5 is 30 degrees up");
	Check(Near(PlayerPitchForGaze(-0.5f), 0.5235988f), "and 0.5 down is 30 the other way");

	// Level is level from both sides - a rounding error here would leave the
	// player permanently aiming a hair off horizontal.
	Check(Near(PlayerPitchForGaze(0.5f), -PlayerPitchForGaze(-0.5f)),
	      "up and down are mirror images of each other");

	// Straight up and straight down are outside what Oblivion's own input can
	// reach: the Construction Set wiki gives the true range as -89 to 89, and
	// the identity behind Asin divides by a cosine that is zero at the pole.
	Check(Near(PlayerPitchForGaze(1.0f), -kAimPitchLimitRadians),
	      "straight up is held at the engine's own 89 degrees");
	Check(Near(PlayerPitchForGaze(-1.0f), kAimPitchLimitRadians),
	      "and straight down at 89 the other way");

	// Past the pole is not a view anybody has, but a NaN or a garbage float
	// reaching here must still come out as an angle rather than as an
	// infinity written into the player.
	Check(Near(PlayerPitchForGaze(4.0f), -kAimPitchLimitRadians),
	      "a sine past 1 is clamped rather than turned into nonsense");
	Check(Near(PlayerPitchForGaze(-4.0f), kAimPitchLimitRadians),
	      "and so is one past -1");

	// Monotonic across the range: every step further up must aim further up.
	// A clamp written as a comparison against the wrong bound would pass every
	// check above and still flatten one half of the sweep.
	float previous = PlayerPitchForGaze(-0.95f);
	for (int step = -18; step <= 19; ++step) {
		const float sine = static_cast<float>(step) * 0.05f;
		const float pitch = PlayerPitchForGaze(sine);
		if (pitch > previous) {
			Check(false, "the pitch stops falling as the view rises");
			return;
		}
		previous = pitch;
	}
	Check(true, "the pitch falls steadily as the view rises, across the whole range");
}

void TestAtan2() {
	std::printf("Angles from components\n");

	using obvr::math::Atan2;
	using obvr::math::kHalfPi;
	using obvr::math::kPi;

	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	// The four axes, where the ratio the single-argument atan works on is
	// either zero or undefined.
	Check(Near(Atan2(0.0f, 1.0f), 0.0f), "straight along +x is zero");
	Check(Near(Atan2(1.0f, 0.0f), kHalfPi), "straight along +y is a quarter turn");
	Check(Near(Atan2(0.0f, -1.0f), kPi), "straight along -x is half a turn");
	Check(Near(Atan2(-1.0f, 0.0f), -kHalfPi), "straight along -y is a quarter turn back");

	// The four quadrants. This is the whole reason atan alone will not do: the
	// ratio y/x cannot tell a direction from its opposite, so the second and
	// third quadrants would come back as the fourth and first.
	Check(Near(Atan2(1.0f, 1.0f), kPi / 4.0f), "up and right is an eighth turn");
	Check(Near(Atan2(1.0f, -1.0f), 3.0f * kPi / 4.0f), "up and left is three eighths");
	Check(Near(Atan2(-1.0f, -1.0f), -3.0f * kPi / 4.0f), "down and left is three eighths back");
	Check(Near(Atan2(-1.0f, 1.0f), -kPi / 4.0f), "down and right is an eighth back");

	// No direction at all. Any answer here is arbitrary, so the one that
	// cannot turn a character is the one to give.
	Check(Near(Atan2(0.0f, 0.0f), 0.0f), "no direction reads as no turn");
}

void TestWrapAngle() {
	std::printf("Angles brought back into range\n");

	using obvr::math::kPi;
	using obvr::math::WrapAngle;

	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	Check(Near(WrapAngle(0.0f), 0.0f), "zero stays zero");
	Check(Near(WrapAngle(1.0f), 1.0f), "an angle already in range is untouched");

	// The point of it: a heading a hair past half a turn is a hair short of
	// half a turn the other way, not most of a turn away.
	Check(Near(WrapAngle(kPi + 0.1f), -kPi + 0.1f), "just past half a turn comes back the short way");
	Check(Near(WrapAngle(-kPi - 0.1f), kPi - 0.1f), "and just past it the other way does too");

	Check(WrapAngle(10.0f) <= kPi && WrapAngle(10.0f) >= -kPi, "a large angle lands in range");
	Check(WrapAngle(-10.0f) <= kPi && WrapAngle(-10.0f) >= -kPi, "so does a large negative one");
}

void TestAimYaw() {
	std::printf("The body turned to face the gaze\n");

	using obvr::camera::AimYawWanted;
	using obvr::camera::PlayerYawForGaze;
	using obvr::math::kTwoPi;

	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	// The gate is everything the pitch asks, plus the attack control. That
	// last one is the difference between the two halves: the pitch follows the
	// head always, the body only while something is being aimed, and stands
	// still for ordinary looking around.
	// (enabled, headset, thirdPerson, thirdPersonAllowed, menu, attacking)
	Check(AimYawWanted(true, true, false, true, false, true),
	      "aiming with the attack held turns the body");
	Check(!AimYawWanted(true, true, false, true, false, false),
	      "merely looking around does not turn the body");
	Check(!AimYawWanted(false, true, false, true, false, true), "switched off, nothing turns");
	Check(!AimYawWanted(true, false, false, true, false, true), "no headset, nothing turns");
	Check(AimYawWanted(true, true, true, true, false, true),
	      "third person turns the body too, on its own switch");
	Check(!AimYawWanted(true, true, true, false, false, true),
	      "and with that switch off third person is left alone");
	Check(!AimYawWanted(true, true, true, true, false, false),
	      "third person still needs something to be aimed");
	Check(AimYawWanted(true, true, false, false, false, true),
	      "the third person switch says nothing about first person");
	Check(!AimYawWanted(true, true, false, true, true, true), "and nothing turns while a menu is up");

	// A head that is not turned leaves the heading exactly as the engine had
	// it. Anything else would nudge the character every frame it aimed.
	Check(Near(PlayerYawForGaze(1.0f, 0.0f), 1.0f), "a head facing forward changes nothing");

	// The turn is subtracted, because Oblivion's heading grows clockwise while
	// the matrix column OBVR reads runs the other way.
	Check(Near(PlayerYawForGaze(1.0f, 0.5f), 0.5f), "a head turned one way takes the body with it");
	Check(Near(PlayerYawForGaze(1.0f, -0.5f), 1.5f), "and turned the other way, the other way");

	// Across the seam at zero, in both directions. Oblivion reports headings
	// as 0..360, and a character told to face -0.4 radians is a character
	// facing an angle the engine never produces.
	const float belowZero = PlayerYawForGaze(0.1f, 0.5f);
	Check(belowZero > 0.0f && belowZero < kTwoPi, "a turn past north stays inside a full circle");
	Check(Near(belowZero, 0.1f - 0.5f + kTwoPi), "and comes out on the far side of it");

	const float aboveTwoPi = PlayerYawForGaze(6.2f, -0.5f);
	Check(aboveTwoPi >= 0.0f && aboveTwoPi < kTwoPi, "and a turn the other way past north as well");
	Check(Near(aboveTwoPi, 6.2f + 0.5f - kTwoPi), "landing just past zero");

	// Every combination stays in range, which is the invariant the engine
	// cares about. Half a circle each way is more than a head can turn.
	for (int base = 0; base < 64; ++base) {
		for (int turn = -16; turn <= 16; ++turn) {
			const float engineYaw = static_cast<float>(base) * (kTwoPi / 64.0f);
			const float headYaw = static_cast<float>(turn) * 0.1f;
			const float result = PlayerYawForGaze(engineYaw, headYaw);
			if (!(result >= 0.0f && result < kTwoPi)) {
				Check(false, "a heading escaped the circle");
				return;
			}
		}
	}
	Check(true, "every heading and turn together stays inside one circle");
}

void TestReleaseClock() {
	std::printf("The clock that says a shot is in flight\n");

	using obvr::camera::kReleaseClockIdle;
	using obvr::camera::NextReleaseClock;
	using obvr::camera::ReleaseClockInput;

	const float frame = 1.0f / 60.0f;

	const auto Step = [&](float current, bool held, bool wasHeld, bool castTurning,
	                      bool castWasOpen, bool castFeeds) {
		ReleaseClockInput input;
		input.attackHeld = held;
		input.attackWasHeld = wasHeld;
		input.castTurning = castTurning;
		input.castWasOpen = castWasOpen;
		input.castFeedsClock = castFeeds;
		input.deltaSeconds = frame;
		return NextReleaseClock(current, input);
	};

	// Held stops it, whichever control is holding.
	Check(Step(0.5f, true, true, false, false, true) == kReleaseClockIdle,
	      "holding the attack control stops the clock");
	Check(Step(0.5f, false, false, true, true, true) == kReleaseClockIdle,
	      "and so does the cast window while it is turning the body");

	// Letting go starts it.
	Check(Step(kReleaseClockIdle, false, true, false, false, true) == 0.0f,
	      "releasing the attack control starts it at zero");

	// THE FLOW THAT WAS WRONG. A cast may start the clock only while the window
	// is what turns the body. Once the hook does the turning it must not,
	// because a started clock is what lets the bow's machinery recognise a shot
	// - and a cast reads to the engine as an attack, so it would hold the body
	// turned for the whole animation.
	Check(Step(kReleaseClockIdle, false, false, false, true, true) == 0.0f,
	      "a cast window starts the clock while it owns the turn");
	Check(Step(kReleaseClockIdle, false, false, false, true, false) == kReleaseClockIdle,
	      "and starts nothing once the hook owns it - the fault that made the hook look "
	      "like it had changed nothing");

	// Counting once started, from either source.
	const float counting = Step(0.0f, false, false, false, false, false);
	Check(counting > frame * 0.9f && counting < frame * 1.1f,
	      "a started clock counts up by the frame time");

	// The hook starts it directly, and nothing must take it away again on the
	// next frame - that is the one moment a return is owed.
	Check(Step(0.0f, false, false, false, true, false) > 0.0f,
	      "a clock the hook started keeps counting even with the cast window still open");

	// Idle stays idle. The ordinary frame, which is nearly every frame.
	Check(Step(kReleaseClockIdle, false, false, false, false, true) == kReleaseClockIdle,
	      "with nothing happening it stays stopped");
}

void TestCastWindow() {
	std::printf("How long the body stays turned for a spell\n");

	using obvr::camera::CastWindow;
	using obvr::camera::CastWindowInput;
	using obvr::camera::kCastWindowLimitSeconds;
	using obvr::camera::NextCastWindow;

	const float minimum = 0.25f;
	const float frame = 1.0f / 60.0f;

	// leaving: the action field reading Attack rather than AttackFollowThrough,
	// which is the same signal the bow's window closes on.
	const auto Step = [&](CastWindow window, bool held, bool wasHeld, bool leaving) {
		CastWindowInput input;
		input.enabled = true;
		input.castHeld = held;
		input.castWasHeld = wasHeld;
		input.spellStillLeaving = leaving;
		input.deltaSeconds = frame;
		return NextCastWindow(window, input, minimum);
	};

	// Switched off closes it whatever else is true, including a press. The
	// setting has to be able to take the feature away completely.
	CastWindowInput off;
	off.enabled = false;
	off.castHeld = true;
	off.deltaSeconds = frame;
	Check(!NextCastWindow(CastWindow{true, 0.1f}, off, minimum).open,
	      "switched off, the window is shut even mid-cast");

	// Nothing happening. The ordinary frame, which is nearly all of them.
	Check(!Step(CastWindow{}, false, false, false).open,
	      "with no press there is no window");
	Check(!Step(CastWindow{}, true, true, false).open,
	      "and a key already down when this starts does not open one - only the edge does");

	// The press opens it.
	const CastWindow opened = Step(CastWindow{}, true, false, false);
	Check(opened.open && opened.secondsOpen == 0.0f, "the press opens the window at zero");

	// THE ACTION FIELD SAYING NOTHING. A cast that the engine never reports as
	// an attack at all - which is what was expected before the trace showed
	// otherwise, and is still what a spell type nobody has cast yet might do.
	CastWindow blind = opened;
	int frames = 0;
	while (blind.open && frames < 600) {
		blind = Step(blind, false, false, false);
		++frames;
	}
	const float blindHeld = static_cast<float>(frames) * frame;
	Check(blindHeld > minimum - frame && blindHeld < minimum + frame * 2.0f,
	      "with the action field silent the window lasts its fixed minimum and then closes");

	// AN ATTACK THAT NEVER FINISHES. It must not be able to hold the body turned
	// for good, because that is the wearer walking sideways for the rest of the
	// session.
	CastWindow stuck = opened;
	frames = 0;
	while (stuck.open && frames < 6000) {
		stuck = Step(stuck, false, false, true);
		++frames;
	}
	const float stuckHeld = static_cast<float>(frames) * frame;
	// Within a frame or two of the limit, not to the millisecond: the window
	// adds a frame time at a go and a sum of ninety of those does not land on
	// the same float as one multiplication. What is being claimed is that the
	// window is BOUNDED, and a tighter check would only be testing arithmetic
	// rounding.
	Check(stuck.open == false && stuckHeld <= kCastWindowLimitSeconds + frame * 3.0f,
	      "an attack that never finishes cannot hold the body past the limit");

	// THE MEASURED CASE. Held open through the Attack frames, closed the frame
	// the field reads FollowThrough - which is 54 frames in, and is the whole
	// reason this stopped using a casting flag that could not tell the two
	// apart.
	CastWindow tracking = opened;
	for (int i = 0; i < 30; ++i) {
		tracking = Step(tracking, false, false, true);
	}
	Check(tracking.open && tracking.secondsOpen > minimum,
	      "Attack holds the window open past the minimum");
	tracking = Step(tracking, false, false, false);
	Check(!tracking.open, "and FollowThrough closes it, because the spell has gone by then");

	// The key held keeps it open on its own, for a binding that is held rather
	// than tapped - a gamepad trigger, or someone leaning on the key.
	CastWindow leaning = opened;
	for (int i = 0; i < 30; ++i) {
		leaning = Step(leaning, true, true, false);
	}
	Check(leaning.open, "holding the cast key keeps the window open with no action at all");

	// A second press while the window stands restarts it rather than being
	// swallowed, so casting twice quickly turns for both.
	CastWindow again = Step(CastWindow{true, 1.0f}, true, false, false);
	Check(again.open && again.secondsOpen == 0.0f, "a fresh press restarts the window");

	// A minimum of zero is a real setting - what AimCastHoldSeconds becomes if
	// the flag proves to track the cast - and must not open a window that never
	// closes or one that closes before it opens.
	CastWindowInput noMinimum;
	noMinimum.enabled = true;
	noMinimum.deltaSeconds = frame;
	CastWindow bare = NextCastWindow(CastWindow{}, [&] {
		CastWindowInput press = noMinimum;
		press.castHeld = true;
		return press;
	}(), 0.0f);
	Check(bare.open, "with no minimum the press still opens the window");
	bare = NextCastWindow(bare, noMinimum, 0.0f);
	Check(!bare.open, "and with nothing holding it, it closes at once");
}

void TestAimArcCorrection() {
	std::printf("Putting the eye back on the arc the body's turn walked it along\n");

	using obvr::camera::AimArcCorrection;
	using obvr::camera::AimArcInput;
	using obvr::NiPoint3;
	using obvr::math::kPi;

	const auto Near = [](float a, float b, float tolerance = 1e-4f) {
		return a - b < tolerance && b - a < tolerance;
	};

	// An arm of 4 units along +x from a centre at the origin, which is the
	// shape the game gives: the eye standing a few units off the axis the body
	// turns about.
	const auto Arm = [](float x, float y, float offset) {
		AimArcInput input;
		input.cameraPosition = NiPoint3{x, y, 100.0f};
		input.turnCentre = NiPoint3{0.0f, 0.0f, 0.0f};
		input.centreKnown = true;
		input.bodyOffset = offset;
		return AimArcCorrection(input);
	};

	// Nothing to undo. Both refusals matter: the offset is zero for all but a
	// few frames of a shot, and the centre is unknown whenever the player
	// cannot be reached.
	Check(Near(Arm(4.0f, 0.0f, 0.0f).x, 0.0f) && Near(Arm(4.0f, 0.0f, 0.0f).y, 0.0f),
	      "a body holding no turn moves the eye not at all");

	AimArcInput noCentre;
	noCentre.cameraPosition = NiPoint3{4.0f, 0.0f, 100.0f};
	noCentre.centreKnown = false;
	noCentre.bodyOffset = 0.5f;
	Check(Near(AimArcCorrection(noCentre).x, 0.0f) && Near(AimArcCorrection(noCentre).y, 0.0f),
	      "and an unreadable centre leaves the camera alone rather than guessing one");

	// The eye standing exactly on the axis is not swung at all, so there is
	// nothing to put back however far the body turns.
	Check(Near(Arm(0.0f, 0.0f, 1.0f).x, 0.0f) && Near(Arm(0.0f, 0.0f, 1.0f).y, 0.0f),
	      "an eye on the axis needs no correction");

	// A quarter turn, where the answer can be written down. The correction
	// turns the arm BACKWARDS by the offset, so an arm along +x comes back to
	// -y, and the move is the difference between the two.
	const NiPoint3 quarter = Arm(4.0f, 0.0f, kPi * 0.5f);
	Check(Near(quarter.x, -4.0f) && Near(quarter.y, -4.0f),
	      "a quarter turn moves the eye from +x to -y");

	// The other way round, which is the same size in the other direction.
	const NiPoint3 back = Arm(4.0f, 0.0f, -kPi * 0.5f);
	Check(Near(back.x, -4.0f) && Near(back.y, 4.0f), "and turning the other way mirrors it");

	// The correction is a ROTATION about the centre, so wherever it puts the
	// eye, it puts it the same distance out. This is the property that makes it
	// safe: it can never push the camera into or out of the world.
	for (int step = -6; step <= 6; ++step) {
		const float offset = static_cast<float>(step) * 0.4f;
		const NiPoint3 move = Arm(3.0f, 4.0f, offset);
		const float x = 3.0f + move.x;
		const float y = 4.0f + move.y;
		if (!Near(x * x + y * y, 25.0f, 0.01f)) {
			Check(false, "the corrected eye stays the same distance from the centre");
			return;
		}
	}
	Check(true, "the corrected eye stays the same distance from the centre, at every angle");

	// The turn is about the vertical, so it cannot change how high the eye
	// stands - and z belongs to the head tracking, which would fight anything
	// written here.
	Check(Near(Arm(4.0f, 0.0f, 1.0f).z, 0.0f), "and it never touches the height");

	// A centre away from the origin, because the game's is: the arm is the
	// difference, not the camera's own position.
	AimArcInput offCentre;
	offCentre.cameraPosition = NiPoint3{2044.0f, 4676.0f, 176.0f};
	offCentre.turnCentre = NiPoint3{2040.0f, 4676.0f, 57.0f};
	offCentre.centreKnown = true;
	offCentre.bodyOffset = kPi * 0.5f;
	const NiPoint3 shifted = AimArcCorrection(offCentre);
	Check(Near(shifted.x, -4.0f) && Near(shifted.y, -4.0f),
	      "the arm is measured from the centre, not from the world origin");

	// The size of the step this exists to cancel, against the numbers the
	// headset actually produced: an arm of 4.58 units and a give-back of 33
	// degrees moved the eye 2.6 units, and the correction has to be that same
	// 2.6 the other way.
	const float armLength = 4.58f;
	const float turn = 33.0f * kPi / 180.0f;
	const NiPoint3 measured = Arm(armLength, 0.0f, turn);
	const float moved =
		obvr::math::Sqrt(measured.x * measured.x + measured.y * measured.y);
	Check(Near(moved, 2.60f, 0.02f), "and it is the size the log measured: 2.6 units at 33 degrees");
}

void TestAimArcMounted() {
	std::printf("No arc to undo for a rider's first-person eye\n");

	using obvr::camera::AimArcCorrection;
	using obvr::camera::AimArcInput;
	using obvr::camera::RiddenAimArcShare;
	using obvr::NiPoint3;
	using obvr::math::kPi;

	const auto Near = [](float a, float b, float tolerance = 1e-3f) {
		return a - b < tolerance && b - a < tolerance;
	};

	// Nadi's ride of 2026-12-05: the walk to the horse left the body holding
	// about -35 degrees, and on a climb the saddle's eye sat 45 units behind
	// the horse's place, the centre the arc turns about.
	const auto Climb = [](float offset, bool riding, bool thirdPerson) {
		AimArcInput input;
		input.cameraPosition = NiPoint3{0.0f, -45.0f, 120.0f};
		input.turnCentre = NiPoint3{0.0f, 0.0f, 0.0f};
		input.centreKnown = true;
		input.bodyOffset = RiddenAimArcShare(offset, riding, thirdPerson);
		return AimArcCorrection(input);
	};
	const float walked = -35.0f * kPi / 180.0f;

	// On foot the arc is as before: that arm is swung back 25.8 units to the
	// side. Before the fix a rider got the same - the "slide off to the
	// right" of that ride.
	const NiPoint3 onFoot = Climb(walked, false, false);
	Check(Near(onFoot.x, 25.81f, 0.05f) && Near(onFoot.y, 8.14f, 0.05f),
	      "on foot the arm is swung back 25.8 units to the side, as before");

	const NiPoint3 mounted = Climb(walked, true, false);
	Check(Near(mounted.x, 0.0f) && Near(mounted.y, 0.0f) && Near(mounted.z, 0.0f),
	      "a rider's first-person eye is left where the saddle puts it");

	// A third-person camera orbits the player's axis, mounted or not.
	const NiPoint3 thirdPerson = Climb(walked, true, true);
	Check(Near(thirdPerson.x, onFoot.x) && Near(thirdPerson.y, onFoot.y),
	      "a rider in third person keeps the arc");

	Check(Near(Climb(0.0f, true, false).x, 0.0f) && Near(Climb(0.0f, true, false).y, 0.0f),
	      "and a rider holding no turn needs nothing");
	Check(RiddenAimArcShare(0.4f, false, true) == 0.4f && RiddenAimArcShare(0.4f, false, false) == 0.4f,
	      "off the horse the share passes through in both views");
}

void TestAimYawRemaining() {
	std::printf("How much turn the body still owes the gaze\n");

	using obvr::camera::AimYawRemaining;
	using obvr::math::kPi;
	using obvr::math::kTwoPi;

	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	// Nothing handed over yet, so the whole of the head's turn is still owed.
	Check(Near(AimYawRemaining(0.5f, 0.0f), 0.5f), "with nothing given, all of the turn remains");
	Check(Near(AimYawRemaining(-0.5f, 0.0f), -0.5f), "and the same turning the other way");

	// Arrived. This is the property the whole design rests on: with the head
	// held still the remainder falls to zero and the body stops, rather than
	// turning for as long as the head is off centre.
	Check(Near(AimYawRemaining(0.5f, 0.5f), 0.0f), "a body already round owes nothing");
	Check(Near(AimYawRemaining(-1.2f, -1.2f), 0.0f), "and the same the other way");

	// Part way.
	Check(Near(AimYawRemaining(0.8f, 0.3f), 0.5f), "half handed over leaves the rest");
	Check(Near(AimYawRemaining(0.3f, 0.8f), -0.5f), "and overshooting owes a turn back");

	// The head came back to centre while the body stayed turned, which is what
	// letting go of the attack control and looking away leaves behind. The
	// remainder is the turn back, not a full circle of it.
	Check(Near(AimYawRemaining(0.0f, 1.0f), -1.0f), "a centred head owes the offset back");

	// Across the seam. An offset just under a full circle and a head just over
	// zero are next to each other, and a subtraction without a wrap would call
	// that nearly a whole turn.
	Check(Near(AimYawRemaining(0.1f, kTwoPi - 0.1f), 0.2f),
	      "either side of north is a short way apart");
	Check(Near(AimYawRemaining(kTwoPi - 0.1f, 0.1f), -0.2f), "and the same the other way round");

	// Never more than half a circle, whatever goes in - which is what keeps a
	// step from sending the body the long way round.
	for (int h = -20; h <= 20; ++h) {
		for (int o = -20; o <= 20; ++o) {
			const float remaining =
				AimYawRemaining(static_cast<float>(h) * 0.4f, static_cast<float>(o) * 0.4f);
			if (!(remaining >= -kPi - 0.001f && remaining <= kPi + 0.001f)) {
				Check(false, "a remainder escaped the short way round");
				return;
			}
		}
	}
	Check(true, "every head and offset together stays on the short way round");
}

void TestYawWriteLanded() {
	std::printf("Whether a written heading reached the player\n");

	using obvr::camera::kYawLandingMinStep;
	using obvr::camera::YawWriteLanded;
	using obvr::math::kTwoPi;

	// Too small a step to tell anything by, and the measured behaviour - that
	// a written heading does survive - stands. Answering "did not land" here
	// would take a real turn back out of the camera on the strength of the
	// mouse's own movement.
	Check(YawWriteLanded(1.0f, 1.4f, 0.0f), "no step at all counts as landed");
	Check(YawWriteLanded(1.0f, 1.4f, kYawLandingMinStep * 0.5f),
	      "and a step too small to measure does too");

	// Found where it was left: the write landed, which is the ordinary case.
	Check(YawWriteLanded(1.0f, 1.0f, 0.5f), "a heading found where it was left has landed");
	Check(YawWriteLanded(1.0f, 1.02f, 0.5f), "and one the mouse nudged slightly still has");

	// Moved back by about the step: something else set the player's heading,
	// so the body never took the turn the offset is claiming.
	Check(!YawWriteLanded(1.0f, 1.5f, 0.5f), "a heading put back where it was has not landed");
	Check(!YawWriteLanded(1.0f, 0.5f, -0.5f), "and the same for a step the other way");

	// Across north, which is where a comparison without a wrap goes wrong: a
	// heading a hair above zero and one a hair below it are next to each
	// other, not a whole circle apart.
	Check(YawWriteLanded(0.05f, kTwoPi - 0.01f, 0.5f), "either side of north is the same heading");
	Check(YawWriteLanded(kTwoPi - 0.05f, 0.02f, 0.5f), "and the same the other way round");

	// The dividing line sits at half the step, so a step of any size splits the
	// two outcomes with the same room on each side.
	Check(YawWriteLanded(1.0f, 1.0f, 2.0f), "a large step judges the same way");
	Check(!YawWriteLanded(1.0f, 3.0f, 2.0f), "and its opposite outcome too");
}

void TestAimYawHoldsTheView() {
	std::printf("The view holds still while the body turns\n");

	using obvr::camera::AimYawRemaining;
	using obvr::camera::PlayerYawForGaze;
	using obvr::math::WrapAngle;

	const auto Near = [](float a, float b, float tolerance = 1e-4f) {
		return a - b < tolerance && b - a < tolerance;
	};

	// The invariant the sideways aim is built on, run end to end over the pure
	// functions. The camera's heading is the negative of the player's - that is
	// the measurement the aim probe made - with the head's turn added on top
	// and the offset taken back out again at the base:
	//
	//     view = -rotZ - offset + headYaw
	//
	// Turning the body means rotZ falls by the step while the offset rises by
	// it, and those two cancel in that expression. So the wearer keeps looking
	// at exactly what they were looking at, however far the body comes round.
	// If they did not cancel, this is the test that would say so.
	const auto view = [](float rotZ, float offset, float headYaw) {
		return WrapAngle(-rotZ - offset + headYaw);
	};

	float rotZ = 2.0f;
	float offset = 0.0f;
	const float headYaw = 0.9f;
	const float before = view(rotZ, offset, headYaw);

	// One frame at full speed, which is the default: the whole remainder in a
	// single step.
	const float step = AimYawRemaining(headYaw, offset);
	rotZ = PlayerYawForGaze(rotZ, step);
	offset = WrapAngle(offset + step);

	Check(Near(view(rotZ, offset, headYaw), before), "the view is where it was before the turn");
	Check(Near(AimYawRemaining(headYaw, offset), 0.0f), "and the body faces the gaze");

	// Eased instead, over many frames. Each step is a share of what is left,
	// and the view has to hold still on every one of them - a correction that
	// only balanced at the end would show as the body creeping the view round.
	rotZ = 2.0f;
	offset = 0.0f;
	for (int frame = 0; frame < 40; ++frame) {
		const float eased = AimYawRemaining(headYaw, offset) * 0.25f;
		rotZ = PlayerYawForGaze(rotZ, eased);
		offset = WrapAngle(offset + eased);
		if (!Near(view(rotZ, offset, headYaw), before)) {
			Check(false, "the view moved during an eased turn");
			return;
		}
	}
	Check(true, "the view holds still on every frame of an eased turn");
	Check(Near(AimYawRemaining(headYaw, offset), 0.0f, 0.01f), "and the body arrives");

	// The head turns on while the body is following, which is the real case -
	// nobody holds their head still while drawing a bow.
	rotZ = 2.0f;
	offset = 0.0f;
	for (int frame = 0; frame < 30; ++frame) {
		const float movingHead = 0.05f * static_cast<float>(frame);
		const float expected = view(rotZ, offset, movingHead);
		const float moved = AimYawRemaining(movingHead, offset);
		rotZ = PlayerYawForGaze(rotZ, moved);
		offset = WrapAngle(offset + moved);
		if (!Near(view(rotZ, offset, movingHead), expected)) {
			Check(false, "the view moved while the head was turning");
			return;
		}
	}
	Check(true, "a head turning while the body follows still leaves the view alone");

	// A step that did not land, taken back out again. The offset has to end up
	// where it started, or the base would be corrected for a turn the body
	// never made and the view would sit crooked by that much.
	offset = 0.3f;
	const float lost = AimYawRemaining(headYaw, offset);
	const float claimed = WrapAngle(offset + lost);
	Check(Near(WrapAngle(claimed - lost), 0.3f), "a step taken back leaves the offset as it was");
}


// When a spell's heading is turned - which is not when the spell is cast.
//
// This is the correction to a fault the headset found twice. The cast hook
// turned the heading inside MagicCaster::CastMagicItem, and spells still went
// out forwards. The log said why: the hook fires on a frame whose action field
// still reads None, and the animation that follows runs 53 frames of Attack
// before the field turns to AttackFollowThrough. The turn was nine tenths of a
// second early and long since given back by the time the spell left.
//
// The lead time therefore has to put the turn shortly BEFORE the end of the
// animation, not at its start and not at the change - OBVR's own reading of
// the bow records that on the frame the field first reads AttackFollowThrough
// the projectile has already gone.
void TestCastArm() {
	using obvr::camera::CastArm;
	using obvr::camera::CastArmDecision;
	using obvr::camera::CastArmInput;
	using obvr::camera::NextCastArm;

	std::printf("Arming a spell's turn\n");

	const float frame = 1.0f / 60.0f;
	CastArmInput input;
	input.deltaSeconds = frame;
	input.turnAfterSeconds = 0.70f;
	input.limitSeconds = 3.0f;
	input.actionIsAttack = true;

	// Nothing is watched until a cast says so.
	{
		CastArm arm;
		const CastArmDecision decision = NextCastArm(arm, input);
		Check(decision.next.seconds < 0.0f, "an idle arm stays idle");
		Check(!decision.turnNow, "and turns nothing");
		Check(!decision.missed, "and reports nothing");
		Check(decision.measuredSeconds == 0.0f, "and measures nothing");
	}

	// The cast arms it, and does not turn anything on the way in - which is the
	// whole correction to the version that turned inside the hook.
	{
		CastArmInput began = input;
		began.castBegan = true;
		began.actionIsAttack = false;  // the field still reads None here
		const CastArmDecision decision = NextCastArm(CastArm{}, began);
		Check(decision.next.seconds == 0.0f, "a cast starts the clock at zero");
		Check(!decision.turnNow, "and nothing is turned at the cast itself");
	}

	// The frames before the animation starts are not its end. The field reads
	// None for one or two of them, and mistaking that for the end would measure
	// a cast at nearly nothing and turn every spell after it far too early.
	{
		CastArmInput notYet = input;
		notYet.actionIsAttack = false;
		CastArm arm;
		arm.seconds = 0.0f;
		const CastArmDecision decision = NextCastArm(arm, notYet);
		Check(decision.measuredSeconds == 0.0f, "None before any Attack is not an ending");
		Check(!decision.missed, "and is not a miss");
		Check(decision.next.seconds > 0.0f, "the clock keeps running");
	}

	// A whole cast: 53 frames of Attack, then the field changes. The turn goes
	// in at the lead time and the duration comes back on the closing frame.
	{
		CastArm arm;
		arm.seconds = 0.0f;
		CastArmInput running = input;
		running.turnAfterSeconds = 0.70f;
		int turns = 0;
		float turnedAt = 0.0f;
		float measured = 0.0f;
		bool missed = false;
		for (int i = 0; i < 60; ++i) {
			running.actionIsAttack = i < 53;
			const CastArmDecision decision = NextCastArm(arm, running);
			if (decision.turnNow) {
				++turns;
				turnedAt = arm.seconds + frame;
			}
			if (decision.measuredSeconds > 0.0f) {
				measured = decision.measuredSeconds;
			}
			missed = missed || decision.missed;
			arm = decision.next;
		}
		// 53 frames at 60 Hz is 0.88 s, so a 0.70 s lead time fits inside it.
		Check(turns == 1, "the turn is made exactly once");
		Check(turnedAt >= 0.70f && turnedAt < 0.70f + frame * 2.0f, "at the lead time");
		Check(!missed, "and nothing is reported as missed");
		Check(measured > 0.88f && measured < 0.92f,
		      "the animation is measured at its real length");
	}

	// THE FAULT THIS EXISTS FOR. The same 53 frames at 90 Hz last 0.59 s, and a
	// lead time of 0.70 s never comes up: the spell leaves unaimed. It has to
	// be reported, and the duration has to come back so the next cast is right.
	{
		const float fastFrame = 1.0f / 90.0f;
		CastArm arm;
		arm.seconds = 0.0f;
		CastArmInput fast = input;
		fast.deltaSeconds = fastFrame;
		fast.turnAfterSeconds = 0.70f;
		int turns = 0;
		float measured = 0.0f;
		bool missed = false;
		for (int i = 0; i < 60; ++i) {
			fast.actionIsAttack = i < 53;
			const CastArmDecision decision = NextCastArm(arm, fast);
			if (decision.turnNow) {
				++turns;
			}
			if (decision.measuredSeconds > 0.0f) {
				measured = decision.measuredSeconds;
			}
			missed = missed || decision.missed;
			arm = decision.next;
		}
		Check(turns == 0, "a lead time longer than the animation turns nothing");
		Check(missed, "and says the spell left unaimed");
		Check(measured > 0.58f && measured < 0.62f,
		      "while still measuring how long the animation really was");

		// And the next cast, armed from that measurement, does turn.
		const float lead = measured - 0.12f;
		CastArm second;
		second.seconds = 0.0f;
		CastArmInput next = fast;
		next.turnAfterSeconds = lead;
		int secondTurns = 0;
		float secondTurnedAt = 0.0f;
		for (int i = 0; i < 60; ++i) {
			next.actionIsAttack = i < 53;
			const CastArmDecision decision = NextCastArm(second, next);
			if (decision.turnNow) {
				++secondTurns;
				secondTurnedAt = second.seconds + fastFrame;
			}
			second = decision.next;
		}
		Check(secondTurns == 1, "the cast after a measurement turns exactly once");
		Check(secondTurnedAt < 0.59f, "before the animation ends");
		Check(secondTurnedAt > 0.59f - 0.12f - fastFrame * 2.0f,
		      "and only a margin before it, so the body is barely turned at all");
	}

	// A cast that never reports an end must not leave this armed for good.
	{
		CastArmInput never = input;
		never.actionIsAttack = true;
		never.turnAfterSeconds = 100.0f;  // never reached before the limit
		CastArm arm;
		arm.seconds = 2.99f;
		arm.sawAttack = true;
		const CastArmDecision decision = NextCastArm(arm, never);
		Check(decision.next.seconds < 0.0f, "the limit disarms it");
		Check(decision.missed, "and says so");
		Check(!decision.turnNow, "without turning anything");
	}

	// The turn is made once, not once per frame for the rest of the animation.
	{
		CastArm arm;
		arm.seconds = 0.70f;
		arm.sawAttack = true;
		arm.turned = true;
		const CastArmDecision decision = NextCastArm(arm, input);
		Check(!decision.turnNow, "a turn already made is not made again");
	}

	// A second cast while one is armed simply becomes the one being watched.
	{
		CastArmInput again = input;
		again.castBegan = true;
		CastArm arm;
		arm.seconds = 0.5f;
		arm.sawAttack = true;
		arm.turned = true;
		const CastArmDecision decision = NextCastArm(arm, again);
		Check(decision.next.seconds == 0.0f, "the clock restarts from the newer cast");
		Check(!decision.next.turned, "with nothing carried over from the older one");
		Check(!decision.next.sawAttack, "and nothing remembered about its animation");
	}

	// A lead time of zero turns on the first Attack frame, which is what a
	// measurement shorter than the margin comes to.
	{
		CastArmInput immediate = input;
		immediate.turnAfterSeconds = 0.0f;
		CastArm arm;
		arm.seconds = 0.0f;
		const CastArmDecision decision = NextCastArm(arm, immediate);
		Check(decision.turnNow, "a zero lead time turns at once");
	}
}

void TestChaseCamera() {
	std::printf("The third person camera's share of the aim\n");

	using obvr::camera::AimCameraShare;
	using obvr::camera::ChaseStep;
	using obvr::camera::kChaseDeltaMult;

	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	// One step closes five percent of what is left, which is the measured
	// easing and the engine's own fChaseDeltaMult.
	Check(Near(ChaseStep(0.0f, 1.0f, kChaseDeltaMult), 0.05f), "the first frame takes five percent");
	Check(Near(ChaseStep(0.5f, 1.0f, kChaseDeltaMult), 0.525f),
	      "and every frame five percent of the remainder");
	Check(Near(ChaseStep(1.0f, 1.0f, kChaseDeltaMult), 1.0f), "arrived, nothing moves");
	Check(Near(ChaseStep(0.0f, 0.0f, kChaseDeltaMult), 0.0f), "and no turn at all stays at zero");

	// The curve the probe measured: four frames of easing leave 0.815 of the
	// remainder, and the log read 0.81 to 0.83 at every point of the sweep.
	// Written out as the sweep itself rather than a closed form, because the
	// closed form is what is being checked.
	float chased = 0.0f;
	for (int frame = 0; frame < 4; ++frame) {
		chased = ChaseStep(chased, 1.0f, kChaseDeltaMult);
	}
	Check(Near(1.0f - chased, 0.81450625f), "four frames leave 0.815 of the way to go, as measured");

	// Backwards as well, which is the return: a turn given back eases out the
	// same way it eased in.
	Check(Near(ChaseStep(1.0f, 0.0f, kChaseDeltaMult), 0.95f), "easing back is the same easing");

	// The short way round the circle. A target across the seam is a small
	// step, not a spin through the long arc.
	const float kPi = 3.14159265f;
	Check(ChaseStep(kPi - 0.1f, -kPi + 0.1f, kChaseDeltaMult) > kPi - 0.1f ||
	          ChaseStep(kPi - 0.1f, -kPi + 0.1f, kChaseDeltaMult) < -kPi + 0.2f,
	      "a target across the seam is approached by the short arc");

	// Which value the picture is corrected by, in each view.
	Check(Near(AimCameraShare(false, 0.4f, 0.1f), 0.4f),
	      "first person takes the whole offset - that camera has it at once");
	Check(Near(AimCameraShare(true, 0.4f, 0.1f), 0.1f),
	      "third person takes only the share the chase camera has reached");
}

void TestMeasuredChaseRate() {
	std::printf("The chase camera's rate, read off the camera\n");

	using obvr::camera::ChaseRateInput;
	using obvr::camera::kChaseDeltaMult;
	using obvr::camera::kChaseMinRemainingRadians;
	using obvr::camera::MeasuredChaseRate;

	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	// The headset's own numbers: the camera at -150.0 degrees, the body
	// written to -29.3 degrees further, the next frame's camera at -151.8.
	// That step is 6.1 percent of what was left - not the five the setting
	// says, and it is the measured number that is used.
	const float degrees = 3.14159265f / 180.0f;
	ChaseRateInput input;
	input.haveBefore = true;
	input.cameraBefore = -150.0f * degrees;
	input.target = (-150.0f - 29.3f) * degrees;
	input.cameraNow = -151.8f * degrees;
	Check(Near(MeasuredChaseRate(input), 1.8f / 29.3f), "the rate is what the camera moved over what it had left");

	// The frame after, in which the physics did not step: the camera stood
	// still, and the rate is zero - which is exactly the share of the turn the
	// camera took in that frame. This is the frame a modelled rate got wrong.
	input.cameraBefore = -151.8f * degrees;
	input.cameraNow = -151.9f * degrees;
	input.target = (-150.0f - 28.6f) * degrees;
	const float still = MeasuredChaseRate(input);
	Check(still >= 0.0f && still < 0.005f, "a frame the physics skipped reads as no rate at all");

	// Nothing to measure against.
	input.haveBefore = false;
	Check(Near(MeasuredChaseRate(input), kChaseDeltaMult), "no previous frame: the fallback stands in");
	input.haveBefore = true;

	// Already there: the division would be noise, so the fallback stands in
	// here too.
	input.cameraBefore = 1.0f;
	input.cameraNow = 1.0f;
	input.target = 1.0f + kChaseMinRemainingRadians * 0.5f;
	Check(Near(MeasuredChaseRate(input), kChaseDeltaMult), "a camera at its target reports the fallback");

	// The other way, or past the target: neither is the easing.
	input.cameraBefore = 0.0f;
	input.target = 0.5f;
	input.cameraNow = -0.1f;
	Check(Near(MeasuredChaseRate(input), 0.0f), "a camera moving away from its target is not easing");
	input.cameraNow = 0.7f;
	Check(Near(MeasuredChaseRate(input), 1.0f), "and one past its target is clamped to all of it");

	// Across the seam: a target on the far side of pi is a short way round,
	// and the rate reads the same as anywhere else.
	const float kPi = 3.14159265f;
	input.cameraBefore = kPi - 0.05f;
	input.target = -kPi + 0.15f;   // 0.2 rad further round
	input.cameraNow = -kPi + 0.05f;  // moved 0.1 of it
	Check(Near(MeasuredChaseRate(input), 0.5f), "a step across the seam measures by the short arc");
}

void TestAimPitchHold() {
	std::printf("The third person pitch, borrowed and given back\n");

	using obvr::camera::AimPitchHold;
	using obvr::camera::AimPitchHoldDecision;
	using obvr::camera::AimPitchHoldInput;
	using obvr::camera::NextAimPitchHold;

	const auto Near = [](float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; };

	// Not aiming: the field is the mouse's, nothing is written, no offset.
	AimPitchHold hold;
	AimPitchHoldInput input;
	input.enginePitch = 0.3f;
	AimPitchHoldDecision decision = NextAimPitchHold(hold, input);
	Check(!decision.write && !decision.next.held, "idle in third person writes nothing");
	Check(Near(decision.next.mouseTilt, 0.3f), "and the mouse's tilt is simply what the field holds");
	Check(Near(decision.offset, 0.0f), "nothing borrowed, no offset");
	hold = decision.next;

	// The shot begins: the gaze is written over the mouse, and the offset is
	// the difference - which is what the camera will ease towards on top.
	input.writeGaze = true;
	input.gazePitch = -0.2f;
	decision = NextAimPitchHold(hold, input);
	Check(decision.write && Near(decision.value, -0.2f), "aiming writes the gaze");
	Check(decision.next.held, "and the field is now held");
	Check(Near(decision.next.mouseTilt, 0.3f), "the mouse's tilt is remembered");
	Check(Near(decision.offset, -0.5f), "the offset is gaze minus mouse");
	hold = decision.next;

	// Next frame, no mouse movement: the engine left what was written. Still
	// aiming, still written, mouse unchanged.
	input.enginePitch = -0.2f;
	decision = NextAimPitchHold(hold, input);
	Check(decision.write && Near(decision.next.mouseTilt, 0.3f),
	      "a still mouse leaves its tilt where it was");
	hold = decision.next;

	// The mouse moves while the field is held. Measured: a written rotation
	// survives and the engine ADDS the movement to it, so the mouse's
	// contribution is the difference from what was last put there.
	input.enginePitch = -0.2f + 0.05f;
	decision = NextAimPitchHold(hold, input);
	Check(Near(decision.next.mouseTilt, 0.35f), "mouse movement while held is accumulated");
	Check(Near(decision.offset, -0.2f - 0.35f), "and the offset follows the mouse");
	hold = decision.next;

	// Released, waiting for the arrow to go: nothing written, the field keeps
	// what it has plus whatever the mouse adds, and the offset is measured
	// against the field as the engine now leaves it.
	input.writeGaze = false;
	input.enginePitch = -0.15f;
	decision = NextAimPitchHold(hold, input);
	Check(!decision.write && decision.next.held, "waiting for the shot: held, not written");
	Check(Near(decision.next.fieldNow, -0.15f), "the field is what the engine left");
	Check(Near(decision.next.mouseTilt, 0.40f),
	      "and the 0.05 the engine added since the last write is the mouse's");
	Check(Near(decision.offset, -0.15f - 0.40f), "so the offset is field minus mouse");
	hold = decision.next;

	// Another frame of waiting with the mouse moving: the movement goes to
	// the mouse's tilt, once, not cumulatively.
	input.enginePitch = -0.10f;
	decision = NextAimPitchHold(hold, input);
	Check(Near(decision.next.mouseTilt, 0.45f), "movement while waiting still reaches the mouse");
	hold = decision.next;

	// The shot is gone: the field is given back to the mouse, the hold ends,
	// the offset is zero and the camera eases home from here.
	input.returnDue = true;
	decision = NextAimPitchHold(hold, input);
	Check(decision.write && Near(decision.value, 0.45f), "the return writes the mouse's own tilt");
	Check(!decision.next.held && Near(decision.offset, 0.0f), "nothing held, nothing offset");
	hold = decision.next;

	// A return with nothing held is nothing.
	decision = NextAimPitchHold(hold, input);
	Check(!decision.write, "a return with nothing held writes nothing");

	// Writing and returning due on the same frame: the caller withholds the
	// write, so that flow is the return above. But a write asked for wins
	// here if both are passed, and the test says so rather than leaving it
	// to be discovered.
	input.writeGaze = true;
	input.returnDue = true;
	hold.held = true;
	hold.mouseTilt = 0.1f;
	hold.fieldNow = 0.1f;
	input.enginePitch = 0.1f;
	decision = NextAimPitchHold(hold, input);
	Check(decision.write && Near(decision.value, input.gazePitch) && decision.next.held,
	      "asked to write and return at once, the write is what happens");
}

void TestAimTiltCorrection() {
	std::printf("The third person camera's swing about its pivot, put back\n");

	using obvr::camera::AimTiltCorrection;
	using obvr::camera::AimTiltInput;
	using obvr::camera::kAimTiltMinCosine;
	using obvr::NiPoint3;

	const auto Near = [](float a, float b) { return a - b < 0.02f && b - a < 0.02f; };

	// The sphere the probe measured: feet at (2022.58, 4732.85, 61.16), the
	// camera 30 units off the axis at head height with the view level, and
	// with the view 69 degrees up the camera swung down to 11 units out and
	// 28 below the pivot - r sin(pitch) and r cos(pitch) to a hundredth.
	AimTiltInput input;
	input.feet = NiPoint3{2022.58f, 4732.85f, 61.16f};
	input.centreKnown = true;

	// Nothing to undo.
	input.cameraPosition = NiPoint3{1993.40f, 4739.80f, 180.96f};
	input.cameraSinPitch = 0.0f;
	input.pitchShare = 0.0f;
	NiPoint3 delta = AimTiltCorrection(input);
	Check(Near(delta.x, 0.0f) && Near(delta.y, 0.0f) && Near(delta.z, 0.0f),
	      "no share, no correction");

	// The camera as the probe found it fully swung up (line 171 of the
	// second run): pitch 1.19 rad, 11.07 out, 91.92 above the feet. If ALL
	// of that pitch were OBVR's share, putting it back must land the camera
	// where it stood level: 30 out, 119.8 up.
	input.cameraPosition = NiPoint3{2011.81f, 4735.42f, 153.06f};
	input.cameraSinPitch = 0.9294f;
	input.pitchShare = -1.1932f;  // asin(0.9294), as a rotX: negative is looking up
	delta = AimTiltCorrection(input);
	const NiPoint3 put = input.cameraPosition + delta;
	const float outX = put.x - input.feet.x;
	const float outY = put.y - input.feet.y;
	const float out = obvr::math::Sqrt(outX * outX + outY * outY);
	Check(out > 29.9f && out < 30.1f, "put back level, the camera stands the sphere's radius out");
	Check(put.z - input.feet.z > 119.6f && put.z - input.feet.z < 120.0f,
	      "and at the pivot's height, which is the level camera's");
	Check(Near(outX / out, -29.18f / 30.0f) && Near(outY / out, 6.96f / 30.0f),
	      "along the same bearing from the feet - the tilt does not turn the camera");

	// Half the share: halfway round the same arc, still on the sphere.
	input.pitchShare = -0.5966f;
	delta = AimTiltCorrection(input);
	const NiPoint3 half = input.cameraPosition + delta;
	const float hx = half.x - input.feet.x;
	const float hy = half.y - input.feet.y;
	const float hz = half.z - 180.94f;
	const float radius = obvr::math::Sqrt(hx * hx + hy * hy + hz * hz);
	Check(radius > 29.6f && radius < 30.0f, "half the share keeps the camera on the sphere");

	// The sign: the share is in the engine's convention, positive looking
	// DOWN. A head looking up writes a negative rotX, the camera swings down
	// below the pivot to look up at it, and putting that share back raises
	// the camera towards level. The other sign lowers it.
	input.pitchShare = -0.3f;
	delta = AimTiltCorrection(input);
	Check(delta.z > 0.0f, "the share of a gaze looking up is put back by raising the camera");
	input.pitchShare = 0.3f;
	delta = AimTiltCorrection(input);
	Check(delta.z < 0.0f, "and the share of a gaze looking down by lowering it");

	// The refusals.
	input.centreKnown = false;
	delta = AimTiltCorrection(input);
	Check(Near(delta.x, 0.0f) && Near(delta.z, 0.0f), "no feet, no correction");
	input.centreKnown = true;

	input.cameraPosition = input.feet;
	delta = AimTiltCorrection(input);
	Check(Near(delta.x, 0.0f) && Near(delta.z, 0.0f), "a camera on the axis has no arm to read");

	input.cameraPosition = NiPoint3{2011.81f, 4735.42f, 153.06f};
	input.cameraSinPitch = 0.9999f;
	delta = AimTiltCorrection(input);
	Check(Near(delta.x, 0.0f) && Near(delta.z, 0.0f),
	      "a camera nearly straight below the pivot is left alone rather than divided by a "
	      "cosine near zero");
	Check(kAimTiltMinCosine > 0.0f, "the limit exists");
}

void TestAimAtSource() {
	std::printf("The aim set at the source, and what the turn still owns\n");

	using obvr::camera::AimAtSourceWanted;
	using obvr::camera::AimSourceSwapDue;
	using obvr::camera::AimTurnOwnsAction;

	// The turn's ownership of actions. Off: the set IsShotUnreleased has
	// always used - Attack, AttackBow, ArrowAttached. On: nothing, the one
	// call the source aim wraps reads them all.
	Check(AimTurnOwnsAction(false, 2), "source off - Attack is the turn's");
	Check(AimTurnOwnsAction(false, 4), "source off - AttackBow is the turn's");
	Check(AimTurnOwnsAction(false, 5), "source off - ArrowAttached is the turn's");
	Check(!AimTurnOwnsAction(false, 3), "source off - FollowThrough never was");
	Check(!AimTurnOwnsAction(false, -1), "source off - no action, no turn");
	Check(!AimTurnOwnsAction(true, 2), "source on - Attack is no longer the turn's");
	Check(!AimTurnOwnsAction(true, 4), "source on - nor the bow");
	Check(!AimTurnOwnsAction(true, 5), "source on - nor the arrow on the string");

	// Every gate of the wanted flag, one at a time.
	Check(AimAtSourceWanted(true, true, true, false, true), "all gates open");
	Check(!AimAtSourceWanted(false, true, true, false, true), "aim disabled");
	Check(!AimAtSourceWanted(true, false, true, false, true), "source aim off");
	Check(!AimAtSourceWanted(true, true, false, false, true), "no headset");
	Check(!AimAtSourceWanted(true, true, true, true, true), "menu up");
	Check(!AimAtSourceWanted(true, true, true, false, false), "view not aimed (third person off)");

	// The swap per invocation of the key handler.
	Check(AimSourceSwapDue(true, true, 2), "the player's swing or cast is swapped");
	Check(AimSourceSwapDue(true, true, 5), "the player's bow release is swapped");
	Check(!AimSourceSwapDue(true, true, 4), "a key during the draw is not");
	Check(!AimSourceSwapDue(true, true, 3), "a key in the follow-through is not");
	Check(!AimSourceSwapDue(true, true, -1), "a footstep with nothing in flight is not");
	Check(!AimSourceSwapDue(true, true, 0), "an equip key is not");
	Check(!AimSourceSwapDue(true, false, 2), "an NPC's attack is not");
	Check(!AimSourceSwapDue(false, true, 2), "not wanted, not swapped");

	// The probes' idea of a return address.
	using obvr::camera::LooksLikeReturnAddress;
	const UInt32 textStart = 0x00401000;
	const UInt32 textEnd = 0x00A27C39;
	const UInt8 rel32[6] = {0x00, 0xE8, 0xF8, 0x73, 0x1A, 0x00};
	Check(LooksLikeReturnAddress(0x004604E8, textStart, textEnd, rel32),
	      "after a call rel32 - the arrow constructor's own caller");
	const UInt8 viaRegister[6] = {0x00, 0x00, 0x00, 0x00, 0xFF, 0xD2};
	Check(LooksLikeReturnAddress(0x005FCE87, textStart, textEnd, viaRegister), "after call edx");
	const UInt8 viaDisp8[6] = {0x00, 0x00, 0x00, 0xFF, 0x50, 0x0C};
	Check(LooksLikeReturnAddress(0x00500000, textStart, textEnd, viaDisp8), "after call [eax+0Ch]");
	const UInt8 viaSib[6] = {0x00, 0x00, 0x00, 0xFF, 0x14, 0x85};
	Check(LooksLikeReturnAddress(0x00500000, textStart, textEnd, viaSib), "after call [sib]");
	const UInt8 viaDisp32[6] = {0xFF, 0x90, 0x74, 0x01, 0x00, 0x00};
	Check(LooksLikeReturnAddress(0x00500000, textStart, textEnd, viaDisp32),
	      "after call [eax+174h]");
	const UInt8 viaMemory[6] = {0xFF, 0x15, 0x8C, 0x80, 0xA2, 0x00};
	Check(LooksLikeReturnAddress(0x00500000, textStart, textEnd, viaMemory),
	      "after call [00A2808Ch]");
	const UInt8 noCall[6] = {0x8B, 0x45, 0x08, 0x89, 0x45, 0xFC};
	Check(!LooksLikeReturnAddress(0x00500000, textStart, textEnd, noCall),
	      "code that follows no call is not one");
	Check(!LooksLikeReturnAddress(0x00400FFF, textStart, textEnd, rel32), "below the code section");
	Check(!LooksLikeReturnAddress(0x00A27C39, textStart, textEnd, rel32), "at its end");
	Check(!LooksLikeReturnAddress(0x0019F260, textStart, textEnd, rel32), "a stack address");
}

void TestThirdPersonAimVisual() {
	std::printf("The third-person upper-body share of source aim\n");

	using obvr::camera::NextThirdPersonAimVisual;
	using obvr::camera::ThirdPersonAimVisualDecision;
	using obvr::camera::ThirdPersonAimVisualInput;
	using obvr::camera::ThirdPersonAimVisualState;
	const auto Near = [](float a, float b) {
		return a - b < 1.0e-4f && b - a < 1.0e-4f;
	};

	ThirdPersonAimVisualInput input;
	input.enabled = true;
	input.aimAtSource = true;
	input.headsetConnected = true;
	input.isThirdPerson = true;
	input.thirdPersonAllowed = true;
	input.menuIsUp = false;
	input.percent = 70.0f;
	input.gazeYaw = 1.0f;
	input.playerPitch = 0.5f;

	// Ready is the long-lived state: it begins before a bow draw or sword swing
	// and survives the gap after an attack until the weapon is sheathed.
	input.action = -1;
	input.weaponDrawn = true;
	ThirdPersonAimVisualDecision decision =
		NextThirdPersonAimVisual(ThirdPersonAimVisualState{}, input);
	Check(decision.write && Near(decision.yaw, 0.7f),
	      "a drawn weapon establishes the gaze pose without an attack");
	input.gazeYaw = -0.4f;
	decision = NextThirdPersonAimVisual(decision.next, input);
	Check(decision.write && Near(decision.yaw, -0.28f),
	      "a ready weapon continues following between attacks");
	input.weaponDrawn = false;
	input.bodyWithoutWeapon = true;
	input.gazeYaw = 0.25f;
	decision = NextThirdPersonAimVisual(ThirdPersonAimVisualState{}, input);
	Check(decision.write && Near(decision.yaw, 0.175f),
	      "the opt-in unarmed mode keeps the body pose without a weapon");
	input.bodyWithoutWeapon = false;

	// Intent arrives before Oblivion's animation action. Both controls must be
	// able to establish the current gaze while the action still reads None.
	input.action = -1;
	input.attackHeld = true;
	input.gazeYaw = 1.0f;
	decision = NextThirdPersonAimVisual(ThirdPersonAimVisualState{}, input);
	Check(decision.write && Near(decision.yaw, 0.7f),
	      "the attack control starts the pose before the bow action appears");

	input.attackHeld = false;
	input.castActive = true;
	input.gazeYaw = -0.5f;
	decision = NextThirdPersonAimVisual(ThirdPersonAimVisualState{}, input);
	Check(decision.write && Near(decision.yaw, -0.35f),
	      "the cast control/window starts it before Attack appears");

	input.castActive = false;
	input.action = 2;
	input.gazeYaw = 1.0f;
	decision = NextThirdPersonAimVisual(ThirdPersonAimVisualState{}, input);
	Check(decision.write && decision.next.active, "Attack starts the visible pose");
	Check(Near(decision.yaw, 0.7f), "the configured percentage scales yaw");
	Check(Near(decision.pitch, -0.35f),
	      "player pitch is converted to the scene-graph sign and scaled");
	Check(Near(decision.next.gazeYaw, 1.0f) && Near(decision.next.gazePitch, -0.5f),
	      "the held direction keeps the unscaled live aim");

	// Each live attack action refreshes the held direction. Attack is shared by
	// melee and casting; the bow adds its draw and arrow-attached phases.
	input.action = 4;
	input.gazeYaw = -0.8f;
	input.playerPitch = -0.2f;
	decision = NextThirdPersonAimVisual(decision.next, input);
	Check(decision.write && Near(decision.yaw, -0.56f) && Near(decision.pitch, 0.14f),
	      "AttackBow follows a changed live direction");

	input.action = 5;
	input.gazeYaw = 0.6f;
	input.playerPitch = 0.4f;
	decision = NextThirdPersonAimVisual(decision.next, input);
	Check(decision.write && Near(decision.yaw, 0.42f) && Near(decision.pitch, -0.28f),
	      "ArrowAttached also refreshes it");

	input.action = 3;
	input.gazeYaw = -2.0f;
	input.playerPitch = -1.0f;
	decision = NextThirdPersonAimVisual(decision.next, input);
	Check(decision.write && Near(decision.yaw, 0.42f) && Near(decision.pitch, -0.28f),
	      "FollowThrough holds the released direction instead of following a new glance");

	input.percent = 50.0f;
	decision = NextThirdPersonAimVisual(decision.next, input);
	Check(Near(decision.yaw, 0.3f) && Near(decision.pitch, -0.2f),
	      "a hot-reloaded percentage rescales the held direction");

	input.percent = 100.0f;
	decision = NextThirdPersonAimVisual(decision.next, input);
	Check(Near(decision.yaw, 0.6f) && Near(decision.pitch, -0.4f),
	      "100 percent shows the complete direction");
	input.percent = 250.0f;
	decision = NextThirdPersonAimVisual(decision.next, input);
	Check(Near(decision.yaw, 0.6f) && Near(decision.pitch, -0.4f),
	      "a value above 100 is clamped rather than over-twisting the spine");

	// Follow-through is only a continuation. Seeing it without a preceding live
	// phase must not invent a direction from an old/default state.
	decision = NextThirdPersonAimVisual(ThirdPersonAimVisualState{}, input);
	Check(!decision.write && !decision.next.active,
	      "FollowThrough without an attack does not start a pose");

	input.action = -1;
	decision = NextThirdPersonAimVisual(
		ThirdPersonAimVisualState{true, 0.4f, 0.2f}, input);
	Check(!decision.write && !decision.next.active, "no action releases the pose");
	input.action = 0;
	decision = NextThirdPersonAimVisual(
		ThirdPersonAimVisualState{true, 0.4f, 0.2f}, input);
	Check(!decision.write && !decision.next.active,
	      "an unrelated action releases it as well");

	// Every outer gate is independently capable of releasing an active pose.
	// This matters on POV/menu/config transitions, where leaving a last bone
	// write behind would be much more visible than failing to start one.
	input.action = 2;
	input.percent = 70.0f;
	const ThirdPersonAimVisualState active{true, 0.4f, 0.2f};
	input.enabled = false;
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "aim disabled releases it");
	input.enabled = true;
	input.aimAtSource = false;
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "source aim disabled releases it");
	input.aimAtSource = true;
	input.headsetConnected = false;
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "a lost headset releases it");
	input.headsetConnected = true;
	input.isThirdPerson = false;
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "first person releases it");
	input.isThirdPerson = true;
	input.thirdPersonAllowed = false;
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "third-person aiming disabled releases it");
	input.thirdPersonAllowed = true;
	input.menuIsUp = true;
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "a menu releases it");
	input.menuIsUp = false;

	input.percent = 0.0f;
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "zero percent disables and releases it");
	input.percent = -10.0f;
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "a negative INI value is refused");
	input.percent = std::numeric_limits<float>::quiet_NaN();
	decision = NextThirdPersonAimVisual(active, input);
	Check(!decision.write && !decision.next.active, "NaN is refused rather than reaching a bone");

	std::printf("The continuous third-person head visual gates\n");
	using obvr::camera::ThirdPersonHeadVisualWanted;
	for (int bits = 0; bits < 64; ++bits) {
		const bool enabled = (bits & 1) != 0;
		const bool option = (bits & 2) != 0;
		const bool headset = (bits & 4) != 0;
		const bool third = (bits & 8) != 0;
		const bool allowed = (bits & 16) != 0;
		const bool menu = (bits & 32) != 0;
		const bool expected = enabled && option && headset && third && allowed && !menu;
		if (ThirdPersonHeadVisualWanted(enabled, option, headset, third, allowed, menu) !=
		    expected) {
			Check(false, "one of the sixty-four head gate combinations disagrees");
			return;
		}
	}
	Check(true, "all sixty-four head gate combinations agree");
}


void TestAutoVanity() {
	std::printf("The engine's auto vanity camera held off (game/VanityCamera.h)\n");
	Check(obvr::game::AutoVanityHeldOff(false, true), "in the headset, the orbit not asked for: held off");
	Check(!obvr::game::AutoVanityHeldOff(true, true), "asked for: the engine's orbit");
	Check(!obvr::game::AutoVanityHeldOff(false, false), "no headset: the engine's own behaviour");
	Check(!obvr::game::AutoVanityHeldOff(true, false), "no headset, asked for: the engine's own");
}

void TestMenuStandInClosingFrame() {
	std::printf("The frame a menu closes on keeps its one pose wait\n");

	using namespace obvr::camera;

	// A menu up, stood in for: the stand-in arms with the menu.
	MenuStandInFrames f;
	Check(StandInAsMenu(true, f), "a menu up: the stand-in's frame");
	ArmStandIn(f, true);
	Check(EndStandInFrame(f), "the present sees the frame the stand-in armed");

	// The frame the menu closes on: its camera update ran while the world was
	// still paused (no camera pass), and the render sees no menu. Before
	// 2026-11-20 nothing opened it; the present then waited for the poses
	// itself and the next frame's camera pass a second time (tablet-open-
	// hitch.txt: a 1.5 ms frame, then a 26 ms one, at every close).
	Check(StandInAsMenu(false, f), "the closing frame: stood in, as the menu frames before it");
	ArmStandIn(f, false);
	Check(EndStandInFrame(f), "its present sees an armed frame");

	// Once only: the frame after has its camera pass, and a frame armed for a
	// closing menu does not carry on to the next.
	Check(!StandInAsMenu(false, f), "the frame after the close: no stand-in");
	Check(!EndStandInFrame(f), "and nothing armed");

	// A world frame never stood in, menu or not before it.
	MenuStandInFrames world;
	Check(!StandInAsMenu(false, world), "a world frame: no stand-in");
	Check(!EndStandInFrame(world), "nothing armed in a world frame");

	// A menu frame the stand-in declined (no headset, the camera pass ran):
	// nothing armed, so its closing frame has nothing to keep up.
	MenuStandInFrames declined;
	Check(StandInAsMenu(true, declined), "a menu up asks");
	Check(!EndStandInFrame(declined), "declined: nothing armed");
	Check(!StandInAsMenu(false, declined), "its closing frame: no stand-in");
}

int main() {
	TestAutoVanity();
	TestNearItems();
	TestAttachesInHand();
	TestPlayerLookAt();
	TestFloatToHand();
	TestHavokQuaternion();
	TestThrow();
	TestThrowWindow();
	TestPlayerCapsule();
	TestHeldDrive();
	TestHeldObject();
	TestHandGrip();
	TestNoPlayerStagger();
	TestNoHitBlur();
	TestBlockCone();
	TestGrabStartRotation();
	TestRecenterPlan();
	TestChaseCamera();
	std::printf("\n");
	TestMeasuredChaseRate();
	std::printf("\n");
	TestAimPitchHold();
	std::printf("\n");
	TestAimTiltCorrection();
	std::printf("\n");
	TestAimAtSource();
	std::printf("\n");
	TestThirdPersonAimVisual();
	std::printf("\n");
	std::printf("OBVR frame logic test\n\n");

	TestKeyEdge();
	std::printf("\n");
	TestKeyEdgeReset();
	std::printf("\n");
	TestPointOfView();
	std::printf("\n");
	TestFirstPassInThirdPerson();
	TestFirstPersonAfterLoad();
	TestFirstPersonAfterKnockdown();
	std::printf("\n");
	TestIsDue();
	std::printf("\n");
	TestEyeAlternation();
	std::printf("\n");
	TestScaledEyeSeparation();
	std::printf("\n");
	TestBackBufferEye();
	std::printf("\n");
	TestFirstPassDrawsLeftEye();
	std::printf("\n");
	TestDeliverFrame();
	std::printf("\n");
	TestMovieOwnsScreen();
	std::printf("\n");
	TestWorldlessBridge();
	std::printf("\n");
	TestMenuDressingWindow();
	std::printf("\n");
	TestLiveMenuAvailability();
	std::printf("\n");
	TestMenuFrameDressing();
	TestCinemaLoadingShade();
	TestHeldLoadingBlack();
	TestDialogMenuEpisode();
	std::printf("\n");
	TestMenuWorldProbe();
	std::printf("\n");
	TestWorldControlProbe();
	std::printf("\n");
	TestMenuLiveBackground();
	TestMenuStandInClosingFrame();
	std::printf("\n");
	TestStereoEyeStep();
	std::printf("\n");
	TestAimTurnMode();
	std::printf("\n");
	TestAimReturn();
	std::printf("\n");
	TestCrosshair();
	TestBorrowedCrosshair();
	TestCrosshairTargetRead();
	TestHudCrosshairView();
	TestHudReticleForce();
	TestHudReticleUpdateThirdPersonSpoof();
	TestCrosshairTooltipPolicy();
	TestCrosshairTargetDepthArrival();
	TestWorldPickGaze();
	TestCrosshairCutout();
	TestCrosshairDepth();
	std::printf("\n");
	TestLayoutProbeDue();
	std::printf("\n");
	TestMenusCanReachTheWorld();
	std::printf("\n");
	TestWantsSecondScenePass();
	std::printf("\n");
	TestWantsHudRedirect();
	std::printf("\n");
	TestSweepProbeStage();
	std::printf("\n");
	TestSecondPassUnderProbe();
	std::printf("\n");
	TestNoSecondPassWhileLoading();
	TestDeliversDualEyes();
	std::printf("\n");
	TestAimPitchWanted();
	std::printf("\n");
	TestPlayerPitchForGaze();
	std::printf("\n");
	TestAtan2();
	std::printf("\n");
	TestWrapAngle();
	std::printf("\n");
	TestAimYaw();
	std::printf("\n");
	TestAimYawRemaining();
	std::printf("\n");
	TestReleaseClock();
	std::printf("\n");
	TestCastArm();
	std::printf("\n");
	TestCastWindow();
	std::printf("\n");
	TestAimArcCorrection();
	TestAimArcMounted();
	std::printf("\n");
	TestYawWriteLanded();
	std::printf("\n");
	TestAimYawHoldsTheView();
	std::printf("\n");
	TestFrameClock();
	std::printf("\n");
	TestFrameClockGaps();

	std::printf("\n");
	if (g_failures == 0) {
		std::printf("All checks passed.\n");
		return 0;
	}

	std::printf("%d check(s) failed.\n", g_failures);
	return 1;
}
