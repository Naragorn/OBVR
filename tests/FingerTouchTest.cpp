// Checks the fingers closing until they touch the held thing
// (game/FingerTouchLogic.h): the surface test of each kind of shape and the
// curl a finger stops at.

#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "game/FingerTouchLogic.h"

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

HeldShapeInHand Shape(GripKind kind, NiPoint3 centre, float a, float b, float c) {
	HeldShapeInHand s;
	s.kind = kind;
	s.centre = centre;
	s.half[0] = a;
	s.half[1] = b;
	s.half[2] = c;
	return s;
}

float Distance(const NiPoint3& a, const NiPoint3& b) {
	const NiPoint3 d = a - b;
	return std::sqrt(d.LengthSquared());
}

FingerChain IndexChain() {
	FingerChain c;
	c.linkPos[0] = NiPoint3{3.0f, 0.0f, 0.5f};
	c.linkPos[1] = NiPoint3{1.6f, 0.0f, 0.0f};
	c.linkPos[2] = NiPoint3{1.0f, 0.0f, 0.0f};
	c.tipLength = 0.8f;
	return c;
}

void TestSurface() {
	const HeldShapeInHand ball = Shape(GripKind::Round, NiPoint3{0.0f, 0.0f, 0.0f}, 2.0f, 2.0f, 2.0f);
	Check(TouchesHeld(ball, NiPoint3{1.9f, 0.0f, 0.0f}, 0.0f), "a ball: a point inside touches");
	Check(!TouchesHeld(ball, NiPoint3{1.5f, 1.5f, 0.0f}, 0.0f), "a ball: past its round edge does not");
	Check(TouchesHeld(ball, NiPoint3{2.2f, 0.0f, 0.0f}, 0.3f), "a ball: within the margin of its skin touches");
	const HeldShapeInHand rod = Shape(GripKind::Wrap, NiPoint3{0.0f, 0.0f, 0.0f}, 5.0f, 1.0f, 1.0f);
	Check(TouchesHeld(rod, NiPoint3{4.9f, 0.6f, 0.6f}, 0.0f), "a rod: inside its round section near an end");
	Check(!TouchesHeld(rod, NiPoint3{0.0f, 0.9f, 0.9f}, 0.0f), "a rod: the corner of its section is outside");
	Check(!TouchesHeld(rod, NiPoint3{5.1f, 0.0f, 0.0f}, 0.0f), "a rod: past its end is outside");
	const HeldShapeInHand box = Shape(GripKind::Flat, NiPoint3{0.0f, 0.0f, 0.0f}, 5.0f, 3.0f, 0.5f);
	Check(TouchesHeld(box, NiPoint3{4.9f, 2.9f, 0.4f}, 0.0f), "a flat box: its corner is inside");
	Check(!TouchesHeld(box, NiPoint3{0.0f, 0.0f, 0.6f}, 0.0f), "a flat box: above its face is outside");
	const HeldShapeInHand none = Shape(GripKind::Round, NiPoint3{0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f);
	Check(!TouchesHeld(none, NiPoint3{0.0f, 0.0f, 0.0f}, 0.0f), "a shape of no size touches nothing");
}

void TestPalmWay() {
	std::printf("The way the palm faces\n");
	const FingerChain chain = IndexChain();
	for (bool right : {true, false}) {
		for (int finger = 1; finger < 5; ++finger) {
			NiPoint3 way;
			Check(PalmWayFromCurl(right, finger, chain, way) && way.y > 0.5f,
			      "towards the hand bone's +y, the side the fingers close to, for either hand");
		}
	}
	NiPoint3 way;
	Check(!PalmWayFromCurl(true, 2, FingerChain{}, way), "a finger of no length: no way");
}

void TestCurl() {
	const FingerChain chain = IndexChain();
	const HeldShapeInHand far = Shape(GripKind::Round, NiPoint3{100.0f, 0.0f, 0.0f}, 2.0f, 2.0f, 2.0f);
	Check(TouchCurl(true, 1, chain, far, 0.0f, 0.37f) == 0.37f, "nothing in reach: the guess is kept");
	const HeldShapeInHand all = Shape(GripKind::Round, NiPoint3{0.0f, 0.0f, 0.0f}, 50.0f, 50.0f, 50.0f);
	Check(TouchCurl(true, 1, chain, all, 0.0f, 0.37f) == 0.0f, "the open finger already in it: stays open");
	NiPoint3 open[6];
	NiPoint3 half[6];
	FingerPointsAt(true, 1, chain, 0.0f, open);
	FingerPointsAt(true, 1, chain, 0.5f, half);
	const NiPoint3 tip = half[5];
	Check(Distance(open[5], tip) > 1.0f, "the tip moves as the finger closes");
	const HeldShapeInHand bead = Shape(GripKind::Round, tip, 0.3f, 0.3f, 0.3f);
	const float curl = TouchCurl(true, 1, chain, bead, 0.0f, 1.0f);
	Check(curl > 0.0f && curl <= 0.5f, "a bead where the tip passes at half closed: it stops on the way there");
	NiPoint3 at[6];
	FingerPointsAt(true, 1, chain, curl, at);
	bool touching = false;
	for (const NiPoint3& p : at) {
		touching = touching || TouchesHeld(bead, p, 0.0f);
	}
	Check(touching, "where it stops a point of it is on the bead");
}

}  // namespace

int main() {
	TestSurface();
	TestPalmWay();
	TestCurl();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
