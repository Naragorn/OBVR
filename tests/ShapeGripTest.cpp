// Checks the grip a small held thing takes from its shape (game/ShapeGripLogic.h):
// the shape read from the vertices, the kind of grip each size gets, the
// fingers, the turn into the hand and where the thing lands against the palm.

#include <cmath>
#include <cstdio>
#include <cstring>

#include "game/ShapeGripLogic.h"
#include "game/HeldObject.h"
#include "game/PullTurnLogic.h"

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

bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

bool NearP(const NiPoint3& a, const NiPoint3& b, float eps = 1e-3f) {
	return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps);
}

// Parallel or opposite.
bool SameLine(const NiPoint3& a, const NiPoint3& b, float eps = 1e-3f) {
	return NearP(a, b, eps) || NearP(a, b * -1.0f, eps);
}

bool NearM(const NiMatrix33& a, const NiMatrix33& b, float eps = 1e-3f) {
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			if (!Near(a.data[r][c], b.data[r][c], eps)) {
				return false;
			}
		}
	}
	return true;
}

constexpr float kPerMetre = 70.0f;
float Cm(float cm) { return cm * kPerMetre / 100.0f; }

// A box's corners and the middles of its faces and edges, sizes in units,
// turned by `rot` and moved by `at`: the shape read back from those.
ObjectShape ShapeOfBox(float sx, float sy, float sz, const NiMatrix33& rot, const NiPoint3& at) {
	NiPoint3 points[27];
	int n = 0;
	for (int i = -1; i <= 1; ++i) {
		for (int j = -1; j <= 1; ++j) {
			for (int k = -1; k <= 1; ++k) {
				points[n++] = at + rot * NiPoint3{0.5f * sx * i, 0.5f * sy * j, 0.5f * sz * k};
			}
		}
	}
	ShapeMoments m;
	for (int i = 0; i < n; ++i) {
		AddVertex(m, points[i]);
	}
	ShapeAxes axes;
	ObjectShape shape;
	if (!PrincipalAxes(m, axes)) {
		return shape;
	}
	ShapeExtent e;
	for (int i = 0; i < n; ++i) {
		AddExtent(e, axes, points[i]);
	}
	ObjectShapeOf(axes, e, shape);
	return shape;
}

void TestShape() {
	std::printf("The shape read from the vertices\n");
	const NiMatrix33 turn = AxisAngleRotation(0.26726f, 0.53452f, 0.80178f, 0.9f);
	const NiPoint3 at{3.0f, -2.0f, 5.0f};
	const ObjectShape s = ShapeOfBox(10.0f, 2.0f, 4.0f, turn, at);
	Check(Near(s.size[0], 10.0f) && Near(s.size[1], 4.0f) && Near(s.size[2], 2.0f), "sizes longest first: 10, 4, 2");
	Check(NearP(s.centre, at), "the middle where the box is");
	Check(SameLine(s.axis[0], turn * NiPoint3{1.0f, 0.0f, 0.0f}), "the longest axis along the box's x");
	Check(SameLine(s.axis[1], turn * NiPoint3{0.0f, 0.0f, 1.0f}), "the middle axis along its z");
	Check(SameLine(s.axis[2], turn * NiPoint3{0.0f, 1.0f, 0.0f}), "the thinnest along its y");
	Check(Near(GripDot(s.axis[0], s.axis[1]), 0.0f) && Near(GripDot(s.axis[1], s.axis[2]), 0.0f), "axes at right angles");

	// Already on the frame's own axes: nothing for the rotations to do.
	const ObjectShape plain = ShapeOfBox(2.0f, 6.0f, 3.0f, NiMatrix33::Identity(), NiPoint3{0.0f, 0.0f, 0.0f});
	Check(Near(plain.size[0], 6.0f) && SameLine(plain.axis[0], NiPoint3{0.0f, 1.0f, 0.0f}),
	      "an unturned box: its longest along y");

	ShapeMoments few;
	AddVertex(few, NiPoint3{0.0f, 0.0f, 0.0f});
	AddVertex(few, NiPoint3{1.0f, 0.0f, 0.0f});
	AddVertex(few, NiPoint3{0.0f, 1.0f, 0.0f});
	ShapeAxes axes;
	Check(!PrincipalAxes(few, axes), "three vertices: no shape");
	ObjectShape none;
	Check(!ObjectShapeOf(axes, ShapeExtent{}, none), "no extent: no shape");
}

