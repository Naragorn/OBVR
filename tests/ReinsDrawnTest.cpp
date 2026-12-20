// Checks the reins drawn (vr/ReinsDrawn.h): a strap shorter than its span
// runs straight, one longer hangs by its slack with the same length of strap
// between each two bones, exactly as long it is straight; a point inside the
// neck is laid onto it; the bones' frames run along the strap; the ends - two
// hands, one hand with both, none (lying on the neck), a hand not drawn, the
// roles swapped; the rings and the rest mirrored; the length setting; what
// the straps do on a mount, a dismount, a load and the switch off; the
// once-a-second line.

#include <cstdio>
#include <limits>
#include <string>

#include "vr/ReinsDrawn.h"

using namespace obvr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance) { return a - b < tolerance && b - a < tolerance; }

const float kNaN = std::numeric_limits<float>::quiet_NaN();

float Dist(const NiPoint3& a, const NiPoint3& b) { return math::Sqrt((a - b).LengthSquared()); }

float PolylineLength(const vr::ReinsStrap& s) {
	float total = 0.0f;
	for (int i = 1; i < vr::kReinsStrapBones; ++i) {
		total += Dist(s.point[i], s.point[i - 1]);
	}
	return total;
}

NiPoint3 Column(const NiMatrix33& m, int c) { return NiPoint3{m.data[0][c], m.data[1][c], m.data[2][c]}; }

