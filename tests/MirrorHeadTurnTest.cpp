// Checks the head in the mirror turned with the headset (game/MirrorHeadTurnLogic.h,
// docs/mirror-spec.md 17 and 18): the face (the face mesh as the held head
// carries it) becomes the headset's frame for any headset - level and facing
// the body's way, turned, nodded, tilted, the body lagging - whatever way the
// idle's held head looked, which the plan reports; the face's own eyes then
// stand on the cameras' line of sight; the local under a leaned and a
// race-scaled parent; and every refusal in its order.

#include <cmath>
#include <cstdio>
#include <limits>

#include "core/MathFns.h"
#include "core/Rotation.h"
#include "game/MirrorHeadTurnLogic.h"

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

// A turn by `degrees` about the unit-made `axis` (Rodrigues).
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

NiMatrix33 Yaw(float degrees) { return Turn(P(0.0f, 0.0f, 1.0f), degrees); }

NiPoint3 Col(const NiMatrix33& m, int c) { return P(m.data[0][c], m.data[1][c], m.data[2][c]); }

// The vanilla face's skin to bone for Bip01 Head (HeadHuman.nif, NiSkinData
// bone 0): the face's forward along the bone's +y, its up along the bone's +x.
NiMatrix33 VanillaSkinToBone() {
	NiMatrix33 m{};
	const float v[9] = {0.0f, 0.0028f, 1.0f, 0.0f, 1.0f, -0.0028f, -1.0f, 0.0f, 0.0f};
	for (int i = 0; i < 9; ++i) {
		m.data[i / 3][i % 3] = v[i];
	}
	return m;
}

MirrorHeadFace VanillaFace() {
	MirrorHeadFace f;
	f.valid = true;
	f.skinToBone = VanillaSkinToBone();
	return f;
}

// The face's frame (right, forward, up) in the world for a head's world turn.
NiMatrix33 FaceOf(const NiMatrix33& headWorld) {
	NiMatrix33 frame = NiMatrix33::Identity();
	FaceFrameIn(headWorld, VanillaSkinToBone(), frame);
	return frame;
}

// A held head whose face looks `faceYaw` left and `facePitch` up of the body
// facing `bodyYaw`: the face's frame turned so, through the vanilla skin.
NiMatrix33 HeldHeadLooking(float bodyYaw, float faceYaw, float facePitch) {
	const NiMatrix33 faceFrame = Yaw(bodyYaw + faceYaw) * Turn(P(1.0f, 0.0f, 0.0f), facePitch);
	return faceFrame * InverseMatrix(VanillaSkinToBone());
}

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
const int kRoot = 1;

// A body facing `bodyYaw` degrees (its root's heading, HeadingOf's sense), its
// held head bone turned some way of its own (the idle's), the headset turned
// `headset`.
MirrorHeadRest RestFor(float bodyYaw, const NiMatrix33& headset) {
	MirrorHeadRest r;
	r.noted = true;
	r.root = &kRoot;
	// Bip01's own frame in the world: the body's yaw, and a basis of its own
	// (a skeleton's root is not the identity at heading 0).
	r.rootRot = Yaw(bodyYaw) * Turn(P(1.0f, 0.0f, 0.0f), 90.0f);
	// The idle's held head: its face 12 to the left and 18 down of the body's
	// facing, a way of its own (the bone's axes are the skin's, not the body's).
	r.headRot = HeldHeadLooking(bodyYaw, 12.0f, -18.0f);
	r.headsetValid = true;
	r.headset = headset;
	return r;
}

