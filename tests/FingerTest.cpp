// Checks the tracked fingers' arithmetic (game/HandGrip.h): which pose a hand
// takes, which link a bone is, the game's two poses and the blend between
// them, and the left hand's mirror image.

#include <cmath>
#include <cstdio>
#include <cstring>

#include "game/HandGrip.h"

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

bool NearQ(const FingerQuat& a, const FingerQuat& b, float eps = 1e-3f) {
	return Near(a.w, b.w, eps) && Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps);
}

float Length(const FingerQuat& q) { return std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z); }

// The turn from a to b in degrees: the angle of a's transpose times b.
float TurnBetweenDegrees(const NiMatrix33& a, const NiMatrix33& b) {
	float trace = 0.0f;
	for (int i = 0; i < 3; ++i) {
		for (int k = 0; k < 3; ++k) {
			trace += a.data[k][i] * b.data[k][i];
		}
	}
	const float c = (trace - 1.0f) * 0.5f;
	return std::acos(c > 1.0f ? 1.0f : (c < -1.0f ? -1.0f : c)) * 57.29578f;
}

NiMatrix33 UnitTurn(float w, float x, float y, float z) {
	const float n = std::sqrt(w * w + x * x + y * y + z * z);
	return RotationOfQuat(FingerQuat{w / n, x / n, y / n, z / n});
}

// Rows and columns each of unit length and at right angles, determinant +1.
bool IsRotation(const NiMatrix33& m) {
	const NiMatrix33 t = [&] {
		NiMatrix33 x;
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 3; ++c) {
				x.data[r][c] = m.data[c][r];
			}
		}
		return x;
	}();
	const float det = m.data[0][0] * (m.data[1][1] * m.data[2][2] - m.data[1][2] * m.data[2][1]) -
	                  m.data[0][1] * (m.data[1][0] * m.data[2][2] - m.data[1][2] * m.data[2][0]) +
	                  m.data[0][2] * (m.data[1][0] * m.data[2][1] - m.data[1][1] * m.data[2][0]);
	return NearM(m * t, NiMatrix33::Identity(), 1e-3f) && Near(det, 1.0f, 1e-3f);
}

void TestPose() {
	std::printf("Which pose\n");
	for (int bits = 0; bits < 16; ++bits) {
		const bool tracking = (bits & 1) != 0;
		const bool curlValid = (bits & 2) != 0;
		const bool grip = (bits & 4) != 0;
		const bool holds = (bits & 8) != 0;
		const FingerPose want = grip                                    ? FingerPose::Grip
		                        : (tracking && curlValid && !holds) ? FingerPose::Tracked
		                                                                : FingerPose::Animation;
		if (FingerPoseFor(tracking, curlValid, grip, holds) != want) {
			Check(false, "a combination decided wrongly");
			return;
		}
	}
	Check(true, "all sixteen combinations");
	Check(FingerPoseFor(true, true, true, true) == FingerPose::Grip,
	      "a held object closes the hand, tracking or not, a weapon or not");
	Check(FingerPoseFor(true, true, false, false) == FingerPose::Tracked, "an empty hand with curls: tracked");
	Check(FingerPoseFor(true, true, false, true) == FingerPose::Animation,
	      "a weapon or a torch in the hand: the animation's grip");
	Check(FingerPoseFor(true, false, false, false) == FingerPose::Animation,
	      "no curls from the device (a wand): the animation");
	Check(FingerPoseFor(false, true, false, false) == FingerPose::Animation, "tracking off: the animation");
}

void TestLinks() {
	std::printf("Which link\n");
	int finger = -1;
	int link = -1;
	Check(FingerLinkOf("Bip01 R Finger0", finger, link) && finger == 0 && link == 0, "the thumb's first link");
	Check(FingerLinkOf("Bip01 R Finger02", finger, link) && finger == 0 && link == 2, "the thumb's tip");
	Check(FingerLinkOf("Bip01 L Finger1", finger, link) && finger == 1 && link == 3, "the index finger");
	Check(FingerLinkOf("Bip01 L Finger21", finger, link) && finger == 2 && link == 7, "the middle finger's second link");
	Check(FingerLinkOf("bip01 r finger42", finger, link) && finger == 4 && link == 14,
	      "the little finger's tip, case aside");
	Check(!FingerLinkOf("Bip01 R Finger5", finger, link), "no sixth finger");
	Check(!FingerLinkOf("Bip01 R Finger13", finger, link), "no fourth link");
	Check(!FingerLinkOf("Bip01 R Finger1x", finger, link) && !FingerLinkOf("Bip01 R Finger111", finger, link),
	      "anything after the link: not one");
	Check(!FingerLinkOf("Bip01 R Hand", finger, link) && !FingerLinkOf("Weapon", finger, link) &&
	          !FingerLinkOf(nullptr, finger, link) && !FingerLinkOf("Bip01 R Finger", finger, link),
	      "not a finger at all");
}

