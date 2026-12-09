// Checks riding by the reins (vr/Reins.h): a grip closed in front of the
// rider takes a rein, elsewhere none; a flick down or the trigger of a rein
// hand is a gait up; the reins moved to a side, or one drawn back past the
// other, turn the horse by their way; both drawn back are a gait down, held a
// stand, and from a stand backing; reins let go coast and then stand; a hand
// at rest carries its rest along; a menu holds everything; off the horse it is
// all forgotten.

#include <cstdio>
#include <limits>

#include "vr/Reins.h"

using namespace obvr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance) { return a - b < tolerance && b - a < tolerance; }

const float kDt = 1.0f / 90.0f;
const float kNaN = std::numeric_limits<float>::quiet_NaN();
const int kRight = 0;
const int kLeft = 1;

// Where a rider's hands are with the reins in them, from the head: a hand's
// width to its side, 35 cm ahead and 40 cm below the eyes.
NiPoint3 Home(int hand) { return NiPoint3{hand == kRight ? 0.12f : -0.12f, 0.35f, -0.40f}; }

// The head a metre and a half over the room's origin: `at` is the hand from the origin.
const NiPoint3 kHead{0.0f, 0.0f, 1.5f};

struct Rider {
	vr::ReinsState state;
	vr::ReinsSettings settings;
	vr::ReinsInput in;
	vr::ReinsVerdict last;

	// The step-1 tests below hold a rein by its grip; TestInHand turns the
	// in-hand mode on itself.
	Rider() {
		settings.inHand = false;
		in.riding = true;
		in.live = true;
		in.dt = kDt;
		for (int i = 0; i < 2; ++i) {
			in.hand[i].tracked = true;
			Put(i, Home(i));
		}
	}
	void Put(int hand, const NiPoint3& fromHead) {
		in.hand[hand].fromHead = fromHead;
		in.hand[hand].at = fromHead + kHead;
	}
	void Move(int hand, const NiPoint3& by) { Put(hand, in.hand[hand].fromHead + by); }
	vr::ReinsVerdict Step() {
		last = vr::StepReins(state, settings, in);
		return last;
	}
	vr::ReinsVerdict Run(float seconds) {
		for (float t = 0.0f; t < seconds; t += in.dt) {
			Step();
		}
		return last;
	}
	void Take(int hand) {
		in.hand[hand].grip = true;
		Step();
	}
	void TakeBoth() {
		in.hand[kRight].grip = true;
		in.hand[kLeft].grip = true;
		Step();
	}
	// The trigger pulled and let go: a spur.
	vr::ReinsVerdict Spur(int hand) {
		in.hand[hand].trigger = 1.0f;
		const vr::ReinsVerdict v = Step();
		in.hand[hand].trigger = 0.0f;
		Step();
		return v;
	}
};

void TestTake() {
	std::printf("taking a rein\n");
	Rider r;
	vr::ReinsVerdict v = r.Step();
	Check(!v.holding && !v.forward && !v.left && !v.right && !v.back, "open hands on a horse hold nothing and ask nothing");
	Check(v.turnShare == 1.0f, "and the horse turns at the game's own rate");
	r.in.hand[kRight].grip = true;
	v = r.Step();
	Check(v.holding && v.tookNow[kRight] && !v.tookNow[kLeft], "the right grip closed in front of the rider takes a rein");
	Check(v.gait == vr::ReinsGait::Stand && !v.forward, "taking a rein moves nothing");
	v = r.Step();
	Check(v.holding && !v.tookNow[kRight], "taken once");
	r.in.hand[kLeft].grip = true;
	v = r.Step();
	Check(v.tookNow[kLeft] && r.state.hand[kLeft].holding && r.state.hand[kRight].holding, "the left hand takes the other");
	r.in.hand[kRight].grip = false;
	v = r.Step();
	Check(v.letGoNow[kRight] && v.holding, "the right let go, the left still holds");
	r.in.hand[kLeft].grip = false;
	v = r.Step();
	Check(v.letGoNow[kLeft] && !v.holding, "both let go: nothing held");
}

void TestZone() {
	std::printf("where a rein is\n");
	struct Case {
		NiPoint3 at;
		bool takes;
		const char* what;
	};
	const Case cases[] = {
		{{0.12f, 0.35f, -0.40f}, true, "in front of the belly: taken"},
		{{0.12f, 0.05f, -0.40f}, false, "at the body, not ahead of it: none"},
		{{0.12f, 0.90f, -0.40f}, false, "an arm's length and more ahead: none"},
		{{0.55f, 0.35f, -0.40f}, false, "far out to the side: none"},
		{{-0.55f, 0.35f, -0.40f}, false, "far out to the other side: none"},
		{{0.12f, 0.35f, -0.05f}, false, "at the height of the eyes: none"},
		{{0.12f, 0.35f, -1.10f}, false, "down at the knee: none"},
		{{0.12f, -0.30f, -0.40f}, false, "behind the rider: none"},
		{{kNaN, 0.35f, -0.40f}, false, "a place that is no number: none"},
	};
	for (const Case& c : cases) {
		Rider r;
		r.Put(kRight, c.at);
		r.in.hand[kRight].grip = true;
		Check(r.Step().holding == c.takes, c.what);
	}
	Rider r;
	r.Put(kRight, NiPoint3{0.55f, 0.35f, -0.40f});
	r.in.hand[kRight].grip = true;
	r.Step();
	r.Put(kRight, Home(kRight));
	Check(!r.Step().holding, "a grip closed elsewhere and brought to the reins takes none: it has to close there");
	Rider untracked;
	untracked.in.hand[kRight].tracked = false;
	untracked.in.hand[kRight].grip = true;
	Check(!untracked.Step().holding, "an untracked hand takes none");
}