void TestClassify() {
	std::printf("The kind of grip by size\n");
	struct Case {
		float l, m, s;
		GripKind kind;
		const char* what;
	};
	const Case cases[] = {
		{6.0f, 1.0f, 0.3f, GripKind::Pinch, "a key (6 x 1 x 0.3 cm): pinch"},
		{2.5f, 2.5f, 0.3f, GripKind::Pinch, "a coin: pinch"},
		{4.49f, 4.4f, 4.0f, GripKind::Pinch, "longest just under 4.5 cm: pinch"},
		{4.51f, 4.4f, 4.0f, GripKind::Round, "longest just over 4.5 cm: cupped"},
		{21.99f, 1.99f, 1.0f, GripKind::Pinch, "under 2 cm thin, under 22 cm long: pinch"},
		{21.99f, 2.01f, 1.0f, GripKind::Wrap, "over 2 cm thin, under 22 cm long: wrapped"},
		{22.01f, 1.99f, 1.0f, GripKind::Wrap, "under 2 cm thin, over 22 cm long: wrapped"},
		{20.4f, 1.6f, 1.4f, GripKind::Pinch, "the vanilla lockpick as measured: pinch"},
		{25.0f, 8.0f, 8.0f, GripKind::Wrap, "a bottle: wrapped"},
		{20.0f, 3.0f, 3.0f, GripKind::Wrap, "a scroll: wrapped"},
		{8.0f, 8.0f, 7.5f, GripKind::Round, "an apple: cupped"},
		{12.0f, 8.1f, 6.0f, GripKind::Round, "just under half again as long: cupped"},
		{20.0f, 14.0f, 4.0f, GripKind::Flat, "a book: flat"},
		{8.0f, 5.01f, 2.0f, GripKind::Flat, "thinnest just under 0.4 of a 5 cm middle: flat"},
		{8.0f, 4.9f, 1.9f, GripKind::Wrap, "a middle under 5 cm is not flat"},
		{8.0f, 6.0f, 2.5f, GripKind::Round, "thinnest over 0.4 of the middle: not flat"},
	};
	for (const Case& c : cases) {
		const float size[3] = {Cm(c.l), Cm(c.m), Cm(c.s)};
		Check(ClassifyGrip(size, kPerMetre) == c.kind, c.what);
	}
	const float apple[3] = {Cm(8.0f), Cm(8.0f), Cm(7.5f)};
	Check(ClassifyGrip(apple, 0.0f) == GripKind::Round, "no units a metre given: 70 taken");
	Check(std::strcmp(GripKindWords(GripKind::Pinch), "a pinch") == 0 &&
	          std::strcmp(GripKindWords(GripKind::Wrap), "wrapped round its length") == 0 &&
	          std::strcmp(GripKindWords(GripKind::Flat), "flat in the palm") == 0 &&
	          std::strcmp(GripKindWords(GripKind::Round), "cupped round it") == 0 &&
	          std::strcmp(GripKindWords(static_cast<GripKind>(9)), "cupped round it") == 0,
	      "each kind its words");
}

