// Checks EulerToMatrix and the matrix arithmetic it is built on.
//
// EulerToMatrix is the reference every other rotation test compares against,
// which makes it the one thing that cannot be checked by comparing it to
// something else. So it is checked against its own definition instead: the
// documented composition order, the sign convention of a single axis, and the
// properties every rotation matrix has to satisfy.
//
// A silent sign flip here would invalidate every other test in the suite while
// leaving them all green, because they would agree with a wrong reference.

#include <cmath>
#include <cstdio>

#include "core/Rotation.h"

namespace {

int g_failures = 0;

constexpr float kEpsilon = 1e-4f;

void CheckNear(float actual, float expected, const char* what, float epsilon = kEpsilon) {
	if (std::fabs(actual - expected) <= epsilon) {
		std::printf("  ok    %s\n", what);
	} else {
		std::printf("  FAIL  %s: %.6f, expected %.6f\n", what, actual, expected);
		++g_failures;
	}
}

void CheckTrue(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

void CheckMatrixNear(const obvr::NiMatrix33& actual, const obvr::NiMatrix33& expected,
                     const char* what) {
	for (int row = 0; row < 3; ++row) {
		for (int col = 0; col < 3; ++col) {
			if (std::fabs(actual.data[row][col] - expected.data[row][col]) > kEpsilon) {
				std::printf("  FAIL  %s: [%d][%d] is %.6f, expected %.6f\n",
				            what, row, col, actual.data[row][col], expected.data[row][col]);
				++g_failures;
				return;
			}
		}
	}
	std::printf("  ok    %s\n", what);
}

obvr::NiMatrix33 Transposed(const obvr::NiMatrix33& value) {
	obvr::NiMatrix33 result{};
	for (int row = 0; row < 3; ++row) {
		for (int col = 0; col < 3; ++col) {
			result.data[row][col] = value.data[col][row];
		}
	}
	return result;
}

void TestMatrixArithmetic() {
	std::printf("Matrix arithmetic\n");

	const obvr::NiMatrix33 identity = obvr::NiMatrix33::Identity();
	CheckNear(identity.data[0][0], 1.0f, "Identity has 1 on the diagonal");
	CheckNear(identity.data[0][1], 0.0f, "Identity has 0 off the diagonal");

	const obvr::NiMatrix33 rotation = obvr::EulerToMatrix(11.0f, -23.0f, 47.0f);
	CheckMatrixNear(rotation * identity, rotation, "M * I equals M");
	CheckMatrixNear(identity * rotation, rotation, "I * M equals M");

	// Rotation matrices do not commute in general. If this ever passed, the
	// multiplication would be doing something other than matrix multiplication.
	const obvr::NiMatrix33 a = obvr::EulerToMatrix(30.0f, 0.0f, 0.0f);
	const obvr::NiMatrix33 b = obvr::EulerToMatrix(0.0f, 0.0f, 30.0f);
	bool differs = false;
	for (int row = 0; row < 3 && !differs; ++row) {
		for (int col = 0; col < 3 && !differs; ++col) {
			differs = std::fabs((a * b).data[row][col] - (b * a).data[row][col]) > kEpsilon;
		}
	}
	std::printf(differs ? "  ok    %s\n" : "  FAIL  %s\n",
	            "multiplication does not commute, as matrix multiplication should not");
	if (!differs) {
		++g_failures;
	}
}

void TestSingleAxisSignConvention() {
	std::printf("Sign convention of a single axis\n");

	// 90 degrees about Z, written out. This is the check that pins the
	// handedness down: with the opposite sign convention every entry off the
	// diagonal would swap, and every other test in the suite would happily
	// agree with the wrong answer.
	const obvr::NiMatrix33 z = obvr::EulerToMatrix(0.0f, 0.0f, 90.0f);
	CheckNear(z.data[0][0], 0.0f, "Z90 [0][0] is cos 90 = 0");
	CheckNear(z.data[0][1], -1.0f, "Z90 [0][1] is -sin 90 = -1");
	CheckNear(z.data[1][0], 1.0f, "Z90 [1][0] is sin 90 = 1");
	CheckNear(z.data[1][1], 0.0f, "Z90 [1][1] is cos 90 = 0");
	CheckNear(z.data[2][2], 1.0f, "Z90 leaves its own axis alone");

	const obvr::NiMatrix33 x = obvr::EulerToMatrix(90.0f, 0.0f, 0.0f);
	CheckNear(x.data[1][2], -1.0f, "X90 [1][2] is -sin 90 = -1");
	CheckNear(x.data[2][1], 1.0f, "X90 [2][1] is sin 90 = 1");
	CheckNear(x.data[0][0], 1.0f, "X90 leaves its own axis alone");

	const obvr::NiMatrix33 y = obvr::EulerToMatrix(0.0f, 90.0f, 0.0f);
	CheckNear(y.data[0][2], 1.0f, "Y90 [0][2] is +sin 90 = 1");
	CheckNear(y.data[2][0], -1.0f, "Y90 [2][0] is -sin 90 = -1");
	CheckNear(y.data[1][1], 1.0f, "Y90 leaves its own axis alone");
}

void TestCompositionOrder() {
	std::printf("Composition order Z * Y * X\n");

	// The header documents the order as Z * Y * X. Composing the three single
	// axis matrices by hand has to reproduce the combined call exactly - and
	// it would not if the order were any of the other five.
	const float px = 17.0f;
	const float py = -34.0f;
	const float pz = 61.0f;

	const obvr::NiMatrix33 combined = obvr::EulerToMatrix(px, py, pz);
	const obvr::NiMatrix33 byHand = obvr::EulerToMatrix(0.0f, 0.0f, pz) *
	                                obvr::EulerToMatrix(0.0f, py, 0.0f) *
	                                obvr::EulerToMatrix(px, 0.0f, 0.0f);

	CheckMatrixNear(combined, byHand, "EulerToMatrix(x,y,z) equals Rz * Ry * Rx");
}

void TestRotationBasisChange() {
	std::printf("A correction expressed in another coordinate space\n");

	using obvr::EulerToMatrix;
	using obvr::InverseRotation;
	using obvr::NiMatrix33;
	using obvr::RebaseRotation;

	const NiMatrix33 bodyWorld = EulerToMatrix(0.0f, 0.0f, 37.0f);
	// Deliberately scramble the target axes the way a skeleton hierarchy can:
	// parent X/Z no longer mean body pitch/yaw.
	const NiMatrix33 parentWorld =
		bodyWorld * EulerToMatrix(90.0f, 0.0f, 90.0f);

	const NiMatrix33 corrections[] = {
		EulerToMatrix(23.0f, 0.0f, 0.0f),
		EulerToMatrix(0.0f, 0.0f, -41.0f),
		EulerToMatrix(17.0f, 0.0f, 29.0f),
	};
	for (const NiMatrix33& bodyCorrection : corrections) {
		const NiMatrix33 localCorrection =
			RebaseRotation(bodyCorrection, bodyWorld, parentWorld);
		const NiMatrix33 reconstructedWorld =
			parentWorld * localCorrection * Transposed(parentWorld);
		const NiMatrix33 expectedWorld =
			bodyWorld * bodyCorrection * Transposed(bodyWorld);
		CheckMatrixNear(reconstructedWorld, expectedWorld,
		                "pitch/yaw survive a parent whose axes are rotated");
	}

	const NiMatrix33 sameSpace = EulerToMatrix(-13.0f, 0.0f, 52.0f);
	CheckMatrixNear(RebaseRotation(sameSpace, bodyWorld, bodyWorld), sameSpace,
	                "rebasing into the same space changes nothing");

	const NiMatrix33 bodyShare = EulerToMatrix(12.0f, 0.0f, -31.0f);
	const NiMatrix33 fullGaze = EulerToMatrix(20.0f, 0.0f, -47.0f);
	const NiMatrix33 remaining = fullGaze * InverseRotation(bodyShare);
	CheckMatrixNear(remaining * bodyShare, fullGaze,
	                "the head's exact remainder composes with the body to the full gaze");
	CheckMatrixNear(InverseRotation(bodyShare) * bodyShare, NiMatrix33::Identity(),
	                "a rotation multiplied by its inverse cancels");
}

void TestRotationProperties() {
	std::printf("Properties every rotation matrix has\n");

	CheckMatrixNear(obvr::EulerToMatrix(0.0f, 0.0f, 0.0f), obvr::NiMatrix33::Identity(),
	                "zero angles give the identity");

	// A rotation followed by its opposite about the same axis cancels out.
	CheckMatrixNear(obvr::EulerToMatrix(0.0f, 0.0f, 40.0f) *
	                    obvr::EulerToMatrix(0.0f, 0.0f, -40.0f),
	                obvr::NiMatrix33::Identity(),
	                "+40 and -40 about Z cancel");

	// Determinant +1 rather than -1: a rotation, not a reflection. A mirrored
	// camera is instantly recognisable in a headset but easy to miss on a
	// monitor.
	CheckNear(obvr::Determinant(obvr::EulerToMatrix(23.0f, -41.0f, 67.0f)), 1.0f,
	          "determinant is +1, so no reflection");

	// Orthonormal rows: unit length and mutually perpendicular. Anything else
	// would scale or shear the view.
	const obvr::NiMatrix33 m = obvr::EulerToMatrix(23.0f, -41.0f, 67.0f);
	for (int row = 0; row < 3; ++row) {
		const float length = std::sqrt(m.data[row][0] * m.data[row][0] +
		                               m.data[row][1] * m.data[row][1] +
		                               m.data[row][2] * m.data[row][2]);
		CheckNear(length, 1.0f, "a row has unit length");
	}

	const float dot01 = m.data[0][0] * m.data[1][0] + m.data[0][1] * m.data[1][1] +
	                    m.data[0][2] * m.data[1][2];
	CheckNear(dot01, 0.0f, "rows 0 and 1 are perpendicular");

	// 360 degrees is a full turn back to where it started.
	CheckMatrixNear(obvr::EulerToMatrix(0.0f, 360.0f, 0.0f), obvr::NiMatrix33::Identity(),
	                "360 degrees is a full turn");
}

void TestForwardAxis() {
	std::printf("Which way a rotation looks\n");

	using obvr::EulerToMatrix;
	using obvr::ForwardOf;
	using obvr::Heading;
	using obvr::NiMatrix33;
	using obvr::NiPoint3;
	using obvr::RotationFromHeading;
	using obvr::SinPitchOf;

	// The convention itself: an unrotated camera looks along +Y. Everything
	// below rests on this, and it is the one claim here that cannot be derived
	// from another - it comes from the engine, by way of SinPitchOf having read
	// column 1 correctly in the headset since the vertical look was taken off
	// the mouse.
	const NiPoint3 identity = ForwardOf(NiMatrix33::Identity());
	CheckNear(identity.x, 0.0f, "an unrotated camera looks along +Y, not +X");
	CheckNear(identity.y, 1.0f, "an unrotated camera looks along +Y");
	CheckNear(identity.z, 0.0f, "and level");

	// Turned a quarter turn about Z, the forward axis has to leave +Y and land
	// on an axis - which one says whether the yaw sign matches the rest of
	// OBVR. EulerToMatrix is the reference the whole suite is built on, so this
	// ties the forward axis to it rather than asserting a direction twice.
	const NiMatrix33 quarter = EulerToMatrix(0.0f, 0.0f, 90.0f);
	const NiPoint3 turned = ForwardOf(quarter);
	CheckNear(turned.x, -1.0f, "a quarter turn about Z swings forward onto -X");
	CheckNear(turned.y, 0.0f, "and off +Y entirely");
	CheckNear(turned.z, 0.0f, "without leaving the horizontal");

	// The relationship SinPitchOf has always relied on, now stated where it can
	// break loudly: the tilt is the vertical component of the forward axis.
	// These two disagreeing would mean the crosshair depth and the vertical
	// look were reading different axes out of the same matrix.
	for (float pitch = -80.0f; pitch <= 80.0f; pitch += 20.0f) {
		const NiMatrix33 tilted = EulerToMatrix(pitch, 0.0f, 35.0f);
		CheckNear(ForwardOf(tilted).z, SinPitchOf(tilted),
		          "the tilt is the forward axis's vertical component");
	}

	// Forward and right are perpendicular, which is what says ForwardOf and
	// HeadingOf are reading two different axes of the same frame rather than
	// two readings of one. RotationFromHeading builds a levelled rotation from
	// a heading, so its forward axis must be square to the heading it was made
	// from.
	for (int step = 0; step < 8; ++step) {
		const float degrees = static_cast<float>(step) * 45.0f;
		const float radians = degrees * 3.14159265358979f / 180.0f;
		const Heading heading{std::cos(radians), std::sin(radians)};
		const NiPoint3 forward = ForwardOf(RotationFromHeading(heading));

		CheckNear(forward.x * heading.cosine + forward.y * heading.sine, 0.0f,
		          "forward is square to the heading's own axis");
		CheckNear(forward.z, 0.0f, "a rotation built from a heading is level");
		CheckNear(std::sqrt(forward.x * forward.x + forward.y * forward.y + forward.z * forward.z),
		          1.0f, "and its forward axis is a unit vector");
	}
}

// The turn from one rotation's heading to another's (HeadingTurn), each read as HeadingOf reads it - the right
// axis laid flat - so neither rotation's tilt comes into it. The weapon hand's aim is the hand's heading less the
// head's: read in the head's own frame instead, a hand 30 degrees right of a head looking 45 degrees down turned
// 22 degrees (controls-spec, "the weapon hand's aim ... the same error with a tilted head").
void TestHeadingTurn() {
	std::printf("The turn between two headings, whatever the tilt\n");

	using obvr::EulerToMatrix;
	using obvr::Heading;
	using obvr::HeadingOf;
	using obvr::HeadingTurn;
	using obvr::InverseRotation;
	using obvr::NiMatrix33;

	const float d2r = 3.14159265358979f / 180.0f;
	float turn = 9.0f;
	const NiMatrix33 level = NiMatrix33::Identity();
	const NiMatrix33 right30 = EulerToMatrix(0.0f, 0.0f, -30.0f);
	CheckTrue(HeadingTurn(level, right30, turn), "a level head, a hand 30 degrees right: read");
	CheckNear(turn, -30.0f * d2r, "a turn of -30 (counter-clockwise positive)");

	const NiMatrix33 lookingDown = EulerToMatrix(-45.0f, 0.0f, 0.0f);
	CheckTrue(HeadingTurn(lookingDown, right30, turn), "a head looking 45 degrees down: read");
	CheckNear(turn, -30.0f * d2r, "the same -30");
	Heading inHeadFrame{};
	HeadingOf(InverseRotation(lookingDown) * right30, inHeadFrame);
	CheckNear(std::atan2(inHeadFrame.sine, inHeadFrame.cosine), -22.2f * d2r,
	          "where the head's own frame read -22: the error fixed", 0.01f);

	const NiMatrix33 tiltedSide = EulerToMatrix(0.0f, 20.0f, 0.0f);
	const NiMatrix33 aheadUp = EulerToMatrix(25.0f, 0.0f, 0.0f);
	CheckTrue(HeadingTurn(tiltedSide, aheadUp, turn), "a head tilted 20 to the side, a hand ahead and 25 up: read");
	CheckNear(turn, 0.0f, "no turn");

	CheckTrue(HeadingTurn(EulerToMatrix(0.0f, 0.0f, 40.0f), EulerToMatrix(0.0f, 0.0f, 10.0f), turn),
	          "a head turned 40 left, a hand 10 left: read");
	CheckNear(turn, -30.0f * d2r, "30 to the right of the head");

	CheckTrue(HeadingTurn(EulerToMatrix(0.0f, 0.0f, 170.0f), EulerToMatrix(0.0f, 0.0f, -170.0f), turn),
	          "across straight back: read");
	CheckNear(turn, 20.0f * d2r, "the short way round, +20");

	const obvr::NiPoint3 rightAxis = obvr::RightOf(EulerToMatrix(-45.0f, 0.0f, 30.0f));
	Heading fromRight{};
	HeadingOf(EulerToMatrix(-45.0f, 0.0f, 30.0f), fromRight);
	CheckNear(rightAxis.x * fromRight.sine - rightAxis.y * fromRight.cosine, 0.0f,
	          "RightOf is the axis HeadingOf reads (column 0)");
	CheckNear(rightAxis.z, 0.0f, "and stays level when the rotation only looks down");
	CheckTrue(!HeadingTurn(EulerToMatrix(0.0f, 90.0f, 0.0f), level, turn), "a head on its side: no heading, refused");
	CheckTrue(!HeadingTurn(level, EulerToMatrix(0.0f, 90.0f, 0.0f), turn), "a hand on its side: no heading, refused");
}

}  // namespace

// The inverse of what an engine node holds in its rotation's place: a race's
// height is a scale in the player node's matrix (an Altmer's third column
// 1.10 long, 2026-10-16), and the transpose is no inverse of that.
void TestInverseOfAnyMatrix() {
	std::printf("The inverse of a matrix that is not a rotation\n");
	using obvr::EulerToMatrix;
	using obvr::InverseMatrix;
	using obvr::InverseRotation;
	using obvr::NiMatrix33;
	const NiMatrix33 rotation = EulerToMatrix(12.0f, -30.0f, 75.0f);
	CheckMatrixNear(InverseRotation(rotation), Transposed(rotation), "a rotation's inverse is its transpose");
	NiMatrix33 tall = rotation;
	for (int row = 0; row < 3; ++row) {
		tall.data[row][2] *= 1.1f;
	}
	CheckMatrixNear(tall * InverseRotation(tall), NiMatrix33::Identity(), "a race's height in the matrix: the inverse cancels it");
	CheckMatrixNear(InverseRotation(tall) * tall, NiMatrix33::Identity(), "from the other side as well");
	NiMatrix33 sheared = rotation;
	sheared.data[0][1] += 0.3f;
	sheared.data[2][0] -= 0.2f;
	CheckMatrixNear(sheared * InverseMatrix(sheared), NiMatrix33::Identity(), "a sheared matrix: still its inverse");
	NiMatrix33 flat{};
	flat.data[0][0] = 1.0f;
	flat.data[1][1] = 1.0f;
	const NiMatrix33 fallback = InverseMatrix(flat);
	bool finite = true;
	for (int row = 0; row < 3; ++row) {
		for (int col = 0; col < 3; ++col) {
			finite = finite && fallback.data[row][col] == fallback.data[row][col];
		}
	}
	CheckMatrixNear(fallback, Transposed(flat), "a matrix with no inverse (a node collapsed flat) gets its transpose");
	CheckNear(finite ? 1.0f : 0.0f, 1.0f, "and no number that is none");
}

// A world point in the frame of a bone whose world matrix carries a race's
// build (Oblivion's root times diag(weight, weight, height),
// TESObjectREFR::MultipleMatrixByRace 0x004D7C50): the bone's own place, as
// the skeleton has it, whatever the race.
void TestPointInFrameOfABuiltBone() {
	std::printf("A world point in the frame of a bone with a race's build\n");
	using obvr::EulerToMatrix;
	using obvr::NiMatrix33;
	using obvr::NiPoint3;
	using obvr::NiTransform;
	struct Race {
		const char* name;
		float weight;
		float height;
	};
	const Race races[] = {{"a male Wood Elf", 0.95f, 0.90f},
	                      {"a male Nord", 1.10f, 1.06f},
	                      {"an Altmer", 1.00f, 1.10f},
	                      {"an Imperial", 1.00f, 1.00f}};
	const NiMatrix33 root = EulerToMatrix(0.0f, 0.0f, 40.0f);
	const NiMatrix33 chain = EulerToMatrix(15.0f, -80.0f, 5.0f);
	const NiPoint3 local{3.0f, -4.0f, 12.0f};
	char what[160];
	for (const Race& race : races) {
		NiMatrix33 build = NiMatrix33::Identity();
		build.data[0][0] = race.weight;
		build.data[1][1] = race.weight;
		build.data[2][2] = race.height;
		NiTransform pelvis{};
		pelvis.rot = root * build * chain;
		pelvis.pos = NiPoint3{100.0f, -50.0f, 70.0f};
		pelvis.scale = 1.3f;
		const NiPoint3 world = pelvis.pos + pelvis.rot * (local * pelvis.scale);
		const NiPoint3 back = obvr::PointInFrame(pelvis, world);
		std::snprintf(what, sizeof(what), "%s: the point where the bone has it, x", race.name);
		CheckNear(back.x, local.x, what, 1e-3f);
		std::snprintf(what, sizeof(what), "%s: y", race.name);
		CheckNear(back.y, local.y, what, 1e-3f);
		std::snprintf(what, sizeof(what), "%s: z", race.name);
		CheckNear(back.z, local.z, what, 1e-3f);
	}
	NiTransform plain{};
	plain.rot = root * chain;
	plain.pos = NiPoint3{1.0f, 2.0f, 3.0f};
	plain.scale = 1.0f;
	const NiPoint3 at{7.0f, -2.0f, 9.0f};
	const NiPoint3 d = at - plain.pos;
	const NiPoint3 old = Transposed(plain.rot) * d;
	const NiPoint3 now = obvr::PointInFrame(plain, at);
	CheckNear(now.x - old.x, 0.0f, "no build: what the transpose gave, within float rounding (x)", 1e-5f);
	CheckNear(now.y - old.y, 0.0f, "(y)", 1e-5f);
	CheckNear(now.z - old.z, 0.0f, "(z)", 1e-5f);
	plain.scale = 0.0f;
	const NiPoint3 unscaled = obvr::PointInFrame(plain, at);
	CheckNear(unscaled.x - now.x, 0.0f, "a scale of 0 reads as 1", 1e-5f);
}

int main() {
	TestInverseOfAnyMatrix();
	TestPointInFrameOfABuiltBone();
	std::printf("OBVR rotation test\n\n");

	TestMatrixArithmetic();
	std::printf("\n");
	TestSingleAxisSignConvention();
	std::printf("\n");
	TestCompositionOrder();
	std::printf("\n");
	TestRotationBasisChange();
	std::printf("\n");
	TestRotationProperties();
	std::printf("\n");
	TestForwardAxis();
	std::printf("\n");
	TestHeadingTurn();

	std::printf("\n");
	if (g_failures == 0) {
		std::printf("All checks passed.\n");
		return 0;
	}

	std::printf("%d check(s) failed.\n", g_failures);
	return 1;
}
