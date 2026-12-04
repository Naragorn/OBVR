// Checks the paperdoll's fit (render/MenuModelFit.h): where the figure in the
// interface manager's own scene has to stand for it to fill the rows the 2D
// layer shows, from the engine's own place for it, the figure's top and
// bottom over its root and the camera's vertical half-angle.

#include <cmath>
#include <cstdio>

#include "render/MenuModelFit.h"

using namespace obvr;
using namespace obvr::render;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float eps = 0.05f) { return std::fabs(a - b) < eps; }

MenuModelFitInput Measured() {
	// finery-paperdoll.txt 2026-10-23 12:22 and 12:34: the holder (and the
	// model's root on it) at 33.3 right, 168.0 ahead and 98.8 below the UI
	// camera, the projection's y scale 4.229 (a half-angle of 13.3 degrees),
	// the woman's figure from 14 units below its root (the feet) to 130
	// above (the drawn sword's tip), read off the picture of 12:34.
	MenuModelFitInput in;
	in.holderFound = true;
	in.modelAttached = true;
	in.figureBottom = -14.0f;
	in.figureTop = 130.0f;
	in.tanHalfY = 1.0f / 4.229f;
	in.engine = NiPoint3{33.3f, 168.0f, -98.8f};
	return in;
}

void TestFit() {
	std::printf("The paperdoll fitted to the rows the layer shows\n");
	const MenuModelFitVerdict v = FitMenuModel(Measured());
	Check(v.fit, "the measured scene: fitted");
	// The figure's middle on the camera's axis: the root 58 below it.
	Check(Near(v.pos.z, -58.0f), "the root as far below the axis as the figure's middle is above the root");
	// The distance from the half-height (72), the margin and the half-angle.
	Check(Near(v.pos.y, 72.0f * kMenuModelMargin * 4.229f, 0.5f), "the distance from the half-height, the margin and the half-angle");
	Check(v.pos.y > 168.0f, "further away than the engine's 168, which cut the figure at the hips");
	Check(Near(v.pos.x / v.pos.y, 33.3f / 168.0f, 0.001f), "the engine's own angle to the side kept");
	// The top and the bottom inside the view, the margin left both ways.
	const float top = (v.pos.z + 130.0f) / v.pos.y;
	const float bottom = (v.pos.z - 14.0f) / v.pos.y;
	Check(top < 1.0f / 4.229f && bottom > -1.0f / 4.229f, "top and bottom inside the half-angle");
	Check(Near(top * 4.229f, 1.0f / kMenuModelMargin, 0.01f) && Near(bottom * 4.229f, -1.0f / kMenuModelMargin, 0.01f),
	      "the figure spans the margin's share of the rows, top and bottom alike");

	// The engine's place against the same view: the feet far below it.
	MenuModelFitInput m = Measured();
	Check((m.engine.z + m.figureBottom) / m.engine.y < -1.0f / 4.229f,
	      "the engine's own place puts the feet below the view - the hips cut");

	// A taller figure stands further away; a wider half-angle nearer; a
	// figure whose root is its middle stands on the axis.
	MenuModelFitInput tall = Measured();
	tall.figureTop = 150.0f;
	const MenuModelFitVerdict t = FitMenuModel(tall);
	Check(t.fit && t.pos.y > v.pos.y && Near(t.pos.z, -68.0f), "a taller figure: further away, its middle on the axis");
	MenuModelFitInput wide = Measured();
	wide.tanHalfY = 1.0f / 2.378f;  // a square frame's own half-angle
	const MenuModelFitVerdict w = FitMenuModel(wide);
	Check(w.fit && w.pos.y < v.pos.y && Near(w.pos.y, 72.0f * kMenuModelMargin * 2.378f, 0.5f),
	      "a wider half-angle: nearer");
	MenuModelFitInput centred = Measured();
	centred.figureBottom = -60.0f;
	centred.figureTop = 60.0f;
	Check(Near(FitMenuModel(centred).pos.z, 0.0f), "a figure whose root is its middle: the root on the axis");

	// Refusals: no holder, no model on it, a figure or a view that reads as
	// nothing, an engine place without a distance.
	MenuModelFitInput none = Measured();
	none.holderFound = false;
	Check(!FitMenuModel(none).fit, "no holder: nothing fitted");
	MenuModelFitInput empty = Measured();
	empty.modelAttached = false;
	Check(!FitMenuModel(empty).fit, "no model on the holder: nothing fitted");
	MenuModelFitInput flat = Measured();
	flat.figureTop = flat.figureBottom + 5.0f;
	Check(!FitMenuModel(flat).fit, "a figure of no height: refused");
	MenuModelFitInput upsideDown = Measured();
	upsideDown.figureTop = -20.0f;
	Check(!FitMenuModel(upsideDown).fit, "a top below the bottom: refused");
	MenuModelFitInput blind = Measured();
	blind.tanHalfY = 0.0f;
	Check(!FitMenuModel(blind).fit, "a view of no height: refused");
	MenuModelFitInput nan = Measured();
	nan.tanHalfY = std::nanf("");
	Check(!FitMenuModel(nan).fit, "a view that is not a number: refused");
	MenuModelFitInput close = Measured();
	close.engine = NiPoint3{0.0f, 0.0f, 0.0f};
	Check(!FitMenuModel(close).fit, "an engine place at the camera itself: no angle to keep, refused");
}

