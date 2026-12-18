// Checks the fingers' Havok bodies (game/FingerBodyLogic.h): each link's span
// from the drawn joints, the turn along a link, the pose on the controller,
// the capsule, the palm cut at the knuckles, a rebuild and the joints' age.

#include <cmath>
#include <cstdio>

#include "game/FingerBodyLogic.h"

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

bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

bool NearPoint(const NiPoint3& a, const NiPoint3& b, float eps = 1e-3f) {
	return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps);
}

NiPoint3 Column(const NiMatrix33& m, int j) { return NiPoint3{m.data[0][j], m.data[1][j], m.data[2][j]}; }

float Dot(const NiPoint3& a, const NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

float Det(const NiMatrix33& m) {
	return m.data[0][0] * (m.data[1][1] * m.data[2][2] - m.data[1][2] * m.data[2][1]) -
	       m.data[0][1] * (m.data[1][0] * m.data[2][2] - m.data[1][2] * m.data[2][0]) +
	       m.data[0][2] * (m.data[1][0] * m.data[2][1] - m.data[1][1] * m.data[2][0]);
}

bool Orthonormal(const NiMatrix33& m) {
	for (int i = 0; i < 3; ++i) {
		for (int j = 0; j < 3; ++j) {
			if (!Near(Dot(Column(m, i), Column(m, j)), i == j ? 1.0f : 0.0f)) {
				return false;
			}
		}
	}
	return Near(Det(m), 1.0f);
}

// A straight index finger along +y from 5 units ahead of the grip, links 3, 2 and 1.5 long.
FingerJoints StraightIndex() {
	FingerJoints j;
	j.valid[3] = j.valid[4] = j.valid[5] = true;
	j.at[3] = NiPoint3{1.0f, 5.0f, 0.0f};
	j.at[4] = NiPoint3{1.0f, 8.0f, 0.0f};
	j.at[5] = NiPoint3{1.0f, 10.0f, 0.0f};
	return j;
}

void TestSpans() {
	std::printf("A link's span\n");
	const FingerJoints j = StraightIndex();
	const BodySpan first = FingerLinkSpan(j, 3);
	Check(first.valid && NearPoint(first.a, j.at[3]) && NearPoint(first.b, j.at[4]), "the first link: its joint to the next");
	const BodySpan last = FingerLinkSpan(j, 5);
	Check(last.valid && NearPoint(last.b, NiPoint3{1.0f, 11.6f, 0.0f}),
	      "the last link: past its joint by 0.8 of the link before (2 -> 1.6)");
	Check(Near(SpanLength(last), 1.6f), "its length 1.6");
	FingerJoints gap = j;
	gap.valid[4] = false;
	Check(!FingerLinkSpan(gap, 3).valid, "the next joint missing: no first link");
	Check(!FingerLinkSpan(gap, 5).valid, "the joint before missing: no last link");
	Check(!FingerLinkSpan(gap, 4).valid, "its own joint missing: no link");
	Check(!FingerLinkSpan(j, 0).valid, "the thumb not read: none");
	Check(!FingerLinkSpan(j, -1).valid && !FingerLinkSpan(j, kFingerJoints).valid, "an index outside the table: none");
	FingerJoints shortLink = j;
	shortLink.at[4] = NiPoint3{1.0f, 5.1f, 0.0f};
	Check(!FingerLinkSpan(shortLink, 3).valid, "0.1 units long: no finger link");
	FingerJoints longLink = j;
	longLink.at[4] = NiPoint3{1.0f, 15.0f, 0.0f};
	Check(!FingerLinkSpan(longLink, 3).valid, "10 units long: no finger link");
	FingerJoints far = j;
	far.at[3] = NiPoint3{1.0f, 45.0f, 0.0f};
	far.at[4] = NiPoint3{1.0f, 48.0f, 0.0f};
	Check(!FingerLinkSpan(far, 3).valid, "45 units from the grip: read before the hand was placed, refused");
}

void TestTurn() {
	std::printf("The turn along a link\n");
	const NiPoint3 dirs[] = {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.6f, -0.8f},
	                         {1.0f, 0.0f, 0.0f}, {-0.96f, 0.28f, 0.0f}, {0.0f, -1.0f, 0.0f}};
	bool allY = true;
	bool allRight = true;
	for (const NiPoint3& d : dirs) {
		const NiMatrix33 m = AlongY(d);
		allY = allY && NearPoint(Column(m, 1), d);
		allRight = allRight && Orthonormal(m);
	}
	Check(allY, "its y is the link's direction - straight, curled down, half way, sideways and back");
	Check(allRight, "a rotation each time: orthonormal, no mirror");
	const NiMatrix33 a = AlongY(NiPoint3{0.0f, 0.6f, -0.8f});
	const NiMatrix33 b = AlongY(NiPoint3{0.0f, 0.5878f, -0.8090f});
	Check(Dot(Column(a, 0), Column(b, 0)) > 0.99f, "a finger curling a little further: the roll stays (no flip)");
	const NiMatrix33 c = AlongY(NiPoint3{0.89f, 0.4560f, 0.0f});
	const NiMatrix33 d = AlongY(NiPoint3{0.91f, 0.4146f, 0.0f});
	Check(Orthonormal(c) && Orthonormal(d), "either side of the sideways switch: still rotations");
}

