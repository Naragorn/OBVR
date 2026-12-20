#pragma once

// Holding a two-handed weapon with both hands (the tester, 2026-09-30: "bei 2
// händern mit der linken hand meine hand an das schwert/axt/whatever
// andocken kann mit grip und so zweihändig halte").
//
// The weapon hand - the game's right hand, the dominant controller (the
// roles swap with [Hands] LeftHanded) - holds and steers the weapon as always.
// The other grip closed on its handle - near the line of the weapon, below the
// weapon hand - takes hold, and that hand goes to the weapon, never the weapon
// to it (the tester, 2026-09-30: "sie sollte aber immer zugunsten der
// dominaten hand bleiben ... die linke hand muss dann einen sprung an den
// griff machen statt andersherum"; the build before turned the weapon onto the
// line between the hands).
//
// On the handle the hand is drawn the way the game's own two-handed animation
// holds it - its bone's pose against the weapon, fingers and all - only moved
// along the handle to where it took hold (the tester, 2026-09-30: "wir
// brauchen die vanilla hand die wirklich exakt den griff greift nur eben an
// der position die wir wollten"; the first build kept the controller's own
// hand turn at the line, and the hand floated in the handle). It does not
// jump there: over blendSeconds it moves from the controller to the handle and
// its fingers close from their own pose into the game's grip, and back the
// same way when it lets go (the tester: "sanfte bewegung der hand an den griff
// ... mit allen fingern auch die sich langsam zu einem griff formen ... ähnlich
// wie alyx"). Letting go of the grip, sheathing, or pulling the hands apart
// ends it.
//
// Distances along the weapon are game units along its axis (the Weapon
// node's +y), from the right palm, negative towards the pommel.
//
// Pure, covered by two_hand_test.

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::vr {

struct TwoHandSettings {
	bool enabled = true;
	// The left hand takes hold within this many game units of the weapon's
	// line (70 a metre)...
	float reachUnits = 12.0f;
	// ...below the right hand, at least minUnits and, when the handle could
	// not be measured, at most behindUnits. minUnits was 5: on a one-hander
	// the left controller closes right beside the right one, and the tester's
	// run refused it at 5 and 1 units down (2026-09-30).
	float behindUnits = 25.0f;
	float minUnits = 2.0f;
	// The hand this far from the handle while holding it: let go. 0: never -
	// the hand is locked on the handle until its grip opens (the tester,
	// 2026-09-30 16:23: "sobald man das schwert mit links hält gerne noch
	// stärker locken an das schwert sodass beim schwingen nicht der griff
	// verloren wird"; both of that run's lets go by distance came right after
	// a swing, at 30 units).
	float slackUnits = 0.0f;
	// The handle measured from the weapon's model: the left palm stays this far
	// inside its pommel end (half a hand), and a grip up to overhangUnits past
	// the end still takes the handle (it is put on the end). A hand's width:
	// two controllers sit no closer than that, so on a one-hander's short
	// handle the left controller closes past the pommel (the harness,
	// 2026-09-30: 13 units down against a pommel 9.5 down).
	float endInsetUnits = 3.0f;
	float overhangUnits = 10.0f;
	// How long the hand takes from the controller to the handle, and back.
	// 0: at once.
	float blendSeconds = 0.2f;
	// The hand coming near the handle with its grip open already takes the
	// grip's shape, more the nearer it is (the tester, 2026-09-30: "je näher
	// ich komme umso mehr geht die ingame hand schonmal in die passende
	// handposition" - the way Half-Life: Alyx shapes a hand before it
	// closes): nothing from preshapeUnits away from the handle, all of it at
	// preshapeNearUnits. 0: off.
	float preshapeUnits = 18.0f;
	float preshapeNearUnits = 3.0f;
	// A grip reading open for less than this does not let go (TwoHandHolds).
	float releaseSeconds = 0.12f;
	// One-handers can be held with both hands too (the tester, 2026-09-30:
	// "ist es möglich den 2 hand auf auf einhänder zu haben?").
	bool oneHanders = true;
	// While held, the hand slides along the handle with its controller (the
	// tester, 2026-09-30: "bisher ist die linke hand ja immer an einer
	// bestimmten position am griff. ist es möglich diesen auch abhängig vom
	// left conrtoller zu haben?"), while the left trigger is held - as in
	// Blade & Sorcery; let go of the trigger and the hand stays where it is
	// (the tester, 2026-09-30: "das nur passiert wenn man auch während dem
	// halten trigger drückt und hält. beim trigger loslassen klebt die hand
	// dann fest"). Off, it never slides.
	bool slide = true;
};

// Whether the held hand slides along the handle this frame (slide).
inline bool TwoHandSlides(const TwoHandSettings& s, bool leftTriggerDown) { return s.slide && leftTriggerDown; }

// The way from the controller to the handle, 0 to 1: up while held, down
// after, by the frame's share of blendSeconds.
inline float StepTwoHandBlend(float current, bool held, float dtSeconds, const TwoHandSettings& s) {
	if (!(s.blendSeconds > 0.0f)) {
		return held ? 1.0f : 0.0f;
	}
	const float step = dtSeconds > 0.0f ? dtSeconds / s.blendSeconds : 0.0f;
	const float next = held ? current + step : current - step;
	return next < 0.0f ? 0.0f : (next > 1.0f ? 1.0f : next);
}

// That way eased: starting and arriving gently (smoothstep), the share of the
// handle's pose the hand and its fingers take.
inline float TwoHandBlendWeight(float blend) {
	const float t = blend < 0.0f ? 0.0f : (blend > 1.0f ? 1.0f : blend);
	return t * t * (3.0f - 2.0f * t);
}

// The share once held: from where the approach had already shaped the hand
// (`floor`, PreshapeWeight when the grip closed) the rest of the way, so
// closing the grip near the handle does not drop the hand back first.
inline float HeldWeight(float floor, float blend) {
	const float f = floor < 0.0f ? 0.0f : (floor > 1.0f ? 1.0f : floor);
	return f + (1.0f - f) * TwoHandBlendWeight(blend);
}

// How much of the grip's shape a hand `distanceUnits` from the handle takes
// while its grip is open (preshapeUnits): eased, 0 far off, 1 at the handle.
inline float PreshapeWeight(const TwoHandSettings& s, float distanceUnits) {
	if (!s.enabled || !(s.preshapeUnits > s.preshapeNearUnits) || !(distanceUnits == distanceUnits)) {
		return 0.0f;
	}
	return TwoHandBlendWeight((s.preshapeUnits - distanceUnits) / (s.preshapeUnits - s.preshapeNearUnits));
}

// The game's own left hand on a two-hander, read from its first-person
// two-handed animation while the left hand is not held: the left hand bone's
// rotation and position in the Weapon node's frame (game units, not scaled),
// and where the two palms sit along the weapon's axis. In the game's
// twohandidle.kf the left hand bone sits 8.3 units down the axis from the
// Weapon node and 6.8 from it, the right one 2.1 down (read with pyffi,
// 2026-09-30): the left hand right under the right one, around the handle.
struct VanillaGrip {
	bool valid = false;
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
	float leftPalmAxial = 0.0f;   // in the weapon's frame, from the Weapon node
	float rightPalmAxial = 0.0f;
	float leftPalmLateral = 0.0f;  // the left palm's distance from the axis
	// The left palm's place along the weapon from the right palm: where the
	// animation puts the hand, and the highest the left hand is put.
	float Below() const { return leftPalmAxial - rightPalmAxial; }
};

// The same grip read from the game's files: _1stperson\twohandidle.kf's
// first key, the arm chains and the Weapon node composed with pyffi
// (2026-09-30). Its palm 7.0 below the right one is what the game showed
// live every time (the log's "the game's own hand at 7.0"), which is the
// check that the file was read the way the engine reads it. Used until the
// animation has been read this session - and for one-handers, whose own
// animation keeps the left hand at the side: the Weapon node hangs on the
// right hand the same way for both (its key 6.17 1.99 0.76 in onehandidle.kf
// and twohandidle.kf alike).
inline VanillaGrip GameGripFromFiles() {
	VanillaGrip g;
	g.valid = true;
	const float rot[3][3] = {{0.152203f, -0.98826f, 0.013307f}, {-0.00173f, -0.01373f, -0.999904f}, {0.988348f, 0.152165f, -0.0038f}};
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			g.rot.data[r][c] = rot[r][c];
		}
	}
	g.pos = NiPoint3{1.461f, -8.339f, -6.645f};
	g.leftPalmAxial = -7.888f;
	g.rightPalmAxial = -0.881f;
	g.leftPalmLateral = 3.83f;
	return g;
}

