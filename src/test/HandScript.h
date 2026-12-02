#pragma once

// The hand script: controllers played from a text file instead of held, so a
// Full VR feature can be run in the game with nobody in the headset
// ([Debug] HandScript, tools/hand-script-run.ps1). This header is the pure
// part - the parser, the clock that walks the script, and the controller
// state a step leaves behind - and is covered by hand_script_test.
//
// A script is one command per line; '#' at a line's start or after a space
// starts a comment.
//
//   wait <seconds>                   let the state stand for that long
//   right|left pos <x> <y> <z>       the hand, metres from the head: x right,
//                                    y up, z back (OpenVR's axes), in the
//                                    head's heading (its yaw only)
//   right|left page <x> <y> <off>    the controller's tip on the tablet's page
//                                    (test/HandScriptPage.h): x and y shares of
//                                    the page from its top left (0.5 0.5 its
//                                    middle; the tabs stand above y 0), off
//                                    metres before its face (negative: through
//                                    it). The hand follows the page as the other
//                                    hand holds it, until a pos line; with no
//                                    tablet up it stays where pos last put it
//   right|left rot <pitch> <yaw> <roll>   degrees, from pointing ahead
//   right|left trigger|grip <0..1>
//   right|left stick <x> <y>
//   right|left a|b|click|trackpad <0|1>
//   right|left present <0|1>         whether the controller is tracked
//   right|left curl <0..1>           all fingers' curl (the fist)
//   right|left little <0..1>         the little finger's curl on its own (a
//                                    sensor that never reads, the tester's
//                                    left controller); negative follows curl
//   right|left thumb <b> <m> <t>     the thumb joint by joint (0..1 each), as the
//                                    full skeleton gives it; a negative first
//                                    value goes back to the curl alone
//   head yaw|pitch <degrees>         a synthetic head, turned
//   head spin <degrees a frame>      and turning: the yaw advanced by this
//                                    much every frame until a head yaw or
//                                    head spin 0 (a slow turn frame by
//                                    frame, for pictures in a row)
//   head pos <x> <y> <z>             and placed, in tracking space
//   head real                        the headset's own pose. The default is a
//                                    synthetic head 1.6 m up looking ahead: a
//                                    sleeping headset gives no valid pose
//                                    (2026-09-27, "head 0" in the state line)
//   head face <0|1>                  the synthetic head's yaw turned each frame
//                                    to the nearest actor in combat with the
//                                    player (a head yaw ends it)
//   mark <name>                      a log line the runner takes a
//                                    screenshot on
//   dump                             SteamVR's CompositorDumpImages
//   mirror                           SteamVR's headset view window
//   log <text>                       a line in OBVR.log
//   key <k> <0|1>                   a keyboard key down or up: a letter or
//                                    digit, or a virtual-key code 0xNN
//   frame <...>                      one recorded frame of the headset and both
//                                    controllers, played as it came for its own
//                                    time (test/PoseRecording.h: a pose
//                                    recording's file is a script of these);
//                                    a hand or head line ends it
//   action <name>                    one of OBVR's own actions, as its settings
//                                    row would fire it (holster_fit)
//   load <ms>                        every frame from now on lasts this many
//                                    milliseconds longer (OBVR sleeps in the
//                                    game's thread): a game slower than its
//                                    headset, 0 to 1000; load 0 ends it
//   hitch <ms>                       the next frame lasts this many
//                                    milliseconds longer, once: a sudden long
//                                    frame, up to 5000
//   count <n> <text>                 for the runner: the log holds the text
//                                    exactly n times
//   console-menu <command>           handed to the main menu's console before
//                                    the run's save is loaded, four a frame
//                                    (test/HandScriptConsole.h): what has to
//                                    stand before the player's model is built,
//                                    a race's scale for one
//   ini <Section> <Key>=<Value>      for the runner: written to OBVR-test.ini
//   console <command>                for the runner: typed into the console once
//                                    the script runs; {weapon} is the equipped
//                                    weapon's form ID. With [Debug]
//                                    HandScriptConsole=1 OBVR hands it to the
//                                    game itself (test/HandScriptConsole.h)
//   console-at <mark> <command>      the same once that mark is written;
//                                    {near} is the item nearest the eyes,
//                                    {actor} the actor nearest the player
//                                    (the mark's "HandScript: actors" line)
//   expect <text> / reject <text>    read by the runner, not by OBVR: the
//                                    log must (must not) contain the text
//   background-at <mark>             for the runner: a window of another
//                                    process is put in front of the game at
//                                    that mark and kept there
//   moved|still <a> <b> <units>      for the runner: the player walked at
//                                    least (at most) this far between two
//                                    marks, by their "player at" lines
//   turned <a> <b> <degrees>         for the runner: the player turned at
//                                    least this much between two marks
//   gazed <a> <b> <degrees>          for the runner: the eyes' heading turned
//                                    at most this much between two marks
//                                    (their "at the mark - the eyes" lines)
//   ends                             for the runner: the game ends by itself
//                                    during the script ("action steamvr_quit",
//                                    vr/VrEvents.h) - its ending is the pass,
//                                    and a game still running 30 s after the
//                                    script finished a problem
//
// The script's time runs on the frames' own time, so a wait is as long in a
// slow frame as in a fast one.

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/Types.h"
#include "game/NiMath.h"
#include "test/PoseRecording.h"

