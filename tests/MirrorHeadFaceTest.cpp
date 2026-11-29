// Checks the face's own frame for the head in the mirror and where its gaze
// meets the glass (game/MirrorHeadFaceLogic.h, docs/mirror-spec.md 18): which
// skin-to-bone turns are read as a face, the face kept frame by frame for its
// head (no flicker when a read fails), the face's frame in the world with and
// without a race's height, the angle between two rotations, the gaze against
// the glass - with the geometry of the headset run of 2026-11-28 23:07 - and
// the cost line's gaze.

#include <cmath>
#include <cstdio>
#include <limits>

#include "core/MathFns.h"
#include "game/MirrorHeadFaceLogic.h"

using namespace obvr;
using namespace obvr::game;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance = 0.001f) {
	const float d = a - b;
	return d < tolerance && d > -tolerance;
}

NiPoint3 P(float x, float y, float z) { return NiPoint3{x, y, z}; }

bool NearPoint(const NiPoint3& a, const NiPoint3& b, float tolerance = 0.001f) {
	return Near(a.x, b.x, tolerance) && Near(a.y, b.y, tolerance) && Near(a.z, b.z, tolerance);
}

bool NearMatrix(const NiMatrix33& a, const NiMatrix33& b, float tolerance = 0.0005f) {
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			if (!Near(a.data[r][c], b.data[r][c], tolerance)) {
				return false;
			}
		}
	}
	return true;
}

NiPoint3 Col(const NiMatrix33& m, int c) { return P(m.data[0][c], m.data[1][c], m.data[2][c]); }

NiMatrix33 Turn(NiPoint3 axis, float degrees) {
	axis = axis * (1.0f / std::sqrt(axis.LengthSquared()));
	const float a = degrees * math::kDegreesToRadians;
	const float c = std::cos(a);
	const float s = std::sin(a);
	const float k = 1.0f - c;
	NiMatrix33 m{};
	m.data[0][0] = c + axis.x * axis.x * k;
	m.data[0][1] = axis.x * axis.y * k - axis.z * s;
	m.data[0][2] = axis.x * axis.z * k + axis.y * s;
	m.data[1][0] = axis.y * axis.x * k + axis.z * s;
	m.data[1][1] = c + axis.y * axis.y * k;
	m.data[1][2] = axis.y * axis.z * k - axis.x * s;
	m.data[2][0] = axis.z * axis.x * k - axis.y * s;
	m.data[2][1] = axis.z * axis.y * k + axis.x * s;
	m.data[2][2] = c + axis.z * axis.z * k;
	return m;
}

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();

// The vanilla face's skin to bone for Bip01 Head, read from HeadHuman.nif
// (meshes/characters/imperial, NiSkinData bone 0 at file offset 0xEB0A): the
// face's forward along the bone's +y, its up along the bone's +x.
NiMatrix33 VanillaSkinToBone() {
	NiMatrix33 m{};
	const float v[9] = {0.0f, 0.0028f, 1.0f, 0.0f, 1.0f, -0.0028f, -1.0f, 0.0f, 0.0f};
	for (int i = 0; i < 9; ++i) {
		m.data[i / 3][i % 3] = v[i];
	}
	return m;
}

MirrorHeadFace Face(const NiMatrix33& m) {
	MirrorHeadFace f;
	f.valid = true;
	f.skinToBone = m;
	return f;
}

void TestUsable() {
	std::printf("Which skin-to-bone turns are read as a face\n");
	Check(UsableFaceRotation(NiMatrix33::Identity()), "the identity");
	Check(UsableFaceRotation(VanillaSkinToBone()), "the vanilla face's, as read from HeadHuman.nif");
	NiMatrix33 scaled = VanillaSkinToBone();
	scaled.data[0][2] = 1.1f;
	Check(!UsableFaceRotation(scaled), "a column 1.1 long: no rotation");
	NiMatrix33 sheared = NiMatrix33::Identity();
	sheared.data[0][1] = 0.1f;
	Check(!UsableFaceRotation(sheared), "two columns not square: no rotation");
	NiMatrix33 mirrored = NiMatrix33::Identity();
	mirrored.data[0][0] = -1.0f;
	Check(!UsableFaceRotation(mirrored), "turned over: no face");
	NiMatrix33 broken = VanillaSkinToBone();
	broken.data[1][1] = kNaN;
	Check(!UsableFaceRotation(broken), "no number: no face");
}

