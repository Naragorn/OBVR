// openvr_mock.dll: a stand-in for openvr_api.dll with no SteamVR and no
// headset behind it, for the harness (docs/hand-script-harness.md, "Without
// SteamVR"). OBVR loads it when [Debug] OpenVRLibrary names it, which the
// runner's --no-steamvr writes into the run's OBVR-test.ini.
//
// Only the glue is here: the exports openvr_api.dll has, and the five
// function tables in the layout OBVR declares them (vr/OpenVRTypes.h,
// vr/ControllerActions.h - the same headers, so the two cannot drift apart).
// What each call answers is decided in MockRuntime.h. An entry OBVR declares
// as a plain pointer stays null: OBVR does not call it.
//
// Which headset it stands in for - the Dream Air unless told otherwise - is
// read from the game's environment at every VR_InitInternal (MockRuntime.h,
// ConfiguredHeadset).
//
// The one thing done here and not there is waiting: WaitGetPoses holds the
// game to the headset's rate as the compositor does. Its beats are the
// moments the poses are handed out; the vsync each belongs to is the
// headset's running start later (MockRuntime.h, Headset::runningStartMs).
// With OBVR_MOCK_MOTION or OBVR_MOCK_THROTTLE it paces, moves and reports as
// SteamVR does, and OBVR_MOCK_TRACE writes a line a frame (MockMotion.h).
//
// Never part of a release (tools/package-release.* do not know it).

#include <cstdio>

#include "MockControllers.h"
#include "MockMotion.h"
#include "MockRuntime.h"

#include "platform/Win32Min.h"