namespace obvr::test {

struct ScriptHand {
	bool present = true;
	NiPoint3 position{0.0f, 0.0f, 0.0f};
	// `right page`: the tip kept on the tablet's page - x and y shares of the
	// page, z metres before its face (test/HandScriptPage.h).
	bool onPage = false;
	NiPoint3 page{0.0f, 0.0f, 0.0f};
	float pitch = 0.0f;
	float yaw = 0.0f;
	float roll = 0.0f;
	float trigger = 0.0f;
	float grip = 0.0f;
	// `left force 0`: the grip's force apart from its pull - fingers closed
	// without a squeeze; negative: as the grip.
	float force = -1.0f;
	float stickX = 0.0f;
	float stickY = 0.0f;
	float curl = 0.0f;
	float little = -1.0f;  // the little finger's own curl; negative: as `curl`
	bool thumbJoints = false;
	float thumb[3] = {0.0f, 0.0f, 0.0f};
	bool a = false;
	bool b = false;
	bool click = false;
	bool trackpad = false;
	// `right index 1`: the controller is an Index (its rings on the
	// trackpads); else a controller with a stick and no trackpad ring.
	bool index = false;
};

struct ScriptHead {
	bool synthetic = true;
	float yaw = 0.0f;
	float pitch = 0.0f;
	// `head roll`: the head tilted to the side, degrees (positive to the
	// left, as a hand's roll) - for what tilts with the view (2026-10-22, the
	// distant trees).
	float roll = 0.0f;
	NiPoint3 position{0.0f, 1.6f, 0.0f};
	// `head face 1`: the yaw turned each frame to face the nearest actor in
	// combat with the player (the camera hook turns it; a fighter circling
	// the scripted player would otherwise leave the head's cone - the yield
	// scenario, 2026-10-12). `head yaw` sets the yaw once and ends it.
	bool faceFighter = false;
	// `head spin <degrees>`: the yaw advanced by this much every frame
	// (SpinHead, from the script runtime), a turn as slow as a frame - what
	// a reflection does from one frame to the next while the head moves
	// (the water's "reset", 2026-11-02). `head yaw` ends it.
	float spinDegreesPerFrame = 0.0f;
};

// A yaw brought back into -180..180.
inline float WrapYawDegrees(float yaw) {
	while (yaw > 180.0f) {
		yaw -= 360.0f;
	}
	while (yaw < -180.0f) {
		yaw += 360.0f;
	}
	return yaw;
}

// One frame of `head spin`: the yaw advanced by the spin.
inline void SpinHead(ScriptHead& head) {
	if (head.spinDegreesPerFrame != 0.0f) {
		head.yaw = WrapYawDegrees(head.yaw + head.spinDegreesPerFrame);
	}
}

// Where the hands start: low in front, as they hang holding controllers.
struct ScriptPose {
	ScriptHand right;
	ScriptHand left;
	ScriptHead head;
	// A `frame` line ran last (test/PoseRecording.h): the head and the hands are
	// that recorded frame's, as they came - until a hand or head line.
	bool recorded = false;
	size_t frame = 0;
	ScriptPose() {
		right.position = NiPoint3{0.20f, -0.45f, -0.30f};
		left.position = NiPoint3{-0.20f, -0.45f, -0.30f};
	}
};

enum class ScriptOp : UInt8 {
	Wait,
	Hand,
	Head,
	Mark,
	Dump,
	Mirror,
	Log,
	Action,
	Key,
	Frame,
	Load,
	Hitch,
};

enum class HandField : UInt8 {
	Pos,
	Rot,
	Trigger,
	Grip,
	Stick,
	A,
	B,
	Click,
	Trackpad,
	Present,
	Curl,
	Thumb,
	Little,
	Index,
	Force,
	Page,
};

enum class HeadField : UInt8 {
	Yaw,
	Pitch,
	Roll,
	Pos,
	Real,
	Face,
	Spin,
};

struct ScriptStep {
	ScriptOp op = ScriptOp::Wait;
	bool right = true;
	HandField hand = HandField::Pos;
	HeadField head = HeadField::Yaw;
	float values[3] = {0.0f, 0.0f, 0.0f};
	std::string text;
	UInt32 line = 0;
};

struct HandScript {
	std::vector<ScriptStep> steps;
	std::vector<std::string> expects;
	std::vector<std::string> rejects;
	// "start main-menu": the script starts on the game's main menu, with no
	// save loaded (the runner names none, `--save continue`), for the laser
	// on the main menu's buttons; the default starts once the player is in
	// the world.
	bool startOnMainMenu = false;
	// "ends": for the runner - the game ends by itself during the script
	// (an "action steamvr_quit"), and that is the pass.
	bool ends = false;
	std::vector<std::string> ini;  // "Section Key=Value", for the runner
	std::vector<std::string> console;  // console commands, for the runner
	std::vector<std::string> consoleAt;  // "<mark> <command>", for the runner
	std::vector<std::string> consoleMenu;  // handed to the main menu's console before the load
	std::vector<std::string> counts;   // "n text", for the runner
	std::vector<std::string> backgroundAt;  // marks, for the runner
	std::vector<std::string> walkChecks;    // "moved|still|turned|gazed a b n", for the runner
	std::vector<PoseSample> frames;         // the `frame` lines' recorded frames, in order
};

struct ScriptParseError {
	UInt32 line = 0;
	std::string message;
};

namespace detail {

// A comment starts at a '#' that opens the line or follows a space - not one
// inside a word, so a console line can name a menu component by its id
// ("ClickMenuButton "#8" 1009").
inline void StripComment(std::string& line) {
	size_t hash = line.find('#');
	while (hash != std::string::npos && hash > 0 && line[hash - 1] != ' ' && line[hash - 1] != '\t') {
		hash = line.find('#', hash + 1);
	}
	if (hash != std::string::npos) {
		line = line.substr(0, hash);
	}
}

inline std::vector<std::string> Tokens(const std::string& line) {
	std::vector<std::string> out;
	size_t i = 0;
	while (i < line.size()) {
		while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) {
			++i;
		}
		const size_t start = i;
		while (i < line.size() && line[i] != ' ' && line[i] != '\t') {
			++i;
		}
		if (i > start) {
			out.push_back(line.substr(start, i - start));
		}
	}
	return out;
}

inline bool Number(const std::string& text, float& out) {
	if (text.empty()) {
		return false;
	}
	char* end = nullptr;
	out = std::strtof(text.c_str(), &end);
	return end != nullptr && *end == '\0';
}

// The rest of the line after the first word, as written.
inline std::string Rest(const std::string& line, const std::string& word) {
	const size_t at = line.find(word);
	size_t i = at + word.size();
	while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) {
		++i;
	}
	std::string rest = line.substr(i);
	while (!rest.empty() && (rest.back() == ' ' || rest.back() == '\t' || rest.back() == '\r')) {
		rest.pop_back();
	}
	return rest;
}

