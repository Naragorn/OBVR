// Checks the hands' brace on surfaces (game/HandBraceLogic.h): how much a
// hand braces by its distance and how that eases, the turn onto the surface,
// the braced pose, the edge from the probes, the slab and the fingers' curls.

#include <cmath>
#include <cstdio>

#include "game/HandBraceLogic.h"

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

bool Orthonormal(const NiMatrix33& m) {
	for (int i = 0; i < 3; ++i) {
		for (int j = 0; j < 3; ++j) {
			if (!Near(Dot3(Column(m, i), Column(m, j)), i == j ? 1.0f : 0.0f)) {
				return false;
			}
		}
	}
	return Near(Dot3(Cross3(Column(m, 0), Column(m, 1)), Column(m, 2)), 1.0f);
}

void TestWeight() {
	std::printf("How much it braces\n");
	Check(BraceTargetWeight(true, kBraceReachUnits + 0.1f) == 0.0f, "past 3 cm: not at all");
	Check(BraceTargetWeight(true, kBraceFullUnits) == 1.0f && BraceTargetWeight(true, -2.0f) == 1.0f,
	      "within 2 cm, or into it: fully");
	const float mid = BraceTargetWeight(true, 0.5f * (kBraceReachUnits + kBraceFullUnits));
	Check(Near(mid, 0.5f), "halfway: half");
	Check(BraceTargetWeight(false, 0.0f) == 0.0f, "no surface: none");
	Check(BraceTargetWeight(true, std::nanf("")) == 0.0f, "a distance that is no number: none");
	float w = 0.0f;
	w = StepBraceWeight(w, 1.0f, 0.1f);
	Check(Near(w, 0.5f), "eases in at 5 a second: half in a tenth");
	w = StepBraceWeight(w, 1.0f, 0.2f);
	Check(Near(w, 1.0f), "and stops at its target");
	w = StepBraceWeight(w, 0.0f, 0.1f);
	Check(Near(w, 0.6f), "eases out at 4 a second");
	Check(Near(StepBraceWeight(0.3f, 0.6f, 5.0f), 0.3f), "a frame's time that is too long counts nothing");
}

void TestTurn() {
	std::printf("The turn\n");
	const NiPoint3 down{0.0f, 0.0f, -1.0f};
	const NiPoint3 ahead{0.0f, 1.0f, 0.0f};
	const NiMatrix33 full = TurnTowards(down, ahead, 1.0f);
	Check(NearPoint(full * down, ahead) && Orthonormal(full), "all the way: down becomes ahead, a rotation");
	const NiMatrix33 half = TurnTowards(down, ahead, 0.5f);
	const NiPoint3 h = half * down;
	Check(Near(h.y, std::sqrt(0.5f)) && Near(h.z, -std::sqrt(0.5f)), "half the share: half the angle");
	Check(NearPoint(TurnTowards(down, down, 1.0f) * ahead, ahead), "already there: no turn");
	const NiMatrix33 back = TurnTowards(down, NiPoint3{0.0f, 0.0f, 1.0f}, 1.0f);
	Check(NearPoint(back * down, NiPoint3{0.0f, 0.0f, 1.0f}) && Orthonormal(back), "opposite: turned about a side");
	Check(SideFacing(down, NiPoint3{0.0f, 0.0f, 1.0f}) == BraceSide::Palm, "a palm down over a floor: the palm");
	Check(SideFacing(NiPoint3{0.0f, 0.0f, 1.0f}, NiPoint3{0.0f, 0.0f, 1.0f}) == BraceSide::Back,
	      "a palm up over a floor: the back of the hand");
	Check(SideFacing(down, NiPoint3{0.0f, -1.0f, 0.0f}) == BraceSide::Palm, "edge-on to a wall: the palm's way");
	Check(SideFacing(NiPoint3{0.0f, -0.3f, 0.95f}, NiPoint3{0.0f, -1.0f, 0.0f}) == BraceSide::Back,
	      "the palm turned a little away from a wall ahead: the back");
}

void TestAlign() {
	std::printf("Only as far as the controller leans\n");
	const NiPoint3 up{0.0f, 0.0f, 1.0f};
	Check(Near(AlignAngle(NiPoint3{0.0f, 0.0f, -1.0f}, up), 0.0f) && Near(AlignAngle(up, up), 0.0f),
	      "palm or back flat to it: 0 degrees");
	Check(Near(AlignAngle(NiPoint3{1.0f, 0.0f, 0.0f}, up), 1.5708f), "edge-on: 90 degrees");
	Check(AlignShare(0.30f) == 1.0f, "17 degrees off: fully");
	Check(AlignShare(kBraceMostAlign) == 0.0f && AlignShare(1.5f) == 0.0f, "40 degrees or more: not at all");
	const float mid = AlignShare(0.5f * (kBraceFullAlign + kBraceMostAlign));
	Check(Near(mid, 0.5f), "halfway between 25 and 40: half, eased");
}