namespace {

using namespace obvr;
using namespace obvr::mockvr;

constexpr UInt32 kFramesKept = 8;

struct State {
	Headset headset = MakeHeadset(kDefaultHeadset);
	ControllerSet controllers = ControllerSet::None;  // OBVR_MOCK_CONTROLLERS (MockControllers.h)
	Motion motion = Motion::None;                     // OBVR_MOCK_MOTION (MockMotion.h)
	UInt32 throttle = 0;                              // OBVR_MOCK_THROTTLE
	FILE* trace = nullptr;                            // OBVR_MOCK_TRACE
	Overlays overlays;
	Actions actions;
	bool clockStarted = false;
	UInt64 origin = 0;
	UInt64 pathOrigin = 0;  // the motion's and the trace's clock: from VR_InitInternal
	UInt32 frames = 0;
	bool haveBeat = false;
	UInt64 lastBeat = 0;
	FrameRecord records[kFramesKept];
};

State g_state;

UInt64 Now() { return static_cast<UInt64>(ReadPerformanceCounter()); }
UInt64 Frequency() { return static_cast<UInt64>(ReadPerformanceFrequency()); }

// The motion's and the trace's clock: seconds since VR_InitInternal.
double PathSeconds(UInt64 tick) {
	const UInt64 frequency = Frequency();
	return frequency != 0 ? (static_cast<double>(tick) - static_cast<double>(g_state.pathOrigin)) /
	                            static_cast<double>(frequency)
	                      : 0.0;
}

// SteamVR's pacing (MockMotion.h): with the motion or the throttle on.
bool SteamVrPacing() { return g_state.motion != Motion::None || g_state.throttle != 0; }

FrameRecord& CurrentRecord() { return g_state.records[g_state.frames % kFramesKept]; }

void WriteTraceLine(const FrameRecord& record) {
	if (g_state.trace == nullptr || record.index == 0) {
		return;
	}
	char line[256];
	TraceLine(line, sizeof(line), record);
	std::fputs(line, g_state.trace);
	std::fflush(g_state.trace);
}

// ----------------------------------------------------------------- system

void __stdcall GetRecommendedRenderTargetSize(UInt32* width, UInt32* height) {
	if (width != nullptr) {
		*width = g_state.headset.eyeWidth;
	}
	if (height != nullptr) {
		*height = g_state.headset.eyeHeight;
	}
}

void __stdcall GetProjectionRaw(int eye, float* left, float* right, float* top, float* bottom) {
	ProjectionRaw(g_state.headset, eye, left, right, top, bottom);
}

openvr::HmdMatrix34 __stdcall GetEyeToHeadTransform(int eye) { return EyeToHead(g_state.headset, eye); }

void __stdcall GetDeviceToAbsoluteTrackingPose(int, float secondsAhead, openvr::TrackedDevicePose* poses,
                                                UInt32 count) {
	if (g_state.motion == Motion::None) {
		FillPoses(poses, count);
		return;
	}
	FillMovingPoses(poses, count, PathSeconds(Now()) + static_cast<double>(secondsAhead), g_state.controllers);
}

UInt32 __stdcall GetTrackedDeviceIndexForControllerRole(int role) {
	return ControllerDeviceForRole(g_state.controllers, role);
}
int __stdcall GetControllerRoleForTrackedDeviceIndex(UInt32) { return kControllerRoleInvalid; }
int __stdcall GetTrackedDeviceClass(UInt32 device) { return DeviceClass(device); }
bool __stdcall IsTrackedDeviceConnected(UInt32 device) { return DeviceClass(device) == kDeviceClassHmd; }

float __stdcall GetFloatTrackedDeviceProperty(UInt32 device, int property, int* error) {
	return FloatProperty(g_state.headset, device, property, error);
}

UInt32 __stdcall GetStringTrackedDeviceProperty(UInt32 device, int property, char* value, UInt32 capacity,
                                                int* error) {
	const char* const model =
		property == openvr::kPropRenderModelName ? ControllerModel(g_state.controllers, device) : nullptr;
	if (model != nullptr) {
		return TextProperty(model, value, capacity, error);
	}
	return StringProperty(g_state.headset, device, property, value, capacity, error);
}

bool __stdcall PollNextEvent(openvr::VREvent*, UInt32) { return false; }
bool __stdcall GetControllerState(UInt32, openvr::VRControllerState*, UInt32) { return false; }
bool __stdcall GetControllerStateWithPose(int, UInt32, openvr::VRControllerState*, UInt32,
                                          openvr::TrackedDevicePose*) {
	return false;
}
void __stdcall AcknowledgeQuit_Exiting() {}

openvr::IVRSystemFnTable* SystemTable() {
	static openvr::IVRSystemFnTable table{};
	table.GetRecommendedRenderTargetSize = GetRecommendedRenderTargetSize;
	table.GetProjectionRaw = GetProjectionRaw;
	table.GetEyeToHeadTransform = GetEyeToHeadTransform;
	table.GetDeviceToAbsoluteTrackingPose = GetDeviceToAbsoluteTrackingPose;
	table.GetTrackedDeviceIndexForControllerRole = GetTrackedDeviceIndexForControllerRole;
	table.GetControllerRoleForTrackedDeviceIndex = GetControllerRoleForTrackedDeviceIndex;
	table.GetTrackedDeviceClass = GetTrackedDeviceClass;
	table.IsTrackedDeviceConnected = IsTrackedDeviceConnected;
	table.GetFloatTrackedDeviceProperty = GetFloatTrackedDeviceProperty;
	table.GetStringTrackedDeviceProperty = GetStringTrackedDeviceProperty;
	table.PollNextEvent = PollNextEvent;
	table.GetControllerState = GetControllerState;
	table.GetControllerStateWithPose = GetControllerStateWithPose;
	table.AcknowledgeQuit_Exiting = AcknowledgeQuit_Exiting;
	return &table;
}

// ------------------------------------------------------------- compositor

void __stdcall SetTrackingSpace(int) {}

// The beat the wait ends on and when it returns: the old rule, or SteamVR's
// with the motion or the throttle on (MockMotion.h, WaitBeat).
Beat NextBeat(UInt64 now, UInt64 frequency) {
	if (!SteamVrPacing()) {
		Beat beat;
		beat.tick = NextFrameTick(g_state.origin, now, frequency, g_state.headset.displayHz);
		beat.returnAt = beat.tick;
		return beat;
	}
	const double period = static_cast<double>(frequency) / static_cast<double>(g_state.headset.displayHz);
	const double runningStart = static_cast<double>(g_state.headset.runningStartMs) * static_cast<double>(frequency) /
	                            1000.0;
	const Beat beat = WaitBeat(g_state.origin, now, period, g_state.throttle, runningStart, true, !g_state.haveBeat,
	                           g_state.lastBeat);
	g_state.haveBeat = true;
	g_state.lastBeat = beat.index;
	return beat;
}

// Returns on the frame's beat: most of the way asleep, the last millisecond in
// yields (MockRuntime.h, SleepMsBefore) - at once for a late call SteamVR's
// rule gives its beat.
int __stdcall WaitGetPoses(openvr::TrackedDevicePose* renderPoses, UInt32 renderCount,
                           openvr::TrackedDevicePose* gamePoses, UInt32 gameCount) {
	const UInt64 frequency = Frequency();
	const UInt64 now = Now();
	if (!g_state.clockStarted) {
		g_state.clockStarted = true;
		g_state.origin = now;
	}
	const Beat beat = NextBeat(now, frequency);
	const UInt32 sleepMs = SleepMsBefore(now, beat.returnAt, frequency);
	if (sleepMs != 0) {
		Sleep(sleepMs);
	}
	while (Now() < beat.returnAt) {
		Sleep(0);
	}
	WriteTraceLine(CurrentRecord());  // the frame before this one is complete
	++g_state.frames;
	FrameRecord& record = CurrentRecord();
	record = FrameRecord{};
	record.index = g_state.frames;
	record.beat = beat.index;
	record.callSeconds = PathSeconds(now);
	record.endSeconds = PathSeconds(Now());
	record.vsyncSeconds = PathSeconds(beat.tick) + static_cast<double>(g_state.headset.runningStartMs) / 1000.0;
	record.throttle = g_state.throttle;
	if (g_state.motion == Motion::None) {
		FillPoses(renderPoses, renderCount);
	} else {
		// SteamVR's render poses: the frame's first view. Drawn with these
		// unless it is submitted with a pose of its own.
		record.drawnForSeconds = RenderPosesSeconds(g_state.headset, record.vsyncSeconds, g_state.throttle);
		FillMovingPoses(renderPoses, renderCount, record.drawnForSeconds, g_state.controllers);
	}
	FillPoses(gamePoses, gameCount);
	return openvr::kCompositorErrorNone;
}

// The frame's last submit, and the moment the pose it came with belongs to.
int __stdcall Submit(int, const openvr::Texture* texture, const openvr::VRTextureBounds*, int flags) {
	if (g_state.frames != 0 && SteamVrPacing()) {
		FrameRecord& record = CurrentRecord();
		record.submitSeconds = PathSeconds(Now());
		if ((flags & openvr::kSubmitTextureWithPose) != 0 && texture != nullptr && g_state.motion != Motion::None) {
			const auto* withPose = reinterpret_cast<const openvr::VRTextureWithPose*>(texture);
			record.drawnForSeconds = HeadTimeFromPose(withPose->deviceToAbsoluteTracking);
			record.withPose = true;
		}
	}
	return SubmitResult(texture);
}

void __stdcall ClearLastSubmittedFrame() {}

bool __stdcall GetFrameTiming(openvr::CompositorFrameTiming* timing, UInt32 framesAgo) {
	const UInt64 frequency = Frequency();
	const double seconds = frequency != 0 ? static_cast<double>(Now()) / static_cast<double>(frequency) : 0.0;
	if (!SteamVrPacing()) {
		return FillFrameTiming(g_state.headset, timing, framesAgo, g_state.frames, seconds);
	}
	// The kept frame, as SteamVR tells it (MockMotion.h, FillRecordedTiming).
	if (timing == nullptr || timing->size != sizeof(openvr::CompositorFrameTiming) || framesAgo >= g_state.frames ||
	    framesAgo >= kFramesKept) {
		return false;
	}
	const double origin = frequency != 0 ? static_cast<double>(g_state.pathOrigin) / static_cast<double>(frequency) : 0.0;
	FillRecordedTiming(g_state.headset, g_state.records[(g_state.frames - framesAgo) % kFramesKept], origin, timing);
	return true;
}

void __stdcall FadeToColor(float, float, float, float, float, bool) {}
void __stdcall FadeGrid(float, bool) {}
// 0, as the compositor on Linux answered a second after a FadeGrid (OpenVRBackend.h, HoldScene).
float __stdcall GetCurrentGridAlpha() { return 0.0f; }
void __stdcall ShowMirrorWindow() {}
void __stdcall CompositorDumpImages() {}

int __stdcall SetStageOverride_Async(const char*, const openvr::HmdMatrix34*, const openvr::StageRenderSettings*,
                                     UInt32) {
	return openvr::kCompositorErrorNone;
}

void __stdcall ClearStageOverride() {}

openvr::IVRCompositorFnTable* CompositorTable() {
	static openvr::IVRCompositorFnTable table{};
	table.SetTrackingSpace = SetTrackingSpace;
	table.WaitGetPoses = WaitGetPoses;
	table.Submit = Submit;
	table.ClearLastSubmittedFrame = ClearLastSubmittedFrame;
	table.GetFrameTiming = GetFrameTiming;
	table.FadeToColor = FadeToColor;
	table.FadeGrid = FadeGrid;
	table.GetCurrentGridAlpha = GetCurrentGridAlpha;
	table.ShowMirrorWindow = ShowMirrorWindow;
	table.CompositorDumpImages = CompositorDumpImages;
	table.SetStageOverride_Async = SetStageOverride_Async;
	table.ClearStageOverride = ClearStageOverride;
	return &table;
}

// ---------------------------------------------------------------- overlay

int Known(openvr::VROverlayHandle handle) { return KnownOverlay(g_state.overlays, handle); }

int __stdcall CreateOverlayEntry(const char* key, const char*, openvr::VROverlayHandle* handle) {
	return CreateOverlay(g_state.overlays, key, handle);
}
int __stdcall DestroyOverlayEntry(openvr::VROverlayHandle handle) { return DestroyOverlay(g_state.overlays, handle); }
int __stdcall SetOverlayFlag(openvr::VROverlayHandle handle, int, bool) { return Known(handle); }
int __stdcall SetOverlayColor(openvr::VROverlayHandle handle, float, float, float) { return Known(handle); }
int __stdcall SetOverlayAlpha(openvr::VROverlayHandle handle, float) { return Known(handle); }
int __stdcall SetOverlaySortOrder(openvr::VROverlayHandle handle, UInt32) { return Known(handle); }
int __stdcall SetOverlayWidthInMeters(openvr::VROverlayHandle handle, float) { return Known(handle); }
int __stdcall SetOverlayCurvature(openvr::VROverlayHandle handle, float) { return Known(handle); }
int __stdcall SetOverlayTextureBounds(openvr::VROverlayHandle handle, const openvr::VRTextureBounds*) {
	return Known(handle);
}
int __stdcall SetOverlayTransformAbsolute(openvr::VROverlayHandle handle, int, const openvr::HmdMatrix34*) {
	return Known(handle);
}
int __stdcall SetOverlayTransformTrackedDeviceRelative(openvr::VROverlayHandle handle, UInt32,
                                                       const openvr::HmdMatrix34*) {
	return Known(handle);
}
int __stdcall ShowOverlay(openvr::VROverlayHandle handle) { return Known(handle); }
int __stdcall HideOverlay(openvr::VROverlayHandle handle) { return Known(handle); }
int __stdcall SetOverlayTexture(openvr::VROverlayHandle handle, const openvr::Texture*) { return Known(handle); }
int __stdcall ClearOverlayTexture(openvr::VROverlayHandle handle) { return Known(handle); }
int __stdcall SetOverlayRaw(openvr::VROverlayHandle handle, void*, UInt32, UInt32, UInt32) { return Known(handle); }

// SteamVR's own keyboard: there is none to show, so the request is refused
// and OBVR carries on as it does when the runtime refuses.
int __stdcall ShowKeyboard(int, int, UInt32, const char*, UInt32, const char*, UInt64) {
	return kOverlayErrorRequestFailed;
}
UInt32 __stdcall GetKeyboardText(char* text, UInt32 capacity) {
	if (text != nullptr && capacity != 0) {
		text[0] = 0;
	}
	return 0;
}
void __stdcall HideKeyboard() {}
void __stdcall SetKeyboardTransformAbsolute(int, const openvr::HmdMatrix34*) {}

openvr::IVROverlayFnTable* OverlayTable() {
	static openvr::IVROverlayFnTable table{};
	table.CreateOverlay = CreateOverlayEntry;
	table.DestroyOverlay = DestroyOverlayEntry;
	table.SetOverlayFlag = SetOverlayFlag;
	table.SetOverlayColor = SetOverlayColor;
	table.SetOverlayAlpha = SetOverlayAlpha;
	table.SetOverlaySortOrder = SetOverlaySortOrder;
	table.SetOverlayWidthInMeters = SetOverlayWidthInMeters;
	table.SetOverlayCurvature = SetOverlayCurvature;
	table.SetOverlayTextureBounds = SetOverlayTextureBounds;
	table.SetOverlayTransformAbsolute = SetOverlayTransformAbsolute;
	table.SetOverlayTransformTrackedDeviceRelative = SetOverlayTransformTrackedDeviceRelative;
	table.ShowOverlay = ShowOverlay;
	table.HideOverlay = HideOverlay;
	table.SetOverlayTexture = SetOverlayTexture;
	table.ClearOverlayTexture = ClearOverlayTexture;
	table.SetOverlayRaw = SetOverlayRaw;
	table.ShowKeyboard = ShowKeyboard;
	table.GetKeyboardText = GetKeyboardText;
	table.HideKeyboard = HideKeyboard;
	table.SetKeyboardTransformAbsolute = SetKeyboardTransformAbsolute;
	return &table;
}

// ------------------------------------------------------------------ input

int __stdcall SetManifest(const char* path) { return path != nullptr ? kInputErrorNone : kInputErrorInvalidParam; }
int __stdcall GetHandle(const char* path, UInt64* handle) { return ActionHandle(g_state.actions, path, handle); }
int __stdcall Update(input::ActionSet* sets, UInt32 size, UInt32 count) { return UpdateActions(sets, size, count); }
int __stdcall Digital(UInt64 action, input::DigitalData* data, UInt32 size, UInt64) {
	return ReadInactive(g_state.actions, action, data, size);
}
int __stdcall Analog(UInt64 action, input::AnalogData* data, UInt32 size, UInt64) {
	return ReadInactive(g_state.actions, action, data, size);
}
int __stdcall ReferenceTransforms(UInt64 action, int, int, input::BoneTransform*, UInt32) {
	return SkeletonResult(g_state.actions, action);
}
int __stdcall Bones(UInt64 action, int, int, input::BoneTransform*, UInt32) {
	return SkeletonResult(g_state.actions, action);
}
int __stdcall SkeletalSummary(UInt64 action, int, input::SkeletalSummary*) {
	return SkeletonResult(g_state.actions, action);
}
int __stdcall Haptic(UInt64 action, float, float, float, float, UInt64) {
	return HapticResult(g_state.actions, action);
}

input::Table* InputTable() {
	static input::Table table{};
	table.SetManifest = SetManifest;
	table.GetSet = GetHandle;
	table.GetAction = GetHandle;
	table.GetSource = GetHandle;
	table.Update = Update;
	table.Digital = Digital;
	table.Analog = Analog;
	table.ReferenceTransforms = ReferenceTransforms;
	table.Bones = Bones;
	table.SkeletalSummary = SkeletalSummary;
	table.Haptic = Haptic;
	return &table;
}

// ---------------------------------------------------------- render models

int __stdcall LoadRenderModel_Async(const char*, openvr::RenderModel** model) {
	if (model != nullptr) {
		*model = nullptr;
	}
	return kRenderModelErrorInvalidModel;
}
void __stdcall FreeRenderModel(openvr::RenderModel*) {}
bool __stdcall GetComponentState(const char* model, const char* component, const openvr::VRControllerState*,
                                 const openvr::RenderModelControllerModeState*,
                                 openvr::RenderModelComponentState* out) {
	return ControllerComponent(model, component, out);
}

openvr::IVRRenderModelsFnTable* RenderModelsTable() {
	static openvr::IVRRenderModelsFnTable table{};
	table.LoadRenderModel_Async = LoadRenderModel_Async;
	table.FreeRenderModel = FreeRenderModel;
	table.GetComponentState = GetComponentState;
	return &table;
}

// One of the run's values from the game's environment; empty when not set or
// too long for the buffer.
const char* Environment(const char* name, char* buffer, UInt32 size) {
	const DWORD length = GetEnvironmentVariableA(name, buffer, size);
	if (length == 0 || length >= size) {
		buffer[0] = 0;
	}
	return buffer;
}

Headset HeadsetFromEnvironment() {
	char name[32], hz[32], eye[32], ipd[32], gpu[32];
	return ConfiguredHeadset(Environment("OBVR_MOCK_HEADSET", name, sizeof(name)),
	                         Environment("OBVR_MOCK_HZ", hz, sizeof(hz)),
	                         Environment("OBVR_MOCK_EYE", eye, sizeof(eye)),
	                         Environment("OBVR_MOCK_IPD", ipd, sizeof(ipd)),
	                         Environment("OBVR_MOCK_GPU_MS", gpu, sizeof(gpu)));
}

// The motion, the throttle and the trace (MockMotion.h), from the environment.
void MotionFromEnvironment() {
	char motion[32], throttle[32], trace[520];
	g_state.motion = MotionByName(Environment("OBVR_MOCK_MOTION", motion, sizeof(motion)));
	g_state.throttle = ThrottleByText(Environment("OBVR_MOCK_THROTTLE", throttle, sizeof(throttle)));
	g_state.pathOrigin = Now();
	const char* path = Environment("OBVR_MOCK_TRACE", trace, sizeof(trace));
	if (path[0] != 0 && fopen_s(&g_state.trace, path, "w") == 0 && g_state.trace != nullptr) {
		char header[320];
		TraceHeader(header, sizeof(header), g_state.headset, g_state.throttle, g_state.motion, g_state.pathOrigin,
		            Frequency());
		std::fputs(header, g_state.trace);
		std::fflush(g_state.trace);
	}
}

void CloseTrace() {
	if (g_state.trace != nullptr) {
		WriteTraceLine(CurrentRecord());
		std::fclose(g_state.trace);
		g_state.trace = nullptr;
	}
}

void* TableOf(Interface kind) {
	switch (kind) {
		case Interface::System: return SystemTable();
		case Interface::Compositor: return CompositorTable();
		case Interface::Overlay: return OverlayTable();
		case Interface::Input: return InputTable();
		case Interface::RenderModels: return RenderModelsTable();
		case Interface::None: break;
	}
	return nullptr;
}

}  // namespace