// How close to the weapon's axis the game's own left palm has to be for its
// pose to count as holding the handle - a fist's half-width and a little.
// Not [Hands] TwoHandReachUnits (how close the player's hand has to come):
// widened to 60 for a harness run, that let a frame of the draw animation
// with the palm 29 units off the axis pass as the game's grip (2026-09-30).
inline constexpr float kGamePalmOnHandleUnits = 9.0f;

// From the world poses of this frame's animation: the weapon node, the left
// hand bone, and the two palms (PalmCentre of each hand and its middle
// finger). Valid only when it looks like the animation holds the handle with
// both hands: the left palm within `reachUnits` of the axis and below the
// right palm - an animation with the left hand elsewhere gives nothing.
// Read in the weapon's frame through its true inverse: the first-person
// skeleton carries the player's race build (PlayerCharacter::Load3D
// 0x00667BE0 turns its root by diag(weight, weight, height),
// TESObjectREFR::MultipleMatrixByRace 0x004D7C50), and the transpose read the
// grip with the build squared - the left hand put that far off the handle.
inline VanillaGrip VanillaGripFrom(const NiMatrix33& weaponRot, const NiPoint3& weaponPos, const NiMatrix33& leftRot,
                                   const NiPoint3& leftPos, const NiPoint3& leftPalm, const NiPoint3& rightPalm,
                                   float reachUnits) {
	const NiMatrix33 inverse = InverseMatrix(weaponRot);
	VanillaGrip g;
	g.rot = inverse * leftRot;
	g.pos = inverse * (leftPos - weaponPos);
	const NiPoint3 left = inverse * (leftPalm - weaponPos);
	const NiPoint3 right = inverse * (rightPalm - weaponPos);
	g.leftPalmAxial = left.y;
	g.rightPalmAxial = right.y;
	g.leftPalmLateral = math::Sqrt(left.x * left.x + left.z * left.z);
	g.valid = g.leftPalmLateral <= reachUnits && g.leftPalmAxial < g.rightPalmAxial;
	return g;
}

