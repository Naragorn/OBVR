#pragma once

// Half-swording with a two-handed sword (Nadi, 2026-11-01: "Bauen wir nun half
// swording nur bei 2 hand Schwertern. Es gibt eine neue Greifposition an der
// klinge mit links gleich wie beim griff. Mit Annäherung der hand."). The left
// hand takes the blade as it takes the handle (vr/TwoHandLogic.h): shaped on
// the way in, closed in the game's own grip, slid with the trigger held. The
// blade is a second span of the handle above the right hand
// (HandleSpan::above, a staff's way), from past the guard to short of the tip.
// Two-handed blades only (weapon type 1): not a one-hander, not a blunt
// two-hander, not a staff (whose whole shaft is a handle already).
//
// Distances are game units along the weapon from the right palm, as in
// TwoHandLogic.h.
//
// Pure, covered by half_sword_test.

#include "core/Types.h"
#include "game/HandGrip.h"
#include "game/PommelLogic.h"
#include "vr/TwoHandLogic.h"

namespace obvr::vr {

struct HalfSwordSettings {
	bool enabled = true;          // [Hands] HalfSwording
	float fromUnits = 12.0f;      // the blade from this far above the right palm (past the guard)
	float tipInsetUnits = 8.0f;   // to this far short of the tip
	// The right hand may let go and take the blade too (step 2).
	bool rightHand = true;        // [Hands] HalfSwordRightHand
	// The hilt's blow knocks down from this speed (m/s): swung on the blade's
	// lever it runs faster than a pommel, and at the pommel's 4 every blow
	// felled (Nadi, 2026-11-01: "gegner umhauen geht damit noch zu einfach").
	float hiltHardSpeed = 6.0f;   // ImpactSettings::knockdownSpeed (vr::ApplyImpact)
	// A blunt weapon's haft up to its head is a place for the hands too.
	bool chokeUp = true;          // [Hands] ChokeUp
};

// The weapon type is a two-handed blade (0 Blade1H, 1 Blade2H, 2 Blunt1H,
// 3 Blunt2H, 4 Staff, 5 Bow).
inline bool HalfSwordWeapon(const HalfSwordSettings& s, SInt32 weaponType) { return s.enabled && weaponType == 1; }

// ---- Choke-up on a blunt weapon (Nadi, 2026-11-06: "am Stiel nach oben
// greifen (choke-up). Stumpfe Waffen"): a mace's, a hammer's or an axe's haft
// above the right hand is a place for the hands as a two-handed sword's blade
// is - the other hand takes it, the right lets go and takes it further up -
// from a fist's width above the right palm up to the head
// (game/WeaponShapeLogic.h's head, where it stands out of the haft). Without a
// head read, no haft: where it ends is not known. One-handed (2) and
// two-handed (3) blunt weapons; a one-hander only where both hands may hold it
// (TwoHandOneHanders).
inline bool ChokeUpWeapon(const HalfSwordSettings& s, SInt32 weaponType) {
	return s.chokeUp && (weaponType == 2 || weaponType == 3);
}

// The haft's span above the right palm: a fist's width up, to kHaftHeadInsetUnits
// short of the head.
inline constexpr float kHaftFromUnits = 7.0f;
inline constexpr float kHaftHeadInsetUnits = 3.0f;

// The handle with the haft added above the right hand, up to the head
// (`headAxial`, from the right palm). Unchanged when the handle was not
// measured, no head was read (not a number), or the haft leaves no room.
inline HandleSpan WithHaft(HandleSpan h, float headAxial) {
	if (!h.valid || !(headAxial == headAxial)) {
		return h;
	}
	const float high = headAxial - kHaftHeadInsetUnits;
	if (!(high > kHaftFromUnits)) {
		return h;
	}
	h.above = true;
	h.aboveLow = kHaftFromUnits;
	h.aboveHigh = high;
	return h;
}

// The handle with the blade added above the right hand: from fromUnits up to
// the tip (`tipAxial`, from the right palm) less tipInsetUnits; `heldBelow`
// further up when the right hand holds the sword that far below its grip
// (HandleSpanFor). Unchanged when the handle was not measured, the tip is not
// a number, or the blade is too short to leave room between the two.
inline HandleSpan WithBlade(const HalfSwordSettings& s, HandleSpan h, float tipAxial, float heldBelow = 0.0f) {
	if (!h.valid || !(tipAxial == tipAxial)) {
		return h;
	}
	const float from = (s.fromUnits > 0.0f ? s.fromUnits : HalfSwordSettings{}.fromUnits) +
	                   (heldBelow > 0.0f ? heldBelow : 0.0f);
	const float inset = s.tipInsetUnits >= 0.0f ? s.tipInsetUnits : HalfSwordSettings{}.tipInsetUnits;
	const float high = tipAxial - inset;
	if (!(high > from)) {
		return h;
	}
	h.above = true;
	h.aboveLow = from;
	h.aboveHigh = high;
	return h;
}

// ---- Step 2: the right hand on the blade too ("Wenn man dort hält kann man
// mit rechts auch an der klinge festhalten auch mit Annäherung weiter oben.
// Wenn man dann zuhaut ist es auch taumeln und umfallen je nach speed.")
//
// The weapon hangs on the right hand (the engine's one weapon slot). With the
// left hand on the blade, the right may let go: the weapon is then carried by
// the left hand (Free) - its pose against the left hand kept from the moment
// the right let go - until the right closes again: on the blade above the left
// hand (Blade; the weapon moved in the right hand so that hand holds the blade
// there, either way round) or on the handle (Handle, the game's hold again).
// Each change moves the weapon over the two-hand grip's blendSeconds.
//
// With both hands on the blade the weapon is a club held by its blade: the
// hilt - pommel and guard - strikes as the pommel strike does (a stagger, a
// fall when hard), and the engine's blade strike is set aside (its blade is
// taken from the hand and the reach, which no longer match the weapon).

enum class RightHold : UInt8 {
	Handle,  // the game's hold: the weapon where the animation hangs it
	Free,    // the right hand open, the weapon carried by the left hand
	Blade,   // the right hand on the blade, the weapon moved in it
};

struct RightHoldState {
	RightHold hold = RightHold::Handle;
	float openSeconds = 0.0f;  // how long the right hold has read open
	float gripAxial = 0.0f;    // Blade: where the right palm holds it, from the handle's palm along the weapon
	float blend = 1.0f;        // 0 to 1: the weapon's way from its last pose to this hold's
	// Blade: the hilt ahead of the little finger (a mordhau's grip) - set where
	// the weapon is moved into the hand (vr::BladeHoldPose's `reversed`).
	bool reversed = false;
};

struct RightHoldInput {
	bool halfSwordDrawn = false;  // a two-handed sword (HalfSwordWeapon) or a haft (ChokeUpWeapon) drawn, both hands tracked
	bool leftHolds = false;       // the left hand holds the weapon (TwoHandState::active)
	float leftAxial = 0.0f;       // where, from the handle's right palm along the weapon (on the blade: OnUpperGrip)
	bool rightHold = false;       // the right hand's hold closed
	bool rightClosedNow = false;  // and closed this frame
	float rightAxial = 0.0f;      // the right palm from the handle's right palm along the weapon
	float rightLateral = 0.0f;    // and from the weapon's line
	HandleSpan handle;            // with the blade (WithBlade)
	float dt = 0.0f;
};

enum class RightHoldEvent : UInt8 {
	None,
	LetGo,       // the right opened: the left carries the weapon
	TookBlade,   // the right closed on the blade above the left hand
	TookHandle,  // the right closed on the handle again
	Missed,      // the right closed on neither
	Lost,        // nobody holds it any more: the release drops it
	Reset,       // the sword went or was sheathed: the game's hold at once
};

// A fist's width: the right hand holds the blade at least this far from the left.
inline constexpr float kRightClearOfLeftUnits = 7.0f;

// Whether the right hand opening must not let the weapon go: the left holds
// it on the blade, or carries it already.
inline bool WeaponHeldByOther(const RightHoldState& st, const RightHoldInput& in,
                              const HalfSwordSettings& s = HalfSwordSettings{}) {
	return s.rightHand && in.halfSwordDrawn && in.leftHolds &&
	       (st.hold != RightHold::Handle || OnUpperGrip(in.handle, in.leftAxial));
}

// Whether the engine's blade strike (from the hand and the reach) holds: only
// with the right hand on the handle, where the weapon is the game's.
inline bool EngineStrikes(const RightHoldState& st) { return st.hold == RightHold::Handle; }

// Whether the hilt strikes: the right hand on the blade.
inline bool HiltStrikes(const RightHoldState& st) { return st.hold == RightHold::Blade; }

// ---- What the steel does with both hands on the blade (Nadi, 2026-11-06:
// "was wenn ich rechts an der schneide halte und links auch und zusteche.
// dann sollte es blade sein nicht blunt"). The way round the right fist holds
// it decides: the tip ahead of the thumb, the blade ahead of the fist still
// cuts and stabs - a blade's blow by touch, the edge for the cuts; the hilt
// ahead (a mordhau), the blade is in the hands and only the hilt strikes -
// no blade's blow, no edge.
enum class BladeStrike : UInt8 {
	Engine,      // the game's hold: the engine's blade strike, from the hand and the reach
	TipByTouch,  // on the blade, the tip ahead: the blade ahead of the fist strikes by touch
	None,        // free, a mordhau's grip, or the weapon still on its way to the hand
};

inline BladeStrike BladeStrikeOf(const RightHoldState& st) {
	switch (st.hold) {
	case RightHold::Handle: return BladeStrike::Engine;
	case RightHold::Blade: return !st.reversed && st.blend >= 1.0f ? BladeStrike::TipByTouch : BladeStrike::None;
	default: return BladeStrike::None;
	}
}

// Whether the weapon's edge cuts (the dismemberment's edge): a mordhau's grip
// has none, whatever the weapon.
inline bool BladeCuts(const RightHoldState& st, bool weaponHasEdge) {
	return weaponHasEdge && !(st.hold == RightHold::Blade && st.reversed);
}

// The steel ahead of the right fist, along the weapon node's axis: from half a
// fist past the right palm (the handle's palm plus gripAxial) to the tip.
struct AxialSpan {
	bool valid = false;
	float from = 0.0f;
	float to = 0.0f;
};

// Shorter than this ahead of the fist, no blade to strike with.
inline constexpr float kTipAheadMinUnits = 4.0f;

inline AxialSpan TipAheadOfFist(const RightHoldState& st, float handlePalmAxial, float tipAxial) {
	AxialSpan a;
	if (BladeStrikeOf(st) != BladeStrike::TipByTouch || !(handlePalmAxial == handlePalmAxial) ||
	    !(tipAxial == tipAxial)) {
		return a;
	}
	a.from = handlePalmAxial + st.gripAxial + 0.5f * kRightClearOfLeftUnits;
	a.to = tipAxial;
	a.valid = a.to - a.from >= kTipAheadMinUnits;
	return a;
}

// Where the free right hand would take hold, nearest to it: the blade
// anywhere a fist's width clear of the left hand (on the hand's own side of
// it; Nadi in the headset, 2026-11-01, closed the right hand between the guard
// and the left hand every time - "above" meant up from the handle, not past
// the left hand), or the handle at the game's own place (0). How far the hand
// is from that place; nothing when the left hand does not hold the sword.
struct RightPlace {
	bool valid = false;
	bool blade = false;      // the blade, else the handle
	float axial = 0.0f;      // from the handle's right palm along the sword
	float distance = 0.0f;   // the hand from it
};

inline RightPlace NearestRightPlace(const RightHoldInput& in) {
	RightPlace best;
	if (!in.leftHolds || !(in.rightAxial == in.rightAxial) || !(in.rightLateral == in.rightLateral)) {
		return best;
	}
	// `at` the place the hand is measured to, `axial` where it then holds.
	const auto consider = [&](bool blade, float at, float axial) {
		const float along = in.rightAxial - at;
		const float d = math::Sqrt(along * along + in.rightLateral * in.rightLateral);
		if (!best.valid || d < best.distance) {
			best.valid = true;
			best.blade = blade;
			best.axial = axial;
			best.distance = d;
		}
	};
	const HandleSpan& h = in.handle;
	if (h.valid && h.above) {
		float a = ClampedTo(in.rightAxial, h.aboveLow, h.aboveHigh);
		const float gap = a - in.leftAxial;
		if (gap < kRightClearOfLeftUnits && gap > -kRightClearOfLeftUnits) {
			a = in.rightAxial >= in.leftAxial ? in.leftAxial + kRightClearOfLeftUnits
			                                  : in.leftAxial - kRightClearOfLeftUnits;
		}
		if (a >= h.aboveLow && a <= h.aboveHigh) {
			consider(true, a, a);
		}
	}
	// The handle: anywhere from its pommel end up to the blade counts as it (the
	// headset: the hand closed 7 to 12 units up came back to the handle), held
	// at the game's own place.
	const float handleTop = h.valid && h.above ? h.aboveLow : 0.0f;
	const float handleLow = h.valid ? h.low : 0.0f;
	consider(false, ClampedTo(in.rightAxial, handleLow, handleTop), 0.0f);
	return best;
}

inline RightHoldEvent StepRightHold(RightHoldState& st, const HalfSwordSettings& s, const TwoHandSettings& t,
                                    const RightHoldInput& in) {
	const float dt = in.dt == in.dt && in.dt > 0.0f ? in.dt : 0.0f;
	if (!s.rightHand || !in.halfSwordDrawn) {
		const bool was = st.hold != RightHold::Handle;
		st = RightHoldState{};
		return was ? RightHoldEvent::Reset : RightHoldEvent::None;
	}
	st.openSeconds = in.rightHold ? 0.0f : st.openSeconds + dt;
	const float step = t.blendSeconds > 0.0f ? dt / t.blendSeconds : 1.0f;
	st.blend = st.blend + step > 1.0f ? 1.0f : st.blend + step;
	const bool openLong = !in.rightHold && st.openSeconds >= t.releaseSeconds;
	switch (st.hold) {
	case RightHold::Handle:
		if (openLong && in.leftHolds && OnUpperGrip(in.handle, in.leftAxial)) {
			st.hold = RightHold::Free;
			st.blend = 0.0f;
			return RightHoldEvent::LetGo;
		}
		return RightHoldEvent::None;
	case RightHold::Free: {
		if (!in.leftHolds) {
			st = RightHoldState{};
			return RightHoldEvent::Lost;
		}
		if (!in.rightClosedNow) {
			return RightHoldEvent::None;
		}
		const RightPlace place = NearestRightPlace(in);
		if (!place.valid || !(place.distance <= t.reachUnits)) {
			return RightHoldEvent::Missed;
		}
		if (place.blade) {
			st.hold = RightHold::Blade;
			st.gripAxial = place.axial;
			st.blend = 0.0f;
			return RightHoldEvent::TookBlade;
		}
		st = RightHoldState{};
		st.blend = 0.0f;
		return RightHoldEvent::TookHandle;
	}
	case RightHold::Blade:
		if (openLong) {
			if (in.leftHolds) {
				st.hold = RightHold::Free;
				st.blend = 0.0f;
				return RightHoldEvent::LetGo;
			}
			st = RightHoldState{};
			return RightHoldEvent::Lost;
		}
		return RightHoldEvent::None;
	}
	return RightHoldEvent::None;
}

// ---- The weapon's pose (world or a parent's frame: rotation and position).

struct WeaponPose {
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
};

// `rel` carried by `parent`: parent * rel.
inline WeaponPose Compose(const WeaponPose& parent, const WeaponPose& rel) {
	WeaponPose p;
	p.rot = parent.rot * rel.rot;
	p.pos = parent.pos + parent.rot * rel.pos;
	return p;
}

// `world` in `parent`'s frame: inverse(parent) * world - the true inverse: a
// parent read from the first-person bones may carry the player's race build
// (an unpinned hand, vr/TwoHandLogic.h VanillaGripFrom), whose transpose is no
// inverse; for a rotation the two are one.
inline WeaponPose RelativeTo(const WeaponPose& parent, const WeaponPose& world) {
	const NiMatrix33 back = InverseMatrix(parent.rot);
	WeaponPose p;
	p.rot = back * world.rot;
	p.pos = back * (world.pos - parent.pos);
	return p;
}

// The weapon held on its blade by a fist: turned the least from `current` so
// its axis (+y) lies along the fist's (`fistAxis`), either way round - against
// it is `reversed`, the hilt beyond the little finger - and the point
// `gripAxial` along it in the fist (`fistPoint`). Its turn round its own axis
// stays as it was.
inline WeaponPose BladeHoldPose(const WeaponPose& current, const NiPoint3& fistAxis, const NiPoint3& fistPoint,
                                float gripAxial, bool* reversed) {
	const NiPoint3 axis = current.rot * NiPoint3{0.0f, 1.0f, 0.0f};
	const bool back = axis.x * fistAxis.x + axis.y * fistAxis.y + axis.z * fistAxis.z < 0.0f;
	if (reversed != nullptr) {
		*reversed = back;
	}
	WeaponPose p;
	p.rot = RotationBetween(axis, back ? fistAxis * -1.0f : fistAxis) * current.rot;
	p.pos = fistPoint - p.rot * NiPoint3{0.0f, gripAxial, 0.0f};
	return p;
}

// The other way round: the hand brought to the sword. The hand (`hand`, its
// bone's world pose) turned the least so the fist's line (`fistAxis`, in the
// bone's frame) lies along the sword's (`swordAxis`, either way round; only
// one way when `eitherWay` is false - the handle is held as the game holds
// it), and moved so the fist's point (`fistPoint`, in the bone's frame) is on
// the sword at `swordPoint`. Its turn round the sword stays the controller's.
inline WeaponPose FistOnBlade(const WeaponPose& hand, const NiPoint3& fistAxis, const NiPoint3& fistPoint,
                              const NiPoint3& swordAxis, const NiPoint3& swordPoint, bool eitherWay) {
	const NiPoint3 axis = hand.rot * fistAxis;
	const bool back = eitherWay && axis.x * swordAxis.x + axis.y * swordAxis.y + axis.z * swordAxis.z < 0.0f;
	WeaponPose p;
	p.rot = RotationBetween(axis, back ? swordAxis * -1.0f : swordAxis) * hand.rot;
	p.pos = swordPoint - p.rot * fistPoint;
	return p;
}

// Between two poses by w (0 to 1), the rotation the shorter way.
inline WeaponPose BlendPose(const WeaponPose& a, const WeaponPose& b, float w) {
	const float t = w < 0.0f ? 0.0f : (w > 1.0f ? 1.0f : w);
	WeaponPose p;
	p.rot = game::BlendRotation(a.rot, b.rot, t);
	p.pos = a.pos + (b.pos - a.pos) * t;
	return p;
}

// ---- The hilt's strike with both hands on the blade: the pommel strike's
// stagger speed, its own knockdown speed (hiltHardSpeed), no lead needed - a
// swing of the hilt is the blow.
inline game::ShoveKind HiltStrikeFor(const game::PommelSettings& p, const HalfSwordSettings& s, bool bladeGrip,
                                     float towardsSpeed) {
	if (!p.enabled || !bladeGrip || !(towardsSpeed >= p.speed)) {
		return game::ShoveKind::None;
	}
	const float hard = s.hiltHardSpeed > p.speed ? s.hiltHardSpeed : p.speed;
	return towardsSpeed >= hard ? game::ShoveKind::Hard : game::ShoveKind::Light;
}

}  // namespace obvr::vr