struct FieldName {
	const char* name;
	HandField field;
	int count;
};

constexpr FieldName kHandFields[] = {
	{"pos", HandField::Pos, 3},         {"rot", HandField::Rot, 3},
	{"trigger", HandField::Trigger, 1}, {"grip", HandField::Grip, 1},
	{"stick", HandField::Stick, 2},     {"a", HandField::A, 1},
	{"b", HandField::B, 1},             {"click", HandField::Click, 1},
	{"trackpad", HandField::Trackpad, 1}, {"present", HandField::Present, 1},
	{"curl", HandField::Curl, 1},     {"thumb", HandField::Thumb, 3},
	{"little", HandField::Little, 1},     {"index", HandField::Index, 1},
	{"force", HandField::Force, 1},       {"page", HandField::Page, 3},
};

// A `head` line into its step: the field and its values. Null when read,
// else why not.
inline const char* ParseHeadStep(const std::vector<std::string>& t, ScriptStep& step) {
	if (t.size() < 2) {
		return "head needs a field";
	}
	step.op = ScriptOp::Head;
	int count = 0;
	if (t[1] == "yaw") {
		step.head = HeadField::Yaw;
		count = 1;
	} else if (t[1] == "pitch") {
		step.head = HeadField::Pitch;
		count = 1;
	} else if (t[1] == "roll") {
		step.head = HeadField::Roll;
		count = 1;
	} else if (t[1] == "pos") {
		step.head = HeadField::Pos;
		count = 3;
	} else if (t[1] == "real") {
		step.head = HeadField::Real;
	} else if (t[1] == "face") {
		step.head = HeadField::Face;
		count = 1;
	} else if (t[1] == "spin") {
		step.head = HeadField::Spin;
		count = 1;
	} else {
		return "unknown head field";
	}
	if (static_cast<int>(t.size()) != 2 + count) {
		return "wrong number of values for the head field";
	}
	for (int i = 0; i < count; ++i) {
		if (!Number(t[2 + i], step.values[i])) {
			return "a head value is not a number";
		}
	}
	return nullptr;
}

