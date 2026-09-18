#pragma once
#include "vr/HandSession.h"

#include "core/Types.h"
#include "game/NiMath.h"
#include "vr/HandInput.h"
#include "vr/OpenVRTypes.h"
#include "vr/Quaternion.h"

namespace obvr::vr {

// The hand-tracked mode's settings, all hot reloaded from [Hands].
struct HandSettings {
	bool enabled = false;
 bool menuTouch=false; // in-world menus: contact tap/drag instead of laser

	GestureThresholds gestures;

	// The arms. Where the right hand rests when the animation's own pose is
	// right - metres relative to the eyes, x right, y forward, z up - so the
	// arms are moved by how far the controller is from there rather than by
	// where it is; and whether pitch and position follow at all.
	float restHandRight = 0.20f;
	float restHandForward = 0.35f;
	float restHandUp = -0.30f;
	bool armsFollowPitch = true;
	bool armsFollowPosition = true;
	float armOffsetScale = 1.0f;

	// The wrists: where the quad sits relative to the controller, in metres
	// along the controller's up and back axes, and how far it is tilted
	// towards the face.
	float wristUp = 0.06f;
	float wristBack = 0.12f;
	float wristTiltDegrees = 35.0f;
	float wristHudWidth = 0.50f;   // the HUD on the right wrist
	float wristMenuWidth = 0.70f;  // the Tab menu on the menu wrist
	float indexPointerPitch = 0.0f; // calibration from user Index/SteamVR comparison
	bool wristHud = true;
 bool hudOnRight = true;
	bool wristMenu = true;
	bool menuOnRight = true;  // the menu wrist; the other hand points and presses

	// The poke: how far the index finger's tip reaches past the controller's
	// origin, in metres along its pointing axis, and the distances that
	// count as hovering, pressing and releasing (see PokeThresholds).
	float pokeTipForward = 0.08f;
	PokeThresholds poke;

	// The body: hands are driven in first person. Perspective selection is
	// handled once per successful load; hide the named parts of the
	// first-person model - the arms, whose animation the controllers do not
	// follow - by the comma-separated list of node names.
	bool hideArms = true;
	char hideNodes[128] = "Arms";

	// The laser cursor: how much of the remaining distance the game's cursor
	// is walked per frame, and the largest step.
	float laserGain = 0.5f;
	float laserMaxStep = 60.0f;

	// The sticks: dead zone, and mouse pixels per frame at full deflection
	// for the turn.
	float stickDeadZone = 0.4f;
	float turnSpeed = 12.0f;

	// The hand bones, written each frame to where the controllers are, so
	// the hands and the weapon stay with the controllers while the animation
	// swings the hidden arms. The names are the Bip01 skeleton's; the three
	// angles per hand are the calibration between controller and bone axes
	// (roll about the bone first, then pitch, then yaw - see BonePin.h).
	bool pinHands = true;
	char rightHandBone[64] = "Bip01 R Hand";
	char leftHandBone[64] = "Bip01 L Hand";
	float rightHandRoll = 0.0f;
	float rightHandPitch = 0.0f;
	float rightHandYaw = 90.0f;
	float leftHandRoll = 0.0f;
	float leftHandPitch = 0.0f;
	float leftHandYaw = 90.0f;

	// Strikes by motion: with a swung weapon in hand the swing itself is the
	// attack - no attack control, no animation - and the blade strikes the
	// bodies it passes through, heavy when the swing was fast enough. How
	// close it has to pass is this fraction of a body's bound radius plus
	// this many game units (see MeleeHit.h). Off, swings press the attack
	// control and the engine's animation decides the hit.
	bool motionHits = true;
	float hitBoundFactor = 0.7f;
	float hitPadUnits = 8.0f;