// The handle below the right hand, along the weapon from the right palm
// (negative, towards the pommel): from the model's pommel end, measured
// (AxialExtentOf) and inset, to where the game's own left hand holds it -
// right under the right hand (the tester, 2026-09-30: "wenn wir irgendwo
// andocken können müssen wir aufpassen das es zum griff der klinge passt ...
// und ich nicht irgendwo in der luft dann halte"). A handle with no room below
// the game's own left hand - a one-hander's - is the one place at its pommel
// end: the left hand cups the pommel. Invalid when the model was not measured:
// the hand is then put where the game has it.
//
// A staff is a handle all along: above the right hand too, from a fist's width
// past it (the game's own hand's distance below it, mirrored) to the far end,
// inset. The tester, 2026-09-30, on a staff: "bei dem habe ich keine freie
// Wahl wo ich den anfassen will mit links. scheint nur einen ort zu geben" -
// the log had the left grip close 24 to 35 units above the right palm, all
// refused as the blade, and the one grip below put 7 units under the right
// hand.
struct HandleSpan {
	bool valid = false;
	float low = 0.0f;   // the pommel end, inset
	float high = 0.0f;  // the game's own left hand, right under the right one
	bool above = false;       // a staff: the shaft above the right hand too
	float aboveLow = 0.0f;    // a fist's width above the right palm
	float aboveHigh = 0.0f;   // the far end, inset
	// The handle above the right hand when that hand holds the weapon lower
	// than its grip (a weapon handed over is kept where the taking hand held
	// it, free-weapons-spec 5.16): from a fist's width above the palm up to
	// where the grip has a hand. A handle, not the blade (OnUpperGrip).
	bool upper = false;
	float upperLow = 0.0f;
	float upperHigh = 0.0f;
};

