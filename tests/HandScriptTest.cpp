// Checks the hand script: reading it, walking it on the frames' clock, and
// the controller state a scripted hand becomes. And the runner's work OBVR
// does itself (test/HandScriptConsole.h): every flow of the console lines it
// hands to the game one a frame, and of loading the run's save from the main
// menu.

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "test/EyeDumpSeries.h"
#include "test/HandScript.h"
#include "test/HandScriptConsole.h"
#include "test/HandScriptPage.h"
#include "test/HandScriptPose.h"

using namespace obvr;
using namespace obvr::test;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance = 1e-3f) { return std::fabs(a - b) <= tolerance; }

bool Parses(const char* text, HandScript& script) {
	ScriptParseError error;
	return ParseHandScript(text, script, error);
}

UInt32 FailsOnLine(const char* text) {
	HandScript script;
	ScriptParseError error;
	if (ParseHandScript(text, script, error)) {
		return 0;
	}
	return error.line;
}

// "start main-menu": the script starts on the main menu, no save loaded.
void TestStartLine() {
	std::printf("Where the script starts\n");
	HandScript script;
	Check(Parses("wait 1\n", script) && !script.startOnMainMenu, "the default starts in the world");
	Check(Parses("start main-menu\nwait 1\n", script) && script.startOnMainMenu, "start main-menu");
	Check(Parses("start world\nwait 1\n", script) && !script.startOnMainMenu, "start world is the default said");
	Check(FailsOnLine("start\n") == 1 && FailsOnLine("start loading\n") == 1, "start takes main-menu or world");
}

// "ends": for the runner - the game is to end by itself (SteamVR's quit,
// vr/VrEvents.h), and its ending is the pass, not a problem.
void TestEndsLine() {
	std::printf("A scenario the game ends by itself\n");
	HandScript script;
	Check(Parses("wait 1\n", script) && !script.ends, "the default: the runner ends the game");
	Check(Parses("ends\nwait 1\n", script) && script.ends && script.steps.size() == 1,
	      "ends: said, and no step of the script");
	Check(FailsOnLine("ends now\n") == 1, "ends takes nothing after it");
}

void TestParseCommands() {
	std::printf("Reading every command\n");
	HandScript s;
	const char* text =
		"# a comment line\r\n"
		"\r\n"
		"wait 1.5   # trailing comment\r\n"
		"right pos 0.1 -0.2 -0.3\r\n"
		"left rot 10 20 30\n"
		"right trigger 1\n"
		"left grip 0.8\n"
		"right stick 0 1\n"
		"right a 1\n"
		"left b 1\n"
		"right click 1\n"
		"right trackpad 1\n"
		"left present 0\n"
		"right curl 0.9\n"
		"head yaw 45\n"
		"head pitch -10\n"
		"head pos 0 1.7 0\n"
		"head real\n"
		"mark arc_shown\n"
		"dump\n"
		"mirror\n"
		"log the arc is up\n"
		"expect Teleport: arrived\n"
		"reject WARNING\n"
		"ini Hands Enabled=1\n"
		"console SetHotKeyItem 3 {weapon}\n"
		"console-at arc_shown prid {near}\n"
		"count 1 Hands: jump sent\n"
		"background-at arc_shown\n"
		"moved start arc_shown 60\n"
		"still a b 10.5\n"
		"turned a b 15\n";
	Check(Parses(text, s), "a script with every command reads");
	Check(s.steps.size() == 20, "twenty steps; comments, blank lines, expect and reject are not steps");
	Check(s.steps[0].op == ScriptOp::Wait && Near(s.steps[0].values[0], 1.5f) && s.steps[0].line == 3,
	      "wait with its seconds and its line number");
	Check(s.steps[1].op == ScriptOp::Hand && s.steps[1].right && s.steps[1].hand == HandField::Pos &&
	          Near(s.steps[1].values[1], -0.2f),
	      "right pos");
	Check(!s.steps[2].right && s.steps[2].hand == HandField::Rot && Near(s.steps[2].values[2], 30.0f),
	      "left rot");
	Check(s.steps[5].hand == HandField::Stick && Near(s.steps[5].values[1], 1.0f), "stick x y");
	Check(s.steps[11].hand == HandField::Curl, "curl");
	Check(s.steps[12].op == ScriptOp::Head && s.steps[12].head == HeadField::Yaw, "head yaw");
	Check(s.steps[14].head == HeadField::Pos && Near(s.steps[14].values[1], 1.7f), "head pos");
	Check(s.steps[15].head == HeadField::Real, "head real");
	Check(s.steps[16].op == ScriptOp::Mark && s.steps[16].text == "arc_shown", "mark with its name");
	Check(s.steps[17].op == ScriptOp::Dump && s.steps[18].op == ScriptOp::Mirror, "dump, mirror");
	Check(s.steps[19].op == ScriptOp::Log && s.steps[19].text == "the arc is up",
	      "log keeps its text with spaces");
	Check(s.expects.size() == 1 && s.expects[0] == "Teleport: arrived", "expect, text kept whole");
	Check(s.rejects.size() == 1 && s.rejects[0] == "WARNING", "reject");
	Check(s.ini.size() == 1 && s.ini[0] == "Hands Enabled=1", "ini, for the runner, not a step");
	Check(s.counts.size() == 1 && s.counts[0] == "1 Hands: jump sent", "count, for the runner");
	Check(s.console.size() == 1 && s.console[0] == "SetHotKeyItem 3 {weapon}",
	      "console, for the runner, with its spaces");
	Check(s.consoleAt.size() == 1 && s.consoleAt[0] == "arc_shown prid {near}",
	      "console-at, for the runner: the mark and the command");
	{
		HandScript ids;
		Check(Parses("console-at talking ClickMenuButton \"#8\" 1009 # the Barter button\n", ids) &&
		          ids.consoleAt.size() == 1 && ids.consoleAt[0] == "talking ClickMenuButton \"#8\" 1009",
		      "a '#' inside a word is kept (a menu component's id), one after a space starts the comment");
	}
	Check(s.backgroundAt.size() == 1 && s.backgroundAt[0] == "arc_shown",
	      "background-at, for the runner: the mark, not a step");
	Check(s.walkChecks.size() == 3 && s.walkChecks[0] == "moved start arc_shown 60" &&
	          s.walkChecks[1] == "still a b 10.5" && s.walkChecks[2] == "turned a b 15",
	      "moved, still and turned, for the runner, not steps");
	{
		HandScript eyes;
		Check(Parses("gazed before after 4\n", eyes) && eyes.steps.empty() && eyes.walkChecks.size() == 1 &&
		          eyes.walkChecks[0] == "gazed before after 4",
		      "gazed, the eyes held between two marks: for the runner, not a step");
		HandScript bad;
		Check(!Parses("gazed before 4\n", bad), "gazed without its second mark is refused");
	}

	HandScript empty;
	Check(Parses("", empty) && empty.steps.empty(), "an empty script reads, with nothing to do");
	Check(Parses("wait 1", empty) && empty.steps.size() == 1, "no newline at the end");
}