void TestSpurByTrigger() {
	std::printf("the trigger spurs\n");
	Rider r;
	vr::ReinsVerdict v = r.Spur(kRight);
	Check(!v.spurNow && v.gait == vr::ReinsGait::Stand, "the trigger of a hand with no rein is no spur");
	r.Take(kRight);
	v = r.Spur(kRight);
	Check(v.spurNow && v.gait == vr::ReinsGait::Walk, "the rein hand's trigger: a walk");
	Check(v.forward && !v.run && !v.back, "the walk is the forward key without the run");
	v = r.Run(0.5f);
	Check(v.forward && !v.run && !v.spurNow, "and it walks on with nothing done");
	v = r.Spur(kRight);
	Check(v.spurNow && v.gait == vr::ReinsGait::Gallop && v.forward && v.run, "again: the gallop, forward with the run");
	v = r.Spur(kRight);
	Check(v.spurNow && v.gait == vr::ReinsGait::Gallop && v.effort > 0.7f, "a third: a faster gallop");
	r.Spur(kRight);
	r.Spur(kRight);
	v = r.Spur(kRight);
	Check(v.spurNow && v.effort <= 1.0f && Near(v.effort, 1.0f, 0.01f) && Near(v.pace, 1.0f, 0.01f), "spurred on and on: the full gallop, never more");
	Rider held;
	held.in.hand[kRight].trigger = 1.0f;
	held.Step();
	held.Take(kRight);
	Check(held.Run(0.3f).gait == vr::ReinsGait::Stand, "a trigger held from before the rein was taken is no spur");
	Rider other;
	other.Take(kRight);
	Check(!other.Spur(kLeft).spurNow, "the trigger of the hand without a rein is no spur");
}

// A flick: the hand snapped down by `drop` metres within `seconds`, then still.
vr::ReinsVerdict Flick(Rider& r, int hand, float drop, float seconds) {
	bool spurred = false;
	const int frames = static_cast<int>(seconds / r.in.dt + 0.5f);
	for (int i = 0; i < frames; ++i) {
		r.Move(hand, NiPoint3{0.0f, 0.0f, -drop / static_cast<float>(frames)});
		spurred = r.Step().spurNow || spurred;
	}
	for (int i = 0; i < 6; ++i) {
		spurred = r.Step().spurNow || spurred;
	}
	vr::ReinsVerdict v = r.last;
	v.spurNow = spurred;
	return v;
}

void TestSpurByFlick() {
	std::printf("a flick spurs\n");
	Rider r;
	r.Take(kLeft);
	vr::ReinsVerdict v = Flick(r, kLeft, 0.15f, 0.08f);
	Check(v.spurNow && v.forward && v.effort > vr::kReinsSpurLeast, "the rein hand snapped down 15 cm and stopped: spurred on");
	const float first = v.effort;
	// The hand comes back up, slowly and then fast: no spur.
	for (int i = 0; i < 9; ++i) {
		r.Move(kLeft, NiPoint3{0.0f, 0.0f, 0.15f / 9.0f});
		r.Step();
	}
	Check(r.last.effort <= first && !r.last.spurNow, "the hand raised again is no spur");
	v = Flick(r, kLeft, 0.12f, 0.06f);
	Check(v.spurNow && v.gait == vr::ReinsGait::Gallop && v.effort > first, "a second flick: faster, a gallop");

	Rider slow;
	slow.Take(kRight);
	Check(!Flick(slow, kRight, 0.15f, 0.5f).spurNow, "the hand lowered slowly (0.3 m/s) is no flick");
	Rider tiny;
	tiny.Take(kRight);
	Check(!Flick(tiny, kRight, 0.02f, 0.011f).spurNow, "a twitch of 2 cm is no flick");
	Rider longWay;
	longWay.Take(kRight);
	Check(!Flick(longWay, kRight, 0.80f, 0.5f).spurNow, "a hand dropped fast for half a second is no flick: it never stopped in time");
	Rider free;
	Check(!Flick(free, kRight, 0.15f, 0.08f).spurNow, "a hand with no rein flicks nothing");
	Rider sideways;
	sideways.Take(kRight);
	for (int i = 0; i < 7; ++i) {
		sideways.Move(kRight, NiPoint3{0.02f, 0.0f, 0.0f});
		sideways.Step();
	}
	Check(sideways.Run(0.1f).gait == vr::ReinsGait::Stand, "a hand snapped sideways is no flick");
}

