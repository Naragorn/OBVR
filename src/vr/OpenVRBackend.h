#pragma once

#include "core/Types.h"
#include "vr/OpenVRTypes.h"
#include "vr/ControllerActions.h"
#include "vr/HandInput.h"
#include "vr/Quaternion.h"
#include "vr/ThumbPose.h"
#include "vr/VrEvents.h"

namespace obvr::vr {

namespace input {
struct SkeletalSummary;
}

// Strips pitch and roll from a tracking pose, keeping heading and position.
//
// The same reasoning as vr::YawOnly and a different place to apply it: that
// one levels the camera's reference, this one levels the pose a flat picture
// is anchored to. Both were reported from the headset as the same complaint -
// press the key with the head tilted and the thing you were looking at is
// tilted from then on.
//
// A menu hanging at an angle is worse than a tilted world, not better: there
// is a horizon in the picture and a horizon in the inner ear, and they
// disagree with nothing to reconcile them.
//
// The matrix's columns are the axes in tracking space - right, up, backwards -
// and the fourth is the position. Rebuilding the first three from a levelled
// heading is what removes the tilt without going near an Euler angle, which
// has no answer when the head points straight up.
void LevelPose(openvr::HmdMatrix34& pose);

// Keeps the heading AND the pitch, and takes out only the roll.
//
// For anything the recenter key is meant to bring in front of the wearer's
// eyes rather than square with the world: a flat picture, a film. LevelPose
// drops pitch deliberately, which is right for the world camera and wrong
// here - a wearer looking down when they press the key is asking for the
// picture down there. See the comment at the definition for the measurement
// that separated the two.
void LevelRollOnly(openvr::HmdMatrix34& pose);

// Where the HUD quad hangs when it is anchored in the room rather than to
// the head: the given pose, moved forward along its own facing by the given
// distance.
//
// Forward is the negative third column, the same convention LevelPose reads
// its heading from and the same one the head-relative transform used with
// m[2][3] = -distance. The rotation is carried over untouched, so a pose
// that was levelled before it got here stays level.
//
// Kept apart from the anchoring itself so the arithmetic can be checked
// without a headset: this is what decides where the wearer finds their HUD
// after turning away from it, and getting it wrong puts it behind them.
openvr::HmdMatrix34 OverlayPoseAhead(const openvr::HmdMatrix34& pose, float distanceMetres);

// Squared distance between two poses' positions, in metres squared. What the
// room anchor's self-heal compares: an anchor further from the head than a
// person leans is an anchor taken where the wearer no longer is.
float PoseDistanceSq(const openvr::HmdMatrix34& a, const openvr::HmdMatrix34& b);


// Reads the head orientation from SteamVR through OpenVR.
//
// Why OpenVR and not OpenXR: Oblivion.exe is 32 bit, so OBVR.dll is too.
// openvr_api.dll has always shipped for x86, and OpenVR is out-of-process by
// design (vrclient against vrserver.exe) - Valve already built the bridge
// between 32 and 64 bit there. SteamVR's OpenXR only supports 32-bit
// applications from beta 2.17.2 onwards, and under Proton wineopenxr is not
// built for i386 at all.
//
// The library is loaded at runtime rather than linked. That is not a matter
// of taste: OBVR has to load cleanly on machines without SteamVR, otherwise
// starting Oblivion would fail for every user who does not own a headset. If
// any step fails, the vanilla camera stays in place and OBVR says so in the
// log.
class OpenVRBackend {
public:
	// Loads openvr_api.dll, registers OBVR with SteamVR and fetches the
	// system interface. Calling it more than once is harmless.
	//
	// wantScene decides which kind of application OBVR registers as, and the
	// two are mutually exclusive:
	//
	//   false - VRApplication_Background. Reads poses and leaves the
	//           compositor alone, so whatever SteamVR is showing keeps
	//           showing. This is what 0.0.1 to 0.0.4 do.
	//   true  - VRApplication_Scene. Required before a frame can be
	//           submitted: Submit answers a background application with
	//           VRCompositorError_IsNotSceneApplication and WaitGetPoses
	//           throttles itself to 10 Hz. It also means taking the scene
	//           away from whatever was using it.
	//
	// If the scene attempt gets as far as registering but the compositor
	// interface cannot be had, OBVR retreats to background rather than
	// failing: losing the picture is not a reason to lose head tracking too.
	// IsSceneApplication then reports false and the caller must not submit.
	//
	// Returns false when SteamVR cannot be reached - a normal state, not an
	// error.
	//
	// `library` is [Debug] OpenVRLibrary: empty for openvr_api.dll, else the
	// stand-in to load in its place (vr/OpenVRLibrary.h).
	bool Start(bool wantScene, const char* library = "");

