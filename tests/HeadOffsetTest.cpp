// Checks the arithmetic that turns a tracked head position into a camera
// offset.
//
// This is the whole of positional tracking that can be checked without a
// headset, and it is where the mistakes live. A wrong sign in the change of
// basis makes leaning forward pull the camera backwards, and a missing rotation
// by the reference makes leaning work only when the seated zero in SteamVR
// happens to face the same way as the player - which is exactly the case a play
// session starts in.
//
// Pure arithmetic, so this runs on Linux as well.

#include <cstdio>

#include "vr/HeadOffset.h"

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float actual, float expected) {
	const float difference = actual - expected;
	return difference <= 0.001f && difference >= -0.001f;
}

void CheckPoint(const obvr::NiPoint3& actual, float x, float y, float z, const char* what) {
	const bool ok = Near(actual.x, x) && Near(actual.y, y) && Near(actual.z, z);
	if (!ok) {
		std::printf("        expected (%.3f, %.3f, %.3f), got (%.3f, %.3f, %.3f)\n",
		            static_cast<double>(x), static_cast<double>(y), static_cast<double>(z),
		            static_cast<double>(actual.x), static_cast<double>(actual.y),
		            static_cast<double>(actual.z));
	}
	Check(ok, what);
}

// A round 70 rather than the real 69.99125, so that every expected value below
// reads as "how many units is a metre" and a wrong scale is visible at a
// glance.
constexpr float kUnitsPerMetre = 70.0f;

void TestOffsetAxes() {
	std::printf("Which way the head moves the camera\n");

	using obvr::NiPoint3;
	using obvr::vr::OffsetFromPose;

	const obvr::vr::Quaternion noRotation = obvr::vr::Quaternion::Identity();
	const NiPoint3 origin{0.0f, 0.0f, 0.0f};

	// OpenXR has -Z forward, Oblivion has +Y forward.
	CheckPoint(OffsetFromPose(noRotation, NiPoint3{0.0f, 0.0f, -1.0f}, origin, kUnitsPerMetre),
	           0.0f, 70.0f, 0.0f, "leaning a metre forward moves the camera forward");

	CheckPoint(OffsetFromPose(noRotation, NiPoint3{0.0f, 0.0f, 1.0f}, origin, kUnitsPerMetre),
	           0.0f, -70.0f, 0.0f, "leaning back moves it back");

	// OpenXR has +Y up, Oblivion has +Z up.
	CheckPoint(OffsetFromPose(noRotation, NiPoint3{0.0f, 1.0f, 0.0f}, origin, kUnitsPerMetre),
	           0.0f, 0.0f, 70.0f, "standing up raises it");

	// Right stays right in both.
	CheckPoint(OffsetFromPose(noRotation, NiPoint3{1.0f, 0.0f, 0.0f}, origin, kUnitsPerMetre),
	           70.0f, 0.0f, 0.0f, "leaning right moves it right");
}

void TestReferencePosition() {
	std::printf("The reference position\n");

	using obvr::NiPoint3;
	using obvr::vr::OffsetFromPose;

	const obvr::vr::Quaternion noRotation = obvr::vr::Quaternion::Identity();

	// The seated origin sits on the floor, so a head reads as over a metre up
	// even while sitting perfectly still. Without the reference being taken
	// off, that height alone would displace the camera by some 85 units for
	// as long as the game runs.
	const NiPoint3 head{0.2f, 1.25f, -0.1f};

	CheckPoint(OffsetFromPose(noRotation, head, head, kUnitsPerMetre), 0.0f, 0.0f, 0.0f,
	           "sitting where the reference was taken means no offset at all");

	const NiPoint3 leaned{0.2f, 1.25f, -0.6f};
	CheckPoint(OffsetFromPose(noRotation, leaned, head, kUnitsPerMetre), 0.0f, 35.0f, 0.0f,
	           "only the difference against the reference counts");
}

void TestReferenceOrientation() {
	std::printf("The reference orientation\n");

	using obvr::NiPoint3;
	using obvr::vr::OffsetFromPose;

	// The user recentered while facing 90 degrees to the left of the seated
	// zero - a rotation about the OpenXR up axis, which is Y.
	const obvr::vr::Quaternion facingLeft = obvr::vr::FromAxisAngle(0.0f, 1.0f, 0.0f, 90.0f);
	const NiPoint3 origin{0.0f, 0.0f, 0.0f};

	// Now they lean along the room's -Z. Relative to the direction they were
	// facing, that is a lean to their right rather than forward. Leaving this
	// rotation out is invisible whenever the seated zero happens to agree with
	// the player's facing, which is exactly why it needs a test rather than a
	// play session.
	CheckPoint(OffsetFromPose(facingLeft, NiPoint3{0.0f, 0.0f, -1.0f}, origin, kUnitsPerMetre),
	           70.0f, 0.0f, 0.0f, "a lean is read in the frame the user recentered in");

	// Up is up regardless of which way anybody faces.
	CheckPoint(OffsetFromPose(facingLeft, NiPoint3{0.0f, 1.0f, 0.0f}, origin, kUnitsPerMetre),
	           0.0f, 0.0f, 70.0f, "standing up is unaffected by the facing");
}