void TestSteer() {
	std::printf("steering\n");
	Rider r;
	r.Take(kRight);
	r.Spur(kRight);
	vr::ReinsVerdict v = r.Step();
	Check(!v.left && !v.right && v.turnShare == 1.0f, "the hand at its rest: straight on");
	r.Move(kRight, NiPoint3{0.03f, 0.0f, 0.0f});
	v = r.Step();
	Check(!v.left && !v.right, "3 cm to the side is inside the dead zone");
	r.Move(kRight, NiPoint3{0.09f, 0.0f, 0.0f});
	v = r.Step();
	Check(v.right && !v.left && v.forward, "12 cm to the right: turning right, still walking");
	Check(v.turnShare > 0.4f && v.turnShare < 0.6f, "at half the reins' way: half the turn");
	r.Move(kRight, NiPoint3{0.20f, 0.0f, 0.0f});
	v = r.Step();
	Check(v.right && v.turnShare == 1.0f, "past the reins' way: the full turn, no more");
	r.Put(kRight, Home(kRight) + NiPoint3{-0.20f, 0.0f, 0.0f});
	v = r.Step();
	Check(v.left && !v.right && v.turnShare == 1.0f, "20 cm to the left: the full turn left");
	r.Put(kRight, Home(kRight) + NiPoint3{0.045f, 0.0f, 0.0f});
	v = r.Step();
	Check(v.right && Near(v.turnShare, vr::kReinsLeastTurnShare, 0.05f), "just past the dead zone: the least turn");

	std::printf("steering, two hands\n");
	Rider two;
	two.TakeBoth();
	two.Move(kRight, NiPoint3{0.12f, 0.0f, 0.0f});
	two.Move(kLeft, NiPoint3{0.12f, 0.0f, 0.0f});
	v = two.Step();
	Check(v.right && Near(v.steer, 0.5f, 0.06f), "both hands 12 cm to the right: as one hand's 12 cm");
	two.Put(kRight, Home(kRight) + NiPoint3{0.0f, -0.20f, 0.0f});
	two.Put(kLeft, Home(kLeft));
	v = two.Step();
	Check(v.right && !v.left, "the right rein drawn back alone: turning right");
	Check(v.steer == 1.0f && v.turnShare == 1.0f, "one rein 20 cm back past the other: the full turn, as 20 cm to a side");
	two.Put(kRight, Home(kRight) + NiPoint3{0.0f, -0.12f, 0.0f});
	v = two.Step();
	Check(v.right && Near(v.steer, 0.5f, 0.06f), "one rein 12 cm back: half the turn");
	two.Put(kRight, Home(kRight) + NiPoint3{0.0f, -0.20f, 0.0f});
	v = two.Step();
	Check(!v.slowedNow && two.state.gait == vr::ReinsGait::Stand && !v.back, "and that is no pull on both reins");
	two.Put(kRight, Home(kRight));
	two.Put(kLeft, Home(kLeft) + NiPoint3{0.0f, -0.20f, 0.0f});
	v = two.Step();
	Check(v.left && !v.right, "the left rein drawn back alone: turning left");
	two.Put(kRight, Home(kRight) + NiPoint3{0.10f, 0.0f, 0.0f});
	two.Put(kLeft, Home(kLeft) + NiPoint3{-0.10f, 0.0f, 0.0f});
	v = two.Step();
	Check(!v.left && !v.right, "the hands spread apart: straight on");

	Rider stand;
	stand.Take(kRight);
	stand.Move(kRight, NiPoint3{0.15f, 0.0f, 0.0f});
	v = stand.Step();
	Check(v.right && !v.forward, "at a stand the reins turn the horse on the spot");
}