	// Whether OBVR registered as a scene application and holds the
	// compositor. False means submitting is not possible, whatever the
	// configuration asked for.
	bool IsSceneApplication() const { return m_compositor != nullptr; }

	// Unregisters OBVR from SteamVR. Deliberately not called from DllMain:
	// the loader holds its lock there, and VR_ShutdownInternal loads
	// libraries of its own.
	void Stop();

	bool IsRunning() const { return m_system != nullptr; }

	// Current head pose in OpenVR convention (X right, Y up, -Z forward),
	// which is the same as OpenXR's. The caller still has to pass both parts
	// through the change of basis.
	//
	// The position is in metres and relative to the seated origin the user
	// set in SteamVR. That origin means nothing to OBVR - only the difference
	// against a stored reference does.
	//
	// Returns false while no valid pose is available - for instance because
	// tracking has not picked up yet. The caller should then keep the last
	// valid pose instead of letting the camera jump.
	bool ReadHeadPose(Quaternion& orientation, NiPoint3& position) const;

	// The eyes' height over the floor, metres: the headset in OpenVR's
	// standing universe (y = 0 the floor), for the T-pose's measurement
	// (vr/BodyMeasure.h). A hand script's synthetic head answers its own
	// height (`head pos`, 1.6 m by default). False without a valid pose.
	bool ReadStandingEyeHeight(float& metres) const;

	// The controller in one hand: its pose in the same seated space the head
	// is read in, converted the same way, plus the legacy button and axis
	// state from the same moment (GetControllerStateWithPose). False, with
	// out.valid false, when no controller holds that role or its pose is not
	// valid - the caller keeps its last reading or does nothing, as with the
	// head. The hand-tracked mode's only source of hands.
	//
	// The pose is this frame's render pose - the compositor's, predicted to
	// when the frame is lit, as the head's - whenever the head has one and the
	// device's is valid; else the pose at the moment of asking
	// (vr/HandPoseSource.h, vr/OpenVRHandPoses.cpp).
	bool ReadHand(bool rightHand, HandPose& out) const;

	// [Hands] PredictHands: whether the hands may take this frame's render
	// poses (vr/HandPoseSource.h). Set every frame before the hands are read.
	void SetPredictHands(bool predict) { m_predictHands = predict; }

