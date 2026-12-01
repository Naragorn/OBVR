// Checks where the laser's pieces hang: the beam, the dot at its end and the
// crosshair on it all lie on the one ray the hit tests use, facing the way
// the overlays need, and the same ray carried into the world for the pick.

#include <cstdio>
#include <limits>

#include "core/Rotation.h"
#include "render/ReachMarker.h"
#include "vr/LaserGeometry.h"

namespace {

using obvr::EulerToMatrix;
using obvr::NiMatrix33;
using obvr::NiPoint3;
using namespace obvr::vr;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float eps = 0.001f) { return a - b < eps && b - a < eps; }

NiPoint3 Column(const openvr::HmdMatrix34& m, int c) {
	return NiPoint3{m.m[0][c], m.m[1][c], m.m[2][c]};
}

float Dot3(const NiPoint3& a, const NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

NiPoint3 Cross3(const NiPoint3& a, const NiPoint3& b) {
	return NiPoint3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

bool NearPoint(const NiPoint3& a, const NiPoint3& b, float eps = 0.001f) {
	return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps);
}

bool RightHanded(const openvr::HmdMatrix34& m) {
	const NiPoint3 x = Column(m, 0);
	const NiPoint3 y = Column(m, 1);
	const NiPoint3 z = Column(m, 2);
	return Near(Dot3(x, x), 1.0f) && Near(Dot3(y, y), 1.0f) && Near(Dot3(x, y), 0.0f) &&
	       NearPoint(Cross3(x, y), z);
}

void TestBeam() {
	std::printf("The beam\n");
	openvr::HmdMatrix34 m = LaserBeamMatrix(1.0f, 0.0f, 0.0f, 0.0f);
	Check(NearPoint(Column(m, 1), NiPoint3{0, 0, -1}) && NearPoint(Column(m, 2), NiPoint3{0, 1, 0}),
	      "no angles: up along -z, front the controller's up");
	Check(Near(m.m[2][3], -0.5f), "its centre half a metre out");

	m = LaserBeamMatrix(2.0f, 40.0f, 5.0f, -0.04f);
	const NiPoint3 direction = LaserDirectionLocal(40.0f, 5.0f);
	Check(NearPoint(Column(m, 1), direction), "tilted: up is the hit test's direction");
	Check(RightHanded(m), "and the frame stays right-handed");
	const NiPoint3 centre{m.m[0][3], m.m[1][3], m.m[2][3]};
	Check(NearPoint(centre, direction * (-0.04f + 1.0f)), "centred half its length past the start");
}

void TestPoint() {
	std::printf("The dot and the crosshair on the ray\n");
	openvr::HmdMatrix34 m = LaserPointMatrix(2.0f, 0.0f, 0.0f, 0.0f);
	Check(Near(m.m[0][0], 1.0f) && Near(m.m[1][1], 1.0f) && Near(m.m[2][2], 1.0f) &&
	          Near(m.m[2][3], -2.0f),
	      "no angles: the plain placement two metres ahead, as the crosshair always had");

	m = LaserPointMatrix(1.5f, 40.0f, -5.0f, -0.04f);
	const NiPoint3 direction = LaserDirectionLocal(40.0f, -5.0f);
	Check(NearPoint(Column(m, 2), direction * -1.0f), "tilted: it faces back along the beam");
	Check(RightHanded(m), "and the frame stays right-handed");
	const NiPoint3 at{m.m[0][3], m.m[1][3], m.m[2][3]};
	Check(NearPoint(at, direction * (1.5f - 0.04f)), "and stands where the beam of that length ends");

	Check(Near(LaserDotWidth(2.0f), 0.032f) && Near(LaserDotWidth(0.1f), 0.008f),
	      "the dot keeps its apparent size, with a floor near the hand");
}

void TestWorldRay() {
	std::printf("The laser in the world\n");
	const NiMatrix33 identity = NiMatrix33::Identity();
	LaserWorldRay ray = HandLaserWorldRay(identity, NiPoint3{100, 200, 300}, identity,
	                                      NiPoint3{10, 20, -5}, 0.0f, 0.0f, 0.0f, 70.0f);
	Check(NearPoint(ray.direction, NiPoint3{0, 1, 0}), "an untilted laser points the game's forward");
	Check(NearPoint(ray.origin, NiPoint3{110, 220, 295}), "from the hand, carried by the head");

	ray = HandLaserWorldRay(identity, NiPoint3{0, 0, 0}, identity, NiPoint3{0, 0, 0}, 90.0f, 0.0f,
	                        0.0f, 70.0f);
	Check(NearPoint(ray.direction, NiPoint3{0, 0, -1}), "tilted down 90: straight down, -z in the game");

	ray = HandLaserWorldRay(identity, NiPoint3{0, 0, 0}, identity, NiPoint3{0, 0, 0}, 0.0f, 0.0f,
	                        -0.04f, 70.0f);
	Check(NearPoint(ray.origin, NiPoint3{0, -2.8f, 0}), "the start 4 cm back is 2.8 units back");

	const NiMatrix33 turned = EulerToMatrix(0.0f, 0.0f, 90.0f);
	ray = HandLaserWorldRay(turned, NiPoint3{0, 0, 0}, identity, NiPoint3{0, 0, 0}, 0.0f, 0.0f,
	                        0.0f, 70.0f);
	Check(NearPoint(ray.direction, turned * NiPoint3{0, 1, 0}), "a turned head turns the ray with it");
}

void TestOffset() {
	std::printf("The laser's start beside the controller\n");
	const NiPoint3 right = LaserOffsetLocal(-0.01f, -0.02f, false);
	const NiPoint3 left = LaserOffsetLocal(-0.01f, -0.02f, true);
	Check(NearPoint(right, NiPoint3{-0.01f, -0.02f, 0.0f}), "the right hand's: 1 cm left, 2 cm down");
	Check(NearPoint(left, NiPoint3{0.01f, -0.02f, 0.0f}), "the left hand's mirrored: 1 cm right, 2 cm down");

	openvr::HmdMatrix34 m = LaserBeamMatrix(1.0f, 0.0f, 0.0f, 0.0f, right);
	Check(NearPoint(NiPoint3{m.m[0][3], m.m[1][3], m.m[2][3]}, NiPoint3{-0.01f, -0.02f, -0.5f}),
	      "the beam moved by it, still half a metre out");
	m = LaserPointMatrix(2.0f, 40.0f, 5.0f, -0.04f, right);
	const NiPoint3 direction = LaserDirectionLocal(40.0f, 5.0f);
	Check(NearPoint(NiPoint3{m.m[0][3], m.m[1][3], m.m[2][3]}, right + direction * (2.0f - 0.04f)),
	      "the dot at the beam's end, moved the same");

	const NiMatrix33 identity = NiMatrix33::Identity();
	LaserWorldRay ray = HandLaserWorldRay(identity, NiPoint3{0, 0, 0}, identity, NiPoint3{0, 0, 0}, 0.0f, 0.0f,
	                                      0.0f, 70.0f, right);
	Check(NearPoint(ray.origin, NiPoint3{-0.7f, 0.0f, -1.4f}), "in the world: 0.7 units left, 1.4 down");
	Check(NearPoint(ray.direction, NiPoint3{0, 1, 0}), "the direction unchanged");
	ray = HandLaserWorldRay(identity, NiPoint3{0, 0, 0}, identity, NiPoint3{0, 0, 0}, 0.0f, 0.0f, 0.0f, 70.0f);
	Check(NearPoint(ray.origin, NiPoint3{0, 0, 0}), "no offset given: the start as before");
}

// A laser along what the hand holds: a world direction back into the
// controller's frame, and into the angles that give it back.
void TestAnglesOfHeld() {
	std::printf("A world direction as the hand's laser\n");
	const NiMatrix33 head = EulerToMatrix(10.0f, -20.0f, 35.0f);
	const NiMatrix33 hand = EulerToMatrix(-30.0f, 50.0f, 15.0f);
	const LaserWorldRay ray =
		HandLaserWorldRay(head, NiPoint3{0, 0, 0}, hand, NiPoint3{0, 0, 0}, 25.0f, -12.0f, 0.0f, 70.0f);
	const NiPoint3 local = ControllerLocalOf(head, hand, ray.direction);
	Check(NearPoint(local, LaserDirectionLocal(25.0f, -12.0f)), "the world ray back in the controller's frame");
	float pitch = 0.0f;
	float yaw = 0.0f;
	Check(LaserAnglesOf(local * 3.0f, pitch, yaw) && Near(pitch, 25.0f, 0.01f) && Near(yaw, -12.0f, 0.01f),
	      "and its angles are the laser's, whatever its length");
	Check(LaserAnglesOf(LaserDirectionLocal(-60.0f, 150.0f), pitch, yaw) && Near(pitch, -60.0f, 0.01f) &&
	          Near(yaw, 150.0f, 0.01f),
	      "tilted up and turned past the side: the same angles back");
	Check(LaserAnglesOf(NiPoint3{0, -1, 0}, pitch, yaw) && Near(yaw, 0.0f) && pitch > 89.0f,
	      "straight down: no yaw, the pitch at the steepest the sine allows");
	Check(!LaserAnglesOf(NiPoint3{0, 0, 0}, pitch, yaw), "no direction: no angles");
}

}  // namespace