void TestPull() {
	std::printf("the reins drawn back\n");
	const float settle = vr::kReinsSpurGiveSeconds + 0.1f;  // a spur's give over
	const float dwell = vr::kReinsPullDwellSeconds + 0.05f;  // a pull counted
	Rider r;
	r.TakeBoth();
	r.Spur(kRight);
	r.Spur(kRight);
	Check(r.last.gait == vr::ReinsGait::Gallop, "galloping");
	r.Run(settle);
	r.Move(kRight, NiPoint3{0.0f, -0.05f, 0.0f});
	r.Move(kLeft, NiPoint3{0.0f, -0.05f, 0.0f});
	vr::ReinsVerdict v = r.Run(0.5f);
	Check(v.gait == vr::ReinsGait::Gallop && !r.state.pulling, "5 cm back is inside the dead zone, however long");
	r.Move(kRight, NiPoint3{0.0f, -0.07f, 0.0f});
	r.Move(kLeft, NiPoint3{0.0f, -0.07f, 0.0f});
	v = r.Step();
	Check(!r.state.pulling && v.gait == vr::ReinsGait::Gallop, "12 cm back, the first frame: nothing yet");
	v = r.Run(vr::kReinsPullDwellSeconds * 0.5f);
	Check(!r.state.pulling, "half the dwell: still no pull");
	const float before = v.effort;
	v = r.Run(vr::kReinsPullDwellSeconds * 0.5f + 0.1f);
	Check(r.state.pulling && v.effort < before - 0.03f && v.forward, "held for the dwell: the horse slows");
	v = r.Run(0.3f);
	Check(v.gait == vr::ReinsGait::Walk && v.forward && !v.run, "held on: the gallop comes down to a walk");
	r.Put(kRight, Home(kRight));
	r.Put(kLeft, Home(kLeft));
	const float slowed = r.Step().effort;
	v = r.Run(2.0f);
	Check(v.gait == vr::ReinsGait::Walk && Near(v.effort, slowed, 0.001f), "eased: it walks on at the pace it was slowed to");
	r.Move(kRight, NiPoint3{0.0f, -0.12f, 0.0f});
	r.Move(kLeft, NiPoint3{0.0f, -0.12f, 0.0f});
	v = r.Run(dwell + 0.4f);
	Check(v.gait == vr::ReinsGait::Stand && !v.forward && v.effort == 0.0f, "drawn back again and held: the horse stands");
	v = r.Run(3.0f);
	Check(!v.back && v.gait == vr::ReinsGait::Stand, "the same pull held on never backs the horse");
	// Eased and drawn back again at the stand: backing.
	r.Put(kRight, Home(kRight));
	r.Put(kLeft, Home(kLeft));
	v = r.Step();
	Check(!v.back, "the reins eased");
	r.Move(kRight, NiPoint3{0.0f, -0.12f, 0.0f});
	r.Move(kLeft, NiPoint3{0.0f, -0.12f, 0.0f});
	v = r.Run(vr::kReinsBackHoldSeconds * 0.5f);
	Check(!v.back, "drawn back again at the stand, half the time: not backing yet");
	v = r.Run(vr::kReinsBackHoldSeconds * 0.6f + dwell);
	Check(v.back && !v.forward && !v.run, "held: the horse backs");
	v = r.Spur(kRight);
	Check(v.spurNow && v.gait == vr::ReinsGait::Walk && !v.back, "a spur is heard with the reins drawn back: it walks");
	v = r.Run(settle + 1.5f);
	Check(v.gait == vr::ReinsGait::Walk && v.forward && !v.back,
	      "and the reins are given: held where the spur found them, they pull nothing");
	r.Move(kRight, NiPoint3{0.0f, -0.10f, 0.0f});
	r.Move(kLeft, NiPoint3{0.0f, -0.10f, 0.0f});
	v = r.Run(dwell + 0.6f);
	Check(v.gait == vr::ReinsGait::Stand, "drawn back from there: the walk stops");

	std::printf("the pull slows by how far it is drawn\n");
	float left[2] = {0.0f, 0.0f};
	const float drawn[2] = {0.08f, 0.15f};
	for (int i = 0; i < 2; ++i) {
		Rider p;
		p.TakeBoth();
		for (int k = 0; k < 4; ++k) {
			p.Spur(kRight);
		}
		p.Run(settle);
		p.Move(kRight, NiPoint3{0.0f, -drawn[i], 0.0f});
		p.Move(kLeft, NiPoint3{0.0f, -drawn[i], 0.0f});
		left[i] = p.Run(dwell + 0.3f).effort;
	}
	Check(left[0] > left[1] + 0.2f && left[1] > 0.0f, "8 cm back for a moment takes less off a full gallop than 15 cm");

	std::printf("the pull's ease\n");
	Rider ease;
	ease.Take(kRight);
	ease.Spur(kRight);
	ease.Spur(kRight);
	ease.Run(settle);
	ease.Move(kRight, NiPoint3{0.0f, -0.10f, 0.0f});
	ease.Run(dwell);
	Check(ease.state.pulling, "one hand holds both reins: drawn back it pulls");
	ease.Put(kRight, Home(kRight) + NiPoint3{0.0f, -0.06f, 0.0f});
	ease.Step();
	ease.Put(kRight, Home(kRight) + NiPoint3{0.0f, -0.10f, 0.0f});
	ease.Step();
	Check(ease.state.pulling, "a pull wavering between its two thresholds is one pull");
	ease.Put(kRight, Home(kRight));
	ease.Step();
	ease.Put(kRight, Home(kRight) + NiPoint3{0.0f, -0.10f, 0.0f});
	ease.Step();
	Check(!ease.state.pulling, "eased fully and drawn again, the first frame: no pull yet");
	ease.Run(dwell);
	Check(ease.state.pulling, "held for the dwell: it pulls again");

	Rider one;
	one.TakeBoth();
	one.Spur(kLeft);
	one.Move(kLeft, NiPoint3{0.0f, -0.15f, 0.0f});
	Check(one.Run(1.5f).gait == vr::ReinsGait::Walk, "with both hands on the reins, one drawn back alone never slows");
}

// The pace is fluid (Nadi, 2026-12-09): how hard a spur is, the ease to a cruise, the gait and the game's pace for it.
void TestPace() {
	std::printf("the fluid pace\n");
	Rider r;
	r.Take(kLeft);
	vr::ReinsVerdict v = r.Spur(kLeft);
	Check(Near(v.effort, vr::kReinsSpurLeast, 0.001f) && v.gait == vr::ReinsGait::Walk, "the trigger from a stand: a slow walk");
	Check(v.pace > 0.8f && v.pace < 1.0f, "the walk a little under its own pace");
	v = r.Run(vr::kReinsSpurFadeSeconds + 1.0f);
	Check(Near(v.effort, vr::kReinsSpurLeast * vr::kReinsCruiseShare, 0.002f) && v.gait == vr::ReinsGait::Walk,
	      "eight seconds on: eased to the cruise, 0.7 of where the spur took it");
	v = r.Run(5.0f);
	Check(Near(v.effort, vr::kReinsSpurLeast * vr::kReinsCruiseShare, 0.002f), "and it stays there");
	// A light flick and a hard one.
	Rider light;
	light.Take(kLeft);
	v = Flick(light, kLeft, 0.15f, 0.12f);  // 1.25 m/s
	const float lightEffort = v.effort;
	Rider hard;
	hard.Take(kLeft);
	v = Flick(hard, kLeft, 0.30f, 0.08f);  // 3.75 m/s
	Check(lightEffort < 0.35f && lightEffort >= vr::kReinsSpurLeast - 0.01f, "a light flick from a stand: a walk");
	Check(v.effort > 0.95f && v.gait == vr::ReinsGait::Gallop && v.run && v.pace > 0.95f,
	      "the hardest flick from a stand: the full gallop at once");
	// The gallop's pace never under its least; the gait's two thresholds.
	using vr::reins_detail::GaitFor;
	using vr::reins_detail::PaceFor;
	Check(GaitFor(vr::ReinsGait::Stand, 0.0f) == vr::ReinsGait::Stand && GaitFor(vr::ReinsGait::Gallop, -1.0f) == vr::ReinsGait::Stand,
	      "no effort: a stand");
	Check(GaitFor(vr::ReinsGait::Walk, 0.30f) == vr::ReinsGait::Walk && GaitFor(vr::ReinsGait::Walk, 0.31f) == vr::ReinsGait::Gallop,
	      "a walk becomes a gallop over 0.30");
	Check(GaitFor(vr::ReinsGait::Gallop, 0.28f) == vr::ReinsGait::Gallop && GaitFor(vr::ReinsGait::Gallop, 0.25f) == vr::ReinsGait::Walk,
	      "a gallop stays one down to 0.26");
	Check(Near(PaceFor(vr::ReinsGait::Gallop, 0.28f), vr::kReinsGallopPaceLeast, 0.001f) &&
	          Near(PaceFor(vr::ReinsGait::Gallop, 1.0f), 1.0f, 0.001f) && Near(PaceFor(vr::ReinsGait::Gallop, 0.65f), 0.8f, 0.001f),
	      "the gallop's pace: 0.6 at its slowest, its own at the full effort, halfway between");
	Check(Near(PaceFor(vr::ReinsGait::Walk, 0.30f), 1.0f, 0.001f) && Near(PaceFor(vr::ReinsGait::Walk, 0.0001f), vr::kReinsWalkPaceLeast, 0.01f) &&
	          Near(PaceFor(vr::ReinsGait::Stand, 0.0f), 1.0f, 0.001f),
	      "the walk's pace: its own at the walk's top, 0.35 at the least; a stand's is the game's own");
}