// The vertex shader's c0 to c3 at three draws of one paperdoll frame
// (paperdoll-size.txt 2026-10-25 20:07, the Iron Longsword sheathed): the
// body (2267 primitives, its z axis up) and two rigid pieces turned in the
// scene (1476 and 509 primitives). The old reading took c1.z and got 4.229,
// 0.075 and 0.027.
const float kBodyRows[16] = {-1.971f, -1.33f, -0.0002877f, 62.58f,  -0.0004613f, -0.000231f, 4.229f, 42.93f,
                             0.56f,   -0.8297f, 1.545e-05f, 153.1f, 0.5595f,     -0.8289f,   1.544e-05f, 162.9f};
const float kTurnedRows[16] = {-2.138f, -1.038f, 0.07595f, 10.06f,  -1.844f,  3.805f,     0.07457f, -101.1f,
                               0.03647f, -0.001925f, 1.0f, 170.1f, 0.03644f, -0.001923f, 0.9993f,  179.9f};
const float kTiltedRows[16] = {-1.644f, 1.149f, 1.278f,   96.3f,  -2.409f,  -3.475f, 0.02684f, -115.7f,
                               -0.445f, 0.302f, -0.8442f, 145.2f, -0.4446f, 0.3017f, -0.8434f, 155.1f};
// A draw of another layout (the Windows log of 2026-10-24, 1768 primitives):
// c1 to c4 hold the view's projection, c0 something else - c1 is the x row.
const float kOtherLayoutRows[16] = {-1.948f, -1.366f, 1.98e-06f, 67.44f, 2.379f, 0.0f,   0.0f, 9.075e-06f,
                                    0.0f,    0.0f,    4.229f,    0.0f,   0.0f,   1.001f, 0.0f, -10.01f};

