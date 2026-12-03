#pragma once

// An actor's race build in its matrices, and a limb solved under it.
//
// Oblivion lays an actor's race build into the rotation of its 3D root:
// Actor::Update (0x00603CA0) sets the root's local rotation to
// TESObjectREFR::MultipleMatrixByRace (0x004D7C50) of its heading turn, that
// turn times diag(weight, weight, height) of the RACE record (Oblivion.esm
// DATA: a male Wood Elf 0.95 across and 0.90 tall, a male Nord 1.10 and 1.06,
// an Altmer 1.00 and 1.10, an Imperial 1 and 1; a creature has none). Every
// bone's world matrix is that root times rotations - M times a rotation, with
// M = R diag(w, w, h) R^T the build in the world's axes (R the root's turn) -
// and every bone's place is the unbuilt skeleton's carried out by M about the
// root (~/Projects/OBNG/knowledge/actor-race-build.md).
//
// A solve in rotations (SolveLimb: each bone along its +x, its world a
// rotation) writes a bone without the build: the limb drawn at the base
// race's size while the body around it keeps its own, and with the joints at
// lengths measured in the built pose. So a limb is solved in the actor's
// unbuilt frame - its target taken back by M's inverse about the limb's root,
// its pole with it, its bones' lengths measured there - and the answer laid
// back with M: the joint and the end carried out by M about the root, each
// bone's world M times the solve's rotation. The limb then keeps the build
// the rest of the actor has, its bones their own lengths, and the end lands
// where it was asked. An actor without a build is solved as it was, bit for
// bit.
//
// Pure, over plain values; covered by walker_grip_test.

#include "game/BodyIkLogic.h"

namespace obvr::game {

struct ActorBuild {
	bool built = false;  // false: no build (an Imperial's, a creature's) - nothing is changed
	NiMatrix33 world = NiMatrix33::Identity();    // M: the build in the world's axes
	NiMatrix33 inverse = NiMatrix33::Identity();  // M's inverse
};

// A column counts as unit, no build in it, within this of 1.
inline constexpr float kNoBuildSlack = 1.0e-4f;

// The build an actor's root world matrix carries: its columns' lengths are
// the build (weight, weight, height), its columns made unit its turn R, and
// M = root R^T (R a rotation: its transpose is its inverse). None when every
// column is unit within kNoBuildSlack, or a column has no length or is no
// number.
inline ActorBuild ActorBuildOf(const NiMatrix33& rootWorld) {
	ActorBuild b;
	NiPoint3 unit[3];
	bool allUnit = true;
	for (int c = 0; c < 3; ++c) {
		const NiPoint3 column = ik::Column(rootWorld, c);
		const float length = ik::Length(column);
		if (!ik::Finite(length) || !(length > 1.0e-3f)) {
			return b;
		}
		const float off = length - 1.0f;
		allUnit = allUnit && off <= kNoBuildSlack && off >= -kNoBuildSlack;
		unit[c] = column * (1.0f / length);
	}
	if (allUnit) {
		return b;
	}
	b.built = true;
	b.world = rootWorld * ik::Transposed(ik::FromColumns(unit[0], unit[1], unit[2]));
	b.inverse = InverseMatrix(b.world);
	return b;
}

// A direction in the root's first column (the actor's right), made unit: the
// build's weight taken out.
inline NiPoint3 ActorRightOf(const NiMatrix33& rootWorld) {
	NiPoint3 right;
	return ik::Unit(ik::Column(rootWorld, 0), right) ? right : NiPoint3{1.0f, 0.0f, 0.0f};
}

// A limb's input taken into the actor's unbuilt frame: the target by M's
// inverse about the root, the pole (a direction) by it, the bones' lengths
// those of `upperBone` and `lowerBone` - the animation's joint-to-joint
// offsets, world - there. Without a build the input as it is.
inline LimbInput UnbuiltLimb(const LimbInput& in, const ActorBuild& b, const NiPoint3& upperBone,
                             const NiPoint3& lowerBone) {
	if (!b.built) {
		return in;
	}
	LimbInput u = in;
	u.target = in.root + b.inverse * (in.target - in.root);
	u.pole = b.inverse * in.pole;
	u.upperLength = ik::Length(b.inverse * upperBone);
	u.lowerLength = ik::Length(b.inverse * lowerBone);
	return u;
}

// The unbuilt frame's answer laid back into the world: the joint and the end
// carried out by M about the root, each bone's world M times its rotation.
// How far short (shortUnits) stays in the unbuilt frame's units. Without a
// build, or with no answer, the answer as it is.
inline LimbSolve BuiltLimb(const LimbSolve& s, const NiPoint3& root, const ActorBuild& b) {
	if (!b.built || !s.valid) {
		return s;
	}
	LimbSolve out = s;
	out.joint = root + b.world * (s.joint - root);
	out.end = root + b.world * (s.end - root);
	out.upperRot = b.world * s.upperRot;
	out.lowerRot = b.world * s.lowerRot;
	return out;
}

// Whether a bone written kept the size it had: its world matrix's determinant
// (the build it carries) the same before and after the write, within 1 % (a
// mirrored one's negative on both sides). A matrix of no size before, or a
// determinant that is not a number, cannot be judged and is not kept.
inline bool KeepsBuild(float determinantBefore, float determinantAfter) {
	if (!ik::Finite(determinantBefore) || !ik::Finite(determinantAfter) ||
	    (determinantBefore < 1.0e-6f && determinantBefore > -1.0e-6f)) {
		return false;
	}
	const float ratio = determinantAfter / determinantBefore;
	return ratio > 0.99f && ratio < 1.01f;
}

}  // namespace obvr::game