void TestReach() {
	std::printf("Grab by reach: the hand within reach of what the laser touched\n");
	Check(WithinReach(NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{3.0f, 4.0f, 0.0f}, 5.0f),
	      "exactly at the reach is within it");
	Check(!WithinReach(NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{3.0f, 4.0f, 0.1f}, 5.0f),
	      "a hair beyond is not");
	Check(!WithinReach(NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{0.0f, 0.0f, 0.0f}, 0.0f),
	      "no reach takes nothing, not even what the hand is in");
}

// The ring frame by frame as camera/hands/ReachRing.cpp steps it: shown on
// the thing when a hand is within the ring's reach of it, that reach taken
// with the ring's state of the frame before. Returns how often it came or went.
int RingChanges(const float* handUnits, int frames, float reachUnits, float perMetre, bool& shownAtEnd) {
	bool shown = false;
	int changes = 0;
	for (int f = 0; f < frames; ++f) {
		const bool now =
			WithinReach(NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{handUnits[f], 0.0f, 0.0f},
			            RingReachUnits(reachUnits, shown, perMetre));
		changes += now != shown ? 1 : 0;
		shown = now;
	}
	shownAtEnd = shown;
	return changes;
}

void TestRingEdge() {
	std::printf("The reach ring at its reach's edge, frame by frame\n");
	const float perMetre = 69.99125f;
	const float reach = 1.0f * perMetre;  // Nadi's ReachMarkerMetres
	// A hand held at the edge, as Nadi's OBVR.log.prev of 2026-11-29 has it
	// (lines 5593-5622: the ring on 8B125EC4 came and went at 69 to 76 units
	// from the nearer hand): a tremor of a unit or two, one jolt of six.
	const float tremor[] = {72.0f, 69.0f, 71.0f, 70.0f, 72.0f, 69.5f, 71.0f, 70.5f, 76.0f, 70.0f,
	                        71.0f, 69.0f, 72.0f, 70.0f, 71.5f, 69.8f, 70.6f, 73.0f, 69.9f, 71.0f};
	bool shown = false;
	const int tremorChanges = RingChanges(tremor, 20, reach, perMetre, shown);
	std::printf("    a hand trembling at the reach: %d change(s) in 20 frames\n", tremorChanges);
	Check(tremorChanges == 1 && shown, "a hand trembling at the reach: the ring comes once and stays");
	// Moved away steadily and back: one going, one coming.
	float away[40];
	for (int f = 0; f < 20; ++f) {
		away[f] = 60.0f + 1.5f * static_cast<float>(f);        // 60 to 88.5 units
		away[20 + f] = 88.5f - 1.5f * static_cast<float>(f);  // and back to 60
	}
	const int awayChanges = RingChanges(away, 40, reach, perMetre, shown);
	Check(awayChanges == 3 && shown, "moved out past the reach and back: on, off once, on again");
	// Where it lets go: kRingLetGoMetres past the reach, not before.
	const float justIn[] = {69.0f, reach + kRingLetGoMetres * perMetre - 0.5f};
	Check(RingChanges(justIn, 2, reach, perMetre, shown) == 1 && shown,
	      "on, the hand half a unit short of the let-go: still on");
	const float justOut[] = {69.0f, reach + kRingLetGoMetres * perMetre + 0.5f};
	Check(RingChanges(justOut, 2, reach, perMetre, shown) == 2 && !shown, "half a unit past it: off");
	// Not on it yet: the margin is the ring's own, a thing comes in at the reach itself.
	const float approach[] = {80.0f, 75.0f, 71.0f, 69.5f};
	Check(RingChanges(approach, 4, reach, perMetre, shown) == 1 && shown,
	      "coming in: at the reach itself, not before");
	Check(RingReachUnits(reach, true, perMetre) > reach && RingReachUnits(reach, false, perMetre) == reach,
	      "the margin only for the thing the ring is on");
	Check(RingReachUnits(0.0f, true, perMetre) == 0.0f, "no reach set: none, margin or not");
}