void TestParseErrors() {
	std::printf("Refusing what cannot be read\n");
	Check(FailsOnLine("jump\n") == 1, "an unknown command");
	Check(FailsOnLine("wait\n") == 1, "wait without seconds");
	Check(FailsOnLine("wait -1\n") == 1, "a negative wait");
	Check(FailsOnLine("wait soon\n") == 1, "a wait that is not a number");
	Check(FailsOnLine("wait 1\nright\n") == 2, "a hand without a field, on its own line");
	Check(FailsOnLine("right wave 1\n") == 1, "an unknown hand field");
	Check(FailsOnLine("right pos 1 2\n") == 1, "too few values");
	Check(FailsOnLine("right a 1 1\n") == 1, "too many values");
	Check(FailsOnLine("right stick x 1\n") == 1, "a hand value that is not a number");
	Check(FailsOnLine("head\n") == 1, "head without a field");
	Check(FailsOnLine("head tilt 3\n") == 1, "an unknown head field");
	Check(FailsOnLine("head real 1\n") == 1, "head real takes nothing");
	Check(FailsOnLine("head face\n") == 1, "head face takes on or off");
	{
		HandScript face;
		ScriptParseError error;
		Check(ParseHandScript("head face 1\nwait 1\nhead yaw 10\n", face, error) && face.steps[0].op == ScriptOp::Head &&
		          face.steps[0].head == HeadField::Face && face.steps[0].values[0] == 1.0f,
		      "head face 1 parses");
		ScriptHead head;
		ApplyHeadField(head, face.steps[0]);
		Check(head.faceFighter && head.synthetic, "applied: the head faces the fighter");
		ApplyHeadField(head, face.steps[2]);
		Check(!head.faceFighter && head.yaw == 10.0f, "a yaw set after it ends the facing");
	}
	Check(FailsOnLine("head spin\n") == 1, "head spin takes the degrees a frame");
	{
		HandScript spin;
		ScriptParseError error;
		Check(ParseHandScript("head spin 0.1\nwait 1\nhead yaw 10\nhead spin 0\n", spin, error) &&
		          spin.steps[0].op == ScriptOp::Head && spin.steps[0].head == HeadField::Spin &&
		          Near(spin.steps[0].values[0], 0.1f),
		      "head spin 0.1 parses");
		ScriptHead head;
		head.yaw = 179.95f;
		ApplyHeadField(head, spin.steps[0]);
		Check(head.synthetic && Near(head.spinDegreesPerFrame, 0.1f) && Near(head.yaw, 179.95f),
		      "applied: the spin is set, the yaw untouched until a frame passes");
		SpinHead(head);
		Check(Near(head.yaw, -179.95f, 1e-3f), "a frame turns the head by the spin and wraps the yaw past 180");
		ApplyHeadField(head, spin.steps[2]);
		Check(head.spinDegreesPerFrame == 0.0f && head.yaw == 10.0f, "a yaw set after it ends the spin");
		SpinHead(head);
		Check(head.yaw == 10.0f, "no spin: a frame leaves the yaw");
		ApplyHeadField(head, spin.steps[0]);
		ApplyHeadField(head, spin.steps[3]);
		SpinHead(head);
		Check(head.spinDegreesPerFrame == 0.0f && head.yaw == 10.0f, "head spin 0 ends it too");
		Check(Near(WrapYawDegrees(190.0f), -170.0f) && Near(WrapYawDegrees(-190.0f), 170.0f) &&
		          WrapYawDegrees(45.0f) == 45.0f,
		      "the yaw wraps into -180..180 either way, and stays inside it");
	}
	Check(FailsOnLine("head yaw left\n") == 1, "a head value that is not a number");
	Check(FailsOnLine("mark\n") == 1, "mark without a name");
	Check(FailsOnLine("mark two words\n") == 1, "a mark name with a space");
	Check(FailsOnLine("dump now\n") == 1, "dump takes nothing");
	Check(FailsOnLine("log\n") == 1, "log without text");
	Check(FailsOnLine("expect   \n") == 1, "expect without text");
	Check(FailsOnLine("console\n") == 1, "console without a command");
	Check(FailsOnLine("console-at mark\n") == 1, "console-at without a command");
	Check(FailsOnLine("key 1\n") == 1, "key without down or up");
	Check(FailsOnLine("key 1 2\n") == 1, "key with neither 0 nor 1");
	Check(FailsOnLine("key a 1\n") == 1, "a lower-case key name");
	Check(FailsOnLine("key 0xZZ 1\n") == 1, "a key code that is not hex");
	Check(FailsOnLine("key 0x0 1\n") == 1, "key code zero");
	Check(FailsOnLine("key F1 1\n") == 1, "a key name longer than one letter");
	Check(FailsOnLine("count 1\n") == 1, "count without text");
	Check(FailsOnLine("count x jump\n") == 1, "count without a number");
	Check(FailsOnLine("count -1 jump\n") == 1, "a negative count");
	Check(FailsOnLine("action\n") == 1, "action without a name");
	Check(FailsOnLine("action a b\n") == 1, "action with two names");
	Check(FailsOnLine("ini Hands\n") == 1, "ini without Key=Value");
	Check(FailsOnLine("ini Hands Enabled\n") == 1, "ini without the equals sign");
	Check(FailsOnLine("ini Hands =1\n") == 1, "ini without a key");
	Check(FailsOnLine("ini-at far Render GrassDistance=8000\n") == 0, "ini-at with a mark, a section and Key=Value");
	Check(FailsOnLine("ini-at far Render\n") == 1, "ini-at without Key=Value");
	Check(FailsOnLine("ini-at far Render GrassDistance\n") == 1, "ini-at without the equals sign");
	Check(FailsOnLine("ini-at far Render =8000\n") == 1, "ini-at without a key");
	Check(FailsOnLine("ini-at Render GrassDistance=8000\n") == 1, "ini-at without a mark");
	Check(FailsOnLine("background-at\n") == 1, "background-at without a mark");
	Check(FailsOnLine("background-at a b\n") == 1, "background-at with two marks");
	Check(FailsOnLine("moved a b\n") == 1, "moved without a distance");
	Check(FailsOnLine("still a b far\n") == 1, "still with a distance that is not a number");
	Check(FailsOnLine("turned a b -5\n") == 1, "a negative turn");
	Check(FailsOnLine("moved a b 5 6\n") == 1, "moved with a fourth word");
	HandScript s;
	ScriptParseError error;
	Check(!ParseHandScript("wait 1\nbogus\nwait 2\n", s, error) && s.steps.empty(),
	      "a failed read keeps nothing of the script");
	Check(error.message == "unknown command", "and says why");
}