// Whether `axial` above the right hand is on the weapon's upper grip
// (HandleSpan::above: the blade half-swording, a haft choked up, a staff's
// shaft), not on the handle above a hand held lower (HandleSpan::upper).
inline bool OnUpperGrip(const HandleSpan& h, float axial) {
	return h.valid && h.above && axial > 0.0f && axial >= h.aboveLow - 1e-3f;
}

// `heldBelow`: how far the right hand holds the weapon below its grip
// (0 at it); more than a fist's width leaves the handle above the hand
// (HandleSpan::upper) - a staff has its shaft there anyway.
inline HandleSpan HandleSpanFor(const TwoHandSettings& s, bool measured, float pommelAxial, float highestAxial,
                                bool shaft = false, float tipAxial = 0.0f, float heldBelow = 0.0f) {
	HandleSpan h;
	if (!measured || !(pommelAxial == pommelAxial) || !(highestAxial == highestAxial)) {
		return h;
	}
	h.low = pommelAxial + s.endInsetUnits;
	h.high = highestAxial < h.low ? h.low : highestAxial;
	h.valid = true;
	if (shaft && tipAxial == tipAxial) {
		h.aboveLow = -highestAxial;
		h.aboveHigh = tipAxial - s.endInsetUnits;
		h.above = h.aboveLow > 0.0f && h.aboveHigh > h.aboveLow;
	}
	if (!h.above && heldBelow > -highestAxial) {
		h.upper = true;
		h.upperLow = -highestAxial;
		h.upperHigh = heldBelow;
	}
	return h;
}

// Where the handle's line runs: the Weapon node's axis moved across by where
// the model's shaft lies at the right hand. A sword's handle is modelled on
// the node's axis; a staff's shaft need not be (the tester, 2026-09-30, on a
// staff: "die linke hand ist nicht in einer linie vom stab zur rechten hand
// sondern greift iwo in den leeren raum"). The middle of the model's vertices
// within kShaftBandUnits of the right palm along the axis, in the node's
// frame: across the axis only (y 0). Nothing - the node's own axis - when the
// model was not measured, too few vertices lie there to trust, or the middle
// is further off than a shaft could be from the hand holding it.
inline constexpr float kShaftBandUnits = 4.0f;
// Too few vertices there: this far either side of the right palm instead.
inline constexpr float kShaftWideBandUnits = 20.0f;
inline constexpr UInt32 kShaftMinVertices = 8;
inline constexpr float kShaftMaxOffUnits = 15.0f;

inline NiPoint3 ShaftOffset(bool measured, UInt32 bandVertices, const NiPoint3& bandCentreInNode) {
	const NiPoint3 none{0.0f, 0.0f, 0.0f};
	if (!measured || bandVertices < kShaftMinVertices) {
		return none;
	}
	const NiPoint3 across{bandCentreInNode.x, 0.0f, bandCentreInNode.z};
	const float off = across.x * across.x + across.z * across.z;
	if (!(off == off) || off > kShaftMaxOffUnits * kShaftMaxOffUnits) {
		return none;
	}
	return across;
}

