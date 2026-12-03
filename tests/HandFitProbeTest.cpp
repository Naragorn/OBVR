// Checks [Debug] HandFitProbe's arithmetic (vr/HandFitProbeLogic.h): a bone
// and the drawn weapon read in the controller's own axes.

#include <cmath>
#include <cstdio>

#include "vr/HandFitProbeLogic.h"

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %-5s %s\n", condition ? "ok" : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

using namespace obvr;
using namespace obvr::vr;

bool Near(float a, float b, float within = 1.0e-3f) {
	return std::fabs(a - b) <= within;
}

bool Near(const NiPoint3& a, const NiPoint3& b, float within = 1.0e-3f) {
	return Near(a.x, b.x, within) && Near(a.y, b.y, within) && Near(a.z, b.z, within);
}

// A rotation turned `degrees` about z: its x axis goes to +y at 90.
NiMatrix33 TurnedZ(float degrees) {
	const float r = degrees * 3.14159265f / 180.0f;
	const float c = math::Cos(r);
	const float s = math::Sin(r);
	NiMatrix33 m = NiMatrix33::Identity();
	m.data[0][0] = c;
	m.data[0][1] = -s;
	m.data[1][0] = s;
	m.data[1][1] = c;
	return m;
}

void TestPointInFrame() {
	std::printf("A world point in a frame's own axes\n");
	const NiPoint3 at{10.0f, 20.0f, 30.0f};
	Check(Near(PointInFrame(NiMatrix33::Identity(), at, NiPoint3{11.0f, 22.0f, 33.0f}), NiPoint3{1.0f, 2.0f, 3.0f}),
	      "an unturned frame: the point less the frame's place");
	// Turned 90 degrees about z the frame's x is the world's y.
	Check(Near(PointInFrame(TurnedZ(90.0f), at, NiPoint3{10.0f, 25.0f, 30.0f}), NiPoint3{5.0f, 0.0f, 0.0f}),
	      "a turned frame: 5 along the world's y is 5 along the frame's x");
	Check(Near(PointInFrame(TurnedZ(90.0f), at, at), NiPoint3{0.0f, 0.0f, 0.0f}), "the frame's own place is its origin");
}

void TestBoneOff() {
	std::printf("A bone against where it was wanted\n");
	const NiPoint3 at{1.0f, 2.0f, 3.0f};
	BoneOff off = BoneOffWanted(TurnedZ(30.0f), at, TurnedZ(30.0f), at);
	Check(Near(off.units, 0.0f) && Near(off.degrees, 0.0f, 0.05f), "at its place with its turn: nothing off");
	off = BoneOffWanted(TurnedZ(30.0f), at, TurnedZ(30.0f), NiPoint3{1.0f, 5.0f, 7.0f});
	Check(Near(off.units, 5.0f) && Near(off.degrees, 0.0f, 0.05f), "moved 3 and 4 aside: 5 units off, no turn");
	off = BoneOffWanted(TurnedZ(30.0f), at, TurnedZ(75.0f), at);
	Check(Near(off.units, 0.0f) && Near(off.degrees, 45.0f, 0.05f), "turned 45 degrees on: 45 off, no way");
	off = BoneOffWanted(TurnedZ(75.0f), at, TurnedZ(30.0f), at);
	Check(Near(off.degrees, 45.0f, 0.05f), "turned 45 degrees back: 45 off as well");
}

void TestBlade() {
	std::printf("The drawn weapon in the controller's axes\n");
	const NiPoint3 at{100.0f, 200.0f, 300.0f};
	const NiMatrix33 level = NiMatrix33::Identity();
	BladeInController b = ReadBladeInController(level, at, NiPoint3{100.0f, 203.0f, 300.0f}, NiPoint3{100.0f, 250.0f, 300.0f});
	Check(b.valid && Near(b.grip, NiPoint3{0.0f, 3.0f, 0.0f}), "the attach point 3 ahead of the controller");
	Check(Near(b.line, NiPoint3{0.0f, 1.0f, 0.0f}) && Near(b.offForwardDegrees, 0.0f, 0.05f) && Near(b.riseDegrees, 0.0f, 0.05f),
	      "a blade along the controller's forward: no angle off it, no rise");
	b = ReadBladeInController(level, at, at, NiPoint3{100.0f, 200.0f, 340.0f});
	Check(b.valid && Near(b.offForwardDegrees, 90.0f, 0.05f) && Near(b.riseDegrees, 90.0f, 0.05f),
	      "a blade straight up the controller's z: 90 off forward, risen 90");
	b = ReadBladeInController(level, at, at, NiPoint3{100.0f, 210.0f, 310.0f});
	Check(b.valid && Near(b.offForwardDegrees, 45.0f, 0.05f) && Near(b.riseDegrees, 45.0f, 0.05f),
	      "halfway between forward and up: 45 and 45");
	b = ReadBladeInController(level, at, at, NiPoint3{130.0f, 200.0f, 300.0f});
	Check(b.valid && Near(b.offForwardDegrees, 90.0f, 0.05f) && Near(b.riseDegrees, 0.0f, 0.05f),
	      "out to the controller's right: 90 off forward, in its plane");
	b = ReadBladeInController(level, at, at, NiPoint3{100.0f, 170.0f, 300.0f});
	Check(b.valid && Near(b.offForwardDegrees, 180.0f, 0.05f), "backwards down the handle: 180 off forward");
	b = ReadBladeInController(level, at, at, NiPoint3{100.0f, 200.0f, 260.0f});
	Check(b.valid && Near(b.riseDegrees, -90.0f, 0.05f), "straight down the controller's z: risen -90");
	// The controller turned: the same blade in the world reads turned back.
	b = ReadBladeInController(TurnedZ(90.0f), at, at, NiPoint3{100.0f, 240.0f, 300.0f});
	Check(b.valid && Near(b.line, NiPoint3{1.0f, 0.0f, 0.0f}),
	      "the controller turned 90 about z: the world's y is the controller's x");
	b = ReadBladeInController(level, at, NiPoint3{1.0f, 2.0f, 3.0f}, NiPoint3{1.0f, 2.0f, 3.0f});
	Check(!b.valid, "no line when the blade's point is the attach point (nothing drawn)");
	Check(Near(b.grip, NiPoint3{-99.0f, -198.0f, -297.0f}), "the attach point is still read");
}

}  // namespace

int main() {
	TestPointInFrame();
	TestBoneOff();
	TestBlade();
	std::printf("%s\n", g_failures == 0 ? "ALL PASS" : "FAILURES");
	return g_failures == 0 ? 0 : 1;
}
