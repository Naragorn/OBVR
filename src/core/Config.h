#pragma once

#include "camera/LookControl.h"
#include "core/Types.h"
#include "game/GearWearLogic.h"
#include "game/HandControls.h"
#include "game/ScriptClockLogic.h"
#include "render/WaterReprojection.h"
#include "perf/ProfileLogic.h"
#include "stage/DomeLook.h"
#include "vr/DialogPanel.h"
#include "vr/HandMode.h"
#include "vr/HeadTracker.h"
#include "vr/Reins.h"
#include "vr/SwimStroke.h"
#include "test/RecordingPlan.h"

namespace obvr {

// Settings from OBVR.ini next to Oblivion.exe.
struct Config {
	bool cameraHookEnabled = true;

	vr::TrackerSettings tracker;

	// What happens to the look controls once a headset has taken over. Only
	// applied while one actually is; without a headset the game keeps its own
	// camera entirely.
	camera::LookSettings look;

	// Virtual-key code of the key that takes the current head pose as the new
	// zero. Default is VK_DELETE (0x2E), the Del key above the arrow block,
	// which vanilla Oblivion leaves unbound. 0 disables recentering.
	UInt32 recenterKey = 0x2E;

	// Whether the game's dialogue camera zoom is left alive. Off by default:
	// in a headset the zoom itself never shows - OBVR owns the camera - and
	// the transition it rides on showed up twice, first as a dead pause and
	// then as a grey flash at every dialogue's end. Off, SetDialogCamera is
	// patched to return immediately, so the transition never starts at all;
	// see DialogZoom.h for why the gentler fDlgFocus override lost this job.
	// In [Look], hot-reloadable both ways.
	bool dialogZoom = false;

	// Whether the shim keeps vanilla's habit of flipping a third-person
	// player into first person for a conversation and back after it. On by
	// default because that is the vanilla feel the zoom removal should not
	// have taken; off leaves the point of view entirely alone. Read live by
	// the shim, so the hot reload reaches it mid-session.
	bool dialogFirstPerson = true;

	// The dialogue panel in the room: placed on the NPC once when a
	// conversation opens, beside them, at its own size (vr/DialogPanel.h).
	// In [Look], hot reloaded.
	vr::DialogPanelSettings dialogPanel;
	// A container's menu over the container, the world running
	// (vr/DialogPanel.h, ContainerPanelSettings). In [Look], hot reloaded.
	vr::ContainerPanelSettings containerPanel;

	// How often the camera state is logged, in frames. 0 turns the running
	// log off; state changes are still reported.
	UInt32 logEveryFrames = 0;

	// How often the INI is re-read while the game runs, in frames.
	// 0 turns it off.
	//
	// Without this, every change to the test angles costs a full restart plus
	// loading a save. With the hot reload the camera can be tuned while the
	// game is running.
	UInt32 reloadEveryFrames = 0;

	// Bounded diagnostic capture. Disabled by default; when enabled it records
	// CPU wall spans and, if requested and supported, non-blocking D3D9 query
	// results into a session directory beside OBVR.log.
	perf::ProfileSettings performance;

	// Cuts the dual pass down to a stage, to find which stage loses the GPU.
	//
	// The first dual-pass run died with VK_ERROR_DEVICE_LOST on its first
	// world frames, and the trigger cannot be told from reasoning: the
	// candidates are the second engine render itself, the camera move between
	// the passes, and the mid-frame captures. This ladder separates them,
	// one run per rung:
	//
	//   0  the whole thing (the default)
	//   1  the world is rendered twice, but the camera never moves and
	//      nothing is captured - the headset shows mono
	//   2  rendered twice with the camera moved, still nothing captured
	//
	// In the [Debug] section, so the hot reload can change it while the game
	// runs. Values above 2 behave like 0.
	UInt32 dualPassProbe = 0;

	// [Debug] MirrorMouthTest: the mouth in the mirror at a fixed opening, 1 to
	// 100 percent, in place of the microphone (which stays closed) - for the
	// harness, which has no voice. 0: the microphone (docs/mirror-spec.md 19).
	UInt32 mirrorMouthTest = 0;

	// Renders the right eye first and the left eye second, swapping the whole
	// order of the dual pass.
	//
	// A diagnostic for a fault that sits in one eye. There are two ways for
	// that to be true and no way to tell them apart from inside one ordering:
	// either the first render goes wrong - because of what the frame leaves in
	// front of it, or because it is first - or the left eye goes wrong, which
	// would make it the camera position. Swap the order and the two separate: a
	// fault that follows the order belongs to the render, a fault that stays in
	// the left eye belongs to the eye.
	//
	// In [Debug] with the rest, so the hot reload can flip it mid-game.
	bool swapEyeOrder = false;

	// Debug.StereoPathTrace: a "Stereo path at the mark" line for each of
	// this many world renders from every hand-script mark on - the path
	// (single pass, dual, one plain render), OBNG's plan and answer, how the
	// world was drawn into the eye's half and what the render left of the
	// port (render/SceneRenderHook.cpp TracePath; SP-5 in
	// docs/flicker-inventory.md). 0, the default: none.
	UInt32 stereoPathTrace = 0;

	// Runs the menu-world probe: on a handful of menu frames per episode,
	// OBVR calls the engine's world render itself and logs how many draw
	// calls came out. The measurement behind keeping the world live in
	// 3D behind pause menus - Oblivion stops calling that render entirely
	// while one is up, so a live background means self-initiated renders,
	// and whether those draw at all is what this answers. Held and cinema
	// menu frames both qualify, because both sit on the same stopped render;
	// the cinema case is what a headless run produces, where a sleeping
	// headset never arms stereo. The probe's render lands in the back buffer,
	// which nobody reads on a held frame and which IS the picture on a cinema
	// one - so the monitor may show the world instead of the menu for those
	// frames, which is the probe being visible, not a fault. In [Debug],
	// hot-reloadable, off by default.
	bool menuWorldProbe = false;

	// Installs the guarded native personal-menu lifecycle probe and exposes
	// diagnostic F9/F10 open/close requests.  This is a controlled runtime
	// experiment, never a normal menu setting, and stays off by default.
	bool nativeMenuLifecycleProbe = false;

	// [Hands] Enabled: Full VR mode (the "Full VR Port"; called the
	// hand-tracked mode before 2026-09-27). Motion controllers are read
	// alongside the head, and the first-person weapon hand follows the right
	// controller instead of the gaze; swings, blocks, the bow, spells, wrist
	// menus, grabbing, teleport and the gestures stand on it. Off, OBVR is
	// VR View: the head-tracked mod it always was. The INI key keeps its
	// old name so existing files still read.
	bool fullVrMode = false;

