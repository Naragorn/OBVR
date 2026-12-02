// Checks what the swimmer's log says (vr/SwimLog.h): a stroke from the catch
// to the let go with its numbers, a hand joining or leaving a stroke, leaving
// the water mid-stroke, the summary, a closed grip that holds no water said
// once per closing, and nothing while out of the water.

#include <cstdio>
#include <cstring>

#include "vr/SwimLog.h"

using namespace obvr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance = 1e-4f) { return a - b < tolerance && b - a < tolerance; }

const float kDt = 0.01f;
const bool kNone[2] = {false, false};

vr::SwimVerdict Verdict(float speed, bool pulling = false, float hand = 0.0f, float pull = 0.0f) {
	vr::SwimVerdict v;
	v.velocity = NiPoint3{0.0f, speed, 0.0f};
	v.pulling = pulling;
	v.handSpeed = hand;
	v.pullSpeed = pull;
	return v;
}

vr::SwimMoveTotals Move(float arms, float engine, float applied) {
	vr::SwimMoveTotals m;
	m.arms = arms;
	m.engine = engine;
	m.applied = applied;
	m.moves = 1;
	return m;
}

void TestOutOfWater() {
	std::printf("Out of the water\n");
	vr::SwimLogState s;
	const bool closed[2] = {true, true};
	const vr::SwimLogEvents e = vr::StepSwimLog(s, false, 3, Verdict(50.0f), Move(1, 1, 1), closed, kDt);
	Check(!e.entered && !e.left && !e.strokeEnded && !e.refused[0] && !e.refused[1], "nothing said");
	Check(s.session.strokes == 0 && s.session.seconds == 0.0f, "nothing tallied");
}

void TestOneStroke() {
	std::printf("One stroke with one hand\n");
	vr::SwimLogState s;
	vr::SwimLogEvents e = vr::StepSwimLog(s, true, 0, Verdict(20.0f), Move(0, 2, 2), kNone, kDt);
	Check(e.entered && !e.strokeEnded, "the first frame in the water: the swim began");
	e = vr::StepSwimLog(s, true, 1, Verdict(90.0f, true, 0.8f, 150.0f), Move(1, 0.5f, 1), kNone, kDt);
	Check(!e.entered && !e.strokeEnded, "the catch: a stroke under way, nothing said yet");
	e = vr::StepSwimLog(s, true, 1, Verdict(120.0f, true, 1.2f, 190.0f), Move(1.3f, 0.5f, 1.3f), kNone, kDt);
	e = vr::StepSwimLog(s, true, 1, Verdict(118.0f, false, 0.4f, 0.0f), Move(1.2f, 0.5f, 1.2f), kNone, kDt);
	Check(!e.strokeEnded, "a frame whose pull does not count: still the same stroke");
	e = vr::StepSwimLog(s, true, 0, Verdict(115.0f), Move(1.1f, 0.5f, 1.1f), kNone, kDt);
	Check(e.strokeEnded, "the grip let go: the stroke ended");
	Check(e.stroke.hands == 1, "with the weapon hand");
	Check(Near(e.stroke.seconds, 3 * kDt) && Near(e.stroke.pullSeconds, 2 * kDt), "three frames, two of them pulling");
	Check(Near(e.stroke.handPeak, 1.2f) && Near(e.stroke.pullPeak, 190.0f), "the peaks of the hands and the pull");
	Check(Near(e.stroke.glideBefore, 20.0f) && Near(e.stroke.glideAfter, 115.0f),
	      "the glide the frame before the catch and the frame it ended");
	Check(Near(e.stroke.move.arms, 3.5f) && Near(e.stroke.move.engine, 1.5f) && Near(e.stroke.move.applied, 3.5f) &&
	          e.stroke.move.moves == 3,
	      "the Move steps of the stroke's frames only");
	Check(s.session.strokes == 1 && s.session.bothHands == 0, "one stroke in the swim's tally");
	Check(Near(s.session.move.engine, 4.0f) && s.session.move.moves == 5, "every frame in the water in the swim's steps");
}