// The whip's way back and forth is no pull (Nadi's ride of 2026-12-09).
void TestWhip() {
	std::printf("the whip is no pull\n");
	Rider r;
	r.TakeBoth();
	r.Spur(kRight);
	r.Run(vr::kReinsSpurGiveSeconds + 0.1f);
	Check(r.last.gait == vr::ReinsGait::Walk, "walking");
	// The wind-up: both hands 10 cm back for 0.15 s, then home again.
	r.Move(kRight, NiPoint3{0.0f, -0.10f, 0.0f});
	r.Move(kLeft, NiPoint3{0.0f, -0.10f, 0.0f});
	vr::ReinsVerdict v = r.Run(0.15f);
	r.Put(kRight, Home(kRight));
	r.Put(kLeft, Home(kLeft));
	v = r.Run(0.3f);
	Check(v.gait == vr::ReinsGait::Walk, "10 cm back for 0.15 s and home again: the walk goes on");
	// The spur, and straight after it the hands 12 cm back and held there.
	v = r.Spur(kRight);
	Check(v.spurNow && v.gait == vr::ReinsGait::Gallop, "the spur: a gallop");
	r.Move(kRight, NiPoint3{0.0f, -0.12f, 0.0f});
	r.Move(kLeft, NiPoint3{0.0f, -0.12f, 0.0f});
	v = r.Run(2.0f);
	Check(v.gait == vr::ReinsGait::Gallop && v.run, "the hands 12 cm back right after the spur, and kept there: no gait lost");
	Check(v.pull < 0.02f, "the reins were given: their rest is where the hands came to");
	// Steering is kept through the give: the right hand 10 cm to the right before the spur.
	Rider steer;
	steer.TakeBoth();
	steer.Move(kRight, NiPoint3{0.10f, 0.0f, 0.0f});
	steer.Move(kLeft, NiPoint3{0.10f, 0.0f, 0.0f});
	v = steer.Spur(kRight);
	v = steer.Run(0.3f);
	Check(v.right && v.steer > 0.2f, "the hands held to a side through a spur still steer");
}

void TestCoast() {
	std::printf("reins let go\n");
	Rider r;
	r.Take(kRight);
	r.Spur(kRight);
	r.Spur(kRight);
	r.in.hand[kRight].grip = false;
	vr::ReinsVerdict v = r.Step();
	Check(!v.holding && v.gait == vr::ReinsGait::Gallop && v.forward && v.run, "let go: the horse gallops on");
	v = r.Run(r.settings.coastSeconds - 0.3f);
	Check(v.gait == vr::ReinsGait::Gallop, "and on, short of the coast's time");
	v = r.Run(0.5f);
	Check(v.forward && v.effort < 0.45f, "then it eases");
	v = r.Run(1.0f);
	Check(v.gait == vr::ReinsGait::Stand && !v.forward && !v.run && v.stoppedNow == false, "to a stand");
	Rider again;
	again.Take(kRight);
	again.Spur(kRight);
	again.in.hand[kRight].grip = false;
	again.Run(again.settings.coastSeconds - 0.3f);
	again.in.hand[kRight].grip = true;
	again.Step();
	again.in.hand[kRight].grip = false;
	Check(again.Run(again.settings.coastSeconds - 0.3f).gait == vr::ReinsGait::Walk, "a rein taken up again starts the coast anew");
	Rider none;
	none.settings.coastSeconds = 0.0f;
	none.Take(kRight);
	none.Spur(kRight);
	none.in.hand[kRight].grip = false;
	Check(none.Step().effort < vr::kReinsSpurLeast, "no coast set: let go eases at once");
	Check(none.Run(0.6f).gait == vr::ReinsGait::Stand, "to a stand");
	Rider bad;
	bad.settings.coastSeconds = kNaN;
	bad.Take(kRight);
	bad.Spur(kRight);
	bad.in.hand[kRight].grip = false;
	Check(bad.Run(0.6f).gait == vr::ReinsGait::Stand, "a coast that is no number is none");
}