	// [Onboarding] ShowAtStart: whether the first-start walkthrough opens in
	// the headset when the game starts. On by default and switched off by
	// its own last page ("do not show again"), from the settings menu, or
	// here.
	bool onboardingShowAtStart = true;
	// [Onboarding] StartGuide: in Full VR, the short guide at every start -
	// recenter, which hand, the controls card, comfort (ui/FirstStart.h).
	bool onboardingStartGuide = true;
	// [Onboarding] Hints: in Full VR, a small sign over the hand the first few
	// times a thing OBVR adds fits the moment - the shield bash, the kick -
	// until it was done once (vr/HintLogic.h, camera/hands/Hints.h).
	bool onboardingHints = true;
	// [Onboarding] GuideDome and GuideMusic*: the start guide in front of
	// the main menu runs in OBVR's dark dome, the main menu hidden, the
	// title music silent; after GuideMusicDelay seconds a soft track fades
	// in over GuideMusicFade seconds to GuideMusicVolume (0..1, 0 silent).
	// GuideMusicFile is Samuel Sheppard's King and Country remix (shipped,
	// assets/music/README.txt) or the player's own file, played from
	// GuideMusicStart to GuideMusicEnd seconds and round again; missing, the
	// game's quietest exploration track plays whole (ui/GuideStage.h).
	bool guideDome = true;
	// [Onboarding] GuideHoldsScene: the eyes not submitted while the guide is up (vr::OpenVRBackend::HoldScene).
	// On: without it the compositor's grid stays at alpha 0.00 and the dome does not show during the guide
	// (guide-stage runs 2026-11-15 20:39 and 20:40). It was off from 91a4864, suspected of the game vanishing on
	// Linux with the Beyond (19:05 and 19:06, no crash report); that cause is still open (docs/onboarding-spec.md).
	bool guideHoldsScene = true;
	// [Onboarding] OptionsButtons: "VR Options" (OBVR's own menu) in the game's Options menu, and
	// "VR Guide" (the start guide again) when it is opened from the main menu (ui/OptionsVrButtons.h;
	// put into the loaded Options menu by MenuQue, no menu file replaced).
	bool optionsVrButtons = true;
	float guideMusicDelay = 0.0f;
	float guideMusicFade = 1.0f;
	float guideMusicVolume = 0.25f;
	float guideMusicStart = 0.0f;
	float guideMusicEnd = 0.0f;
	char guideMusicFile[128] = "Data\\Music\\OBVR\\onboarding.mp3";

	// Startup-only native MenuQue menus. When disabled, unavailable, or an
	// unsupported MenuQue binary is found, the existing OBVR overlays remain.
	bool nativeOnboardingPrototype = true;

	// [Updates] CheckForUpdates: ask GitHub once per start for the latest
	// release and the news (docs/news.md), for the main menu. Read at startup.
	bool checkForUpdates = true;
	bool forceUpdateNotice = false;  // [Debug] ForceUpdateNotice: the update notice with the running version
	char pretendNews[128] = "";      // [Debug] PretendNews: a file beside OBVR.dll in the place of GitHub's news
	// [SelfCheck] ShowPanel: the install self-check's panel in the main menu
	// when it found something wrong (game/SelfCheck.h); 0 keeps the panel
	// away, the log lines stay.
	bool selfCheckPanel = true;
	// [Debug] ForceSelfCheckProblem: one file counted missing whatever is
	// there - to see the panel on an install that is sound (the harness).
	bool forceSelfCheckProblem = false;

	// The rest of [Hands]: gestures, arms, wrists, laser, sticks (HandMode.h)
	// and the keys the mode presses on the player's behalf (HandControls.h).
	// hands.enabled mirrors fullVrMode after a load.
	vr::HandSettings hands;
	// [Hands] BodiesGive: the head and the arms of the living give way to the
	// hands and the blade (game/BodyGiveLogic.h). A prototype, off; here and
	// not in vr::HandSettings, whose file may only shrink.
	bool bodiesGive = false;
	// [Hands] SwimStrokes, SwimStrength: the arms' strokes move the swimmer
	// (vr/SwimStroke.h, docs/swimming-spec.md); here and not in
	// vr::HandSettings, whose file may only shrink.
	vr::SwimSettings swim;
	// [Hands] Reins, ReinsCoastSeconds, ReinsLength: riding by the reins
	// (vr/Reins.h, vr/ReinsDrawn.h, docs/riding-reins-spec.md).
	vr::ReinsSettings reins;
	game::HandKeyMap handKeys;
	// [Hands] KeysFromGame: the keys above follow the game's own control map (game/GameKeys.h).
	bool handKeysFromGame = true;
	// [Hands] ArmorWearMult, WeaponWearMult, PlayerGearBreaksOff (game/GearWearLogic.h).
	game::GearWearSettings gearWear;