void TestStepping() {
	std::printf("Walking the script\n");
	HandScript s;
	Parses("right a 1\nmark down\nwait 0.2\nright a 0\nlog up\nwait 0.1\ndump\nmirror\n", s);
	HandScriptRun run;
	HandScriptEvents ev;
	StepHandScript(s, run, 0.011f, ev);
	Check(run.pose.right.a && ev.said.size() == 1 && ev.said[0]->text == "down",
	      "the first frame runs up to the first wait");
	Check(!ev.finished && !run.finished, "not finished while waiting");
	StepHandScript(s, run, 0.1f, ev);
	Check(run.pose.right.a && ev.said.empty(), "the state stands during the wait");
	StepHandScript(s, run, 0.1f, ev);
	Check(!run.pose.right.a && ev.said.size() == 1 && ev.said[0]->text == "up",
	      "the wait over, the next commands run");
	// 0.211 run, the second wait ends at 0.3: the leftover carries.
	StepHandScript(s, run, 0.08f, ev);
	Check(!ev.dump, "the carried leftover keeps the second wait honest");
	StepHandScript(s, run, 0.02f, ev);
	Check(ev.dump && ev.mirror && ev.finished && run.finished, "dump, mirror, and the end");
	StepHandScript(s, run, 1.0f, ev);
	Check(!ev.finished && !ev.dump, "a finished script does nothing more");

	HandScript keyed;
	Check(Parses("key 1 1\nkey 0x70 0\n", keyed) && keyed.steps.size() == 2, "key commands read");
	HandScriptRun k;
	StepHandScript(keyed, k, 0.0f, ev);
	Check(ev.keys.size() == 2 && Near(ev.keys[0]->values[0], static_cast<float>('1')) &&
	          Near(ev.keys[0]->values[1], 1.0f) && Near(ev.keys[1]->values[0], 112.0f) &&
	          Near(ev.keys[1]->values[1], 0.0f),
	      "a digit as its own code, 0x70 as F1; down and up");
	// A key let go in the frame it went down never reaches the game: it reads
	// the keys once a frame. A frame long enough to swallow the wait between
	// (a load's stall: obng-newgame-bars-sway 2026-11-13, Escape down and up
	// at 37.01 s, the intro never skipped) ends the step before the second.
	HandScript tapped;
	Check(Parses("key 0x1B 1\nwait 0.2\nkey 0x1B 0\nwait 5\nmark after\n", tapped), "a key tap read");
	HandScriptRun tr;
	StepHandScript(tapped, tr, 0.6f, ev);
	Check(ev.keys.size() == 1 && Near(ev.keys[0]->values[1], 1.0f) && ev.said.empty(),
	      "a long frame: the key goes down, its release waits for the next frame");
	StepHandScript(tapped, tr, 0.011f, ev);
	Check(ev.keys.size() == 1 && Near(ev.keys[0]->values[1], 0.0f),
	      "the next frame lets it go - the wait's time still counted");
	StepHandScript(tapped, tr, 4.5f, ev);
	Check(ev.said.empty(), "the wait after it keeps the script's own time (0.6 + 0.011 + 4.5 < 5.2)");
	StepHandScript(tapped, tr, 0.2f, ev);
	Check(ev.said.size() == 1, "and runs out on time");
	HandScript two;
	Check(Parses("key A 1\nkey A 0\nkey B 1\n", two), "two keys read");
	HandScriptRun twoRun;
	StepHandScript(two, twoRun, 0.011f, ev);
	Check(ev.keys.size() == 1, "the same key down and up without a wait: one frame apart");
	StepHandScript(two, twoRun, 0.011f, ev);
	Check(ev.keys.size() == 2 && Near(ev.keys[0]->values[1], 0.0f) && Near(ev.keys[1]->values[0], 66.0f),
	      "then the release and another key together");

	HandScript acted;
	Parses("action holster_fit\nwait 1\n", acted);
	HandScriptRun a;
	StepHandScript(acted, a, 0.0f, ev);
	Check(ev.actions.size() == 1 && ev.actions[0]->text == "holster_fit" && ev.said.empty(),
	      "an action is handed out, not said");

	HandScript marked;
	Parses("right a 1\nmark pressed\nright a 0\n", marked);
	HandScriptRun m;
	StepHandScript(marked, m, 0.0f, ev);
	Check(m.pose.right.a && ev.said.size() == 1 && !ev.finished,
	      "a mark ends the step: its frame shows A still down");
	StepHandScript(marked, m, 0.011f, ev);
	Check(!m.pose.right.a && ev.finished, "the commands after it run on the next frame");

	Check(HandScriptRun{}.pose.head.synthetic, "the head is synthetic until a script says real");
	HandScript heads;
	Parses("head real\nhead yaw 30\nhead pitch -5\nhead roll 15\nhead pos 1 2 3\nwait 1\nhead real\n", heads);
	HandScriptRun h;
	StepHandScript(heads, h, 0.0f, ev);
	Check(h.pose.head.synthetic && Near(h.pose.head.yaw, 30.0f) && Near(h.pose.head.pitch, -5.0f) &&
	          Near(h.pose.head.roll, 15.0f) && Near(h.pose.head.position.z, 3.0f),
	      "head yaw, pitch, roll and pos make the head synthetic");
	StepHandScript(heads, h, 1.0f, ev);
	Check(!h.pose.head.synthetic, "head real gives the headset back");

	{
		// The roll tilts the head about its view: its up leans towards its left.
		ScriptHead tilted;
		tilted.roll = 30.0f;
		const NiPoint3 up = obvr::vr::ToMatrix(ScriptHeadOrientation(tilted)) * NiPoint3{0.0f, 1.0f, 0.0f};
		const NiPoint3 ahead = obvr::vr::ToMatrix(ScriptHeadOrientation(tilted)) * NiPoint3{0.0f, 0.0f, -1.0f};
		Check(Near(up.y, 0.866f, 0.01f) && Near(std::fabs(up.x), 0.5f, 0.01f) && Near(ahead.z, -1.0f, 0.001f),
		      "a rolled head tilts its up by the roll and still looks ahead");
	}
	HandScript fields;
	Parses("left trigger 0.7\nleft grip 0.6\nleft stick -1 0.5\nleft b 1\nleft click 1\n"
	       "left trackpad 1\nleft present 0\nleft curl 1\nleft rot 1 2 3\nleft pos 1 2 3\n",
	       fields);
	HandScriptRun f;
	StepHandScript(fields, f, 0.0f, ev);
	const ScriptHand& l = f.pose.left;
	Check(Near(l.trigger, 0.7f) && Near(l.grip, 0.6f) && Near(l.stickX, -1.0f) && l.b && l.click &&
	          l.trackpad && !l.present && Near(l.curl, 1.0f) && Near(l.roll, 3.0f) &&
	          Near(l.position.y, 2.0f),
	      "every hand field lands on the left hand");
	Check(f.pose.right.present && !f.pose.right.b, "and not on the right");
	Check(ev.finished, "a script without a wait finishes in its first frame");

	HandScript thumbs;
	Parses("right thumb 0.2 0.5 0.8\nleft thumb -1 0 0\n", thumbs);
	HandScriptRun t;
	StepHandScript(thumbs, t, 0.0f, ev);
	Check(t.pose.right.thumbJoints && Near(t.pose.right.thumb[0], 0.2f) && Near(t.pose.right.thumb[2], 0.8f),
	      "thumb gives the joints, base to tip");
	Check(!t.pose.left.thumbJoints, "a negative first value: back to the curl alone");

	HandScript littles;
	Parses("left curl 1\nleft little 0\nright little -1\n", littles);
	HandScriptRun lr;
	StepHandScript(littles, lr, 0.0f, ev);
	Check(Near(lr.pose.left.curl, 1.0f) && Near(lr.pose.left.little, 0.0f), "little gives the little finger its own curl");
	Check(lr.pose.right.little < 0.0f, "a negative one: as the curl again");

	HandScript forces;
	Parses("left grip 0.9\nleft force 0\n", forces);
	HandScriptRun fr;
	StepHandScript(forces, fr, 0.0f, ev);
	Check(Near(fr.pose.left.grip, 0.9f) && Near(fr.pose.left.force, 0.0f), "force parses as its own number");
}