void TestKeep() {
	std::printf("The face kept for its head, frame by frame\n");
	const int headA = 1;
	const int headB = 2;
	MirrorHeadFaceKeep keep;
	Check(!KeepMirrorHeadFace(keep, &headA, MirrorHeadFace{}).valid, "nothing read, nothing kept: no face");
	const MirrorHeadFace good = Face(VanillaSkinToBone());
	// The frames of one mirror session: read, read failed, unusable, read again.
	const MirrorHeadFace reads[5] = {good, MirrorHeadFace{}, Face(NiMatrix33{}), MirrorHeadFace{}, good};
	bool same = true;
	for (const MirrorHeadFace& r : reads) {
		const MirrorHeadFace f = KeepMirrorHeadFace(keep, &headA, r);
		same = same && f.valid && NearMatrix(f.skinToBone, good.skinToBone, 1.0e-7f);
	}
	Check(same, "a failed or unusable read keeps the face read before: the same face every frame, no flicker");
	Check(!KeepMirrorHeadFace(keep, &headB, MirrorHeadFace{}).valid, "another head with nothing read: not the old face");
	const MirrorHeadFace other = Face(Turn(P(0.0f, 0.0f, 1.0f), 10.0f));
	const MirrorHeadFace taken = KeepMirrorHeadFace(keep, &headB, other);
	Check(taken.valid && NearMatrix(taken.skinToBone, other.skinToBone, 1.0e-7f) && keep.head == &headB,
	      "another head with its face read: that face, kept for it");
	Check(!KeepMirrorHeadFace(keep, nullptr, good).valid, "no head: no face");
}

void TestFrame() {
	std::printf("The face's frame in the world\n");
	const NiMatrix33 head = Turn(P(0.3f, -0.4f, 0.8f), 73.0f);
	NiMatrix33 frame = NiMatrix33::Identity();
	Check(FaceFrameIn(head, VanillaSkinToBone(), frame), "read");
	const NiMatrix33 direct = head * VanillaSkinToBone();
	Check(NearMatrix(frame, direct, 0.001f), "a plain head: the head's turn times the skin to bone");
	Check(Near(Determinant(frame), 1.0f, 0.001f), "a rotation");
	// The face of the bone's +y: the frame's forward is the head bone's +y.
	const NiMatrix33 identityFace = NiMatrix33::Identity();
	Check(FaceFrameIn(head, identityFace, frame) && NearPoint(Col(frame, 1), Col(head, 1)),
	      "the identity skin: the face forward along the head's own +y");
	// A race's height laid into the head's matrix: the third column 1.10 long.
	NiMatrix33 tall = NiMatrix33::Identity();
	tall.data[2][2] = 1.10f;
	const NiMatrix33 tallHead = Turn(P(0.0f, 0.0f, 1.0f), 40.0f) * tall * head;
	Check(FaceFrameIn(tallHead, VanillaSkinToBone(), frame), "a race's height: read");
	const NiMatrix33 m = tallHead * VanillaSkinToBone();
	NiPoint3 f = Col(m, 1);
	f = f * (1.0f / std::sqrt(f.LengthSquared()));
	Check(NearPoint(Col(frame, 1), f) && Near(Determinant(frame), 1.0f, 0.001f) &&
	          Near(Col(frame, 0).x * Col(frame, 1).x + Col(frame, 0).y * Col(frame, 1).y + Col(frame, 0).z * Col(frame, 1).z,
	               0.0f),
	      "a race's height: the frame a rotation, its forward the drawn face's forward");
	NiMatrix33 broken = head;
	broken.data[0][0] = kNaN;
	Check(!FaceFrameIn(broken, VanillaSkinToBone(), frame), "no number: no frame");
	Check(!FaceFrameIn(NiMatrix33{}, VanillaSkinToBone(), frame), "a head collapsed to nothing: no frame");
	NiMatrix33 flat = NiMatrix33::Identity();
	flat.data[0][2] = 0.0f;
	flat.data[1][2] = 1.0f;
	flat.data[2][2] = 0.0f;
	Check(!FaceFrameIn(flat, NiMatrix33::Identity(), frame), "the up along the forward: no frame");
}