	// [Body]: the player's own body shown in first person - the third-person
	// skeleton unhidden and stood under the headset, its head and the
	// animated arms collapsed for the draw (PlayerBody.cpp, after Enhanced
	// Camera). The first-person arms and weapon stay. Built 2026-09-07; the
	// body IK on top of it 2026-10-11 (BodyIk.h). Visible=0 is the way out.
	struct BodySettings {
		// On since the body IK (2026-10-11, the tester: "mach als nächstes das
		// ik vom body"). Off from the first headset run (2026-09-07), whose
		// lurch on every look was found elsewhere the same day - a vertical look
		// doubled by BlockVerticalLook=0 under AimAtSource, fixed in 2b5ec02
		// (docs/vr-modding/open-questions-and-known-issues.md).
		bool visible = true;
		bool hideHead = true;
		// [Body] CullHiddenHead: the collapsed head's FaceGen parts get the
		// engine's hidden bit for the world render, not drawn at all
		// (game/HeadCullLogic.h; OBNG's occlusion probe, 2026-11-05).
		bool cullHiddenHead = true;
		bool hideArms = true;
		// The body IK (game/BodyIk.h, BodyIkLogic.h): the arms reach the
		// pinned hands, the body turns with the head, the knees bend for a
		// crouch. IK switches all three; each part has its own switch too.
		bool ik = true;
		bool ikArms = true;
		bool ikTorso = true;
		bool ikLegs = true;
		// The lean (game/BodyLeanLogic.h): bending forward bends the body at
		// the hips, the feet staying, instead of carrying it along under the
		// head (Nadi, 2026-10-28).
		bool ikLean = true;
		// [Body] PlayerHeadTracking: the engine's head tracking kept for the player
		// while the body is shown in first person. Off (the default) it is stopped
		// then, so the upper body does not turn to NPCs (game/PlayerHeadTrack.h).
		bool playerHeadTracking = false;
		// The head's free turn before it drags the torso, and how long a held
		// turn takes to bring it round (BodyIkLogic.h TorsoYawFrom).
		float torsoFollowDegrees = 40.0f;
		float torsoFollowSeconds = 1.0f;
		// How much longer an arm may grow to reach its hand: 1 none, at most 1.5.
		float armStretch = 1.15f;
		// The elbow swung with the hand's roll past a quarter turn, so the forearm
		// turns less and the wrist pinches less (game/BodyIkLogic.h ElbowSwingForRoll).
		bool ikElbowSwing = true;
		// The most a standing foot follows the animation by, units a second: a
		// draw's hastened animation no longer throws the legs about. 0 the
		// animation's own (game/BodyIkLogic.h, "The stance").
		float ikStanceSpeed = 25.0f;
		// The soft push (game/SoftPushLogic.h): a palm near the body's BBB
		// breast bones presses them in, they ease back after (Nadi,
		// 2026-10-28). Reach and most in game units; first guesses, to be
		// felt in the headset.
		bool softPush = true;
		// Every shape of the shown body kept in view round the camera, so a
		// step in the room does not leave their bounds behind and the engine
		// cull the cuirass and torso looking down (2026-10-28). 0: only the
		// arms, as before.
		bool keepInView = true;
		float softPushReachUnits = 13.0f;
		float softPushMostUnits = 6.0f;
		// The eyes relative to Bip01 Head in game units: forward and up. 5.6
		// forward is the Oculus SDK neck model's 0.0805 m (ANSUR-88 averages);
		// Enhanced Camera's 14 was made for a monitor camera and put the
		// shoulders 12 cm behind the player's. 6 up is the game's own eye
		// height above the head bone.
		float eyeForward = 5.6f;
		float eyeUp = 6.0f;
		// The camera's near plane in units, written into the game's camera
		// every frame; 0 leaves the game's own (10). Nearer, the chest's wall
		// under bowed eyes is not cut from the picture, and the body need
		// not step as far back to hide the cut - the chest comes into view
		// looking down (the tester, 2026-10-12: "auch die brust ... sehen").
		// The cost is depth precision far away (game/GameCamera.h,
		// SetFrustumNear).
		float nearPlaneUnits = 4.0f;
		// The two POV-switch branches Enhanced Camera NOPs so the body is
		// there after a load in first person. Applied at start when the body
		// is on; a restart is needed for a change to take.
		bool povSwitchPatch = true;
		// Debug.BodyTreeProbe: the third-person tree logged once when the
		// body is shown - every node, and the arm chain's local transforms.
		bool treeProbe = false;
		// Debug.BodyTrace: one "Body trace:" line a frame for this many frames
		// of the shown body (BodyIk.cpp, "The trace"; tools/body-trace.ps1
		// reads the frame-to-frame differences out of them). 0 is off.
		UInt32 traceFrames = 0;
		// Debug.BodyView: at each hand script's mark, each eye's rays cast at
		// the shown body - how much of the view is the trunk from outside, how
		// much its inside ("Body view:" lines, game/BodyView.h) - and their
		// picture saved beside Oblivion.exe. A few milliseconds a mark.
		bool viewCheck = false;
		// Debug.WornShapes: at each hand script's mark, the shapes of the six
		// nearest actors within 2000 units - their vertices, skins and weights
		// as read ("Worn shapes:" lines, game/BodyView.h LogWornShapes).
		bool wornShapes = false;
		// Debug.WearCheck: at each hand script's mark, the hands drawn a side
		// with their fingers, every worn item's shapes shown and drawn on the
		// body and on the menu's paperdoll, and the paperdoll's head and feet
		// in its view ("Wear check" lines, game/WearCheck.h). Records the
		// renderer's shape draws once switched on; read at start.
		bool wearCheck = false;
		// Debug.WearCheckAsPlayer: under a hand script the check runs at the
		// player's own moments (the inventory's openings, the clock) instead of
		// the marks - how the harness shows that path (finery-checks-player.txt).
		bool wearCheckAsPlayer = false;
	};
	BodySettings body;

	// Debug.D3D9ExProbe: hand the game an IDirect3D9Ex factory and a device
	// from CreateDeviceEx, to find out whether Oblivion tolerates the 9Ex
	// runtime - the one question about the D3D9Ex route that reading cannot
	// answer. Off by default; see ResolutionHook.cpp.
	bool d3d9ExProbe = false;

