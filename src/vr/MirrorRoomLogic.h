#pragma once

// The mirror steadied in the room, not in the world (docs/mirror-spec.md 17).
//
// The glass is held in a hand; the hand's tremor is what the steadying is for
// (vr/MirrorSteadyLogic.h), and the hand trembles in the room - the tracking
// space the controllers are measured in. Done in the game's world instead (as
// built in section 13), everything the game does to the room went through the
// filter too: the stick's run carries the glass through the world at 341
// units a second (OBVR.log: "run 341.3 a second"), 3.8 units a frame at 90 Hz,
// and the stick's turn swings it round the player. The filter lagged that by
// its own delay, and the picture rendered at one frame was laid on the glass
// at the next (vr/MirrorGlassMap.h) through a camera left standing in the
// world where the run had carried the glass on: the corners read past the
// picture's 7.6 % margin (black) and the picture slid to and fro as the speed
// changed (mirror_room_test: before, nearly every draw while running across
// the glass; now none).
//
// So the pass works in the room: the held glass and the eyes taken into the
// room, steadied and reflected there, the camera carried into the world only
// to render; the picture's camera kept in the room and placed through the room
// as it stands when the glass is drawn. The run, the stick's turn, a snap turn
// and a teleport then move the room and everything in it together; the filter
// sees only the hand.
//
// The room in the world, a frame: the hands are drawn through the cyclopean
// camera (camera/CameraHook.cpp HandWorldControllersToRenderer: the world hand
// is the camera times the hand relative to the head, HandMode::Update), and
// the hand relative to the head is the tracked hand under the tracked head. So
// the room is the camera over the head's pose in the room - whatever else the
// camera carries (the player's place and turn, a lean's carry, the eyes'
// arcs) is the room's, and the hand stands in the room on its tracked pose
// (mirror_room_test, with HandMode's own conversions).
//
// Pure, but for the conversions of vr/Quaternion.h; covered by mirror_room_test.

#include <cstdint>

#include "core/MathFns.h"
#include "game/NiMath.h"
#include "vr/MirrorGlassLogic.h"
#include "vr/MirrorGlassMap.h"
#include "vr/Quaternion.h"

namespace obvr::vr {

// The room in the world: a point p in the room stands at pos + rot p. Not
// valid: the world itself (identity), which is what every conversion below
// does with it.
struct MirrorRoom {
	bool valid = false;
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
};

namespace room_detail {
inline bool Finite(float v) { return v == v && v - v == 0.0f; }
inline bool Finite(const NiPoint3& p) { return Finite(p.x) && Finite(p.y) && Finite(p.z); }
inline bool Finite(const NiMatrix33& m) {
	for (const auto& row : m.data) {
		for (float v : row) {
			if (!Finite(v)) {
				return false;
			}
		}
	}
	return true;
}
// The rotations here are rotations (the cyclopean camera's and the tracked
// head's, both turned as matrices from unit quaternions or the engine's
// orthonormal camera): the transpose is the inverse.
inline NiMatrix33 Transposed(const NiMatrix33& m) {
	NiMatrix33 t{};
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			t.data[r][c] = m.data[c][r];
		}
	}
	return t;
}
}  // namespace room_detail

// The head's pose in the room, in the game's axes and units, from its tracked
// pose (OpenXR's axes, metres) - the same conversions HandMode measures the
// hands with (ToMatrix(FromOpenXR(..)), PositionFromOpenXR).
inline void HeadInRoomOf(const Quaternion& head, const NiPoint3& headPosition, float unitsPerMetre, NiMatrix33& rot,
                         NiPoint3& pos) {
	rot = ToMatrix(FromOpenXR(head.Normalized()));
	pos = PositionFromOpenXR(headPosition) * unitsPerMetre;
}

