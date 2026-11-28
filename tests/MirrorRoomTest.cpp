// Checks the mirror's room (vr/MirrorRoomLogic.h, docs/mirror-spec.md 17):
// the room placed in the world from the head's world pose over its pose in the
// room; the hands as HandMode measures and the camera hook draws them landing
// on their tracked pose in the room; the mirror's camera made in the room and
// carried into the world equal to one made in the world; the picture's view
// laid through the room as it stands when drawn; and the cause of the wobble
// while running (a glass steadied in the world, its picture laid a frame later
// on a glass the run has carried on) against the fix (steadied in the room).

#include <cmath>
#include <cstdio>
#include <limits>

#include "vr/HeadOffset.h"
#include "vr/MirrorGlassMap.h"
#include "vr/MirrorRoomLogic.h"
#include "vr/MirrorSteadyLogic.h"
#include "vr/Quaternion.h"

using namespace obvr;
using namespace obvr::vr;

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

NiMatrix33 Turn(NiPoint3 axis, float degrees) {
	axis = axis * (1.0f / std::sqrt(axis.LengthSquared()));
	return MirrorAxisTurn(axis, degrees * math::kDegreesToRadians);
}

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kFrame = 1.0f / 90.0f;    // the owner's headset: poses 10.97 ms before vsync (OBVR.log 5123)
constexpr float kRunUnits = 341.3f;       // OBVR.log 2751: "walk 111.9 run 341.3 a second"
constexpr float kUnitsPerMetre = 70.0f;

// The glass as the first headset run's trace had it (docs/mirror-spec.md 12.9:
// 21.4 x 22.9 units, the eye 41.8 in front), facing the eye at the room's
// origin: corners top left, top right, bottom left, bottom right.
void GlassInRoom(NiPoint3 (&out)[4]) {
	const NiPoint3 centre = P(0.0f, 41.8f, -8.0f);
	const float w = 21.4f * 0.5f;
	const float h = 22.9f * 0.5f;
	out[0] = centre + P(-w, 0.0f, h);
	out[1] = centre + P(w, 0.0f, h);
	out[2] = centre + P(-w, 0.0f, -h);
	out[3] = centre + P(w, 0.0f, -h);
}

void TestRoomOf() {
	std::printf("The room in the world\n");
	const NiMatrix33 cameraRot = Turn(P(0.3f, 0.2f, 1.0f), 50.0f);
	const NiPoint3 cameraPos = P(47380.9f, 83237.3f, 255.3f);
	const NiMatrix33 headRot = Turn(P(1.0f, 0.5f, 0.2f), 20.0f);
	const NiPoint3 headPos = P(10.0f, -20.0f, 120.0f);
	const MirrorRoom room = MirrorRoomOf(cameraRot, cameraPos, headRot, headPos);
	Check(room.valid, "a camera and a head in the room give a room");
	Check(NearMatrix(room.rot * headRot, cameraRot), "the room's turn times the head's in it is the camera's");
	Check(NearPoint(RoomToWorld(room, headPos), cameraPos, 0.01f), "the head's place in the room lands on the camera");
	const NiPoint3 p = P(5.0f, 6.0f, 7.0f);
	Check(NearPoint(WorldToRoom(room, RoomToWorld(room, p)), p, 0.01f), "a point into the world and back");
	Check(NearMatrix(WorldRotationToRoom(room, RoomRotationToWorld(room, headRot)), headRot),
	      "a turn into the world and back");
	const MirrorRoom none;
	Check(!none.valid && NearPoint(RoomToWorld(none, p), p) && NearPoint(WorldToRoom(none, p), p) &&
	          NearMatrix(RoomRotationToWorld(none, headRot), headRot),
	      "no room: the world itself");
	Check(!MirrorRoomOf(cameraRot, P(kNaN, 0.0f, 0.0f), headRot, headPos).valid, "a camera of no number: no room");
	Check(!MirrorRoomOf(cameraRot, cameraPos, headRot, P(0.0f, std::numeric_limits<float>::infinity(), 0.0f)).valid,
	      "a head endlessly far: no room");
	NiMatrix33 bad = cameraRot;
	bad.data[1][1] = kNaN;
	Check(!MirrorRoomOf(bad, cameraPos, headRot, headPos).valid, "a camera turn of no number: no room");
}