void TestCurls() {
	std::printf("How far the fingers close\n");
	Check(Near(WrapCurl(0.0f), kCurlMost) && Near(WrapCurl(1.5f), kCurlMost), "a thin rod or less: nearly a fist");
	Check(Near(WrapCurl(15.0f), kCurlLeast) && Near(WrapCurl(100.0f), kCurlLeast), "15 cm across or more: nearly open");
	Check(Near(WrapCurl(8.25f), 0.5f), "halfway between: halfway closed");
	Check(WrapCurl(3.0f) > WrapCurl(6.0f), "thinner closes more");

	const FitCurls wrap = CurlsForGrip(GripKind::Wrap, 4.0f);
	Check(Near(wrap.curl[1], WrapCurl(4.0f)) && Near(wrap.curl[4], WrapCurl(4.0f)) &&
	          Near(wrap.curl[0], 0.8f * WrapCurl(4.0f)),
	      "wrapped: the fingers by the size, the thumb a little less");
	const FitCurls round = CurlsForGrip(GripKind::Round, 8.0f);
	Check(Near(round.curl[2], WrapCurl(8.0f)), "cupped: the same rule");
	const FitCurls flat = CurlsForGrip(GripKind::Flat, 3.0f);
	Check(Near(flat.curl[1], 0.2f) && Near(flat.curl[0], 0.55f), "flat: the fingers nearly straight, the thumb over");
	const FitCurls pinch = CurlsForGrip(GripKind::Pinch, 0.3f);
	Check(Near(pinch.curl[0], 0.55f) && Near(pinch.curl[1], 0.6f) && pinch.curl[4] > pinch.curl[1],
	      "pinch: thumb and index meet, the others tucked further");

	const FitCurls loose = CurlsOnTheWay(wrap, 0.0f);
	const FitCurls there = CurlsOnTheWay(wrap, 1.0f);
	const FitCurls half = CurlsOnTheWay(wrap, 0.5f);
	Check(Near(loose.curl[2], kCurlLoose) && Near(there.curl[2], wrap.curl[2]), "on the way: loose, then the grip");
	Check(Near(half.curl[2], 0.5f * (kCurlLoose + wrap.curl[2])), "halfway in: halfway closed");
	Check(Near(CurlsOnTheWay(wrap, -1.0f).curl[2], kCurlLoose) && Near(CurlsOnTheWay(wrap, 2.0f).curl[2], wrap.curl[2]),
	      "outside 0..1: held at the ends");
}

// Where FitGrip's thing lands, as HeldObject.h's AttachedPose puts it, against
// where the grip wants `heldLocal`: the palm plus `offset` in the hand's frame.
bool LandsAt(const GripFit& fit, const NiMatrix33& hand, const NiPoint3& palm, float scale,
             const NiPoint3& heldLocal, const NiPoint3& offset) {
	HeldAttachment a;
	a.relativeRot = fit.relativeRot;
	a.pivotLocal = fit.pivotLocal;
	const HeldPose pose = AttachedPose(hand, palm, a, scale);
	const NiPoint3 held = pose.pos + pose.rot * (heldLocal * scale);
	return NearP(held, palm + hand * offset, 2e-3f);
}