void TestLevelForward() {
	std::printf("The headset level, facing the body's way\n");
	const MirrorHeadRest rest = RestFor(70.0f, Yaw(70.0f));
	const MirrorHeadTurn t = PlanMirrorHeadTurn(rest, VanillaFace());
	Check(t.refusal == MirrorHeadTurnRefusal::None, "turned");
	Check(NearMatrix(FaceOf(t.world), rest.headset, 0.001f),
	      "the face is the headset's frame: forward along its forward, up along its up");
	Check(!NearMatrix(t.world, rest.headRot, 0.01f),
	      "not the held head: the idle's face 12 left and 18 down is turned onto the headset");
	Check(Near(t.degrees, 0.0f, 0.01f) && Near(t.yawDegrees, 0.0f, 0.01f) && Near(t.pitchDegrees, 0.0f, 0.01f) &&
	          Near(t.rollDegrees, 0.0f, 0.01f),
	      "no turn from the body's facing");
	Check(Near(t.heldFaceYawDegrees, 12.0f, 0.05f) && Near(t.heldFacePitchDegrees, -18.0f, 0.05f) &&
	          Near(t.heldFaceRollDegrees, 0.0f, 0.05f),
	      "the held face read as 12 left and 18 down of the body's facing - the old plan's miss");
	// The section 17 plan (headset x facing^T x held) left the face that far off.
	const NiMatrix33 old = rest.headset * InverseMatrix(Yaw(70.0f)) * rest.headRot;
	const NiPoint3 of = Col(FaceOf(old), 1);
	const NiPoint3 hf = Col(rest.headset, 1);
	const float cosine = of.x * hf.x + of.y * hf.y + of.z * hf.z;
	Check(Near(std::acos(cosine) * math::kRadiansToDegrees, 21.5f, 0.1f),
	      "under the old plan the face looked 21.5 degrees off the headset's forward (12 left, 18 down)");
	MirrorHeadRest straight = rest;
	straight.headRot = HeldHeadLooking(70.0f, 0.0f, 0.0f);
	const MirrorHeadTurn ts = PlanMirrorHeadTurn(straight, VanillaFace());
	Check(NearMatrix(ts.world, straight.headRot, 0.001f), "a held face looking straight along the facing: the head as held");
}

void TestTurns() {
	std::printf("A turn, a nod and a tilt of the headset turn the face onto it\n");
	const float body = 70.0f;
	const NiPoint3 right = P(std::cos(body * math::kDegreesToRadians), std::sin(body * math::kDegreesToRadians), 0.0f);
	const NiPoint3 forward =
		P(-std::sin(body * math::kDegreesToRadians), std::cos(body * math::kDegreesToRadians), 0.0f);
	{
		const MirrorHeadRest rest = RestFor(body, Yaw(body + 30.0f));
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest, VanillaFace());
		Check(NearMatrix(FaceOf(t.world), rest.headset, 0.001f), "30 degrees to the left: the face 30 to the left");
		Check(Near(t.yawDegrees, 30.0f, 0.01f) && Near(t.pitchDegrees, 0.0f, 0.01f) && Near(t.rollDegrees, 0.0f, 0.01f) &&
		          Near(t.degrees, 30.0f, 0.01f),
		      "read as 30 to the left, no nod, no tilt");
	}
	{
		const NiMatrix33 down = Turn(right, -40.0f);
		const MirrorHeadRest rest = RestFor(body, down * Yaw(body));
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest, VanillaFace());
		Check(NearMatrix(FaceOf(t.world), rest.headset, 0.001f) && Near(Col(FaceOf(t.world), 1).z, std::sin(-0.6981317f)),
		      "40 degrees down: the face 40 down, not 40 more than the idle's own");
		Check(Near(t.pitchDegrees, -40.0f, 0.01f) && Near(t.yawDegrees, 0.0f, 0.01f), "read as 40 down");
	}
	{
		const NiMatrix33 tilt = Turn(forward, 15.0f);
		const MirrorHeadRest rest = RestFor(body, tilt * Yaw(body));
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest, VanillaFace());
		Check(NearMatrix(FaceOf(t.world), rest.headset, 0.001f), "tilted 15 degrees: the face tilted 15");
		Check(Near(t.rollDegrees, 15.0f, 0.01f), "read as 15 towards the right ear");
	}
	{
		// The body lags the head (the torso's free turn): the headset 95, the body 70.
		const NiMatrix33 headset = Yaw(95.0f) * Turn(P(1.0f, 0.0f, 0.0f), -20.0f);
		const MirrorHeadRest rest = RestFor(body, headset);
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest, VanillaFace());
		Check(NearMatrix(FaceOf(t.world), headset, 0.001f), "any headset: the face is the headset's frame");
		Check(Near(t.yawDegrees, 25.0f, 0.01f) && Near(t.pitchDegrees, -20.0f, 0.01f), "read as 25 left and 20 down");
		const NiMatrix33 turn = t.world * InverseMatrix(rest.headRot);
		Check(Near(Determinant(turn), 1.0f, 0.001f) && NearMatrix(turn * InverseMatrix(turn), NiMatrix33::Identity()),
		      "the held head turned by a rotation about its own place, nothing else");
	}
}