// ---------------------------------------------------------------- exports
//
// The names and the calling convention of openvr_api.dll's own (vr/OpenVRTypes.h,
// VR_InitInternalFn and its neighbours).

extern "C" {

__declspec(dllexport) UInt32 __cdecl VR_InitInternal(int* error, int) {
	CloseTrace();
	g_state = State{};
	g_state.headset = HeadsetFromEnvironment();
	char controllers[32];
	g_state.controllers = ControllersByName(Environment("OBVR_MOCK_CONTROLLERS", controllers, sizeof(controllers)));
	MotionFromEnvironment();
	SetError(error, openvr::kInitErrorNone);
	return 1;
}

__declspec(dllexport) void __cdecl VR_ShutdownInternal() {
	CloseTrace();
	g_state = State{};
}

__declspec(dllexport) void* __cdecl VR_GetGenericInterface(const char* interfaceVersion, int* error) {
	void* const table = TableOf(InterfaceByName(interfaceVersion));
	SetError(error, table != nullptr ? openvr::kInitErrorNone : kInitErrorInterfaceNotFound);
	return table;
}

__declspec(dllexport) bool __cdecl VR_IsHmdPresent() { return true; }

__declspec(dllexport) bool __cdecl VR_IsRuntimeInstalled() { return true; }

__declspec(dllexport) const char* __cdecl VR_GetVRInitErrorAsEnglishDescription(int error) {
	return error == openvr::kInitErrorNone ? "No Error" : "the stand-in runtime has no such interface";
}

}  // extern "C"