void TestViewScale() {
	std::printf("The view's y scale from a draw's world-view-projection rows\n");
	float scale = 0.0f;
	Check(MenuViewYScaleFromRows(kBodyRows, scale) && Near(scale, 4.229f, 0.01f), "the body: 4.229");
	scale = 0.0f;
	Check(MenuViewYScaleFromRows(kTurnedRows, scale) && Near(scale, 4.229f, 0.01f),
	      "a piece turned on its side: 4.229, where c1.z alone read 0.075");
	scale = 0.0f;
	Check(MenuViewYScaleFromRows(kTiltedRows, scale) && Near(scale, 4.229f, 0.01f),
	      "a piece tilted away: 4.229, where c1.z alone read 0.027");

	// A piece drawn at a scale of its own: the rows grow together, the
	// scale stays.
	float scaled[16];
	for (int i = 0; i < 16; ++i) {
		scaled[i] = kTiltedRows[i] * ((i % 4) == 3 ? 1.0f : 1.7f);
	}
	scale = 0.0f;
	Check(MenuViewYScaleFromRows(scaled, scale) && Near(scale, 4.229f, 0.01f), "a piece at 1.7 times its size: 4.229");

	// Refusals leave the scale as it was.
	scale = 9.0f;
	Check(!MenuViewYScaleFromRows(kOtherLayoutRows, scale) && scale == 9.0f,
	      "another layout (the projection in c1 to c4): refused, the scale kept");
	float sheared[16];
	for (int i = 0; i < 16; ++i) {
		sheared[i] = kBodyRows[i];
	}
	sheared[4] += 0.3f * kBodyRows[12];  // the y row leaning into the view's direction
	sheared[5] += 0.3f * kBodyRows[13];
	sheared[6] += 0.3f * kBodyRows[14];
	Check(!MenuViewYScaleFromRows(sheared, scale), "a y row not square to the view's direction: refused");
	float skewed[16];
	for (int i = 0; i < 16; ++i) {
		skewed[i] = kBodyRows[i];
	}
	skewed[8] = 0.2f;  // the depth row no longer along the view's direction
	skewed[9] = 0.9f;
	Check(!MenuViewYScaleFromRows(skewed, scale), "a depth row not along the view's direction: refused");
	float noDepth[16] = {};
	noDepth[6] = 4.229f;
	Check(!MenuViewYScaleFromRows(noDepth, scale), "rows of nothing in the view's direction: refused");
	float nan[16];
	for (int i = 0; i < 16; ++i) {
		nan[i] = kBodyRows[i];
	}
	nan[5] = std::nanf("");
	Check(!MenuViewYScaleFromRows(nan, scale), "a row that is not a number: refused");
	Check(!MenuViewYScaleFromRows(nullptr, scale), "no rows: refused");
	Check(scale == 9.0f, "every refusal left the scale untouched");
}

void TestBoundLog() {
	std::printf("The bound's jumps named in the log\n");
	// Nadi's Windows log of 2026-10-25 21:17: 97.9, then 290.8, 878.2, 158.5
	// for single frames.
	Check(MenuModelBoundWorthNaming(0.0f, 97.9f), "the first bound read: named once, the baseline");
	Check(MenuModelBoundWorthNaming(97.9f, 290.8f), "97.9 to 290.8: grew, named");
	Check(MenuModelBoundWorthNaming(97.9f, 158.5f), "97.9 to 158.5: grew by more than 30 %, named");
	Check(!MenuModelBoundWorthNaming(91.2f, 104.6f), "91.2 to 104.6 (the sword drawn): within 30 %, not named");
	Check(!MenuModelBoundWorthNaming(290.8f, 97.9f), "back down to 97.9: not named");
	Check(!MenuModelBoundWorthNaming(97.9f, 97.9f), "the same: not named");
	Check(!MenuModelBoundWorthNaming(97.9f, std::nanf("")), "a radius that is not a number: not named");
	Check(!MenuModelBoundWorthNaming(97.9f, 0.0f), "a radius of nothing: not named");
	Check(!MenuModelBoundWorthNaming(std::nanf(""), 97.9f), "a radius before that is not a number: not named");

	// How far a piece reaches from the model's root: its centre's distance
	// plus its radius; a bound that reads as nothing reaches nowhere.
	const NiPoint3 root{10.0f, 20.0f, 30.0f};
	Check(Near(MenuBoundReach(NiPoint3{13.0f, 24.0f, 30.0f}, 2.0f, root), 7.0f), "3-4-5 off the root, radius 2: reaches 7");
	Check(Near(MenuBoundReach(root, 50.0f, root), 50.0f), "centred on the root: its radius");
	Check(MenuBoundReach(root, -1.0f, root) < 0.0f, "a negative radius: reaches nowhere");
	// paperdoll-size.txt 2026-10-26 07:33: the empty node "Camera01" under the
	// head, its bound of radius 0 at the scene's origin, 197.7 from the root -
	// and the model's bound of 91.2 does not take it in.
	Check(MenuBoundReach(NiPoint3{-23.3f, -168.0f, 98.8f}, 0.0f, root) < 0.0f,
	      "a radius of 0 (an empty node's bound, outside the model's): reaches nowhere");
	Check(MenuBoundReach(root, std::nanf(""), root) < 0.0f, "a radius not a number: reaches nowhere");
	Check(MenuBoundReach(NiPoint3{std::nanf(""), 0.0f, 0.0f}, 5.0f, root) < 0.0f, "a centre not a number: reaches nowhere");
}

