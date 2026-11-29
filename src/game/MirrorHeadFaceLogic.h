#pragma once

// The face's own frame for the head in the mirror, and where its gaze meets the
// glass (docs/mirror-spec.md 18; Nadi, 2026-11-28: "nur dass der player kopf
// die tablet haltende hand anschaut und nicht den spiegel").
//
// Why the face looked off [R/D]: the plan of section 17 laid the headset's turn
// away from the body's level facing on the held head (world = headset x
// facing^T x held). The face then points along headset x (facing^T x held x
// face-in-bone): the headset's forward only where the standing idle's head
// looks straight along the body's facing, level. Nothing makes it so: the
// idle animates Bip01 Head (a controlled block of idle.kf with no constant
// pose among its plain interpolators), the trunk is held from whichever frame
// was taken and stood upright about the body's forward only (game/
// BodyUprightLogic.h), and its pitch and yaw stay. Whatever the held face is
// off the facing, the face in the mirror was off the headset by exactly as
// much, in the headset's own frame.
//
// The face's own frame, read [R]: the face is the skinned FaceGenFace, its
// skin's space the head's model with the model's axes - x right, y forward,
// z up (the vanilla HeadHuman.nif: the skin's root-parent-to-skin turn the
// identity; the eyes, EyeLeft/RightHuman.nif, at (+-2.05, 8.14, 6.02) with
// their caps facing +y, symmetric in x and z). A direction d of that model
// stands in the world at headWorld x skinToBone x d (NiSkinData's skin to bone
// for Bip01 Head; game/BodyViewLogic.h SkinVertices). So the face's right,
// forward and up in the world are the columns of headWorld x skinToBone, and
// the head faces the headset's way exactly when they are the headset's own
// (camera axes: x right, y forward, z up - core/Rotation.h ForwardOf).
//
// Pure; covered by mirror_head_face_test (and mirror_head_turn_test for the
// plan that uses it).

#include <cstdint>

#include "core/MathFns.h"
#include "game/NiMath.h"