void TestPose() {
	std::printf("The controller a scripted hand becomes\n");
	ScriptHand hand;
	hand.position = NiPoint3{0.2f, -0.4f, -0.3f};
	hand.a = true;
	hand.grip = 0.9f;
	hand.trigger = 0.3f;
	hand.stickY = 1.0f;
	const NiPoint3 headPos{1.0f, 1.6f, 2.0f};
	vr::HandPose p = ScriptedHandPose(hand, vr::Quaternion::Identity(), headPos);
	Check(p.valid, "tracked");
	Check(Near(p.position.x, 1.2f) && Near(p.position.y, 1.2f) && Near(p.position.z, 1.7f),
	      "placed from the head");
	Check(vr::ButtonADown(p.buttonsPressed) && vr::GripDown(p.buttonsPressed), "A and grip down");
	Check(!vr::ButtonBDown(p.buttonsPressed) && !vr::StickClickDown(p.buttonsPressed) &&
	          !vr::TrackpadClickDown(p.buttonsPressed),
	      "B, the stick click and the trackpad up");
	Check(!vr::ButtonDown(p.buttonsPressed, vr::openvr::kButtonTrigger) && Near(p.trigger, 0.3f),
	      "a light trigger is an axis, not the button");
	Check(Near(p.thumbY, 1.0f) && Near(p.gripForce, 0.9f) && Near(p.gripPull, 0.9f),
	      "stick and grip axes - the script's grip is the pull and the force alike");
	Check(p.actionInput && p.actionActiveMask == 0x1FF, "as the action path, all nine actions bound");
	Check(p.curlValid && Near(p.curl[0], 0.0f) && Near(p.curl[4], 0.0f),
	      "a skeleton with every finger open");
	hand.curl = 0.9f;
	p = ScriptedHandPose(hand, vr::Quaternion::Identity(), headPos);
	Check(Near(p.curl[1], 0.9f) && Near(p.curl[4], 0.9f), "curl closes every finger");
	hand.little = 0.0f;
	p = ScriptedHandPose(hand, vr::Quaternion::Identity(), headPos);
	Check(Near(p.curl[3], 0.9f) && Near(p.curl[4], 0.0f), "a little finger of its own stays open while the rest close");
	hand.little = -1.0f;
	Check(!p.thumbValid, "no thumb joints unless the script gives them");
	// A grip closed without a squeeze (`left force 0`): the pull alone, the
	// binding's force click (0.3) not reached.
	hand.force = 0.0f;
	p = ScriptedHandPose(hand, vr::Quaternion::Identity(), headPos);
	Check(Near(p.gripPull, 0.9f) && Near(p.gripForce, 0.0f) && !vr::GripDown(p.buttonsPressed),
	      "force 0: the fingers closed, no squeeze, no click");
	hand.force = 0.35f;
	p = ScriptedHandPose(hand, vr::Quaternion::Identity(), headPos);
	Check(Near(p.gripForce, 0.35f) && vr::GripDown(p.buttonsPressed), "force 0.35: the click from 0.3 as the binding");
	hand.force = -1.0f;
	p = ScriptedHandPose(hand, vr::Quaternion::Identity(), headPos);
	Check(Near(p.gripForce, 0.9f) && vr::GripDown(p.buttonsPressed), "negative: the force as the grip again");
	hand.thumbJoints = true;
	hand.thumb[0] = 0.3f;
	hand.thumb[1] = 0.6f;
	hand.thumb[2] = 0.1f;
	p = ScriptedHandPose(hand, vr::Quaternion::Identity(), headPos);
	Check(p.thumbValid && Near(p.thumb[0], 0.3f) && Near(p.thumb[1], 0.6f) && Near(p.thumb[2], 0.1f),
	      "the script's thumb joints, as the skeleton would give them");
	hand.thumbJoints = false;
	hand.curl = 0.0f;

	hand.a = false;
	hand.grip = 0.0f;
	hand.b = true;
	hand.click = true;
	hand.trackpad = true;
	hand.trigger = 1.0f;
	p = ScriptedHandPose(hand, vr::Quaternion::Identity(), headPos);
	Check(vr::ButtonBDown(p.buttonsPressed) && vr::StickClickDown(p.buttonsPressed) &&
	          vr::TrackpadClickDown(p.buttonsPressed) &&
	          vr::ButtonDown(p.buttonsPressed, vr::openvr::kButtonTrigger) &&
	          !vr::GripDown(p.buttonsPressed),
	      "B, click, trackpad, a full trigger; the grip let go");

	// A head turned 90 degrees left (about up): a hand 0.3 m ahead is then
	// 0.3 m to the left in tracking space.
	ScriptHand ahead;
	ahead.position = NiPoint3{0.0f, 0.0f, -0.3f};
	const vr::Quaternion left90 = vr::FromAxisAngle(0.0f, 1.0f, 0.0f, 90.0f);
	p = ScriptedHandPose(ahead, left90, NiPoint3{0.0f, 0.0f, 0.0f});
	Check(Near(p.position.x, -0.3f) && Near(p.position.z, 0.0f), "turned with the head's heading");
	// The same head also tipped down 60 degrees: the hand stays level.
	const vr::Quaternion tipped = left90 * vr::FromAxisAngle(1.0f, 0.0f, 0.0f, -60.0f);
	p = ScriptedHandPose(ahead, tipped, NiPoint3{0.0f, 0.0f, 0.0f});
	Check(Near(p.position.x, -0.3f) && Near(p.position.y, 0.0f), "but not with its pitch");
	const vr::Quaternion heading = HeadingOf(tipped);
	Check(Near(std::fabs(heading.w), std::fabs(left90.w)) && Near(std::fabs(heading.y), std::fabs(left90.y)),
	      "the heading of a tipped head is its yaw alone");

	ScriptHand gone;
	gone.present = false;
	gone.a = true;
	p = ScriptedHandPose(gone, vr::Quaternion::Identity(), headPos);
	Check(!p.valid && p.buttonsPressed == 0, "a controller not present is not tracked and presses nothing");

	ScriptHead head;
	head.yaw = 90.0f;
	const NiPoint3 f = vr::ToMatrix(ScriptHeadOrientation(head)) * NiPoint3{0.0f, 0.0f, -1.0f};
	Check(Near(f.x, -1.0f) && Near(f.z, 0.0f), "a synthetic head's yaw turns it left");

	// The eyes swing about the neck (ScriptHeadPosition): level, the head's
	// position is the eyes; nodded down, the eyes go down and a little
	// forward; turned, sideways - the neck 8 cm behind them stays put.
	ScriptHead level;
	level.position = NiPoint3{0.1f, 1.6f, 0.2f};
	const NiPoint3 eyesLevel = ScriptHeadPosition(level);
	Check(Near(eyesLevel.x, 0.1f) && Near(eyesLevel.y, 1.6f) && Near(eyesLevel.z, 0.2f), "the head level: its position is the eyes");
	ScriptHead down = level;
	down.pitch = -45.0f;
	const NiPoint3 eyesDown = ScriptHeadPosition(down);
	Check(eyesDown.y < 1.6f - 0.07f && eyesDown.y > 1.6f - 0.09f, "nodded 45 degrees down: the eyes about 8 cm lower");
	Check(eyesDown.z < 0.2f - 0.02f && eyesDown.z > 0.2f - 0.04f, "and about 3 cm further forward");
	Check(Near(eyesDown.x, 0.1f), "not sideways");
	ScriptHead straightDown = level;
	straightDown.pitch = -90.0f;
	const NiPoint3 eyesStraightDown = ScriptHeadPosition(straightDown);
	Check(eyesStraightDown.y < 1.6f - 0.15f, "looking straight down: the eyes 15 cm lower, below the neck's level");
	ScriptHead turned = level;
	turned.yaw = 90.0f;
	const NiPoint3 eyesTurned = ScriptHeadPosition(turned);
	Check(eyesTurned.x < 0.1f - 0.07f && eyesTurned.z > 0.2f + 0.07f && Near(eyesTurned.y, 1.6f),
	      "turned left: the eyes swung left and back about the neck, their height kept");
	// The neck itself stays put: the eyes less their offset, turned with the head, is the same point.
	const NiPoint3 neckOffset{0.0f, kScriptNeckToEyeUpMetres, -kScriptNeckToEyeForwardMetres};
	const NiPoint3 neckLevel = eyesLevel - vr::ToMatrix(ScriptHeadOrientation(level)) * neckOffset;
	const NiPoint3 neckDown = eyesDown - vr::ToMatrix(ScriptHeadOrientation(down)) * neckOffset;
	const NiPoint3 neckTurned = eyesTurned - vr::ToMatrix(ScriptHeadOrientation(turned)) * neckOffset;
	Check(Near(neckLevel.x, neckDown.x) && Near(neckLevel.y, neckDown.y) && Near(neckLevel.z, neckDown.z) &&
	          Near(neckLevel.x, neckTurned.x) && Near(neckLevel.y, neckTurned.y) && Near(neckLevel.z, neckTurned.z),
	      "the neck under every pose: one point");
}