// A `frame` line (test/PoseRecording.h): its recorded frame kept, the step
// pointing at it. Null when read, else why not.
inline const char* ParseFrameStep(const std::vector<std::string>& t, ScriptStep& step, std::vector<PoseSample>& frames) {
	PoseSample sample;
	if (!ParsePoseSample(t, sample)) {
		return "a frame line not as a pose recording writes it";
	}
	step.op = ScriptOp::Frame;
	step.values[0] = static_cast<float>(frames.size());
	frames.push_back(sample);
	return nullptr;
}

// `load` and `hitch`: the most milliseconds a frame may be made longer by.
inline constexpr float kScriptLoadMostMs = 1000.0f;
inline constexpr float kScriptHitchMostMs = 5000.0f;

// A `load` or `hitch` line: milliseconds every frame (load, 0 ends it) or
// once (hitch, above 0). Null when read, else why not.
inline const char* ParseStallStep(const std::vector<std::string>& t, ScriptStep& step) {
	const bool load = t[0] == "load";
	if (t.size() != 2 || !Number(t[1], step.values[0])) {
		return load ? "load takes milliseconds a frame" : "hitch takes milliseconds";
	}
	const float ms = step.values[0];
	if (load ? !(ms >= 0.0f && ms <= kScriptLoadMostMs) : !(ms > 0.0f && ms <= kScriptHitchMostMs)) {
		return load ? "load takes 0 to 1000 ms" : "hitch takes more than 0 and up to 5000 ms";
	}
	step.op = load ? ScriptOp::Load : ScriptOp::Hitch;
	return nullptr;
}