void TestQuaternions() {
	std::printf("The quaternions\n");
	Check(NearM(RotationOfQuat(FingerQuat{1.0f, 0.0f, 0.0f, 0.0f}), NiMatrix33::Identity()), "none: the identity");
	const float h = std::sqrt(0.5f);
	const NiMatrix33 quarter = RotationOfQuat(FingerQuat{h, 0.0f, 0.0f, h});
	Check(NearM(quarter, CurledAboutZ(NiMatrix33::Identity(), 90.0f)),
	      "a quarter turn about +z: the grip curl's own turn by +90");
	const NiMatrix33 aboutX = RotationOfQuat(FingerQuat{h, h, 0.0f, 0.0f});
	Check(Near(aboutX.data[2][1], 1.0f) && Near(aboutX.data[1][2], -1.0f), "a quarter turn about +x: y to z");
	const NiMatrix33 aboutY = RotationOfQuat(FingerQuat{h, 0.0f, h, 0.0f});
	Check(Near(aboutY.data[0][2], 1.0f) && Near(aboutY.data[2][0], -1.0f), "a quarter turn about +y: z to x");

	const FingerQuat a{1.0f, 0.0f, 0.0f, 0.0f};
	const FingerQuat b{h, 0.0f, 0.0f, h};
	Check(NearQ(BlendQuat(a, b, 0.0f), a) && NearQ(BlendQuat(a, b, 1.0f), b), "the ends: the two poses");
	Check(NearQ(BlendQuat(a, b, -1.0f), a) && NearQ(BlendQuat(a, b, 2.0f), b), "beyond the ends: held at them");
	const FingerQuat mid = BlendQuat(a, b, 0.5f);
	Check(Near(Length(mid), 1.0f) && Near(mid.z / mid.w, std::tan(22.5f * 3.14159265f / 180.0f)),
	      "half way: unit length, the half turn");
	const FingerQuat negB{-b.w, -b.x, -b.y, -b.z};
	Check(NearM(RotationOfQuat(BlendQuat(a, negB, 0.5f)), RotationOfQuat(mid)),
	      "the same rotation written negated: the shorter way still");
	Check(NearQ(BlendQuat(FingerQuat{0.0f, 0.0f, 0.0f, 0.0f}, FingerQuat{0.0f, 0.0f, 0.0f, 0.0f}, 0.5f),
	            FingerQuat{0.0f, 0.0f, 0.0f, 0.0f}),
	      "nothing to normalise: the first returned");
	Check(NearQ(MirroredForLeft(FingerQuat{0.7f, 0.1f, -0.2f, 0.3f}), FingerQuat{0.7f, -0.1f, 0.2f, 0.3f}),
	      "the left hand's mirror: x and y negated");
}

void TestTables() {
	std::printf("The game's two poses\n");
	bool unit = true;
	bool rotations = true;
	bool closes = true;
	for (int i = 0; i < kFingerLinkCount; ++i) {
		unit = unit && Near(Length(kOpenRight[i]), 1.0f, 3e-3f) && Near(Length(kFistRight[i]), 1.0f, 3e-3f);
		for (float t = 0.0f; t <= 1.0f; t += 0.25f) {
			rotations = rotations && IsRotation(TrackedLinkRotation(true, i, t)) &&
			            IsRotation(TrackedLinkRotation(false, i, t));
		}
		// Every link but the thumb's first (its turn is across the palm) is
		// bent further about +z in the fist.
		if (i != 0) {
			closes = closes && kFistRight[i].z > kOpenRight[i].z + 0.3f;
		}
	}
	Check(unit, "every key of both poses is a unit quaternion, to the files' three decimals");
	Check(rotations, "every blend on either hand is a rotation");
	Check(closes, "the fist bends each link further about +z than the open hand");
	Check(NearM(TrackedLinkRotation(true, 4, 0.0f), RotationOfQuat(kOpenRight[4])) &&
	          NearM(TrackedLinkRotation(true, 4, 1.0f), RotationOfQuat(kFistRight[4])),
	      "the right hand: open at 0, the fist at 1");
	Check(NearM(TrackedLinkRotation(false, 3, 1.0f), RotationOfQuat(MirroredForLeft(kFistRight[3]))),
	      "the left hand: the mirror image");
	// The left fist's index link as handtohandidle.kf has it.
	Check(NearM(TrackedLinkRotation(false, 3, 1.0f), RotationOfQuat(FingerQuat{0.722f, 0.075f, 0.012f, 0.688f}),
	            3e-3f),
	      "the mirrored right is the file's left");
	Check(NearM(TrackedLinkRotation(true, -1, 0.5f), NiMatrix33::Identity()) &&
	          NearM(TrackedLinkRotation(true, kFingerLinkCount, 0.5f), NiMatrix33::Identity()),
	      "no such link: the identity");
	const NiMatrix33 half = TrackedLinkRotation(true, 4, 0.5f);
	Check(!NearM(half, TrackedLinkRotation(true, 4, 0.0f), 0.05f) &&
	          !NearM(half, TrackedLinkRotation(true, 4, 1.0f), 0.05f),
	      "half curled: between the two");
}