// The room of a frame: the camera the hands are drawn through (its world turn
// and place) over the head's pose in the room. No room when anything is no
// number.
inline MirrorRoom MirrorRoomOf(const NiMatrix33& cameraRot, const NiPoint3& cameraPos, const NiMatrix33& headRot,
                               const NiPoint3& headPos) {
	using room_detail::Finite;
	MirrorRoom r;
	if (!Finite(cameraRot) || !Finite(cameraPos) || !Finite(headRot) || !Finite(headPos)) {
		return r;
	}
	r.rot = cameraRot * room_detail::Transposed(headRot);
	r.pos = cameraPos - r.rot * headPos;
	r.valid = Finite(r.rot) && Finite(r.pos);
	if (!r.valid) {
		r = MirrorRoom{};
	}
	return r;
}

inline NiPoint3 RoomToWorld(const MirrorRoom& r, const NiPoint3& p) { return r.pos + r.rot * p; }
inline NiPoint3 WorldToRoom(const MirrorRoom& r, const NiPoint3& p) {
	return room_detail::Transposed(r.rot) * (p - r.pos);
}
inline NiMatrix33 RoomRotationToWorld(const MirrorRoom& r, const NiMatrix33& m) { return r.rot * m; }
inline NiMatrix33 WorldRotationToRoom(const MirrorRoom& r, const NiMatrix33& m) {
	return room_detail::Transposed(r.rot) * m;
}

// A mirror camera made in the room, where it stands in the world: its place
// and turn carried, its frustum and near plane as they are (a rigid move keeps
// every angle and distance).
inline MirrorCamera MirrorCameraInWorld(const MirrorRoom& r, const MirrorCamera& c) {
	MirrorCamera out = c;
	out.position = RoomToWorld(r, c.position);
	out.rotation = RoomRotationToWorld(r, c.rotation);
	return out;
}

// The view a picture was rendered with, as the glass's draw needs it now: one
// made in the room placed through the room as it stands at the draw; one made
// in the world (no room then) as it is; one made in the room with no room now
// none (the glass drawn plain, MapGlassCorners' NoView).
inline MirrorPictureView PictureViewForDraw(const MirrorPictureView& v, const MirrorRoom& now) {
	if (!v.valid || !v.inRoom) {
		return v;
	}
	if (!now.valid) {
		return MirrorPictureView{};
	}
	MirrorPictureView out = v;
	out.position = RoomToWorld(now, v.position);
	out.forward = now.rot * v.forward;
	out.up = now.rot * v.up;
	out.right = now.rot * v.right;
	out.inRoom = false;
	return out;
}

// The steadying's frame changed between two frames (the room lost or found):
// the filter's state is in the other frame and starts over from the glass.
inline bool MirrorSteadyStartsOver(bool haveLast, bool lastInRoom, bool nowInRoom) {
	return haveLast && lastInRoom != nowInRoom;
}

// How far the room carried a point of it through the world between two
// frames, in units: what the steadying in the world had to follow before
// (the cost line). Below 0 without both rooms.
inline float RoomCarryUnits(const MirrorRoom& before, const MirrorRoom& now, const NiPoint3& roomPoint) {
	if (!before.valid || !now.valid) {
		return -1.0f;
	}
	const NiPoint3 d = RoomToWorld(now, roomPoint) - RoomToWorld(before, roomPoint);
	return math::Sqrt(d.LengthSquared());
}

// The cost line's room: the frames steadied in the room and in the world (no
// room), and how far the room carried the glass a frame - the run's step.
struct MirrorRoomCost {
	std::uint32_t inRoom = 0;
	std::uint32_t inWorld = 0;
	std::uint32_t carried = 0;
	double carrySum = 0.0;
	float carryMost = 0.0f;
};

inline void NoteMirrorRoomFrame(MirrorRoomCost& c, bool inRoom, float carryUnits) {
	++(inRoom ? c.inRoom : c.inWorld);
	if (!(carryUnits >= 0.0f) || !(carryUnits < 1.0e9f)) {
		return;
	}
	++c.carried;
	c.carrySum += carryUnits;
	c.carryMost = carryUnits > c.carryMost ? carryUnits : c.carryMost;
}

inline double MeanRoomCarry(const MirrorRoomCost& c) {
	return c.carried > 0 ? c.carrySum / static_cast<double>(c.carried) : 0.0;
}

}  // namespace obvr::vr