void TestParts() {
	std::printf("Beam and dot on their own switches\n");
	for (unsigned mask = 0; mask < 32; ++mask) {
		const bool pointing = (mask & 1) != 0;
		const bool beam = (mask & 2) != 0;
		const bool dot = (mask & 4) != 0;
		const bool device = (mask & 8) != 0;
		const float length = (mask & 16) != 0 ? 1.5f : 0.0f;
		const LaserParts parts = LaserPartsShown(pointing, beam, dot, device, length);
		const bool can = pointing && device && length > 0.01f;
		Check(parts.beam == (can && beam) && parts.dot == (can && dot),
		      "each piece follows its own switch, both need a pointing hand, a device and a length");
	}
	const LaserParts dotOnly = LaserPartsShown(true, false, true, true, 1.0f);
	Check(!dotOnly.beam && dotOnly.dot, "the beam off leaves the dot");
	const LaserParts beamOnly = LaserPartsShown(true, true, false, true, 1.0f);
	Check(beamOnly.beam && !beamOnly.dot, "the dot off leaves the beam");
}

void TestWorldInTracking() {
	std::printf("A world point in the tracking space, for the reach marker\n");
	// The head at (1, 1.5, 2) in the room, unturned; the camera at the world
	// origin, unturned; 70 units a metre.
	obvr::vr::openvr::HmdMatrix34 head{};
	head.m[0][0] = head.m[1][1] = head.m[2][2] = 1.0f;
	head.m[0][3] = 1.0f;
	head.m[1][3] = 1.5f;
	head.m[2][3] = 2.0f;
	const NiMatrix33 identity = NiMatrix33::Identity();
	const NiPoint3 camera{0.0f, 0.0f, 0.0f};
	// 70 units ahead is a metre ahead: OpenVR's -z.
	Check(NearPoint(WorldPointInTracking(head, identity, camera, NiPoint3{0.0f, 70.0f, 0.0f}, 70.0f),
	                NiPoint3{1.0f, 1.5f, 1.0f}),
	      "ahead in the game is ahead of the head in the room");
	Check(NearPoint(WorldPointInTracking(head, identity, camera, NiPoint3{35.0f, 0.0f, 70.0f}, 70.0f),
	                NiPoint3{1.5f, 2.5f, 2.0f}),
	      "right and up carry over");
	// The camera turned a quarter left in the game: a point to its right in
	// the world is ahead of it.
	const NiMatrix33 turned = EulerToMatrix(0.0f, 0.0f, 90.0f);
	const NiPoint3 ahead = turned * NiPoint3{0.0f, 70.0f, 0.0f};
	Check(NearPoint(WorldPointInTracking(head, turned, camera, ahead, 70.0f), NiPoint3{1.0f, 1.5f, 1.0f}),
	      "the camera's own turn is taken out");
	// And back: a tracking point and direction into the world (the arrow's
	// line, for the crosshair's depth along it).
	Check(NearPoint(TrackingPointInWorld(head, identity, camera, NiPoint3{1.0f, 1.5f, 1.0f}, 70.0f),
	                NiPoint3{0.0f, 70.0f, 0.0f}),
	      "a metre ahead of the head in the room is 70 units ahead in the game");
	Check(NearPoint(TrackingPointInWorld(head, identity, camera, NiPoint3{1.5f, 2.5f, 2.0f}, 70.0f),
	                NiPoint3{35.0f, 0.0f, 70.0f}),
	      "right and up carry back");
	Check(NearPoint(TrackingPointInWorld(head, turned, camera, NiPoint3{1.0f, 1.5f, 1.0f}, 70.0f), ahead),
	      "the camera's turn is put back in");
	const NiPoint3 roundTrip =
		TrackingPointInWorld(head, turned, NiPoint3{10.0f, -20.0f, 5.0f},
		                     WorldPointInTracking(head, turned, NiPoint3{10.0f, -20.0f, 5.0f},
		                                          NiPoint3{123.0f, 45.0f, -6.0f}, 70.0f),
		                     70.0f);
	Check(NearPoint(roundTrip, NiPoint3{123.0f, 45.0f, -6.0f}), "there and back is the same point");
	Check(NearPoint(TrackingDirectionInWorld(head, turned, NiPoint3{0.0f, 0.0f, -1.0f}),
	                turned * NiPoint3{0.0f, 1.0f, 0.0f}),
	      "a direction ahead in the room is the camera's ahead, without the head's place or the units");
	const obvr::vr::openvr::HmdMatrix34 facing = FacingHeadAt(head, NiPoint3{3.0f, 4.0f, 5.0f});
	Check(facing.m[0][0] == 1.0f && facing.m[0][3] == 3.0f && facing.m[1][3] == 4.0f &&
	          facing.m[2][3] == 5.0f,
	      "the marker is turned like the head, placed at the point");
}