	// SteamVR's own keyboard in the headset (IVROverlay ShowKeyboard): a
	// single line, `description` over it, `existingText` in it, at most
	// `maxChars`. False when the overlay interface is not there or the
	// runtime refused (another keyboard already up, no headset). What is
	// typed arrives through PollEvents.
	bool ShowKeyboard(const char* description, const char* existingText, UInt32 maxChars);
	void HideKeyboard();
	// Drains the runtime's event queue, every frame (vr/VrEvents.h): the
	// keyboard's new characters (as the runtime sends them: the character
	// itself, '\b' for a backspace), its Done and its closing - counted only
	// while `keyboardOpen` - and SteamVR's VREvent_Quit, whatever is open.
	// Other events are dropped; nothing else in OBVR reads them.
	void PollEvents(bool keyboardOpen, FrameEvents& out);
	// IVRSystem::AcknowledgeQuit_Exiting: SteamVR's quit was seen and the
	// game is on its way out. False without the system interface.
	bool AcknowledgeQuit();
	// The keyboard's whole text as it stands (IVROverlay GetKeyboardText) -
	// the runtime's buffer in its own mode, which Valve's keyboard sample
	// reads on every character event and on Done. Into `text`, terminated,
	// at most `capacity` - 1 characters; false without the overlay interface.
	bool ReadKeyboardText(char* text, UInt32 capacity);
	// The thumb joint by joint from the hand's full skeleton, into
	// out.thumb (vr/ThumbPose.h); leaves thumbValid false when it cannot.
	void ReadThumb(bool rightHand, UInt64 skeleton, HandPose& out) const;
	// The five curls in the log as they move (for the left little finger).
	void LogCurls(bool rightHand, UInt64 skeleton, const input::SkeletalSummary& device) const;

	// The tracked-device index of the controller in one hand, or
	// openvr::kTrackedDeviceIndexInvalid. What an overlay is hung on to ride
	// a wrist.
	UInt32 HandDeviceIndex(bool rightHand) const;

	// A short pulse on one hand's controller (the physical hand), through the
	// manifest's vibration actions. False when the input actions or that
	// action are not there.
	bool Pulse(bool rightHand, float seconds, float frequency, float amplitude);

	// For drawing the real controllers (render::ControllerModels): the pose
	// of the controller in one hand as OpenVR's own matrix, in the seated
	// space and from the same read ReadHand makes (HandDevicePose); the eye's full
	// transform from the head; the name its render model loads by; and
	// IVRRenderModels itself, fetched on first use.
	bool HandPoseMatrix(bool rightHand, openvr::HmdMatrix34& out) const;
	bool GetEyeToHead(int eye, openvr::HmdMatrix34& out) const;
	bool HandRenderModelName(bool rightHand, char* out, UInt32 capacity) const;
	// The controller in that hand, read from SteamVR once per device.
	ControllerKind HandControllerKind(bool rightHand, UInt32 device) const;

	// The headset's display rate in Hz (Prop_DisplayFrequency_Float), or 0
	// while SteamVR has not said it. Read on the first call and then every
	// 900th (a failed read every 90th) - the rate can change in SteamVR's
	// settings while the game runs; a change is logged.
	float DisplayFrequencyHz() const;
	openvr::IVRRenderModelsFnTable* RenderModels() const;
	// A part of a render model as SteamVR places it on the device - the grip
	// pose a hand's fit is taken from (vr/OpenVRGripComponent.cpp). False
	// when SteamVR has no such model or part.
	bool RenderModelComponent(const char* model, const char* component,
	                          openvr::RenderModelComponentState& out) const;

	// Hangs an overlay on any tracked device - a controller for the wrist
	// menus - with the given device-to-overlay transform. The HMD case above
	// is this with the HMD's index.
	int SetOverlayTransformDeviceRelative(openvr::VROverlayHandle handle, UInt32 deviceIndex,
	                                      const openvr::HmdMatrix34& deviceToOverlay) const;