// The lines that are steps of their own kind: `head`, `frame`, `load` and
// `hitch`. Null when read, else why not.
inline const char* ParseOwnStep(const std::string& word, const std::vector<std::string>& t, ScriptStep& step,
                                std::vector<PoseSample>& frames) {
	if (word == "head") {
		return ParseHeadStep(t, step);
	}
	if (word == "frame") {
		return ParseFrameStep(t, step, frames);
	}
	return ParseStallStep(t, step);
}

// The lines that are the runner's and only checked and kept here: null when
// the line is in order, or what is wrong with it.
inline const char* RunnerLine(const std::string& word, const std::vector<std::string>& t, const std::string& line,
                              HandScript& out) {
	const auto setting = [](const std::string& token) {
		return token.find('=') != std::string::npos && token[0] != '=';
	};
	if (word == "ini") {
		// ini <Section> <Key>=<Value>: a line the runner writes into
		// OBVR-test.ini before the game starts.
		if (t.size() != 3 || !setting(t[2])) {
			return "ini takes a section and Key=Value";
		}
		out.ini.push_back(t[1] + " " + t[2]);
	} else if (word == "ini-at") {
		// ini-at <mark> <Section> <Key>=<Value>: written into OBVR-test.ini
		// when that mark is reached; the hot reload takes it up.
		if (t.size() != 4 || !setting(t[3])) {
			return "ini-at takes a mark, a section and Key=Value";
		}
	} else if (word == "count") {
		// count <n> <text>: the log must hold the text exactly n times.
		float n = 0.0f;
		const std::string rest = Rest(line, word);
		const size_t space = rest.find(' ');
		if (space == std::string::npos || !Number(rest.substr(0, space), n) || n < 0.0f ||
		    Rest(rest, rest.substr(0, space)).empty()) {
			return "count takes a number and text";
		}
		out.counts.push_back(rest);
	} else {
		// background-at <mark>: from that mark on a window of another
		// process stays in front of the game.
		if (t.size() != 2) {
			return "background-at takes one mark";
		}
		out.backgroundAt.push_back(t[1]);
	}
	return nullptr;
}

}  // namespace detail

