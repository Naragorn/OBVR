// Checks the view after a knockdown (camera/ViewAfterKnockdown.h), the cases
// of the late run of 2026-11-28: a death-alternative mod (LoversDeathDenied)
// let the player get up straight into a conversation, the conversation turned
// the view to first person and, closing, gave back the third person it had
// begun in - and the view stayed there (OBVR.log of 2026-11-28 23:07, lines
// 14593-15942 and twice more).

#include <cstdio>

#include "camera/ViewAfterKnockdown.h"

using namespace obvr::camera;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

constexpr float kFrame = 1.0f / 72.0f;  // the Pimax Dream Air's 72 Hz of that run

FirstPersonAfterKnockdownInput Standing() {
	FirstPersonAfterKnockdownInput in;
	in.enabled = true;
	in.fullVr = true;
	in.knockState = 0;
	in.dtSeconds = kFrame;
	return in;
}

// Runs `frames` frames of one input; true when any of them switched.
bool Run(FirstPersonAfterKnockdownState& s, const FirstPersonAfterKnockdownInput& in, int frames) {
	bool switched = false;
	for (int i = 0; i < frames; ++i) {
		switched = StepFirstPersonAfterKnockdown(s, in) || switched;
	}
	return switched;
}

// Runs until a frame switches, at most `frames`; true when one did, the state
// as that frame left it.
bool RunUntilSwitch(FirstPersonAfterKnockdownState& s, const FirstPersonAfterKnockdownInput& in, int frames) {
	for (int i = 0; i < frames; ++i) {
		if (StepFirstPersonAfterKnockdown(s, in)) {
			return true;
		}
	}
	return false;
}

// The grace in frames, and two over.
const int kGraceFrames = static_cast<int>(kFirstPersonAfterKnockdownSeconds / kFrame) + 2;