	// Keep water reflections in world space while preserving the vanilla wave path.
	bool stableLeafBillboards = true;
	// [Render] KeepBillboardTime: a transforms-only update leaves the time a
	// billboard hands its controllers alone (game/BillboardTime.h) - the held
	// torch's flame moves in the dual pass. Next start.
	bool keepBillboardTime = true;
	// [Render] FirstPersonParticlesAfterPins: while the hand pins run, a
	// first-person particle system is updated after the hands are placed
	// (game/ParticlesAfterPins.h) - a held torch's fire is born at the torch,
	// not where the game's own idle holds it. Next start.
	bool firstPersonParticlesAfterPins = true;
	// [Render] GrassAllAround: with a headset the engine's grass is built all
	// around the eyes instead of in its view cone (game/GrassCone.h) - no
	// grass coming and going at the edge of the view as the head turns.
	bool grassAllAround = true;
	// [Render] GrassDistance and GrassDensity: the game's own grass settings
	// set from here (game/GrassSettings.h) - how far the grass reaches, in
	// units (1000 to 8000), and how much of it stands, in percent of the
	// game's default (25 to 400; from the next start). 0 leaves each to the
	// game.
	float grassDistance = 0.0f;
	float grassDensity = 0.0f;
	// The distant land's trees faced by their place, not by the view
	// (render/DistantTreeFacing.h): off, they turn with the head as vanilla's.
	bool stableDistantTrees = true;
	// [Render] LoadingStage: OBVR's dome in place of SteamVR's grid while the game
	// cannot hand the compositor a picture (vr/LoadingStage.h).
	bool loadingStage = true;
	// [Render] MainMenuDome: OBVR's dome around the main menu, its picture unchanged on the overlay quad
	// (ui/MainMenuDome.h); off, black as before. Needs LoadingStage.
	bool mainMenuDome = true;
	// [Render] LoadingStageLook: which dome - the sky made from the game's own
	// textures, or OBVR's dark one (stage/DomeLook.h).
	stage::DomeLook loadingStageLook = stage::kDomeLookDefault;
	bool stableWaterReflections = true;
	// Render.BloomFilter: the bloom's first pass reads every pixel of the frame
	// (render/BloomFilterLogic.h) instead of one tap a buffer texel.
	bool bloomFilter = true;
	// [Render] SinglePassStereo: the world in one pass through OBNG.dll's
	// stereo draw route when OBNG offers it (render/ObngStereoLogic.h); off, or
	// without OBNG, the dual pass. On by default since OBVR ships OBNG.dll
	// (2026-11-12, docs/single-pass-stereo-spec.md A7): without OBNG, or with
	// its stereo off, every frame falls back to the dual pass by itself.
	bool singlePassStereo = true;
	// [Render] DynamicResolution: in the single pass the world is drawn into a
	// smaller part of each eye's half when the GPU's last frame took more than
	// DynamicResolutionTarget of the headset's period, never smaller than
	// DynamicResolutionMin of the eye (render/DynamicResolutionLogic.h). Off
	// until the headset has seen it.
	bool dynamicResolution = false;
	float dynamicResolutionMin = 0.5f;
	float dynamicResolutionTarget = 0.85f;
	// [Render] ShareActorShadows: the second eye keeps the actor shadow maps
	// the first eye drew this frame instead of drawing them again
	// (render/ShadowShare.h). Off until the headset has seen it.
	bool shareActorShadows = false;
	// [Render] WarmOverlays: OBVR's overlay textures that are made at their
	// first show (the quick menu, the spell ring, the enemy health bars, the
	// vignette, the crosshair, the guide panels) are made and handed to the
	// compositor once at the first world frame after a load
	// (render/OverlayWarmup.h) - SteamVR's 90 to 110 ms import of each lands
	// in the load, not in play. Off: made at their first show, as before.
	bool warmOverlays = true;
	// The static colour since beta 6 (Nadi, 2026-10-22: "releasen wir die neue
	// beta mit wasser reflexionen einfach aus erstmal"): the stable capture's
	// reflections still reset as the head turns and their cause is not found
	// (docs/water-shimmer-plugin-spec.md); 2 brings the capture back.
	render::WaterReflectionMode waterReflectionMode =
		render::WaterReflectionMode::StaticColor;
	// The stable capture's camera turns with the head (its position stays the
	// engine's pre-HMD one); off, it faces the game's heading, which in Full
	// VR does not turn with the head - the seam across the lake once the head
	// looked far off it (render/WaterReprojection.h, BuildHeadIndependentWaterCamera).
	bool waterCaptureFollowsHead = true;
	// How much wider than the eyes' frustum the stable capture renders
	// (render/WaterReprojection.h, WaterCaptureScalesFor): 1 is the eyes
	// exactly; the margin covers the waves' per-pixel offset and the eyes'
	// distance from the capture point. 1 to 2.
	float waterCaptureMargin = 1.1f;
	// The engine's water reflection map, 256 texels a side, made this big
	// (render/WaterReflectionMap.h): 0 keeps the engine's, else a power of
	// two from 256 to 4096. Written once before the map is made, so read at
	// the start and not hot reloaded.
	UInt32 waterReflectionMapSize = 1024;

	// How many samples a texel the water's reflection is rendered with
	// (render/WaterReflectionMsaa.h): 0 the engine's one, else 2, 4 or 8 -
	// the capture goes into a multisampled stand-in that is resolved into the
	// map, so a reflected edge moves by parts of a texel under a head turn.
	// Read at every capture, so hot reloaded. Off until its cost and its
	// picture are measured in the game (2026-12-02: built, unit and device
	// tests only).
	UInt32 waterReflectionSamples = 0;

	// Developer-only water diagnostic controls used by the visual harness.
	bool vrTestSuite = false;
	bool vrTestWaterOnly = false;
	bool vrTestWaterCoverageDiagnostic = false;
	float vrTestWaterPitch = -35.0f;

	// Controllers played from a script (test/HandScript.h), for running Full
	// VR in the game with nobody in the headset: the file's name, next to
	// OBVR.dll. Empty is off. In [Debug], normally set by
	// tools/hand-script-run.ps1 through OBVR-test.ini.
	char handScript[128] = "";
	// The runner's work done by OBVR itself (test/HandScriptConsole.h), set by
	// the Linux runner (tools/hand-script-run.py) through OBVR-test.ini:
	// [Debug] HandScriptConsole=1 hands the script's `console` and
	// `console-at` lines to the game's console from inside; HandScriptLoad
	// names the save OBVR loads from the main menu for the run.
	bool handScriptConsole = false;
	char handScriptLoad[64] = "";
	// The pose recording (test/PoseRecorder.h): the last this many seconds of
	// the headset and controllers kept, saved as a replayable hand script on
	// asking (the settings row "Save a bug replay"). 0 is off.
	float poseRecordSeconds = 60.0f;

	// Measures which rectangle of the frame the 2D actually lands in, every
	// couple of seconds while it is on: the bounding box of the non-black
	// pixels in the back buffer on a cinema frame (films, loading screens,
	// the main menu), and of the alpha-carrying pixels in the menu capture
	// texture on a held menu frame. The instrument for the eye-sized frame's
	// 2D symptoms - each measurement says whether that part of the interface
	// lays out against the size the game believes or the size the frame
	// really is. Costs a GPU stall per measurement, so it is a switch and
	// not a default. In [Debug], hot-reloadable, off by default.
	bool layoutProbe = false;

	// Logs the interface cursor's internals every couple of seconds while a
	// menu is up: the InterfaceManager's position triples, the cursor tile's
	// node translation (where the sprite is planted) and the active tile with
	// its translation (where the game holds the mouse). The instrument for
	// the raised copy's mouse offset - clicks landing above the visible
	// cursor. Read-only. In [Debug], hot-reloadable, off by default.
	bool cursorProbe = false;

	// Paints an opaque red square into the middle of the HUD overlay texture
	// just before it is handed over - the instrument for a HUD that arrives
	// as nothing. Square visible: the overlay path works, the layer's alpha
	// is what is missing. Square absent: the display path itself is at
	// fault. Hot reloaded, like the rest of [Debug].
	bool hudProbe = false;
	// The dynamic-buffer write fingerprints and vertex peeks of the dual
	// pass diagnostics (render/InterfaceRenderHook.cpp, HookedVbUnlock):
	// they read the first 256 bytes of every written range back out of the
	// mapped buffer, which is write-combined memory, byte by byte - 25 us an
	// unlock, 135 unlocks a pass with five people in view, 3.6 ms a pass,
	// 40 % of the pass (the render sampler, 2026-10-19). Off unless the
	// skinning collapse of 2026-08 is being chased again.
	bool poolWriteFingerprints = false;