void TestConsoleLines() {
	std::printf("The console lines OBVR runs itself\n");
	Check(ExpandScriptConsoleLine("player.equipitem {weapon} 1", 0x00000C0D, 0, 0) == "player.equipitem 00000C0D 1",
	      "{weapon}: the equipped weapon's form ID, eight hex digits");
	Check(ExpandScriptConsoleLine("{near}.activate player", 0, 0xFF000A3B, 0) == "FF000A3B.activate player",
	      "{near}: the item nearest the eyes");
	Check(ExpandScriptConsoleLine("{near} {near} {weapon}", 0xA, 0xB, 0) == "0000000B 0000000B 0000000A",
	      "every occurrence replaced");
	Check(ExpandScriptConsoleLine("tgm", 0xA, 0xB, 0) == "tgm", "a line without either: as written");
	Check(ExpandScriptConsoleLine("{actor}.resurrect 1", 0, 0, 0xFF000A3C) == "FF000A3C.resurrect 1",
	      "{actor}: the actor nearest the player");
	Check(ExpandScriptConsoleLine("{actor} {near}", 0, 0xB, 0) == "00000000 0000000B",
	      "{actor} with nobody loaded: zero, eight digits");

	// {form:<plugin>:<local hex>}: the form ID by the plugin's name, not its load index.
	const ScriptFormResolver mods = [](const std::string& plugin, UInt32& base, bool& light) {
		if (plugin == "OblivionWalkers.esp") {
			base = 0x25000000;
			light = false;
			return true;
		}
		if (plugin == "Light.esl") {
			base = 0xFE003000;
			light = true;
			return true;
		}
		return false;
	};
	bool unresolved = false;
	Check(ExpandScriptConsoleLine("player.placeatme {form:OblivionWalkers.esp:801} 1", 0, 0, 0, &mods, &unresolved) ==
	              "player.placeatme 25000801 1" &&
	          !unresolved,
	      "{form:}: a regular plugin's load index times 2^24 plus the local ID");
	Check(ExpandScriptConsoleLine("{form:Light.esl:801}", 0, 0, 0, &mods, &unresolved) == "FE003801" && !unresolved,
	      "{form:}: a light plugin's base plus the local ID's low twelve bits");
	Check(ExpandScriptConsoleLine("{form:Light.esl:1801}", 0, 0, 0, &mods, &unresolved) == "FE003801",
	      "{form:}: a light plugin takes twelve bits of the local ID");
	Check(ExpandScriptConsoleLine("{form:OblivionWalkers.esp:12801}", 0, 0, 0, &mods, &unresolved) == "25012801",
	      "{form:}: a regular plugin takes twenty-four bits");
	Check(ExpandScriptConsoleLine("x {form:Missing.esp:801} y", 0, 0, 0, &mods, &unresolved) ==
	              "x {form:Missing.esp:801} y" &&
	          unresolved,
	      "{form:} of a plugin not loaded: left as written, and said so");
	unresolved = false;
	Check(ExpandScriptConsoleLine("{form:OblivionWalkers.esp:zz}", 0, 0, 0, &mods, &unresolved) ==
	              "{form:OblivionWalkers.esp:zz}" &&
	          unresolved,
	      "{form:} with no hex ID: left as written, and said so");
	unresolved = false;
	Check(ExpandScriptConsoleLine("{form:OblivionWalkers.esp:801", 0, 0, 0, &mods, &unresolved) ==
	              "{form:OblivionWalkers.esp:801" &&
	          unresolved,
	      "{form:} without its closing brace: as written, and said so");
	unresolved = false;
	Check(ExpandScriptConsoleLine("{form:OblivionWalkers.esp:801}", 0, 0, 0, nullptr, &unresolved) ==
	              "{form:OblivionWalkers.esp:801}" &&
	          unresolved,
	      "{form:} with no resolver: as written, and said so");
	Check(FormIdOfPlugin(0x25000000, false, 0x801) == 0x25000801 && FormIdOfPlugin(0xFE003000, true, 0x801) == 0xFE003801,
	      "the form ID from a plugin's base");

	HandScript script;
	Check(Parses("console player.additem 00000C0D 1\n"
	             "console player.equipitem {weapon} 1\n"
	             "console-at grabbed {near}.disable\n"
	             "console-at other tgm\n"
	             "console-at grabbed player.drop {weapon} 1\n"
	             "wait 1\nmark grabbed\n",
	             script),
	      "a script with console and console-at lines parses");

	ScriptConsoleFeed feed;
	QueueStartConsoleLines(script, feed);
	Check(feed.lines.size() == 2 && feed.lines[0] == "player.additem 00000C0D 1", "the start: the console lines, in order");
	std::vector<std::string> ran;
	auto take = [&ran](const std::string& line) {
		ran.push_back(line);
		return true;
	};
	const float frame = 1.0f / 60.0f;
	ScriptConsoleStep step;
	for (int i = 0; i < 3; ++i) {
		step = StepScriptConsoleFeed(feed, 1.0f, 0x12345678, 0, 0, take);
	}
	Check(!step.handed && !step.dropped && ran.empty(), "the start's lines wait while the world settles: three seconds, none");
	step = StepScriptConsoleFeed(feed, 1.0f, 0x12345678, 0, 0, take);
	Check(step.handed && step.line == "player.additem 00000C0D 1" && ran.size() == 1,
	      "at the settle time the first line, one in a frame");
	step = StepScriptConsoleFeed(feed, frame, 0x12345678, 0, 0, take);
	Check(step.handed && step.line == "player.equipitem 12345678 1", "the next frame the next, {weapon} filled in");
	step = StepScriptConsoleFeed(feed, frame, 0x12345678, 0, 0, take);
	Check(!step.handed && !step.dropped && ran.size() == 2, "nothing left: nothing handed over");

	Check(QueueConsoleLinesAt(script, "grabbed", feed) == 2, "the mark's console-at lines queued, the other mark's not");
	step = StepScriptConsoleFeed(feed, frame, 0x12345678, 0x00ABCDEF, 0, take);
	Check(!step.handed && ran.size() == 2, "held the mark's own frame: the items line comes later in it");
	step = StepScriptConsoleFeed(feed, frame, 0x12345678, 0x00ABCDEF, 0, take);
	Check(!step.handed, "and the frame after, for the items line to be written");
	step = StepScriptConsoleFeed(feed, frame, 0x12345678, 0x00ABCDEF, 0, take);
	Check(step.handed && step.line == "00ABCDEF.disable", "then {near} from the mark's items line - no settle time at a mark");
	step = StepScriptConsoleFeed(feed, frame, 0x12345678, 0x00ABCDEF, 0, take);
	Check(step.handed && step.line == "player.drop 12345678 1", "then the mark's second line");
	Check(QueueConsoleLinesAt(script, "nowhere", feed) == 0, "a mark without console-at lines queues none");
	HandScript marksOnly;
	Parses("console-at a tgm\nwait 1\nmark a\n", marksOnly);
	ScriptConsoleFeed noStart;
	QueueStartConsoleLines(marksOnly, noStart);
	Check(noStart.lines.empty() && noStart.holdSeconds == 0.0f, "no start lines: no settle time for the marks' lines");

	ScriptConsoleFeed busy;
	busy.lines.push_back("tgm");
	UInt32 asked = 0;
	auto refuse = [&asked](const std::string&) {
		++asked;
		return false;
	};
	step = StepScriptConsoleFeed(busy, frame, 0, 0, 0, refuse);
	Check(!step.handed && !step.dropped && busy.next == 0 && asked == 1, "refused (the console's queue full): kept");
	for (UInt32 i = 1; i < kScriptConsoleRefusalsMost; ++i) {
		step = StepScriptConsoleFeed(busy, frame, 0, 0, 0, refuse);
	}
	Check(step.dropped && !step.handed && busy.next == 1 && asked == kScriptConsoleRefusalsMost,
	      "refused frame after frame: given up after the limit");

	ScriptConsoleFeed tooLong;
	tooLong.lines.push_back(std::string(kScriptConsoleLineMost + 1, 'x'));
	tooLong.lines.push_back("tgm");
	ran.clear();
	step = StepScriptConsoleFeed(tooLong, frame, 0, 0, 0, take);
	Check(step.dropped && !step.handed && ran.empty() && tooLong.next == 1,
	      "longer than the console takes: given up without asking");
	step = StepScriptConsoleFeed(tooLong, frame, 0, 0, 0, take);
	Check(step.handed && step.line == "tgm", "and the next line goes on");
	ScriptConsoleFeed fits;
	fits.lines.push_back(std::string(kScriptConsoleLineMost, 'x'));
	step = StepScriptConsoleFeed(fits, frame, 0, 0, 0, take);
	Check(step.handed, "exactly as long as the console takes: handed over");
}