// Reads a whole script. On a line it cannot read it stops and says which and
// why; nothing of a half-read script is run.
inline bool ParseHandScript(const std::string& text, HandScript& out, ScriptParseError& error) {
	out = HandScript{};
	UInt32 lineNumber = 0;
	size_t pos = 0;
	while (pos <= text.size()) {
		size_t end = text.find('\n', pos);
		if (end == std::string::npos) {
			end = text.size();
		}
		std::string line = text.substr(pos, end - pos);
		pos = end + 1;
		++lineNumber;
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();  // a file saved on Windows
		}
		detail::StripComment(line);
		const std::vector<std::string> t = detail::Tokens(line);
		if (t.empty()) {
			if (end == text.size()) {
				break;
			}
			continue;
		}
		const auto fail = [&](const char* message) {
			error.line = lineNumber;
			error.message = message;
			out = HandScript{};
			return false;
		};
		ScriptStep step;
		step.line = lineNumber;
		const std::string& word = t[0];
		if (word == "wait") {
			if (t.size() != 2 || !detail::Number(t[1], step.values[0]) || step.values[0] < 0.0f) {
				return fail("wait takes one duration in seconds");
			}
			step.op = ScriptOp::Wait;
		} else if (word == "right" || word == "left") {
			if (t.size() < 2) {
				return fail("a hand needs a field");
			}
			step.op = ScriptOp::Hand;
			step.right = word == "right";
			const detail::FieldName* found = nullptr;
			for (const detail::FieldName& f : detail::kHandFields) {
				if (t[1] == f.name) {
					found = &f;
				}
			}
			if (found == nullptr) {
				return fail("unknown hand field");
			}
			if (static_cast<int>(t.size()) != 2 + found->count) {
				return fail("wrong number of values for the hand field");
			}
			step.hand = found->field;
			for (int i = 0; i < found->count; ++i) {
				if (!detail::Number(t[2 + i], step.values[i])) {
					return fail("a hand value is not a number");
				}
			}
		} else if (word == "head" || word == "frame" || word == "load" || word == "hitch") {
			const char* why = detail::ParseOwnStep(word, t, step, out.frames);
			if (why != nullptr) {
				return fail(why);
			}
		} else if (word == "mark") {
			if (t.size() != 2) {
				return fail("mark takes one name without spaces");
			}
			step.op = ScriptOp::Mark;
			step.text = t[1];
		} else if (word == "key") {
			// key <k> <0|1>: a keyboard key down or up, as a player would press
			// it: a single letter or digit, or a virtual-key code as 0xNN.
			float down = 0.0f;
			if (t.size() != 3 || !detail::Number(t[2], down) || (down != 0.0f && down != 1.0f)) {
				return fail("key takes a key and 0 or 1");
			}
			UInt32 code = 0;
			if (t[1].size() == 1 && ((t[1][0] >= '0' && t[1][0] <= '9') || (t[1][0] >= 'A' && t[1][0] <= 'Z'))) {
				code = static_cast<UInt32>(t[1][0]);
			} else if (t[1].size() > 2 && t[1][0] == '0' && (t[1][1] == 'x' || t[1][1] == 'X')) {
				char* stop = nullptr;
				code = static_cast<UInt32>(std::strtoul(t[1].c_str() + 2, &stop, 16));
				if (stop == nullptr || *stop != 0 || code == 0 || code > 0xFE) {
					return fail("key code not understood");
				}
			} else {
				return fail("key code not understood");
			}
			step.op = ScriptOp::Key;
			step.values[0] = static_cast<float>(code);
			step.values[1] = down;
		} else if (word == "action") {
			if (t.size() != 2) {
				return fail("action takes one name");
			}
			step.op = ScriptOp::Action;
			step.text = t[1];
		} else if (word == "dump" || word == "mirror") {
			if (t.size() != 1) {
				return fail("dump and mirror take nothing");
			}
			step.op = word == "dump" ? ScriptOp::Dump : ScriptOp::Mirror;
		} else if (word == "console") {
			// console <command>: typed into the game's console by the runner
			// once the script has started; {weapon} becomes the equipped
			// weapon's form ID.
			const std::string rest = detail::Rest(line, word);
			if (rest.empty()) {
				return fail("console needs a command");
			}
			out.console.push_back(rest);
			continue;
		} else if (word == "console-menu") {
			// console-menu <command>: handed to the main menu's console before
			// the save is loaded (test/HandScriptConsole.h).
			const std::string rest = detail::Rest(line, word);
			if (rest.empty()) {
				return fail("console-menu needs a command");
			}
			out.consoleMenu.push_back(rest);
			continue;
		} else if (word == "console-at") {
			// console-at <mark> <command>: typed by the runner when that mark
			// is reached; {near} becomes the form ID of the item nearest the
			// eyes on that mark's "HandScript: items" line.
			const std::string rest = detail::Rest(line, word);
			if (t.size() < 3) {
				return fail("console-at needs a mark and a command");
			}
			out.consoleAt.push_back(rest);
			continue;
		} else if (word == "ini" || word == "ini-at" || word == "count" || word == "background-at") {
			if (const char* const wrong = detail::RunnerLine(word, t, line, out)) {
				return fail(wrong);
			}
			continue;
		} else if (word == "moved" || word == "still" || word == "turned" || word == "gazed") {
			// moved|still <a> <b> <units>, turned|gazed <a> <b> <degrees>: for
			// the runner - how far the player walked (at least, at most) or
			// turned (at least), or the eyes turned (at most), between two marks.
			float limit = 0.0f;
			if (t.size() != 4 || !detail::Number(t[3], limit) || limit < 0.0f) {
				return fail("moved, still, turned and gazed take two marks and a number");
			}
			out.walkChecks.push_back(word + " " + t[1] + " " + t[2] + " " + t[3]);
			continue;
		} else if (word == "ends") {
			if (t.size() != 1) {
				return fail("ends takes nothing after it");
			}
			out.ends = true;
			continue;
		} else if (word == "start") {
			if (t.size() != 2 || (t[1] != "main-menu" && t[1] != "world")) {
				return fail("start takes main-menu or world");
			}
			out.startOnMainMenu = t[1] == "main-menu";
			continue;
		} else if (word == "log" || word == "expect" || word == "reject") {
			const std::string rest = detail::Rest(line, word);
			if (rest.empty()) {
				return fail("log, expect and reject need text");
			}
			if (word == "expect") {
				out.expects.push_back(rest);
				continue;
			}
			if (word == "reject") {
				out.rejects.push_back(rest);
				continue;
			}
			step.op = ScriptOp::Log;
			step.text = rest;
		} else {
			return fail("unknown command");
		}
		out.steps.push_back(step);
		if (end == text.size()) {
			break;
		}
	}
	return true;
}

