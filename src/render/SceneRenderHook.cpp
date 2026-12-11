#include "render/SceneRenderHook.h"

#include "render/EmptyWorldWatch.h"
#include "render/SceneGraphProbe.h"

#include "core/EntryDetour.h"
#include "core/Config.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "perf/Profiler.h"
#include "game/GameAddresses.h"
#include "platform/Win32Min.h"
#include "render/InterfaceRenderHook.h"
#include "render/GameDevice.h"
#include "render/MirrorGlassPass.h"
#include "render/CullingHook.h"
#include "render/LeafFacingHook.h"
#include "game/GameCamera.h"
#include "game/SceneFrame.h"
#include "render/ObngStereo.h"
#include "render/ObngStereoLogic.h"
#include "render/ResolutionHook.h"
#include "render/ShadowShareHook.h"
#include "render/WaterReflectionHook.h"
#include "render/WaterReprojection.h"
#include "render/RenderSampler.h"
#include "render/RelightClock.h"
#include "render/ShapeRenderClock.h"
#include "test/HandScriptRuntime.h"

#include <cstdio>

namespace obvr::render {
namespace {

// The two whole instructions at the entry of kRenderScene:
//   push -1
//   push 0x9AA163
// Nothing in them is relative, so they can be run from anywhere - which is
// what lets the trampoline below stand in for the original entry.
const UInt8 kRenderSceneEntry[addr::kRenderSceneEntryLength] = {
	0x6A, 0xFF, 0x68, 0x63, 0xA1, 0x9A, 0x00,
};

// The original render function is __thiscall with one stack argument. There
// is no way to spell __thiscall on a free function pointer, so it is called
// as __fastcall with a dead second register: __fastcall passes the first two
// arguments in ecx and edx, pushes the rest, and has the callee clean up -
// which for (self, unused, one argument) is byte for byte the same call.
using RenderSceneFn = void(__fastcall*)(void* self, void* unusedEdx, void* renderedTexture);

RenderSceneFn g_original = nullptr;
ScenePassCallbacks g_callbacks;

// The renderer instance of the last world render, kept for the menu-world
// probe. kRenderScene is __thiscall, so calling it needs the object Oblivion
// calls it on - and the only way to that object from here is to remember it
// as it passes through. The pointer is the engine's scene renderer, which
// lives for the whole session; the precedent is the interface hook keeping
// the InterfaceManager for RunHudPassBetweenScenes the same way.
void* g_lastRendererSelf = nullptr;

// Whether the passes below are already running. Not reachable through the
// patched entry - both calls go through the trampoline - but a guard costs a
// comparison and turns "the engine surprised us" into a pass-through instead
// of unbounded recursion.
bool g_rendering = false;

// Engine-side scene graph reports still owed. Unconditional rather than
// gated on the probe setting: this is the reference the probe's own readings
// are read against, it costs a few log lines once per session, and a run that
// switched the probe on mid-session would otherwise have no reference at all.
UInt32 g_engineSideReportsLeft = 3;

// The engine render's own draw and setup counts, owed the same few times.
UInt32 g_engineCostReportsLeft = 3;

// The vertex pipeline setup of one moment, as a single number. Only its
// difference across a call is used, so summing the five is enough to answer
// "did the pipeline get set up at all" without pretending the sum means more.
UInt32 VertexSetupTotal(const StateCallCounts& calls) {
	return calls.transforms + calls.declarations + calls.fvfs + calls.vertexShaders +
	       calls.constantCalls;
}

// World renders, numbered, and the clock the probe sweep runs on.
//
// This trace exists because the interface hook cannot see its own absence.
// With the dual pass on, the HUD leaves the monitor and that hook reported
// nothing drawn - but a pass Oblivion never enters writes no line at all, so
// "drew nothing" and "was never called" were the same silence. This hook
// runs whatever the frame does, so it can tell them apart, and the first run
// of it did: the 2D pass is entered once per frame, on one thread, with the
// loading thread handle null. It is entered and draws nothing.
//
// The handle and the thread id stay in the line because they are what rules
// out the two explanations that would otherwise still be open - a cell still
// believed to be streaming in, and a render running where D3D9 must not be
// touched - and a run where either changed would be worth seeing. What the
// line is now for is the rung beside the draw count: which part of the dual
// pass costs the HUD its draws.
UInt32 g_sceneCall = 0;
// The dual pass's eye in flight (CurrentScenePassIndex): -1 outside both.
int g_passIndex = -1;

// The call clock's three buckets for the pass that just ended, marked like
// the bone lock: a span ending now, as long as the ticks inside the calls.
void MarkCallTicks(const perf::EventContext& context) {
	SetCallClock(false);
	UInt64 draws = 0;
	UInt64 constants = 0;
	UInt64 state = 0;
	TakeCallTicks(draws, constants, state);
	UInt64 shapes = 0;
	UInt32 shapeCalls = 0;
	TakeShapeRenderTicks(shapes, shapeCalls);
	UInt64 relight = 0;
	UInt32 relightCalls = 0;
	TakeRelightTicks(relight, relightCalls);
	const UInt64 cull = TakeCullTicks();
	if (draws == 0 && constants == 0 && state == 0 && shapes == 0 && cull == 0 && relight == 0) {
		return;
	}
	const UInt64 now = static_cast<UInt64>(ReadPerformanceCounter());
	perf::Profiler& profiler = perf::Profiler::Instance();
	profiler.Mark(perf::EventType::DrawCalls, now - draws, now, context);
	profiler.Mark(perf::EventType::VsConstantCalls, now - constants, now, context);
	profiler.Mark(perf::EventType::StateCalls, now - state, now, context);
	profiler.Mark(perf::EventType::ShapeRender, now - shapes, now, context);
	profiler.Mark(perf::EventType::CullCalls, now - cull, now, context);
	profiler.Mark(perf::EventType::Relight, now - relight, now, context);
}

bool& SinglePassFrame();

// What OBNG was asked at a scene call (HandOverEyes), for the path trace.
struct EyesAsked {
	UInt32 sceneCall = 0;
	UInt32 plan = 0;
	UInt32 answer = 0;
};

EyesAsked& LastEyesAsked() {
	static EyesAsked s_asked;
	return s_asked;
}

// The port a world render left behind (WorldPortScope), for the path trace.
struct PortLeft {
	UInt32 sceneCall = 0;
	EnginePort verdict = EnginePort::AsWritten;
};

PortLeft& LastPortLeft() {
	static PortLeft s_left;
	return s_left;
}

// The port after a world render OBVR set it for (ObngStereoLogic.h
// EnginePortAfter): kept for the trace; the engine's own port on a single-pass
// frame - its right eye a frame old or empty (spec A3) - said, 12 lines.
void NoteEnginePort(const CameraPort& after, const CameraPort& written) {
	PortLeft& left = LastPortLeft();
	left.sceneCall = g_sceneCall;
	left.verdict = EnginePortAfter(after, written);
	static UInt32 s_linesLeft = 12;
	if (left.verdict == EnginePort::OwnPort && SinglePassFrame() && s_linesLeft > 0) {
		--s_linesLeft;
		OBVR_LOG("Single-pass stereo: the engine wrote a port of its own during the render at scene call %u (%.3f %.3f "
		         "%.3f %.3f; a target texture of another size than the frame, single-pass-stereo-spec A3) - OBNG's "
		         "right eye was drawn into a half the world did not fill: that eye is a frame old or empty",
		         g_sceneCall, static_cast<double>(after.left), static_cast<double>(after.right),
		         static_cast<double>(after.top), static_cast<double>(after.bottom));
	}
}

// [Debug] StereoPathTrace=N: a line for each of the N world renders from a
// hand-script mark on - the path, OBNG's plan and answer, how the world was
// drawn into the eye's half, what the render left of the port - so a scenario
// that switches the path reads it render by render (SP-5 in
// docs/flicker-inventory.md). `how` is the render's branch as TraceFrame has
// it: "single pass through OBNG", "dual", "single" (one plain render, no
// second pass) or "texture pass".
void TracePath(const char* how) {
	static StereoPathTrace s_trace;
	const UInt32 renders = GetConfig().stereoPathTrace;
	if (!PathTraceThisRender(s_trace, test::HandScriptMarkedThisFrame(), renders)) {
		return;
	}
	const EyesAsked& eyes = LastEyesAsked();
	char obng[64] = "not asked";
	if (eyes.sceneCall == g_sceneCall) {
		std::snprintf(obng, sizeof(obng), "plan %u, the eyes %s (%u)", eyes.plan, ObngStereoResultName(eyes.answer),
		              eyes.answer);
	}
	char drawn[96] = "";
	DescribeDrawnWorld(drawn, sizeof(drawn));
	const PortLeft& port = LastPortLeft();
	OBVR_LOG("Stereo path at the mark \"%s\" +%u: scene call %u - %s; OBNG %s; the world drawn %s; the port after "
	         "the render %s",
	         test::HandScriptMarkName(), renders - s_trace.left - 1, g_sceneCall, how, obng, drawn,
	         port.sceneCall == g_sceneCall ? EnginePortName(port.verdict) : "not set by OBVR");
}

void TraceFrame(const char* how, UInt32 passesLastFrame, UInt32 drawsLastFrame) {
	TracePath(how);
	if (g_sceneCall <= 150 || g_sceneCall > 500 || g_sceneCall % 10 != 0) {
		return;
	}
	const UInt32 handle = *reinterpret_cast<const UInt32*>(addr::kLoadingThreadHandle);
	const UInt32 rung =
		g_callbacks.probeStage != nullptr ? g_callbacks.probeStage() : 0;
	OBVR_LOG("Scene call %u (%s, rung %u) on thread %u: after the previous one the 2D pass "
	         "ran %u time(s) and drew %u, loading thread handle=%08X",
	         g_sceneCall, how, rung, static_cast<UInt32>(GetCurrentThreadId()),
	         passesLastFrame, drawsLastFrame, handle);
}

// The two world renders of a dual frame, measured against each other, on a
// slow heartbeat. Kept as the heartbeat tools/perf-phases.py places its
// phases by, with the relight counts beside it (render/RelightClock.h).
//
// Slow because the question is not what one frame did. Both renders draw the
// same world, so they are meant to draw the same number of primitives, and a
// difference is geometry the second render decided it did not need - which is
// what a right eye missing bodies looks like from here. Equal counts move the
// fault out of the render and into what happens to the picture afterwards.
//
// The middle number is the moment between them, where the eye copy is taken
// and the 2D layer is captured. It is in the line because that moment sets
// device state the second render then inherits, so a fault that only ever
// appears in the second eye has to be read next to it.
void TracePassDraws(UInt32 entry, UInt32 afterFirst, UInt32 afterBetween, UInt32 afterSecond) {
	WatchWorldDraws(afterFirst - entry, g_sceneCall, "dual, the first eye");
	if (g_sceneCall % 120 != 0) {
		return;
	}
	OBVR_LOG("Dual draws at scene call %u: first pass %u, between the passes %u, second "
	         "pass %u",
	         g_sceneCall, afterFirst - entry, afterBetween - afterFirst,
	         afterSecond - afterBetween);
	// The relights beside the draws (render/RelightClock.h): a second pass
	// that relights as much as the first pays the crowd's list walks twice.
	UInt32 relitFirst = 0;
	UInt32 relitSecond = 0;
	UInt32 relitOutside = 0;
	TakeRelightCounts(relitFirst, relitSecond, relitOutside);
	OBVR_LOG("Relight at scene call %u: the engine relit %u geometries in the first pass, %u in the "
	         "second, %u outside the passes (the last 120 scene calls)",
	         g_sceneCall, relitFirst, relitSecond, relitOutside);
}

// Stands where the entry of kRenderScene used to be, with the same calling
// convention. See the type alias above for why __fastcall.
// Before a world render: the camera hook's last word (its callback), and with
// [Render] SinglePassStereo OBNG.dll's stereo interface bound and its plan
// logged when it changes (render/ObngStereo.h) - the single pass itself is
// not built yet, so the dual pass runs on.
// Single-pass stereo, step 3 (render/ObngStereoLogic.h DecideWorldPort): on a
// side-by-side frame the main camera's port is the left half for one world
// render, so the engine's own viewport is eye 0's, and the engine's port is
// given back after it. Anything but a world render, or a frame one eye wide,
// leaves the port alone.
class WorldPortScope {
public:
	explicit WorldPortScope(bool worldRender) {
		if (!worldRender) {
			return;
		}
		m_port = FrameIsSideBySide() ? game::MainCameraPort() : nullptr;
		if (m_port == nullptr) {
			NoteWorldDrawnWhole();  // a frame one eye wide: the world fills it
			return;
		}
		const CameraPort current{m_port[0], m_port[1], m_port[2], m_port[3]};
		const WorldPortAction action = DecideWorldPort(true, current);
		static WorldPortAction s_lastAction = WorldPortAction::LeaveAlone;
		static UInt32 s_linesLeft = 6;
		if (action != s_lastAction && s_linesLeft > 0) {
			--s_linesLeft;
			OBVR_LOG("Single-pass stereo: the world camera's port %.3f %.3f %.3f %.3f at scene call %u - %s",
			         static_cast<double>(current.left), static_cast<double>(current.right),
			         static_cast<double>(current.top), static_cast<double>(current.bottom), g_sceneCall,
			         WorldPortActionName(action));
		}
		s_lastAction = action;
		if (action != WorldPortAction::SetLeftHalf) {
			m_port = nullptr;
			NoteWorldDrawnWhole();
			return;
		}
		m_saved = current;
		// The left half, or on a single-pass frame the part of it the frame's
		// one scale decision draws into (DynamicResolutionLogic.h FrameLayoutFor).
		m_written = DynamicResolutionWorldPort();
		m_port[0] = m_written.left;
		m_port[1] = m_written.right;
		m_port[2] = m_written.top;
		m_port[3] = m_written.bottom;
	}
	~WorldPortScope() {
		if (m_port != nullptr) {
			NoteEnginePort(CameraPort{m_port[0], m_port[1], m_port[2], m_port[3]}, m_written);
			m_port[0] = m_saved.left;
			m_port[1] = m_saved.right;
			m_port[2] = m_saved.top;
			m_port[3] = m_saved.bottom;
		}
	}
	WorldPortScope(const WorldPortScope&) = delete;
	WorldPortScope& operator=(const WorldPortScope&) = delete;

private:
	float* m_port = nullptr;
	CameraPort m_saved{};
	CameraPort m_written{};
};

// The engine's render, inside the port's scope when it is a world render.
void RenderThroughPort(void* self, void* unusedEdx, void* renderedTexture) {
	const WorldPortScope port(renderedTexture == nullptr);
	g_original(self, unusedEdx, renderedTexture);
}

// Step 4: whether this world frame is drawn once through OBNG's stereo
// draw, and if so the eye data handed over (ObngStereoLogic.h). On ok the
// eyes stay set until ClearEyes after the render.
bool& SinglePassFrame() {
	static bool s_singlePassFrame = false;
	return s_singlePassFrame;
}

// The scene call whose single-pass render kept its bone rows for the mirror's
// render (render/MirrorGlassPass.cpp), and whether the mirror's render runs.
UInt32& SinglePassBonesKept() {
	static UInt32 s_call = 0;
	return s_call;
}

bool& MirrorRendering() {
	static bool s_mirror = false;
	return s_mirror;
}

bool HandOverEyes() {
	if (!GetConfig().singlePassStereo || g_callbacks.secondEyeOffset == nullptr) {
		return false;
	}
	ObngStereoState state;
	state.enabled = true;
	state.bound = BindObngStereo();
	state.plan = state.bound ? ObngPlan() : 0;
	state.sideBySide = FrameIsSideBySide();
	state.firstIsLeft = !GetConfig().swapEyeOrder;
	if (!WorthSettingEyes(state)) {
		return false;
	}
	float offset[3] = {0.0f, 0.0f, 0.0f};
	g_callbacks.secondEyeOffset(offset);
	UInt32 frameWidth = 0;
	UInt32 frameHeight = 0;
	WasDeviceCreated(frameWidth, frameHeight);
	const UInt32 answer = ObngSetEyes(DynamicResolutionEyes(frameWidth, frameHeight, offset));
	LastEyesAsked() = EyesAsked{g_sceneCall, state.plan, answer};
	state.eyesTaken = answer == 0;
	static UInt32 s_lastAnswer = 0xFFFFFFFEu;
	static UInt32 s_set = 0;
	static UInt32 s_refused = 0;
	++(state.eyesTaken ? s_set : s_refused);
	if (answer != s_lastAnswer || (s_set + s_refused) % 3000 == 0) {
		s_lastAnswer = answer;
		OBVR_LOG("Single-pass stereo: OBNG took the eyes %s (%u) at scene call %u - offset %.3f %.3f %.3f, "
		         "eye 1 at x %u; %u set, %u refused so far - %s, the world into %s",
		         ObngStereoResultName(answer), answer, g_sceneCall, static_cast<double>(offset[0]),
		         static_cast<double>(offset[1]), static_cast<double>(offset[2]), frameWidth / 2, s_set,
		         s_refused, StereoPathName(StereoPathFor(state)),
		         WorldRouteName(*reinterpret_cast<const UInt8*>(game::kImageSpaceEffectsByte) != 0,
		                        *reinterpret_cast<const UInt32*>(game::kEffectiveSampleCount)));
	}
	if (!state.eyesTaken) {
		ObngClearEyes();
	}
	return StereoPathFor(state) == StereoPath::SinglePass;
}

// One world render for both eyes: OBNG draws every partition again for eye 1
// into the right half. No second render, no camera shift, no culling replay,
// no bone rebase; betweenPasses and afterSecondPass still capture the eyes
// and draw the 2D layer (IsSinglePassFrame keeps the camera where it is).
void RenderSinglePassFrame(void* self, void* unusedEdx, void* renderedTexture, UInt32 passesLastFrame,
                           UInt32 drawsLastFrame) {
	g_rendering = true;
	SinglePassFrame() = true;
	SetWaterStereoPass(WaterStereoPass::Single);
	// While the mirror's page is up its render replaces this render's bone rows
	// rebased onto its own camera, as the dual pass's second eye does: they are
	// recorded here (the recording changes no upload).
	const bool keepBones = MirrorWantsBones();
	if (keepBones) {
		SetBonePassMode(BonePassMode::Capture);
	}
	perf::EventContext context{};
	context.sceneId = g_sceneCall;
	context.passIndex = 0;
	{
		perf::Profiler::Instance().GpuBegin(perf::EventType::ScenePass, context, GetGameDevice());
		perf::Profiler::ScopedSpan scene(perf::Profiler::Instance(), perf::EventType::ScenePass, context);
		PrepareWorldViewport("the single pass's render");
		SetCallClock(perf::Profiler::Instance().IsCapturing() && GetConfig().performance.callClock);
		NoteRenderThread();
		const UInt32 drawsBefore = TotalDrawCount();
		RenderThroughPort(self, unusedEdx, renderedTexture);
		WatchWorldDraws(TotalDrawCount() - drawsBefore, g_sceneCall, "single pass through OBNG");
		perf::Profiler::Instance().GpuEnd();
	}
	if (keepBones) {
		SetBonePassMode(BonePassMode::Off);
		SinglePassBonesKept() = g_sceneCall;
	}
	ObngClearEyes();
	MarkCallTicks(context);
	g_callbacks.betweenPasses();
	g_callbacks.afterSecondPass();
	if (g_callbacks.afterWorldRender != nullptr) {
		g_callbacks.afterWorldRender();
	}
	SinglePassFrame() = false;
	g_rendering = false;
	TraceFrame("single pass through OBNG", passesLastFrame, drawsLastFrame);
}

void BeforeWorldRender() {
	if (g_callbacks.beforeFirstPass != nullptr) {
		g_callbacks.beforeFirstPass();
	}
	if (!GetConfig().singlePassStereo || !BindObngStereo()) {
		return;
	}
	static UInt32 s_lastPlan = 0xFFFFFFFFu;
	const UInt32 plan = ObngPlan();
	if (plan != s_lastPlan) {
		s_lastPlan = plan;
		OBVR_LOG("Single-pass stereo: OBNG's plan %u (0 the route off, 1 one eye, 2 draw twice) - %s",
		         plan, plan == kObngPlanDrawTwice ? "one pass when the eyes are taken" : "the dual pass");
	}
}

void __fastcall HookedRenderScene(void* self, void* unusedEdx, void* renderedTexture) {
	++g_sceneCall;
	g_lastRendererSelf = self;

	// The last moment anything can still change what gets drawn, and the only
	// one late enough for the player's own bones - the engine's animation step
	// runs after the camera hook and overwrites anything set there.
	//
	// Only on a real world render. renderedTexture non-null is the engine
	// drawing into something of its own, and the player is not in those.
	if (renderedTexture == nullptr) {
		BeforeWorldRender();
	}

	// The reading that makes the probe's readings mean something: the same
	// fields, at the one moment the render provably draws the whole world.
	// Everything the probe records is taken from Present, where the identical
	// call comes back empty even on a world frame - so without this side of
	// the comparison there is nothing to subtract, and a field that looks
	// wrong in Present might have looked exactly the same here.
	if (g_engineSideReportsLeft > 0 && renderedTexture == nullptr) {
		--g_engineSideReportsLeft;
		ProbeSceneGraph(g_sceneCall, "inside the engine's render (it draws here)");
	}

	// Taken before the render, so they count the 2D passes that followed the
	// previous world render - the frame that has finished, rather than the
	// one about to be drawn. Always taken, window or not, so the counts never
	// carry over from frames nobody is looking at.
	UInt32 passesLastFrame = 0;
	UInt32 drawsLastFrame = 0;
	TakeInterfaceStats(passesLastFrame, drawsLastFrame);

	// Only the ordinary world pass is drawn twice. A non-null argument is a
	// menu wanting the world in a texture or the save game screenshot, and
	// those want exactly what they asked for.
	if (g_rendering || renderedTexture != nullptr || g_callbacks.wantsSecondPass == nullptr ||
	    !g_callbacks.wantsSecondPass()) {
		// What the engine's own render costs, in the same two numbers the
		// probe reports. Without them the probe's "343 setup calls, no draws"
		// has nothing to be large or small against - and the difference
		// between "the walk found nothing and 343 is fixed overhead" and "the
		// walk found everything and the draws went missing" is the whole
		// remaining question. Same budget as the scene graph report beside
		// it, and only for the ordinary pass.
		const bool measureThisOne = g_engineCostReportsLeft > 0 && renderedTexture == nullptr;
		const UInt32 drawsBefore = measureThisOne ? TotalDrawCount() : 0;
		const UInt32 setupBefore = measureThisOne ? VertexSetupTotal(TotalStateCalls()) : 0;

		SetWaterStereoPass(WaterStereoPass::Single);
		perf::EventContext context{};
		context.sceneId = g_sceneCall;
		context.passIndex = 0;
		{
			perf::Profiler::Instance().GpuBegin(perf::EventType::ScenePass, context,
			                                   GetGameDevice());
			perf::Profiler::ScopedSpan scene(perf::Profiler::Instance(),
			                                  perf::EventType::ScenePass, context);
			SetCallClock(perf::Profiler::Instance().IsCapturing() && GetConfig().performance.callClock);
			NoteRenderThread();
			RenderThroughPort(self, unusedEdx, renderedTexture);
			perf::Profiler::Instance().GpuEnd();
		}
		{
			MarkCallTicks(context);
			const UInt64 locked = TakeBoneLockTicks();
			if (locked != 0) {
				const UInt64 now = static_cast<UInt64>(ReadPerformanceCounter());
				perf::Profiler::Instance().Mark(perf::EventType::BoneLock, now - locked, now, context);
			}
		}

		if (measureThisOne) {
			--g_engineCostReportsLeft;
			OBVR_LOG("Scene render cost: the engine's own render made %u draw call(s) with "
			         "%u vertex setup call(s) (scene call %u)",
			         TotalDrawCount() - drawsBefore,
			         VertexSetupTotal(TotalStateCalls()) - setupBefore, g_sceneCall);
		}

		if (renderedTexture == nullptr && g_callbacks.afterWorldRender != nullptr) {
			g_callbacks.afterWorldRender();
		}
		TraceFrame(renderedTexture != nullptr ? "texture pass" : "single", passesLastFrame,
		           drawsLastFrame);
		return;
	}

	if (HandOverEyes()) {
		return RenderSinglePassFrame(self, unusedEdx, renderedTexture, passesLastFrame, drawsLastFrame);
	}
	g_rendering = true;

	// What each half of the frame drew. The two renders are the same world from
	// two places, so they are meant to be the same count, to within the handful
	// of objects that fall out of one eye's frustum and not the other - which
	// rules out the explanations where one render draws less. Kept because that
	// has to stay true, and a run where it stops would be the most interesting.
	const UInt32 drawsAtEntry = TotalDrawCount();
	const StateCallCounts stateAtEntry = TotalStateCalls();

	// First eye. The camera hook already moved the camera there. The bone
	// lock records this render's palettes.
	SetWaterStereoPass(WaterStereoPass::First);
	SetBonePassMode(BonePassMode::Capture);
	BeginLeafAudit(false);
	BeginCullingCapture();
	perf::EventContext firstContext{};
	firstContext.sceneId = g_sceneCall;
	firstContext.passIndex = 0;
	g_passIndex = 0;
	{
		perf::Profiler::Instance().GpuBegin(perf::EventType::ScenePass, firstContext,
		                                   GetGameDevice());
		perf::Profiler::ScopedSpan firstScene(perf::Profiler::Instance(),
		                                      perf::EventType::ScenePass, firstContext);
		PrepareWorldViewport("the first eye's render");
		SetCallClock(perf::Profiler::Instance().IsCapturing() && GetConfig().performance.callClock);
		NoteRenderThread();
		RenderThroughPort(self, unusedEdx, renderedTexture);
		perf::Profiler::Instance().GpuEnd();
	}
	{
		MarkCallTicks(firstContext);
		const UInt64 locked = TakeBoneLockTicks();
		if (locked != 0) {
			const UInt64 now = static_cast<UInt64>(ReadPerformanceCounter());
			perf::Profiler::Instance().Mark(perf::EventType::BoneLock, now - locked, now, firstContext);
	}
	}
	PauseCullingCapture();
	SetBonePassMode(BonePassMode::Off);
	const UInt32 drawsAfterFirst = TotalDrawCount();
	const StateCallCounts stateAfterFirst = TotalStateCalls();

	// The same reading the single-pass branch takes, because whichever branch
	// a run happens to take is not the run's subject - the first pass of a
	// dual frame is the identical engine call, and the probe's numbers need
	// something to be compared against either way.
	if (g_engineCostReportsLeft > 0) {
		--g_engineCostReportsLeft;
		OBVR_LOG("Scene render cost: the engine's own render made %u draw call(s) with %u "
		         "vertex setup call(s) (scene call %u, first pass of a dual frame)",
		         drawsAfterFirst - drawsAtEntry,
		         VertexSetupTotal(stateAfterFirst) - VertexSetupTotal(stateAtEntry), g_sceneCall);
	}

	g_callbacks.betweenPasses();
	const UInt32 drawsAfterBetween = TotalDrawCount();

	// Second eye, from a camera one interpupillary distance over. The bone
	// lock judges this render's palettes against the first render's: the
	// palettes are camera-relative, correct rows differ by exactly the eye
	// baseline and pass through, and only the instance mixups - the
	// collapse - get the first render's row back, rebased into this eye.
	// (The stereo headset exposed what the monitor could not: the earlier
	// blanket replay froze every skinned body at the first eye's position.)
	//
	// The frame clock is zeroed across this render: every time-driven
	// update inside the walk - animation controllers, the NPC head-aim
	// that hair and helmets hang from - advances by the frame delta, and
	// a second render advancing them again is a frame that plays twice.
	// A delta of zero makes the second walk draw without moving anything.
	// (A microsecond instead of zero was tried, to let time-gated rebuilds
	// see the second eye's camera; it made the head-part offset worse and
	// added a vertical component, so zero stands.) Touched only when the
	// value reads like a frame delta at all; a wrong address would read
	// garbage, and garbage is left alone.
	float* const frameSeconds =
		reinterpret_cast<float*>(addr::kFrameSecondsAddress);
	const float savedFrameSeconds = *frameSeconds;
	const bool clockPlausible = savedFrameSeconds >= 0.0f && savedFrameSeconds < 1.0f;
	static bool s_clockReported = false;
	if (!s_clockReported) {
		s_clockReported = true;
		OBVR_LOG("Dual clock: frame delta reads %.5f s - %s for the second render",
		         savedFrameSeconds,
		         clockPlausible ? "zeroed" : "left alone (implausible)");
	}
	if (clockPlausible) {
		*frameSeconds = 0.0f;
	}
	SetWaterStereoPass(WaterStereoPass::Second);
	SetBonePassMode(BonePassMode::Replace);
	BeginLeafAudit(true);
	BeginCullingReplay();
	perf::EventContext secondContext{};
	secondContext.sceneId = g_sceneCall;
	secondContext.passIndex = 1;
	g_passIndex = 1;
	{
		perf::Profiler::Instance().GpuBegin(perf::EventType::ScenePass, secondContext,
		                                   GetGameDevice());
		perf::Profiler::ScopedSpan secondScene(perf::Profiler::Instance(),
		                                       perf::EventType::ScenePass, secondContext);
		PrepareWorldViewport("the second eye's render");
		SetCallClock(perf::Profiler::Instance().IsCapturing() && GetConfig().performance.callClock);
		NoteRenderThread();
		RenderThroughPort(self, unusedEdx, renderedTexture);
		perf::Profiler::Instance().GpuEnd();
	}
	{
		MarkCallTicks(secondContext);
		const UInt64 locked = TakeBoneLockTicks();
		if (locked != 0) {
			const UInt64 now = static_cast<UInt64>(ReadPerformanceCounter());
			perf::Profiler::Instance().Mark(perf::EventType::BoneLock, now - locked, now, secondContext);
	}
	}
	g_passIndex = -1;
	SetBonePassMode(BonePassMode::Off);
	EndCullingSync(g_sceneCall);
	EndLeafAudit(g_sceneCall);
	if (clockPlausible) {
		*frameSeconds = savedFrameSeconds;
	}
	const UInt32 drawsAfterSecond = TotalDrawCount();

	SetWaterStereoPass(WaterStereoPass::Single);
	g_callbacks.afterSecondPass();
	if (g_callbacks.afterWorldRender != nullptr) {
		g_callbacks.afterWorldRender();
	}

	g_rendering = false;
	TracePassDraws(drawsAtEntry, drawsAfterFirst, drawsAfterBetween, drawsAfterSecond);
	TraceFrame("dual", passesLastFrame, drawsLastFrame);
}

}  // namespace

bool InstallSceneRenderHook(const ScenePassCallbacks& callbacks) {
	if (g_original != nullptr) {
		return true;
	}
	if (callbacks.wantsSecondPass == nullptr || callbacks.betweenPasses == nullptr ||
	    callbacks.afterSecondPass == nullptr) {
		return false;
	}

	// The dual render remains usable if this refuses (for example because a
	// different executable owns the entry), but sharing the visible set is the
	// fix for skinned bodies that straddle one eye's frustum. The culling hook
	// is pass-through outside the capture/replay bracket below.
	InstallCullingHook();
	InstallLeafFacingHook();
	InstallWaterReflectionHook();
	InstallShadowShareHook();

	// Check first, patch second - the same contract as the camera hook. A
	// mismatch means a different game version or another mod's detour already
	// sitting there, and in either case patching would shred a function the
	// game calls every frame.
	if (!mem::Verify(addr::kRenderScene, kRenderSceneEntry, sizeof(kRenderSceneEntry))) {
		OBVR_LOG("Render: bytes at %08X differ, the scene render will not be hooked",
		         addr::kRenderScene);
		mem::ReportForeignCode("Render", addr::kRenderScene);
		return false;
	}

	constexpr UInt32 kTrampolineCapacity = 16;
	auto* trampoline = static_cast<UInt8*>(mem::AllocExecutable(kTrampolineCapacity));
	if (trampoline == nullptr) {
		OBVR_LOG("Render: no executable memory for the scene render trampoline");
		return false;
	}

	const UInt32 trampolineAddress = reinterpret_cast<UInt32>(trampoline);
	const UInt32 trampolineSize = mem::BuildEntryTrampoline(
		trampoline, kTrampolineCapacity, trampolineAddress, addr::kRenderScene,
		kRenderSceneEntry, sizeof(kRenderSceneEntry));
	if (trampolineSize == 0) {
		OBVR_LOG("Render: the scene render trampoline does not fit");
		return false;
	}

	UInt8 patch[sizeof(kRenderSceneEntry)];
	const UInt32 patchSize = mem::BuildEntryPatch(
		patch, sizeof(patch), addr::kRenderScene,
		reinterpret_cast<UInt32>(&HookedRenderScene), sizeof(kRenderSceneEntry));
	if (patchSize != sizeof(patch)) {
		OBVR_LOG("Render: the scene render patch has unexpected length %u", patchSize);
		return false;
	}

	// The callbacks and the way back in have to exist before the patch does:
	// the game may be mid-frame on another thread's timeline, and the first
	// call through the patched entry can arrive before SafeWrite returns.
	g_callbacks = callbacks;
	g_original = reinterpret_cast<RenderSceneFn>(trampoline);

	if (!mem::SafeWrite(addr::kRenderScene, patch, patchSize)) {
		g_original = nullptr;
		OBVR_LOG("Render: SafeWrite to %08X failed, the scene render is not hooked",
		         addr::kRenderScene);
		return false;
	}

	OBVR_LOG("Render: the scene render is hooked at %08X, trampoline at %08X - the world "
	         "can now be drawn twice per frame",
	         addr::kRenderScene, trampolineAddress);
	return true;
}

bool IsSceneRenderHooked() { return g_original != nullptr; }

int CurrentScenePassIndex() {
	return g_passIndex;
}

UInt32 CurrentSceneCall() { return g_sceneCall; }

bool IsSinglePassFrame() {
	return SinglePassFrame();
}

bool SceneRenderRunning() { return g_rendering; }

const char* MenuWorldProbeRefusal() {
	if (g_original == nullptr) {
		return "the scene render is not hooked";
	}
	if (g_lastRendererSelf == nullptr) {
		return "no world render has been seen yet, so there is no renderer to call";
	}
	if (g_rendering) {
		return "a render is already running";
	}
	return "no reason - it ran";
}

bool RunMenuWorldProbe(UInt32& drawsOut, UInt32& vertexSetupOut) {
	drawsOut = 0;
	vertexSetupOut = 0;
	if (g_original == nullptr || g_lastRendererSelf == nullptr || g_rendering) {
		return false;
	}

	// Guarded like the dual pass: if the render somehow reaches the patched
	// entry again, it passes through instead of recursing.
	g_rendering = true;

	// The clock is zeroed exactly as it is for the second pass of a dual
	// frame, and for the same reason: every time-driven update inside the
	// walk advances by the frame delta, and a render the engine did not
	// schedule must not advance the world it is only meant to look at. On a
	// paused menu the delta is likely stale anyway - stale is precisely what
	// must not be replayed.
	float* const frameSeconds = reinterpret_cast<float*>(addr::kFrameSecondsAddress);
	const float savedFrameSeconds = *frameSeconds;
	const bool clockPlausible = savedFrameSeconds >= 0.0f && savedFrameSeconds < 1.0f;
	if (clockPlausible) {
		*frameSeconds = 0.0f;
	}

	// Through the trampoline, not the patched entry: no second pass, no
	// callbacks, no scene-call tick - this render is a measurement, not a
	// frame. A null texture argument is the ordinary world render.
	const UInt32 before = TotalDrawCount();
	const UInt32 setupBefore = VertexSetupTotal(TotalStateCalls());
	g_original(g_lastRendererSelf, nullptr, nullptr);
	drawsOut = TotalDrawCount() - before;
	vertexSetupOut = VertexSetupTotal(TotalStateCalls()) - setupBefore;

	if (clockPlausible) {
		*frameSeconds = savedFrameSeconds;
	}
	g_rendering = false;
	return true;
}

bool RunMirrorWorldRender(UInt32& drawsOut) {
	drawsOut = 0;
	if (g_original == nullptr || g_lastRendererSelf == nullptr || MirrorRendering()) {
		return false;
	}
	// Inside the frame's own world render (afterWorldRender), so the guard is
	// already up; kept up either way, so the patched entry would pass through.
	const bool wasRendering = g_rendering;
	g_rendering = true;
	MirrorRendering() = true;
	// The frame clock zeroed, as for the second eye: the mirror's walk must
	// not advance anything the eyes' walk already advanced this frame.
	float* const frameSeconds = reinterpret_cast<float*>(addr::kFrameSecondsAddress);
	const float savedFrameSeconds = *frameSeconds;
	const bool clockPlausible = savedFrameSeconds >= 0.0f && savedFrameSeconds < 1.0f;
	if (clockPlausible) {
		*frameSeconds = 0.0f;
	}
	// Through the trampoline: no OBVR callbacks, no scene-call tick - the
	// mirror's render belongs to the frame's scene call. The null argument is
	// the ordinary world render, the route the eyes took.
	const UInt32 before = TotalDrawCount();
	g_original(g_lastRendererSelf, nullptr, nullptr);
	drawsOut = TotalDrawCount() - before;
	if (clockPlausible) {
		*frameSeconds = savedFrameSeconds;
	}
	MirrorRendering() = false;
	g_rendering = wasRendering;
	return true;
}

bool MirrorRenderRunning() { return MirrorRendering(); }

bool BonesKeptThisFrame() {
	// Inside a frame's world render: a dual frame's first pass always records
	// (HookedRenderScene), a single-pass frame when the mirror asked. Outside
	// one (the plain path's afterWorldRender) nothing was recorded.
	return g_rendering && (!SinglePassFrame() || SinglePassBonesKept() == g_sceneCall);
}

}  // namespace obvr::render