	// Blocks until the compositor wants the next frame, and returns its error
	// code - kCompositorErrorNone means go.
	//
	// This is what puts Oblivion on the compositor's clock, and that is
	// deliberate: it is how the picture stays in step with the headset. It is
	// also why the return value must be acted on rather than ignored. Without
	// focus the call throttles itself to 10 Hz, and a game thread blocking on
	// that runs at ten frames a second with nothing on screen to say why.
	// render::SubmitPolicy is what decides when to give up.
	//
	// The render poses it fills are kept, and using them is not an
	// optimisation - it is what the compositor assumes was done.
	//
	// From Valve, on ValveSoftware/openvr issue #518: "Reprojection
	// corrections are applied based on the poses returned by WaitGetPoses. We
	// assume you render the frames passed to Submit using the poses returned
	// by the previous WaitGetPoses. Rendering using other poses will result in
	// incorrect behavior. [...] We don't have any interface to allow the
	// application to specify which poses were used to render the scene
	// textures passed to Submit, and instead always assume the values returned
	// by WaitGetPoses were used."
	//
	// OBVR used to discard them and ask GetDeviceToAbsoluteTrackingPose for an
	// unpredicted pose instead. That was wrong twice over: the compositor
	// reprojected against a pose the picture had not been drawn with, and the
	// pose asked for was the head's position *now* rather than when the image
	// would be lit - about 25 ms earlier than it should have been. It was
	// reported from a headset as a world that morphed when the head moved, and
	// as motion sickness.
	//
	// keepPredicted ([Render] LatePoseWait): the frame was drawn with poses
	// PredictFramePoses gave before its wait, and is submitted with them
	// (Submit_TextureWithPose) - the wait is for the frame's pacing only and
	// leaves them as they are; its own are compared with them for the log.
	int WaitGetPoses(bool keepPredicted = false);

	// [Render] LatePoseWait (vr/PosePrediction.h): every device's pose
	// predicted `secondsToPhotons` ahead without waiting
	// (GetDeviceToAbsoluteTrackingPose, the seated universe the compositor
	// runs in), kept as the frame's render poses - the head's for the camera,
	// the controllers' for the hands - until the next frame's. False when the
	// runtime has no such call; a head not tracked is kept as not valid, as
	// WaitGetPoses keeps it.
	bool PredictFramePoses(float secondsToPhotons);
	bool FramePosesPredicted() const { return m_posesPredicted; }
	// The display's vsync-to-photons, seconds, read once; negative when the
	// runtime does not say (the stand-in).
	float SecondsFromVsyncToPhotons() const;

	// The compositor's own measurement of a finished frame (framesAgo 0 is
	// the most recent): how often it was shown, whether it was late, the
	// app's GPU time as the compositor saw it, and the moments of
	// WaitGetPoses and Submit relative to the frame's vsync. False when the
	// compositor has nothing (no scene focus, or the struct size disagrees
	// with the running SteamVR). Read after WaitGetPoses for the profiler.
	bool GetFrameTiming(openvr::CompositorFrameTiming& timing, UInt32 framesAgo);

	// The pose the last WaitGetPoses handed back - the predicted pose for the
	// frame about to be drawn, and the one the compositor will reproject
	// against.
	//
	// False when there has been no WaitGetPoses this frame, or it reported no
	// valid pose. The caller then falls back to ReadHeadPose, which is what
	// happens when rendering is switched off entirely: head tracking still
	// works, it is simply less well timed.
	bool GetRenderPose(Quaternion& orientation, NiPoint3& position) const;

	// The same pose in OpenVR's own matrix form, for handing back to Submit.
	// False when there is none.
	bool GetRenderPoseMatrix(openvr::HmdMatrix34& out) const;

	// Hands one eye's texture to the compositor. Returns its error code.
	//
	// What the handle is depends on the type: an ID3D11Texture2D for
	// kTextureTypeDirectX, a pointer to a VRVulkanTextureData for
	// kTextureTypeVulkan. There is no entry for Direct3D 9 and never has been,
	// which is the whole reason the second of those exists here.
	//
	// bounds says which part of the texture belongs to this eye, or null for
	// all of it. Two eyes sharing one image need different bounds or they
	// disagree about where the picture is - see render::MonoBounds.
	// renderPose is the pose the picture was actually drawn with, or null to
	// let the compositor assume the one from WaitGetPoses. Under alternate
	// eyes the two eyes were drawn a frame apart, so assuming is wrong for one
	// of them by a whole frame of head motion - see kSubmitTextureWithPose.
	int SubmitEye(int eye, void* handle, int textureType,
	              const openvr::VRTextureBounds* bounds,
	              const openvr::HmdMatrix34* renderPose = nullptr) const;