// Where a point lies against a line through `origin` along the unit vector
// `dir`: how far along it (`axial`, negative behind) and how far from it.
inline void AxialLateral(const NiPoint3& point, const NiPoint3& origin, const NiPoint3& dir, float& axial,
                         float& lateral) {
	const NiPoint3 d = point - origin;
	axial = d.x * dir.x + d.y * dir.y + d.z * dir.z;
	const NiPoint3 off = d - dir * axial;
	lateral = math::Sqrt(off.LengthSquared());
}

struct TwoHandState {
	bool active = false;
	float distance = 0.0f;    // between the controllers when it took hold
	float handAxial = 0.0f;   // where the left palm is put, from the right palm
	float openSeconds = 0.0f;  // how long the grip has been open while held
	float farSeconds = 0.0f;   // how long the hand has been off the handle while held
};

// Whether the left grip, closing now at `axial` along the weapon from the
// right hand and `lateral` from its line, takes hold of the handle: below the
// right hand, down to the measured handle's end (or up to overhangUnits past
// it), else down to behindUnits. Above the right hand is the blade - but a
// staff's shaft (HandleSpan::above), up to overhangUnits past its far end.
inline bool TwoHandTakes(const TwoHandSettings& s, bool twoHandedDrawn, bool leftGripClosedNow, float axial,
                         float lateral, const HandleSpan& handle = HandleSpan{}) {
	if (!s.enabled || !twoHandedDrawn || !leftGripClosedNow || !(lateral <= s.reachUnits)) {
		return false;
	}
	if (handle.valid && (handle.above || handle.upper) && axial >= s.minUnits) {
		return axial <= (handle.above ? handle.aboveHigh : handle.upperHigh) + s.overhangUnits;
	}
	if (!(axial <= -s.minUnits)) {
		return false;
	}
	return handle.valid ? axial >= handle.low - s.overhangUnits : axial >= -s.behindUnits;
}

// Contact can stop the empty hand at the blade before the handle is tested.
// Retry only on the closing edge, with the same handle limits.
inline bool TakeAtController(const TwoHandSettings& settings, bool drawn, bool closed, const HandleSpan& handle,
                             const NiPoint3& controller, const NiPoint3& origin, const NiPoint3& axis,
                             float& axial, float& lateral) {
	float along, away;
	AxialLateral(controller, origin, axis, along, away);
	if (!TwoHandTakes(settings, drawn, closed, along, away, handle)) {
		return false;
	}
	axial = along;
	lateral = away;
	return true;
}

inline float ClampedTo(float value, float low, float high) {
	return value < low ? low : (value > high ? high : value);
}

// Where on the handle the left palm is put, from the right palm: where it
// closed, kept on the measured handle - on a staff on the side of the right
// hand it closed on; where the game's own left hand holds it (`gameAxial`)
// when the handle was not measured.
inline float LeftHandAxial(const HandleSpan& handle, float axial, float gameAxial) {
	if (!handle.valid) {
		return gameAxial;
	}
	// Above a hand held lower: the handle there, or past the guard the blade,
	// whichever the hand closed nearer to.
	if (handle.upper && axial > 0.0f && (!handle.above || axial < 0.5f * (handle.upperHigh + handle.aboveLow))) {
		return ClampedTo(axial, handle.upperLow, handle.upperHigh);
	}
	if (handle.above && axial > 0.0f) {
		return ClampedTo(axial, handle.aboveLow, handle.aboveHigh);
	}
	return ClampedTo(axial, handle.low, handle.high);
}