void TestPose() {
	std::printf("The pose on the controller\n");
	NiMatrix33 turn = NiMatrix33::Identity();  // the controller turned 90 degrees about z
	turn.data[0][0] = 0.0f;
	turn.data[0][1] = -1.0f;
	turn.data[1][0] = 1.0f;
	turn.data[1][1] = 0.0f;
	const NiPoint3 at{100.0f, 200.0f, 50.0f};
	const BodySpan span = FingerLinkSpan(StraightIndex(), 3);
	const FingerBodyPose pose = FingerLinkPose(turn, at, span);
	Check(NearPoint(pose.pos, NiPoint3{95.0f, 201.0f, 50.0f}), "the joint carried onto the controller");
	Check(NearPoint(Column(pose.rot, 1), NiPoint3{-1.0f, 0.0f, 0.0f}), "the link's direction turned with it");
	const CapsuleSpec c = FingerCapsule(SpanLength(span));
	const NiPoint3 tip = pose.pos + pose.rot * (c.b * (1.0f / kHavokPerUnit));
	Check(NearPoint(tip, at + turn * span.b), "the capsule's far end on the next joint");
	Check(NearPoint(c.a, NiPoint3{0.0f, 0.0f, 0.0f}) && Near(c.radius, kFingerBodyRadiusUnits * kHavokPerUnit),
	      "from the joint, about 1 cm round");
}

void TestPalm() {
	std::printf("The palm\n");
	BodySpan hand;
	hand.valid = true;
	hand.a = NiPoint3{0.0f, -10.0f, 0.0f};
	hand.b = NiPoint3{0.0f, 4.0f, 2.0f};
	const BodySpan palm = PalmOfHandSpan(hand);
	Check(palm.valid && NearPoint(palm.a, hand.a) && NearPoint(palm.b, NiPoint3{0.0f, -3.0f, 1.0f}),
	      "from the wrist to the knuckles, halfway to the fingertips");
	Check(!PalmOfHandSpan(BodySpan{}).valid, "no hand read: no palm (the constants)");
}

void TestPalmEdges() {
	std::printf("The palm's edges\n");
	FingerJoints j = StraightIndex();
	j.valid[12] = true;
	j.at[12] = NiPoint3{-4.0f, 4.0f, 0.0f};
	j.wristValid = true;
	j.wrist = NiPoint3{0.0f, -4.0f, 0.0f};
	const BodySpan index = PalmEdgeSpan(j, 0);
	Check(index.valid && NearPoint(index.a, j.wrist) && NearPoint(index.b, j.at[3]),
	      "the index side: from the wrist to the index finger's base");
	const BodySpan little = PalmEdgeSpan(j, 2);
	Check(little.valid && NearPoint(little.b, j.at[12]), "the little finger's side: to its base");
	FingerJoints noWrist = j;
	noWrist.wristValid = false;
	Check(!PalmEdgeSpan(noWrist, 0).valid, "no wrist read: no edge");
	FingerJoints noLittle = j;
	noLittle.valid[12] = false;
	Check(!PalmEdgeSpan(noLittle, 2).valid && PalmEdgeSpan(noLittle, 0).valid && !PalmEdgeSpan(noLittle, 1).valid,
	      "the little finger not read (nor the middle one here): only their edges missing");
	FingerJoints tiny = j;
	tiny.wrist = NiPoint3{1.0f, 4.5f, 0.0f};
	Check(!PalmEdgeSpan(tiny, 0).valid, "half a unit from the wrist: no palm");
	Check(!PalmEdgeSpan(j, -1).valid && !PalmEdgeSpan(j, kPalmEdges).valid, "no such edge");
	Check(Near(FingerCapsule(5.0f, kPalmBodyRadiusUnits).radius, kPalmBodyRadiusUnits * kHavokPerUnit),
	      "an edge's capsule is the palm's thickness round");
}

void TestPalmNormal() {
	std::printf("The palm's way\n");
	FingerJoints j = StraightIndex();
	j.valid[6] = j.valid[12] = true;
	j.at[3] = NiPoint3{2.0f, 5.0f, 0.0f};    // the index finger's base
	j.at[6] = NiPoint3{0.0f, 5.0f, 0.0f};    // the middle finger's
	j.at[12] = NiPoint3{-3.0f, 4.0f, 0.0f};  // the little finger's
	j.wristValid = true;
	j.wrist = NiPoint3{0.0f, -4.0f, 0.0f};
	j.palmValid = true;
	j.palmNormal = NiPoint3{0.3f, 0.6f, -0.74f};  // the fingers close down and forward
	NiPoint3 n;
	Check(PalmNormalFromJoints(j, n) && NearPoint(n, NiPoint3{0.0f, 0.0f, -1.0f}),
	      "the palm's plane's normal, on the side the fingers close to (a lean in the hint does not count)");
	j.palmNormal = NiPoint3{0.0f, 0.2f, 0.9f};
	Check(PalmNormalFromJoints(j, n) && NearPoint(n, NiPoint3{0.0f, 0.0f, 1.0f}), "the other side when they close up");
	FingerJoints noLittle = j;
	noLittle.valid[12] = false;
	Check(!PalmNormalFromJoints(noLittle, n), "the little finger not read: no way");
	FingerJoints noHint = j;
	noHint.palmValid = false;
	Check(!PalmNormalFromJoints(noHint, n), "no curl read: no side");
}

void TestRebuildAndAge() {
	std::printf("A rebuild, and the joints' age\n");
	Check(!FingerLengthMoved(3.0f, 3.4f) && FingerLengthMoved(3.0f, 3.6f) && FingerLengthMoved(3.0f, 2.4f),
	      "made anew past half a unit either way");
	Check(FingerJointsFresh(0) && FingerJointsFresh(kFingerJointsFreshSteps) &&
	          !FingerJointsFresh(kFingerJointsFreshSteps + 1),
	      "joints read two steps ago still place the fingers, three no longer");
}

}  // namespace

int main() {
	TestSpans();
	TestTurn();
	TestPose();
	TestPalm();
	TestPalmEdges();
	TestPalmNormal();
	TestRebuildAndAge();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
