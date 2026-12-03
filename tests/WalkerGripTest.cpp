// Checks the walker's grip on the player's arm (game/WalkerGripLogic.h):
// where its hand goes on the held forearm, when the reach is given up, the
// elbow's way, the weight easing in and out, and that a weight of zero gives
// back the animation's own arm.

#include <cstdio>
#include <limits>

#include "game/WalkerGripLogic.h"

using namespace obvr;
using namespace obvr::game;

namespace {

int g_failures = 0;

// MSVC refuses a constant 0/0 (C2124).
const float kNan = std::numeric_limits<float>::quiet_NaN();

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance = 0.01f) {
	const float d = a - b;
	return d < tolerance && d > -tolerance;
}

bool NearPoint(const NiPoint3& a, const NiPoint3& b, float tolerance = 0.01f) {
	return Near(a.x, b.x, tolerance) && Near(a.y, b.y, tolerance) && Near(a.z, b.z, tolerance);
}

// A walker at the origin facing +y (its right +x), its right shoulder at
// (10, 0, 100), arms of 22 and 15 units (the animation: the upper arm straight
// down, the forearm forward); the player's held forearm before it.
GripInput Standing() {
	GripInput in;
	in.shoulder = NiPoint3{10.0f, 0.0f, 100.0f};
	in.upperLength = 22.0f;
	in.foreLength = 15.0f;
	in.walkerRight = NiPoint3{1.0f, 0.0f, 0.0f};
	in.side = 1.0f;
	in.playerWrist = NiPoint3{5.0f, 30.0f, 95.0f};
	in.playerHandAxis = NiPoint3{0.0f, 1.0f, 0.0f};
	in.animElbow = NiPoint3{10.0f, 0.0f, 78.0f};
	in.animWrist = NiPoint3{10.0f, 15.0f, 78.0f};
	in.weight = 1.0f;
	return in;
}

void TestTarget() {
	std::printf("Where the walker's hand goes\n");
	const GripInput in = Standing();
	const GripPlan plan = PlanGrip(in);
	Check(plan.use, "the forearm in reach: the grip is solved");
	Check(NearPoint(plan.limb.target, NiPoint3{5.0f, 30.0f - kGripBackUnits, 95.0f}),
	      "the hand on the forearm, kGripBackUnits up from the wrist");
	Check(NearPoint(plan.limb.root, in.shoulder), "from the walker's shoulder");
	Check(Near(plan.limb.upperLength, 22.0f) && Near(plan.limb.lowerLength, 15.0f), "with its own bones");
	Check(plan.limb.pole.z < 0.0f, "the elbow down");
	Check(plan.limb.pole.x > 0.0f, "and out on the right arm's side");
	GripInput left = in;
	left.side = -1.0f;
	Check(PlanGrip(left).limb.pole.x < 0.0f, "the left arm's elbow out to the left");
}

void TestRefusals() {
	std::printf("When the grip is given up\n");
	GripInput far = Standing();
	far.playerWrist = NiPoint3{5.0f, 200.0f, 95.0f};  // 200 units: past 2.5 x 37
	const GripPlan farPlan = PlanGrip(far);
	Check(!farPlan.use, "the forearm out of reach: the animation's arm");
	GripInput reaching = Standing();
	reaching.playerWrist = NiPoint3{5.0f, 70.0f, 95.0f};  // 70 units: past the arm, within 2.5 x
	const GripPlan reachPlan = PlanGrip(reaching);
	const LimbSolve reachSolve = SolveLimb(reachPlan.limb);
	Check(reachPlan.use && reachSolve.valid && !reachSolve.reached && reachSolve.stretch == 1.0f,
	      "past the arm's length: the arm reaches straight for it, unstretched, and ends short");
	GripInput none = Standing();
	none.upperLength = 0.0f;
	Check(!PlanGrip(none).use, "bones of no length: nothing laid on");
	GripInput weightless = Standing();
	weightless.weight = 0.0f;
	Check(!PlanGrip(weightless).use, "a weight of zero: the animation's arm");
	GripInput nan = Standing();
	nan.playerWrist.x = kNan;
	Check(!PlanGrip(nan).use, "a wrist that is no number: nothing");
	GripInput nanAxis = Standing();
	nanAxis.playerHandAxis = NiPoint3{0.0f, 0.0f, 0.0f};
	Check(!PlanGrip(nanAxis).use, "no forearm direction: nothing");
}

