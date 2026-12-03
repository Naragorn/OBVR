#include "render/WaterReflectionHook.h"
#include "camera/CameraHook.h"
#include "core/AddressSpace.h"
#include "core/Config.h"
#include "core/EntryDetour.h"
#include "core/Log.h"
#include "core/Rotation.h"
#include "core/MathFns.h"
#include "core/Memory.h"
#include "game/GameAddresses.h"
#include "game/GameTypes.h"
#include "game/GameCamera.h"
#include "render/GameDevice.h"
#include "render/WaterReprojection.h"
#include "render/InterfaceRenderHook.h"
#include "render/SceneRenderHook.h"
#include "render/WaterReflection.h"
#include "render/WaterReflectionMap.h"
#include "render/WaterReflectionStandIn.h"
#include "test/WaterVRTestRuntime.h"

namespace obvr::render {
namespace {

const UInt8 kEntry[addr::kWaterRenderReflectionsEntryLength] = {
	0x55,0x8B,0xEC,0x83,0xE4,0xF0,0x6A,0xFF,
};
using RenderFn = void(__fastcall*)(void*, void*, NiAVObject*, void*);
RenderFn g_original = nullptr;
bool g_reuseReported = false;
bool g_captureReported = false;
bool g_managerStateKnown = false;
UInt32 g_lastManagerResource0 = 0;
UInt32 g_lastManagerResource1 = 0;
bool g_reflectionsOptionKnown = false;
bool g_lastReflectionsOption = false;
void* g_keptManagerResource = nullptr;
// The reflection map's size as the engine then makes it, said once from the
// first capture (the target probe of the VR replay, run once for the
// reading): the proof that [Render] WaterReflectionMapSize reached the map.
bool& TargetSizeLogged() {
	static bool logged = false;
	return logged;
}

// [Render] WaterReflectionMapSize: the immediate at the map's creation site
// replaced before the map is made (render/WaterReflectionMap.h). Once, at
// the hook's install.
void InstallWaterReflectionMapSize(UInt32 wanted) {
	const UInt8 opcode = *reinterpret_cast<const UInt8*>(addr::kWaterReflectionMapSizePush);
	if (opcode != 0x68) {
		OBVR_LOG("Water reflection map: the creation site at %08X is not a push (opcode %02X) - "
		         "the engine's own size stays",
		         addr::kWaterReflectionMapSizePush, opcode);
		return;
	}
	const UInt32 immediate = *reinterpret_cast<const UInt32*>(addr::kWaterReflectionMapSizeImmediate);
	const WaterReflectionMapDecision decision = DecideWaterReflectionMapPatch(wanted, immediate);
	switch (decision.action) {
	case WaterReflectionMapAction::Keep:
		OBVR_LOG("Water reflection map: %u x %u texels, the engine's own (WaterReflectionMapSize %u: %s)",
		         immediate, immediate, wanted, decision.reason);
		return;
	case WaterReflectionMapAction::Refused:
		OBVR_LOG("Water reflection map: WaterReflectionMapSize %u refused - %s; the site holds %u",
		         wanted, decision.reason, immediate);
		return;
	case WaterReflectionMapAction::Patch:
		break;
	}
	const UInt32 size = decision.size;
	if (!mem::SafeWrite(addr::kWaterReflectionMapSizeImmediate, &size, sizeof(size))) {
		OBVR_LOG("Water reflection map: the immediate at %08X could not be written - the engine's %u stays",
		         addr::kWaterReflectionMapSizeImmediate, immediate);
		return;
	}
	OBVR_LOG("Water reflection map: %u x %u texels asked for at %08X (the engine's own is %u x %u; "
	         "WaterReflectionMapSize %u)",
	         size, size, addr::kWaterReflectionMapSizeImmediate, immediate, immediate, wanted);
}

// The heading of a camera rotation, degrees: its forward is the second
// column (x right, y ahead), as the camera hook reads it.
float HeadingDegrees(const NiMatrix33& rot) {
	return math::Atan2(rot.data[0][1], rot.data[1][1]) * math::kRadiansToDegrees;
}

// Debug.WaterCaptureTrace: the headings the capture rendered with, against
// the engine camera at the hook's entry and the live camera, every capture.
void TraceCapture(const NiTransform& entryWorld, const NiTransform& captureWorld) {
	NiTransform live{};
	const bool liveValid = camera::GetCurrentCameraWorldTransform(live);
	OBVR_LOG("Water capture trace: scene call %u - capture heading %.3f, entry camera %.3f, live camera %.3f (%s), position %.1f %.1f %.1f",
	         CurrentSceneCall(), static_cast<double>(HeadingDegrees(captureWorld.rot)),
	         static_cast<double>(HeadingDegrees(entryWorld.rot)),
	         static_cast<double>(liveValid ? HeadingDegrees(live.rot) : 0.0f), liveValid ? "read" : "unread",
	         captureWorld.pos.x, captureWorld.pos.y, captureWorld.pos.z);
}

void LogTargetSizeOnce();

// The bookkeeping after the capture rendered: the subpass over, the target
// probe closed (and the size said once), the render counted, the trace.
void AfterCapture(bool probeTarget, bool trace, const NiTransform& inputWorld,
                  const NiTransform& stableWorld) {
	SetWaterReflectionSubpass(false);
	if (probeTarget) {
		EndWaterReflectionTargetProbe();
		LogTargetSizeOnce();
	}
	NoteWaterReflectionRendered();
	test::ObserveWaterVRReflectionRendered();
	if (trace) TraceCapture(inputWorld, stableWorld);
}

void LogTargetSizeOnce() {
	if (TargetSizeLogged()) return;
	TargetSizeLogged() = true;
	WaterReflectionTargetSnapshot snapshot;
	if (GetWaterReflectionTargetSnapshot(snapshot)) {
		OBVR_LOG("Water reflection target: %u x %u texels (format %u, viewport %u,%u %ux%u, %u candidates)",
		         snapshot.width, snapshot.height, snapshot.format, snapshot.viewportX, snapshot.viewportY,
		         snapshot.viewportWidth, snapshot.viewportHeight, snapshot.candidates);
	} else {
		OBVR_LOG("Water reflection target: not seen in the first capture (%u candidates)",
		         snapshot.candidates);
	}
}

using NiPointerAssignFn = void(__thiscall*)(void**, void*);

void RecoverWaterManagerResource(void* self) {
	if (self == nullptr) return;
	auto* slot = reinterpret_cast<void**>(static_cast<UInt8*>(self) + 4);
	const bool enabled = *reinterpret_cast<const UInt8*>(addr::kUseWaterReflections) != 0;
	if (!g_reflectionsOptionKnown || enabled != g_lastReflectionsOption) {
		OBVR_LOG("Water manager lifecycle: bUseWaterReflections=%u", enabled);
		g_reflectionsOptionKnown = true;
		g_lastReflectionsOption = enabled;
	}
	const UInt32 current = reinterpret_cast<UInt32>(*slot);
	const UInt32 kept = reinterpret_cast<UInt32>(g_keptManagerResource);
	const WaterResourceAction action =
		ChooseWaterResourceAction(enabled, current, kept);
	auto assign = reinterpret_cast<NiPointerAssignFn>(addr::kNiPointerAssign);
	if (action == WaterResourceAction::Remember) {
		assign(&g_keptManagerResource, *slot);
		OBVR_LOG("Water manager lifecycle: retained reflection resource %08X", current);
	} else if (action == WaterResourceAction::Restore) {
		assign(slot, g_keptManagerResource);
		OBVR_LOG("Water manager lifecycle: restored reflection resource %08X after Off -> On",
		         kept);
	}
}

// The capture's scales, logged once and again whenever they change (the
// margin hot reloaded, the headset's frustum arriving).
float g_lastScaleHorizontal = 0.0f;
float g_lastScaleVertical = 0.0f;
bool g_lastScalesFromEyes = false;
bool g_scalesLogged = false;

void LogCaptureScales(const WaterCaptureScales& scales, const game::NiFrustum& base,
                      bool eyesKnown, float eyeWidth, float eyeHeight, float margin) {
	if (g_scalesLogged && scales.horizontal == g_lastScaleHorizontal &&
	    scales.vertical == g_lastScaleVertical && scales.fromEyes == g_lastScalesFromEyes) {
		return;
	}
	g_scalesLogged = true;
	g_lastScaleHorizontal = scales.horizontal;
	g_lastScaleVertical = scales.vertical;
	g_lastScalesFromEyes = scales.fromEyes;
	if (scales.fromEyes) {
		const float baseWidth = -base.l > base.r ? -base.l : base.r;
		const float baseHeight = base.t > -base.b ? base.t : -base.b;
		OBVR_LOG("Water capture: the eyes look out to tangents %.3f across and %.3f up, the capture's base frustum to %.3f and %.3f, so the capture is scaled %.3f x %.3f (margin %.2f; a fixed 3 x 1.5 before 2026-10-21)",
		         static_cast<double>(eyeWidth), static_cast<double>(eyeHeight),
		         static_cast<double>(baseWidth), static_cast<double>(baseHeight),
		         static_cast<double>(scales.horizontal), static_cast<double>(scales.vertical),
		         static_cast<double>(margin));
	} else {
		OBVR_LOG("Water capture: the eyes' frustum is not known (%s) - the capture keeps the fixed 3 x 1.5",
		         eyesKnown ? "unusable numbers" : "no headset frustum");
	}
}

class RestoreCameraFrustum {
public:
	RestoreCameraFrustum(NiAVObject* camera, float horizontal, float vertical)
		: frustum_(reinterpret_cast<game::NiFrustum*>(
			reinterpret_cast<UInt8*>(camera) + game::kNiCameraFrustumOffset)),
		  original_(*frustum_) {
		active_ = ScaleWaterCaptureFrustum(*frustum_, horizontal, vertical);
		if (!active_) frustum_ = nullptr;
	}
	~RestoreCameraFrustum() {
		if (frustum_ != nullptr) *frustum_ = original_;
	}
	bool Active() const { return active_; }
private:
	game::NiFrustum* frustum_;
	game::NiFrustum original_;
	bool active_ = false;
};

class RestoreCameraTransforms {
public:
	explicit RestoreCameraTransforms(NiAVObject* camera, const NiTransform& local)
		: camera_(camera), originalLocal_(camera->localTransform) {
		camera_->localTransform = local;
		// The renderer reads the camera's derived world transform and frustum.
		// Updating both raw fields leaves that derived state describing the old eye.
		game::UpdateNodeTransforms(camera_);
	}
	~RestoreCameraTransforms() {
		camera_->localTransform = originalLocal_;
		game::UpdateNodeTransforms(camera_);
	}
private:
	NiAVObject* camera_;
	NiTransform originalLocal_;
};

// The manager's two resource slots, logged when they change.
void LogManagerResources(void* self) {
	const UInt32 managerResource0 = self != nullptr
		? *reinterpret_cast<const UInt32*>(self) : 0;
	const UInt32 managerResource1 = self != nullptr
		? *reinterpret_cast<const UInt32*>(static_cast<const UInt8*>(self) + 4) : 0;
	if (!g_managerStateKnown || managerResource0 != g_lastManagerResource0 ||
	    managerResource1 != g_lastManagerResource1) {
		OBVR_LOG("Water manager resources: self=%08X first=%08X second=%08X",
		         reinterpret_cast<UInt32>(self), managerResource0, managerResource1);
		g_managerStateKnown = true;
		g_lastManagerResource0 = managerResource0;
		g_lastManagerResource1 = managerResource1;
	}
}

// The first captures inside the mirror's render (docs/mirror-spec.md 15, 16):
// the engine's own reflection, from the camera it renders with. Four lines: the
// scene camera handed in (the mirror's, as the pass set it) and the manager's
// own camera after the render (slot +0x00, water-reflections.md) - its place
// and frustum, which 0x0070C190 copied from what it was handed: with the fix
// of 16 the scene camera's top and bottom mirrored.
void TraceMirrorWater(bool mirror, bool mirrored, void* self, const NiAVObject* camera) {
	static UInt32 linesLeft = 4;
	if (!mirror || linesLeft == 0 || camera == nullptr) {
		return;
	}
	--linesLeft;
	const auto frustumOf = [](const NiAVObject* c) {
		return *reinterpret_cast<const game::NiFrustum*>(reinterpret_cast<const UInt8*>(c) +
		                                                 game::kNiCameraFrustumOffset);
	};
	const game::NiFrustum in = frustumOf(camera);
	const UInt32 own = self != nullptr ? *static_cast<const UInt32*>(self) : 0;
	const NiAVObject* const water = mem::LooksLikeObjectAddress(own) ? reinterpret_cast<const NiAVObject*>(own) : nullptr;
	const game::NiFrustum out = water != nullptr ? frustumOf(water) : game::NiFrustum{};
	const NiPoint3 at = water != nullptr ? water->worldTransform.pos : NiPoint3{0.0f, 0.0f, 0.0f};
	OBVR_LOG("Water reflection in the mirror's render: the engine's own (no stable capture), handed the frustum %s - "
	         "the scene camera at %.1f %.1f %.1f, frustum %.3f %.3f %.3f %.3f; the water camera %s at %.1f %.1f %.1f, "
	         "frustum %.3f %.3f %.3f %.3f",
	         mirrored ? "with top and bottom mirrored" : "as it is (NOT mirrored)",
	         static_cast<double>(camera->worldTransform.pos.x), static_cast<double>(camera->worldTransform.pos.y),
	         static_cast<double>(camera->worldTransform.pos.z), static_cast<double>(in.l), static_cast<double>(in.r),
	         static_cast<double>(in.t), static_cast<double>(in.b), water != nullptr ? "read" : "NOT read",
	         static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z),
	         static_cast<double>(out.l), static_cast<double>(out.r), static_cast<double>(out.t),
	         static_cast<double>(out.b));
}

// The engine's own reflection, from the camera it is handed (no stable
// capture: the setting off, the capture not ready, or the mirror's render).
// In the mirror's render the camera's frustum is handed with its top and
// bottom mirrored and put back right after (EngineReflectionFrustumFor says
// why); the engine copies it into its reflection camera before anything is
// drawn (0x0070C190 at 0x0049C27A) and reads the passed camera's frustum for
// nothing else. The eyes' renders hand it as it is.
void RenderEngineReflection(void* self, void* edx, NiAVObject* camera, void* shadowScene, bool mirror,
                            UInt32 samples) {
	SetWaterCaptureProjectionScale(1.0f, 1.0f);
	SetWaterReflectionCapture(NiTransform{}, false);
	game::NiFrustum* const frustum =
		camera != nullptr ? reinterpret_cast<game::NiFrustum*>(reinterpret_cast<UInt8*>(camera) +
		                                                       game::kNiCameraFrustumOffset)
		                  : nullptr;
	game::NiFrustum handed{};
	const bool mirrored = frustum != nullptr && EngineReflectionFrustumFor(*frustum, mirror, handed);
	const game::NiFrustum own = frustum != nullptr ? *frustum : game::NiFrustum{};
	if (mirrored) {
		*frustum = handed;
	}
	{
		const WaterReflectionCaptureScope multisampled(samples);  // [Render] WaterReflectionSamples
		g_original(self, edx, camera, shadowScene);
	}
	if (mirrored) {
		*frustum = own;
	}
	TraceMirrorWater(mirror, mirrored, self, camera);
}

void __fastcall Hooked(void* self, void* edx, NiAVObject* camera, void* shadowScene) {
	RecoverWaterManagerResource(self);
	LogManagerResources(self);
	const Config& config = GetConfig();
	NiTransform playerLocal{}, stableWorld{}, captureLocal{};
	const bool cyclopean = UsesCyclopeanWaterCapture(config.waterReflectionMode);
	const bool playerTransformsValid = cyclopean && camera != nullptr &&
		camera::GetHeadIndependentWaterCameraTransforms(playerLocal, stableWorld);
	NiTransform captureParent{};
	captureParent.rot = NiMatrix33::Identity();
	captureParent.scale = 1.0f;
	if (camera != nullptr && camera->parent != nullptr)
		captureParent = camera->parent->worldTransform;
	const NiTransform renderWorld = WaterRenderCameraFromBody(stableWorld);
	const bool transformsValid = playerTransformsValid &&
		BuildWaterCameraLocalFromParent(captureParent, renderWorld, captureLocal);
	const bool mirror = MirrorRenderRunning();  // the engine's own reflection there (WaterReprojection.h)
	const bool stable = CanUseStableWaterCapture(
		config.stableWaterReflections, config.waterReflectionMode,
		WaterReprojectionReady(), camera != nullptr, transformsValid, mirror);
	if (!stable) {
		RenderEngineReflection(self, edx, camera, shadowScene, mirror, config.waterReflectionSamples);
		return;
	}
	const WaterStereoPass stereoPass = GetWaterStereoPass();
	if (test::SuppressWaterVRFirstEyeReflection(stereoPass == WaterStereoPass::First))
		return;
	if (!ShouldRenderWaterReflection(true, stereoPass,
	                                 WaterReflectionRenderedThisStereoPair())) {
		NoteWaterReflectionReused();
		if (!g_reuseReported) {
			g_reuseReported = true;
			OBVR_LOG("Water reflection: second eye reuses the first-eye original target");
		}
		return;
	}

	// Render exactly once into Oblivion's own reflection target. Only the
	// camera used by that nested scene is changed; its target, pixel shader,
	// samplers and wave path stay owned by the game. The main water vertex
	// shader receives this same camera's projective matrix through c13-c16.
	// The capture's width: the furthest either eye looks, times the margin
	// (WaterCaptureScalesFor) - the fixed 3 x 1.5 of before 2026-10-21 cost
	// two thirds of the reflection's resolution.
	const game::NiFrustum inputFrustum = *reinterpret_cast<const game::NiFrustum*>(
		reinterpret_cast<const UInt8*>(camera) + game::kNiCameraFrustumOffset);
	const NiTransform inputWorld = camera->worldTransform;
	float eyeWidth = 0.0f, eyeHeight = 0.0f;
	const bool eyesKnown = camera::GetHeadsetFrustumTangents(eyeWidth, eyeHeight);
	const WaterCaptureScales scales = WaterCaptureScalesFor(
		inputFrustum, eyesKnown, eyeWidth, eyeHeight, config.waterCaptureMargin);
	LogCaptureScales(scales, inputFrustum, eyesKnown, eyeWidth, eyeHeight, config.waterCaptureMargin);
	RestoreCameraFrustum frustum(camera, scales.horizontal, scales.vertical);
	const float horizontalScale = frustum.Active() ? scales.horizontal : 1.0f;
	const float verticalScale = frustum.Active() ? scales.vertical : 1.0f;
	SetWaterCaptureProjectionScale(horizontalScale, verticalScale);
	SetWaterReflectionCapture(stableWorld, true);
	SetWaterReflectionSubpass(true);
	// The VR replay probes the target at every capture; the first capture of
	// any session probes it once, for the size line.
	const bool probeTarget = test::WaterVRReplayActive() || !TargetSizeLogged();
	if (probeTarget) BeginWaterReflectionTargetProbe();
	{
		// The water renderer owns a separate camera node. Convert the desired
		// head-independent world pose through that node's actual parent rather
		// than assigning the player camera's unrelated local transform.
		RestoreCameraTransforms restore(camera, captureLocal);
		const WaterReflectionCaptureScope samples(config.waterReflectionSamples);
		g_original(self, edx, camera, shadowScene);
	}
	AfterCapture(probeTarget, config.waterCaptureTrace, inputWorld, stableWorld);
	if (!g_captureReported) {
		g_captureReported = true;
		NiTransform liveWorld{};
		const bool liveValid = camera::GetCurrentCameraWorldTransform(liveWorld);
		for (unsigned row = 0; row < 3; ++row) {
			OBVR_LOG("Water reflection axes: row=%u native=(%.9g,%.9g,%.9g) requested=(%.9g,%.9g,%.9g) bodyValid=%u body=(%.9g,%.9g,%.9g)",
				row, inputWorld.rot.data[row][0], inputWorld.rot.data[row][1], inputWorld.rot.data[row][2],
				stableWorld.rot.data[row][0], stableWorld.rot.data[row][1], stableWorld.rot.data[row][2],
				liveValid, liveWorld.rot.data[row][0], liveWorld.rot.data[row][1], liveWorld.rot.data[row][2]);
		}
		// Entry camera evidence only: the native routine may create another
		// camera internally. Do not treat this as its measured render matrix.
		OBVR_LOG("Water reflection entry: frustum l=%.9g r=%.9g t=%.9g b=%.9g n=%.9g f=%.9g ortho=%u scale=%.9g,%.9g",
			inputFrustum.l, inputFrustum.r, inputFrustum.t, inputFrustum.b,
			inputFrustum.n, inputFrustum.f, unsigned(inputFrustum.o),
			horizontalScale, verticalScale);
		OBVR_LOG("Water reflection entry: original position=%.9g,%.9g,%.9g requested=%.9g,%.9g,%.9g",
			inputWorld.pos.x, inputWorld.pos.y, inputWorld.pos.z,
			stableWorld.pos.x, stableWorld.pos.y, stableWorld.pos.z);
		OBVR_LOG("Water reflection: head-independent camera rendered into the original target");
	}
}

}  // namespace