// The tablet's page in tracking space as the last frame placed it, for the
// hands a script keeps on it (`right page`; test/HandScriptPage.h makes it
// and puts the hands there).
struct ScriptPage {
	bool valid = false;
	NiPoint3 topLeft{0.0f, 0.0f, 0.0f};
	NiPoint3 right{1.0f, 0.0f, 0.0f};   // along its top edge, a unit
	NiPoint3 down{0.0f, -1.0f, 0.0f};   // down its left edge, a unit
	NiPoint3 normal{0.0f, 0.0f, 1.0f};  // out of its face
	float width = 0.0f;                 // metres
	float height = 0.0f;
	NiPoint3 tipLocal{0.0f, 0.0f, 0.0f};  // the tapping tip in its controller's frame
};

// Where a script is.
struct HandScriptRun {
	size_t next = 0;
	float waitLeft = 0.0f;
	bool finished = false;
	ScriptPose pose;
	ScriptPage page;  // noted by the game each frame, not walked by the script
	float loadMs = 0.0f;  // `load`: every frame this much longer, until load 0
};

// What a step of the clock did besides the pose, for the runtime to act on.
struct HandScriptEvents {
	std::vector<const ScriptStep*> said;  // marks and log lines, in order
	std::vector<const ScriptStep*> actions;  // OBVR actions asked for, in order
	std::vector<const ScriptStep*> keys;     // keys to press or let go, in order
	bool dump = false;
	bool mirror = false;
	bool finished = false;  // the script ran out in this step
	float hitchMs = 0.0f;   // `hitch`: this frame this much longer, once
};

// How many milliseconds this frame is made longer by: the load's and this
// step's hitches, rounded to whole milliseconds (the sleep's own unit).
inline UInt32 ScriptStallMs(const HandScriptRun& run, const HandScriptEvents& events) {
	const float ms = run.loadMs + events.hitchMs;
	return ms > 0.0f ? static_cast<UInt32>(ms + 0.5f) : 0u;
}

inline void ApplyHandField(ScriptHand& hand, const ScriptStep& s) {
	const float* v = s.values;
	switch (s.hand) {
	case HandField::Pos:
		hand.position = NiPoint3{v[0], v[1], v[2]};
		hand.onPage = false;
		break;
	case HandField::Page:
		hand.page = NiPoint3{v[0], v[1], v[2]};
		hand.onPage = true;
		break;
	case HandField::Rot:
		hand.pitch = v[0];
		hand.yaw = v[1];
		hand.roll = v[2];
		break;
	case HandField::Trigger:
		hand.trigger = v[0];
		break;
	case HandField::Grip:
		hand.grip = v[0];
		break;
	case HandField::Stick:
		hand.stickX = v[0];
		hand.stickY = v[1];
		break;
	case HandField::A:
		hand.a = v[0] != 0.0f;
		break;
	case HandField::B:
		hand.b = v[0] != 0.0f;
		break;
	case HandField::Click:
		hand.click = v[0] != 0.0f;
		break;
	case HandField::Trackpad:
		hand.trackpad = v[0] != 0.0f;
		break;
	case HandField::Present:
		hand.present = v[0] != 0.0f;
		break;
	case HandField::Curl:
		hand.curl = v[0];
		break;
	case HandField::Thumb:
		hand.thumbJoints = v[0] >= 0.0f;
		for (int j = 0; j < 3; ++j) {
			hand.thumb[j] = v[j];
		}
		break;
	case HandField::Little:
		hand.little = v[0];
		break;
	case HandField::Index:
		hand.index = v[0] != 0.0f;
		break;
	case HandField::Force:
		hand.force = v[0];
		break;
	}
}