void TestBlend() {
	std::printf("The weight between the animation and the grip\n");
	GripInput half = Standing();
	half.weight = 0.5f;
	const GripPlan plan = PlanGrip(half);
	const NiPoint3 full = NiPoint3{5.0f, 30.0f - kGripBackUnits, 95.0f};
	const NiPoint3 mid{(full.x + half.animWrist.x) * 0.5f, (full.y + half.animWrist.y) * 0.5f,
	                   (full.z + half.animWrist.z) * 0.5f};
	Check(plan.use && NearPoint(plan.limb.target, mid), "half the weight: the target half way from the animation's wrist");
	GripInput tiny = Standing();
	tiny.weight = 0.001f;
	const GripPlan tinyPlan = PlanGrip(tiny);
	const LimbSolve s = SolveLimb(tinyPlan.limb);
	// The animation's arm, solved back: its own elbow and wrist.
	Check(tinyPlan.use && s.valid && NearPoint(s.joint, tiny.animElbow, 0.5f) && NearPoint(s.end, tiny.animWrist, 0.5f),
	      "a weight near zero: the solve gives back the animation's elbow and wrist");
}

void TestEase() {
	std::printf("The weight easing in and out\n");
	Check(Near(StepGripWeight(0.0f, true, 0.1f), 0.1f / kGripEaseSeconds), "held: grows by dt over the ease");
	Check(Near(StepGripWeight(0.95f, true, 0.1f), 1.0f), "held: never past 1");
	Check(Near(StepGripWeight(1.0f, false, 0.1f), 1.0f - 0.1f / kGripEaseSeconds), "let go: shrinks by dt over the ease");
	Check(Near(StepGripWeight(0.05f, false, 0.1f), 0.0f), "let go: never below 0");
	Check(Near(StepGripWeight(0.5f, true, kNan), 0.5f), "a dt that is no number: unchanged");
	Check(Near(StepGripWeight(0.5f, true, -1.0f), 0.5f), "a negative dt: unchanged");
	Check(Near(StepGripWeight(0.5f, true, 5.0f), 1.0f), "a long frame: straight to the end");
}

void TestSide() {
	std::printf("Which of the walker's arms holds\n");
	const NiPoint3 grip{0.0f, 30.0f, 95.0f};
	Check(WalkerHandFor(NiPoint3{-10.0f, 20.0f, 95.0f}, NiPoint3{10.0f, 10.0f, 80.0f}, grip) == kWalkerLeftHand,
	      "the walker's left hand the nearer: the left holds");
	Check(WalkerHandFor(NiPoint3{-10.0f, 0.0f, 60.0f}, NiPoint3{2.0f, 25.0f, 94.0f}, grip) == kWalkerRightHand,
	      "the walker's right hand the nearer: the right holds");
	const float nan = kNan;
	Check(WalkerHandFor(NiPoint3{nan, 0.0f, 0.0f}, NiPoint3{2.0f, 25.0f, 94.0f}, grip) == kWalkerRightHand,
	      "a left hand that reads as nothing: the right");
	Check(WalkerHandFor(NiPoint3{nan, 0.0f, 0.0f}, NiPoint3{nan, 0.0f, 0.0f}, grip) == kWalkerNoHand,
	      "neither readable: none");
	Check(GripBoneNames(kWalkerLeftHand).upper[6] == 'L' && GripBoneNames(kWalkerRightHand).upper[6] == 'R',
	      "the bone names on that side");
	Check(GripSideSign(kWalkerLeftHand) < 0.0f && GripSideSign(kWalkerRightHand) > 0.0f, "the side's sign for the elbow");
}

void TestForearmMessage() {
	std::printf("'WGHP' to Walkers: where the held forearm is\n");
	const GripForearmMessage msg = ForearmMessageFor(kGripArmRight, NiPoint3{1.5f, -2.0f, 3.25f});
	Check(kWalkersForearmMessage == 0x50484757u, "the type 'WGHP'");
	Check(sizeof(msg) == 16, "16 bytes");
	Check(msg.arm == 2 && msg.x == 1.5f && msg.y == -2.0f && msg.z == 3.25f, "the arm, then x, y, z");
	Check(ForearmMessageFor(kGripArmLeft, NiPoint3{0.0f, 0.0f, 0.0f}).arm == 1, "the left arm: 1");

	std::printf("How often the forearms go to Walkers\n");
	float since = kForearmSendSeconds;
	Check(ForearmSendDue(since, 0.0f), "the first frame: at once");
	Check(!ForearmSendDue(since, 0.05f), "half the interval later: not yet");
	Check(ForearmSendDue(since, 0.06f), "past the interval: again");
	Check(!ForearmSendDue(since, kNan), "a dt that is no number: not sent, the clock kept");
	since = 0.0f;
	Check(ForearmSendDue(since, 5.0f), "a long frame: sent");
	Check(!ForearmSendDue(since, 0.01f), "and the clock starts again");
}