void TestHandsInTheRoom() {
	std::printf("The hands as measured and drawn stand on their tracked pose in the room\n");
	// HandMode::Update: the hand relative to the head - its turn
	// ToMatrix(FromOpenXR(head^-1 hand)), its place OffsetFromPose(head, hand,
	// head's place) in units; the camera hook draws it in the world through the
	// cyclopean camera (HandWorldControllersToRenderer). Whatever that camera is.
	const Quaternion head = FromAxisAngle(0.2f, 1.0f, 0.1f, 35.0f);
	const NiPoint3 headPos = P(0.1f, 1.7f, -0.3f);
	const Quaternion hand = FromAxisAngle(1.0f, 0.3f, -0.4f, 70.0f);
	const NiPoint3 handPos = P(-0.25f, 1.2f, -0.55f);
	const NiMatrix33 relRot = ToMatrix(FromOpenXR((head.Conjugate() * hand).Normalized()));
	const NiPoint3 relPos = OffsetFromPose(head, handPos, headPos, 1.0f) * kUnitsPerMetre;
	const NiMatrix33 cameraRot = Turn(P(0.0f, 0.0f, 1.0f), 123.0f) * Turn(P(1.0f, 0.0f, 0.0f), 5.0f);
	const NiPoint3 cameraPos = P(-12000.0f, 5400.0f, 900.0f);
	const NiMatrix33 handWorldRot = cameraRot * relRot;
	const NiPoint3 handWorldPos = cameraPos + cameraRot * relPos;

	NiMatrix33 headRoomRot = NiMatrix33::Identity();
	NiPoint3 headRoomPos{0.0f, 0.0f, 0.0f};
	HeadInRoomOf(head, headPos, kUnitsPerMetre, headRoomRot, headRoomPos);
	const MirrorRoom room = MirrorRoomOf(cameraRot, cameraPos, headRoomRot, headRoomPos);
	Check(room.valid, "the room of the frame");
	Check(NearPoint(WorldToRoom(room, handWorldPos), PositionFromOpenXR(handPos) * kUnitsPerMetre, 0.01f),
	      "the drawn hand's place in the room is the controller's tracked place, in units");
	Check(NearMatrix(WorldRotationToRoom(room, handWorldRot), ToMatrix(FromOpenXR(hand))),
	      "the drawn hand's turn in the room is the controller's tracked turn");
	// The camera turned by anything else (the stick, an arc, a lean's carry):
	// the room takes it, the hand in the room stays where it is tracked.
	const NiMatrix33 turned = Turn(P(0.0f, 0.0f, 1.0f), 40.0f) * cameraRot;
	const NiPoint3 moved = cameraPos + P(300.0f, -40.0f, 2.0f);
	const MirrorRoom other = MirrorRoomOf(turned, moved, headRoomRot, headRoomPos);
	Check(NearPoint(WorldToRoom(other, moved + turned * relPos), PositionFromOpenXR(handPos) * kUnitsPerMetre, 0.01f),
	      "the camera moved and turned: the hand in the room unchanged");
	// An eye beside the camera (a dual pass's step) stands beside the head.
	const NiPoint3 eyeStep = P(2.2f, 0.0f, 0.0f);
	Check(NearPoint(WorldToRoom(room, cameraPos + cameraRot * eyeStep), headRoomPos + headRoomRot * eyeStep, 0.01f),
	      "an eye beside the camera stands beside the head in the room");
}