void TestRestFollows() {
	std::printf("a hand at rest\n");
	Rider r;
	r.Take(kRight);
	// The hand wanders 1 cm in a second, for eight seconds: 8 cm in all.
	for (int i = 0; i < 8 * 90; ++i) {
		r.Move(kRight, NiPoint3{0.01f * kDt, -0.01f * kDt, 0.0f});
		r.Step();
	}
	Check(!r.last.left && !r.last.right && !r.last.slowedNow && r.state.gait == vr::ReinsGait::Stand,
	      "a hand drifting 8 cm in eight seconds steers and slows nothing: its rest goes with it");
	const NiPoint3 moved = r.state.hand[kRight].rest - (Home(kRight) + kHead);
	Check(moved.x > 0.05f && moved.y < -0.05f, "the rest followed the hand");
	r.Move(kRight, NiPoint3{0.12f, 0.0f, 0.0f});
	const NiPoint3 before = r.state.hand[kRight].rest;
	r.Run(2.0f);
	Check(r.last.right, "a hand moved 12 cm at once steers");
	Check(Near(r.state.hand[kRight].rest.x, before.x, 0.001f), "and its rest stays while it steers");
}

void TestTracking() {
	std::printf("tracking lost\n");
	Rider r;
	r.Take(kRight);
	r.Spur(kRight);
	r.in.hand[kRight].tracked = false;
	r.in.hand[kRight].grip = false;
	vr::ReinsVerdict v = r.Run(1.0f);
	Check(r.state.hand[kRight].holding && !v.letGoNow[kRight], "an untracked hand keeps its rein");
	Check(v.forward && v.gait == vr::ReinsGait::Walk, "and the horse walks on");
	Check(r.Run(r.settings.coastSeconds + 1.0f).gait == vr::ReinsGait::Stand, "with no tracked hand on a rein it coasts to a stand");
	r.in.hand[kRight].tracked = true;
	r.in.hand[kRight].grip = true;
	r.Put(kRight, Home(kRight) + NiPoint3{0.30f, 0.0f, -0.30f});
	v = r.Step();
	Check(!v.spurNow, "the hand found again somewhere else is no flick");
	r.in.hand[kRight].grip = false;
	Check(r.Step().letGoNow[kRight], "found again and open: let go");
	Rider nan;
	nan.Take(kRight);
	nan.in.hand[kRight].at = NiPoint3{kNaN, 0.0f, 0.0f};
	v = nan.Step();
	Check(!v.left && !v.right && v.turnShare == 1.0f && v.steer == 0.0f, "a place that is no number steers nothing");
}

void TestGates() {
	std::printf("the menu and the dismount\n");
	Rider r;
	r.Take(kRight);
	r.Spur(kRight);
	r.Move(kRight, NiPoint3{0.15f, 0.0f, 0.0f});
	r.in.live = false;
	vr::ReinsVerdict v = r.Run(r.settings.coastSeconds + 2.0f);
	Check(!v.forward && !v.right && v.turnShare == 1.0f, "a menu up: no keys from the reins");
	Check(v.holding && v.gait == vr::ReinsGait::Walk, "and the rein and the gait are kept through it");
	r.in.live = true;
	v = r.Step();
	Check(v.forward && v.right, "the menu gone: walking and turning as before");
	r.in.riding = false;
	v = r.Step();
	Check(!v.holding && !v.forward && v.gait == vr::ReinsGait::Stand && v.letGoNow[kRight], "off the horse: all forgotten");
	r.in.riding = true;
	v = r.Step();
	Check(!v.holding && !v.tookNow[kRight], "mounting with the grip still closed takes no rein: it has to close again");
	r.in.hand[kRight].grip = false;
	r.Step();
	r.Put(kRight, Home(kRight));
	r.in.hand[kRight].grip = true;
	Check(r.Step().tookNow[kRight], "opened and closed again: taken");

	Rider off;
	off.settings.enabled = false;
	off.in.hand[kRight].grip = true;
	Check(!off.Step().holding, "the setting off: no reins");
	Rider turnedOff;
	turnedOff.Take(kRight);
	turnedOff.Spur(kRight);
	turnedOff.settings.enabled = false;
	v = turnedOff.Step();
	Check(!v.holding && !v.forward && v.gait == vr::ReinsGait::Stand, "the setting turned off in the saddle: the reins are gone");

	Rider stopped;
	stopped.Take(kRight);
	stopped.in.dt = 0.0f;
	stopped.Move(kRight, NiPoint3{0.0f, 0.0f, -0.20f});
	Check(!stopped.Step().spurNow, "a frame of no time is no flick");
	stopped.in.dt = kNaN;
	stopped.Move(kRight, NiPoint3{0.0f, 0.0f, -0.20f});
	Check(!stopped.Step().spurNow, "a frame whose time is no number neither");
}

