#pragma once

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/BodyLeanLogic.h"
#include "game/NiMath.h"

namespace obvr::game {

// The rider's body in the saddle (riding-reins-spec.md sections 9.6 to 9.8). Built beside the old way behind a
// switch on 2026-12-07 ("bauen wir mal beide mit schalter"), tried by Nadi in the headset on 2026-12-09 ("jo geht nun
// perfekt ... entferne den toggle da sie on eh die beste ist") and the only way since.
//
// On foot the body is stood with its head under the view (BodyPlacement.h). Done on a horse too, it followed the
// steady view while the saddle moved under it - the shake and the clip into the horse of section 9.2. So on a horse
// the hips stay where the engine seats them (the horse's animations carry the rider's tracks; the third-person
// skeleton hangs under the horse's ActorParent) and only the trunk goes to the head, as Chasms VR Oblivion's design
// has it ("the hip joints a sitting body's height over the seat, the spine bowing from them to the head wherever it
// is, or lifting the hips, standing in the stirrups"): the trunk turned at the spine's first bone towards where the
// head is wanted, at most kSeatBendMaxDegrees; a head wanted higher than the seated head lifts the hips by as much,
// at most kSeatLiftMaxUnits; what neither reaches is left as a gap (the head is hidden in first person).
//
// The view then holds the rider's own eyes (camera/RidingBase.h RiderEyesOffset): with the engine's first-person
// camera about 10 units ahead of the seated head, the trunk bent forward to it all the time and the chest filled a
// look down (the first try, 2026-12-07 afternoon). What the bend takes up is what the view holds still - the stride's
// bob, the view upright over a tilted horse on a slope (the gap 5 to 25 units, section 9.5) - and the look down's step
// back (BodyLookDownShift), which bends the trunk back where on foot it moves the whole body back.
//
// Plain values only; game/BodyUpright.cpp writes the bones.

inline constexpr float kSeatBendMaxDegrees = 35.0f;  // [G] a rider leaning over the neck or back, tuned in the headset
inline constexpr float kSeatLiftMaxUnits = 12.0f;    // [G] about 17 cm: up in the stirrups

struct SeatBend {
	bool valid = false;
	float liftUnits = 0.0f;                    // the hips raised off the seat, world up
	NiMatrix33 turn = NiMatrix33::Identity();  // the trunk's turn, in the world, about the spine's first bone
	float degrees = 0.0f;                      // how far the trunk is turned
	float gapUnits = 0.0f;                     // the head's way still left to where it is wanted
};

// Where the head bone should be for the eyes to be at `eyes`: back by the eyes' offset from the head bone
// (`eyeOffset`: forward y and up z, at the body's scale) the way `headRot` faces - BodyPlacement.h's eyes in front of
// the head bone, the head bone the neck's pivot - and back again by `lookDownBack` (BodyLookDownShift).
inline NiPoint3 SeatHeadWanted(const NiPoint3& eyes, const NiMatrix33& headRot, const NiPoint3& eyeOffset,
                               const NiPoint3& lookDownBack) {
	return eyes - headRot * eyeOffset - lookDownBack;
}

// The bend for a trunk from `pivot` (the spine's first bone) to `head` (the head bone), both where the engine seats
// them this frame, towards `wanted` (where the head bone should be). Refused (invalid, no turn, no lift) for numbers
// that are not numbers or a trunk with no length.
inline SeatBend SeatBendFor(const NiPoint3& pivot, const NiPoint3& head, const NiPoint3& wanted) {
	using lean_detail::Cross;
	using lean_detail::Dot;
	using lean_detail::Finite;
	using lean_detail::Length;
	SeatBend b;
	const NiPoint3 trunk = head - pivot;
	const float trunkUnits = Length(trunk);
	if (!Finite(pivot) || !Finite(head) || !Finite(wanted) || !(trunkUnits > 1.0f)) {
		return b;
	}
	b.valid = true;
	const float rise = wanted.z - head.z;
	b.liftUnits = rise > 0.0f ? (rise < kSeatLiftMaxUnits ? rise : kSeatLiftMaxUnits) : 0.0f;
	const NiPoint3 lifted = pivot + NiPoint3{0.0f, 0.0f, b.liftUnits};
	const NiPoint3 to = wanted - lifted;
	const float toUnits = Length(to);
	if (!(toUnits > 1.0e-3f)) {
		b.gapUnits = Length(wanted - (lifted + trunk));
		return b;
	}
	const NiPoint3 a = trunk * (1.0f / trunkUnits);
	const NiPoint3 c = to * (1.0f / toUnits);
	const float degrees = DegreesBetween(a, c);
	if (degrees <= kSeatBendMaxDegrees) {
		b.turn = RotationBetween(a, c);
		b.degrees = degrees;
	} else {
		// Part of the way: the trunk's direction turned towards the wanted one by the most allowed, in their plane.
		NiPoint3 across = c - a * Dot(a, c);
		if (!(Length(across) > 1.0e-6f)) {
			across = Cross(a, NiPoint3{1.0f, 0.0f, 0.0f});  // straight against: any square way
			if (Length(across) < 1.0e-3f) {
				across = Cross(a, NiPoint3{0.0f, 1.0f, 0.0f});
			}
		}
		across = across * (1.0f / Length(across));
		const float radians = kSeatBendMaxDegrees * (3.14159265f / 180.0f);
		const NiPoint3 partial = a * math::Cos(radians) + across * math::Sin(radians);
		b.turn = RotationBetween(a, partial);
		b.degrees = kSeatBendMaxDegrees;
	}
	b.gapUnits = Length(wanted - (lifted + b.turn * trunk));
	return b;
}

}  // namespace obvr::game
