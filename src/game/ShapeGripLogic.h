#pragma once

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::game {

// A small held thing takes the grip its shape asks for (Nadi, 2026-12-17:
// "Jeder Gegenstand bekäme dann die optimale end Griffposition ... so wie bei
// hl alyx"; docs/holding-objects-spec.md, part 5, stage 1).
//
// Half-Life: Alyx has a hand pose made by hand for every item. Oblivion has
// thousands, so the grip is worked out from the item's own model, once, when
// the hold begins:
// - the model's vertices give its main axes and its size along each
//   (ShapeMoments, PrincipalAxes, ShapeExtent, ObjectShapeOf);
// - the size picks the kind of grip (ClassifyGrip): a pinch between thumb and
//   fingers for keys and rings, the hand wrapped round a bottle or a scroll, a
//   cupped hand round an apple, a flat hand under a book;
// - the kind gives where the thing sits in the hand and which way it turns
//   (FitGrip), and how far each finger closes (FitCurls).
// The thing turns only as far as the grip needs: of the two ways a bottle can
// lie across the palm, the one nearer how it lay when taken; an apple or a
// key keeps the turn it had (the rule of 2026-09-26, an object stays as it
// lay, kept wherever the shape leaves a choice).
//
// The hand bone's frame (the Bip01 hand, either hand): +x runs along the
// fingers from the wrist, +y is the palm's side - the side the fingers curl to
// (handtohandidle.kf) and the Torch node sits on (vr/Yield.h) - and the
// fingers curl about +z, so a handle held in the fist lies along z
// (game/HandGrip.h, CurledAboutZ).
//
// Pure, covered by shape_grip_test.

// ---------------------------------------------------------------- the shape

// The vertices' sums, in the model's own space. Doubles: a few thousand
// vertices a few dozen units out keep their second moments exact enough.
struct ShapeMoments {
	UInt32 count = 0;
	double sum[3] = {0.0, 0.0, 0.0};
	double outer[3][3] = {{0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
};

inline void AddVertex(ShapeMoments& m, const NiPoint3& v) {
	const double p[3] = {v.x, v.y, v.z};
	++m.count;
	for (int r = 0; r < 3; ++r) {
		m.sum[r] += p[r];
		for (int c = 0; c < 3; ++c) {
			m.outer[r][c] += p[r] * p[c];
		}
	}
}

// The main axes: the eigenvectors of the vertices' covariance, by Jacobi
// rotations. Unit vectors, at right angles, a right-handed set; in no
// particular order (ObjectShapeOf sorts them by the model's size).
struct ShapeAxes {
	NiPoint3 mean{0.0f, 0.0f, 0.0f};
	NiPoint3 axis[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
};

inline bool PrincipalAxes(const ShapeMoments& m, ShapeAxes& out) {
	if (m.count < 4) {
		return false;
	}
	const double n = static_cast<double>(m.count);
	const double mean[3] = {m.sum[0] / n, m.sum[1] / n, m.sum[2] / n};
	double a[3][3];
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			a[r][c] = m.outer[r][c] / n - mean[r] * mean[c];
		}
	}
	double v[3][3] = {{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}};
	for (int sweep = 0; sweep < 32; ++sweep) {
		const double off = a[0][1] * a[0][1] + a[0][2] * a[0][2] + a[1][2] * a[1][2];
		const double diag = a[0][0] * a[0][0] + a[1][1] * a[1][1] + a[2][2] * a[2][2];
		if (off <= 1e-18 * (diag > 1e-30 ? diag : 1e-30)) {
			break;
		}
		for (int p = 0; p < 2; ++p) {
			for (int q = p + 1; q < 3; ++q) {
				if (a[p][q] == 0.0) {
					continue;
				}
				const double theta = (a[q][q] - a[p][p]) / (2.0 * a[p][q]);
				const double t = (theta >= 0.0 ? 1.0 : -1.0) /
				                 ((theta >= 0.0 ? theta : -theta) + sqrt(theta * theta + 1.0));
				const double c = 1.0 / sqrt(t * t + 1.0);
				const double s = t * c;
				for (int k = 0; k < 3; ++k) {
					const double akp = a[k][p];
					const double akq = a[k][q];
					a[k][p] = c * akp - s * akq;
					a[k][q] = s * akp + c * akq;
				}
				for (int k = 0; k < 3; ++k) {
					const double apk = a[p][k];
					const double aqk = a[q][k];
					a[p][k] = c * apk - s * aqk;
					a[q][k] = s * apk + c * aqk;
				}
				for (int k = 0; k < 3; ++k) {
					const double vkp = v[k][p];
					const double vkq = v[k][q];
					v[k][p] = c * vkp - s * vkq;
					v[k][q] = s * vkp + c * vkq;
				}
			}
		}
	}
	out.mean = NiPoint3{static_cast<float>(mean[0]), static_cast<float>(mean[1]), static_cast<float>(mean[2])};
	for (int i = 0; i < 3; ++i) {
		out.axis[i] = NiPoint3{static_cast<float>(v[0][i]), static_cast<float>(v[1][i]), static_cast<float>(v[2][i])};
	}
	return true;
}

// How far the vertices reach along each axis, from the mean.
struct ShapeExtent {
	UInt32 count = 0;
	float low[3] = {0.0f, 0.0f, 0.0f};
	float high[3] = {0.0f, 0.0f, 0.0f};
};

inline float GripDot(const NiPoint3& a, const NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline NiPoint3 GripCross(const NiPoint3& a, const NiPoint3& b) {
	return NiPoint3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline void AddExtent(ShapeExtent& e, const ShapeAxes& axes, const NiPoint3& v) {
	const NiPoint3 d = v - axes.mean;
	for (int i = 0; i < 3; ++i) {
		const float t = GripDot(d, axes.axis[i]);
		if (e.count == 0 || t < e.low[i]) {
			e.low[i] = t;
		}
		if (e.count == 0 || t > e.high[i]) {
			e.high[i] = t;
		}
	}
	++e.count;
}

// The shape a grip is chosen by, in the model's own space (unscaled units):
// the middle of the box round it, its axes longest first, its full size along
// each.
struct ObjectShape {
	NiPoint3 centre{0.0f, 0.0f, 0.0f};
	NiPoint3 axis[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
	float size[3] = {0.0f, 0.0f, 0.0f};
};

inline bool ObjectShapeOf(const ShapeAxes& axes, const ShapeExtent& e, ObjectShape& out) {
	if (e.count == 0) {
		return false;
	}
	int order[3] = {0, 1, 2};
	float size[3];
	NiPoint3 centre = axes.mean;
	for (int i = 0; i < 3; ++i) {
		size[i] = e.high[i] - e.low[i];
		centre = centre + axes.axis[i] * (0.5f * (e.low[i] + e.high[i]));
	}
	for (int i = 0; i < 2; ++i) {
		for (int j = i + 1; j < 3; ++j) {
			if (size[order[j]] > size[order[i]]) {
				const int t = order[i];
				order[i] = order[j];
				order[j] = t;
			}
		}
	}
	out.centre = centre;
	for (int i = 0; i < 3; ++i) {
		out.axis[i] = axes.axis[order[i]];
		out.size[i] = size[order[i]];
	}
	return out.size[0] > 0.0f;
}

// ---------------------------------------------------------------- the grip

enum class GripKind : UInt8 {
	Pinch,  // between thumb and fingers: a key, a ring, a coin, a lockpick
	Wrap,   // the hand round a long thing: a bottle, a scroll, a bone
	Round,  // cupped round it: an apple, a gem, a round potion
	Flat,   // flat in the palm, the thumb over it: a book, a plate
};

inline const char* GripKindWords(GripKind kind) {
	switch (kind) {
	case GripKind::Pinch:
		return "a pinch";
	case GripKind::Wrap:
		return "wrapped round its length";
	case GripKind::Flat:
		return "flat in the palm";
	case GripKind::Round:
	default:
		return "cupped round it";
	}
}

// The sizes the kinds are told apart by, centimetres (derived from the
// vanilla items' sizes, not yet seen in the headset - tune here).
constexpr float kPinchLongestCm = 4.5f;   // anything this short is pinched
// The vanilla lockpick (0000000A) reads 20.4 x 1.6 x 1.4 cm (shape-grip-lockpick,
// 2026-12-17): thin things up to a hand and a half long are pinched too.
constexpr float kPinchThinCm = 2.0f;      // or this thin and ...
constexpr float kPinchThinLongestCm = 22.0f;  // ... no longer than this (a key, a lockpick)
constexpr float kFlatShare = 0.4f;        // the thinnest side under this share of the middle one ...
constexpr float kFlatMiddleCm = 5.0f;     // ... and the middle one at least this: flat
constexpr float kWrapShare = 1.5f;        // the longest side this many times the middle one: long

// Sizes in game units, longest first; `perMetre` game units a metre.
inline GripKind ClassifyGrip(const float size[3], float perMetre) {
	const float cm = perMetre > 0.0f ? 100.0f / perMetre : 100.0f / 70.0f;
	const float longest = size[0] * cm;
	const float middle = size[1] * cm;
	const float thinnest = size[2] * cm;
	if (longest <= kPinchLongestCm || (middle <= kPinchThinCm && longest <= kPinchThinLongestCm)) {
		return GripKind::Pinch;
	}
	if (thinnest <= kFlatShare * middle && middle >= kFlatMiddleCm) {
		return GripKind::Flat;
	}
	if (longest >= kWrapShare * middle) {
		return GripKind::Wrap;
	}
	return GripKind::Round;
}

// How far each finger closes, thumb to little finger: 0 the game's open hand,
// 1 its fist (game/HandGrip.h, TrackedLinkRotation). Round a thing the hand
// closes the more the thinner it is: a fist round a 1.5 cm rod, nearly open
// under something 15 cm across.
constexpr float kCurlFistCm = 1.5f;
constexpr float kCurlOpenCm = 15.0f;
constexpr float kCurlLeast = 0.1f;
constexpr float kCurlMost = 0.95f;

inline float WrapCurl(float acrossCm) {
	float t = 1.0f - (acrossCm - kCurlFistCm) / (kCurlOpenCm - kCurlFistCm);
	t = t < kCurlLeast ? kCurlLeast : (t > kCurlMost ? kCurlMost : t);
	return t;
}

struct FitCurls {
	float curl[5] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
};

inline FitCurls CurlsForGrip(GripKind kind, float acrossCm) {
	FitCurls c;
	switch (kind) {
	case GripKind::Pinch: {
		// Thumb and index meet at their tips; the other three tucked in.
		const float pinch[5] = {0.55f, 0.6f, 0.7f, 0.75f, 0.8f};
		for (int i = 0; i < 5; ++i) {
			c.curl[i] = pinch[i];
		}
		break;
	}
	case GripKind::Flat:
		// The fingers flat under it, the thumb over its edge.
		c.curl[0] = 0.55f;
		for (int i = 1; i < 5; ++i) {
			c.curl[i] = 0.2f;
		}
		break;
	case GripKind::Wrap:
	case GripKind::Round:
	default: {
		const float f = WrapCurl(acrossCm);
		c.curl[0] = 0.8f * f;
		for (int i = 1; i < 5; ++i) {
			c.curl[i] = f;
		}
		break;
	}
	}
	return c;
}

// Where a thing sits against the hand bone, metres (derived from the Bip01
// hand's size, not yet seen in the headset - tune here): the palm's skin this
// far out from the bone's line, on its palm side; a pinched thing this far
// past the palm along the fingers and this far out to the palm's side.
constexpr float kPalmSkinMetres = 0.015f;
constexpr float kPinchAlongMetres = 0.045f;
constexpr float kPinchOutMetres = 0.025f;
// Half a hand's width: a wrapped hand stays this far inside the thing's ends.
constexpr float kHalfHandMetres = 0.04f;

// The held thing in the hand bone's frame: its middle, its axes and half its
// size along each, in units of the hand bone's own space (world units over
// the bone's world scale).
struct HeldShapeInHand {
	GripKind kind = GripKind::Round;
	NiPoint3 centre{0.0f, 0.0f, 0.0f};
	NiPoint3 axis[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
	float half[3] = {0.0f, 0.0f, 0.0f};
};

// The fitted grip: the thing's turn against the hand, the point of it held at
// the palm (for HeldObject.h's AttachedPose), the fingers, and for the log how
// far it had to turn.
struct GripFit {
	GripKind kind = GripKind::Round;
	NiMatrix33 relativeRot = NiMatrix33::Identity();
	NiPoint3 pivotLocal{0.0f, 0.0f, 0.0f};
	FitCurls curls;
	float acrossCm = 0.0f;
	float turnRadians = 0.0f;
	// The thing as it sits in the hand, for the fingers to close on it
	// (FingerTouchLogic.h): its middle from the palm, its axes and half its
	// size, all in the hand bone's frame, world units.
	NiPoint3 centreFromPalm{0.0f, 0.0f, 0.0f};
	NiPoint3 axisInHand[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
	float halfInHand[3] = {0.0f, 0.0f, 0.0f};
};

// A turn by `angle` radians about the unit axis k (Rodrigues).
inline NiMatrix33 GripTurnAbout(const NiPoint3& k, float angle) {
	const float c = math::Cos(angle);
	const float s = math::Sin(angle);
	const float t = 1.0f - c;
	NiMatrix33 m{};
	m.data[0][0] = c + k.x * k.x * t;
	m.data[0][1] = k.x * k.y * t - k.z * s;
	m.data[0][2] = k.x * k.z * t + k.y * s;
	m.data[1][0] = k.y * k.x * t + k.z * s;
	m.data[1][1] = c + k.y * k.y * t;
	m.data[1][2] = k.y * k.z * t - k.x * s;
	m.data[2][0] = k.z * k.x * t - k.y * s;
	m.data[2][1] = k.z * k.y * t + k.x * s;
	m.data[2][2] = c + k.z * k.z * t;
	return m;
}

// The angle (radians, 0..pi) a rotation turns by.
inline float GripTurnAngle(const NiMatrix33& r) {
	const float x = r.data[2][1] - r.data[1][2];
	const float y = r.data[0][2] - r.data[2][0];
	const float z = r.data[1][0] - r.data[0][1];
	return math::Atan2(math::Sqrt(x * x + y * y + z * z), r.data[0][0] + r.data[1][1] + r.data[2][2] - 1.0f);
}

// The shortest turn that takes the unit vector `from` onto the unit vector
// `to` (both in one frame). For vectors already opposite (never asked here:
// the caller flips first) a half turn about any axis at right angles.
inline NiMatrix33 TurnOnto(const NiPoint3& from, const NiPoint3& to) {
	const NiPoint3 axis = GripCross(from, to);
	const float sine = math::Sqrt(axis.LengthSquared());
	const float cosine = GripDot(from, to);
	if (!(sine > 1e-6f)) {
		if (cosine > 0.0f) {
			return NiMatrix33::Identity();
		}
		const NiPoint3 other = (from.x > 0.9f || from.x < -0.9f) ? NiPoint3{0.0f, 1.0f, 0.0f} : NiPoint3{1.0f, 0.0f, 0.0f};
		NiPoint3 k = GripCross(from, other);
		const float kl = math::Sqrt(k.LengthSquared());
		k = k * (1.0f / kl);
		return GripTurnAbout(k, math::kPi);
	}
	const NiPoint3 k = axis * (1.0f / sine);
	return GripTurnAbout(k, math::Atan2(sine, cosine));
}

// The grip for `shape` (the model's own space), held in a hand that it lies
// against now as `relativeNow` (the hand's inverse times its turn - what
// HeldObject.h's CaptureAttachment takes), touched at `touchedLocal` (its own
// space, unscaled) when `haveTouched`. `scale` is the thing's world scale.
inline GripFit FitGrip(const ObjectShape& shape, const NiMatrix33& relativeNow, bool haveTouched,
                       const NiPoint3& touchedLocal, float scale, float perMetre) {
	GripFit fit;
	const float s = scale > 0.0f ? scale : 1.0f;
	const float unitsPerMetre = perMetre > 0.0f ? perMetre : 70.0f;
	const float cm = 100.0f / unitsPerMetre;
	const float size[3] = {shape.size[0] * s, shape.size[1] * s, shape.size[2] * s};
	fit.kind = ClassifyGrip(size, unitsPerMetre);
	fit.relativeRot = relativeNow;
	NiPoint3 heldLocal = shape.centre;
	NiPoint3 offset{0.0f, 0.0f, 0.0f};  // where heldLocal goes: the palm plus this, in the hand's frame
	const float skin = kPalmSkinMetres * unitsPerMetre;
	switch (fit.kind) {
	case GripKind::Pinch:
		fit.acrossCm = size[2] * cm;
		offset = NiPoint3{kPinchAlongMetres * unitsPerMetre, kPinchOutMetres * unitsPerMetre, 0.0f};
		break;
	case GripKind::Flat: {
		// Its thinnest side against the palm: that axis onto the hand's y, the
		// nearer way.
		fit.acrossCm = size[2] * cm;
		NiPoint3 normal = relativeNow * shape.axis[2];
		const NiPoint3 palmSide{0.0f, 1.0f, 0.0f};
		normal = GripDot(normal, palmSide) < 0.0f ? normal * -1.0f : normal;
		const NiMatrix33 turn = TurnOnto(normal, palmSide);
		fit.relativeRot = turn * relativeNow;
		offset = NiPoint3{0.0f, skin + 0.5f * size[2], 0.0f};
		break;
	}
	case GripKind::Wrap: {
		// Its length across the palm, along the hand's z, the nearer way; held
		// where it was touched along it, the hand kept inside its ends.
		fit.acrossCm = 0.5f * (size[1] + size[2]) * cm;
		NiPoint3 length = relativeNow * shape.axis[0];
		const NiPoint3 across{0.0f, 0.0f, 1.0f};
		length = GripDot(length, across) < 0.0f ? length * -1.0f : length;
		const NiMatrix33 turn = TurnOnto(length, across);
		fit.relativeRot = turn * relativeNow;
		float along = haveTouched ? GripDot(touchedLocal - shape.centre, shape.axis[0]) : 0.0f;
		float room = 0.5f * shape.size[0] - kHalfHandMetres * unitsPerMetre / s;
		room = room > 0.0f ? room : 0.0f;
		along = along > room ? room : (along < -room ? -room : along);
		heldLocal = shape.centre + shape.axis[0] * along;
		offset = NiPoint3{0.0f, skin + 0.25f * (size[1] + size[2]), 0.0f};
		break;
	}
	case GripKind::Round:
	default:
		fit.acrossCm = size[1] * cm;
		offset = NiPoint3{0.0f, skin + 0.5f * size[1], 0.0f};
		break;
	}
	fit.curls = CurlsForGrip(fit.kind, fit.acrossCm);
	fit.turnRadians = GripTurnAngle(InverseMatrix(relativeNow) * fit.relativeRot);
	// AttachedPose puts pivotLocal on the palm: so that heldLocal lands at the
	// palm plus `offset`, the pivot is heldLocal less the offset, taken back
	// into the thing's own (unscaled) space.
	fit.pivotLocal = heldLocal - (InverseMatrix(fit.relativeRot) * offset) * (1.0f / s);
	fit.centreFromPalm = offset + fit.relativeRot * ((shape.centre - heldLocal) * s);
	for (int k = 0; k < 3; ++k) {
		fit.axisInHand[k] = fit.relativeRot * shape.axis[k];
		fit.halfInHand[k] = 0.5f * size[k];
	}
	return fit;
}

// The fingers on the way in: from a loose hand, as the thing floats in
// (`floated`, 0 to 1), to the grip's own curls.
constexpr float kCurlLoose = 0.15f;

inline FitCurls CurlsOnTheWay(const FitCurls& target, float floated) {
	const float t = floated < 0.0f ? 0.0f : (floated > 1.0f ? 1.0f : floated);
	FitCurls c;
	for (int i = 0; i < 5; ++i) {
		c.curl[i] = kCurlLoose + (target.curl[i] - kCurlLoose) * t;
	}
	return c;
}

// Whether a new hold is fitted: the setting on, the thing placed in the hand,
// small (HeldObject.h, IsSmallHeldObject), not a weapon or torch turning to
// its own grip (PullTurnLogic.h), and its shape read.
inline bool FitsGrip(bool enabled, bool attached, bool isSmall, bool turnsToGrip, bool shapeRead) {
	return enabled && attached && isSmall && !turnsToGrip && shapeRead;
}

}  // namespace obvr::game