void TestWrap() {
	std::printf("Wrapped: its length across the palm\n");
	// A bottle 25 x 8 x 8 cm, its length along its own x.
	const ObjectShape bottle = ShapeOfBox(Cm(25.0f), Cm(8.0f), Cm(8.0f), NiMatrix33::Identity(), NiPoint3{0.0f, 0.0f, 0.0f});
	const NiMatrix33 hand = AxisAngleRotation(0.0f, 0.6f, 0.8f, 1.1f);
	const NiPoint3 palm{10.0f, 20.0f, 30.0f};
	const float skin = kPalmSkinMetres * kPerMetre;

	// Lying along the hand's x (along the fingers): turned a quarter round.
	GripFit fit = FitGrip(bottle, NiMatrix33::Identity(), false, NiPoint3{0.0f, 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(fit.kind == GripKind::Wrap, "a bottle is wrapped");
	Check(SameLine(fit.relativeRot * bottle.axis[0], NiPoint3{0.0f, 0.0f, 1.0f}), "its length along the hand's z");
	Check(Near(fit.turnRadians, 0.5f * math::kPi, 1e-2f), "a quarter turn");
	const NiPoint3 offset{0.0f, skin + 0.25f * (Cm(8.0f) + Cm(8.0f)), 0.0f};
	Check(LandsAt(fit, hand, palm, 1.0f, bottle.centre, offset), "its middle on the palm's side, its radius out");
	Check(Near(fit.acrossCm, 8.0f, 1e-2f), "8 cm across");

	// Already across the palm the other way round: kept so, no turn.
	const NiMatrix33 across = AxisAngleRotation(0.0f, 1.0f, 0.0f, 0.5f * math::kPi);  // its x onto -z
	fit = FitGrip(bottle, across, false, NiPoint3{0.0f, 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(Near(fit.turnRadians, 0.0f, 1e-3f) && NearM(fit.relativeRot, across), "lying across: not turned, either end");
	// A little off: turned only that little.
	const NiMatrix33 tilted = AxisAngleRotation(1.0f, 0.0f, 0.0f, 0.3f) * across;
	fit = FitGrip(bottle, tilted, false, NiPoint3{0.0f, 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(Near(fit.turnRadians, 0.3f, 1e-2f), "tilted 0.3: turned back 0.3, no more");

	// Held where it was touched along it, the hand kept inside the ends.
	const float room = 0.5f * Cm(25.0f) - kHalfHandMetres * kPerMetre;
	fit = FitGrip(bottle, NiMatrix33::Identity(), true, NiPoint3{Cm(5.0f), Cm(3.0f), 0.0f}, 1.0f, kPerMetre);
	Check(LandsAt(fit, hand, palm, 1.0f, NiPoint3{Cm(5.0f), 0.0f, 0.0f}, offset), "touched 5 cm along: held there");
	fit = FitGrip(bottle, NiMatrix33::Identity(), true, NiPoint3{Cm(-12.0f), 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(LandsAt(fit, hand, palm, 1.0f, NiPoint3{-room, 0.0f, 0.0f}, offset), "touched at the end: held a half hand in");
	fit = FitGrip(bottle, NiMatrix33::Identity(), false, NiPoint3{Cm(-12.0f), 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(LandsAt(fit, hand, palm, 1.0f, bottle.centre, offset), "no touched point: held at the middle");

	// Scaled 1.5: the same, its sizes and the hand's room in the world's units.
	fit = FitGrip(bottle, NiMatrix33::Identity(), true, NiPoint3{Cm(12.0f), 0.0f, 0.0f}, 1.5f, kPerMetre);
	const float roomScaled = 0.5f * Cm(25.0f) - kHalfHandMetres * kPerMetre / 1.5f;
	const NiPoint3 offsetScaled{0.0f, skin + 0.25f * 1.5f * (Cm(8.0f) + Cm(8.0f)), 0.0f};
	Check(LandsAt(fit, hand, palm, 1.5f, NiPoint3{roomScaled, 0.0f, 0.0f}, offsetScaled), "scaled 1.5: the same grip, larger");
	Check(Near(fit.acrossCm, 12.0f, 1e-2f), "scaled 1.5: 12 cm across");

	// Shorter than a hand: no room, held at the middle.
	const ObjectShape stub = ShapeOfBox(Cm(7.0f), Cm(3.0f), Cm(3.0f), NiMatrix33::Identity(), NiPoint3{0.0f, 0.0f, 0.0f});
	fit = FitGrip(stub, NiMatrix33::Identity(), true, NiPoint3{Cm(3.0f), 0.0f, 0.0f}, 1.0f, kPerMetre);
	const NiPoint3 stubOffset{0.0f, skin + 0.25f * (Cm(3.0f) + Cm(3.0f)), 0.0f};
	Check(fit.kind == GripKind::Wrap && LandsAt(fit, hand, palm, 1.0f, stub.centre, stubOffset),
	      "shorter than a hand: at its middle");
}

void TestFlat() {
	std::printf("Flat: its thinnest side on the palm\n");
	const ObjectShape book = ShapeOfBox(Cm(20.0f), Cm(14.0f), Cm(4.0f), NiMatrix33::Identity(), NiPoint3{1.0f, 2.0f, 3.0f});
	const NiMatrix33 hand = AxisAngleRotation(1.0f, 0.0f, 0.0f, 0.4f);
	const NiPoint3 palm{0.0f, 0.0f, 0.0f};
	// Its thin side (its z) along the hand's z: turned onto y.
	GripFit fit = FitGrip(book, NiMatrix33::Identity(), true, NiPoint3{0.0f, 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(fit.kind == GripKind::Flat, "a book is flat");
	Check(SameLine(fit.relativeRot * book.axis[2], NiPoint3{0.0f, 1.0f, 0.0f}), "its thin side on the palm");
	Check(Near(fit.turnRadians, 0.5f * math::kPi, 1e-2f), "a quarter turn");
	const NiPoint3 offset{0.0f, kPalmSkinMetres * kPerMetre + 0.5f * Cm(4.0f), 0.0f};
	Check(LandsAt(fit, hand, palm, 1.0f, book.centre, offset), "its middle half its thickness off the palm");
	// Face down on the palm already: not turned over.
	const NiMatrix33 faceDown = AxisAngleRotation(1.0f, 0.0f, 0.0f, 0.5f * math::kPi);  // its z onto -y
	fit = FitGrip(book, faceDown, true, NiPoint3{0.0f, 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(Near(fit.turnRadians, 0.0f, 1e-3f), "lying flat either face: not turned over");
}

void TestKeptAsLaid() {
	std::printf("Cupped and pinched: kept as it lay\n");
	const NiMatrix33 lay = AxisAngleRotation(0.6f, 0.0f, 0.8f, 0.7f);
	const NiMatrix33 hand = NiMatrix33::Identity();
	const NiPoint3 palm{5.0f, 5.0f, 5.0f};
	const ObjectShape apple = ShapeOfBox(Cm(8.0f), Cm(8.0f), Cm(7.5f), NiMatrix33::Identity(), NiPoint3{0.0f, 0.0f, 0.0f});
	GripFit fit = FitGrip(apple, lay, true, NiPoint3{Cm(4.0f), 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(fit.kind == GripKind::Round && NearM(fit.relativeRot, lay) && Near(fit.turnRadians, 0.0f, 1e-3f),
	      "an apple: cupped, not turned");
	const NiPoint3 cup{0.0f, kPalmSkinMetres * kPerMetre + 0.5f * Cm(8.0f), 0.0f};
	Check(LandsAt(fit, hand, palm, 1.0f, apple.centre, cup), "its middle its radius off the palm, wherever touched");

	const ObjectShape key = ShapeOfBox(Cm(6.0f), Cm(1.0f), Cm(0.3f), NiMatrix33::Identity(), NiPoint3{0.0f, 0.0f, 0.0f});
	fit = FitGrip(key, lay, true, NiPoint3{Cm(3.0f), 0.0f, 0.0f}, 1.0f, kPerMetre);
	Check(fit.kind == GripKind::Pinch && NearM(fit.relativeRot, lay), "a key: pinched, not turned");
	const NiPoint3 pinch{kPinchAlongMetres * kPerMetre, kPinchOutMetres * kPerMetre, 0.0f};
	Check(LandsAt(fit, hand, palm, 1.0f, key.centre, pinch), "its middle between thumb and fingertips");
	Check(Near(fit.curls.curl[1], 0.6f), "a key's fingers: the pinch's");
}

void TestTurnOnto() {
	std::printf("The shortest turn between two directions\n");
	const NiPoint3 x{1.0f, 0.0f, 0.0f};
	const NiPoint3 y{0.0f, 1.0f, 0.0f};
	Check(NearP(TurnOnto(x, y) * x, y), "x onto y");
	Check(NearM(TurnOnto(x, x), NiMatrix33::Identity()), "onto itself: no turn");
	Check(NearP(TurnOnto(x, x * -1.0f) * x, x * -1.0f), "opposite: a half turn");
	Check(NearP(TurnOnto(y, y * -1.0f) * y, y * -1.0f), "opposite, off the x axis: a half turn");
}

void TestFitsGrip() {
	std::printf("Which holds are fitted\n");
	Check(FitsGrip(true, true, true, false, true), "on, in the hand, small, not turning, shape read: fitted");
	Check(!FitsGrip(false, true, true, false, true), "the setting off: not");
	Check(!FitsGrip(true, false, true, false, true), "on the spring: not");
	Check(!FitsGrip(true, true, false, false, true), "not small: not");
	Check(!FitsGrip(true, true, true, true, true), "a weapon or torch turning to its grip: not");
	Check(!FitsGrip(true, true, true, false, false), "its model not read: not, kept as it lay");
}

}  // namespace

int main() {
	TestShape();
	TestClassify();
	TestCurls();
	TestWrap();
	TestFlat();
	TestKeptAsLaid();
	TestTurnOnto();
	TestFitsGrip();
	if (g_failures != 0) {
		std::printf("%d check(s) FAILED\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
