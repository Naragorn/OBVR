// Checks the head in the mirror turned with the headset (game/MirrorHeadTurnLogic.h,
// docs/mirror-spec.md 17): the headset level and facing the body's way leaves
// the head as the held pose has it; a turn, a nod and a tilt turn it in the
// world about its own place by the headset's turn from the body's facing; the
// eyes then land where the body's placement put the cameras; the local under a
// leaned and a race-scaled parent; and every refusal in its order.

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
	r.headRot = Yaw(bodyYaw) * Turn(P(0.3f, -0.2f, 0.9f), 97.0f);  // the bone's axes are its own
	r.headsetValid = true;
	r.headset = headset;
	return r;
}

void TestLevelForward() {
	std::printf("The headset level, facing the body's way\n");
	const MirrorHeadRest rest = RestFor(70.0f, Yaw(70.0f));
	const MirrorHeadTurn t = PlanMirrorHeadTurn(rest);
	Check(t.refusal == MirrorHeadTurnRefusal::None, "turned");
	Check(NearMatrix(t.world, rest.headRot), "the head as the held pose has it");
	Check(Near(t.degrees, 0.0f, 0.01f) && Near(t.yawDegrees, 0.0f, 0.01f) && Near(t.pitchDegrees, 0.0f, 0.01f) &&
	          Near(t.rollDegrees, 0.0f, 0.01f),
	      "no turn from the body's facing");
}

void TestTurns() {
	std::printf("A turn, a nod and a tilt of the headset turn the head about its own place\n");
	const float body = 70.0f;
	const NiPoint3 right = P(std::cos(body * math::kDegreesToRadians), std::sin(body * math::kDegreesToRadians), 0.0f);
	const NiPoint3 forward =
		P(-std::sin(body * math::kDegreesToRadians), std::cos(body * math::kDegreesToRadians), 0.0f);
	{
		const MirrorHeadRest rest = RestFor(body, Yaw(body + 30.0f));
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest);
		Check(NearMatrix(t.world, Yaw(30.0f) * rest.headRot), "30 degrees to the left: the head turned 30 about the up");
		Check(Near(t.yawDegrees, 30.0f, 0.01f) && Near(t.pitchDegrees, 0.0f, 0.01f) && Near(t.rollDegrees, 0.0f, 0.01f) &&
		          Near(t.degrees, 30.0f, 0.01f),
		      "read as 30 to the left, no nod, no tilt");
	}
	{
		const NiMatrix33 down = Turn(right, -40.0f);
		const MirrorHeadRest rest = RestFor(body, down * Yaw(body));
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest);
		Check(NearMatrix(t.world, down * rest.headRot), "40 degrees down: the head nodded 40 about the body's right");
		Check(Near(t.pitchDegrees, -40.0f, 0.01f) && Near(t.yawDegrees, 0.0f, 0.01f), "read as 40 down");
	}
	{
		const NiMatrix33 tilt = Turn(forward, 15.0f);
		const MirrorHeadRest rest = RestFor(body, tilt * Yaw(body));
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest);
		Check(NearMatrix(t.world, tilt * rest.headRot), "tilted 15 degrees: the head tilted about the body's forward");
		Check(Near(t.rollDegrees, 15.0f, 0.01f), "read as 15 towards the right ear");
	}
	{
		// The body lags the head (the torso's free turn): the headset 95, the body 70.
		const NiMatrix33 headset = Yaw(95.0f) * Turn(P(1.0f, 0.0f, 0.0f), -20.0f);
		const MirrorHeadRest rest = RestFor(body, headset);
		const MirrorHeadTurn t = PlanMirrorHeadTurn(rest);
		Check(NearMatrix(t.world, headset * Yaw(-body) * rest.headRot),
		      "any headset: the head is the headset's turn from the body's facing on the held head");
		Check(Near(t.yawDegrees, 25.0f, 0.01f) && Near(t.pitchDegrees, -20.0f, 0.01f), "read as 25 left and 20 down");
	}
}