void TestSaveLoad() {
	std::printf("The run's save, loaded from the main menu\n");
	ScriptSaveLoad s;
	Check(!StepScriptSaveLoad(s, false, true, 5.0f), "no save named: never");
	Check(!StepScriptSaveLoad(s, true, false, 5.0f) && s.mainMenuSeconds == 0.0f, "not in the main menu: never");
	Check(!StepScriptSaveLoad(s, true, true, 1.0f), "the main menu up a second: not yet");
	Check(StepScriptSaveLoad(s, true, true, 1.0f) && s.asked == 1, "up two seconds: asked for");
	Check(!StepScriptSaveLoad(s, true, true, 1.0f), "asked once: not again at once");
	Check(!StepScriptSaveLoad(s, true, false, 0.1f) && s.mainMenuSeconds == 0.0f,
	      "the main menu gone (the load under way): the clock starts over");
	ScriptSaveLoad stuck;
	StepScriptSaveLoad(stuck, true, true, kScriptLoadAfterSeconds);
	Check(!StepScriptSaveLoad(stuck, true, true, kScriptLoadRetrySeconds - 0.5f), "still in the main menu: not yet again");
	Check(StepScriptSaveLoad(stuck, true, true, 1.0f) && stuck.asked == 2, "still there after the retry time: asked again");
	StepScriptSaveLoad(stuck, true, true, kScriptLoadRetrySeconds);
	Check(stuck.asked == kScriptLoadAsksMost, "asked a third time");
	Check(!StepScriptSaveLoad(stuck, true, true, 100.0f), "after the last ask: never again");

	// console-menu lines: handed to the main menu's console before the load.
	HandScript menu;
	ScriptParseError err;
	Check(ParseHandScript("console-menu SetRaceScale HighElf 0 1.1\nconsole-menu SetRaceScale HighElf 1 1.1\nwait 1\n", menu,
	                      err) &&
	          menu.consoleMenu.size() == 2 && menu.consoleMenu[1] == "SetRaceScale HighElf 1 1.1",
	      "console-menu lines parse, for the main menu");
	Check(FailsOnLine("console-menu\n") == 1, "console-menu without a command");
	ScriptSaveLoad menuLoad;
	Check(ScriptMenuLinesDue(menuLoad, true, true, 0, 6) == 0, "menu lines: none before the menu has stood two seconds");
	Check(!StepScriptSaveLoad(menuLoad, true, true, 2.5f, true), "with menu lines left the load waits");
	Check(ScriptMenuLinesDue(menuLoad, true, true, 0, 6) == 4, "then four a frame");
	Check(ScriptMenuLinesDue(menuLoad, true, true, 4, 6) == 2, "the rest in the next");
	Check(ScriptMenuLinesDue(menuLoad, true, true, 6, 6) == 0, "all handed: none");
	Check(ScriptMenuLinesDue(menuLoad, false, true, 0, 6) == 0 && ScriptMenuLinesDue(menuLoad, true, false, 0, 6) == 0,
	      "no save, or no main menu: none");
	Check(StepScriptSaveLoad(menuLoad, true, true, 0.1f, false) && menuLoad.asked == 1,
	      "all handed: the load asked for");
}