void TestGate() {
	std::printf("when the reins are on\n");
	vr::ReinsGate g;
	g.fullVr = true;
	g.inWorld = true;
	g.riding = true;
	Check(vr::ReinsRiding(g), "Full VR, in the world, on a horse: riding by the reins");
	Check(vr::ReinsLive(g), "and live");
	g.menuUp = true;
	Check(vr::ReinsRiding(g) && !vr::ReinsLive(g), "a menu up: still riding, not live");
	g.menuUp = false;
	g.flyCam = true;
	Check(vr::ReinsRiding(g) && !vr::ReinsLive(g), "the fly camera: not live");
	g.flyCam = false;
	g.riding = false;
	Check(!vr::ReinsRiding(g) && !vr::ReinsLive(g), "on foot: neither");
	g.riding = true;
	g.fullVr = false;
	Check(!vr::ReinsRiding(g), "without Full VR: none");
	g.fullVr = true;
	g.inWorld = false;
	Check(!vr::ReinsRiding(g), "not in the world: none");
}

void TestAxes() {
	std::printf("the horse's axes\n");
	// Heading 0 is north (+y), 90 degrees east (+x): clockwise from north.
	NiPoint3 a = vr::ReinsHorseAxes(NiPoint3{0.0f, 2.0f, 0.5f}, 0.0f);
	Check(Near(a.x, 0.0f, 1e-4f) && Near(a.y, 2.0f, 1e-4f) && Near(a.z, 0.5f, 1e-4f), "heading north: north is ahead");
	a = vr::ReinsHorseAxes(NiPoint3{2.0f, 0.0f, 0.0f}, 0.0f);
	Check(Near(a.x, 2.0f, 1e-4f) && Near(a.y, 0.0f, 1e-4f), "heading north: east is to the right");
	a = vr::ReinsHorseAxes(NiPoint3{2.0f, 0.0f, 0.0f}, 1.5707963f);
	Check(Near(a.x, 0.0f, 1e-4f) && Near(a.y, 2.0f, 1e-4f), "heading east: east is ahead");
	a = vr::ReinsHorseAxes(NiPoint3{0.0f, 2.0f, 0.0f}, 1.5707963f);
	Check(Near(a.x, -2.0f, 1e-4f) && Near(a.y, 0.0f, 1e-4f), "heading east: north is to the left");
}

void TestTurnShare() {
	std::printf("the horse's turn\n");
	Check(vr::HorseTurnDelta(0.02f, 1.0f) == 0.02f, "the full share: the game's turn");
	Check(Near(vr::HorseTurnDelta(-0.02f, 0.5f), -0.01f, 1e-6f), "half the share: half the turn, its sense kept");
	Check(vr::HorseTurnDelta(0.02f, 0.0f) == 0.0f, "no share: no turn");
	Check(vr::HorseTurnDelta(0.02f, 3.0f) == 0.02f, "a share over 1 is 1");
	Check(vr::HorseTurnDelta(0.02f, -1.0f) == 0.0f, "a share under 0 is 0");
	Check(vr::HorseTurnDelta(0.02f, kNaN) == 0.02f, "a share that is no number: the game's turn");
}

}  // namespace

// In hand (ReinsInHand): the reins put into both hands once the mount is over,
// kept without the grip, a grip pressed lets one go, pressed in front takes it
// again, put in once a mount.
void TestInHand() {
	std::printf("the reins in hand\n");
	Rider r;
	r.settings.inHand = true;
	vr::ReinsVerdict v = r.Run(vr::kReinsInHandAfterSeconds - 0.1f);
	Check(!v.holding, "not before the mount is over");
	bool given = false;
	bool both = false;
	for (int f = 0; f < 30 && !v.holding; ++f) {
		v = r.Step();
		given = v.givenNow[kRight] && v.givenNow[kLeft] && v.tookNow[kRight] && v.tookNow[kLeft];
		both = v.holding;
	}
	Check(both && given, "then both reins are put into the hands, said as put in, not taken");
	Check(!r.in.hand[kRight].grip && !r.in.hand[kLeft].grip, "with both grips open");
	v = r.Run(3.0f);
	Check(v.holding && r.state.hand[kRight].holding && r.state.hand[kLeft].holding, "and they stay there with the grips open");
	Check(v.gait == vr::ReinsGait::Stand && !v.forward && !v.left && !v.right, "being put in moves nothing");
	v = r.Spur(kRight);
	Check(v.spurNow && v.gait == vr::ReinsGait::Walk, "the trigger spurs with the grip open");
	r.in.hand[kRight].grip = true;
	v = r.Step();
	Check(v.letGoNow[kRight] && !r.state.hand[kRight].holding && r.state.hand[kLeft].holding,
	      "a grip pressed lets that rein go, the other stays");
	v = r.Step();
	Check(!v.tookNow[kRight] && !r.state.hand[kRight].holding, "the grip still held takes it not back");
	r.in.hand[kRight].grip = false;
	v = r.Run(3.0f);
	Check(!r.state.hand[kRight].holding, "a rein let go is not put in again this mount");
	r.in.hand[kRight].grip = true;
	v = r.Step();
	Check(v.tookNow[kRight] && !v.givenNow[kRight] && r.state.hand[kRight].holding, "a grip pressed in front takes it again");
	r.in.hand[kRight].grip = false;
	v = r.Run(1.0f);
	Check(r.state.hand[kRight].holding, "and keeps it with the grip open");
	r.in.hand[kRight].grip = true;
	r.Step();
	r.in.hand[kRight].grip = false;
	r.Put(kRight, NiPoint3{0.6f, 0.0f, 0.0f});
	r.Step();
	r.in.hand[kRight].grip = true;
	v = r.Step();
	Check(!v.tookNow[kRight] && !r.state.hand[kRight].holding, "a grip pressed out of reach takes nothing");

	Rider early;
	early.settings.inHand = true;
	early.in.hand[kRight].grip = true;
	v = early.Step();
	Check(v.tookNow[kRight] && !v.givenNow[kRight], "a rein taken before the mount is over is taken");
	early.in.hand[kRight].grip = false;
	int putIn = 0;
	for (float t = 0.0f; t < vr::kReinsInHandAfterSeconds + 0.5f; t += kDt) {
		v = early.Step();
		putIn += v.givenNow[kRight] ? 1 : 0;
		putIn += v.givenNow[kLeft] ? 10 : 0;
	}
	Check(putIn == 10 && early.state.hand[kRight].holding && early.state.hand[kLeft].holding,
	      "then only the other hand is put in; the taken one keeps its rein");

	Rider menu;
	menu.settings.inHand = true;
	menu.in.live = false;
	v = menu.Run(5.0f);
	Check(!menu.state.hand[kRight].holding && !menu.state.hand[kLeft].holding, "a menu holds the clock: nothing put in");
	menu.in.live = true;
	v = menu.Run(vr::kReinsInHandAfterSeconds - 0.1f);
	Check(!v.holding, "the clock counts live riding only");
	v = menu.Run(0.3f);
	Check(v.holding, "and then puts them in");

	Rider lost;
	lost.settings.inHand = true;
	lost.in.hand[kRight].tracked = false;
	v = lost.Run(vr::kReinsInHandAfterSeconds + 0.5f);
	Check(lost.state.hand[kLeft].holding && !lost.state.hand[kRight].holding, "an untracked hand gets nothing yet");
	lost.in.hand[kRight].tracked = true;
	v = lost.Step();
	Check(v.givenNow[kRight] && lost.state.hand[kRight].holding, "it gets its rein once it is seen again");

	Rider again;
	again.settings.inHand = true;
	again.Run(vr::kReinsInHandAfterSeconds + 0.5f);
	again.in.riding = false;
	v = again.Step();
	Check(v.letGoNow[kRight] && v.letGoNow[kLeft] && !v.holding, "off the horse: let go");
	again.in.riding = true;
	v = again.Run(vr::kReinsInHandAfterSeconds - 0.1f);
	Check(!v.holding, "on the next mount the clock starts anew");
	v = again.Run(0.3f);
	Check(v.holding && again.state.hand[kRight].holding && again.state.hand[kLeft].holding, "and the reins are put in again");

	Rider off;
	v = off.Run(vr::kReinsInHandAfterSeconds + 3.0f);
	Check(!v.holding, "in-hand off: nothing is put in");
	off.TakeBoth();
	off.in.hand[kRight].grip = false;
	v = off.Step();
	Check(v.letGoNow[kRight], "and a rein is held only while its grip is");
}