void TestEyesOnTheCameras() {
	std::printf("The face's own eyes on the cameras' line of sight\n");
	// The face model's eyes, read from EyeLeft/RightHuman.nif: (+-2.05, 8.14,
	// 6.02), their middle (0, 8.14, 6.02). The placement (game/BodyPlacement.h)
	// puts the cameras at the head bone plus the headset's turn times (0, 5.6,
	// 6.0) ([Body] EyeForward, EyeUp).
	const NiPoint3 eyes = P(0.0f, 8.138f, 6.022f);
	const NiPoint3 placement = P(0.0f, 5.6f, 6.0f);
	const float body = -20.0f;
	MirrorHeadRest rest = RestFor(body, Yaw(body));
	rest.headset = Yaw(body + 50.0f) * Turn(P(1.0f, 0.0f, 0.0f), 25.0f) * Turn(P(0.0f, 1.0f, 0.0f), -10.0f);
	const MirrorHeadTurn t = PlanMirrorHeadTurn(rest, VanillaFace());
	const NiPoint3 drawn = t.world * (VanillaSkinToBone() * eyes);
	Check(NearPoint(drawn, rest.headset * eyes, 0.001f), "the face's eyes at the head bone plus the headset's turn times them");
	const NiPoint3 ahead = drawn - rest.headset * placement;
	const NiPoint3 f = Col(rest.headset, 1);
	const float along = ahead.x * f.x + ahead.y * f.y + ahead.z * f.z;
	const NiPoint3 across = ahead - f * along;
	Check(Near(along, 2.538f, 0.002f) && std::sqrt(across.LengthSquared()) < 0.023f,
	      "2.54 units ahead of the cameras along the headset's forward, 0.02 off its line");
}

void TestLocal() {
	std::printf("The local under the head's parent as it stands at the pass\n");
	MirrorHeadRest rest = RestFor(10.0f, Yaw(40.0f) * Turn(P(1.0f, 0.0f, 0.0f), -15.0f));
	const MirrorHeadTurn t = PlanMirrorHeadTurn(rest, VanillaFace());
	// The neck as the lean left it (a turn at the spine after the pose was read).
	const NiMatrix33 neck = Turn(P(0.7f, 0.1f, 0.0f), 18.0f) * Yaw(10.0f) * Turn(P(0.2f, 0.9f, 0.1f), 60.0f);
	NiMatrix33 local = NiMatrix33::Identity();
	Check(MirrorHeadLocalFor(t, rest, &kRoot, rest.rootRot, neck, local) == MirrorHeadTurnRefusal::None,
	      "a local for a leaned neck");
	Check(NearMatrix(neck * local, t.world), "under the leaned neck the head stands turned as planned: the lean not added");
	// A race's height laid into the rotation (game/NiMath.h InverseMatrix): the
	// third column 1.10 long.
	NiMatrix33 tall = NiMatrix33::Identity();
	tall.data[2][2] = 1.10f;
	MirrorHeadRest altmer = RestFor(10.0f, Yaw(40.0f));
	altmer.rootRot = Yaw(10.0f) * tall;
	altmer.headRot = Yaw(10.0f) * tall * Yaw(-10.0f) * HeldHeadLooking(10.0f, 12.0f, -18.0f);
	const MirrorHeadTurn ta = PlanMirrorHeadTurn(altmer, VanillaFace());
	const NiMatrix33 tallNeck = Yaw(10.0f) * tall * Turn(P(0.2f, 0.9f, 0.1f), 60.0f);
	Check(ta.refusal == MirrorHeadTurnRefusal::None && Near(ta.yawDegrees, 30.0f, 0.01f),
	      "a race's height: the turn read as from a plain body");
	Check(MirrorHeadLocalFor(ta, altmer, &kRoot, altmer.rootRot, tallNeck, local) == MirrorHeadTurnRefusal::None &&
	          NearMatrix(tallNeck * local, ta.world),
	      "a race's height: the head where planned");
	const NiMatrix33 turn = ta.world * InverseMatrix(altmer.headRot);
	Check(Near(Determinant(turn), 1.0f, 0.001f) && NearMatrix(FaceOf(ta.world), altmer.headset, 0.001f),
	      "a race's height: kept as the held head had it (turned by a rotation), the drawn face the headset's frame");
}

