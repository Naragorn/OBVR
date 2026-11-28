// Checks the settings' "Back to first person" decision (camera/hands/ViewBack.h):
// when the switch is made and what the player is told when it is not.

#include <cstdio>
#include <cstring>

#include "camera/hands/ViewBack.h"

using namespace obvr::camera::hands;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// Standing in the world, in third person, nothing the engine holds.
ViewBackInput Stuck() {
	ViewBackInput in;
	in.inWorld = true;
	in.thirdPerson = true;
	return in;
}

void TestSwitches() {
	std::printf("The switch is made\n");
	Check(DecideViewBack(Stuck()) == ViewBackVerdict::Switch, "standing in third person: switch");
	ViewBackInput riding = Stuck();
	riding.sitMountBytes = 0;
	Check(DecideViewBack(riding) == ViewBackVerdict::Switch, "riding at a walk (no animation byte set): switch");
	ViewBackInput up = Stuck();
	up.knockState = 0;
	Check(DecideViewBack(up) == ViewBackVerdict::Switch, "knock state 0 (standing): switch");
	ViewBackInput none = Stuck();
	none.knockState = -1;
	Check(DecideViewBack(none) == ViewBackVerdict::Switch, "knock state -1 (no high process): switch");
}

void TestRefusals() {
	std::printf("Refusals, each with its own words\n");
	ViewBackInput in = Stuck();
	in.inWorld = false;
	Check(DecideViewBack(in) == ViewBackVerdict::NotInGame, "not in a cell (loading, main menu): not in the game");
	in = Stuck();
	in.thirdPerson = false;
	Check(DecideViewBack(in) == ViewBackVerdict::AlreadyFirst, "already first person: nothing to do");
	in = Stuck();
	in.dead = true;
	Check(DecideViewBack(in) == ViewBackVerdict::Dead, "dead: refused");
	in = Stuck();
	in.sitMountBytes = 0x0001;
	Check(DecideViewBack(in) == ViewBackVerdict::EngineOwned, "sit down / mount byte: engine's own");
	in = Stuck();
	in.sitMountBytes = 0x0100;
	Check(DecideViewBack(in) == ViewBackVerdict::EngineOwned, "get up / dismount byte: engine's own");
	in = Stuck();
	in.sitSleepState = 4;
	Check(DecideViewBack(in) == ViewBackVerdict::EngineOwned, "seated: engine's own");
	in = Stuck();
	in.sitSleepState = 8;
	Check(DecideViewBack(in) == ViewBackVerdict::EngineOwned, "asleep: engine's own");
	for (int knock = 1; knock <= 6; ++knock) {
		in = Stuck();
		in.knockState = knock;
		Check(DecideViewBack(in) == ViewBackVerdict::EngineOwned, "knocked down or getting up: engine's own");
	}
}

void TestOrder() {
	std::printf("Which reason wins when several hold\n");
	ViewBackInput in = Stuck();
	in.inWorld = false;
	in.dead = true;
	in.thirdPerson = false;
	in.sitSleepState = 4;
	Check(DecideViewBack(in) == ViewBackVerdict::NotInGame, "no world beats everything");
	in = Stuck();
	in.dead = true;
	in.thirdPerson = false;
	in.knockState = 2;
	Check(DecideViewBack(in) == ViewBackVerdict::Dead, "dead beats first person and the knock");
	in = Stuck();
	in.thirdPerson = false;
	in.sitSleepState = 4;
	Check(DecideViewBack(in) == ViewBackVerdict::AlreadyFirst, "first person beats the engine's hold");
}

void TestNotices() {
	std::printf("The words the player reads\n");
	Check(ViewBackNotice(ViewBackVerdict::Switch) == nullptr, "a switch needs no notice");
	const ViewBackVerdict refused[] = {ViewBackVerdict::NotInGame, ViewBackVerdict::AlreadyFirst,
	                                   ViewBackVerdict::Dead, ViewBackVerdict::EngineOwned};
	bool all = true;
	bool distinct = true;
	for (UInt32 i = 0; i < 4; ++i) {
		const char* text = ViewBackNotice(refused[i]);
		all = all && text != nullptr && text[0] != '\0' && std::strlen(text) < 100;
		for (UInt32 j = i + 1; j < 4; ++j) {
			distinct = distinct && std::strcmp(text, ViewBackNotice(refused[j])) != 0;
		}
	}
	Check(all, "every refusal has a short notice");
	Check(distinct, "no two refusals say the same");
	Check(std::strcmp(ViewBackName(ViewBackVerdict::Switch), "switch") == 0 &&
	      std::strcmp(ViewBackName(ViewBackVerdict::EngineOwned), "engine-owned") == 0,
	      "the log names");
}

}  // namespace

int main() {
	std::printf("OBVR view back test\n\n");
	TestSwitches();
	TestRefusals();
	TestOrder();
	TestNotices();
	if (g_failures == 0) {
		std::printf("\nAll checks passed.\n");
		return 0;
	}
	std::printf("\n%d check(s) failed.\n", g_failures);
	return 1;
}