// ---- A walker with a race's build (game/ActorBuildLogic.h).
//
// Oblivion turns an actor's root by its heading times diag(weight, weight,
// height) (TESObjectREFR::MultipleMatrixByRace 0x004D7C50, Actor::Update
// 0x00603CA0); every bone's world is M times a rotation, every place the
// unbuilt skeleton's carried out by M about the root.

struct Race {
	const char* name;
	float weight;
	float height;
};

constexpr Race kRaces[] = {
	{"a male Wood Elf", 0.95f, 0.90f},
	{"a male Nord", 1.10f, 1.06f},
	{"a female Dark Elf", 0.90f, 1.00f},
	{"an Imperial", 1.00f, 1.00f},
};

NiMatrix33 Diagonal(float x, float y, float z) {
	NiMatrix33 m = NiMatrix33::Identity();
	m.data[0][0] = x;
	m.data[1][1] = y;
	m.data[2][2] = z;
	return m;
}

bool SameMatrix(const NiMatrix33& a, const NiMatrix33& b, float tolerance) {
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			if (!Near(a.data[r][c], b.data[r][c], tolerance)) {
				return false;
			}
		}
	}
	return true;
}

bool Identical(const LimbSolve& a, const LimbSolve& b) {
	bool same = a.valid == b.valid && a.reached == b.reached && a.stretch == b.stretch && a.shortUnits == b.shortUnits &&
	            a.joint.x == b.joint.x && a.joint.y == b.joint.y && a.joint.z == b.joint.z && a.end.x == b.end.x &&
	            a.end.y == b.end.y && a.end.z == b.end.z;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			same = same && a.upperRot.data[r][c] == b.upperRot.data[r][c] && a.lowerRot.data[r][c] == b.lowerRot.data[r][c];
		}
	}
	return same;
}

void TestActorBuild() {
	std::printf("The build an actor's root carries\n");
	const NiMatrix33 turn = ik::TurnAbout(NiPoint3{0.0f, 0.0f, 1.0f}, 0.4f);
	const NiMatrix33 pitched = turn * ik::TurnAbout(NiPoint3{1.0f, 0.0f, 0.0f}, 0.15f);
	const ActorBuild woodElf = ActorBuildOf(pitched * Diagonal(0.95f, 0.95f, 0.90f));
	Check(woodElf.built, "a male Wood Elf's root, turned and pitched: a build");
	Check(SameMatrix(woodElf.world, pitched * Diagonal(0.95f, 0.95f, 0.90f) * ik::Transposed(pitched), 1e-5f),
	      "M = R diag(0.95, 0.95, 0.90) R^T");
	Check(Near(Determinant(woodElf.world), 0.95f * 0.95f * 0.90f, 1e-5f), "its determinant the race's, 0.8122");
	Check(SameMatrix(woodElf.world * woodElf.inverse, NiMatrix33::Identity(), 1e-5f), "and its inverse");
	const ActorBuild imperial = ActorBuildOf(turn);
	bool identity = true;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c) {
			identity = identity && imperial.world.data[r][c] == (r == c ? 1.0f : 0.0f);
		}
	}
	Check(!imperial.built && identity, "an Imperial's root (a rotation): no build, the identity exactly");
	Check(!ActorBuildOf(turn * Diagonal(1.00005f, 1.0f, 0.99995f)).built, "within float rounding of a rotation: none");
	Check(!ActorBuildOf(Diagonal(1.0f, 0.0f, 1.0f)).built, "a column of no length: none");
	Check(!ActorBuildOf(Diagonal(kNan, 1.0f, 1.0f)).built, "a number that is none: none");
	const NiPoint3 right = ActorRightOf(turn * Diagonal(0.95f, 0.95f, 0.90f));
	Check(Near(ik::Length(right), 1.0f, 1e-5f) && NearPoint(right, ik::Column(turn, 0), 1e-5f),
	      "the actor's right: the root's first column, unit, the weight taken out");
	Check(NearPoint(ActorRightOf(Diagonal(0.0f, 1.0f, 1.0f)), NiPoint3{1.0f, 0.0f, 0.0f}), "no first column: +x");

	std::printf("Whether a written bone kept its size\n");
	Check(KeepsBuild(0.8122f, 0.8122f) && KeepsBuild(1.0f, 1.005f), "the same determinant, or within 1 %: kept");
	Check(!KeepsBuild(0.8122f, 1.0f), "a Wood Elf's bone written as a rotation: changed");
	Check(!KeepsBuild(1.2826f, 1.6451f), "a Nord's with its build squared: changed");
	Check(KeepsBuild(-1.0f, -1.0f) && !KeepsBuild(-1.0f, 1.0f), "a mirrored one kept; turned back over: changed");
	Check(!KeepsBuild(0.0f, 0.0f) && !KeepsBuild(kNan, 1.0f) && !KeepsBuild(1.0f, kNan), "nothing to judge: not kept");
}