void TestBetween() {
	std::printf("The angle between two rotations\n");
	Check(Near(RotationDegreesBetween(NiMatrix33::Identity(), NiMatrix33::Identity()), 0.0f, 0.05f), "the same: 0");
	const NiMatrix33 a = Turn(P(0.2f, 0.5f, 0.1f), 50.0f);
	Check(Near(RotationDegreesBetween(a, Turn(P(1.0f, 0.0f, 0.0f), 30.0f) * a), 30.0f, 0.05f), "a turn of 30: 30");
	Check(Near(RotationDegreesBetween(a, Turn(P(0.0f, 0.0f, 1.0f), 180.0f) * a), 180.0f, 0.05f), "a half turn: 180");
}

void TestGaze() {
	std::printf("The face's gaze against the glass\n");
	// The left eye's trace of the headset run of 2026-11-28 23:07 (log 2815,
	// 2865, 2818), the glass's frame and the eyes taken back from it
	// (docs/mirror-spec.md 18.1): the headset 33.3 down, its forward F.
	const NiPoint3 n = P(-0.093682f, 0.846925f, 0.523394f);
	const NiPoint3 right = P(-0.989655f, -0.021841f, -0.141796f);
	const NiPoint3 up = P(-0.108659f, -0.531263f, 0.84021f);
	const NiPoint3 centre = P(165.0f, -13.4f, 65.7f);
	const NiPoint3 eye = P(166.159268f, 17.757964f, 101.507807f);
	const NiPoint3 headset = P(-0.098793f, -0.829948f, -0.549023f);
	const MirrorGaze g = MirrorGazeOf(headset, eye, centre, right, up, n);
	Check(g.valid && Near(g.contactDegrees, 11.19f, 0.05f),
	      "the face along the headset: the reflection looks 11.2 degrees past the eye");
	Check(Near(g.rightDegrees, 11.18f, 0.1f) && Near(g.upDegrees, -0.6f, 0.1f),
	      "of it 11.2 to the glass's right, 0.6 down: across, not down");
	Check(Near(g.centreDegrees, 16.03f, 0.05f), "16.0 degrees from the line to the glass's middle");
	Check(g.meets && Near(g.meetRight, 8.90f, 0.05f) && Near(g.meetUp, -0.45f, 0.05f),
	      "its line meets the glass 8.9 units right of the eye's own reflection");
	const MirrorGaze contact = MirrorGazeOf(n * -1.0f, eye, centre, right, up, n);
	Check(contact.valid && Near(contact.contactDegrees, 0.0f, 0.05f) && contact.meets && Near(contact.meetRight, 0.0f) &&
	          Near(contact.meetUp, 0.0f),
	      "the face square into the glass: eye contact, its line on the eye's own reflection");
	Check(Near(contact.centreDegrees, 18.52f, 0.05f), "the glass's middle 18.5 degrees off it then");
	const MirrorGaze away = MirrorGazeOf(n, eye, centre, right, up, n);
	Check(away.valid && Near(away.contactDegrees, 180.0f, 0.05f) && !away.meets,
	      "the face turned away from the glass: 180, no meeting");
	Check(!MirrorGazeOf(P(kNaN, 0.0f, 0.0f), eye, centre, right, up, n).valid, "a face of no number: not measured");
	Check(!MirrorGazeOf(P(0.0f, 0.0f, 0.0f), eye, centre, right, up, n).valid, "no face: not measured");
	Check(!MirrorGazeOf(headset, centre, centre, right, up, n).valid, "the eye on the glass's middle: not measured");
}

void TestCost() {
	std::printf("The cost line's gaze\n");
	MirrorGazeCost c;
	MirrorGaze g;
	g.valid = true;
	g.contactDegrees = 4.0f;
	NoteMirrorGaze(c, g);
	g.contactDegrees = 12.0f;
	NoteMirrorGaze(c, g);
	NoteMirrorGaze(c, MirrorGaze{});
	Check(c.measured == 2 && Near(static_cast<float>(MeanMirrorGaze(c)), 8.0f) && Near(c.mostDegrees, 12.0f),
	      "measured passes counted, mean and most; an unmeasured one left out");
	Check(Near(static_cast<float>(MeanMirrorGaze(MirrorGazeCost{})), 0.0f), "none: a mean of 0");
}

}  // namespace

int main() {
	TestUsable();
	TestKeep();
	TestFrame();
	TestBetween();
	TestGaze();
	TestCost();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
