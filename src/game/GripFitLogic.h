#pragma once

// A hand's fit taken from its controller's own grip pose, for a hand whose
// fit nobody made (camera/hands/ControllerGripFit.h).
//
// The built-in fit (roll 0, pitch 0, yaw 90, no grip) fits no controller: a
// sword stands 78 degrees up out of the controller, 22 cm from the hand, so
// every player had to fit the hands by eye - and three fits by eye of one
// player on the same Index controllers were 5, 10 and 20 degrees off the
// controller's own grip (controls-spec.md, "feels awkward swinging",
// 2026-12-03). SteamVR knows where a fist holds each controller: the grip
// component of its render model (IVRRenderModels::GetComponentState,
// "openxr_grip", else "grip", else "handgrip"), a pose in the controller's
// tracked frame. In OpenXR's convention its -Z runs through the fist from the
// little finger to the thumb, its +X from the palm to the back of the right
// hand (to the wearer's right in either hand) and its -Y out of the knuckles.
//
// The game's hold is the other half: how the Weapon node lies in the right
// hand bone's own axes. With both, the fit that lays a held sword along the
// fist's axis, its edge out of the knuckles and its handle in the fist's
// middle, is one product - no eye needed.
//
// Pure, checked by tests/GripFitLogicTest.cpp.

#include "core/MathFns.h"
#include "core/Rotation.h"
#include "core/Types.h"
#include "game/BonePin.h"
#include "game/NiMath.h"