	// Menus with the controllers even while the mode is off: a laser from a
	// hand onto whichever quad shows the game's menus, the trigger clicks,
	// the sticks scroll, and OBVR's own menu takes the sticks and buttons.
	// The beam is the drawn laser. The scroll repeats while the stick is
	// held: the first repeat after firstDelay, then every interval. Off by
	// default until it has been seen to work in a headset: under
	// construction, like the rest of the mode.
	bool controllerMenus = false;
	bool laserBeam = true;
	// With ControllerMenus on and the mode off, the controllers in the
	// WORLD as well, as a gamepad: see PlanGamepadControls for the layout.
	bool gamepadLayout = true;
	float scrollFirstDelaySeconds = 0.35f;
	float scrollIntervalSeconds = 0.12f;
};

// Everything one frame of the mode needs to know, gathered by the camera
// hook. Poses are as the backend reads them - OpenVR convention, seated
// space - and converted in here.
struct HandModeFrame {
	float movementSine=0,movementCosine=1;
 float dtSeconds = 0.0f;
	bool menuMode = false;
 bool worldMenu = false; // dialogue/pause and other non-inventory menus use the classic world quad
	bool settingsMenuOpen = false;  // OBVR's own menu: the sticks steer it, nothing else fires
	bool firstPerson = true;
	bool meleeInHand = false;  // a drawn blade, blunt weapon or bare fists: swung, not shot
	// The mode is off but the controllers still steer menus (ControllerMenus).
	bool menusOnly = false;
	// A game is loaded - the player stands in a cell. Before that (the main
	// menu, the intro) there is no wrist to hang a menu on, so it stays on
	// its big quad and the laser points at that.
	bool inWorld = true;
	bool motionSpaceValid = true; // false when camera translation is capped
	// The quad the game's menus hang on when they are not on a wrist - on
	// the head or in the room - in tracking space, for the laser.
	MenuQuad menuQuad;
	// The cinema screen, when the frame is a flat one - the main menu, a
	// loading screen, a film - for the laser when there is no quad.
	FlatPicture flat;
	// OBVR's own panel - the settings menu or the walkthrough - while it is
	// open, in tracking space, with the pixels it is painted on: for the
	// laser to put its highlight on the row it points at.
	MenuQuad settingsQuad;
	float settingsPixelsWidth = 0.0f;
	float settingsPixelsHeight = 0.0f;
	bool headValid = false;
	Quaternion head = Quaternion::Identity();
	NiPoint3 headPosition{0.0f, 0.0f, 0.0f};
	HandPose right;
	HandPose left;
	float unitsPerMetre = 70.0f;
	// For the laser: the pixels the left wrist's quad shows, and where the
	// game's cursor currently is in those pixels.
	float layerPixelsWidth = 0.0f;
	float layerPixelsHeight = 0.0f;
	bool cursorValid = false;
	float cursorX = 0.0f;
	float cursorY = 0.0f;
};

struct HandModeResult {
	// The aim, when the right hand is tracked: its heading as a turn from
	// the head's, and the sine of its pitch (positive up), both in the
	// game's convention.
	bool aimValid = false;
	openvr::HmdMatrix34 weaponTransform{};
	NiPoint3 aimDirection{0,1,0}; // pointer direction in head-local game axes
	float aimYawTurn = 0.0f;
	float aimSinPitch = 0.0f;

	// The arms: a rotation relative to the head and an offset in game
	// units, both in the game's convention, to apply in the render pass.
	bool armsValid = false;
	NiMatrix33 armsRotation{};
	NiPoint3 armsOffsetUnits{0.0f, 0.0f, 0.0f};

	// The hands themselves, for the bone pin: each controller's rotation
	// relative to the head and its offset from the eyes in game units, in
	// the game's convention, whenever it is tracked and the player is in
	// first person.
	bool rightHandValid = false;
	bool leftHandValid = false;
	NiMatrix33 rightHandRotation{};
	NiMatrix33 leftHandRotation{};
	NiPoint3 rightHandOffsetUnits{0.0f, 0.0f, 0.0f};
	NiPoint3 leftHandOffsetUnits{0.0f, 0.0f, 0.0f};

	// The controls to press, and whether any are to be pressed at all
	// (false releases everything).
	bool controlsActive = false;
	HandControlsWanted controls;

	// The wrists: device-to-overlay transforms for the HUD and the menu, and
	// which hand carries the menu.
	bool hudOnWrist = false;
 bool hudWristRight = true;
	bool menuOnWrist = false;
	bool menuWristRight = true;
	openvr::HmdMatrix34 hudTransform{};
	openvr::HmdMatrix34 menuTransform{};

	// The cursor: the mouse step that walks it towards the laser's hit, or
	// puts it under the pointing finger's tip; and the poke's click.
	bool laserHit = false;
	bool pokeHover = false;
	bool pokePress = false;  // rising edge: one click
	int cursorDx = 0;
	int cursorDy = 0;

	// The drawn beam: from which hand, and how long - to where it meets the
	// quad, or a default length when it points past it.
	bool laserVisible = false;
	bool laserRight = true;
	openvr::HmdMatrix34 laserTransform{};
	float laserLengthMetres = 0.0f;
	// The pixel the laser's hit asked the cursor to go to, for the log.
	float laserPixelX = 0.0f;
	float laserPixelY = 0.0f;

	// The mouse wheel in a menu, in notches this frame: up positive.
	int menuScroll = 0;

	// OBVR's own menu: both sticks clicked together toggle it, and while it
	// is open the sticks are its arrow keys.
	bool settingsMenuToggle = false;
	StickNavVerdict settingsNav;
	StickNavVerdict gameMenuNav;
	bool gameMenuAccept = false;
	// The laser on OBVR's own panel: the canvas pixel it points at, and
	// the pointing hand's trigger pulled on it - a click on that row, which
	// the caller turns into the row's own action. While the pointer is on
	// the panel the trigger is a click and not the stick's Right.
	bool settingsPointerValid = false;
	float settingsPointerX = 0.0f;
	float settingsPointerY = 0.0f;
	bool settingsClick = false;