void TestLoadBox() {
	std::printf("A message box over the run's load, confirmed\n");
	ScriptLoadBox b;
	Check(!StepScriptLoadBox(b, false, true, 5.0f) && b.seconds == 0.0f, "no load asked for: never (a box of the main menu's own)");
	Check(!StepScriptLoadBox(b, true, false, 5.0f) && b.seconds == 0.0f, "no box up: nothing");
	Check(!StepScriptLoadBox(b, true, true, kScriptLoadBoxAfterSeconds - 0.1f), "the box just up: not yet");
	Check(StepScriptLoadBox(b, true, true, 0.2f) && b.confirms == 1, "it has stood: its first button clicked");
	Check(!StepScriptLoadBox(b, true, true, 0.1f), "clicked: not again at once");
	Check(!StepScriptLoadBox(b, true, true, kScriptLoadBoxRetrySeconds - 0.5f), "still up: not yet again");
	Check(StepScriptLoadBox(b, true, true, 1.0f) && b.confirms == 2, "still up after the retry time: clicked again");
	Check(!StepScriptLoadBox(b, true, false, 0.1f) && b.seconds == 0.0f, "the box gone: the clock starts over");
	Check(!StepScriptLoadBox(b, true, true, kScriptLoadBoxAfterSeconds - 0.1f), "a second box: its own wait");
	Check(StepScriptLoadBox(b, true, true, 0.2f) && b.confirms == 3, "and its own click");
	ScriptLoadBox stuck;
	for (UInt32 i = 0; i < kScriptLoadBoxClicksMost; ++i) {
		StepScriptLoadBox(stuck, true, true, kScriptLoadBoxAfterSeconds + kScriptLoadBoxRetrySeconds);
	}
	Check(stuck.confirms == kScriptLoadBoxClicksMost, "clicked as often as allowed");
	Check(!StepScriptLoadBox(stuck, true, true, 100.0f), "after the last click: never again");
}

// The frames in a row after a mark ([Debug] EyeDumpFrames, test/EyeDumpSeries.h).
void TestEyeDumpSeries() {
	EyeDumpSeries series;
	char name[96] = "";
	Check(!StepEyeDumpSeries(series, true, "still", 0, name, sizeof(name)), "0 frames: a mark writes nothing");
	Check(!StepEyeDumpSeries(series, false, "", 3, name, sizeof(name)), "no mark yet: nothing");
	Check(!StepEyeDumpSeries(series, true, "", 3, name, sizeof(name)), "a mark without a name starts nothing");
	Check(StepEyeDumpSeries(series, true, "still", 3, name, sizeof(name)) && std::string(name) == "still-f00",
	      "the mark's own frame is the first of the run");
	Check(StepEyeDumpSeries(series, false, "", 3, name, sizeof(name)) && std::string(name) == "still-f01",
	      "the next frame follows");
	Check(StepEyeDumpSeries(series, true, "turn", 2, name, sizeof(name)) && std::string(name) == "turn-f00",
	      "a new mark mid-run starts its own run from its frame");
	Check(StepEyeDumpSeries(series, false, "", 2, name, sizeof(name)) && std::string(name) == "turn-f01",
	      "the second of two");
	Check(!StepEyeDumpSeries(series, false, "", 2, name, sizeof(name)), "then the run is over");
	Check(!StepEyeDumpSeries(series, false, "", 2, name, sizeof(name)), "and stays over");
	EyeDumpSeries many;
	for (unsigned frame = 0; frame < 30; ++frame) {
		const bool wrote = StepEyeDumpSeries(many, frame == 0, "a", 30, name, sizeof(name));
		if (!wrote || std::string(name) != ("a-f" + std::string(frame < 10 ? "0" : "") + std::to_string(frame))) {
			Check(false, "thirty frames numbered f00 to f29");
			break;
		}
	}
	Check(!StepEyeDumpSeries(many, false, "", 30, name, sizeof(name)), "the thirty-first is not written");
}

// `load` and `hitch`: a game slower than its headset, and one long frame -
// every flow of the parse and of the stall the runtime sleeps.
void TestLoadAndHitch() {
	std::printf("Load and hitch\n");
	HandScript s;
	Check(Parses("load 12\nwait 0.1\nhitch 60\nhitch 20\nmark h\nwait 0.1\nload 0\nwait 0.1\n", s) &&
	          s.steps.size() == 8 && s.steps[0].op == ScriptOp::Load && Near(s.steps[0].values[0], 12.0f) &&
	          s.steps[2].op == ScriptOp::Hitch && Near(s.steps[2].values[0], 60.0f),
	      "load and hitch read with their milliseconds");
	HandScriptRun run;
	HandScriptEvents ev;
	Check(ScriptStallMs(run, ev) == 0, "nothing asked: no stall");
	StepHandScript(s, run, 0.011f, ev);
	Check(Near(run.loadMs, 12.0f) && ScriptStallMs(run, ev) == 12, "the load from its line on");
	StepHandScript(s, run, 0.05f, ev);
	Check(ScriptStallMs(run, ev) == 12 && Near(ev.hitchMs, 0.0f), "it stands in every frame of the wait");
	StepHandScript(s, run, 0.05f, ev);
	Check(Near(ev.hitchMs, 80.0f) && ScriptStallMs(run, ev) == 92 && ev.said.size() == 1,
	      "two hitches in one step add up, on top of the load, in the mark's frame");
	StepHandScript(s, run, 0.011f, ev);
	Check(Near(ev.hitchMs, 0.0f) && ScriptStallMs(run, ev) == 12, "a hitch lasts its one frame");
	StepHandScript(s, run, 0.1f, ev);
	Check(Near(run.loadMs, 0.0f) && ScriptStallMs(run, ev) == 0, "load 0 ends it");
	HandScriptRun half;
	half.loadMs = 12.4f;
	HandScriptEvents none;
	Check(ScriptStallMs(half, none) == 12, "rounded to whole milliseconds, down");
	half.loadMs = 12.5f;
	Check(ScriptStallMs(half, none) == 13, "and up");
	Check(FailsOnLine("wait 1\nload\n") == 2, "load without milliseconds");
	Check(FailsOnLine("load 5 6\n") == 1, "load with two numbers");
	Check(FailsOnLine("load fast\n") == 1, "load not a number");
	Check(FailsOnLine("load -1\n") == 1, "load below 0");
	Check(FailsOnLine("load 1001\n") == 1, "load over a second");
	Check(FailsOnLine("hitch 0\n") == 1, "hitch of nothing");
	Check(FailsOnLine("hitch 5001\n") == 1, "hitch over five seconds");
	Check(FailsOnLine("hitch\n") == 1, "hitch without milliseconds");
	HandScript edges;
	Check(Parses("load 0\nload 1000\nhitch 5000\nhitch 0.5\n", edges) && edges.steps.size() == 4,
	      "the edges read: load 0 and 1000, hitch 5000 and half a millisecond");
}