void TestClamp() {
	std::printf("The lean limit\n");

	using obvr::NiPoint3;
	using obvr::vr::ClampOffset;

	CheckPoint(ClampOffset(NiPoint3{0.0f, 10.0f, 0.0f}, 40.0f), 0.0f, 10.0f, 0.0f,
	           "a small offset passes untouched");

	CheckPoint(ClampOffset(NiPoint3{0.0f, 40.0f, 0.0f}, 40.0f), 0.0f, 40.0f, 0.0f,
	           "an offset exactly at the limit passes untouched");

	CheckPoint(ClampOffset(NiPoint3{0.0f, 100.0f, 0.0f}, 40.0f), 0.0f, 40.0f, 0.0f,
	           "a longer one is cut to the limit");

	// Direction has to survive the cut, otherwise running into the limit would
	// swing the camera sideways rather than simply stopping it. 3-4-5 triangle
	// scaled up: length 500, cut to 50, so a tenth of each component.
	CheckPoint(ClampOffset(NiPoint3{300.0f, 400.0f, 0.0f}, 50.0f), 30.0f, 40.0f, 0.0f,
	           "the direction survives the cut");

	CheckPoint(ClampOffset(NiPoint3{0.0f, 1000.0f, 0.0f}, 0.0f), 0.0f, 1000.0f, 0.0f,
	           "a limit of 0 means no limit");
}

void TestModeTranslation() {
 using namespace obvr; using namespace obvr::vr;
 for(unsigned bits=0;bits<8;++bits) {
  const bool full=bits&1,enabled=bits&2;const float scale=(bits&4)?1.25f:0.5f;
  const auto p=PlanHeadTranslation(full,enabled,70,scale,120);
  Check(p.enabled==(full||enabled) && Near(p.unitsPerMetre,full?70:70*scale) && p.maxUnits==120,
        "mode selects head translation without changing configured limit");
 }
 TranslationProfileState state;
 Check(!state.RebaseDue(false,true),"classic startup keeps existing reference");
 Check(state.RebaseDue(true,true) && !state.RebaseDue(true,true),"enter Full VR rebases translation once");
 Check(!state.RebaseDue(false,false) && !state.RebaseDue(false,false),"mode change waits for valid position");
 Check(state.RebaseDue(false,true) && !state.RebaseDue(false,true),"recovery applies pending rebase once");
 Check(!state.RebaseDue(true,false) && !state.RebaseDue(false,false) && state.RebaseDue(false,true),
       "multiple mode boundaries during tracking loss still rebase on recovery");
 Check(!HeadTranslationLimited(120,120) && HeadTranslationLimited(120.1f,120),"clamp boundary is explicit");
 Check(!HeadTranslationLimited(1000,0) && !HeadTranslationLimited(1000,-1),"disabled clamp has no boundary");
 // Composition of head camera and head-relative hand must cancel physical head motion.
 const NiPoint3 origin{200,300,400},refPos{0,1.5f,0},controller{0.3f,1.3f,-0.5f};
 const auto base=ToMatrix(FromOpenXR(FromAxisAngle(0,1,0,37)));
 const auto reference=FromAxisAngle(0,1,0,-28);
 for(int sample=0;sample<9;++sample) {
  const NiPoint3 head{0.05f*sample,1.5f+0.01f*sample,-0.03f*sample};
  const auto headRot=(FromAxisAngle(0,1,0,13.0f*sample)*FromAxisAngle(1,0,0,7.0f*sample)).Normalized();
  const auto plan=PlanHeadTranslation(true,false,70,1.25f,120);
  const auto camera=origin+base*OffsetFromPose(reference,head,refPos,plan.unitsPerMetre);
  const auto rotation=base*ToMatrix(FromOpenXR(reference.Conjugate()*headRot));
  const auto hand=camera+rotation*OffsetFromPose(headRot,controller,head,70);
  const auto expected=origin+base*OffsetFromPose(reference,controller,refPos,70);
  CheckPoint(hand,expected.x,expected.y,expected.z,"stationary hand stays in world while head translates and turns");
 }
 // Concrete old mismatch: a 20 cm head lean at 1.25x adds 3.5 spurious hand units.
 const Quaternion identity=Quaternion::Identity();
 const NiPoint3 head{0.2f,0,0},handPosition{0.5f,0,0},zero{0,0,0};
 const auto oldHead=OffsetFromPose(identity,head,zero,87.5f);
 const auto relative=OffsetFromPose(identity,handPosition,head,70);
 Check(Near((oldHead+relative).x-35,3.5f),"amplified head translation reproduces hand drift");
 const auto full=PlanHeadTranslation(true,false,70,1.25f,120);
 CheckPoint(OffsetFromPose(identity,head,zero,full.unitsPerMetre)+relative,35,0,0,
            "Full VR profile removes that scale mismatch");
}

}  // namespace

int main() {
	std::printf("OBVR head offset test\n\n");

	TestModeTranslation();
	TestOffsetAxes();
	std::printf("\n");
	TestReferencePosition();
	std::printf("\n");
	TestReferenceOrientation();
	std::printf("\n");
	TestClamp();

	std::printf("\n");
	if (g_failures == 0) {
		std::printf("All checks passed.\n");
		return 0;
	}

	std::printf("%d check(s) failed.\n", g_failures);
	return 1;
}