void TestMarkerAlpha() {
	std::printf("The reach marker's opacity\n");
	using obvr::render::ReachMarkerAlpha;
	Check(Near(ReachMarkerAlpha(0.85f), 0.85f), "a setting in range is the alpha");
	Check(ReachMarkerAlpha(1.7f) == 1.0f && ReachMarkerAlpha(1.0f) == 1.0f, "above 1: fully opaque");
	Check(ReachMarkerAlpha(-0.2f) == 0.0f && ReachMarkerAlpha(0.0f) == 0.0f, "0 or below: invisible");
	const float nan = std::numeric_limits<float>::quiet_NaN();
	Check(ReachMarkerAlpha(nan) == 0.0f, "not a number: invisible, never passed on");

	std::printf("The crosshair's icon in the ring\n");
	obvr::vr::openvr::HmdMatrix34 ring{};
	ring.m[0][0] = ring.m[1][1] = ring.m[2][2] = 1.0f;
	ring.m[0][3] = 1.0f;
	ring.m[1][3] = 2.0f;
	ring.m[2][3] = 3.0f;
	const obvr::vr::openvr::HmdMatrix34 icon = obvr::render::ReachIconPose(ring);
	Check(Near(icon.m[0][3], 1.0f) && Near(icon.m[1][3], 2.0f) &&
	          Near(icon.m[2][3], 3.0f + obvr::render::kReachIconLiftMetres, 1e-5f),
	      "unturned: lifted along +z, towards the wearer, turned like the ring");
	ring.m[0][0] = 0.0f;
	ring.m[0][2] = 1.0f;
	ring.m[2][0] = -1.0f;
	ring.m[2][2] = 0.0f;
	const obvr::vr::openvr::HmdMatrix34 turned = obvr::render::ReachIconPose(ring);
	Check(Near(turned.m[0][3], 1.0f + obvr::render::kReachIconLiftMetres, 1e-5f) &&
	          Near(turned.m[2][3], 3.0f) && turned.m[0][2] == 1.0f,
	      "turned a quarter: lifted along the ring's own +z");
}

int main() {
	TestMarkerAlpha();
	TestWorldInTracking();
	TestParts();
	TestReach();
	TestRingEdge();
	TestBeam();
	TestPoint();
	TestWorldRay();
	TestOffset();
	TestAnglesOfHeld();
	if (g_failures != 0) {
		std::printf("%d check(s) FAILED\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