void TestRefusals() {
	std::printf("The refusals, in their order\n");
	MirrorHeadRest none;
	Check(PlanMirrorHeadTurn(none, VanillaFace()).refusal == MirrorHeadTurnRefusal::NoRest,
	      "nothing noted this frame: no rest");
	MirrorHeadRest r = RestFor(0.0f, Yaw(20.0f));
	r.headsetValid = false;
	Check(PlanMirrorHeadTurn(r, VanillaFace()).refusal == MirrorHeadTurnRefusal::NoHeadset, "no headset: not turned");
	r = RestFor(0.0f, Yaw(20.0f));
	Check(PlanMirrorHeadTurn(r, MirrorHeadFace{}).refusal == MirrorHeadTurnRefusal::NoFace, "no face read: not turned");
	MirrorHeadFace bent = VanillaFace();
	bent.skinToBone.data[0][2] = 1.2f;
	Check(PlanMirrorHeadTurn(r, bent).refusal == MirrorHeadTurnRefusal::NoFace, "a face skin's turn no rotation: not turned");
	MirrorHeadRest collapsed = r;
	collapsed.headRot = NiMatrix33{};
	Check(PlanMirrorHeadTurn(collapsed, VanillaFace()).refusal == MirrorHeadTurnRefusal::NoFace,
	      "a held head of scale 0: no face to turn, not turned");
	r.rootRot = Turn(P(0.0f, 1.0f, 0.0f), 90.0f);  // its right axis straight up: no heading
	Check(PlanMirrorHeadTurn(r, VanillaFace()).refusal == MirrorHeadTurnRefusal::NoFacing,
	      "a root with no heading: not turned");
	Check(PlanMirrorHeadTurn(r, MirrorHeadFace{}).refusal == MirrorHeadTurnRefusal::NoFace, "the face asked before the facing");
	r = RestFor(0.0f, Yaw(20.0f));
	r.headset.data[0][1] = kNaN;
	Check(PlanMirrorHeadTurn(r, VanillaFace()).refusal == MirrorHeadTurnRefusal::NotFinite,
	      "a headset of no number: not turned");
	Check(PlanMirrorHeadTurn(r, MirrorHeadFace{}).refusal == MirrorHeadTurnRefusal::NotFinite,
	      "a number asked before the face");
	r = RestFor(0.0f, Yaw(20.0f));
	r.headRot.data[2][2] = std::numeric_limits<float>::infinity();
	Check(PlanMirrorHeadTurn(r, VanillaFace()).refusal == MirrorHeadTurnRefusal::NotFinite, "a head of no number: not turned");
	r = RestFor(0.0f, Yaw(20.0f));
	r.headsetValid = false;
	r.rootRot = Turn(P(0.0f, 1.0f, 0.0f), 90.0f);
	Check(PlanMirrorHeadTurn(r, VanillaFace()).refusal == MirrorHeadTurnRefusal::NoHeadset,
	      "no headset asked before the facing");

	r = RestFor(0.0f, Yaw(20.0f));
	const MirrorHeadTurn t = PlanMirrorHeadTurn(r, VanillaFace());
	NiMatrix33 local = NiMatrix33::Identity();
	const NiMatrix33 neck = Yaw(5.0f);
	MirrorHeadTurn refused = t;
	refused.refusal = MirrorHeadTurnRefusal::NoFace;
	Check(MirrorHeadLocalFor(refused, r, &kRoot, r.rootRot, neck, local) == MirrorHeadTurnRefusal::NoFace,
	      "a refused plan stays refused at the pass");
	const int otherRoot = 2;
	Check(MirrorHeadLocalFor(t, r, &otherRoot, r.rootRot, neck, local) == MirrorHeadTurnRefusal::BodyMoved,
	      "another skeleton at the pass: the rest is not its");
	Check(MirrorHeadLocalFor(t, r, &kRoot, Yaw(1.0f), neck, local) == MirrorHeadTurnRefusal::BodyMoved,
	      "the root turned after the rest was read: not turned");
	NiMatrix33 mirrored = neck;
	mirrored.data[0][0] = -mirrored.data[0][0];
	mirrored.data[1][0] = -mirrored.data[1][0];
	mirrored.data[2][0] = -mirrored.data[2][0];
	Check(MirrorHeadLocalFor(t, r, &kRoot, r.rootRot, mirrored, local) == MirrorHeadTurnRefusal::Mirrored,
	      "a parent turned over (the left-handed mirror): not turned");
	NiMatrix33 broken = neck;
	broken.data[1][1] = kNaN;
	Check(MirrorHeadLocalFor(t, r, &kRoot, r.rootRot, broken, local) == MirrorHeadTurnRefusal::NotFinite,
	      "a parent of no number: not turned");
	for (int i = 0; i < static_cast<int>(MirrorHeadTurnRefusal::Count); ++i) {
		Check(MirrorHeadTurnRefusalName(static_cast<MirrorHeadTurnRefusal>(i))[0] != '?', "every refusal has a name");
	}
}