void TestFigureRect() {
	std::printf("The figure on the screen\n");
	// A view of 45 degrees across (tan 0.4142) and 0.2364 up and down.
	const float tx = 0.4142f;
	const float ty = 0.2364f;
	FigureRect r;
	// One point dead ahead: the middle of the screen.
	FigurePoint middle[] = {{NiPoint3{0.0f, 100.0f, 0.0f}, 0.0f}};
	Check(!FigureScreenRect(middle, 1, tx, ty, 0.0f, r) && Near(r.left, 0.5f) && Near(r.top, 0.5f),
	      "a point alone: in the middle, but no width, so no rectangle");
	// A head and two feet: the figure 0.3 of the height above and below the
	// middle, a quarter of the width to the right.
	const float y = 100.0f;
	FigurePoint body[] = {{NiPoint3{0.25f * 2.0f * tx * y, y, 0.3f * 2.0f * ty * y}, 0.0f},
	                      {NiPoint3{0.25f * 2.0f * tx * y - 5.0f, y, -0.3f * 2.0f * ty * y}, 0.0f},
	                      {NiPoint3{0.25f * 2.0f * tx * y + 5.0f, y, -0.3f * 2.0f * ty * y}, 0.0f}};
	Check(FigureScreenRect(body, 3, tx, ty, 0.0f, r) && Near(r.top, 0.2f) && Near(r.bottom, 0.8f),
	      "the head at 0.2, the feet at 0.8 of the height");
	Check(Near(r.left, 0.75f - 0.5f * 5.0f / y / tx, 0.001f) && Near(r.right, 0.75f + 0.5f * 5.0f / y / tx, 0.001f),
	      "the feet's spread around three quarters of the width");
	Check(FigureScreenRect(body, 3, tx, ty, 0.1f, r) && Near(r.top, 0.14f) && Near(r.bottom, 0.86f),
	      "a margin of a tenth of its height on every side");
	// A blade's bound reaches past the nodes.
	FigurePoint armed[] = {body[0], body[1], body[2], {NiPoint3{0.25f * 2.0f * tx * y, y, 0.0f}, 20.0f}};
	Check(FigureScreenRect(armed, 4, tx, ty, 0.0f, r) && Near(r.right, 0.75f + 0.5f * 20.0f / y / tx, 0.001f),
	      "a weapon's bound widens it by its radius");
	// Kept on the screen.
	FigurePoint wide[] = {{NiPoint3{-500.0f, y, 0.0f}, 0.0f}, {NiPoint3{500.0f, y, 50.0f}, 0.0f}};
	Check(FigureScreenRect(wide, 2, tx, ty, 0.0f, r) && r.left == 0.0f && r.right == 1.0f && r.top == 0.0f,
	      "a figure past the screen's edges is kept on it");
	// What counts nothing.
	FigurePoint behind[] = {{NiPoint3{0.0f, -10.0f, 0.0f}, 0.0f}, {NiPoint3{0.0f, 0.5f, 0.0f}, 0.0f},
	                        {NiPoint3{std::nanf(""), y, 0.0f}, 0.0f}, {NiPoint3{0.0f, y, 0.0f}, std::nanf("")}};
	Check(!FigureScreenRect(behind, 4, tx, ty, 0.0f, r), "points behind the view, on it, or not numbers: nothing");
	Check(!FigureScreenRect(nullptr, 3, tx, ty, 0.0f, r) && !FigureScreenRect(body, 0, tx, ty, 0.0f, r),
	      "no points: nothing");
	Check(!FigureScreenRect(body, 3, 0.0f, ty, 0.0f, r) && !FigureScreenRect(body, 3, tx, -1.0f, 0.0f, r),
	      "a view without an angle: nothing");
	FigurePoint negative[] = {{NiPoint3{0.0f, y, 10.0f}, -5.0f}, {NiPoint3{10.0f, y, -10.0f}, 0.0f}};
	Check(FigureScreenRect(negative, 2, tx, ty, 0.0f, r) && Near(r.left, 0.5f),
	      "a negative radius counts as none");
}

