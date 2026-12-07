#pragma once

#include "game/BodyIk.h"
#include "game/NiMath.h"
#include "vr/SheathMirror.h"

namespace obvr::game {

// The player's own body, shown in first person.
//
// The third-person skeleton is unhidden, its root is moved every frame so the
// head bone stands under the headset, and the head and both clavicles are
// collapsed to nothing for the draw so the face and the animated arms do not
// hang in the picture - the first-person arms and weapon stay where they were.
// After Enhanced Camera 1.4b; the arithmetic is in BodyPlacement.h, the
// engine sites in GameAddresses.h.
//
// Runs from the scene render's first callback, after animation has settled
// the frame and before anything is drawn - the only point where a skeleton
// write reaches the picture (see BeforeFirstScenePass).

struct BodyFrame {
	// The headset between the eyes, in the world.
	NiPoint3 cameraWorld{0.0f, 0.0f, 0.0f};
	// On a horse, what the riding base held back off the engine's camera
	// (camera/RidingBase.h RidingSeatHold): added to the camera the body is
	// stood under, so the body sits in the saddle and not under the steady
	// view. Zero off the horse.
	NiPoint3 seatHold{0.0f, 0.0f, 0.0f};
	// The eyes relative to Bip01 Head, in the root's axes: forward and up.
	NiPoint3 eyeOffsetUnits{0.0f, 14.0f, 6.0f};
	bool hideHead = true;
	// The animated arms collapsed. With the body IK running the arms are
	// decided after the pins instead (StepBodyArms: an arm that follows its
	// hand is not collapsed); this applies only when the IK cannot run.
	bool hideArms = true;
	// Debug.BodyTreeProbe: the tree and the arm chain's transforms logged
	// once per skeleton, before anything is collapsed.
	bool treeProbe = false;
	// The body IK (game/BodyIk.h): its parts, and the head's yaw in the
	// world (the camera's, HeadingOf's sense) and in the headset's tracking
	// space (from the recenter), for the torso.
	BodyIkSettings ik;
	bool headYawValid = false;
	float headWorldYaw = 0.0f;
	float headTrackingYaw = 0.0f;
	// The headset's whole rotation in the world (the cyclopean camera's):
	// the eyes are put in front of the head bone the way it faces, pitch
	// included, so the head bone is the neck's pivot (BodyPlacement.h).
	bool headRotValid = false;
	NiMatrix33 headRot = NiMatrix33::Identity();
	// PlayerStandsIdle this frame, for the trunk's pose (BodyIk.h).
	bool standsIdle = false;
	// FeetStand this frame, for the feet's stance (BodyIk.h); walking or
	// stepping through the room, and on a horse, for the torso (BodyTorsoLogic.h).
	bool feetStand = false;
	bool moving = false;
	bool riding = false;
	// The character controller jumping or in the air (KickAirborne): the
	// planted feet go with the body (BodyStepLogic.h).
	bool airborne = false;
	float dtSeconds = 0.0f;
	// The camera's near plane the frame is drawn with, in units: how far the
	// body steps back under a bowed head follows it (BodyPlacement.h,
	// LookDownBackUnitsFor). 0 when unknown: the game's own is assumed.
	float cameraNearUnits = 0.0f;
	// The sheathed weapons' nodes to hang mirrored (vr/SheathMirror.h; body
	// IK's StepBodySheaths): the hip's, the back's, the quiver's, and the hip's
	// hidden while a one-hander is kept at a shoulder.
	vr::SheathMirror sheaths;
	// The skeleton's scale on top of its own for the real height (vr/
	// RealHeight.h RealHeightBodyScale): the feet on the ground, the neck
	// under the real head. Applied with the body IK running.
	float bodyScale = 1.0f;
};

// Shows and places the body for this frame. False when the skeleton could
// not be reached; the log says why, once.
bool ShowPlayerBody(const BodyFrame& frame);

// The third-person root ShowPlayerBody stands under the headset, found and
// checked the same way; null when it cannot be read. For what the eyes see
// of the body (BodyView.h).
NiAVObject* PlayerBodyRoot();

// The third-person head collapsed for this frame's draw (and its FaceGen
// parts culled with [Body] CullHiddenHead), as ShowPlayerBody does - for the
// eyes put into the head through the engine's own third-person animations
// (vr/EngineAnimViewLogic.h). False when the root or the head is not read.
bool HidePlayerHeadForThisDraw();

// Bip01 Head under that root, found the same way; null when either is not
// read. For the mirror's render, which shows the head (game/MirrorHead.h).
NiAVObject* PlayerHeadBone();

// On a horse, the seated body's eyes as the engine posed it in the last body
// pass, noted before the body is moved: the head bone with [Body] EyeForward
// and EyeUp in front of it along the body's facing (camera/RidingBase.h
// RiderEyesOffset). Taken once: true and the eyes when a pass noted them
// since the last take.
bool TakeSeatedEyes(NiPoint3& out);

// Puts the engine's hidden bit back on the third-person root if this code
// took it off - only while the player is still in first person, where the
// engine wants it hidden; in third person the engine shows the body itself
// and the bit is left alone. Safe to call every frame the body is not wanted.
void ReleasePlayerBody(bool isThirdPerson);

// The two POV-switch branches that skip the third-person body's setup in
// first person, replaced with NOPs the way Enhanced Camera does it. Verified
// before writing; false, with a log line, when the bytes are not the
// expected jumps.
bool InstallPlayerBodyPatches();

}  // namespace obvr::game