float DotOf(const NiPoint3& a, const NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Every bone's frame a turn (unit columns, square to each other, not a
// mirror) whose first column runs from the bone before to the one after.
bool FramesAreTurns(const vr::ReinsStrap& s) {
	for (int i = 0; i < vr::kReinsStrapBones; ++i) {
		const NiMatrix33& m = s.frame[i];
		for (int c = 0; c < 3; ++c) {
			if (!Near(DotOf(Column(m, c), Column(m, c)), 1.0f, 1.0e-3f)) {
				return false;
			}
		}
		if (!Near(DotOf(Column(m, 0), Column(m, 1)), 0.0f, 1.0e-3f) ||
		    !Near(DotOf(Column(m, 0), Column(m, 2)), 0.0f, 1.0e-3f) ||
		    !Near(DotOf(Column(m, 1), Column(m, 2)), 0.0f, 1.0e-3f) || !Near(Determinant(m), 1.0f, 1.0e-3f)) {
			return false;
		}
		const int before = i > 0 ? i - 1 : 0;
		const int after = i < vr::kReinsStrapBones - 1 ? i + 1 : i;
		if (DotOf(Column(m, 0), s.point[after] - s.point[before]) <= 0.0f) {
			return false;
		}
	}
	return true;
}

vr::ReinsStrapIn Strap(const NiPoint3& from, const NiPoint3& to, float length) {
	vr::ReinsStrapIn in;
	in.from = from;
	in.to = to;
	in.length = length;
	return in;
}

void TestTaut() {
	std::printf("a strap shorter than its span, or exactly as long, runs straight\n");
	vr::ReinsStrap s;
	Check(vr::ShapeReinsStrap(Strap({0, 0, 0}, {100, 0, 0}, 80.0f), nullptr, 0, s), "shaped");
	Check(s.taut && s.sag == 0.0f && Near(s.span, 100.0f, 1.0e-3f), "taut, no sag, the span 100");
	bool onLine = true;
	for (int i = 0; i < vr::kReinsStrapBones; ++i) {
		onLine = onLine && Near(s.point[i].x, 100.0f * i / 12.0f, 1.0e-3f) && s.point[i].y == 0.0f && s.point[i].z == 0.0f;
	}
	Check(onLine, "the bones on the line, evenly");
	Check(FramesAreTurns(s), "the frames are turns along the strap");
	Check(vr::ShapeReinsStrap(Strap({0, 0, 0}, {100, 0, 0}, 100.0f), nullptr, 0, s) && s.taut && s.point[6].z == 0.0f,
	      "exactly as long as the span: straight");
}

void TestSlack() {
	std::printf("a strap longer than its span hangs by its slack\n");
	vr::ReinsStrap s;
	Check(vr::ShapeReinsStrap(Strap({0, 0, 0}, {100, 0, 0}, 120.0f), nullptr, 0, s), "shaped");
	Check(!s.taut && s.sag > 10.0f, "slack, the middle well under the chord");
	Check(Dist(s.point[0], {0, 0, 0}) < 1.0e-3f && Dist(s.point[12], {100, 0, 0}) < 1.0e-2f, "the ends at the ring and the hand");
	Check(Near(PolylineLength(s), 120.0f, 1.2f), "the strap as long as the setting (within 1 %)");
	bool even = true;
	for (int i = 1; i < vr::kReinsStrapBones; ++i) {
		even = even && Near(Dist(s.point[i], s.point[i - 1]), 10.0f, 0.5f);
	}
	Check(even, "the same length of strap between each two bones");
	Check(s.point[6].z < -s.sag * 0.9f && Near(s.point[6].x, 50.0f, 0.5f), "the middle hangs straight down, its sag under the chord");
	Check(Near(s.point[3].z, s.point[9].z, 0.05f), "hanging evenly to both sides");
	Check(FramesAreTurns(s), "the frames are turns along the strap");
	Check(s.frame[6].data[2][2] > 0.99f, "at the bottom its face is up");
	Check(Near(s.frame[3].data[2][1], 0.0f, 1.0e-3f), "across it stays level");
	std::printf("a strap a little longer than its span hangs a little\n");
	Check(vr::ShapeReinsStrap(Strap({0, 0, 0}, {100, 0, 0}, 100.05f), nullptr, 0, s) && !s.taut && s.sag > 0.5f && s.sag < 5.0f,
	      "a small sag");
	std::printf("a strap up a slope sags under its chord\n");
	Check(vr::ShapeReinsStrap(Strap({0, 0, 0}, {60, 0, 80}, 110.0f), nullptr, 0, s) && !s.taut, "slack");
	Check(Near(PolylineLength(s), 110.0f, 1.1f), "its length");
	Check(s.point[6].z < 40.0f - 5.0f, "the middle under the chord's middle");
}

void TestFolded() {
	std::printf("a hand at the ring: the strap hangs down from both\n");
	vr::ReinsStrap s;
	Check(vr::ShapeReinsStrap(Strap({10, 20, 30}, {10, 20, 30}, 50.0f), nullptr, 0, s) && !s.taut, "shaped, slack");
	Check(Near(s.point[6].z, 30.0f - 25.0f, 1.0f) && Near(s.point[6].x, 10.0f, 1.0e-3f), "folded: its middle half the length down");
	Check(Near(PolylineLength(s), 50.0f, 1.0f), "its length");
}

void TestRefused() {
	std::printf("no number, no strap\n");
	vr::ReinsStrap s;
	s.span = 7.0f;
	Check(!vr::ShapeReinsStrap(Strap({kNaN, 0, 0}, {100, 0, 0}, 80.0f), nullptr, 0, s), "a ring that is no number");
	Check(!vr::ShapeReinsStrap(Strap({0, 0, 0}, {100, kNaN, 0}, 80.0f), nullptr, 0, s), "an end that is no number");
	Check(!vr::ShapeReinsStrap(Strap({0, 0, 0}, {100, 0, 0}, 0.0f), nullptr, 0, s), "a length of 0");
	Check(!vr::ShapeReinsStrap(Strap({0, 0, 0}, {100, 0, 0}, kNaN), nullptr, 0, s), "a length that is no number");
	Check(s.span == 7.0f, "nothing written");
}

void TestNeck() {
	std::printf("a strap through the neck is laid onto it\n");
	vr::ReinsCapsule neck;
	neck.a = {0, -50, 0};
	neck.b = {0, 50, 0};
	neck.radius = 10.0f;
	vr::ReinsStrapIn in = Strap({-30, 0, 0}, {30, 0, 0}, 50.0f);
	in.lying = true;
	vr::ReinsStrap s;
	Check(vr::ShapeReinsStrap(in, &neck, 1, s) && s.taut, "lying: straight");
	Check(s.lifted > 0, "points were laid onto the neck");
	bool outside = true;
	for (int i = 0; i < vr::kReinsStrapBones; ++i) {
		const float fromAxis = math::Sqrt(s.point[i].x * s.point[i].x + s.point[i].z * s.point[i].z);
		outside = outside && fromAxis >= 10.0f + vr::kReinsClearance - 1.0e-3f;
	}
	Check(outside, "no bone inside the neck");
	Check(Dist(s.point[0], {-30, 0, 0}) < 1.0e-4f && Dist(s.point[12], {30, 0, 0}) < 1.0e-4f, "the ends stay");
	Check(Near(s.point[6].z, 10.5f, 1.0e-3f) && Near(s.point[6].x, 0.0f, 1.0e-3f), "across the neck: over its top");
	Check(Near(s.point[5].x, -5.0f, 1.0e-3f) && s.point[5].z > 9.0f, "a point beside the top lifted, not pushed aside");
	Check(s.frame[5].data[2][2] > 0.7f && s.frame[5].data[0][2] < 0.0f, "a laid bone faces out of the neck");
	Check(FramesAreTurns(s), "the frames still turns");
	std::printf("a strap along the neck lies at its side\n");
	Check(vr::ShapeReinsStrap(Strap({-5, -40, 0}, {-5, 40, 0}, 50.0f), &neck, 1, s) && s.lifted == 11, "every bone between the ends laid");
	Check(Near(s.point[6].x, -10.5f, 1.0e-3f) && Near(s.point[6].z, 0.0f, 1.0e-3f) && s.frame[6].data[0][2] < -0.99f,
	      "at the side it was on, facing out");
	std::printf("a strap clear of the neck is left as it is\n");
	Check(vr::ShapeReinsStrap(Strap({-30, 0, 40}, {30, 0, 40}, 50.0f), &neck, 1, s) && s.lifted == 0, "none laid");
	std::printf("a slack strap sagging into the neck lies over it\n");
	Check(vr::ShapeReinsStrap(Strap({-30, 0, 12}, {30, 0, 12}, 64.0f), &neck, 1, s) && !s.taut && s.lifted > 0,
	      "slack, laid onto it");
	Check(Near(s.point[6].z, 10.5f, 1.0e-3f), "its middle on the neck's top");
	Check(FramesAreTurns(s), "the frames still turns");
	std::printf("a capsule end: a ball\n");
	vr::ReinsCapsule ball;
	ball.a = {0, 0, 0};
	ball.b = {0, 0, 0};
	ball.radius = 10.0f;
	Check(vr::ShapeReinsStrap(Strap({-30, 0, 0}, {30, 0, 0}, 50.0f), &ball, 1, s) && Near(s.point[6].z, 10.5f, 1.0e-3f),
	      "over a ball's top");
}

void TestEnds() {
	std::printf("which hand each strap runs to\n");
	const bool both[2] = {true, true};
	const bool none[2] = {false, false};
	const bool right[2] = {true, false};
	const bool left[2] = {false, true};
	vr::ReinsStrapEnds e = vr::ReinsStrapEndsFor(both, both, false);
	Check(e.end[0] == vr::ReinsStrapEnd::Role0 && e.end[1] == vr::ReinsStrapEnd::Role1 && !e.oneHand,
	      "two hands: the right ring's to the right hand, the left's to the left");
	e = vr::ReinsStrapEndsFor(both, both, true);
	Check(e.end[0] == vr::ReinsStrapEnd::Role1 && e.end[1] == vr::ReinsStrapEnd::Role0,
	      "the roles swapped: still each to the hand on its side");
	e = vr::ReinsStrapEndsFor(right, both, false);
	Check(e.end[0] == vr::ReinsStrapEnd::Role0 && e.end[1] == vr::ReinsStrapEnd::Role0 && e.oneHand,
	      "one hand alone holds both");
	e = vr::ReinsStrapEndsFor(left, both, false);
	Check(e.end[0] == vr::ReinsStrapEnd::Role1 && e.end[1] == vr::ReinsStrapEnd::Role1 && e.oneHand, "the other hand alone");
	e = vr::ReinsStrapEndsFor(none, both, false);
	Check(e.end[0] == vr::ReinsStrapEnd::Lying && e.end[1] == vr::ReinsStrapEnd::Lying && !e.oneHand,
	      "none holding: both lie on the neck");
	e = vr::ReinsStrapEndsFor(both, none, false);
	Check(e.end[0] == vr::ReinsStrapEnd::Lying && e.end[1] == vr::ReinsStrapEnd::Lying, "no hand drawn: both lie");
	e = vr::ReinsStrapEndsFor(both, left, false);
	Check(e.end[0] == vr::ReinsStrapEnd::Role1 && e.end[1] == vr::ReinsStrapEnd::Role1 && e.oneHand,
	      "a holding hand not drawn: the drawn one has both");
	Check(std::string(vr::ReinsStrapEndName(vr::ReinsStrapEnd::Role0, false)) == "the right hand" &&
	          std::string(vr::ReinsStrapEndName(vr::ReinsStrapEnd::Role0, true)) == "the left hand" &&
	          std::string(vr::ReinsStrapEndName(vr::ReinsStrapEnd::Role1, true)) == "the right hand",
	      "the hands named by side");
	const std::string bothHands = vr::ReinsHeldName(vr::ReinsStrapEndsFor(both, both, false), false);
	const std::string rightAlone = vr::ReinsHeldName(vr::ReinsStrapEndsFor(right, both, false), false);
	const std::string rightRoleSwapped = vr::ReinsHeldName(vr::ReinsStrapEndsFor(right, both, true), true);
	const std::string lying = vr::ReinsHeldName(vr::ReinsStrapEndsFor(none, both, false), false);
	Check(bothHands == "the reins in both hands" && rightAlone == "both reins in the right hand" &&
	          rightRoleSwapped == "both reins in the left hand" && lying == "the reins lying on the neck",
	      "the log's words for where the reins are");
	const NiPoint3 palm{10, 20, 30};
	const NiPoint3 horseRight{0, -1, 0};
	Check(Dist(vr::ReinsHandEnd(palm, horseRight, true, false), palm) == 0.0f, "two hands: each strap in its palm's middle");
	Check(Dist(vr::ReinsHandEnd(palm, horseRight, true, true), {10, 20 - vr::kReinsOneHandSpread, 30}) < 1.0e-5f &&
	          Dist(vr::ReinsHandEnd(palm, horseRight, false, true), {10, 20 + vr::kReinsOneHandSpread, 30}) < 1.0e-5f,
	      "one hand: each strap to its own side of the palm");
}

void TestHorse() {
	std::printf("the rings and the rests are mirrored, the capsules placed on the bones\n");
	const NiPoint3 r = vr::ReinsBitRing(true);
	const NiPoint3 l = vr::ReinsBitRing(false);
	Check(r.x == l.x && r.y == l.y && r.z == -l.z && r.z < 0.0f, "the rings: the right one at -z");
	const NiPoint3 rr = vr::ReinsRestEnd(true);
	const NiPoint3 lr = vr::ReinsRestEnd(false);
	Check(rr.x == lr.x && rr.y == lr.y && rr.z == -lr.z && rr.z < 0.0f, "the rests: the right one at -z");
	NiTransform bone[vr::kReinsHorseBones];
	const NiTransform* bones[vr::kReinsHorseBones];
	for (int i = 0; i < vr::kReinsHorseBones; ++i) {
		bone[i].rot = NiMatrix33::Identity();
		bone[i].pos = {0.0f, 10.0f * i, 0.0f};
		bone[i].scale = 1.0f;
		bones[i] = &bone[i];
	}
	bone[vr::kReinsHead].scale = 2.0f;
	vr::ReinsCapsule caps[vr::kReinsCapsules];
	Check(vr::ReinsCapsulesFrom(bones, caps) == vr::kReinsCapsules, "all capsules made");
	Check(Dist(caps[0].a, bone[vr::kReinsNeck].pos) < 1.0e-5f && Dist(caps[0].b, bone[vr::kReinsNeck1].pos) < 1.0e-5f,
	      "the neck's first from Neck to Neck1");
	Check(Near(caps[0].radius, 28.0f, 1.0e-4f), "the radius grows with the horse's size");
	Check(Dist(caps[5].a, {4.0f, 11.0f, 0.0f}) < 1.0e-4f, "a head capsule's end on the head, scaled");
	bones[vr::kReinsNeck3] = nullptr;
	Check(vr::ReinsCapsulesFrom(bones, caps) == 0, "a bone missing: none");
	NiTransform turned;
	turned.rot = NiMatrix33{};
	turned.rot.data[0][1] = -1.0f;  // the bone's x along the world's y, its y along the world's -x
	turned.rot.data[1][0] = 1.0f;
	turned.rot.data[2][2] = 1.0f;
	turned.pos = {5, 5, 5};
	turned.scale = 1.0f;
	Check(Dist(vr::ReinsOnBone(turned, {1, 0, 0}), {5, 6, 5}) < 1.0e-5f, "a point on a turned bone");
	Check(std::string(vr::ReinsHorseBoneName(vr::kReinsSpine3)) == "Bip02 Spine3" &&
	          std::string(vr::ReinsHorseBoneName(99)) == "?",
	      "the bones by name");
}

void TestLength() {
	std::printf("the length setting\n");
	Check(Near(vr::ReinsLengthUnits(1.6f, 70.0f), 112.0f, 1.0e-3f), "1.6 m");
	Check(Near(vr::ReinsLengthUnits(0.1f, 70.0f), vr::kReinsLengthLeast * 70.0f, 1.0e-3f), "too short: the least");
	Check(Near(vr::ReinsLengthUnits(9.0f, 70.0f), vr::kReinsLengthMost * 70.0f, 1.0e-3f), "too long: the most");
	Check(Near(vr::ReinsLengthUnits(kNaN, 70.0f), vr::kReinsLengthDefault * 70.0f, 1.0e-3f), "no number: the default");
	Check(Near(vr::ReinsLengthUnits(1.0f, 0.0f), 69.99125f, 1.0e-3f), "no units per metre: the game's");
}

void TestActs() {
	std::printf("what the straps do: a mount, the ride, a dismount, a load, the switch off\n");
	vr::ReinsDrawnHeld held;
	Check(vr::ReinsDrawnActFor(held, true, true, 0x1000) == vr::ReinsDrawnAct::Hang, "mounted with the reins on: hung");
	Check(vr::ReinsDrawnActFor(held, false, true, 0x1000) == vr::ReinsDrawnAct::Nothing, "the reins off: none");
	Check(vr::ReinsDrawnActFor(held, true, false, 0x1000) == vr::ReinsDrawnAct::Nothing, "not riding: none");
	Check(vr::ReinsDrawnActFor(held, true, true, 0) == vr::ReinsDrawnAct::Nothing, "no horse model: none");
	held.root = 0x1000;
	Check(vr::ReinsDrawnActFor(held, true, true, 0x1000) == vr::ReinsDrawnAct::Place, "riding on: placed");
	Check(vr::ReinsDrawnActFor(held, true, false, 0x1000) == vr::ReinsDrawnAct::Drop, "dismounted: taken off");
	Check(vr::ReinsDrawnActFor(held, false, true, 0x1000) == vr::ReinsDrawnAct::Drop, "switched off: taken off");
	Check(vr::ReinsDrawnActFor(held, true, true, 0) == vr::ReinsDrawnAct::Drop, "the horse's model gone: taken off");
	Check(vr::ReinsDrawnActFor(held, true, true, 0x2000) == vr::ReinsDrawnAct::DropAndHang,
	      "a new horse model (a load): taken off and hung anew");
	held.root = 0;
	held.failedRoot = 0x1000;
	Check(vr::ReinsDrawnActFor(held, true, true, 0x1000) == vr::ReinsDrawnAct::Nothing, "would not hang: not every frame again");
	Check(vr::ReinsDrawnActFor(held, true, true, 0x3000) == vr::ReinsDrawnAct::Hang, "tried again on another horse model");
	Check(std::string(vr::ReinsDropReason(false, true, 0x1000, 0x1000)).find("switched off") != std::string::npos &&
	          std::string(vr::ReinsDropReason(true, false, 0x1000, 0x1000)).find("off the horse") != std::string::npos &&
	          std::string(vr::ReinsDropReason(true, true, 0, 0x1000)).find("off the horse") != std::string::npos &&
	          std::string(vr::ReinsDropReason(true, true, 0x2000, 0x1000)).find("new one") != std::string::npos,
	      "each reason named");
}

void TestSecond() {
	std::printf("once a second while drawn\n");
	float since = 0.0f;
	int lines = 0;
	for (int i = 0; i < 90 * 3; ++i) {
		lines += vr::ReinsDrawnSecondDue(since, 1.0f / 90.0f) ? 1 : 0;
	}
	Check(lines == 2 || lines == 3, "three seconds at 90 Hz: two or three lines");
	since = 0.5f;
	Check(!vr::ReinsDrawnSecondDue(since, kNaN) && since == 0.5f, "a frame time that is no number adds nothing");
	Check(!vr::ReinsDrawnSecondDue(since, 5.0f) && since == 0.5f, "nor a stall's");
}

// The horse's bones at their bind pose, as horse.nif's bone nodes hold them
// (tools/nif-reins-measure.py reads the same file): place, then the rotation
// row by row, in vr::ReinsHorseBone's order.
struct BindBone {
	NiPoint3 pos;
	float rot[9];
};
const BindBone kBind[vr::kReinsHorseBones] = {
	{{0.0f, 87.8322f, 139.5933f}, {0.0f, 0.0f, -1.0f, 1.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f}},
	{{0.0f, 28.5610f, 102.3702f}, {0.0f, 0.0f, -1.0f, 0.8640f, 0.5035f, 0.0f, 0.5035f, -0.8640f, 0.0f}},
	{{0.0f, 42.0279f, 110.2306f}, {0.0f, 0.0f, -1.0f, 0.7062f, 0.7080f, 0.0f, 0.7080f, -0.7062f, 0.0f}},
	{{0.0f, 51.9905f, 120.2346f}, {0.0f, 0.0f, -1.0f, 0.6491f, 0.7607f, 0.0f, 0.7607f, -0.6491f, 0.0f}},
	{{0.0f, 61.1508f, 130.9854f}, {0.0f, 0.0f, -1.0f, 0.9081f, 0.4188f, 0.0f, 0.4188f, -0.9081f, 0.0f}},
	{{0.0f, 73.9701f, 136.9097f}, {0.0f, 0.0f, -1.0f, 0.9818f, 0.1901f, 0.0f, 0.1901f, -0.9818f, 0.0f}},
	{{0.0f, 16.1474f, 99.6797f}, {0.0f, 0.0f, -1.0f, 0.9775f, 0.2109f, 0.0f, 0.2109f, -0.9775f, 0.0f}},
};

bool OutsideAll(const vr::ReinsStrap& s, const vr::ReinsCapsule* caps, int from, int to) {
	for (int i = from; i <= to; ++i) {
		for (int c = 0; c < vr::kReinsCapsules; ++c) {
			const NiPoint3 ab = caps[c].b - caps[c].a;
			const float ab2 = DotOf(ab, ab);
			float t = ab2 > 0.0f ? DotOf(s.point[i] - caps[c].a, ab) / ab2 : 0.0f;
			t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
			if (Dist(s.point[i], caps[c].a + ab * t) < caps[c].radius + vr::kReinsClearance - 1.0e-2f) {
				return false;
			}
		}
	}
	return true;
}

void TestBindPose() {
	std::printf("the horse at its bind pose: the measured rings, rests and capsules together\n");
	NiTransform bone[vr::kReinsHorseBones];
	const NiTransform* bones[vr::kReinsHorseBones];
	for (int i = 0; i < vr::kReinsHorseBones; ++i) {
		for (int k = 0; k < 9; ++k) {
			bone[i].rot.data[k / 3][k % 3] = kBind[i].rot[k];
		}
		bone[i].pos = kBind[i].pos;
		bone[i].scale = 1.0f;
		bones[i] = &bone[i];
	}
	vr::ReinsCapsule caps[vr::kReinsCapsules];
	Check(vr::ReinsCapsulesFrom(bones, caps) == vr::kReinsCapsules, "the capsules");
	const NiPoint3 ring = vr::ReinsOnBone(bone[vr::kReinsHead], vr::ReinsBitRing(true));
	const NiPoint3 rest = vr::ReinsOnBone(bone[vr::kReinsSpine3], vr::ReinsRestEnd(true));
	// The measurement's own numbers for the same places (nif-reins-measure.py, 2026-12-06).
	Check(Dist(ring, {6.0f, 117.2f, 111.3f}) < 0.15f, "the right ring where the measurement put it: at the horse's right");
	Check(Dist(rest, {5.0f, 21.04f, 122.81f}) < 0.15f, "the right rest at the saddle's front, to the right");
	Check(vr::ReinsOnBone(bone[vr::kReinsHead], vr::ReinsBitRing(false)).x < -5.9f, "the left ring at the left");
	vr::ReinsStrapIn in = Strap(ring, rest, vr::ReinsLengthUnits(vr::kReinsLengthDefault, 69.99125f));
	in.lying = true;
	vr::ReinsStrap s;
	Check(vr::ShapeReinsStrap(in, caps, vr::kReinsCapsules, s) && Near(s.span, 96.9f, 0.2f), "lying: 96.9 units to the rest");
	Check(s.lifted > 0, "laid onto the neck");
	Check(OutsideAll(s, caps, 0, vr::kReinsStrapBones - 1), "no bone inside the neck or the head, the ring neither");
	std::printf("        lying: %d of 11 bones laid onto the horse\n", s.lifted);
	// A hand 35 cm ahead of and 40 cm below eyes guessed 0.85 m over the saddle's seat [G].
	in = Strap(ring, {8.0f, 20.0f, 157.0f}, vr::ReinsLengthUnits(vr::kReinsLengthDefault, 69.99125f));
	Check(vr::ShapeReinsStrap(in, caps, vr::kReinsCapsules, s) && !s.taut, "in a hand at rest: slack at 1.6 m");
	Check(OutsideAll(s, caps, 1, vr::kReinsStrapBones - 2), "hanging over the neck, not through it");
	std::printf("        in the hand: span %.1f units, sag %.1f, %d laid onto the horse\n", static_cast<double>(s.span),
	            static_cast<double>(s.sag), s.lifted);
	in.length = vr::ReinsLengthUnits(1.2f, 69.99125f);
	Check(vr::ShapeReinsStrap(in, caps, vr::kReinsCapsules, s) && s.taut, "at the spec's first 1.2 m it could never hang there");
}

}  // namespace

void TestTension() {
	auto in = Strap({0, 0, 0}, {100, 0, 0}, 120.0f);
	vr::ReinsStrap s;
	vr::ShapeReinsStrap(in, nullptr, 0, s);
	const float sag = s.sag;
	in.tension = 0.5f;
	Check(vr::ShapeReinsStrap(in, nullptr, 0, s) && !s.taut && Near(s.sag, sag * 0.5f, 0.01f),
	      "partial brake takes up half the sag");
	in.tension = 1;
	Check(vr::ShapeReinsStrap(in, nullptr, 0, s) && s.taut && s.sag == 0 && s.point[6].z == 0,
	      "full brake draws a straight strap");
	in.tension = kNaN;
	Check(vr::ShapeReinsStrap(in, nullptr, 0, s) && s.sag == sag, "invalid tension leaves natural slack");
}

int main() {
	TestTension();
	TestTaut();
	TestSlack();
	TestFolded();
	TestRefused();
	TestNeck();
	TestEnds();
	TestHorse();
	TestLength();
	TestActs();
	TestSecond();
	TestBindPose();
	std::printf("%s (%d failure(s))\n", g_failures == 0 ? "PASS" : "FAIL", g_failures);
	return g_failures == 0 ? 0 : 1;
}