// The left little finger's check (docs/holding-objects-spec.md, part 1b).
void TestLittleFinger() {
	Check(LittleFingerCheckDue(false, FingerPose::Tracked, 0.8f), "tracked, curled to the mark: logged");
	Check(LittleFingerCheckDue(false, FingerPose::Tracked, 1.0f), "fully curled: logged");
	Check(!LittleFingerCheckDue(false, FingerPose::Tracked, 0.79f), "not curled far enough: not yet");
	Check(!LittleFingerCheckDue(true, FingerPose::Tracked, 1.0f), "already logged: once per hand");
	Check(!LittleFingerCheckDue(false, FingerPose::Grip, 1.0f) && !LittleFingerCheckDue(false, FingerPose::Animation, 1.0f),
	      "not tracked: nothing to check");
	Check(Near(LinkCurlDegrees(NiMatrix33::Identity()), 0.0f), "no turn: 0 degrees");
	Check(Near(LinkCurlDegrees(CurledAboutZ(NiMatrix33::Identity(), 70.0f)), 70.0f, 0.05f), "a curl of 70 degrees reads 70");
	// The left's links are the right's mirrored, which keeps the curl about z:
	// a left little finger curled by the controller bends as far as the right.
	for (int link = 12; link < 15; ++link) {
		Check(Near(LinkCurlDegrees(TrackedLinkRotation(false, link, 1.0f)),
		           LinkCurlDegrees(TrackedLinkRotation(true, link, 1.0f)), 0.05f) &&
		          LinkCurlDegrees(TrackedLinkRotation(false, link, 1.0f)) >
		              LinkCurlDegrees(TrackedLinkRotation(false, link, 0.0f)) + 30.0f,
		      "the left little finger's link curls as far as the right's, and well past the open hand");
	}
	int finger = 0;
	int link = 0;
	Check(FingerLinkOf("Bip01 L Finger4", finger, link) && finger == kLittleFinger && link == 12 &&
	          FingerLinkOf("Bip01 L Finger42", finger, link) && finger == kLittleFinger && link == 14,
	      "the left little finger's names map to finger 4, links 12 to 14");
}

}  // namespace