	// The eye's frustum, as tangents of the angles from the view axis.
	//
	// Reported rather than interpreted: the sign convention is undocumented,
	// so OBVR hands the four numbers on as they arrive and the log is what
	// establishes what they mean on a real runtime.
	bool GetEyeProjection(int eye, float& left, float& right, float& top, float& bottom) const;

	// Where the eye sits relative to the head, in metres, still in OpenVR
	// convention. The two together give the distance between the eyes, which
	// is the number stereo rendering is built on.
	bool GetEyeOffset(int eye, NiPoint3& offsetMetres) const;

	// The size the headset wants each eye rendered at, in pixels.
	//
	// Worth asking rather than assuming: the compositor takes a texture of
	// this size as it is and rescales anything else, every frame, for as long
	// as the mod runs. Returns false without a connection, leaving the
	// arguments untouched.
	bool GetRecommendedRenderTargetSize(UInt32& width, UInt32& height) const;

	// ------------------------------------------------------------- Overlay
	//
	// The 2D layer's way into the room: a quad the compositor places and
	// reprojects itself, fed with the same Vulkan texture description the
	// eyes use. The interface is fetched on first use rather than at Start,
	// because most of what the backend does never needs it.
	//
	// All of these return the overlay error code - kOverlayErrorNone means
	// done - except CreateOverlay, which reports through its return value
	// because a failure there leaves nothing to hold an error against.

	// Makes an overlay and hands back its handle. key must be unique per
	// process; name is what SteamVR shows in its own UI.
	bool CreateOverlay(const char* key, const char* name, openvr::VROverlayHandle& handle);

	// Gives the overlay this frame's picture. vulkanData points at a
	// dxvk::VRVulkanTextureData, exactly as SubmitEye takes for
	// kTextureTypeVulkan - the header declares both to accept the same
	// Texture_t, Vulkan included.
	int SetOverlayTexture(openvr::VROverlayHandle handle, const void* vulkanData) const;

	// Hangs the overlay relative to the head: hmdToOverlay is where the quad
	// sits in the headset's own frame, typically a translation straight
	// ahead. The compositor then carries it with the head itself, every
	// frame, which is what makes a HUD read as attached to the wearer rather
	// than to the room.
	int SetOverlayTransformHmdRelative(openvr::VROverlayHandle handle,
	                                   const openvr::HmdMatrix34& hmdToOverlay) const;

	// The other anchoring: the quad is placed in the tracking space itself
	// and stays there while the head turns, so the wearer can look away from
	// it and back at it.
	//
	// The same tracking universe the poses are read in - seated - so a
	// transform built from a pose read here means in the room what it says.
	int SetOverlayTransformAbsolute(openvr::VROverlayHandle handle,
	                                const openvr::HmdMatrix34& trackingToOverlay) const;

	// The quad's width in the world, in metres. Height follows from the
	// texture's aspect ratio; there is no separate control for it.
	int SetOverlayWidthInMetres(openvr::VROverlayHandle handle, float metres) const;

	// Pixels from memory, RGBA, eight bits each: the picture for an overlay
	// small enough to draw on the CPU. The runtime copies the buffer.
	int SetOverlayRaw(openvr::VROverlayHandle handle, const void* rgba, UInt32 width,
	                  UInt32 height) const;

	// A tint over the overlay's texture, 0..1 per channel.
	int SetOverlayColor(openvr::VROverlayHandle handle, float red, float green,
	                    float blue) const;

	// The overlay's opacity, 0..1.
	int SetOverlayAlpha(openvr::VROverlayHandle handle, float alpha) const;
	// Higher draws over lower; the same order draws back to front by distance.
	int SetOverlaySortOrder(openvr::VROverlayHandle handle, UInt32 sortOrder) const;