// `right page`: the tip kept on the tablet's page (test/HandScriptPage.h).
void TestPage() {
	std::printf("A hand kept on the tablet's page\n");
	HandScript s;
	ScriptParseError error;
	Check(ParseHandScript("right page 0.5 0.25 -0.01\nwait 1\nright pos 0.1 0.2 0.3\n", s, error) && s.steps.size() == 3,
	      "page with three values parses");
	Check(s.steps[0].op == ScriptOp::Hand && s.steps[0].right && s.steps[0].hand == HandField::Page &&
	          Near(s.steps[0].values[1], 0.25f) && Near(s.steps[0].values[2], -0.01f),
	      "the page's shares and the way off its face");
	Check(!ParseHandScript("left page 0.5 0.5\n", s, error), "two values: refused");
	ScriptHand hand;
	Check(!hand.onPage, "a hand is not on the page by itself");
	ScriptStep page;
	page.op = ScriptOp::Hand;
	page.hand = HandField::Page;
	page.values[0] = 0.5f;
	page.values[1] = 0.25f;
	page.values[2] = -0.01f;
	const NiPoint3 before = hand.position;
	ApplyHandField(hand, page);
	Check(hand.onPage && Near(hand.page.x, 0.5f) && Near(hand.page.y, 0.25f) && Near(hand.page.z, -0.01f),
	      "page: the hand is kept on it");
	Check(Near(hand.position.x, before.x) && Near(hand.position.y, before.y) && Near(hand.position.z, before.z),
	      "its own place stays for when no tablet is up");
	ScriptStep pos;
	pos.op = ScriptOp::Hand;
	pos.hand = HandField::Pos;
	pos.values[0] = 0.1f;
	ApplyHandField(hand, pos);
	Check(!hand.onPage && Near(hand.position.x, 0.1f), "pos: off the page again");
	// Lost: said once, at the thirtieth frame in a row.
	UInt32 frames = 0;
	int said = 0;
	for (int i = 0; i < 100; ++i) {
		said += StepScriptPageLost(frames, true, false) ? 1 : 0;
	}
	Check(said == 1, "no tablet for a hand sent to its page: said once");
	Check(!StepScriptPageLost(frames, true, true) && frames == 0, "the page back: counted anew");
	for (int i = 0; i < 29; ++i) {
		said += StepScriptPageLost(frames, true, false) ? 1 : 0;
	}
	Check(said == 1 && !StepScriptPageLost(frames, false, false), "a short gap, or no hand sent there: nothing said");
}

// The page from the hand mode's face, and the controller put so that its tip
// is on a place of it.
void TestPagePlace() {
	std::printf("The tip put on the tablet's page\n");
	// A face 0.5 m wide and 0.4 m high, leant and turned, showing the layer's
	// pixels 100..600 by 50..450; the page is 150..550 by 130..450 of them (the
	// tabs' strip above it, a margin left and right).
	vr::MenuQuad face;
	face.valid = true;
	face.centre = NiPoint3{-0.1f, 1.2f, -0.4f};
	const vr::Quaternion turn = vr::FromAxisAngle(0.0f, 1.0f, 0.0f, 25.0f) * vr::FromAxisAngle(1.0f, 0.0f, 0.0f, -60.0f);
	face.right = vr::Rotate(turn, NiPoint3{1.0f, 0.0f, 0.0f});
	face.up = vr::Rotate(turn, NiPoint3{0.0f, 1.0f, 0.0f});
	face.width = 0.5f;
	face.height = 0.4f;
	vr::UiRect crop{100.0f, 50.0f, 600.0f, 450.0f, true};
	vr::UiRect paper{150.0f, 130.0f, 550.0f, 450.0f, true};
	const NiPoint3 tipLocal{0.0f, -0.02f, -0.08f};
	const ScriptPage on = ScriptPageOf(face, crop, paper, tipLocal);
	Check(on.valid && Near(on.width, 0.4f) && Near(on.height, 0.32f), "the page's size on the face");
	vr::HandPose pose;
	pose.valid = true;
	pose.position = NiPoint3{0.3f, 0.3f, 0.3f};
	pose.orientation = (vr::FromAxisAngle(0.0f, 1.0f, 0.0f, 40.0f) * vr::FromAxisAngle(1.0f, 0.0f, 0.0f, -30.0f)).Normalized();
	ScriptHand kept;
	Check(!PutTipOnPage(pose, kept, on) && Near(pose.position.x, 0.3f), "without the command the hand stays");
	const float places[4][3] = {{0.5f, 0.5f, 0.04f}, {0.5f, 0.25f, -0.01f}, {0.0f, 0.0f, 0.0f}, {0.85f, -0.05f, 0.02f}};
	for (const auto& at : places) {
		kept.onPage = true;
		kept.page = NiPoint3{at[0], at[1], at[2]};
		Check(PutTipOnPage(pose, kept, on), "on the page: moved");
		// The tip as the hand mode reads it, on the face as its poke does.
		const NiPoint3 tip = pose.position + vr::Rotate(pose.orientation, tipLocal);
		const NiPoint3 local = tip - face.centre;
		const float u = vr::Dot(local, face.right) / face.width + 0.5f;
		const float v = 0.5f - vr::Dot(local, face.up) / face.height;
		const float pixelX = crop.left + u * (crop.right - crop.left);
		const float pixelY = crop.top + v * (crop.bottom - crop.top);
		Check(Near(pixelX, paper.left + at[0] * 400.0f, 0.05f) && Near(pixelY, paper.top + at[1] * 320.0f, 0.05f),
		      "the tip over the layer's pixel asked for");
		Check(Near(vr::Dot(local, vr::Cross(face.right, face.up)), at[2], 1e-4f), "and as far before the face as asked");
	}
	const vr::PokeSample poke =
		vr::PokeOnQuad(ScriptPagePoint(on, 0.5f, 0.5f, 0.03f), face.centre, face.right, face.up, face.width, face.height,
		               crop.right - crop.left, crop.bottom - crop.top);
	Check(poke.inside && Near(poke.depth, 0.03f, 1e-4f) && Near(poke.pixelX + crop.left, 350.0f, 0.05f) &&
	          Near(poke.pixelY + crop.top, 290.0f, 0.05f),
	      "the page's middle through the hand mode's own poke");
	// No face, no page on it, an empty crop: not valid, and the hand stays.
	vr::MenuQuad none = face;
	none.valid = false;
	Check(!ScriptPageOf(none, crop, paper, tipLocal).valid, "no face: no page");
	vr::UiRect noPaper = paper;
	noPaper.valid = false;
	Check(!ScriptPageOf(face, crop, noPaper, tipLocal).valid, "no paper: no page");
	Check(!ScriptPageOf(face, vr::UiRect{}, paper, tipLocal).valid, "an empty crop: no page");
	const NiPoint3 stays = pose.position;
	Check(!PutTipOnPage(pose, kept, ScriptPage{}) && Near(pose.position.x, stays.x), "no page: the hand stays");
	vr::HandPose gone;
	Check(!PutTipOnPage(gone, kept, on), "a hand not tracked is not moved");
}

}  // namespace

int main() {
	TestPage();
	TestPagePlace();
	TestStartLine();
	TestLoadAndHitch();
	TestEyeDumpSeries();
	TestEndsLine();
	TestParseCommands();
	TestParseErrors();
	TestStepping();
	TestPose();
	TestConsoleLines();
	TestSaveLoad();
	TestLoadBox();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