void TestRotationBlend() {
	std::printf("Rotations as quaternions, and the blend between two\n");
	// Each branch of QuatOfRotation: a small turn (trace > 0), and half turns
	// about x, y and z (the largest diagonal).
	const FingerQuat turns[4] = {{0.9f, 0.1f, -0.3f, 0.2f}, {0.0f, 1.0f, 0.0f, 0.0f},
	                             {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
	const char* names[4] = {"a small turn: back to the same rotation", "half round x: the same",
	                        "half round y: the same", "half round z: the same"};
	for (int i = 0; i < 4; ++i) {
		const FingerQuat& t = turns[i];
		const float n = std::sqrt(t.w * t.w + t.x * t.x + t.y * t.y + t.z * t.z);
		const NiMatrix33 m = RotationOfQuat(FingerQuat{t.w / n, t.x / n, t.y / n, t.z / n});
		Check(NearM(RotationOfQuat(QuatOfRotation(m)), m), names[i]);
	}
	const NiMatrix33 flipped = RotationOfQuat(FingerQuat{-0.8f, 0.6f, 0.0f, 0.0f});
	Check(QuatOfRotation(flipped).w >= 0.0f, "w kept non-negative");
	const NiMatrix33 a = NiMatrix33::Identity();
	const NiMatrix33 b = RotationOfQuat(FingerQuat{0.7071068f, 0.0f, 0.0f, 0.7071068f});  // 90 about z
	Check(NearM(BlendRotation(a, b, 0.0f), a), "t 0: the first");
	Check(NearM(BlendRotation(a, b, 1.0f), b), "t 1: the second");
	const NiMatrix33 half = BlendRotation(a, b, 0.5f);
	Check(Near(LinkCurlDegrees(half), 45.0f), "t 0.5: halfway, 45 of 90 degrees");

	// Two hands turned over (the left-handed mirror's bones, determinant -1,
	// game/BonePin.h): blended as their mirror images and turned over again.
	// A quaternion holds no mirror: read straight, the left hand on its way
	// to a handle turned 106 degrees (left-handed-shield-near, 2026-11-20).
	const NiMatrix33 c = UnitTurn(0.9f, 0.1f, -0.3f, 0.2f);
	const NiMatrix33 d = b * c;  // 90 degrees from c
	const NiMatrix33 mc = MirrorX() * c;
	const NiMatrix33 md = MirrorX() * d;
	Check(NearM(BlendRotation(mc, md, 0.0f), mc), "turned over, t 0: the first");
	Check(NearM(BlendRotation(mc, md, 1.0f), md), "turned over, t 1: the second");
	const NiMatrix33 mirroredHalf = BlendRotation(mc, md, 0.5f);
	Check(NearM(mirroredHalf, MirrorX() * BlendRotation(c, d, 0.5f)),
	      "turned over, t 0.5: the mirror image of the blend of the mirror images");
	Check(Near(Determinant(mirroredHalf), -1.0f), "turned over, t 0.5: still turned over");
	Check(Near(TurnBetweenDegrees(mc, mirroredHalf), 45.0f, 0.1f), "turned over, t 0.5: 45 of the 90 degrees");
	// The mirror on the other side of the turn: the same mirror image.
	const NiMatrix33 rightHalf = BlendRotation(c * MirrorX(), d * MirrorX(), 0.5f);
	Check(NearM(rightHalf, BlendRotation(c, d, 0.5f) * MirrorX()), "mirrored on the right: the same blend, turned over");
	// Two hands turned over 4 degrees apart: the blend stays between them.
	const NiMatrix33 near = MirrorX() * (UnitTurn(0.9993908f, 0.0f, 0.0348995f, 0.0f) * c);
	Check(TurnBetweenDegrees(mc, BlendRotation(mc, near, 0.51f)) < 4.0f,
	      "turned over, 4 degrees apart: the blend within them, no jump");
	// One turned over and one not: no turn joins them - the nearer end.
	Check(NearM(BlendRotation(c, md, 0.4f), c), "one turned over, t 0.4: the first as it is");
	Check(NearM(BlendRotation(c, md, 0.6f), md), "one turned over, t 0.6: the second as it is");
}

// The game's left hand round a handle (kHandleLeft), for the one-hander too.
void TestHandle() {
	std::printf("The grip round a handle\n");
	bool unit = true;
	bool rotations = true;
	bool closed = true;
	for (int i = 0; i < kFingerLinkCount; ++i) {
		unit = unit && Near(Length(kHandleLeft[i]), 1.0f, 3e-3f);
		NiMatrix33 left{};
		NiMatrix33 right{};
		rotations = rotations && HandleLinkRotation(false, i, left) && HandleLinkRotation(true, i, right) &&
		            IsRotation(left) && IsRotation(right);
		// Every link but the thumb's first is bent further than the open hand's.
		if (i != 0) {
			closed = closed && kHandleLeft[i].z > kOpenRight[i].z + 0.1f;
		}
	}
	Check(unit, "every key is a unit quaternion, to the file's three decimals");
	Check(rotations, "every link on either hand is a rotation");
	Check(closed, "each link is bent further than the open hand: the hand is closed");
	NiMatrix33 left{};
	NiMatrix33 right{};
	HandleLinkRotation(false, 6, left);
	HandleLinkRotation(true, 6, right);
	Check(NearM(left, RotationOfQuat(FingerQuat{0.767f, -0.085f, -0.019f, 0.636f}), 3e-3f),
	      "the left hand: the file's key");
	Check(NearM(right, RotationOfQuat(MirroredForLeft(kHandleLeft[6])), 3e-3f), "the right hand: its mirror image");
	NiMatrix33 untouched = NiMatrix33::Identity();
	Check(!HandleLinkRotation(false, -1, untouched) && !HandleLinkRotation(true, kFingerLinkCount, untouched) &&
	          NearM(untouched, NiMatrix33::Identity()),
	      "no such link: refused, nothing written");
}

// Which child of a hand bone holds a thing (HandChildHoldsItem): every
// combination of its five inputs, then the cases by name - the spell orb of
// Nadi's Windows run (2026-11-26) among them, never a held item: hidden
// between charges, and shown while one charges, the fingers follow the
// controller (the tester, 2026-11-26: yes).
void TestHeldChild() {
	for (int bits = 0; bits < 32; ++bits) {
		const bool fingerLink = (bits & 1) != 0;
		const bool isNode = (bits & 2) != 0;
		const bool culled = (bits & 4) != 0;
		const bool hung = (bits & 8) != 0;
		const bool orb = (bits & 16) != 0;
		const bool want = !fingerLink && isNode && !culled && hung && !orb;
		if (HandChildHoldsItem(fingerLink, isNode, culled ? kNiAppCulledFlag : 0, hung, orb) != want) {
			Check(false, "a held child: a combination off the rule");
			return;
		}
	}
	Check(HandChildHoldsItem(false, true, 0x000E, true, false), "the Torch node with the torch, flags without the cull bit: held");
	Check(!HandChildHoldsItem(false, true, 0x000F, true, true), "the spell orb hidden between charges (cull bit set): not held");
	Check(!HandChildHoldsItem(false, true, 0x0000, true, true), "the spell orb shown while charging: not held either");
	Check(HandChildHoldsItem(false, true, 0x0000, true, false), "another shown node with a model under it, not the orb: held");
	Check(!HandChildHoldsItem(false, true, 0, false, false), "an empty Torch node: not held");
	Check(!HandChildHoldsItem(true, true, 0, true, false), "a finger link with its next link under it: not held");
	Check(!HandChildHoldsItem(false, false, 0, true, false), "a shape, not a node: not held");
}

// The pose's words for the mark's line: each pose its own.
void TestPoseWords() {
	Check(std::strcmp(FingerPoseWords(FingerPose::Tracked), "follow the controller") == 0, "tracked: follow the controller");
	Check(std::strcmp(FingerPoseWords(FingerPose::Animation), "stay as the animation has them") == 0,
	      "animation: stay as the animation has them");
	Check(std::strcmp(FingerPoseWords(FingerPose::Grip), "close around what the hand holds") == 0,
	      "grip: close around what the hand holds");
	Check(std::strcmp(FingerPoseWords(FingerPose::Handle), "close round the handle") == 0,
	      "handle: close round the handle");
	Check(std::strcmp(FingerPoseWords(FingerPose::Fitted), "close to fit the shape of what the hand holds") == 0,
	      "fitted: close to fit the shape of what the hand holds");
	Check(std::strcmp(FingerPoseWords(static_cast<FingerPose>(99)), "stay as the animation has them") == 0,
	      "no such pose: the animation's words");
}

// A hand closing round a thing fitted to its shape takes the fit; nothing else changes.
void TestFitted() {
	std::printf("The grip fitted to the thing's shape\n");
	Check(FittedOrAsIs(FingerPose::Grip, true) == FingerPose::Fitted, "closing round a fitted thing: fitted");
	Check(FittedOrAsIs(FingerPose::Grip, false) == FingerPose::Grip, "closing round a thing not fitted: the grip curl");
	Check(FittedOrAsIs(FingerPose::Tracked, true) == FingerPose::Tracked, "tracked stays tracked");
	Check(FittedOrAsIs(FingerPose::Handle, true) == FingerPose::Handle, "on a handle stays on the handle");
	Check(FittedOrAsIs(FingerPose::Animation, true) == FingerPose::Animation, "the animation's stays the animation's");
	const float fit[5] = {-0.2f, 0.0f, 0.5f, 1.0f, 1.3f};
	float curl[5] = {9.0f, 9.0f, 9.0f, 9.0f, 9.0f};
	FingerCurlsOfFit(fit, curl);
	Check(Near(curl[0], 0.0f) && Near(curl[1], 0.0f) && Near(curl[2], 0.5f) && Near(curl[3], 1.0f) && Near(curl[4], 1.0f),
	      "the curls taken as they are, within open hand and fist");
}

int main() {
	TestFitted();
	TestRotationBlend();
	TestPose();
	TestLinks();
	TestQuaternions();
	TestTables();
	TestLittleFinger();
	TestHandle();
	TestHeldChild();
	TestPoseWords();
	if (g_failures != 0) {
		std::printf("%d check(s) FAILED\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