	// Which part of the texture the overlay shows. Without this the overlay
	// shows all of it - which is wrong the moment the texture is bigger than
	// the picture, as it is when the game lays its 2D into one corner of an
	// eye-sized frame. The overlay's on-screen aspect follows the bounds, so
	// cropping to a 16:9 corner also makes the quad 16:9 again.
	int SetOverlayTextureBounds(openvr::VROverlayHandle handle,
	                            const openvr::VRTextureBounds& bounds) const;

	// Fades the whole view towards a colour over `seconds` (the compositor's
	// FadeToColor): alpha 1 is fully that colour, 0 back to the scene. Nothing
	// when not a scene application.
	void FadeToColor(float seconds, float red, float green, float blue, float alpha) const;

	// The compositor's grid - OBVR's dome when the stage override is in
	// place - faded in over the scene or out again (the start guide,
	// ui/GuideStage.h), and how far in it is now (-1 when not a scene
	// application). Overlays stay over it.
	// The scene held off the headset (the start guide's dome, render/StageHost.cpp): while held, SubmitEye hands
	// nothing to the compositor, and the moment it is held the last frame is cleared - "the compositor shows the
	// grid until Submit is called again" (openvr.h ClearLastSubmittedFrame), and with it OBVR's dome in the grid's
	// place. Overlays stay. FadeGrid alone did not show it while frames kept coming: a second after it the grid's
	// alpha read 0.00 with the Beyond on Linux, 0.49 with the Dream Air on Windows (2026-11-15).
	void HoldScene(bool held) const {
		if (held && !m_sceneHeld) {
			auto* table = static_cast<openvr::IVRCompositorFnTable*>(m_compositor);
			if (table != nullptr && table->ClearLastSubmittedFrame != nullptr) {
				table->ClearLastSubmittedFrame();
			}
		}
		m_sceneHeld = held;
	}
	bool SceneHeld() const { return m_sceneHeld; }
	void FadeGrid(float seconds, bool in) const {
		auto* table = static_cast<openvr::IVRCompositorFnTable*>(m_compositor);
		if (table != nullptr && table->FadeGrid != nullptr) {
			table->FadeGrid(seconds, in);
		}
	}
	float CurrentGridAlpha() const {
		auto* table = static_cast<openvr::IVRCompositorFnTable*>(m_compositor);
		return table != nullptr && table->GetCurrentGridAlpha != nullptr ? table->GetCurrentGridAlpha() : -1.0f;
	}

	// The compositor's stage in place of its grid (vr/LoadingStage.h): an OBJ
	// by full path, loaded by SteamVR on its own time. Answers the
	// compositor's error, 0 for accepted; 1 (RequestFailed) when not a scene
	// application. ClearStageOverride gives the grid back.
	int SetStageOverride(const char* objPath, const openvr::StageRenderSettings& settings) const;
	void ClearStageOverride() const;

	// The headset view on the desktop, and SteamVR's dump of the frame to its
	// screenshots folder: for the test runner (test/HandScript.h).
	void ShowMirrorWindow() const;
	void DumpCompositorImages() const;

	int ShowOverlay(openvr::VROverlayHandle handle) const;
	int HideOverlay(openvr::VROverlayHandle handle) const;
	int DestroyOverlay(openvr::VROverlayHandle handle);

	// The keys of OBVR's overlays shown right now, comma separated ("none"
	// for none) - as OBVR asked for them (Show without a Hide since), not
	// read back from the compositor. The instrument for what hangs in front
	// of the eyes (2026-10-22: a second menu seen behind the main menu's
	// quad). Answers whether the set changed since the last call.
	bool DescribeShownOverlays(char* out, UInt32 capacity) const;

private:
	// Fetches the overlay interface if it has not been, and reports whether
	// it is usable. Said once in the log either way.
	bool EnsureOverlayInterface();
	// Logs a message once. The flag is diagnostic state rather than part of
	// the backend's state, which is why it is mutable and usable from a const
	// method.
	void LogOnce(bool& alreadyLogged, const char* message) const;
	void InitControllerActions();