	// Logs, every ten seconds, the distinct frame lengths the engine's own
	// clock produced and the lengths the frames were given
	// (game/FrameClock.cpp) - the quantisation of GetTickCount made visible.
	bool frameClockTrace = false;

	// The script clock (game/ScriptClock.h): a line for every frame whose
	// scripts take scriptTimeTraceMs or longer, naming the scripts by form ID
	// with their runs and the reference of their longest run, and a summary
	// every ten seconds. The detour on the script run goes in the first frame
	// this is on and passes through when it is off again.
	bool scriptTimeTrace = false;
	// Debug.TorchTakeBackSeconds: a torch let go of burning is taken back into
	// the inventory this many seconds after it was lit, as activating it would
	// - the harness's way to take a lit torch up (torch-drop-pickup.txt). 0 off.
	float torchTakeBackSeconds = 0.0f;
	bool flameTrace = false;  // [Debug] FlameTrace: who takes a torch's flames off (game/FlameTrace.h)
	// [Debug] TabletTrace: each frame around a change of the tablet - where its
	// menus were seen, eyes and overlay - with the frames the rule forbids
	// marked WRONG (camera/hands/TabletTraceLog.h, vr/TabletTrace.h).
	bool tabletTrace = false;
	// [Debug] HandLagTrace: for this many frames after each hand-script mark,
	// the hands and the weapon against where the controllers put them, a line
	// a frame (camera/hands/HandLagTrace.h). 0 off.
	UInt32 handLagTraceFrames = 0;
	// [Debug] HandFitProbe: for this many frames after each hand-script mark, how
	// the hands and the drawn weapon lie in the controllers' axes, one line a
	// frame (camera/hands/HandFitProbe.h). 0 off.
	UInt32 handFitProbeFrames = 0;
	// [Debug] LimbProbe: a standing person's arm given to Havok at a hand
	// script's marks (game/LimbPhysicsProbe.h).
	bool limbProbe = false;
	// [Hands] PhysicsEvenSteps (game/PhysicsPlan.h): every frame's physics in
	// equal steps no longer than the step, so a thrown thing does not stutter
	// below the step's rate. Off: the engine's own plan.
	bool physicsEvenSteps = true;
	// [Debug] PhysicsStepTimes: every physics step timed, the sum logged at
	// each hand-script mark (game/PhysicsPlan.h). Put in at the first frame on.
	bool physicsStepTimes = false;
	bool showHandBodies = false;  // Debug.ShowHandBodies: the Havok capsules over the hands (render/HandBodyShapes.h)
	// Debug.DropTurnAsHeld: a weapon or torch let go of is turned as it was
	// held (game/DropRotationLogic.h). 0 drops it as the engine turns it and
	// only measures how far off that is - the control run.
	bool dropTurnAsHeld = true;
	float scriptTimeTraceMs = game::kScriptClockDefaultThresholdMs;

	// Runs the engine's own stream copy before the fast one on every call and
	// compares the bytes (render/StreamCopy.cpp) - the in-game proof that the
	// two agree; costs a copy and a compare per stream.
	bool streamCopyCheck = false;

	// Lever 2's check: the second pass packs its streams anyway and the bytes
	// are compared, hash for hash, with the first pass's (render/StreamReuse.cpp);
	// a MISMATCH line names a record whose two passes wrote different bytes.
	bool streamReuseCheck = false;

	// Logs the HUD menus' tile trees (names, x, y, width, height, visible,
	// alpha) and dumps the captured interface beside them: once when the
	// player is first in the world, and at every hand-script mark. The
	// instrument for the HUD on the hands (docs/hud-on-hands-spec.md, step 1).
	bool hudTileProbe = false;

	// Debug.EyeDump: at every hand-script mark both eye pictures as OBVR last
	// submitted them, OBVR-Eye-Left-<mark>.bmp and -Right- (the runner turns
	// them into PNGs in the run) - what the eyes carry behind the overlays.
	bool eyeDump = false;
	// Debug.EyeDumpFrames: with EyeDump, the right eye's picture at every
	// frame from the mark's on, this many frames in a row, as
	// OBVR-Eye-Right-<mark>-f<NN>.bmp at half size (test/EyeDumpSeries.h) -
	// what one frame does to the next, which a picture a mark cannot show.
	UInt32 eyeDumpFrames = 0;
	// Debug.EyeDumpDivisor: the mark's pictures at a divisor-th of their
	// size, 1 full size (a hand held close, its fingers counted), 0 or left
	// out the quarter they always were, at most 4 (test/MarkDump.h).
	UInt32 eyeDumpDivisor = 0;
	// Debug.Record and RecordSeconds, RecordEvery, RecordWidth,
	// RecordCropLeft/Top/Right/Bottom: the right eye filmed for a few
	// seconds from every hand-script mark, small and at the game's own pace,
	// as OBVR-Rec-<mark>-<NNNN>.bmp (test/RecordingPlan.h, render/EyeRecorder.h);
	// the runner makes a film and a strip of each.
	test::RecordSettings record;
	// Debug.LoadEdgeProbe: the frames right after every load pictured and
	// traced - both eyes and the HUD layer filmed small into
	// OBVR-LoadEdge\<slot>-<L|R|H>-<NNNN>.bmp and a "Load edge:" line a frame
	// (camera/LoadEdgeProbe.h, test/LoadEdgeProbePlan.h); the value is how
	// many loads are kept (at most 8), 0 off.
	UInt32 loadEdgeProbe = 0;
	// Debug.LayerDump: at every hand-script mark the 2D layer the headset is
	// handed for menus and the HUD as OBVR-Layer-<mark>.bmp - where a VR
	// frame draws the inventory's paperdoll, which the eye pictures never show.
	bool layerDump = false;
	// Debug.NativeMenuTrace: OBVR's native windows frame by frame around each
	// open, close, hand-over and page turn - the top menu, the generic window
	// and its fade, OBVR's window, the interface's mode, the main menu's
	// visibility - a line at the host's tick and one at the frame's end, 30
	// frames a change, 24 changes a session (game/NativeMenuTrace.h).
	bool nativeMenuTrace = false;
	// Debug.WaterCaptureTrace: a line per water capture with the headings
	// of the capture camera, the engine camera at the hook's entry and the
	// live camera, and a line per frame of an EyeDumpFrames run - which of
	// them steps when the reflection "resets" (2026-11-02); the reflection
	// map itself at the run's last frame (OBVR-WaterMap-<mark>.bmp).
	bool waterCaptureTrace = false;
	// Debug.ShoveTrace: a line per frame a hand moves within an actor's
	// bound - the column test, the speed towards the centre, and why no
	// shove (game::ShoveRefusalFor) - at most 1500 lines a session (the Linux
	// harness of 2026-11-04: a beggar pushed away, no shove line).
	bool shoveTrace = false;