void TestCameraIntoTheWorld() {
	std::printf("The mirror's camera made in the room and carried into the world\n");
	const MirrorRoom room = MirrorRoomOf(Turn(P(0.0f, 0.1f, 1.0f), 77.0f), P(5000.0f, -3000.0f, 200.0f),
	                                     Turn(P(1.0f, 0.0f, 0.0f), 12.0f), P(3.0f, -4.0f, 110.0f));
	NiPoint3 roomCorners[4];
	GlassInRoom(roomCorners);
	const NiPoint3 roomEye = P(1.5f, 0.0f, 2.0f);
	NiPoint3 worldCorners[4];
	for (int i = 0; i < 4; ++i) {
		worldCorners[i] = RoomToWorld(room, roomCorners[i]);
	}
	const MirrorCamera inRoom = MirrorCameraFor(GlassPlaneOf(roomCorners), roomCorners, roomEye);
	const MirrorCamera direct = MirrorCameraFor(GlassPlaneOf(worldCorners), worldCorners, RoomToWorld(room, roomEye));
	const MirrorCamera carried = MirrorCameraInWorld(room, inRoom);
	Check(inRoom.view == MirrorView::Ok && direct.view == MirrorView::Ok && carried.view == MirrorView::Ok,
	      "a camera in both");
	Check(NearPoint(carried.position, direct.position, 0.01f), "carried: where the world's own camera stands");
	Check(NearMatrix(carried.rotation, direct.rotation), "carried: turned as the world's own camera");
	Check(Near(carried.left, direct.left) && Near(carried.right, direct.right) && Near(carried.top, direct.top) &&
	          Near(carried.bottom, direct.bottom) && Near(carried.nearUnits, direct.nearUnits, 0.01f),
	      "carried: the same frustum and near plane");
	const MirrorCamera noRoom = MirrorCameraInWorld(MirrorRoom{}, inRoom);
	Check(NearPoint(noRoom.position, inRoom.position) && NearMatrix(noRoom.rotation, inRoom.rotation),
	      "no room: the camera as it is");
}

void TestViewForDraw() {
	std::printf("The picture's view laid through the room as it stands when drawn\n");
	const MirrorRoom room = MirrorRoomOf(Turn(P(0.0f, 0.0f, 1.0f), -35.0f), P(800.0f, 900.0f, -50.0f),
	                                     NiMatrix33::Identity(), P(0.0f, 0.0f, 120.0f));
	NiPoint3 roomCorners[4];
	GlassInRoom(roomCorners);
	const MirrorCamera camera = MirrorCameraFor(GlassPlaneOf(roomCorners), roomCorners, P(0.0f, 0.0f, 0.0f));
	const float rect[4] = {0.0f, 0.0f, 0.9f, 0.8f};
	MirrorPictureView roomView = PictureViewOf(camera, rect);
	roomView.inRoom = true;
	NiPoint3 worldCorners[4];
	for (int i = 0; i < 4; ++i) {
		worldCorners[i] = RoomToWorld(room, roomCorners[i]);
	}
	const MirrorPictureView placed = PictureViewForDraw(roomView, room);
	float s0[4], t0[4], q0[4], s1[4], t1[4], q1[4];
	const GlassMap inRoomMap = MapGlassCorners(roomView, roomCorners, s0, t0, q0);
	const GlassMap placedMap = MapGlassCorners(placed, worldCorners, s1, t1, q1);
	// The corners stand on the frustum's edges (it was made through them), so
	// inside or a hair outside: the texels are what counts.
	bool same = (inRoomMap == GlassMap::Inside || inRoomMap == GlassMap::Outside) &&
	            (placedMap == GlassMap::Inside || placedMap == GlassMap::Outside);
	for (int i = 0; i < 4; ++i) {
		same = same && Near(s0[i], s1[i]) && Near(t0[i], t1[i]) && Near(q0[i], q1[i]);
	}
	Check(placed.valid && same, "a picture made in the room, laid in the world: each corner reads the same texel");
	MirrorPictureView worldView = PictureViewOf(camera, rect);
	const MirrorPictureView kept = PictureViewForDraw(worldView, room);
	Check(kept.valid && NearPoint(kept.position, worldView.position) && NearPoint(kept.forward, worldView.forward),
	      "a picture made in the world (no room then): laid as it is");
	Check(!PictureViewForDraw(roomView, MirrorRoom{}).valid, "made in the room, no room now: not laid (plain glass)");
	Check(!PictureViewForDraw(MirrorPictureView{}, room).valid, "no view: none");
}