	// One attempt at registering with SteamVR as the given application type.
	// Leaves nothing behind on failure, which is what makes the retreat from
	// scene to background safe to attempt.
	bool Connect(int applicationType);

	void* m_module = nullptr;      // openvr_api.dll
	void* m_system = nullptr;      // IVRSystemFnTable*
	void* m_input = nullptr;       // IVRInput_011, when its manifest is ready
	UInt64 m_actionSet = 0;
	// One handle per hand and action of the manifest (vr/ControllerActions.h).
	UInt64 m_actionHandles[2][input::Count]{};
	// The hands' skeleton actions, for the fingers' curl (0 when unbound).
	UInt64 m_skeletonHandles[2]{};
	// The vibration actions, [0] right, [1] left, as the skeletons.
	UInt64 m_hapticHandles[2]{};
	mutable bool m_skeletonLogged[2]{};
	// Each hand's SteamVR open hand and fist, its thumb joints
	// only (vr/ThumbPose.h): read once, when the skeleton first answers.
	mutable bool m_thumbReferencesRead[2]{};
	mutable bool m_thumbReferencesOk[2]{};
	mutable BoneRotation m_thumbOpen[2][kThumbJoints]{};
	mutable BoneRotation m_thumbFist[2][kThumbJoints]{};
	mutable bool m_thumbLogged[2]{};
	// The thumb's joints in quarter steps last logged, and how many more lines.
	mutable int m_thumbStepLogged[2]{-1, -1};
	mutable UInt32 m_thumbLinesLeft = 80;
	// The five curls in quarter steps last logged per hand, and how many more
	// lines (the left little finger that stays straight, 2026-09-28).
	mutable int m_curlStepLogged[2]{-1, -1};
	mutable UInt32 m_curlLinesLeft = 120;
	mutable bool m_actionReadErrorLogged = false;
	// The controller type each hand holds (HandControllerKind), by device.
	mutable UInt32 m_kindDevice[2]{openvr::kTrackedDeviceIndexInvalid, openvr::kTrackedDeviceIndexInvalid};
	mutable ControllerKind m_kind[2]{ControllerKind::Unknown, ControllerKind::Unknown};
	// The headset's model and maker handed to the self-check, once.
	mutable bool m_headsetNoted = false;
	mutable UInt32 m_kindRetry[2]{};
	// DisplayFrequencyHz: the last rate read, the calls until the next read,
	// whether an unread rate was reported.
	mutable float m_displayHz = 0.0f;
	mutable UInt32 m_displayHzCountdown = 0;
	mutable bool m_displayHzUnknownLogged = false;
	void* m_compositor = nullptr;  // IVRCompositorFnTable*, only when scene
	mutable bool m_sceneHeld = false;  // HoldScene: the eyes not submitted, the dome shows
	void* m_overlay = nullptr;     // IVROverlayFnTable*, fetched on first use
	// Every overlay OBVR created, with its key and whether it is shown -
	// DescribeShownOverlays.
	struct OverlayRecord {
		openvr::VROverlayHandle handle = openvr::kOverlayHandleInvalid;
		char key[48] = {};
		bool shown = false;
	};
	static constexpr UInt32 kOverlayRecords = 48;
	mutable OverlayRecord m_overlayRecords[kOverlayRecords] = {};
	mutable UInt32 m_overlayRecordCount = 0;
	mutable UInt32 m_shownOverlaysStamp = 0;
	mutable UInt32 m_shownOverlaysLastStamp = 0xFFFFFFFFu;
	OverlayRecord* FindOverlayRecord(openvr::VROverlayHandle handle) const;
	bool m_overlayTried = false;
	mutable void* m_renderModels = nullptr;  // IVRRenderModelsFnTable*, fetched on first use
	mutable bool m_renderModelsTried = false;
	bool m_startAttempted = false;
	mutable bool m_loggedNoPose = false;