	// Logs the player's own rotation beside the camera's and the head's, a few
	// times a second.
	//
	// The question it settles: an arrow leaves along the player's rotation,
	// which OBVR never touches, while the view is the camera's, which OBVR
	// replaces. So the mouse still aims, invisibly, and the arrow ignores where
	// the wearer is looking. Reading the three angles together says which way
	// rotX grows and in what units - and writing a pitch with the sign guessed
	// wrong aims at the floor when the wearer looks at the sky, which is worse
	// than not aiming at all.
	bool aimProbe = false;

	// Logs, a few times a second while in third person, where the engine put
	// its camera this frame beside the player's own rotation: rotX and rotZ as
	// the engine left them, the camera node's local position and its offset
	// from the player's feet, the world position read back from the previous
	// frame, and the height the look control added.
	//
	// The instrument for aiming with the head in third person. The first
	// person aim writes rotX every frame; in third person the engine builds
	// the camera's ORBIT from that field, so a written pitch would move the
	// viewpoint. How far, about which point, and whether the node's local
	// space is the world's there - those are what the columns answer, and a
	// compensation built without them would be a guess. In [Debug],
	// hot-reloadable, off by default.
	bool thirdPersonProbe = false;

	// Prints the first-person model's tree - class, name, flags and children
	// of every node a few levels down - once, and again after a new model.
	// What [Hands] HideFirstPersonNodes is written from. In [Debug],
	// hot-reloadable, off by default.
	bool firstPersonTreeProbe = false;
	// At every hand script mark, the time controllers of the torch's flame
	// under the first-person and the body's Torch nodes with their raw words
	// (game/FlameProbe.h). In [Debug], off by default.
	bool flameProbe = false;
	// Debug.HorseTurnProbe: every turn of the mounted horse with its caller (game/HorseTurnProbe.h).
	bool horseTurnProbe = false;
	// Debug.AlchemyProbe: at a hand script mark named alchemy-*, the apparatus'
	// node trees, the potion of the ingredients in AlchemyProbeIngredients worked
	// out (and made) by the game's own alchemy menu made unseen
	// (game/AlchemyProbe.h). In [Debug], off by default.
	bool alchemyProbe = false;
	// Up to four ingredient form ids, hexadecimal, space separated.
	char alchemyProbeIngredients[64] = {};
	// [Alchemy] Enabled: every mortar within reach is a bench - an ingredient let
	// go over its bowl goes in, the pestle (or the closed hand) grinds, the game
	// makes the potion (game/AlchemyBench.h, docs/alchemy-bench-spec.md). Off by
	// default until the first headset run.
	bool alchemyBench = false;
	// Debug.AlchemyBenchPlace: at a hand script mark named alchemy-place the
	// nearest mortar is set down at a fixed place before the player's feet (for
	// the harness's bench scenarios). Off by default.
	bool alchemyBenchPlace = false;
	// Debug.AlchemyBenchTrace: this many frames of "Alchemy bench trace:" lines
	// after each hand script mark (the bench's state every frame). 0 none.
	UInt32 alchemyBenchTrace = 0;
	// Debug.AlchemyPredictCheck: every check of the card's prediction against
	// the game's alchemy menu logged, matches too, and at a hand script mark
	// named alchemy-check* the open menu filled with each case of
	// AlchemyPredictCases and checked (game/AlchemyPredict.h). Off by default:
	// only a difference is logged then.
	bool alchemyPredictCheck = false;
	// Cases separated by ';', each up to four ingredient form ids (hexadecimal).
	char alchemyPredictCases[640] = {};
	// Debug.AlchemyCardTest: up to four ingredient form ids the card shows over
	// the nearest mortar as if they lay in its bowl - a stand-in until the bench
	// feeds the view (ui/AlchemyCard.h). Empty by default.
	char alchemyCardTest[64] = {};
	// Debug.AlchemyCardTrace: the card's state every frame in the log (alpha,
	// shown text's revision, the wanted one, the bench's revision).
	bool alchemyCardTrace = false;

	// Points the player where the head is looking, so an arrow leaves along
	// the gaze instead of along the mouse.
	//
	// The answer to what the probe above measured. In [Look] rather than in
	// [Debug] because it is a feature and not an instrument, and hot-reloaded
	// like the rest of that section - it can be switched off from inside the
	// headset if it ever aims somewhere wrong.
	//
	bool aimFollowsGaze = true;

	// Whether the same aiming is done in third person.
	//
	// Off, and the third person shot goes where the mouse points while the
	// crosshair shows where the head does. On, the body and the player's pitch
	// follow the gaze there too while a shot is aimed - with the engine's own
	// chase camera compensated for the share of the turn it has eased towards,
	// measured in camera::kChaseDeltaMult, so the picture holds still. Its own
	// switch because that camera is a different mechanism from the first
	// person one, and the day it misbehaves the first person aim should not
	// have to go with it.
	bool aimInThirdPerson = true;

	// Whether the aim is set AT THE SOURCE - inside the engine calls that read
	// the heading - rather than by turning the body around them.
	//
	// A spell leaves along the caster's rotation, a swing is tested against
	// the attacker's heading, and the character walks along the same field.
	// Turning the body to aim, however briefly, is therefore a moment of
	// walking pulled towards the aim and a turn the engine animates, there and
	// back - and that moment was what was left of the aim's side effects.
	// With this on, the rotation is written on the way into the one call that
	// reads it and put back on the way out (game/AimAtSource.h), so no frame
	// ever sees it: nothing to compensate, nothing to give back, nothing
	// animated. Bow, spell and swing all read it inside that one call.
	//
	// Off restores the turn for everything, which is the switch to flip if a
	// shot goes straight ahead with this build.
	bool aimAtSource = true;
	// [Look] HeadTurnsViewOnly: the headset turns and tilts the view only, the mouse
	// and the stick aim (camera/FreeAimLogic.h). Seated only; with it the aim
	// follows no gaze and the vertical look is the mouse's (HeadTurnsViewOnlyStep).
	bool headTurnsViewOnly = false;