// ------------------------------------------------------------- the run

struct RunResult {
	int laid = 0;
	int outside = 0;
	float worstPast = 0.0f;  // the furthest a corner read past the picture's edge, a share of the picture
};

// How far past the picture a corner reads, a share of the picture (0 inside):
// MapGlassCorners' own sums.
float PastThePicture(const MirrorPictureView& v, const NiPoint3& corner) {
	const NiPoint3 d = corner - v.position;
	const float z = MirrorDot(d, v.forward);
	const float across = (MirrorDot(d, v.right) / z - v.left) / (v.rightEdge - v.left);
	const float down = (v.top - MirrorDot(d, v.up) / z) / (v.top - v.bottom);
	float past = 0.0f;
	past = -across > past ? -across : past;
	past = across - 1.0f > past ? across - 1.0f : past;
	past = -down > past ? -down : past;
	past = down - 1.0f > past ? down - 1.0f : past;
	return past;
}

// The glass held still in the room and the eye at its origin, the room
// carried through the world: standing for 10 frames, then at `velocity` units
// a second and turned `degreesPerFrame` about the vertical each frame. Each
// frame the pass of render/MirrorGlassPass.cpp: the held glass in the frame
// the steadying works in (the room, or the world as before), MirrorSteady 60,
// the camera through the steadied glass with its margin; the frame after, its
// picture laid on the glass as it is then.
RunResult Run(const NiPoint3& velocity, float degreesPerFrame, bool inRoom, int frames) {
	RunResult out;
	NiPoint3 glass[4];
	GlassInRoom(glass);
	const MirrorSteadyTuning tuning = MirrorSteadyTuningFor(kMirrorSteadyDefault);
	MirrorSteadyState steady;
	MirrorPictureView last;
	const float rect[4] = {0.0f, 0.0f, 1.0f, 1.0f};
	for (int k = 0; k < frames; ++k) {
		const int moving = k > 10 ? k - 10 : 0;
		MirrorRoom room;
		room.valid = true;
		room.rot = Turn(P(0.0f, 0.0f, 1.0f), degreesPerFrame * static_cast<float>(moving));
		room.pos = velocity * (static_cast<float>(moving) * kFrame);
		NiPoint3 world[4];
		for (int i = 0; i < 4; ++i) {
			world[i] = RoomToWorld(room, glass[i]);
		}
		if (last.valid) {
			const MirrorPictureView placed = PictureViewForDraw(last, room);
			float s[4], t[4], q[4];
			const GlassMap map = MapGlassCorners(placed, world, s, t, q);
			++out.laid;
			out.outside += map == GlassMap::Inside ? 0 : 1;
			for (const NiPoint3& c : world) {
				const float past = PastThePicture(placed, c);
				out.worstPast = past > out.worstPast ? past : out.worstPast;
			}
		}
		const MirrorRoom frame = inRoom ? room : MirrorRoom{};
		NiPoint3 held[4];
		for (int i = 0; i < 4; ++i) {
			held[i] = WorldToRoom(frame, world[i]);
		}
		const NiPoint3 eye = WorldToRoom(frame, RoomToWorld(room, P(0.0f, 0.0f, 0.0f)));
		const GlassPlane plane = GlassPlaneOf(held);
		const GlassFrame heldFrame = GlassFrameOf(plane);
		GlassFrame steadied;
		StepMirrorSteady(steady, heldFrame, kFrame, tuning, steadied);
		NiPoint3 grown[4];
		SteadyGlassCorners(held, heldFrame, steadied, tuning.margin, grown);
		const MirrorCamera camera = MirrorCameraFor(GlassPlaneOf(grown), grown, eye);
		last = PictureViewOf(camera, rect);
		last.inRoom = inRoom;
	}
	return out;
}