	// The pose from the last WaitGetPoses, and whether it was usable.
	//
	// Kept here rather than handed back through the return value because the
	// return value already carries the compositor error code, and the two
	// answers have different lifetimes: the error decides whether to keep
	// rendering at all, the pose is only good for this one frame.
	Quaternion m_renderOrientation;
	NiPoint3 m_renderPosition{0.0f, 0.0f, 0.0f};
	bool m_renderPoseValid = false;

	// Every device's render pose from the last WaitGetPoses - the head's at
	// index 0, the controllers' at theirs - and whether that call succeeded:
	// the hands drawn for the moment the head is (vr/HandPoseSource.h). Kept
	// here, not on the stack: 64 poses of 80 bytes.
	openvr::TrackedDevicePose m_framePoses[openvr::kMaxTrackedDeviceCount]{};
	bool m_framePosesValid = false;
	// LatePoseWait: m_framePoses were predicted before the wait, and the
	// wait's own poses go here, for the log of how far the prediction was off.
	bool m_posesPredicted = false;
	openvr::TrackedDevicePose m_latePoses[openvr::kMaxTrackedDeviceCount]{};
	UInt32 m_latePoseReports = 0;
	double m_lateWorstMm = 0.0;
	double m_lateWorstDegrees = 0.0;
	mutable float m_vsyncToPhotons = -2.0f;  // -2 not read yet, -1 not said
	void NoteLatePose(int result);
	bool m_predictHands = true;  // [Hands] PredictHands
	// A controller's pose for this frame (vr/OpenVRHandPoses.cpp): the
	// frame's render pose when vr::ChooseHandPose takes it (FrameHandPose,
	// false when it does not), else the pose at the moment of asking
	// (HandDevicePose, false when that is not valid and connected).
	bool FrameHandPose(bool rightHand, UInt32 device, openvr::TrackedDevicePose& out) const;
	bool HandDevicePose(bool rightHand, UInt32 device, openvr::TrackedDevicePose& out) const;
	// The log of where the hands' poses come from (on each change) and, now
	// and then while a hand moves, how far ahead of the moment of asking the
	// frame's pose is.
	void NoteHandPoseSource(bool rightHand, UInt32 device, bool frame) const;
	mutable SInt32 m_handPoseSourceSaid[2] = {-1, -1};  // per hand: -1 unsaid, 0 now, 1 frame
	mutable UInt32 m_handLeadCountdown = 0;
	mutable UInt32 m_handLeadLinesLeft = 40;

	// The last answer WaitGetPoses gave, logged on change of answer: the
	// error code, and the HMD pose's validity, connection and tracking
	// result. This exists for the recenter key doing nothing during the
	// intro films (task #25): the render pose is unusable for the first
	// seconds and the flat picture rides the head until it is not, and
	// what the log lacked was WHY - no focus yet, a headset still settling,
	// or a compositor not ready. See OpenVR's WaitGetPoses documentation for
	// the codes: 101 is DoNotHaveFocus, 103 IsNotSceneApplication.
	int m_lastWaitResult = -1;
	int m_lastTrackingResult = -1;
	bool m_lastPoseValid = false;
	bool m_lastDeviceConnected = false;
	bool m_waitAnswerLogged = false;
	bool m_frameTimingLogged = false;
	bool m_frameTimingFilled = false;

	// The same pose as OpenVR gave it, unconverted. Submit wants the matrix
	// back in its own form, and converting to a quaternion and out again would
	// be two chances to introduce a difference in something whose whole purpose
	// is to be identical.
	openvr::HmdMatrix34 m_renderPoseMatrix{};
};

}  // namespace obvr::vr