// Where along the weapon the hand that took it over holds it
// (free-weapons-spec 5.16), from the old weapon hand's palm, units (below
// negative): the weapon stays where that hand held it, not hung at its own
// grip in it (Nadi in the headset 2026-11-23: "die hand wandert dann an den
// griff"). From the two-hand hold, where the hold had the hand; the other
// hand closed on the weapon, where it closed, on the handle between its end
// and the grip. 0 (at the grip) when no weapon was carried over (a draw with
// that hand, a torch or a shield handed over) or nothing was read.
inline float HandoverHoldAxial(bool sameWeaponDrawn, bool inTwoHandHold, float holdAxial, bool otherClosed,
                               float otherAxial, const HandleSpan& handle) {
	if (!sameWeaponDrawn) {
		return 0.0f;
	}
	if (inTwoHandHold) {
		return holdAxial == holdAxial ? holdAxial : 0.0f;
	}
	if (!otherClosed || !handle.valid || !(otherAxial == otherAxial)) {
		return 0.0f;
	}
	return ClampedTo(otherAxial, handle.low, 0.0f);
}

// The weapon node's local place moved along its own axis so the hand holds it
// `axial` from its grip (HandoverHoldAxial): -axial along the node's y, in
// its parent's units (a parent scale of 0 or less taken as 1).
inline NiPoint3 HeldAlongLocalPos(const NiMatrix33& localRot, const NiPoint3& localPos, float axial,
                                  float parentScale) {
	const float scale = parentScale > 1e-3f ? parentScale : 1.0f;
	return localPos - localRot * NiPoint3{0.0f, axial / scale, 0.0f};
}

// Where the hand sliding along the handle (the trigger held) is put: as
// LeftHandAxial, but kept on the side of the right hand it holds - it does
// not slide through the right hand.
inline float SlideAxial(const HandleSpan& handle, float heldAxial, float axial, float gameAxial) {
	if (!handle.valid) {
		return gameAxial;
	}
	if (handle.upper && heldAxial > 0.0f && !OnUpperGrip(handle, heldAxial)) {
		return ClampedTo(axial, handle.upperLow, handle.upperHigh);
	}
	if (handle.above && heldAxial > 0.0f) {
		return ClampedTo(axial, handle.aboveLow, handle.aboveHigh);
	}
	return ClampedTo(axial, handle.low, handle.high);
}

inline void StartTwoHand(TwoHandState& t, float axial, float handAxial) {
	t.active = true;
	t.distance = axial < 0.0f ? -axial : axial;
	t.handAxial = handAxial;
}

// Whether it still holds this frame; ends it when not (where the hand was put
// is kept, for the way back to the controller).
//
// The grip may open for less than releaseSeconds and close again without
// letting go: the tester, 2026-09-30, "dann verliert die linke hand manchmal
// den grip, kann auch an meinen alten controller liegen" - every one of those
// lets go was the grip reading open (the log), so a grip that flickers open
// for a frame or two is held through. `handleUnits` is how far the hand is
// from the handle (NearestOnHandle): further than slackUnits for as long as
// releaseSeconds, it lets go - the tester's next run (2026-09-30) let go three
// times off the handle, right after swings, where a tracking jump of an old
// controller lasts a frame or two. With slackUnits 0 (the default) the hand
// stays locked on however far its controller swings away.
inline bool TwoHandHolds(TwoHandState& t, const TwoHandSettings& s, bool twoHandedDrawn, bool leftGripDown,
                         float handleUnits, float dtSeconds) {
	if (!t.active) {
		return false;
	}
	if (leftGripDown) {
		t.openSeconds = 0.0f;
	} else if (dtSeconds > 0.0f) {
		t.openSeconds += dtSeconds;
	}
	const bool locked = !(s.slackUnits > 0.0f);
	const bool closeBy = locked || (handleUnits == handleUnits && handleUnits <= s.slackUnits);
	if (closeBy) {
		t.farSeconds = 0.0f;
	} else if (dtSeconds > 0.0f) {
		t.farSeconds += dtSeconds;
	}
	const bool gripHeld = leftGripDown || t.openSeconds < s.releaseSeconds;
	const bool onHandle = closeBy || (handleUnits == handleUnits && t.farSeconds < s.releaseSeconds);
	const bool held = s.enabled && twoHandedDrawn && gripHeld && onHandle;
	if (!held) {
		t.active = false;
		t.openSeconds = 0.0f;
		t.farSeconds = 0.0f;
	}
	return held;
}