// The walker of Standing() built as `race`: its root at the origin facing +y
// (the root's turn the identity, so M = diag(w, w, h)), its shoulder, elbow and
// wrist the unbuilt ones carried out by M; the arms' lengths measured from
// those places, as WalkerGrip.cpp measures them.
struct BuiltWalker {
	ActorBuild build;
	GripInput in;
	NiPoint3 upperBone;
	NiPoint3 lowerBone;
};

BuiltWalker WalkerBuiltAs(const Race& race) {
	BuiltWalker w;
	const NiMatrix33 m = Diagonal(race.weight, race.weight, race.height);
	w.build = ActorBuildOf(m);
	w.in = Standing();
	w.in.shoulder = m * w.in.shoulder;
	w.in.animElbow = m * w.in.animElbow;
	w.in.animWrist = m * w.in.animWrist;
	w.upperBone = w.in.animElbow - w.in.shoulder;
	w.lowerBone = w.in.animWrist - w.in.animElbow;
	w.in.upperLength = ik::Length(w.upperBone);
	w.in.foreLength = ik::Length(w.lowerBone);
	return w;
}

void TestArmUnderRaceBuild() {
	std::printf("The holding arm of a walker with a race's build\n");
	char what[200];
	for (const Race& race : kRaces) {
		const BuiltWalker w = WalkerBuiltAs(race);
		const GripPlan plan = PlanGrip(w.in);
		const LimbSolve s = SolveGripArm(plan, w.build, w.upperBone, w.lowerBone);
		const float build = race.weight * race.weight * race.height;
		std::snprintf(what, sizeof(what), "%s: solved, the hand on the held forearm", race.name);
		Check(plan.use && s.valid && s.reached && NearPoint(s.end, plan.limb.target), what);
		std::snprintf(what, sizeof(what),
		              "%s: the upper arm and the forearm keep the walker's size (determinants %.4f and %.4f, the "
		              "race's %.4f)",
		              race.name, static_cast<double>(Determinant(s.upperRot)), static_cast<double>(Determinant(s.lowerRot)),
		              static_cast<double>(build));
		Check(KeepsBuild(build, Determinant(s.upperRot)) && KeepsBuild(build, Determinant(s.lowerRot)), what);
		// The forearm's local under the written upper arm: a turn about the
		// elbow's hinge, and the place the skeleton has for it - the upper arm's
		// own length, 22, along its x.
		const NiMatrix33 foreLocal = InverseMatrix(s.upperRot) * s.lowerRot;
		const NiPoint3 elbowLocal = InverseMatrix(s.upperRot) * (s.joint - w.in.shoulder);
		std::snprintf(what, sizeof(what),
		              "%s: the forearm under it a turn (determinant %.4f) at the upper arm's own length (%.2f %.2f "
		              "%.2f, the skeleton's 22 0 0)",
		              race.name, static_cast<double>(Determinant(foreLocal)), static_cast<double>(elbowLocal.x),
		              static_cast<double>(elbowLocal.y), static_cast<double>(elbowLocal.z));
		Check(Near(Determinant(foreLocal), 1.0f, 1e-3f) && NearPoint(elbowLocal, NiPoint3{22.0f, 0.0f, 0.0f}), what);
	}
	const BuiltWalker imperial = WalkerBuiltAs(kRaces[3]);
	const GripPlan plan = PlanGrip(imperial.in);
	Check(Identical(SolveGripArm(plan, imperial.build, imperial.upperBone, imperial.lowerBone), SolveLimb(plan.limb)),
	      "an Imperial: the solve as before, bit for bit");
	GripInput tiny = WalkerBuiltAs(kRaces[0]).in;
	tiny.weight = 0.001f;
	const BuiltWalker woodElf = WalkerBuiltAs(kRaces[0]);
	const LimbSolve back = SolveGripArm(PlanGrip(tiny), woodElf.build, woodElf.upperBone, woodElf.lowerBone);
	Check(back.valid && NearPoint(back.joint, tiny.animElbow, 0.5f) && NearPoint(back.end, tiny.animWrist, 0.5f),
	      "a Wood Elf at a weight near zero: the animation's elbow and wrist back");
}

}  // namespace

int main() {
	TestForearmMessage();
	TestTarget();
	TestRefusals();
	TestBlend();
	TestEase();
	TestSide();
	TestActorBuild();
	TestArmUnderRaceBuild();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