void TestEyesOnTheCameras() {
	std::printf("The eyes land where the placement put the cameras\n");
	// The placement (game/BodyPlacement.h): the eyes at the head bone plus the
	// headset's turn times (0, eyeForward, eyeUp). The head's own eyes, fixed in
	// the bone, stand there in the held pose with the headset level and facing
	// the body: e = headRot^-1 * facing * (0, 5.6, 6.0).
	const float body = -20.0f;
	const NiPoint3 offset = P(0.0f, 5.6f, 6.0f);
	MirrorHeadRest rest = RestFor(body, Yaw(body));
	const NiPoint3 inBone = InverseMatrix(rest.headRot) * (Yaw(body) * offset);
	rest.headset = Yaw(body + 50.0f) * Turn(P(1.0f, 0.0f, 0.0f), 25.0f) * Turn(P(0.0f, 1.0f, 0.0f), -10.0f);
	const MirrorHeadTurn t = PlanMirrorHeadTurn(rest);
	Check(NearPoint(t.world * inBone, rest.headset * offset, 0.001f),
	      "the head's eyes at the head bone plus the headset's turn times the placement's offset");
}

void TestLocal() {
	std::printf("The local under the head's parent as it stands at the pass\n");
	MirrorHeadRest rest = RestFor(10.0f, Yaw(40.0f) * Turn(P(1.0f, 0.0f, 0.0f), -15.0f));
	const MirrorHeadTurn t = PlanMirrorHeadTurn(rest);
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
	altmer.headRot = Yaw(10.0f) * tall * Turn(P(0.3f, -0.2f, 0.9f), 97.0f);
	const MirrorHeadTurn ta = PlanMirrorHeadTurn(altmer);
	const NiMatrix33 tallNeck = Yaw(10.0f) * tall * Turn(P(0.2f, 0.9f, 0.1f), 60.0f);
	Check(ta.refusal == MirrorHeadTurnRefusal::None && Near(ta.yawDegrees, 30.0f, 0.01f),
	      "a race's height: the turn read as from a plain body");
	Check(MirrorHeadLocalFor(ta, altmer, &kRoot, altmer.rootRot, tallNeck, local) == MirrorHeadTurnRefusal::None &&
	          NearMatrix(tallNeck * local, ta.world),
	      "a race's height: the head where planned, the scale kept as the held head had it");
}

void TestRefusals() {
	std::printf("The refusals, in their order\n");
	MirrorHeadRest none;
	Check(PlanMirrorHeadTurn(none).refusal == MirrorHeadTurnRefusal::NoRest, "nothing noted this frame: no rest");
	MirrorHeadRest r = RestFor(0.0f, Yaw(20.0f));
	r.headsetValid = false;
	Check(PlanMirrorHeadTurn(r).refusal == MirrorHeadTurnRefusal::NoHeadset, "no headset: not turned");
	r = RestFor(0.0f, Yaw(20.0f));
	r.rootRot = Turn(P(0.0f, 1.0f, 0.0f), 90.0f);  // its right axis straight up: no heading
	Check(PlanMirrorHeadTurn(r).refusal == MirrorHeadTurnRefusal::NoFacing, "a root with no heading: not turned");
	r = RestFor(0.0f, Yaw(20.0f));
	r.headset.data[0][1] = kNaN;
	Check(PlanMirrorHeadTurn(r).refusal == MirrorHeadTurnRefusal::NotFinite, "a headset of no number: not turned");
	r = RestFor(0.0f, Yaw(20.0f));
	r.headRot.data[2][2] = std::numeric_limits<float>::infinity();
	Check(PlanMirrorHeadTurn(r).refusal == MirrorHeadTurnRefusal::NotFinite, "a head of no number: not turned");
	r = RestFor(0.0f, Yaw(20.0f));
	r.headsetValid = false;
	r.rootRot = Turn(P(0.0f, 1.0f, 0.0f), 90.0f);
	Check(PlanMirrorHeadTurn(r).refusal == MirrorHeadTurnRefusal::NoHeadset, "no headset asked before the facing");

	r = RestFor(0.0f, Yaw(20.0f));
	const MirrorHeadTurn t = PlanMirrorHeadTurn(r);
	NiMatrix33 local = NiMatrix33::Identity();
	const NiMatrix33 neck = Yaw(5.0f);
	MirrorHeadTurn refused = t;
	refused.refusal = MirrorHeadTurnRefusal::NoHeadset;
	Check(MirrorHeadLocalFor(refused, r, &kRoot, r.rootRot, neck, local) == MirrorHeadTurnRefusal::NoHeadset,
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
	TestCost();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