// The guards of the in-hand reins: settling the hands after the put-in is no
// input, and the stick moving the horse rides alone.
void TestInHandGuards() {
	std::printf("the in-hand reins' guards\n");
	Rider r;
	r.settings.inHand = true;
	vr::ReinsVerdict v = r.Run(vr::kReinsInHandAfterSeconds + 0.05f);
	Check(v.holding, "put in");
	// The hands brought down 15 cm and 10 cm to the right within 0.15 s, then still.
	bool spur = false;
	bool steer = false;
	bool pull = false;
	for (int f = 0; f < 14; ++f) {
		r.Move(kRight, NiPoint3{0.007f, 0.0f, -0.011f});
		r.Move(kLeft, NiPoint3{0.007f, 0.0f, -0.011f});
		v = r.Step();
		spur = spur || v.spurNow;
		steer = steer || v.left || v.right;
		pull = pull || v.slowedNow || v.back;
	}
	v = r.Run(1.0f);
	spur = spur || v.spurNow;
	steer = steer || v.left || v.right;
	Check(!spur && !steer && !pull && v.gait == vr::ReinsGait::Stand, "settling the hands after the put-in: no spur, no turn, no pull");
	Check(r.state.hand[kRight].takeUp <= 0.0f && r.state.hand[kLeft].takeUp <= 0.0f, "taken up once the hands are still");
	r.Move(kRight, NiPoint3{0.10f, 0.0f, 0.0f});
	r.Move(kLeft, NiPoint3{0.10f, 0.0f, 0.0f});
	v = r.Step();
	Check(v.right && !v.left, "then both moved 10 cm to the right turn the horse right, from where they settled");

	Rider wobble;
	wobble.settings.inHand = true;
	wobble.Run(vr::kReinsInHandAfterSeconds + 0.05f);
	for (float t = 0.0f; t < vr::kReinsTakeUpSeconds + 0.2f; t += kDt) {
		wobble.Move(kRight, NiPoint3{(static_cast<int>(t / kDt) % 2 == 0) ? 0.004f : -0.004f, 0.0f, 0.0f});
		wobble.Step();
	}
	Check(wobble.state.hand[kRight].takeUp <= 0.0f, "a hand never still is taken up after the whole time");

	Rider taken;
	taken.settings.inHand = true;
	taken.in.hand[kRight].grip = true;
	taken.Step();
	Check(taken.state.hand[kRight].takeUp <= 0.0f, "a rein taken by the grip has no taking up: it is held where it was taken");
}

int main() {
	TestTake();
	TestZone();
	TestSpurByTrigger();
	TestSpurByFlick();
	TestSteer();
	TestPull();
	TestWhip();
	TestPace();
	TestCoast();
	TestRestFollows();
	TestTracking();
	TestGates();
	TestGate();
	TestAxes();
	TestTurnShare();
	TestInHand();
	TestInHandGuards();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