void TestTheRun() {
	std::printf("Running with the mirror up: steadied in the world (before) and in the room (now)\n");
	const NiPoint3 across = P(kRunUnits, 0.0f, 0.0f);
	const NiPoint3 ahead = P(0.0f, kRunUnits, 0.0f);
	const NiPoint3 slant = P(kRunUnits * 0.7071f, kRunUnits * 0.7071f, 0.0f);
	const RunResult worldAcross = Run(across, 0.0f, false, 100);
	const RunResult worldAhead = Run(ahead, 0.0f, false, 100);
	const RunResult worldSlant = Run(slant, 0.0f, false, 100);
	const RunResult roomAcross = Run(across, 0.0f, true, 100);
	const RunResult roomAhead = Run(ahead, 0.0f, true, 100);
	const RunResult roomSlant = Run(slant, 0.0f, true, 100);
	std::printf("    in the world: across %d of %d laid past the picture (worst %.1f %%), ahead %d (%.1f %%), "
	            "slant %d (%.1f %%)\n",
	            worldAcross.outside, worldAcross.laid, static_cast<double>(worldAcross.worstPast * 100.0f),
	            worldAhead.outside, static_cast<double>(worldAhead.worstPast * 100.0f), worldSlant.outside,
	            static_cast<double>(worldSlant.worstPast * 100.0f));
	std::printf("    in the room:  across %d (%.2f %%), ahead %d (%.2f %%), slant %d (%.2f %%)\n", roomAcross.outside,
	            static_cast<double>(roomAcross.worstPast * 100.0f), roomAhead.outside,
	            static_cast<double>(roomAhead.worstPast * 100.0f), roomSlant.outside,
	            static_cast<double>(roomSlant.worstPast * 100.0f));
	Check(worldAcross.outside > 80 && worldSlant.outside > 80,
	      "before: running across the glass or slant, nearly every draw has a corner past the picture (black)");
	Check(roomAcross.outside == 0 && roomAhead.outside == 0 && roomSlant.outside == 0,
	      "now: running any way, no corner past the picture");
	Check(roomAcross.worstPast == 0.0f && roomSlant.worstPast == 0.0f, "now: no corner even at the edge");
	// The stick's turn: 90 degrees a second carried by the room.
	const RunResult worldTurn = Run(P(0.0f, 0.0f, 0.0f), 1.0f, false, 100);
	const RunResult roomTurn = Run(P(0.0f, 0.0f, 0.0f), 1.0f, true, 100);
	std::printf("    turning by the stick 90 degrees a second: in the world %d past (worst %.1f %%), in the room %d\n",
	            worldTurn.outside, static_cast<double>(worldTurn.worstPast * 100.0f), roomTurn.outside);
	Check(worldTurn.outside > 0, "before: a turn by the stick sends corners past the picture too");
	Check(roomTurn.outside == 0, "now: a turn by the stick does not");
	// A snap turn and a teleport in one frame: the room jumps, the glass in it does not.
	const RunResult roomSnap = Run(P(0.0f, 0.0f, 0.0f), 45.0f, true, 14);
	const RunResult roomTeleport = Run(P(90000.0f, 0.0f, 0.0f), 0.0f, true, 14);
	Check(roomSnap.outside == 0 && roomTeleport.outside == 0, "now: a snap turn or a teleport lays the picture whole");
}

// A still hand's tremor while running: the room path still holds it back.
void TestTremorWhileRunning() {
	std::printf("A still hand's tremor while running, steadied in the room\n");
	NiPoint3 glass[4];
	GlassInRoom(glass);
	const GlassPlane rest = GlassPlaneOf(glass);
	const MirrorSteadyTuning tuning = MirrorSteadyTuningFor(kMirrorSteadyDefault);
	MirrorSteadyState steady;
	float heldMost = 0.0f;
	float steadyMost = 0.0f;
	for (int k = 0; k < 270; ++k) {
		MirrorRoom room;
		room.valid = true;
		room.pos = P(kRunUnits * static_cast<float>(k) * kFrame, 0.0f, 0.0f);
		const float wobble = 0.3f * std::sin(2.0f * math::kPi * 10.0f * static_cast<float>(k) * kFrame);
		const NiMatrix33 shake = Turn(P(1.0f, 0.0f, 0.0f), wobble);
		NiPoint3 held[4];
		for (int i = 0; i < 4; ++i) {
			// The tremor about the glass's centre, then the run carries all.
			const NiPoint3 roomCorner = rest.centre + shake * (glass[i] - rest.centre);
			held[i] = WorldToRoom(room, RoomToWorld(room, roomCorner));
		}
		const GlassFrame heldFrame = GlassFrameOf(GlassPlaneOf(held));
		GlassFrame out;
		StepMirrorSteady(steady, heldFrame, kFrame, tuning, out);
		if (k > 180) {
			const float h = GlassTurnDegrees(GlassFrameOf(rest).rot, heldFrame.rot);
			const float s = GlassTurnDegrees(GlassFrameOf(rest).rot, out.rot);
			heldMost = h > heldMost ? h : heldMost;
			steadyMost = s > steadyMost ? s : steadyMost;
		}
	}
	std::printf("    the held glass turned %.3f degrees at most, the steadied %.3f\n", static_cast<double>(heldMost),
	            static_cast<double>(steadyMost));
	Check(heldMost > 0.25f && steadyMost < heldMost / 5.0f, "the tremor held back to a fifth or less while running");
}