void TestKeep() {
	std::printf("The surface kept while the palm is in it\n");
	Check(KeepsSurface(-20.0f, true, false, 0.0f), "29 cm in, nothing met, still beside the palm: kept");
	Check(!KeepsSurface(-20.0f, false, false, 0.0f), "past its edge: let go");
	Check(!KeepsSurface(-43.0f, true, false, 0.0f), "past 60 cm: let go");
	Check(!KeepsSurface(4.0f, true, false, 0.0f), "off it and nothing met: not kept");
	Check(KeepsSurface(-3.0f, true, true, 0.1f), "in it and another side met from within: kept");
	Check(!KeepsSurface(-3.0f, true, true, 0.95f), "the same surface met afresh: that one");
	Check(!KeepsSurface(1.0f, true, true, 0.1f), "off it and another met: the other");
}

void TestMissed() {
	std::printf("A finger that misses goes with its neighbours\n");
	float post[5] = {-1.0f, -1.0f, 0.8f, 0.7f, 0.6f};
	MissedGoWithNeighbours(post);
	Check(Near(post[1], 0.8f) && Near(post[2], 0.8f) && Near(post[4], 0.6f), "the index finger with the middle one");
	Check(post[0] < 0.0f, "the thumb left to itself");
	float far[5] = {0.2f, -1.0f, -1.0f, -1.0f, 0.5f};
	MissedGoWithNeighbours(far);
	Check(Near(far[1], 0.5f) && Near(far[2], 0.5f) && Near(far[3], 0.5f), "from the far end as well, never the thumb's");
	float none[5] = {-1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
	MissedGoWithNeighbours(none);
	Check(none[1] < 0.0f && none[4] < 0.0f, "none touches: all the controller's");
	float flat[5] = {0.0f, 0.0f, 0.1f, 0.0f, 0.0f};
	MissedGoWithNeighbours(flat);
	Check(Near(flat[1], 0.0f) && Near(flat[2], 0.1f), "all touch: as they are");
}

void TestPose() {
	std::printf("The braced pose\n");
	// A hand whose palm faces ahead (+y), its middle 3 units ahead of the grip, 6 units over a floor at z 0.
	const NiMatrix33 rot = NiMatrix33::Identity();
	const NiPoint3 grip{10.0f, 20.0f, 6.0f};
	const NiPoint3 palmLocal{0.0f, 3.0f, 0.0f};
	const NiPoint3 palmNormalLocal{0.0f, 1.0f, 0.0f};
	const NiPoint3 floorPoint{0.0f, 0.0f, 0.0f};
	const NiPoint3 up{0.0f, 0.0f, 1.0f};
	const BracePose none = BracedPose(rot, grip, palmLocal, palmNormalLocal, floorPoint, up, 0.0f);
	Check(NearPoint(none.pos, grip) && NearPoint(Column(none.rot, 1), Column(rot, 1)), "weight 0: as it was");
	const BracePose full = BracedPose(rot, grip, palmLocal, palmNormalLocal, floorPoint, up, 1.0f);
	Check(NearPoint(full.rot * palmNormalLocal, NiPoint3{0.0f, 0.0f, -1.0f}), "weight 1: the palm faces the floor");
	const NiPoint3 palmAt = full.pos + full.rot * palmLocal;
	Check(Near(palmAt.x, 10.0f) && Near(palmAt.y, 23.0f), "turned about the palm's middle: it stays over its place");
	Check(Near(palmAt.z, 6.0f - kBraceSettleMostUnits), "settled onto it by at most 3 units");
	const NiPoint3 low{10.0f, 20.0f, 2.0f};
	const BracePose near = BracedPose(rot, low, palmLocal, palmNormalLocal, floorPoint, up, 1.0f);
	Check(Near((near.pos + near.rot * palmLocal).z, kPalmRestUnits), "near it: resting on it, the palm's half thickness off");
	const NiPoint3 into{10.0f, 20.0f, 0.5f};
	const BracePose inside = BracedPose(rot, into, palmLocal, palmNormalLocal, floorPoint, up, 1.0f);
	Check(Near((inside.pos + inside.rot * palmLocal).z, kPalmRestUnits), "closer than resting: lifted onto it");
	const BracePose backDown = BracedPose(rot, grip, palmLocal, palmNormalLocal, floorPoint, up, 1.0f, BraceSide::Back);
	Check(NearPoint(backDown.rot * palmNormalLocal, up), "the back of the hand onto it: the palm faces away");
	Check(Near((backDown.pos + backDown.rot * palmLocal).z, 6.0f - kBraceSettleMostUnits),
	      "and it settles the same, about the palm's middle");
	const NiPoint3 deep{10.0f, 20.0f, -10.0f};
	const BracePose under = BracedPose(rot, deep, palmLocal, palmNormalLocal, floorPoint, up, 1.0f);
	Check(Near((under.pos + under.rot * palmLocal).z, -10.0f + kBraceLiftMostUnits), "deep in it: lifted at most 6 units");
}

void TestEdge() {
	std::printf("The edge and the slab\n");
	bool all[kEdgeProbes] = {true, true, true, true};
	Check(EdgeDistance(all) < 0.0f, "every probe on the surface: no edge within reach");
	bool edge[kEdgeProbes] = {true, true, false, false};
	Check(Near(EdgeDistance(edge), 7.5f), "the third probe off it: the edge between 6 and 9");
	bool over[kEdgeProbes] = {false, false, false, false};
	Check(Near(EdgeDistance(over), 1.5f), "the first probe off it: the edge just past the palm's middle");
	const NiPoint3 up{0.0f, 0.0f, 1.0f};
	Check(ProbeMetSurface(true, true, NiPoint3{5.0f, 0.0f, 1.0f}, NiPoint3{0.0f, 0.0f, 0.0f}, up),
	      "a hit a unit above the plane: the surface");
	Check(!ProbeMetSurface(true, true, NiPoint3{5.0f, 0.0f, -3.0f}, NiPoint3{0.0f, 0.0f, 0.0f}, up),
	      "three units below: the floor under a table's edge, not the table");
	Check(!ProbeMetSurface(true, false, NiPoint3{5.0f, 0.0f, 0.0f}, NiPoint3{0.0f, 0.0f, 0.0f}, up),
	      "a loose thing: not the surface");
	NiPoint3 along;
	Check(FingersAlongSurface(NiPoint3{0.0f, 0.6f, -0.8f}, up, along) && NearPoint(along, NiPoint3{0.0f, 1.0f, 0.0f}),
	      "fingers pointing down and ahead: ahead along the surface");
	Check(!FingersAlongSurface(NiPoint3{0.0f, 0.0f, -1.0f}, up, along), "straight into it: no way along");
	const HeldShapeInHand slab = SlabInWorld(NiPoint3{0.0f, 0.0f, 0.0f}, up, NiPoint3{0.0f, 1.0f, 0.0f}, 7.5f);
	const float farFace = Dot3(slab.centre, slab.axis[0]) + slab.half[0];
	const float top = Dot3(slab.centre, slab.axis[2]) + slab.half[2];
	Check(Near(farFace, 7.5f) && Near(top, 0.0f), "with an edge: its far face at the edge, its top the surface");
	const HeldShapeInHand open = SlabInWorld(NiPoint3{0.0f, 0.0f, 0.0f}, up, NiPoint3{0.0f, 1.0f, 0.0f}, -1.0f);
	Check(Near(Dot3(open.centre, open.axis[0]), 0.0f), "without one: it reaches as far every way");
	NiMatrix33 boneRot = NiMatrix33::Identity();
	boneRot.data[0][0] = 0.0f;
	boneRot.data[0][1] = -1.0f;
	boneRot.data[1][0] = 1.0f;
	boneRot.data[1][1] = 0.0f;
	const HeldShapeInHand local = SlabInHandBone(slab, boneRot, NiPoint3{0.0f, 2.0f, 0.0f}, 2.0f);
	const NiPoint3 back = boneRot * (local.centre * 2.0f) + NiPoint3{0.0f, 2.0f, 0.0f};
	Check(NearPoint(back, slab.centre) && Near(local.half[2], slab.half[2] / 2.0f),
	      "into the hand bone's frame and units, and back");
}

void TestCurls() {
	std::printf("The fingers\n");
	Check(Near(BracedCurl(0.8f, 0.1f, true, 1.0f), 0.1f), "fully braced: the curl that touches");
	Check(Near(BracedCurl(0.8f, 0.2f, true, 0.5f), 0.5f), "half: halfway there");
	Check(Near(BracedCurl(0.8f, 0.2f, false, 1.0f), 0.8f), "a finger that touches nothing keeps the controller's");
	Check(Near(BracedCurl(0.8f, 0.2f, true, 0.0f), 0.8f), "not braced: the controller's");
}

}  // namespace

int main() {
	Check(BraceTargetWeight(true, 3.0f) == 0 && kPalmRestUnits <= 1.4f, "no early palm snap or visible air cushion");
	TestWeight();
	TestTurn();
	TestAlign();
	TestKeep();
	TestMissed();
	TestPose();
	TestEdge();
	TestCurls();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