void TestHandsChange() {
	std::printf("A hand joins and leaves\n");
	vr::SwimLogState s;
	vr::StepSwimLog(s, true, 1, Verdict(10.0f), Move(0, 0, 0), kNone, kDt);
	vr::SwimLogEvents e = vr::StepSwimLog(s, true, 3, Verdict(30.0f), Move(0, 0, 0), kNone, kDt);
	Check(e.strokeEnded && e.stroke.hands == 1, "the other hand joins: the one-hand stroke ended");
	Check(s.stroke.hands == 3 && Near(s.stroke.glideBefore, 10.0f), "and a both-hands stroke began");
	e = vr::StepSwimLog(s, true, 2, Verdict(40.0f), Move(0, 0, 0), kNone, kDt);
	Check(e.strokeEnded && e.stroke.hands == 3 && s.stroke.hands == 2, "the weapon hand lets go: the other hand's own");
	Check(s.session.strokes == 2 && s.session.bothHands == 1, "two strokes, one with both hands");
}

void TestLeaveMidStroke() {
	std::printf("Out of the water mid-stroke\n");
	vr::SwimLogState s;
	vr::StepSwimLog(s, true, 0, Verdict(0.0f), Move(0, 1, 1), kNone, kDt);
	vr::StepSwimLog(s, true, 2, Verdict(60.0f, true, 1.0f, 180.0f), Move(2, 0, 2), kNone, kDt);
	const vr::SwimLogEvents e = vr::StepSwimLog(s, false, 0, Verdict(0.0f), Move(5, 5, 5), kNone, kDt);
	Check(e.strokeEnded && e.stroke.hands == 2, "the stroke under way is said");
	Check(e.left && e.session.strokes == 1, "and the swim's summary, counting it");
	Check(Near(e.session.seconds, 2 * kDt) && Near(e.session.move.arms, 2.0f) && Near(e.session.move.engine, 1.0f),
	      "the summary's time and steps: the frames in the water only");
	Check(!s.swimming && s.session.strokes == 0 && s.stroke.hands == 0, "the tally starts again");
	const vr::SwimLogEvents again = vr::StepSwimLog(s, true, 0, Verdict(0.0f), Move(0, 0, 0), kNone, kDt);
	Check(again.entered, "back in the water: a new swim");
}

void TestRefusals() {
	std::printf("A closed grip that holds no water\n");
	vr::SwimLogState s;
	bool closed[2] = {true, false};
	vr::SwimLogEvents e = vr::StepSwimLog(s, true, 0, Verdict(0.0f), Move(0, 0, 0), closed, kDt);
	Check(e.refused[0] && !e.refused[1], "the weapon hand's grip closed, busy: said");
	e = vr::StepSwimLog(s, true, 0, Verdict(0.0f), Move(0, 0, 0), closed, kDt);
	Check(!e.refused[0], "kept closed: said once");
	closed[0] = false;
	closed[1] = true;
	e = vr::StepSwimLog(s, true, 0, Verdict(0.0f), Move(0, 0, 0), closed, kDt);
	Check(!e.refused[0] && e.refused[1], "opened, and the other hand closes busy: the other said");
	closed[0] = true;
	e = vr::StepSwimLog(s, true, 0, Verdict(0.0f), Move(0, 0, 0), closed, kDt);
	Check(e.refused[0] && !e.refused[1], "the weapon hand closes again: said again");
	vr::StepSwimLog(s, false, 0, Verdict(0.0f), Move(0, 0, 0), closed, kDt);
	e = vr::StepSwimLog(s, true, 0, Verdict(0.0f), Move(0, 0, 0), closed, kDt);
	Check(e.refused[0] && e.refused[1], "after the water was left, a grip still closed is said anew");
}

void TestNames() {
	std::printf("The words\n");
	vr::SwimState st;
	Check(vr::SwimHeldMask(st) == 0, "no hand held: 0");
	st.caught[0] = true;
	Check(vr::SwimHeldMask(st) == 1, "the weapon hand: bit 0");
	st.caught[1] = true;
	Check(vr::SwimHeldMask(st) == 3, "both: 3");
	Check(std::strcmp(vr::SwimHandsName(3), "both hands") == 0 && std::strcmp(vr::SwimHandsName(1), "the weapon hand") == 0 &&
	          std::strcmp(vr::SwimHandsName(2), "the other hand") == 0 && std::strcmp(vr::SwimHandsName(0), "no hand") == 0,
	      "the hands named");
	bool named = true;
	for (int w = 0; w <= static_cast<int>(vr::SwimBusyWhy::Torch); ++w) {
		const char* text = vr::SwimBusyWhyText(static_cast<vr::SwimBusyWhy>(w));
		named = named && text != nullptr && text[0] != '\0';
	}
	Check(named, "every reason has its words");
}

}  // namespace

int main() {
	TestOutOfWater();
	TestOneStroke();
	TestHandsChange();
	TestLeaveMidStroke();
	TestRefusals();
	TestNames();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