	// The grab: either grip holds it (right wins ties), and how far that hand
	// is from the eyes in metres - the distance the held object is kept at.
	bool grabWanted = false;
	bool grabAimValid=false;
	float grabYawTurn=0,grabSinPitch=0;
	float grabDistanceMetres = 0.0f;

	// The swing in progress, for the strikes by motion: whether the right
	// hand is swinging now, whether it has been fast enough for a heavy
	// attack so far, and which swing this is - counted up as each starts, so
	// a body is struck once per swing.
	bool swingActive = false;
	bool swingHeavy = false;
	UInt32 swingSerial = 0;
	bool strikeByMotion = false;  // this frame's swing strikes by motion rather than by control

	// For the log.
	bool blocking = false;
	bool reachBack = false;
	SwingVerdict swing = SwingVerdict::None;
};

// The device-to-overlay transform for a quad on a wrist: the controller's
// frame is x right, y up, -z forward along the pointing direction, so the
// quad goes up by `up`, back along +z by `back`, and is turned from facing
// +z (an overlay's front) to facing up and tilted back towards the eyes by
// the given degrees.
openvr::HmdMatrix34 WristOverlayTransform(float up, float back, float tiltDegrees);

// The mode's per-frame decision, with the little state a frame carries into
// the next: trigger and button edges, the swing in progress, the held heavy
// attack, the last hand position.
class HandMode {
public:
	HandModeResult Update(const HandModeFrame& frame, const HandSettings& settings);

	// Forgets the edges and the swing, for when the mode is switched off or a
	// controller is lost mid-swing.
	void Reset();

private:
	// The mode off, the controllers on the menus alone.
	HandModeResult UpdateMenusOnly(const HandModeFrame& frame, const HandSettings& settings, bool fullVRThirdPerson);
	// Both sticks clicked: OBVR's menu. Answers its verdict for the clicks.
	StickChordVerdict StepChord(const HandModeFrame& frame, HandModeResult& r);
	// OBVR's own menu open: the sticks and buttons steer it, nothing else.
	void SteerSettingsMenu(const HandModeFrame& frame, const HandSettings& settings,
	                       HandModeResult& r);
	// The hands on the game's menu: the wrist quad or the big one, the
	// finger and the laser, the cursor, the beam, the scroll.
	void PointAtMenu(const HandModeFrame& frame, const HandSettings& settings, HandModeResult& r);

	// Which hand holds the pointer on the game's menus: the last one whose
	// trigger was pulled. Starts on the right. The wrist menu is the
	// exception - there the hand without the menu points.
	void StepPointerHand(const HandModeFrame& frame, bool rightTrigger, bool leftTrigger);
	bool m_pointRight = true;
	bool m_clickBlocked = false;  // the pull that moved the pointer is not a click
	// The gamepad layout's tapped buttons, edge by edge.
	ButtonEdge m_gpRightB;
	ButtonEdge m_gpLeftB;
	ButtonEdge m_gpRightTrackpad;
	ButtonEdge m_gpLeftTrackpad;
	ButtonEdge m_rightPointEdge;
	ButtonEdge m_leftPointEdge;

	TriggerEdge m_rightTrigger;
	TriggerEdge m_leftTrigger;
	ButtonEdge m_rightTriggerEdge;
	ButtonEdge m_leftTriggerEdge;
	ButtonEdge m_rightGripEdge;
	ButtonEdge m_leftGripEdge;
	ButtonEdge m_rightAEdge;
	ButtonEdge m_leftAEdge;
	ButtonEdge m_rightMenu;
	ButtonEdge m_leftMenu;
	RepeatState m_scrollUp;
	RepeatState m_scrollDown;
	StickChordState m_sticks;
 ReadyCombatGate m_readyCombat;
	StickNavState m_navRight;
	StickNavState m_navLeft;
	StickNavState m_gameNavRight, m_gameNavLeft;
	bool m_gameMenuKeyboard = false;
	float m_keyboardLaserX=0, m_keyboardLaserY=0;
	PokeState m_poke;
	TouchGesture m_touch;
	int m_inputDomain = -1;
	HandResumeGate m_resumeRight, m_resumeLeft;
	void CancelCombat();
	SwingDetector m_swing;
	HeldControl m_heavyHold;
	UInt32 m_swingSerial = 0;
	bool m_haveLastRight = false;
	bool m_reachArmed = false;  // the reach back seen since the last release
	bool m_reachSpent = false;  // a draw used the armed reach
	NiPoint3 m_lastRightTracking{0.0f, 0.0f, 0.0f};
};

}  // namespace obvr::vr