// The figure turned about its root's upright axis by `degrees`.
void TurnAbout(const FigurePoint* in, FigurePoint* out, UInt32 count, const NiPoint3& axis, float degrees) {
	const float a = degrees * 3.14159265f / 180.0f;
	const float c = std::cos(a);
	const float s = std::sin(a);
	for (UInt32 i = 0; i < count; ++i) {
		const float dx = in[i].at.x - axis.x;
		const float dy = in[i].at.y - axis.y;
		out[i] = FigurePoint{NiPoint3{axis.x + c * dx - s * dy, axis.y + s * dx + c * dy, in[i].at.z}, in[i].radius};
	}
}

bool SameRect(const FigureRect& a, const FigureRect& b, float eps = 0.0005f) {
	return Near(a.left, b.left, eps) && Near(a.right, b.right, eps) && Near(a.top, b.top, eps) &&
	       Near(a.bottom, b.bottom, eps);
}

void TestFigureTurnRect() {
	std::printf("The figure's place on the screen, whichever way it is turned\n");
	// The menu's view as the game has it (tan 0.420 x 0.236) and the root where
	// the fit stood it (84.8 428.6 -76.2, Nadi's log of 2026-12-04).
	const float tx = 0.420f;
	const float ty = 0.236f;
	const NiPoint3 root{84.8f, 428.6f, -76.2f};
	// A body: head, hands held out to the sides, a backpack behind, the feet
	// a little apart; the hands and the pack reach out unequally.
	FigurePoint body[] = {{NiPoint3{root.x, root.y, root.z + 120.0f}, 14.0f},
	                      {NiPoint3{root.x - 35.0f, root.y + 5.0f, root.z + 70.0f}, 4.0f},
	                      {NiPoint3{root.x + 30.0f, root.y - 8.0f, root.z + 70.0f}, 4.0f},
	                      {NiPoint3{root.x + 2.0f, root.y + 20.0f, root.z + 90.0f}, 19.0f},
	                      {NiPoint3{root.x - 6.0f, root.y, root.z + 2.0f}, 4.0f},
	                      {NiPoint3{root.x + 6.0f, root.y, root.z + 2.0f}, 4.0f}};
	const UInt32 n = 6;
	FigureRect front;
	Check(FigureTurnRect(body, n, root, tx, ty, 0.0f, front), "the figure facing the view: read");
	// What the tablet laid out before: the points' own rectangle, which moves
	// as the figure turns (by up to 180 layer pixels in that log).
	FigurePoint turned[6];
	FigureRect plainFront;
	FigureRect plainTurned;
	TurnAbout(body, turned, n, root, 90.0f);
	FigureScreenRect(body, n, tx, ty, 0.0f, plainFront);
	FigureScreenRect(turned, n, tx, ty, 0.0f, plainTurned);
	Check(!SameRect(plainFront, plainTurned, 0.01f), "the points' own rectangle changes as the figure turns");
	bool same = true;
	bool holds = true;
	for (int degrees = 0; degrees < 360; degrees += 5) {
		TurnAbout(body, turned, n, root, static_cast<float>(degrees));
		FigureRect r;
		same = same && FigureTurnRect(turned, n, root, tx, ty, 0.0f, r) && SameRect(r, front);
		FigureRect plain;
		FigureScreenRect(turned, n, tx, ty, 0.0f, plain);
		holds = holds && plain.left >= front.left - 0.0005f && plain.right <= front.right + 0.0005f &&
		        plain.top >= front.top - 0.0005f && plain.bottom <= front.bottom + 0.0005f;
	}
	Check(same, "turned all the way round in steps of 5 degrees: the same rectangle at every step");
	Check(holds, "the points' own rectangle lies inside it at every turn");
	// The sweep: the farthest reach from the upright axis, the left hand's
	// with its radius. Left and right are the sight lines touching its circle.
	const float sweep = std::sqrt(35.0f * 35.0f + 5.0f * 5.0f) + 4.0f;
	const float d = std::sqrt(root.x * root.x + root.y * root.y);
	const float axisAngle = std::atan2(root.x, root.y);
	const float half = std::asin(sweep / d);
	Check(Near(front.left, 0.5f + 0.5f * std::tan(axisAngle - half) / tx, 0.001f) &&
	          Near(front.right, 0.5f + 0.5f * std::tan(axisAngle + half) / tx, 0.001f),
	      "left and right: the sight lines touching the circle the farthest reach sweeps round the axis");
	// The top and bottom: the crown over the root and the feet's lowest, each
	// as near as the sweep comes, where they stand farthest from the middle.
	const float crown = root.z + 120.0f + 14.0f;
	const float sole = root.z + 2.0f - 4.0f;
	Check(Near(front.top, 0.5f - 0.5f * (crown / (root.y - sweep)) / ty, 0.001f) &&
	          Near(front.bottom, 0.5f - 0.5f * (sole / (root.y - sweep)) / ty, 0.001f),
	      "top and bottom: the crown and the soles, seen at the sweep's nearest");
	FigureRect grown;
	Check(FigureTurnRect(body, n, root, tx, ty, 0.1f, grown) &&
	          Near(grown.top, front.top - 0.1f * (front.bottom - front.top), 0.001f) &&
	          Near(grown.left, front.left - 0.1f * (front.bottom - front.top), 0.001f),
	      "a margin of a tenth of its height on every side");
	// What counts nothing.
	FigureRect r;
	Check(!FigureTurnRect(nullptr, n, root, tx, ty, 0.0f, r) && !FigureTurnRect(body, 0, root, tx, ty, 0.0f, r),
	      "no points: nothing");
	Check(!FigureTurnRect(body, n, root, 0.0f, ty, 0.0f, r) && !FigureTurnRect(body, n, root, tx, -1.0f, 0.0f, r),
	      "a view without an angle: nothing");
	Check(!FigureTurnRect(body, n, NiPoint3{0.0f, 20.0f, 0.0f}, tx, ty, 0.0f, r),
	      "a sweep that reaches the view: nothing");
	Check(!FigureTurnRect(body, n, NiPoint3{std::nanf(""), 400.0f, 0.0f}, tx, ty, 0.0f, r),
	      "an axis that is not a number: nothing");
	FigurePoint odd[] = {body[0], {NiPoint3{std::nanf(""), root.y, root.z}, 0.0f}, {body[1].at, std::nanf("")}};
	FigureRect headOnly;
	Check(FigureTurnRect(odd, 3, root, tx, ty, 0.0f, r) && FigureTurnRect(body, 1, root, tx, ty, 0.0f, headOnly) &&
	          SameRect(r, headOnly),
	      "points that are not numbers count nothing");
}

}  // namespace

int main() {
	TestFit();
	TestViewScale();
	TestBoundLog();
	TestFigureRect();
	TestFigureTurnRect();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