// Whether the weapon drawn is one both hands can hold: a two-hander, or a
// one-hander when oneHanders is on.
inline bool TwoHandWeapon(const TwoHandSettings& s, bool twoHander, bool oneHander) {
	return twoHander || (oneHander && s.oneHanders);
}

inline NiMatrix33 Transposed(const NiMatrix33& m) {
	NiMatrix33 t{};
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			t.data[r][c] = m.data[c][r];
		}
	}
	return t;
}

// The bones read before this frame's pins are the animation's, and the
// first-person skeleton carries the player's race build (VanillaGripFrom): so
// the three below take a world matrix back by its true inverse
// (game/NiMath.h InverseMatrix). The transpose read every place with the build
// squared; for a rotation the two are one.

// The weapon's blade (the Weapon node's +y) in the hand bone's own frame: fixed
// by the skeleton, the node hanging under the hand, so the pinned hand carries
// it wherever the controller puts it.
inline NiPoint3 BladeInHand(const NiMatrix33& handWorld, const NiMatrix33& weaponWorld) {
	return InverseMatrix(handWorld) * (weaponWorld * NiPoint3{0.0f, 1.0f, 0.0f});
}

// Where a world point lies along the Weapon node's axis (+y), in the node's own
// frame with its scale kept - (p - node) . AxialReading(rot) - which is where the
// pinned weapon puts it along its axis: the second row of the node's inverse
// (for a rotation, its second column).
inline NiPoint3 AxialReading(const NiMatrix33& nodeWorld) {
	const NiMatrix33 inverse = InverseMatrix(nodeWorld);
	return NiPoint3{inverse.data[1][0], inverse.data[1][1], inverse.data[1][2]};
}

// A world point in the Weapon node's own frame, its scale kept as AxialReading's.
inline NiPoint3 InNodeFrame(const NiMatrix33& nodeWorld, const NiPoint3& nodePos, const NiPoint3& world) {
	return InverseMatrix(nodeWorld) * (world - nodePos);
}