namespace obvr::game {

// The face skin's skin-to-bone rotation for Bip01 Head, as read in the pass
// (game/MirrorHead.cpp). Not valid: none read.
struct MirrorHeadFace {
	bool valid = false;
	NiMatrix33 skinToBone = NiMatrix33::Identity();
};

namespace face_detail {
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
inline float Dot(const NiPoint3& a, const NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline NiPoint3 Cross(const NiPoint3& a, const NiPoint3& b) {
	return NiPoint3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline NiPoint3 Column(const NiMatrix33& m, int c) { return NiPoint3{m.data[0][c], m.data[1][c], m.data[2][c]}; }
inline NiMatrix33 FromColumns(const NiPoint3& x, const NiPoint3& y, const NiPoint3& z) {
	NiMatrix33 m{};
	const NiPoint3 cols[3] = {x, y, z};
	for (int c = 0; c < 3; ++c) {
		m.data[0][c] = cols[c].x;
		m.data[1][c] = cols[c].y;
		m.data[2][c] = cols[c].z;
	}
	return m;
}
inline float Degrees(float cosine) {
	const float c = cosine > 1.0f ? 1.0f : (cosine < -1.0f ? -1.0f : cosine);
	return math::Atan2(math::Sqrt(1.0f - c * c), c) * math::kRadiansToDegrees;
}
}  // namespace face_detail

// A skin-to-bone turn a face can be read from: numbers, each column unit and
// square to the others within kFaceRotationSlack, not turned over. NiSkinData
// keeps the bone's scale apart (NiTransform::scale), so the rotation is one.
inline constexpr float kFaceRotationSlack = 0.01f;

inline bool UsableFaceRotation(const NiMatrix33& m) {
	using namespace face_detail;
	if (!Finite(m)) {
		return false;
	}
	for (int a = 0; a < 3; ++a) {
		for (int b = a; b < 3; ++b) {
			const float d = Dot(Column(m, a), Column(m, b));
			const float want = a == b ? 1.0f : 0.0f;
			if (!(d - want < kFaceRotationSlack && want - d < kFaceRotationSlack)) {
				return false;
			}
		}
	}
	return Determinant(m) > 0.0f;
}

// The face read once is kept for its head bone: the skin-to-bone turn is the
// face mesh's bind and does not change while the head lives, so a pass whose
// read fails (a skin swapped mid-frame, a list that ran over) keeps the face
// it had - the head never springs between two poses (no flicker). Another head
// bone (a new skeleton) starts over.
struct MirrorHeadFaceKeep {
	const void* head = nullptr;
	MirrorHeadFace face;
};

inline MirrorHeadFace KeepMirrorHeadFace(MirrorHeadFaceKeep& keep, const void* head, const MirrorHeadFace& read) {
	if (head != nullptr && read.valid && UsableFaceRotation(read.skinToBone)) {
		keep.head = head;
		keep.face = read;
		return read;
	}
	if (head != nullptr && keep.head == head && keep.face.valid) {
		return keep.face;
	}
	return MirrorHeadFace{};
}

// The face's frame in the world - columns right, forward, up - from the head's
// world turn and the face skin's skin-to-bone turn: the forward made unit, the
// up made square to it, the right their cross. A race's height laid into the
// head's matrix (game/NiMath.h InverseMatrix) is taken out here, so the frame
// is a rotation. False for no number or a degenerate face.
inline bool FaceFrameIn(const NiMatrix33& headWorld, const NiMatrix33& skinToBone, NiMatrix33& frame) {
	using namespace face_detail;
	const NiMatrix33 m = headWorld * skinToBone;
	if (!Finite(m)) {
		return false;
	}
	NiPoint3 forward = Column(m, 1);
	const float fl = Dot(forward, forward);
	if (!(fl > 1.0e-8f)) {
		return false;
	}
	forward = forward * (1.0f / math::Sqrt(fl));
	NiPoint3 up = Column(m, 2);
	up = up - forward * Dot(up, forward);
	const float ul = Dot(up, up);
	if (!(ul > 1.0e-8f)) {
		return false;
	}
	up = up * (1.0f / math::Sqrt(ul));
	frame = FromColumns(Cross(forward, up), forward, up);
	return Finite(frame);
}

// The angle between two rotations, in degrees (the trace's check that the
// FaceGen node the eyes hang from has the face skin's frame).
inline float RotationDegreesBetween(const NiMatrix33& a, const NiMatrix33& b) {
	using namespace face_detail;
	float trace = 0.0f;
	for (int c = 0; c < 3; ++c) {
		trace += Dot(Column(a, c), Column(b, c));
	}
	return Degrees((trace - 1.0f) * 0.5f);
}

// Where the face looks against the glass, all in the world: the face's
// forward, the eye that sees the glass, the glass's middle, its right and up
// (as seen from its face) and its normal towards that side. The line from the
// eye to its own reflection runs square into the glass (-normal): a face
// looking along it meets its reflection's eyes - eye contact - and a face
// looking D degrees off it has its reflection look D degrees past the eye
// (a reflection keeps angles).
struct MirrorGaze {
	bool valid = false;
	float contactDegrees = 0.0f;  // the face from the line into the glass (eye contact)
	float rightDegrees = 0.0f;    // of it, towards the glass's right
	float upDegrees = 0.0f;       // of it, towards the glass's up
	float centreDegrees = 0.0f;   // the face from the line to the glass's middle
	bool meets = false;           // the face's line meets the glass's plane in front
	float meetRight = 0.0f;       // there, from the eye's own reflection, units along the glass's right
	float meetUp = 0.0f;          // and up
};

inline MirrorGaze MirrorGazeOf(const NiPoint3& face, const NiPoint3& eye, const NiPoint3& centre, const NiPoint3& right,
                               const NiPoint3& up, const NiPoint3& normal) {
	using namespace face_detail;
	MirrorGaze g;
	if (!Finite(face) || !Finite(eye) || !Finite(centre) || !Finite(right) || !Finite(up) || !Finite(normal)) {
		return g;
	}
	const float fl = Dot(face, face);
	const NiPoint3 toCentre = centre - eye;
	const float cl = Dot(toCentre, toCentre);
	if (!(fl > 1.0e-8f) || !(cl > 1.0e-8f)) {
		return g;
	}
	const NiPoint3 f = face * (1.0f / math::Sqrt(fl));
	const float in = -Dot(f, normal);
	g.contactDegrees = Degrees(in);
	g.rightDegrees = math::Atan2(Dot(f, right), in) * math::kRadiansToDegrees;
	g.upDegrees = math::Atan2(Dot(f, up), in) * math::kRadiansToDegrees;
	g.centreDegrees = Degrees(Dot(f, toCentre) / math::Sqrt(cl));
	const float depth = -Dot(toCentre, normal);  // the eye in front of the glass by this much
	if (in > 0.01f && depth > 0.0f) {
		const NiPoint3 meet = eye + f * (depth / in);
		const NiPoint3 foot = eye + normal * (-depth);
		g.meets = true;
		g.meetRight = Dot(meet - foot, right);
		g.meetUp = Dot(meet - foot, up);
	}
	g.valid = true;
	return g;
}

// The cost line's gaze: the passes measured, how far the face looked from eye
// contact, mean and most.
struct MirrorGazeCost {
	std::uint32_t measured = 0;
	double sumDegrees = 0.0;
	float mostDegrees = 0.0f;
};

inline void NoteMirrorGaze(MirrorGazeCost& c, const MirrorGaze& g) {
	if (!g.valid) {
		return;
	}
	++c.measured;
	c.sumDegrees += g.contactDegrees;
	c.mostDegrees = g.contactDegrees > c.mostDegrees ? g.contactDegrees : c.mostDegrees;
}

inline double MeanMirrorGaze(const MirrorGazeCost& c) {
	return c.measured > 0 ? c.sumDegrees / static_cast<double>(c.measured) : 0.0;
}

}  // namespace obvr::game