void TestFrames() {
	std::printf("Frame by frame: a face read that fails keeps the turned head (no flicker)\n");
	// Five passes of one session, the headset still: the face read, then not
	// read twice (a skin swapped mid-frame), then read again. Each pass plans
	// from what KeepMirrorHeadFace hands it, as game/MirrorHead.cpp does.
	const MirrorHeadRest rest = RestFor(30.0f, Yaw(45.0f) * Turn(P(1.0f, 0.0f, 0.0f), -33.3f));
	const int head = 7;
	MirrorHeadFaceKeep keep;
	const MirrorHeadFace reads[5] = {VanillaFace(), MirrorHeadFace{}, MirrorHeadFace{}, VanillaFace(), VanillaFace()};
	const NiMatrix33 first = PlanMirrorHeadTurn(rest, VanillaFace()).world;
	bool same = true;
	for (const MirrorHeadFace& read : reads) {
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest, KeepMirrorHeadFace(keep, &head, read));
		same = same && t.refusal == MirrorHeadTurnRefusal::None && NearMatrix(t.world, first, 1.0e-7f);
	}
	Check(same, "every pass turned, the same head: no frame of the held pose between");
	MirrorHeadFaceKeep fresh;
	const MirrorHeadTurn never = PlanMirrorHeadTurn(rest, KeepMirrorHeadFace(fresh, &head, MirrorHeadFace{}));
	Check(never.refusal == MirrorHeadTurnRefusal::NoFace, "a face never read: refused from the first pass on, never half turned");
}

void TestCost() {
	std::printf("The cost line's head turn\n");
	MirrorHeadTurnCost c;
	NoteMirrorHeadTurn(c, MirrorHeadTurnRefusal::None, 30.0f);
	NoteMirrorHeadTurn(c, MirrorHeadTurnRefusal::None, 10.0f);
	NoteMirrorHeadTurn(c, MirrorHeadTurnRefusal::BodyMoved, 50.0f);
	Check(c.asked == 3 && c.turned == 2, "asked and turned counted");
	Check(Near(MeanMirrorHeadTurn(c), 20.0f) && Near(c.mostDegrees, 30.0f), "the turn's mean and most over the turned");
	Check(c.lastRefusal == MirrorHeadTurnRefusal::BodyMoved, "the last refusal kept for the line");
	Check(Near(MeanMirrorHeadTurn(MirrorHeadTurnCost{}), 0.0f), "none: a mean of 0");
}

}  // namespace

int main() {
	TestLevelForward();
	TestTurns();
	TestEyesOnTheCameras();
	TestLocal();
	TestRefusals();
	TestFrames();
	TestCost();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
