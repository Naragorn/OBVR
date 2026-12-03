// The body - and with it the arms - in a conversation and a merchant's barter
// (camera/FrameLogic.h BodyAwayForMenus). Nadi's Windows run of 2026-12-03:
// "in dialogen und inv verschwanden auf einmal meine arme". The hands stay
// pinned there ("Hands: menu Dialog (0x3F1) - the hands stay", OBVR.log 5510),
// but the body went for the whole conversation and the barter over it
// ("Body: the engine's head tracking given back to the player" at each
// opening, 5506 and 8411, "the lean starts over - the body was away" at each
// close) - and with the body the only arms drawn: [Hands] HideArms hides the
// first-person ones, the body's arms reach the hands.
//
// Frame by frame as that run had them (OBVR.log 5499-5729, 8406-8889): the
// world, the approach (the engine's SetDialogCamera calls while the speaker
// turns, no menu yet), menu mode with the stack read empty, the Dialog menu
// with the calls still coming and without them, the barter over it, a box
// over the barter, back, persuasion, closed. On no frame may the body go
// while the hands stay. And what still takes it: the Esc menu over a
// conversation, the race menu (the engine's face view), the setting off,
// outside Full VR.

#include <cstdio>

#include "camera/FrameLogic.h"
#include "game/MenuType.h"

using namespace obvr;
using namespace obvr::game;
using obvr::camera::BodyAwayForMenus;
using obvr::camera::HandsAwayForMenus;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

struct Frame {
	const char* what;
	bool menuMode;
	UInt32 stack[3];
	UInt32 count;
};

constexpr Frame kConversation[] = {
	{"the world", false, {}, 0},
	{"the approach, the speaker turning", false, {}, 0},
	{"the approach's last call", false, {}, 0},
	{"menu mode, the stack read empty", true, {}, 0},
	{"the Dialog menu, the calls still coming", true, {kMenuIdDialog}, 1},
	{"talking", true, {kMenuIdDialog}, 1},
	{"the barter over it", true, {kMenuIdDialog, kMenuIdContainer}, 2},
	{"a box over the barter", true, {kMenuIdDialog, kMenuIdContainer, kMenuIdMessage}, 3},
	{"the barter again", true, {kMenuIdDialog, kMenuIdContainer}, 2},
	{"back in the conversation, a call", true, {kMenuIdDialog}, 1},
	{"persuasion", true, {kMenuIdDialog, kMenuIdPersuasion}, 2},
	{"closed", false, {}, 0},
};

void TestConversation() {
	std::printf("A conversation and its barter, frame by frame\n");
	UInt32 handsAway = 0;
	UInt32 bodyAway = 0;
	for (const Frame& f : kConversation) {
		const bool hands = HandsAwayForMenus(true, f.menuMode, f.stack, f.count);
		const bool body = BodyAwayForMenus(true, true, f.menuMode, f.stack, f.count);
		handsAway += hands ? 1u : 0u;
		bodyAway += body ? 1u : 0u;
		if (body && !hands) {
			std::printf("        %s: the body away, the hands stay\n", f.what);
		}
	}
	Check(handsAway == 0, "the hands stay on every frame");
	Check(bodyAway == 0, "the body stays with them on every frame - its arms with it");
}

void TestStillAway() {
	std::printf("What still takes the body\n");
	const UInt32 pauseOverTalk[] = {kMenuIdDialog, kMenuIdPause};
	Check(BodyAwayForMenus(true, true, true, pauseOverTalk, 2) && HandsAwayForMenus(true, true, pauseOverTalk, 2),
	      "the Esc menu over a conversation: the body and the hands go");
	const UInt32 race[] = {kMenuIdRaceSex};
	Check(BodyAwayForMenus(true, true, true, race, 1) && !HandsAwayForMenus(true, true, race, 1),
	      "the race menu: the body goes (the engine's face view), the hands stay");
	const UInt32 talk[] = {kMenuIdDialog};
	Check(BodyAwayForMenus(true, false, true, talk, 1), "HandsInMenus off: a conversation takes it, as every menu");
	Check(BodyAwayForMenus(false, true, true, talk, 1), "outside Full VR: a conversation takes it, as every menu");
	Check(!BodyAwayForMenus(true, false, false, talk, 0), "no menu mode: never away, the approach neither");
}

}  // namespace

int main() {
	TestConversation();
	TestStillAway();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