namespace obvr::game {

// ------------------------------------------------------------ The hold
//
// The Weapon node in "Bip01 R Hand"'s axes, read in the game 2026-12-03 with
// a drawn Elven Longsword ([Debug] HandFitProbe, runs 20261203-103835-slot2,
// -103838-slot4, -110217-slot4; the knuckles from the "Weapon node read"
// lines of two logs with two fits, alike to 0.001): the node's y, the blade,
// is the bone's z tipped 12 degrees towards the fingers; its x, out of the
// knuckles, the bone's x; its z, the back of the hand, the bone's -y. The
// node sits 8.8 2.8 1.1 cm from the bone. A one-handed sword's hold; the left
// hand's is this one mirrored in the bone's z (game/BoneMirror.h).
inline constexpr NiPoint3 kHoldBlade{0.211f, 0.031f, 0.977f};
inline constexpr NiPoint3 kHoldKnuckles{0.977f, -0.054f, -0.209f};
inline constexpr NiPoint3 kHoldAttachMetres{0.088f, 0.028f, 0.011f};

namespace gripfit {

inline float Dot(const NiPoint3& a, const NiPoint3& b) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline NiPoint3 Cross(const NiPoint3& a, const NiPoint3& b) {
	return NiPoint3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline NiPoint3 Unit(const NiPoint3& v) {
	return v * (1.0f / math::Sqrt(v.LengthSquared()));
}

// A frame from its three axes, as the matrix's columns.
inline NiMatrix33 Columns(const NiPoint3& x, const NiPoint3& y, const NiPoint3& z) {
	NiMatrix33 m;
	m.data[0][0] = x.x;
	m.data[1][0] = x.y;
	m.data[2][0] = x.z;
	m.data[0][1] = y.x;
	m.data[1][1] = y.y;
	m.data[2][1] = y.z;
	m.data[0][2] = z.x;
	m.data[1][2] = z.y;
	m.data[2][2] = z.z;
	return m;
}

inline NiMatrix33 Transposed(const NiMatrix33& m) {
	NiMatrix33 out;
	for (int row = 0; row < 3; ++row) {
		for (int col = 0; col < 3; ++col) {
			out.data[row][col] = m.data[col][row];
		}
	}
	return out;
}

// OpenVR's axes (x right, y up, z back) to the controller's as the hand
// calibration has them (x right, y forward, z up - vr::FromOpenXR).
inline NiPoint3 FromOpenVR(float x, float y, float z) {
	return NiPoint3{x, -z, y};
}

}  // namespace gripfit

// The hold as a frame in the hand bone: columns the knuckles, the blade, the
// back of the hand - the blade as read, the knuckles squared to it.
inline NiMatrix33 SwordHoldInBone() {
	const NiPoint3 blade = gripfit::Unit(kHoldBlade);
	const NiPoint3 knuckles = gripfit::Unit(kHoldKnuckles - blade * gripfit::Dot(kHoldKnuckles, blade));
	return gripfit::Columns(knuckles, blade, gripfit::Cross(knuckles, blade));
}

// ----------------------------------------------------- A controller's grip

// Where a fist holds a controller, in the controller's axes (x right, y
// forward, z up): columns the way out of the knuckles, the fist's axis (little
// finger to thumb) and the way from the palm to the back of a right hand; and
// the fist's middle from the tracked origin.
struct ControllerGrip {
	NiMatrix33 axes = NiMatrix33::Identity();
	NiPoint3 originMetres{0.0f, 0.0f, 0.0f};
};

// VRComponentProperty_IsStatic: the component does not move with a button.
inline constexpr UInt32 kComponentStatic = 1;
// A grip pose is believed when it reads like one: a fist's axis within 60
// degrees of the controller's forward, the palm's axis within 60 of its right,
// and the fist's middle within 30 cm of the tracked origin.
inline constexpr float kGripLeastAlong = 0.5f;
inline constexpr float kGripMostMetres = 0.30f;
inline constexpr float kGripFrameSlack = 0.02f;

// A render model component's tracking-to-component-local transform (the rows
// of an HmdMatrix34, OpenVR's axes) as a grip - or not one: a component that
// moves with a button (the Rift CV1's "grip" is its grip button, turned 94
// degrees), a frame that is no rotation, or a pose no fist could have.
inline bool ControllerGripFromComponent(const float m[3][4], UInt32 properties, ControllerGrip& out) {
	if ((properties & kComponentStatic) == 0) {
		return false;
	}
	const NiPoint3 x = gripfit::FromOpenVR(m[0][0], m[1][0], m[2][0]);
	const NiPoint3 y = gripfit::FromOpenVR(m[0][1], m[1][1], m[2][1]);
	const NiPoint3 z = gripfit::FromOpenVR(m[0][2], m[1][2], m[2][2]);
	const NiPoint3 origin = gripfit::FromOpenVR(m[0][3], m[1][3], m[2][3]);
	const auto about = [](float value, float wanted) {
		const float off = value - wanted;
		return off < kGripFrameSlack && off > -kGripFrameSlack;  // false for a number that is none
	};
	const bool frame = about(x.LengthSquared(), 1.0f) && about(y.LengthSquared(), 1.0f) && about(z.LengthSquared(), 1.0f) &&
	                   about(gripfit::Dot(x, y), 0.0f) && about(gripfit::Dot(y, z), 0.0f) &&
	                   about(gripfit::Dot(z, x), 0.0f) && about(gripfit::Dot(gripfit::Cross(x, y), z), 1.0f);
	if (!frame || !(-z.y >= kGripLeastAlong) || !(x.x >= kGripLeastAlong) ||
	    !(origin.LengthSquared() <= kGripMostMetres * kGripMostMetres)) {
		return false;
	}
	out.axes = gripfit::Columns(y * -1.0f, z * -1.0f, x);
	out.originMetres = origin;
	return true;
}

// The same grip on the other hand's controller: the mirror image in the
// controller's x. The knuckles, the fist's axis and its middle mirror; the
// third axis keeps pointing to the wearer's right (OpenXR: into the right
// palm, out of the left), so the frame stays a rotation.
inline ControllerGrip OtherHandsGrip(const ControllerGrip& grip) {
	ControllerGrip out = grip;
	for (int col = 0; col < 2; ++col) {
		out.axes.data[0][col] = -grip.axes.data[0][col];
	}
	out.axes.data[1][2] = -grip.axes.data[1][2];
	out.axes.data[2][2] = -grip.axes.data[2][2];
	out.originMetres.x = -grip.originMetres.x;
	return out;
}

// ------------------------------------------------------------- The fit

// One hand's six keys: [Hands] <Side>HandRoll/Pitch/Yaw in degrees and
// <Side>HandGripX/Y/Z in metres.
struct HandFitValues {
	float roll = 0.0f;
	float pitch = 0.0f;
	float yaw = 0.0f;
	NiPoint3 grip{0.0f, 0.0f, 0.0f};
};

inline bool SameFit(const HandFitValues& a, const HandFitValues& b) {
	return a.roll == b.roll && a.pitch == b.pitch && a.yaw == b.yaw && a.grip.x == b.grip.x &&
	       a.grip.y == b.grip.y && a.grip.z == b.grip.z;
}

// The fit that puts a hand into its controller's grip: the held sword's blade
// along the fist's axis, its edge out of the knuckles, its handle in the
// fist's middle. `grip` is the grip of the controller that plays the hand,
// `leftHand` which hand's keys are asked for, `rolesSwapped` left-handed play
// (the right hand's role on the left controller, drawn mirrored - BonePin.h
// "The mirror": the keys hold the right-hander's fit, so the controller is
// taken as its mirror image). The left hand's bone is the right's mirrored in
// its z, its fit the right's on the mirrored controller turned over the same
// way - as the built-in 180/0/90 is 0/0/90's. The own grip is on top of the
// shared one (HandGripForwardMetres/UpMetres).
inline HandFitValues HandFitFromGrip(const ControllerGrip& grip, bool leftHand, bool rolesSwapped,
                                     const NiPoint3& sharedGripMetres) {
	const ControllerGrip asPlayed = rolesSwapped ? OtherHandsGrip(grip) : grip;
	const ControllerGrip asRight = leftHand ? OtherHandsGrip(asPlayed) : asPlayed;
	NiMatrix33 calibration = asRight.axes * gripfit::Transposed(SwordHoldInBone());
	NiPoint3 place = asRight.originMetres - calibration * kHoldAttachMetres;
	if (leftHand) {
		// M * C * F: the controller's x and the bone's z turned over.
		for (int col = 0; col < 3; ++col) {
			calibration.data[0][col] = -calibration.data[0][col];
		}
		for (int row = 0; row < 3; ++row) {
			calibration.data[row][2] = -calibration.data[row][2];
		}
		place.x = -place.x;
	}
	HandFitValues fit;
	CalibrationAngles(calibration, fit.roll, fit.pitch, fit.yaw);
	fit.grip = place - sharedGripMetres;
	return fit;
}

// ----------------------------------------------------- Whose fit a hand has

// A hand's place between the controller's grip and a fit of its own. `fit` is
// what the controller asks for once it is `known`; `applied` what the hand was
// last given from a controller, and `onFit` whether it still has exactly that.
struct GripFitSlot {
	bool known = false;
	HandFitValues fit;
	bool onFit = false;
	HandFitValues applied;
};

enum class GripFitAction {
	None,
	Apply,    // the hand takes `fit` (the caller writes it; nothing is saved)
	SaveOwn,  // the player changed a hand that was on the controller's grip: all six keys are his now
};

// One frame of it, from the hand's six values as they are and the built-in
// ones. A hand at the built-in values has no fit of its own - never fitted,
// "reset both hands", or the INI read again - and takes its controller's as
// soon as that is known. A hand on the controller's grip follows it to
// another controller. A hand changed from it by hand - a settings row stepped
// - is the player's from then on, and since such a step saves one key of six,
// all six are saved once. Any other fit is left alone.
inline GripFitAction StepGripFit(GripFitSlot& slot, const HandFitValues& live, const HandFitValues& builtIn) {
	const bool stillOnFit = slot.onFit && SameFit(live, slot.applied);
	if (SameFit(live, builtIn) || (stillOnFit && slot.known && !SameFit(slot.applied, slot.fit))) {
		slot.onFit = slot.known;
		if (!slot.known) {
			return GripFitAction::None;
		}
		slot.applied = slot.fit;
		return SameFit(live, slot.fit) ? GripFitAction::None : GripFitAction::Apply;
	}
	if (slot.onFit && !stillOnFit) {
		slot.onFit = false;
		return GripFitAction::SaveOwn;
	}
	return GripFitAction::None;
}

// ------------------------------------------------- Asking the controller

// When a hand's controller is asked for its grip: once per device in that
// hand, at once - the same frame its first pin is placed. A controller whose
// render model SteamVR does not name yet is asked again every
// kGripAskEveryFrames, kGripAskTries times; one with a name is asked once.
inline constexpr UInt32 kNoGripDevice = 0xFFFFFFFF;
inline constexpr UInt32 kGripAskEveryFrames = 90;
inline constexpr UInt32 kGripAskTries = 40;

enum class GripAnswer {
	NoModel,      // the controller's render model has no name yet
	NoComponent,  // named, with no grip pose that reads like one
	Found,
};

struct GripAsk {
	UInt32 device = kNoGripDevice;
	bool rolesSwapped = false;
	UInt32 wait = 0;
	UInt32 triesLeft = 0;
};

// Whether to ask this frame. Another device in the hand, or the roles
// swapped, starts over.
inline bool GripAskDue(GripAsk& ask, UInt32 device, bool rolesSwapped) {
	if (device == kNoGripDevice) {
		return false;
	}
	if (device != ask.device || rolesSwapped != ask.rolesSwapped) {
		ask.device = device;
		ask.rolesSwapped = rolesSwapped;
		ask.wait = 0;
		ask.triesLeft = kGripAskTries;
	}
	if (ask.triesLeft == 0) {
		return false;
	}
	if (ask.wait > 0) {
		--ask.wait;
		return false;
	}
	return true;
}

// The answer noted; true when it was the last one (found, none, or given up).
inline bool NoteGripAnswer(GripAsk& ask, GripAnswer answer) {
	if (answer == GripAnswer::NoModel && ask.triesLeft > 1) {
		--ask.triesLeft;
		ask.wait = kGripAskEveryFrames;
		return false;
	}
	ask.triesLeft = 0;
	return true;
}

// ------------------------------------------------- The first-fit guide

// What is known of a hand's fit once its controller was asked.
enum class GripFitState : UInt8 {
	Unknown,  // no controller has answered for this hand yet
	OnGrip,   // the hand lies in its controller's own grip
	Without,  // settled, and not in it: no grip pose to take, or values of its own
};

inline GripFitState GripFitStateOf(const GripAsk& ask, const GripFitSlot& slot) {
	if (slot.onFit) {
		return GripFitState::OnGrip;
	}
	return ask.device != kNoGripDevice && ask.triesLeft == 0 ? GripFitState::Without : GripFitState::Unknown;
}

// Whether the hands count as fitted for the guide that opens by itself
// (ui::FirstHandFitDue): a fit kept in the window, or - an older fit, from
// before the window - a hand with a grip of its own, which a grip taken from
// the controller is not. With neither, the guide is due only for a hand that
// is known to lie outside its controller's grip: hands in their controllers'
// grips need no fitting (Nadi, 2026-12-03: fits by eye made it worse), and
// while a controller has not answered the guide waits rather than open over a
// hand about to move.
inline bool HandsCountFitted(bool handsAdjusted, bool rightOwnGrip, bool leftOwnGrip, GripFitState right,
                             GripFitState left) {
	if (handsAdjusted || (rightOwnGrip && right != GripFitState::OnGrip) ||
	    (leftOwnGrip && left != GripFitState::OnGrip)) {
		return true;
	}
	return right != GripFitState::Without && left != GripFitState::Without;
}

}  // namespace obvr::game