inline void ApplyHeadField(ScriptHead& head, const ScriptStep& s) {
	switch (s.head) {
	case HeadField::Yaw:
		head.synthetic = true;
		head.yaw = s.values[0];
		head.faceFighter = false;
		head.spinDegreesPerFrame = 0.0f;
		break;
	case HeadField::Spin:
		head.synthetic = true;
		head.spinDegreesPerFrame = s.values[0];
		break;
	case HeadField::Pitch:
		head.synthetic = true;
		head.pitch = s.values[0];
		break;
	case HeadField::Roll:
		head.synthetic = true;
		head.roll = s.values[0];
		break;
	case HeadField::Pos:
		head.synthetic = true;
		head.position = NiPoint3{s.values[0], s.values[1], s.values[2]};
		break;
	case HeadField::Real:
		head.synthetic = false;
		head.faceFighter = false;
		break;
	case HeadField::Face:
		head.synthetic = true;
		head.faceFighter = s.values[0] != 0.0f;
		break;
	}
}

// Moves the script on by dt seconds: every command up to the next wait that
// has not run out is carried out, in order. A wait's leftover carries into
// the next, so the script keeps its own time across uneven frames. A mark
// ends the step: the frame it is written in shows the state the commands
// before it made, not the ones after it (the picture at a mark is of that
// frame).
inline void StepHandScript(const HandScript& script, HandScriptRun& run, float dt,
                           HandScriptEvents& events) {
	events = HandScriptEvents{};
	if (run.finished) {
		return;
	}
	run.waitLeft -= dt;
	bool marked = false;
	while (!marked && run.waitLeft <= 0.0f && run.next < script.steps.size()) {
		const ScriptStep& s = script.steps[run.next++];
		switch (s.op) {
		case ScriptOp::Wait:
			run.waitLeft += s.values[0];
			break;
		case ScriptOp::Hand:
			ApplyHandField(s.right ? run.pose.right : run.pose.left, s);
			run.pose.recorded = false;
			break;
		case ScriptOp::Head:
			ApplyHeadField(run.pose.head, s);
			run.pose.recorded = false;
			break;
		case ScriptOp::Mark:
			marked = true;
			events.said.push_back(&s);
			break;
		case ScriptOp::Key: {
			// The game reads the keys once a frame: a key let go in the frame
			// it went down (or pressed again in the frame it was let go) is
			// never seen. So the step ends before it - the next frame sends it,
			// the waits keep counting (a long frame's stall swallowed the 0.2 s
			// of an Escape tap, the intro never skipped, 2026-11-13).
			bool sameKey = false;
			for (const ScriptStep* earlier : events.keys) {
				sameKey = sameKey || earlier->values[0] == s.values[0];
			}
			if (sameKey) {
				--run.next;
				marked = true;  // ends the step like a mark, without saying one
				break;
			}
			events.keys.push_back(&s);
			break;
		}
		case ScriptOp::Action:
			events.actions.push_back(&s);
			break;
		case ScriptOp::Log:
			events.said.push_back(&s);
			break;
		case ScriptOp::Dump:
			events.dump = true;
			break;
		case ScriptOp::Mirror:
			events.mirror = true;
			break;
		case ScriptOp::Frame:
			run.pose.recorded = true;
			run.pose.frame = static_cast<size_t>(s.values[0]);
			run.waitLeft += script.frames[run.pose.frame].dt;
			break;
		case ScriptOp::Load:
			run.loadMs = s.values[0];
			break;
		case ScriptOp::Hitch:
			events.hitchMs += s.values[0];
			break;
		}
	}
	if (run.waitLeft <= 0.0f && run.next >= script.steps.size()) {
		run.finished = true;
		events.finished = true;
	}
}

}  // namespace obvr::test