	// How much of the source aim is shown by the third-person upper body.
	//
	// The gameplay direction remains exact at every value: this is only the
	// additional rotation drawn on Bip01 Spine2 after animation while a weapon
	// is drawn or a cast is active. Zero disables it, 100 points the upper body
	// fully along the gaze, and a partial value leaves some of the difference in
	// the waist for a less rigid-looking pose.
	// The value is a preference, not an anatomical measurement; 70 is a useful
	// starting point and is deliberately exposed rather than claimed as truth.
	float thirdPersonAimVisualPercent = 70.0f;

	// Extend the same Spine2 gaze pose to ordinary third-person looking when no
	// weapon is drawn and no cast is active. Off by default: independent travel
	// remains visually neutral unless the player explicitly asks for this.
	bool thirdPersonBodyFollowsGazeUnarmed = false;

	// Let Bip01 Head face the HMD in third person. When Spine2 already carries
	// part of the gaze, the head receives only the exact remaining rotation so
	// the two compose to the gaze rather than overshooting it.
	bool thirdPersonHeadFollowsGaze = true;

	// The control that means "I am aiming", as a Windows virtual-key code.
	//
	// While it is held, and only then, the character is turned to face where
	// the head is looking, so that a shot leaves along the gaze sideways as
	// well as vertically. Letting go leaves the character facing where the
	// shot went and stops following again - which is what keeps the body still
	// during ordinary looking around, as asked for.
	//
	// 1 is VK_LBUTTON, Oblivion's attack control at its default binding, and
	// on a bow that is precisely the drawing of the string. 0 switches the
	// sideways half off while leaving the vertical one alone.
	UInt32 aimAttackKey = 1;

	// How fast the body comes round to the gaze, as a share of the remaining
	// turn per second.
	//
	// Zero means all of it at once, and that is the default: the view does not
	// move while the body turns - the turn is taken back out of the camera at
	// the base rotation - so there is nothing for easing to smooth away, and a
	// body that is already round is a body that shoots where the crosshair is.
	// Easing it only puts a lag between aiming and hitting.
	//
	// A value above zero is there for the case the instant turn upsets an
	// animation or reads badly in third person, where the character is in
	// view; 8.0 matches the vertical look's own easing.
	float aimTurnSpeed = 0.0f;

	// Whether the turn handed to the body is given back when the attack control
	// is released.
	//
	// Without it the body keeps the heading it was aimed at, so the character
	// walks the way the shot went rather than the way the wearer is looking.
	// With it, the body comes back to where it started the moment the arrow
	// leaves.
	//
	// THIS IS THE CHANGE THAT CAUSED NAUSEA ONCE - commit 7e57e69, reverted as
	// a527686 - and it is deliberately not the same change. That one unwound
	// the body over about a quarter of a second, and the leading suspect was
	// the shape rather than the speed: the compensation reads the NEXT frame's
	// base rotation, so a multi-frame unwind can leave the view lagging the
	// body by one frame every frame, which is a small continuous drift and
	// exactly what makes people ill. This gives the whole turn back in ONE
	// frame, where a single frame of lag is not a motion at all.
	//
	// The view should not move while it happens. If it does, or if this brings
	// the sickness back, switch it off - the walking fault it fixes is
	// annoying, and being ill is not a trade worth making.
	bool aimReturnOnRelease = true;

	// WHEN the body is turned to the gaze: only for the shot itself (1), or for
	// as long as the attack control is held (0).
	//
	// Naragorn's suggestion, and the better shape: "we decouple the aim camera
	// from the character's heading; then I can keep choosing the walking
	// direction with the mouse or the gamepad, and happily aim in every
	// direction without the reset we have now."
	//
	// The aim and the walking cannot be separated in SPACE. That is measured
	// rather than assumed: the arrow leaves along rotZ, walking follows rotZ,
	// and turning it moves both - which is exactly what the sideways-walking
	// fault has been reporting all along.
	//
	// They separate in TIME. The arrow does not exist while the bow is drawn;
	// it is made when the shot is released. So the heading only has to be right
	// for the handful of frames between letting go and the arrow leaving, and
	// for everything else - the whole draw included - the body can be left
	// exactly where the mouse put it.
	//
	// What that gives: aim anywhere, for as long as you like, while still
	// steering where you walk. Nothing is left standing afterwards, so there is
	// nothing to reset and no offset to be sick over.
	//
	// The cost, said here rather than found later: during the draw the body is
	// not turned, so the bow points where the character faces rather than where
	// you are looking. In first person the hands are drawn against the camera
	// rather than the body, so this may not show at all - but it is not known
	// yet, and it is the thing to watch for.
	//
	// Needs aimReturnOnRelease as well. Without it the turn made for the shot
	// would stay, and the fault this avoids would be back a moment later.
	bool aimTurnOnShotOnly = true;

	// Logs one line a frame for forty frames from the moment the attack control
	// is released: what the engine says the actor is doing, and whether the body
	// is being held turned.
	//
	// For one measurement. The turn window is currently the whole attack, and
	// that is visibly too long - the character walks the aimed way for its
	// length and the bow swings across and springs back. It has to shrink to
	// the frame the arrow is actually made on, and which action change that is
	// has been read out of an enum once with nothing to check it against.
	// Guessing at it would be the thing the project's own notes forbid.
	bool aimShotTrace = false;
	// [Debug] LoadTrace: what the frames around a load drew (the hands frozen
	// in a loading screen's picture, 2026-10-28); off, nothing is kept.
	bool loadTrace = false;
	// [Debug] LockpickTrace: this many lines of the lock's minigame, one per
	// interface frame - the cursor and the pick (game/LockpickTrace.h).
	UInt32 lockpickTraceLines = 0;

	// Whether the first person weapon follows the gaze while it is being aimed.
	//
	// The missing third piece. Turning the body aims the shot but takes the
	// walking with it, so the body is only turned for the shot itself - which
	// leaves the bow pointing forwards while somebody aims elsewhere:
	// "der bogen zeigt egal wo ich hinschaue nach vorne".
	//
	// The bow is only DRAWN. Its direction is a picture, not a fact about the
	// world: nothing is fired along it and nobody walks along it. So the first
	// person arm node is turned instead, which moves the weapon and nothing
	// else.
	//
	// The angle is the one already being computed for the aiming -
	// AimYawRemaining, how far the head is turned beyond what the body has
	// taken. Drawing: the body has taken nothing, so the arms turn the whole
	// way. Shooting: the body takes it and the remainder falls to zero as the
	// arms give it up. The sum stays constant, so the weapon does not jump when
	// one hands over to the other - which was the other half of the report,
	// "then it jumps back to the middle after the shot".
	//
	// First person only. In third person the body is what is being looked at
	// and the arms belong to it.
	bool aimWeaponFollowsGaze = true;