// The smallest rotation that turns the unit vector `from` onto the unit
// vector `to` (Rodrigues). Opposite vectors turn half round an axis across
// `from`; a vector of no length leaves everything as it is.
inline NiMatrix33 RotationBetween(const NiPoint3& from, const NiPoint3& to) {
	const float fl = math::Sqrt(from.LengthSquared());
	const float tl = math::Sqrt(to.LengthSquared());
	if (!(fl > 1e-6f) || !(tl > 1e-6f)) {
		return NiMatrix33::Identity();
	}
	const NiPoint3 a = from * (1.0f / fl);
	const NiPoint3 b = to * (1.0f / tl);
	const float c = a.x * b.x + a.y * b.y + a.z * b.z;
	const NiPoint3 v{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
	if (c < -0.9999f) {
		// Half round an axis across `a`.
		NiPoint3 axis = (a.x < 0.9f && a.x > -0.9f) ? NiPoint3{0.0f, -a.z, a.y} : NiPoint3{a.z, 0.0f, -a.x};
		axis = axis * (1.0f / math::Sqrt(axis.LengthSquared()));
		NiMatrix33 m{};
		const float u[3] = {axis.x, axis.y, axis.z};
		for (int r = 0; r < 3; ++r) {
			for (int col = 0; col < 3; ++col) {
				m.data[r][col] = 2.0f * u[r] * u[col] - (r == col ? 1.0f : 0.0f);
			}
		}
		return m;
	}
	const float k = 1.0f / (1.0f + c);
	NiMatrix33 m{};
	m.data[0][0] = c + v.x * v.x * k;
	m.data[0][1] = v.x * v.y * k - v.z;
	m.data[0][2] = v.x * v.z * k + v.y;
	m.data[1][0] = v.y * v.x * k + v.z;
	m.data[1][1] = c + v.y * v.y * k;
	m.data[1][2] = v.y * v.z * k - v.x;
	m.data[2][0] = v.z * v.x * k - v.y;
	m.data[2][1] = v.z * v.y * k + v.x;
	m.data[2][2] = c + v.z * v.z * k;
	return m;
}

// The left hand bone's world pose on the handle: the game's grip - the
// handle through the fist where the game's hand has it - at `handAxial`
// along the weapon, turned round the handle as the player's own hand is
// turned (`handRot`, the bone where the controller alone would put it).
//
// The tester, 2026-09-30: "die linke hand hat eine ausrichtung vom controller.
// wir zwingen aber die ingame hand an die waffe mit bestimmter position und
// angle ... Das fühlt sich schlecht an. daher fix die ingame hand bleibt beim
// gleichen angle wie die controller hand". A fist round a handle can turn
// round the handle and nothing else without letting go of it: so the hand
// keeps the controller's turn, and is only tilted - the smallest turn - until
// the handle it would hold lies along the weapon. Held as the game holds it,
// that is no tilt and the game's pose exactly.
struct LeftHandPose {
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
};

inline LeftHandPose LeftHandOnHandle(const VanillaGrip& grip, float handAxial, const NiMatrix33& weaponRot,
                                     const NiPoint3& weaponPos, const NiMatrix33& handRot, float rightPalmAxial) {
	const NiPoint3 up{0.0f, 1.0f, 0.0f};
	// A rotation: two bones of one skeleton, its build cancelled (VanillaGripFrom).
	const NiMatrix33 gripToHand = Transposed(grip.rot);
	// The handle's direction and the way from the bone to the handle's line,
	// both in the hand bone's own frame (the game's grip).
	const NiPoint3 handleInHand = gripToHand * up;
	const NiPoint3 toLineInHand = gripToHand * NiPoint3{-grip.pos.x, 0.0f, -grip.pos.z};
	const NiPoint3 axis = weaponRot * up;
	// A fist holds the handle either way round: a hand turned more than a
	// quarter round from the game's grip - the other way up on a staff - is
	// tilted onto the handle the other way, not turned half round.
	const NiPoint3 handle = handRot * handleInHand;
	const bool reversed = handle.x * axis.x + handle.y * axis.y + handle.z * axis.z < 0.0f;
	const NiPoint3 along = reversed ? axis * -1.0f : axis;
	LeftHandPose p;
	p.rot = RotationBetween(handle, along) * handRot;
	// The palm at handAxial from the right palm - where it is on this weapon
	// (`rightPalmAxial` along the Weapon node's axis, measured: a staff hangs
	// 37 units lower in the hand than a sword, and put from the file's -0.9
	// the tester's left hand landed 37 units up the staff, 2026-09-30) - the
	// bone as far from it along the hand's own handle as in the game's grip.
	const NiPoint3 palm = weaponPos + axis * (rightPalmAxial + handAxial);
	const NiPoint3 onLine = palm + along * (grip.pos.y - grip.leftPalmAxial);
	p.pos = onLine - p.rot * toLineInHand;
	return p;
}

// The handle's nearest point to a hand `axial` along the weapon from the right
// hand and `lateral` from its line: on the measured handle, or the game's own
// place when it was not measured; and how far the hand is from it.
struct HandleReach {
	float axial = 0.0f;
	float distance = 0.0f;
};

inline HandleReach NearestOnHandle(const HandleSpan& handle, float gameAxial, float axial, float lateral) {
	HandleReach r;
	r.axial = LeftHandAxial(handle, axial, gameAxial);
	const float along = axial - r.axial;
	r.distance = math::Sqrt(lateral * lateral + along * along);
	return r;
}

}  // namespace obvr::vr
