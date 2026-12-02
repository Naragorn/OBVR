#pragma once

#include "vr/HandInput.h"
#include "vr/OpenVRTypes.h"

namespace obvr::vr {

// Where the laser's pieces hang in the controller's own frame (x right,
// y up, -z forward), as overlay transforms relative to the controller. One
// direction for all of them - LaserDirectionLocal, the same the hit tests
// use - so the beam, the dot at its end and the in-game crosshair on it all
// lie on the ray that decides what is pointed at.

// The beam: a quad whose up is the beam's direction and whose right is the
// controller's x turned by the same yaw; its front is right x up, which keeps
// the frame right-handed - with no angles the controller's up. It starts
// originMetres along the direction and its centre sits half its length on;
// the whole beam is moved by `offset` in the controller's frame
// (vr::LaserOffsetLocal: the laser's start beside the controller's origin).
inline openvr::HmdMatrix34 LaserBeamMatrix(float lengthMetres, float pitchDegrees,
                                           float yawDegrees, float originMetres,
                                           const NiPoint3& offset = NiPoint3{0.0f, 0.0f, 0.0f}) {
	const NiPoint3 up = LaserDirectionLocal(pitchDegrees, yawDegrees);
	const NiPoint3 right = LaserRightLocal(yawDegrees);
	const NiPoint3 front{right.y * up.z - right.z * up.y, right.z * up.x - right.x * up.z,
	                     right.x * up.y - right.y * up.x};
	const float along = originMetres + 0.5f * lengthMetres;
	openvr::HmdMatrix34 m{};
	m.m[0][0] = right.x;
	m.m[1][0] = right.y;
	m.m[2][0] = right.z;
	m.m[0][1] = up.x;
	m.m[1][1] = up.y;
	m.m[2][1] = up.z;
	m.m[0][2] = front.x;
	m.m[1][2] = front.y;
	m.m[2][2] = front.z;
	m.m[0][3] = offset.x + up.x * along;
	m.m[1][3] = offset.y + up.y * along;
	m.m[2][3] = offset.z + up.z * along;
	return m;
}

// A quad standing on the ray at a distance from the beam's start, facing
// back along it: its front (the overlay's +z) is the reverse of the beam's
// direction, its right the beam's right, its up front x right. With no
// angles and no offset this is the plain "distance ahead" placement the
// crosshair has always used.
inline openvr::HmdMatrix34 LaserPointMatrix(float distanceMetres, float pitchDegrees,
                                            float yawDegrees, float originMetres,
                                            const NiPoint3& offset = NiPoint3{0.0f, 0.0f, 0.0f}) {
	const NiPoint3 direction = LaserDirectionLocal(pitchDegrees, yawDegrees);
	const NiPoint3 right = LaserRightLocal(yawDegrees);
	const NiPoint3 front{-direction.x, -direction.y, -direction.z};
	const NiPoint3 up{front.y * right.z - front.z * right.y, front.z * right.x - front.x * right.z,
	                  front.x * right.y - front.y * right.x};
	const float along = originMetres + distanceMetres;
	openvr::HmdMatrix34 m{};
	m.m[0][0] = right.x;
	m.m[1][0] = right.y;
	m.m[2][0] = right.z;
	m.m[0][1] = up.x;
	m.m[1][1] = up.y;
	m.m[2][1] = up.z;
	m.m[0][2] = front.x;
	m.m[1][2] = front.y;
	m.m[2][2] = front.z;
	m.m[0][3] = offset.x + direction.x * along;
	m.m[1][3] = offset.y + direction.y * along;
	m.m[2][3] = offset.z + direction.z * along;
	return m;
}

// The laser as a ray in the game's world, for the engine's own pick - the
// one ray behind the crosshair's tooltip, Activate and the grab. The hand's
// rotation and offset are relative to the head in the game's axes (x right,
// y forward, z up) and units, the way HandMode answers them; the head's
// world rotation and position carry them into the world, as they carry the
// hand bones. The controller's local direction is taken into the game's
// axes the way the poses are: (x, y, z) in OpenVR is (x, -z, y) here.
struct LaserWorldRay {
	NiPoint3 origin{0.0f, 0.0f, 0.0f};
	NiPoint3 direction{0.0f, 1.0f, 0.0f};
};

inline LaserWorldRay HandLaserWorldRay(const NiMatrix33& headRot, const NiPoint3& headPos,
                                       const NiMatrix33& handRelativeRot,
                                       const NiPoint3& handOffsetUnits, float pitchDegrees,
                                       float yawDegrees, float originMetres,
                                       float unitsPerMetre,
                                       const NiPoint3& offset = NiPoint3{0.0f, 0.0f, 0.0f}) {
	const NiPoint3 local = LaserDirectionLocal(pitchDegrees, yawDegrees);
	const NiPoint3 inGameAxes{local.x, -local.z, local.y};
	const NiPoint3 headRelative = handRelativeRot * inGameAxes;
	const NiPoint3 offsetRelative = handRelativeRot * NiPoint3{offset.x, -offset.z, offset.y};
	LaserWorldRay ray;
	ray.direction = headRot * headRelative;
	ray.origin = headPos + headRot * (handOffsetUnits + (offsetRelative + headRelative * originMetres) *
	                                                        unitsPerMetre);
	return ray;
}

// A world direction in the controller's own frame (x right, y up, -z
// forward): HandLaserWorldRay's carrying of a direction undone - the head's
// rotation, then the hand's, both transposed, and the game's axes back to
// OpenVR's. What a thing held in the hand points along, as a laser's angles
// (vr::LaserAnglesOf) for that hand.
inline NiPoint3 ControllerLocalOf(const NiMatrix33& headRot, const NiMatrix33& handRelativeRot,
                                  const NiPoint3& world) {
	const auto transposedTimes = [](const NiMatrix33& m, const NiPoint3& v) {
		return NiPoint3{m.data[0][0] * v.x + m.data[1][0] * v.y + m.data[2][0] * v.z,
		                m.data[0][1] * v.x + m.data[1][1] * v.y + m.data[2][1] * v.z,
		                m.data[0][2] * v.x + m.data[1][2] * v.y + m.data[2][2] * v.z};
	};
	const NiPoint3 inGameAxes = transposedTimes(handRelativeRot, transposedTimes(headRot, world));
	return NiPoint3{inGameAxes.x, inGameAxes.z, -inGameAxes.y};
}

// The pick aimed from a hand at a point - an item near it
// (game::FindNearestItem) - starting backUnits behind the hand, so an item
// the hand is already inside is still ahead of the ray. A point at the hand
// gives allback from the hand.
inline LaserWorldRay RayTowards(const NiPoint3& from, const NiPoint3& to, float backUnits,
                                const NiPoint3& fallback) {
	LaserWorldRay ray;
	const NiPoint3 d{to.x - from.x, to.y - from.y, to.z - from.z};
	const float lengthSquared = d.LengthSquared();
	ray.direction = lengthSquared > 1.0e-6f ? d * (1.0f / math::Sqrt(lengthSquared)) : fallback;
	const float back = backUnits > 0.0f ? backUnits : 0.0f;
	ray.origin = from - ray.direction * back;
	return ray;
}

// Whether what the pick found is close enough to the hand to be taken: the
// point the laser touched it, within the reach of the hand.
inline bool WithinReach(const NiPoint3& hand, const NiPoint3& target, float reachUnits) {
	const NiPoint3 d{target.x - hand.x, target.y - hand.y, target.z - hand.z};
	return reachUnits > 0.0f && d.LengthSquared() <= reachUnits * reachUnits;
}

// The reach ring's reach (camera/hands/ReachRing.cpp) for a thing, by whether
// the ring was on that very thing the frame before (`ringOnIt`): a thing
// comes into the ring at the reach itself, and a thing the ring is on keeps
// it kRingLetGoMetres further. Asked at one reach every frame, a hand held at
// the edge blinked the ring on and off with its tremor (Nadi's OBVR.log.prev
// of 2026-11-29: the ring on one thing came and went on consecutive lines at
// 68 to 76 units from the hand, the reach being 70; docs/flicker-inventory.md
// SCAN-6). 10 cm covers every logged flip; G: the right width in a headset.
// Pure, laser_geometry_test.
inline constexpr float kRingLetGoMetres = 0.10f;
inline float RingReachUnits(float reachUnits, bool ringOnIt, float unitsPerMetre) {
	return ringOnIt && reachUnits > 0.0f ? reachUnits + kRingLetGoMetres * unitsPerMetre : reachUnits;
}

// Where a point of the game's world stands in the tracking space, for an
// overlay hung there. The cyclopean camera is the head: its world frame
// (game axes x right, y forward, z up, units) is the head's render pose in
// the room (OpenVR axes x right, y up, z back, metres).
inline NiPoint3 WorldPointInTracking(const openvr::HmdMatrix34& head, const NiMatrix33& cameraRot,
                                     const NiPoint3& cameraPos, const NiPoint3& world,
                                     float unitsPerMetre) {
	const NiPoint3 d = world - cameraPos;
	// The camera's rotation undone: its transpose.
	const float right = cameraRot.data[0][0] * d.x + cameraRot.data[1][0] * d.y +
	                    cameraRot.data[2][0] * d.z;
	const float forward = cameraRot.data[0][1] * d.x + cameraRot.data[1][1] * d.y +
	                      cameraRot.data[2][1] * d.z;
	const float up = cameraRot.data[0][2] * d.x + cameraRot.data[1][2] * d.y +
	                 cameraRot.data[2][2] * d.z;
	const float perMetre = unitsPerMetre > 0.0f ? 1.0f / unitsPerMetre : 0.0f;
	const float hx = right * perMetre;
	const float hy = up * perMetre;
	const float hz = -forward * perMetre;
	return NiPoint3{head.m[0][0] * hx + head.m[0][1] * hy + head.m[0][2] * hz + head.m[0][3],
	                head.m[1][0] * hx + head.m[1][1] * hy + head.m[1][2] * hz + head.m[1][3],
	                head.m[2][0] * hx + head.m[2][1] * hy + head.m[2][2] * hz + head.m[2][3]};
}

// WorldPointInTracking undone: a point of the tracking space (metres) in the
// game's world (units) - the head's render pose taken out, OpenVR's axes into
// the game's ((x, y, z) is (x, -z, y)), the camera's rotation and place put in.
inline NiPoint3 TrackingDirectionInWorld(const openvr::HmdMatrix34& head, const NiMatrix33& cameraRot,
                                         const NiPoint3& tracking) {
	// The head's rotation undone: its transpose.
	const float hx = head.m[0][0] * tracking.x + head.m[1][0] * tracking.y + head.m[2][0] * tracking.z;
	const float hy = head.m[0][1] * tracking.x + head.m[1][1] * tracking.y + head.m[2][1] * tracking.z;
	const float hz = head.m[0][2] * tracking.x + head.m[1][2] * tracking.y + head.m[2][2] * tracking.z;
	return cameraRot * NiPoint3{hx, -hz, hy};
}

inline NiPoint3 TrackingPointInWorld(const openvr::HmdMatrix34& head, const NiMatrix33& cameraRot,
                                     const NiPoint3& cameraPos, const NiPoint3& tracking, float unitsPerMetre) {
	const NiPoint3 fromHead{tracking.x - head.m[0][3], tracking.y - head.m[1][3], tracking.z - head.m[2][3]};
	return cameraPos + TrackingDirectionInWorld(head, cameraRot, fromHead) * unitsPerMetre;
}

// An overlay at a point, turned the way the head is - facing the wearer.
inline openvr::HmdMatrix34 FacingHeadAt(const openvr::HmdMatrix34& head, const NiPoint3& at) {
	openvr::HmdMatrix34 m = head;
	m.m[0][3] = at.x;
	m.m[1][3] = at.y;
	m.m[2][3] = at.z;
	return m;
}

// How wide the dot at the beam's end is: the same apparent size near and
// far, about 0.9 degrees, and never smaller than 8 mm.
inline float LaserDotWidth(float distanceMetres) {
	const float width = distanceMetres * 0.016f;
	return width > 0.008f ? width : 0.008f;
}

// Which pieces of the laser are shown. The beam and the dot are switched
// separately: the beam's switch used to decide both - the dot hid with the
// beam, so with the beam off there was no laser at all (2026-09-25 log:
// "saved Hands.LaserBeam=0", then nothing to point with). Both need a hand
// that points, a tracked device and some length to the hit.
struct LaserParts {
	bool beam = false;
	bool dot = false;
};

inline LaserParts LaserPartsShown(bool pointing, bool beamOn, bool dotOn, bool deviceValid,
                                  float lengthMetres) {
	LaserParts parts;
	const bool can = pointing && deviceValid && lengthMetres > 0.01f;
	parts.beam = can && beamOn;
	parts.dot = can && dotOn;
	return parts;
}

}  // namespace obvr::vr