void DumpWaterReflectionMapAtMark(const char* mark) {
	char path[160];
	std::snprintf(path, sizeof(path), "OBVR-WaterMap-%s.bmp", mark != nullptr ? mark : "now");
	OBVR_LOG("Water capture trace: the reflection map at the mark %s %s", mark != nullptr ? mark : "now",
	         DumpWaterReflectionTarget(GetGameDevice(), path, 1) ? "written" : "not written");
}

bool InstallWaterReflectionHook() {
	if (g_original != nullptr) {
		SetWaterReflectionHookReady(true);
		return true;
	}
	SetWaterReflectionHookReady(false);
	if (!mem::Verify(addr::kWaterRenderReflections, kEntry, sizeof(kEntry))) {
		OBVR_LOG("Water reflection: capture entry differs; reprojected mode falls back to vanilla");
		return false;
	}
	UInt8* trampoline = static_cast<UInt8*>(mem::AllocExecutable(16));
	if (trampoline == nullptr) return false;
	const UInt32 trampolineSize = mem::BuildEntryTrampoline(
		trampoline, 16, reinterpret_cast<UInt32>(trampoline),
		addr::kWaterRenderReflections, kEntry, sizeof(kEntry));
	UInt8 patch[sizeof(kEntry)]{};
	const UInt32 patchSize = mem::BuildEntryPatch(
		patch, sizeof(patch), addr::kWaterRenderReflections,
		reinterpret_cast<UInt32>(&Hooked), sizeof(kEntry));
	if (trampolineSize == 0 || patchSize != sizeof(patch)) return false;
	g_original = reinterpret_cast<RenderFn>(trampoline);
	if (!mem::SafeWrite(addr::kWaterRenderReflections, patch, sizeof(patch))) {
		g_original = nullptr;
		return false;
	}
	SetWaterReflectionHookReady(true);
	OBVR_LOG("Water reflection: original-target camera/projection hook installed");
	InstallWaterReflectionMapSize(GetConfig().waterReflectionMapSize);
	return true;
}

}  // namespace obvr::render