	// Whether spells follow the gaze the way a bow shot does.
	//
	// Separate from aimFollowsGaze because the two rest on different ground.
	// The bow's window is watched through the action field, which says exactly
	// when the arrow is being made; a spell passes through no action at all, so
	// its window is opened by the key and closed by a clock. That is a weaker
	// footing, and a setting of its own lets it be switched off without taking
	// the bow with it.
	bool aimCastFollowsGaze = true;

	// The cast control, as a Windows virtual-key code. 0 switches spell aiming
	// off as surely as the setting above.
	//
	// 0x43 is C, which is Oblivion's default for Cast - agreed by the UESP
	// wiki's control table, StrategyWiki's, and the game's own PC manual. Read
	// with GetAsyncKeyState like the attack control, not through the game's
	// binding table, so anyone who has rebound Cast sets this to match.
	UInt32 aimCastKey = 0x43;

	// How long the body stays turned after the cast key goes down, before
	// anything else has to justify keeping it turned.
	//
	// THE ONE NUMBER IN THE AIM THAT WAS CHOSEN RATHER THAN MEASURED, and it is
	// marked so on purpose. A spell leaves some frames after the press, and how
	// many is not written down anywhere this project has found - the action
	// field, which answered exactly that question for the bow, has no cast in
	// it. So this is insurance: long enough that the press cannot be over
	// before the spell leaves, short enough to be invisible once the turn is
	// compensated out of the view.
	//
	// The casting flag should make it redundant. AimCastTrace prints both, and
	// if the flag proves to track the cast this can go to zero.
	float aimCastHoldSeconds = 0.25f;

	// Whether to write a line a frame through a cast, the way AimShotTrace does
	// through a shot. Off by default: it is a measuring instrument, not a
	// feature, and it writes hard to the log.
	bool aimCastTrace = false;

	// Whether a spell turns the heading at the moment it is MADE, rather than
	// for the length of the cast animation.
	//
	// This is the difference between compensating a consequence and removing a
	// cause. With it off, the body is turned from the key press until the action
	// field says the spell has gone - about nine tenths of a second - and the
	// character walks the way the spell went for all of it. With it on, OBVR
	// hooks the function that actually makes the spell and turns the heading
	// only while that call runs, so walking is left alone.
	//
	// Needs the hook to have gone in. If the bytes at the function are not what
	// this build expects - another game version, or another mod there first -
	// the log says so and the key window takes over again.
	bool aimCastAtSpawn = true;

	// Where the lead time starts, before any cast has been measured, in
	// seconds.
	//
	// It only decides the FIRST spell of a run. After that OBVR uses the
	// animation it just watched, less the margin below, because the length in
	// seconds depends on the frame rate: 53 frames of cast animation is 0.88 s
	// at 60 Hz and 0.59 s at 90 Hz, and a headset picks the rate. A fixed
	// 0.70 s was measured wrong for exactly that reason - five casts out of
	// five had already ended by the time it came up.
	//
	// Low on purpose. Turning too early costs a little walking in the wrong
	// direction; turning too late costs the aim entirely.
	float aimCastTurnAfterSeconds = 0.40f;

	// How far before the measured end of the animation the turn is made, in
	// seconds. This is the whole of what the body's turn costs in walking, so
	// it wants to be small - and large enough that a frame rate dip cannot put
	// the turn after the spell has left.
	float aimCastTurnMarginSeconds = 0.12f;

	// A cast that never reports an end - interrupted, or an animation that
	// does not report - must not leave the turn armed for the rest of the run.
	float aimCastArmLimitSeconds = 3.0f;

	// The key that opens OBVR's own settings menu in the headset, as a Windows
	// virtual-key code. 0 disables it entirely.
	//
	// VK_INSERT (0x2D) by default, next to the recenter key on the same block
	// and unbound in vanilla Oblivion - which is the whole of the requirement,
	// since a key the game also uses would do both things at once.
	UInt32 settingsMenuKey = 0x2D;

	// Where that menu hangs, in metres ahead of the head, and how wide it is
	// there. Reading distance rather than the HUD's, because it is text at a
	// small size and the wearer is looking at it deliberately rather than
	// glancing.
	float settingsMenuDistanceMetres = 1.0f;
	float settingsMenuWidthMetres = 1.1f;

	// Whether that menu stands in the room or is carried on the head.
	//
	// The room by default, and the difference is not cosmetic: a panel fixed to
	// the head cannot be read, because every attempt to look at the row below
	// the middle one moves that row with it and the eyes have nothing that
	// holds still to converge on. Standing in the room it becomes an object -
	// lean in, turn away, look back and it is where it was left.
	//
	// Head is kept because it is what the intro films fall back to anyway,
	// there being no pose to anchor to before WaitGetPoses has run, and because
	// a menu that has to be walked back to is worse than one that follows.
	bool settingsMenuInWorld = true;

	// true when the file was found and read.
	bool Load(const char* fileName);

	// Re-reads only the values that are safe to change while the game runs.
	// cameraHookEnabled stays out of it: by this point the hook has long been
	// installed.
	//
	// true only when the file - or the test overlay beside it - changed since
	// the last read and was read again. Called every ReloadEveryFrames frames,
	// it answers false almost every time, and that answer costs one look at
	// the directory rather than a read of the whole file (ReloadGate.h).
	bool Reload(const char* fileName);
};

Config& GetConfig();

// Writes one value back into OBVR.ini, into the same file Load and Reload read.
//
// This is what makes a change from the in-headset settings menu stick, and it
// is needed for a reason beyond surviving a quit: ReloadEveryFrames re-reads
// the file while the game runs, so a change held only in memory is overwritten
// by the file within a couple of seconds. The first run of that menu did
// exactly this, and it looked like every keypress was being ignored.
//
// The file is the one BuildPath finds - beside the plugin if it is there, in
// the game root otherwise - so the value is written where it will be read.
//
// False when the file could not be written: a read-only INI, or one under a
// mod manager's virtual file system that does not accept writes. The caller
// should say so once rather than every frame.
bool SaveSetting(const char* section, const char* key, const char* value);

// Whether this game is a harness run (its OBVR-test.ini accepted): files the
// player keeps, such as OBVR_Hints.ini, are left alone then. Decided once.
bool HarnessRunActive();

}  // namespace obvr