// The first episode frame by frame, as the log has it:
//   frame 26555  "Camera: switched to third person" - the fall (line 14593)
//   frame 26557  "Hands: knocked down (knock state 3) - begun in first person" (14604)
//   ...          down: the knock state and the death view (dead) until the get-up
//   frame 28194  "Camera: switched to first person" - the conversation's turn to
//                the speaker (0x0066C6F0), its menu Dialog up (15272, 15275)
//   frame 28196  "Hands: up after the knockdown - left as it is, the view first
//                person" (15280) - read under the conversation
//   frame 29408  "Camera: switched to third person", "a menu just closed" - the
//                conversation gave back the view it began in (15605, 15613)
//   frame 29763  the player's "Back to first person" (15938-15942)
void TestLoggedSequence() {
	std::printf("The logged sequence: up into a conversation, third person given back at its close\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Check(!Run(s, in, 100), "standing in first person: nothing");
	in.thirdPerson = true;
	Check(!Run(s, in, 2), "26555-26556: third person, not down yet");
	in.knockState = 3;
	in.dead = true;
	Check(!Run(s, in, 1) && s.down && s.beganFirstPerson, "26557: knocked down, begun in first person");
	Check(!Run(s, in, 28193 - 26557), "down until 28193: nothing");
	in.knockState = 0;
	in.dead = false;
	in.thirdPerson = false;
	in.menuIsUp = true;
	Check(!Run(s, in, 29407 - 28194 + 1), "28194-29407: up, first person under the conversation: nothing yet");
	in.menuIsUp = false;
	in.thirdPerson = true;
	Check(Run(s, in, 1), "29408: the conversation closed and gave back third person: put into first person at once");
	in.thirdPerson = false;
	Check(!Run(s, in, 400), "in first person after it: nothing again");
}

// The same sequence's events, which the log says once each.
void TestLoggedSequenceEvents() {
	std::printf("The logged sequence's events\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Run(s, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	StepFirstPersonAfterKnockdown(s, in);
	Check(s.event == KnockdownViewEvent::Down, "down: Down");
	StepFirstPersonAfterKnockdown(s, in);
	Check(s.event == KnockdownViewEvent::None, "lying: no event");
	in.knockState = 0;
	in.thirdPerson = false;
	in.menuIsUp = true;
	StepFirstPersonAfterKnockdown(s, in);
	Check(s.event == KnockdownViewEvent::UpUnderMenu && s.down && s.firstUnderMenu, "up under the menu: UpUnderMenu, still down");
	StepFirstPersonAfterKnockdown(s, in);
	Check(s.event == KnockdownViewEvent::None, "the next frames under it: no event");
	in.menuIsUp = false;
	in.thirdPerson = true;
	Check(StepFirstPersonAfterKnockdown(s, in) && s.event == KnockdownViewEvent::SwitchedAfterMenu,
	      "the close: SwitchedAfterMenu");
	Check(!s.down && !s.firstUnderMenu && s.watching, "done with, the watch on");
}

// The conversation's approach turns the view before its menu is up
// (game/DialogZoom.h: SetDialogCamera once a frame while the speaker comes
// over): first person there is the conversation's as well.
void TestApproach() {
	std::printf("Up into a conversation's approach\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Run(s, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(s, in, 10);
	in.knockState = 0;
	in.thirdPerson = false;
	in.approach = true;
	Check(!Run(s, in, 12) && s.down && s.firstUnderMenu, "the approach in first person: waited");
	in.approach = false;
	in.menuIsUp = true;
	Check(!Run(s, in, 200) && s.down, "its menu: waited");
	in.menuIsUp = false;
	in.thirdPerson = true;
	Check(Run(s, in, 1), "the close gives back third person: switched");
	// An approach given up (no menu) that leaves first person: done, nothing.
	FirstPersonAfterKnockdownState g;
	in = Standing();
	Run(g, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(g, in, 10);
	in.knockState = 0;
	in.thirdPerson = false;
	in.approach = true;
	Run(g, in, 5);
	in.approach = false;
	Check(!Run(g, in, 1) && !g.down && g.event == KnockdownViewEvent::UpLeft,
	      "the approach given up, first person: done, left as it is");
}

// The menu closes in first person: the conversation began there (the engine
// had switched back before it), nothing to do.
void TestMenuClosesInFirstPerson() {
	std::printf("The menu closes in first person\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Run(s, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(s, in, 10);
	in.knockState = 0;
	in.thirdPerson = false;
	in.menuIsUp = true;
	Run(s, in, 50);
	in.menuIsUp = false;
	Check(!Run(s, in, 1) && !s.down && s.event == KnockdownViewEvent::UpLeft, "first person after the close: done");
	in.thirdPerson = true;
	Check(!Run(s, in, 200), "a third person later: not ours");
}

// The menu closes and the engine's own third person plays (the player sat
// down, mounted): no switch on the close frame; the engine's hold waited
// for, then the usual grace.
void TestMenuClosesIntoEngineHold() {
	std::printf("The menu closes into the engine's own third person\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Run(s, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(s, in, 10);
	in.knockState = 0;
	in.thirdPerson = false;
	in.menuIsUp = true;
	Run(s, in, 50);
	in.menuIsUp = false;
	in.thirdPerson = true;
	in.engineOwned = true;
	Check(!Run(s, in, 200) && s.down && !s.firstUnderMenu, "the engine's hold: waited, the close's switch dropped");
	in.engineOwned = false;
	Check(!Run(s, in, 1), "the hold over: the grace first");
	Check(RunUntilSwitch(s, in, kGraceFrames), "then the switch");
	Check(s.event == KnockdownViewEvent::SwitchedBack && !s.down, "as SwitchedBack");
}

// A menu up while in third person (the mod's message box): the grace waits,
// as before; no close-frame switch, the grace counts after it.
void TestMenuInThirdPerson() {
	std::printf("A menu up while in third person\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Run(s, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(s, in, 10);
	in.knockState = 0;
	in.menuIsUp = true;
	Check(!Run(s, in, 300) && s.down && !s.firstUnderMenu, "the menu in third person: waited");
	in.menuIsUp = false;
	Check(!Run(s, in, 1), "closed: the grace, not at once");
	Check(RunUntilSwitch(s, in, kGraceFrames), "the switch after the grace");
}

// Something holds third person on purpose (a mod switching back every
// frame): one switch, then reported once and not fought.
void TestFightsBack() {
	std::printf("Something switches back right after\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Run(s, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(s, in, 10);
	in.knockState = 0;
	in.thirdPerson = false;
	in.menuIsUp = true;
	Run(s, in, 50);
	in.menuIsUp = false;
	in.thirdPerson = true;
	Check(Run(s, in, 1), "the close: switched");
	in.thirdPerson = false;
	Check(!Run(s, in, 1) && s.watching, "first person a frame: watched");
	in.thirdPerson = true;
	Check(!StepFirstPersonAfterKnockdown(s, in) && s.event == KnockdownViewEvent::TakenBack,
	      "third person again: TakenBack, no switch");
	int events = 0;
	bool switched = false;
	for (int i = 0; i < 2000; ++i) {
		in.thirdPerson = (i % 2) == 0;  // it and something fighting on
		switched = StepFirstPersonAfterKnockdown(s, in) || switched;
		events += s.event != KnockdownViewEvent::None ? 1 : 0;
	}
	Check(!switched && events == 0, "and then nothing at all: one try, one report");
	// The same after the grace's switch (the Oblivion Combat Extender way).
	FirstPersonAfterKnockdownState g;
	in = Standing();
	Run(g, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(g, in, 10);
	in.knockState = 0;
	Check(RunUntilSwitch(g, in, kGraceFrames), "the grace's switch");
	in.thirdPerson = true;
	Check(!StepFirstPersonAfterKnockdown(g, in) && g.event == KnockdownViewEvent::TakenBack,
	      "taken back at once: TakenBack, not fought");
}

// The watch ends: a third person past it, under a menu, the engine's own, or
// the player's switch - none of them reported.
void TestWatchEnds() {
	std::printf("The watch after the switch ends\n");
	auto switched = []() {
		FirstPersonAfterKnockdownState s;
		FirstPersonAfterKnockdownInput in = Standing();
		Run(s, in, 10);
		in.thirdPerson = true;
		in.knockState = 3;
		Run(s, in, 10);
		in.knockState = 0;
		in.thirdPerson = false;
		in.menuIsUp = true;
		Run(s, in, 5);
		in.menuIsUp = false;
		in.thirdPerson = true;
		Run(s, in, 1);
		return s;
	};
	FirstPersonAfterKnockdownInput in = Standing();
	FirstPersonAfterKnockdownState late = switched();
	Run(late, in, kGraceFrames);
	in.thirdPerson = true;
	Check(!Run(late, in, 1) && late.event == KnockdownViewEvent::None && !late.watching,
	      "third person past the watch: not reported");
	FirstPersonAfterKnockdownState menu = switched();
	in = Standing();
	in.thirdPerson = true;
	in.menuIsUp = true;
	Check(!Run(menu, in, 1) && menu.event == KnockdownViewEvent::None, "third person under a menu: not reported");
	FirstPersonAfterKnockdownState engine = switched();
	in = Standing();
	in.thirdPerson = true;
	in.engineOwned = true;
	Check(!Run(engine, in, 1) && engine.event == KnockdownViewEvent::None, "the engine's own: not reported");
	FirstPersonAfterKnockdownState player = switched();
	in = Standing();
	in.playerSwitch = true;
	Run(player, in, 1);
	in.playerSwitch = false;
	in.thirdPerson = true;
	Check(!Run(player, in, 1) && player.event == KnockdownViewEvent::None && !player.watching,
	      "the player's switch: theirs, not reported");
	FirstPersonAfterKnockdownState again = switched();
	in = Standing();
	in.thirdPerson = true;
	in.knockState = 3;
	Check(!Run(again, in, 1) && again.event == KnockdownViewEvent::Down && !again.watching,
	      "a new knockdown: a new episode, the watch over");
}

// The player's own choice: pressing switch view during the knockdown, or
// after the get-up while the grace runs, makes the view theirs.
void TestPlayersChoice() {
	std::printf("The player's own choice\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Run(s, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(s, in, 10);
	in.playerSwitch = true;
	Check(!StepFirstPersonAfterKnockdown(s, in) && s.event == KnockdownViewEvent::PlayerTook && !s.beganFirstPerson,
	      "pressed while down: PlayerTook");
	in.playerSwitch = false;
	in.knockState = 0;
	Check(!Run(s, in, 400) && !s.down, "up in third person: left, theirs");

	FirstPersonAfterKnockdownState g;
	in = Standing();
	Run(g, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(g, in, 10);
	in.knockState = 0;
	Run(g, in, 10);
	in.playerSwitch = true;
	Check(!StepFirstPersonAfterKnockdown(g, in) && g.event == KnockdownViewEvent::PlayerTook, "pressed in the grace");
	in.playerSwitch = false;
	Check(!Run(g, in, 400) && !g.down, "no switch after it");

	FirstPersonAfterKnockdownState m;
	in = Standing();
	Run(m, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(m, in, 10);
	in.knockState = 0;
	in.thirdPerson = false;
	in.menuIsUp = true;
	Run(m, in, 10);
	in.playerSwitch = true;
	StepFirstPersonAfterKnockdown(m, in);
	in.playerSwitch = false;
	in.menuIsUp = false;
	in.thirdPerson = true;
	Check(!Run(m, in, 400) && !m.down, "pressed under the menu: the close's third person left to them");

	// Knocked down in third person, chosen before: left (frame_logic_test has
	// the tolerance's edge).
	FirstPersonAfterKnockdownState t;
	in = Standing();
	in.thirdPerson = true;
	Run(t, in, 100);
	in.knockState = 3;
	Run(t, in, 10);
	Check(t.down && !t.beganFirstPerson, "begun in third person");
	in.knockState = 0;
	in.thirdPerson = false;
	in.menuIsUp = true;
	Run(t, in, 10);
	in.menuIsUp = false;
	in.thirdPerson = true;
	Check(!Run(t, in, 400), "through a conversation and back to third person: left as chosen");
}

// The setting off and VR View drop everything, the watch included.
void TestOff() {
	std::printf("The setting off, VR View\n");
	FirstPersonAfterKnockdownState s;
	FirstPersonAfterKnockdownInput in = Standing();
	Run(s, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(s, in, 10);
	in.knockState = 0;
	in.thirdPerson = false;
	in.menuIsUp = true;
	Run(s, in, 10);
	in.enabled = false;
	Run(s, in, 1);
	Check(!s.down && !s.firstUnderMenu && !s.watching, "the setting off: dropped");
	in.enabled = true;
	in.menuIsUp = false;
	in.thirdPerson = true;
	Check(!Run(s, in, 400), "and nothing after");
	FirstPersonAfterKnockdownState v;
	in = Standing();
	Run(v, in, 10);
	in.thirdPerson = true;
	in.knockState = 3;
	Run(v, in, 10);
	in.knockState = 0;
	in.thirdPerson = false;
	in.menuIsUp = true;
	Run(v, in, 10);
	in.fullVr = false;
	in.menuIsUp = false;
	in.thirdPerson = true;
	Check(!Run(v, in, 400) && !v.down, "VR View: nothing");
}

}  // namespace

int main() {
	TestLoggedSequence();
	TestLoggedSequenceEvents();
	TestApproach();
	TestMenuClosesInFirstPerson();
	TestMenuClosesIntoEngineHold();
	TestMenuInThirdPerson();
	TestFightsBack();
	TestWatchEnds();
	TestPlayersChoice();
	TestOff();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
