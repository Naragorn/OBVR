#pragma once

// The reins drawn (docs/riding-reins-spec.md, section 7; Nadi, 2026-12-05:
// "ich sehe keine reins und habe auch keine in der hand, fügen wir die
// hinzu"): two leather straps of OBVR's own model (assets/meshes/obvr/
// rein.nif, tools/make-rein-nif.py), one from each of the bit's rein rings to
// the hand that holds that rein. One hand alone holds both; with no hand on
// them they lie on the neck from the bit to the front of the saddle.
//
// Each strap is 13 bones along a curve: slack, it hangs (a parabola under the
// chord, its length the strap's); as long as the strap or longer, it runs
// straight; a point inside the neck or the head is laid onto it (the neck and
// the head as capsules round the horse's bones). The bones' frames run along
// the strap, its flat face up where it hangs and against the horse where it
// lies on it.
//
// Everything here is plain values: game units, the world's axes (x east, y
// north, z up). The caller (game/ReinsDrawn.cpp) reads the horse's bones and
// the drawn hands, writes the bones and logs. Covered by reins_drawn_test.
//
// The horse's numbers were measured on the game's own meshes by
// tools/nif-reins-measure.py (2026-12-06, docs/riding-reins-spec.md 7.5);
// the strap's length is a guess until the headset.

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::vr {

inline constexpr int kReinsStrapBones = 13;
inline constexpr int kReinsArcPieces = 48;  // a slack strap's curve measured over this many pieces
inline constexpr int kReinsSagSteps = 20;   // halvings of the sag's search
// [Hands] ReinsLength, metres: each strap from the bit to the hand.
inline constexpr float kReinsLengthDefault = 1.6f;
inline constexpr float kReinsLengthLeast = 0.8f;
inline constexpr float kReinsLengthMost = 3.0f;
// Units a strap is laid over the horse: its half thickness and a little.
inline constexpr float kReinsClearance = 0.5f;
// Units each strap sits off the palm's middle when one hand holds both.
inline constexpr float kReinsOneHandSpread = 0.6f;

// The bones of the horse the straps are placed by: the head and the neck
// (the rings, the capsules) and the back under the saddle's front (the
// straps' rest).
enum ReinsHorseBone : UInt8 {
	kReinsHead,
	kReinsNeck,
	kReinsNeck1,
	kReinsNeck2,
	kReinsNeck3,
	kReinsNeck4,
	kReinsSpine3,
	kReinsHorseBones
};

inline const char* ReinsHorseBoneName(int bone) {
	static const char* const kNames[kReinsHorseBones] = {"Bip02 Head",  "Bip02 Neck",  "Bip02 Neck1", "Bip02 Neck2",
	                                                     "Bip02 Neck3", "Bip02 Neck4", "Bip02 Spine3"};
	return bone >= 0 && bone < kReinsHorseBones ? kNames[bone] : "?";
}

// The bit's rein rings in "Bip02 Head"'s frame: the lower ring at the end of
// each shank of the bridle's bit (bridle.nif, hung on Bip02 Head), the
// horse's right at -z. Chasm's point (6 units behind the muzzle's tip, 70 %
// down it, 1.5 out) reads (28.32, 21.0, -6.96) there: the corner of the
// mouth, 7 units above the ring the drawn bit has for the reins.
inline NiPoint3 ReinsBitRing(bool rightSide) { return NiPoint3{29.41f, 28.25f, rightSide ? -5.98f : 5.98f}; }

// Where a strap lies with no hand on it: the front of the saddle's top
// (saddle.nif), 5 units to that side, in "Bip02 Spine3"'s frame.
inline NiPoint3 ReinsRestEnd(bool rightSide) { return NiPoint3{9.66f, -21.58f, rightSide ? -5.0f : 5.0f}; }

// A capsule round the horse: from a point on one bone to a point on another,
// each in its bone's frame, the radius in units. The neck's from the body's
// vertices each neck bone owns most (their widest to a side, horse.nif), the
// head's from its slices (horsehead.nif).
struct ReinsCapsuleSpec {
	UInt8 boneA;
	NiPoint3 a;
	UInt8 boneB;
	NiPoint3 b;
	float radius;
};

inline constexpr int kReinsCapsules = 7;

inline const ReinsCapsuleSpec& ReinsCapsuleOf(int i) {
	static const ReinsCapsuleSpec kSpecs[kReinsCapsules] = {
		{kReinsNeck, {0.0f, 0.0f, 0.0f}, kReinsNeck1, {0.0f, 0.0f, 0.0f}, 14.0f},
		{kReinsNeck1, {0.0f, 0.0f, 0.0f}, kReinsNeck2, {0.0f, 0.0f, 0.0f}, 11.0f},
		{kReinsNeck2, {0.0f, 0.0f, 0.0f}, kReinsNeck3, {0.0f, 0.0f, 0.0f}, 10.0f},
		{kReinsNeck3, {0.0f, 0.0f, 0.0f}, kReinsNeck4, {0.0f, 0.0f, 0.0f}, 9.0f},
		{kReinsNeck4, {0.0f, 0.0f, 0.0f}, kReinsHead, {0.0f, 0.0f, 0.0f}, 9.0f},
		{kReinsHead, {2.0f, 5.5f, 0.0f}, kReinsHead, {15.0f, 7.0f, 0.0f}, 9.5f},   // the cheeks
		{kReinsHead, {15.0f, 7.0f, 0.0f}, kReinsHead, {31.0f, 18.5f, 0.0f}, 5.5f},  // the nose
	};
	return kSpecs[i >= 0 && i < kReinsCapsules ? i : 0];
}

struct ReinsCapsule {
	NiPoint3 a{0.0f, 0.0f, 0.0f};
	NiPoint3 b{0.0f, 0.0f, 0.0f};
	float radius = 0.0f;
};

namespace reins_drawn_detail {

inline bool Number(float v) { return v == v && v > -1.0e7f && v < 1.0e7f; }
inline bool Place(const NiPoint3& p) { return Number(p.x) && Number(p.y) && Number(p.z); }
inline float Dot(const NiPoint3& a, const NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline NiPoint3 Cross(const NiPoint3& a, const NiPoint3& b) {
	return NiPoint3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Length(const NiPoint3& a) { return math::Sqrt(Dot(a, a)); }
// The unit vector along `a`; `fallback` when `a` is too short to have a way.
inline NiPoint3 Unit(const NiPoint3& a, const NiPoint3& fallback) {
	const float n = Length(a);
	return n > 1.0e-5f ? a * (1.0f / n) : fallback;
}

inline const NiPoint3 kUp{0.0f, 0.0f, 1.0f};

// The slack strap's curve: the chord from `from`, its middle `sag` units
// under it, t from 0 to 1.
inline NiPoint3 SagPoint(const NiPoint3& from, const NiPoint3& chord, float sag, float t) {
	return from + chord * t - kUp * (4.0f * sag * t * (1.0f - t));
}

inline float ArcLength(const NiPoint3& chord, float sag) {
	const NiPoint3 origin{0.0f, 0.0f, 0.0f};
	float total = 0.0f;
	NiPoint3 last = origin;
	for (int k = 1; k <= kReinsArcPieces; ++k) {
		const NiPoint3 p = SagPoint(origin, chord, sag, static_cast<float>(k) / kReinsArcPieces);
		total += Length(p - last);
		last = p;
	}
	return total;
}

// How far the middle of a strap of `length` hangs under the chord: the sag
// whose curve is that long, found by halving (the curve grows with the sag;
// at a sag of the whole length it is longer than the strap).
inline float SolveSag(const NiPoint3& chord, float length) {
	float low = 0.0f;
	float high = length;
	for (int i = 0; i < kReinsSagSteps; ++i) {
		const float mid = 0.5f * (low + high);
		if (ArcLength(chord, mid) < length) {
			low = mid;
		} else {
			high = mid;
		}
	}
	return 0.5f * (low + high);
}

// The bones along the slack curve, the same length of strap between each two.
inline void PlaceAlongSag(const NiPoint3& from, const NiPoint3& chord, float sag, NiPoint3* point) {
	NiPoint3 sample[kReinsArcPieces + 1];
	float along[kReinsArcPieces + 1];
	along[0] = 0.0f;
	sample[0] = from;
	for (int k = 1; k <= kReinsArcPieces; ++k) {
		sample[k] = SagPoint(from, chord, sag, static_cast<float>(k) / kReinsArcPieces);
		along[k] = along[k - 1] + Length(sample[k] - sample[k - 1]);
	}
	int k = 0;
	for (int i = 0; i < kReinsStrapBones; ++i) {
		const float want = along[kReinsArcPieces] * static_cast<float>(i) / (kReinsStrapBones - 1);
		while (k < kReinsArcPieces - 1 && along[k + 1] < want) {
			++k;
		}
		const float piece = along[k + 1] - along[k];
		const float f = piece > 1.0e-6f ? (want - along[k]) / piece : 0.0f;
		point[i] = sample[k] + (sample[k + 1] - sample[k]) * (f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f);
	}
}

// A point inside the capsule moved out to its surface (plus the clearance),
// square to the strap's run where it can (`run`, a unit vector): a strap
// across the neck goes over it, one along it stays at its side - not every
// point pushed to the side it was nearest, where they would pile up. `out`
// the way out of the capsule where it ends. Whether it was moved.
inline bool LiftOut(NiPoint3& p, const ReinsCapsule& c, const NiPoint3& run, NiPoint3& out) {
	const NiPoint3 ab = c.b - c.a;
	const float ab2 = Dot(ab, ab);
	float t = ab2 > 1.0e-6f ? Dot(p - c.a, ab) / ab2 : 0.0f;
	t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
	const NiPoint3 axis = c.a + ab * t;
	const NiPoint3 away = p - axis;
	const float need = c.radius + kReinsClearance;
	if (Dot(away, away) >= need * need) {
		return false;
	}
	const NiPoint3 radial = Unit(away, kUp);
	const NiPoint3 upSquare = kUp - run * Dot(kUp, run);
	const NiPoint3 way = Unit(radial - run * Dot(radial, run), Unit(upSquare, radial));
	// Along `way` to where it leaves: round the axis in the middle, a ball at the ends.
	const NiPoint3 axisWay = t > 0.0f && t < 1.0f ? ab * (1.0f / math::Sqrt(ab2)) : NiPoint3{0.0f, 0.0f, 0.0f};
	const NiPoint3 wayAcross = way - axisWay * Dot(way, axisWay);
	const float a = Dot(wayAcross, wayAcross);
	const float b = Dot(away, wayAcross);
	const float rest = Dot(away, away) - need * need;
	if (a < 1.0e-6f) {
		p = axis + radial * need;
	} else {
		p = p + way * ((-b + math::Sqrt(b * b - a * rest)) / a);
	}
	const NiPoint3 after = p - c.a;
	float t2 = ab2 > 1.0e-6f ? Dot(after, ab) / ab2 : 0.0f;
	t2 = t2 < 0.0f ? 0.0f : t2 > 1.0f ? 1.0f : t2;
	out = Unit(p - (c.a + ab * t2), radial);
	return true;
}

}  // namespace reins_drawn_detail

// A point given in a bone's frame, in the world: `world = pos + rot * (scale * local)`.
inline NiPoint3 ReinsOnBone(const NiTransform& bone, const NiPoint3& local) {
	return bone.pos + bone.rot * (local * (bone.scale > 0.0f ? bone.scale : 1.0f));
}

// The capsules in the world from the horse's bones (their world transforms,
// in ReinsHorseBone's order), each radius times the head's scale (the horse's
// size). Answers how many were made: all, or none when a bone is missing.
inline int ReinsCapsulesFrom(const NiTransform* const* bones, ReinsCapsule* out) {
	for (int i = 0; i < kReinsHorseBones; ++i) {
		if (bones[i] == nullptr) {
			return 0;
		}
	}
	const float size = bones[kReinsHead]->scale > 0.0f ? bones[kReinsHead]->scale : 1.0f;
	for (int i = 0; i < kReinsCapsules; ++i) {
		const ReinsCapsuleSpec& c = ReinsCapsuleOf(i);
		out[i].a = ReinsOnBone(*bones[c.boneA], c.a);
		out[i].b = ReinsOnBone(*bones[c.boneB], c.b);
		out[i].radius = c.radius * size;
	}
	return kReinsCapsules;
}

// One strap this frame: from its ring to its end, both in the world.
struct ReinsStrapIn {
	NiPoint3 from{0.0f, 0.0f, 0.0f};   // the bit's ring
	NiPoint3 to{0.0f, 0.0f, 0.0f};     // the hand's palm, or the rest at the saddle's front
	float length = 0.0f;               // units
	float tension = 0.0f;              // share of the natural sag taken up
	bool lying = false;                // no hand on it: laid straight onto the horse, never hanging
	NiPoint3 right{1.0f, 0.0f, 0.0f};  // the horse's right, for a frame where up gives none
};

struct ReinsStrap {
	NiPoint3 point[kReinsStrapBones];
	NiMatrix33 frame[kReinsStrapBones];  // columns: along the strap, across it, through it (its face)
	float span = 0.0f;  // units from the ring to the end
	float sag = 0.0f;   // units the middle hangs under the chord
	bool taut = false;  // straight: as long as the strap or longer, or lying
	int lifted = 0;     // bones laid onto the neck or the head
};

// The bones' frames: along the strap from each bone's neighbours; the face up
// where it hangs, out of the horse where it was laid onto it.
inline void FrameReinsStrap(ReinsStrap& s, const NiPoint3* faceHint, const NiPoint3& right) {
	namespace rd = reins_drawn_detail;
	const NiPoint3 whole = rd::Unit(s.point[kReinsStrapBones - 1] - s.point[0], NiPoint3{0.0f, 1.0f, 0.0f});
	NiPoint3 lastFace = rd::kUp;
	for (int i = 0; i < kReinsStrapBones; ++i) {
		const NiPoint3& before = s.point[i > 0 ? i - 1 : 0];
		const NiPoint3& after = s.point[i < kReinsStrapBones - 1 ? i + 1 : kReinsStrapBones - 1];
		const NiPoint3 along = rd::Unit(after - before, whole);
		// The hint square to the strap; where it runs along the strap, the last
		// bone's face; failing that, square to the horse's right.
		const NiPoint3 kept = rd::Unit(lastFace - along * rd::Dot(lastFace, along), rd::Unit(rd::Cross(along, right), rd::kUp));
		const NiPoint3 face = rd::Unit(faceHint[i] - along * rd::Dot(faceHint[i], along), kept);
		const NiPoint3 across = rd::Cross(face, along);
		lastFace = face;
		NiMatrix33& m = s.frame[i];
		m.data[0][0] = along.x;
		m.data[1][0] = along.y;
		m.data[2][0] = along.z;
		m.data[0][1] = across.x;
		m.data[1][1] = across.y;
		m.data[2][1] = across.z;
		m.data[0][2] = face.x;
		m.data[1][2] = face.y;
		m.data[2][2] = face.z;
	}
}

// The strap's bones this frame. False, and nothing written, when a place or
// the length is no number.
inline bool ShapeReinsStrap(const ReinsStrapIn& in, const ReinsCapsule* capsules, int capsuleCount, ReinsStrap& s) {
	namespace rd = reins_drawn_detail;
	if (!rd::Place(in.from) || !rd::Place(in.to) || !rd::Number(in.length) || !(in.length > 0.0f)) {
		return false;
	}
	const NiPoint3 chord = in.to - in.from;
	s.span = rd::Length(chord);
	const float tension = rd::Number(in.tension) && in.tension > 0.0f ? in.tension : 0.0f;
	s.taut = in.lying || s.span >= in.length || tension >= 1.0f;
	s.sag = s.taut ? 0.0f : rd::SolveSag(chord, in.length) * (1.0f - tension);
	if (s.taut) {
		for (int i = 0; i < kReinsStrapBones; ++i) {
			s.point[i] = in.from + chord * (static_cast<float>(i) / (kReinsStrapBones - 1));
		}
	} else {
		rd::PlaceAlongSag(in.from, chord, s.sag, s.point);
	}
	NiPoint3 face[kReinsStrapBones];
	bool laid[kReinsStrapBones] = {};
	for (int i = 0; i < kReinsStrapBones; ++i) {
		face[i] = rd::kUp;
	}
	// The two ends stay: the ring and the hand. Twice over, for a point one
	// capsule pushes into the next where they meet.
	const NiPoint3 run = rd::Unit(chord, NiPoint3{0.0f, 0.0f, 0.0f});
	for (int pass = 0; pass < 2; ++pass) {
		for (int i = 1; i < kReinsStrapBones - 1; ++i) {
			for (int c = 0; capsules != nullptr && c < capsuleCount; ++c) {
				NiPoint3 out{0.0f, 0.0f, 0.0f};
				if (rd::LiftOut(s.point[i], capsules[c], run, out)) {
					face[i] = out;
					laid[i] = true;
				}
			}
		}
	}
	s.lifted = 0;
	for (int i = 0; i < kReinsStrapBones; ++i) {
		s.lifted += laid[i] ? 1 : 0;
	}
	FrameReinsStrap(s, face, in.right);
	return true;
}

// Which end each strap runs to. Strap 0 is the horse's right ring's, strap 1
// its left's. Hand roles as the reins have them (vr/Reins.h: 0 the right
// role's, 1 the left's); with the roles swapped the right role is the left
// hand, so the right ring's strap goes to the left role's hand - the one on
// the right.
enum class ReinsStrapEnd : UInt8 { Lying, Role0, Role1 };

struct ReinsStrapEnds {
	ReinsStrapEnd end[2] = {ReinsStrapEnd::Lying, ReinsStrapEnd::Lying};
	bool oneHand = false;  // one hand holds both
};

// `holds`: the reins' hand holds a rein; `drawn`: its hand was drawn (pinned)
// this frame, so its palm is known.
inline ReinsStrapEnds ReinsStrapEndsFor(const bool holds[2], const bool drawn[2], bool rolesSwapped) {
	ReinsStrapEnds e;
	const bool role[2] = {holds[0] && drawn[0], holds[1] && drawn[1]};
	const ReinsStrapEnd rightHand = rolesSwapped ? ReinsStrapEnd::Role1 : ReinsStrapEnd::Role0;
	const ReinsStrapEnd leftHand = rolesSwapped ? ReinsStrapEnd::Role0 : ReinsStrapEnd::Role1;
	if (role[0] && role[1]) {
		e.end[0] = rightHand;
		e.end[1] = leftHand;
	} else if (role[0] || role[1]) {
		const ReinsStrapEnd only = role[0] ? ReinsStrapEnd::Role0 : ReinsStrapEnd::Role1;
		e.end[0] = only;
		e.end[1] = only;
		e.oneHand = true;
	}
	return e;
}

inline const char* ReinsStrapEndName(ReinsStrapEnd end, bool rolesSwapped) {
	if (end == ReinsStrapEnd::Lying) {
		return "the saddle's front (lying on the neck)";
	}
	return (end == ReinsStrapEnd::Role0) != rolesSwapped ? "the right hand" : "the left hand";
}

// Where the reins are, in the words the log gives a scenario to expect.
inline const char* ReinsHeldName(const ReinsStrapEnds& ends, bool rolesSwapped) {
	if (ends.end[0] == ReinsStrapEnd::Lying) {
		return "the reins lying on the neck";
	}
	if (!ends.oneHand) {
		return "the reins in both hands";
	}
	return (ends.end[0] == ReinsStrapEnd::Role0) != rolesSwapped ? "both reins in the right hand"
	                                                             : "both reins in the left hand";
}

// A strap's end at a hand's palm: in its middle, or - one hand holding both -
// a little to the strap's own side of it.
inline NiPoint3 ReinsHandEnd(const NiPoint3& palm, const NiPoint3& horseRight, bool rightStrap, bool oneHand) {
	return oneHand ? palm + horseRight * (rightStrap ? kReinsOneHandSpread : -kReinsOneHandSpread) : palm;
}

// [Hands] ReinsLength in units: the metres clamped, the default for no number.
inline float ReinsLengthUnits(float metres, float unitsPerMetre) {
	const float m = metres == metres ? (metres < kReinsLengthLeast   ? kReinsLengthLeast
	                                    : metres > kReinsLengthMost ? kReinsLengthMost
	                                                                : metres)
	                                 : kReinsLengthDefault;
	return m * (unitsPerMetre > 1.0f ? unitsPerMetre : 69.99125f);
}

// What the straps do this frame, from what hangs now and what is wanted.
// Drawn while the reins ride (Full VR, on a horse, [Hands] Reins on); a new
// horse model under the rider (a load, another horse) takes them off and
// hangs new ones; a model that would not hang is tried again only on another
// horse model.
enum class ReinsDrawnAct : UInt8 { Nothing, Hang, Place, Drop, DropAndHang };

struct ReinsDrawnHeld {
	UInt32 root = 0;        // the horse model the straps hang on, 0 for none
	UInt32 failedRoot = 0;  // the horse model they would not hang on
};

inline ReinsDrawnAct ReinsDrawnActFor(const ReinsDrawnHeld& held, bool enabled, bool riding, UInt32 root) {
	const bool wanted = enabled && riding && root != 0;
	if (held.root != 0) {
		return !wanted ? ReinsDrawnAct::Drop : root != held.root ? ReinsDrawnAct::DropAndHang : ReinsDrawnAct::Place;
	}
	return wanted && root != held.failedRoot ? ReinsDrawnAct::Hang : ReinsDrawnAct::Nothing;
}

// Why the straps were taken off, for the log.
inline const char* ReinsDropReason(bool enabled, bool riding, UInt32 root, UInt32 heldRoot) {
	return !enabled ? "the reins switched off ([Hands] Reins=0)"
	       : !riding || root == 0 ? "off the horse (or the hands' Full VR not running)"
	       : root != heldRoot     ? "the horse's model is a new one (a load, or another horse)"
	                              : "kept";
}

// Once a second while drawn: whether this frame logs the straps.
inline bool ReinsDrawnSecondDue(float& sinceLine, float dt) {
	sinceLine += dt > 0.0f && dt < 1.0f ? dt : 0.0f;
	if (sinceLine < 1.0f) {
		return false;
	}
	sinceLine = 0.0f;
	return true;
}

}  // namespace obvr::vr