void TestStartsOver() {
	std::printf("The steadying's frame changing starts the filter over\n");
	Check(!MirrorSteadyStartsOver(false, false, true), "nothing steadied yet: nothing to start over");
	Check(!MirrorSteadyStartsOver(true, true, true), "the room both frames: on");
	Check(!MirrorSteadyStartsOver(true, false, false), "the world both frames: on");
	Check(MirrorSteadyStartsOver(true, false, true), "the world, then the room: start over");
	Check(MirrorSteadyStartsOver(true, true, false), "the room, then the world: start over");
}

void TestCost() {
	std::printf("The cost line's room\n");
	const MirrorRoom a = MirrorRoomOf(NiMatrix33::Identity(), P(0.0f, 0.0f, 0.0f), NiMatrix33::Identity(),
	                                  P(0.0f, 0.0f, 0.0f));
	const MirrorRoom b = MirrorRoomOf(NiMatrix33::Identity(), P(3.79f, 0.0f, 0.0f), NiMatrix33::Identity(),
	                                  P(0.0f, 0.0f, 0.0f));
	const MirrorRoom turned = MirrorRoomOf(Turn(P(0.0f, 0.0f, 1.0f), 90.0f), P(0.0f, 0.0f, 0.0f),
	                                       NiMatrix33::Identity(), P(0.0f, 0.0f, 0.0f));
	Check(Near(RoomCarryUnits(a, b, P(0.0f, 40.0f, 0.0f)), 3.79f), "a step of the room carries the glass by it");
	Check(Near(RoomCarryUnits(a, turned, P(0.0f, 40.0f, 0.0f)), 40.0f * 1.41421f, 0.01f),
	      "a quarter turn carries a glass 40 units out by the chord");
	Check(!(RoomCarryUnits(MirrorRoom{}, b, P(0.0f, 40.0f, 0.0f)) >= 0.0f), "no room before: no carry");
	Check(!(RoomCarryUnits(a, MirrorRoom{}, P(0.0f, 40.0f, 0.0f)) >= 0.0f), "no room now: no carry");
	MirrorRoomCost cost;
	NoteMirrorRoomFrame(cost, true, 3.0f);
	NoteMirrorRoomFrame(cost, true, 1.0f);
	NoteMirrorRoomFrame(cost, false, kNaN);
	NoteMirrorRoomFrame(cost, true, kNaN);
	Check(cost.inRoom == 3 && cost.inWorld == 1, "frames steadied in the room and in the world counted");
	Check(cost.carried == 2 && Near(MeanRoomCarry(cost), 2.0f) && Near(cost.carryMost, 3.0f),
	      "the carry's mean and most over the frames that had one");
	Check(Near(MeanRoomCarry(MirrorRoomCost{}), 0.0f), "no frames: a mean of 0");
}

}  // namespace

int main() {
	TestRoomOf();
	TestHandsInTheRoom();
	TestCameraIntoTheWorld();
	TestViewForDraw();
	TestTheRun();
	TestTremorWhileRunning();
	TestStartsOver();
	TestCost();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
