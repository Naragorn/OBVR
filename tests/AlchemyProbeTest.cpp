// Checks the alchemy probe's decisions (game/AlchemyProbeLogic.h): the marks it
// answers, the bowl's rules from the game's menu, the interface fields a menu
// made unseen may leave changed, and when that menu may be made at all.

#include <cstdio>

#include "game/AlchemyProbeLogic.h"

using namespace obvr;
using namespace obvr::game::alchemy;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

void TestMarks() {
	std::printf("marks\n");
	Check(ActionOfMark("alchemy-tree") == ProbeAction::Tree, "alchemy-tree is the tree");
	Check(ActionOfMark("alchemy-tree-2") == ProbeAction::Tree, "a suffix keeps the action");
	Check(ActionOfMark("alchemy-predict") == ProbeAction::Predict, "alchemy-predict predicts");
	Check(ActionOfMark("alchemy-create-four") == ProbeAction::Create, "alchemy-create creates");
	Check(ActionOfMark("alchemy-menu") == ProbeAction::ReadOpenMenu, "alchemy-menu reads the open menu");
	Check(ActionOfMark("alchemy-after") == ProbeAction::After, "alchemy-after reads the state later");
	Check(ActionOfMark("start") == ProbeAction::None, "another mark is none");
	Check(ActionOfMark("alchemy") == ProbeAction::None, "the bare word is none");
	Check(ActionOfMark("") == ProbeAction::None, "an empty mark is none");
	Check(ActionOfMark(nullptr) == ProbeAction::None, "no mark is none");
}

void TestBowl() {
	std::printf("bowl\n");
	const UInt32 two[] = {0x11, 0x22};
	Check(BowlTakes(two, 2, 0x33, true) == BowlVerdict::Takes, "a third kind goes in");
	Check(BowlTakes(two, 2, 0x22, true) == BowlVerdict::AlreadyIn, "a kind already in is refused");
	Check(BowlTakes(two, 2, 0x33, false) == BowlVerdict::NotIngredient, "not an ingredient is refused");
	Check(BowlTakes(two, 2, 0, true) == BowlVerdict::NotIngredient, "no form is refused");
	Check(BowlTakes(nullptr, 0, 0x33, true) == BowlVerdict::Takes, "an empty bowl takes one");
	const UInt32 four[] = {0x11, 0x22, 0x33, 0x44};
	Check(BowlTakes(four, 4, 0x55, true) == BowlVerdict::Full, "a fifth kind finds the bowl full");
	Check(BowlTakes(four, 4, 0x44, true) == BowlVerdict::AlreadyIn, "full, a kind already in says so first");
	Check(BowlTakes(four, 4, 0x55, false) == BowlVerdict::NotIngredient, "full, not an ingredient says so first");
}

void TestCreate() {
	std::printf("create\n");
	Check(CreateAllowed(2.0f), "the button on: Create");
	Check(!CreateAllowed(1.0f), "the button off (no shared effect): no Create");
	Check(!CreateAllowed(0.0f), "no button value: no Create");
}

void TestFormIds() {
	std::printf("form ids\n");
	UInt32 ids[4] = {};
	Check(ParseFormIds("0001D05A 00033663", ids, 4) == 2 && ids[0] == 0x1D05A && ids[1] == 0x33663,
	      "two ids, space separated");
	Check(ParseFormIds(" a, B ,c", ids, 4) == 3 && ids[0] == 0xA && ids[1] == 0xB && ids[2] == 0xC,
	      "commas, spaces and either case");
	Check(ParseFormIds("1 2 3 4 5", ids, 4) == 4 && ids[3] == 4, "no more than the capacity");
	Check(ParseFormIds("11 zz 22", ids, 4) == 1 && ids[0] == 0x11, "a word not hexadecimal ends the list");
	Check(ParseFormIds("123456789", ids, 4) == 0, "nine digits are refused");
	Check(ParseFormIds("FFFFFFFF", ids, 4) == 1 && ids[0] == 0xFFFFFFFFu, "eight digits are read");
	Check(ParseFormIds("", ids, 4) == 0, "an empty text reads none");
	Check(ParseFormIds("   ", ids, 4) == 0, "spaces alone read none");
	Check(ParseFormIds(nullptr, ids, 4) == 0, "no text reads none");
	Check(ParseFormIds("1", nullptr, 4) == 0, "nowhere to write reads none");
}

InterfaceState Calm() {
	InterfaceState s;
	s.menuMode = 1;
	return s;
}

void TestDifferences() {
	std::printf("differences\n");
	const InterfaceState a = Calm();
	Check(InterfaceDifferences(a, a) == 0, "the same state differs in nothing");
	struct Case {
		void (*change)(InterfaceState&);
		UInt32 bit;
		const char* what;
	};
	const Case cases[] = {
		{[](InterfaceState& s) { s.stack[3] = 0x410; }, 1u, "a stack slot"},
		{[](InterfaceState& s) { s.overTile = 7; }, 2u, "the tile under the cursor"},
		{[](InterfaceState& s) { s.overMenu = 7; }, 4u, "the menu under the cursor"},
		{[](InterfaceState& s) { s.topMenu = 7; }, 8u, "the top menu"},
		{[](InterfaceState& s) { s.timers = 2; }, 16u, "the timers"},
		{[](InterfaceState& s) { s.menuMode = 4; }, 32u, "the menu mode"},
		{[](InterfaceState& s) { s.lockForFade = 1; }, 64u, "the fade lock"},
		{[](InterfaceState& s) { s.menuBackground = 1; }, 128u, "the menu background"},
		{[](InterfaceState& s) { s.alchemyMenuLoaded = true; }, 256u, "the alchemy menu loaded"},
	};
	for (const Case& c : cases) {
		InterfaceState b = a;
		c.change(b);
		Check(InterfaceDifferences(a, b) == c.bit, c.what);
	}
	InterfaceState both = a;
	both.menuMode = 4;
	both.menuBackground = 1;
	Check(InterfaceDifferences(a, both) == (32u | 128u), "two fields give both bits");
}

void TestUnseen() {
	std::printf("unseen menu\n");
	const InterfaceState calm = Calm();
	Check(UnseenMenuAllowed(calm, true, 2) == UnseenVerdict::Go, "calm, a mortar, ingredients: go");
	InterfaceState up = calm;
	up.alchemyMenuLoaded = true;
	Check(UnseenMenuAllowed(up, true, 2) == UnseenVerdict::AlchemyMenuUp, "the game's alchemy menu up: refused");
	InterfaceState menu = calm;
	menu.menuMode = 3;
	Check(UnseenMenuAllowed(menu, true, 2) == UnseenVerdict::InMenu, "menu mode: refused");
	InterfaceState stacked = calm;
	stacked.stack[0] = 1001;
	Check(UnseenMenuAllowed(stacked, true, 2) == UnseenVerdict::InMenu, "a menu on the stack: refused");
	Check(UnseenMenuAllowed(calm, false, 2) == UnseenVerdict::NoMortar, "no mortar: refused");
	Check(UnseenMenuAllowed(calm, true, 0) == UnseenVerdict::NoIngredient, "no ingredient: refused");
	Check(UnseenMenuAllowed(up, false, 0) == UnseenVerdict::AlchemyMenuUp, "the menu up wins over the rest");
	Check(StackDepth(calm) == 0, "an empty stack is 0 deep");
	InterfaceState deep = calm;
	deep.stack[0] = 1;
	deep.stack[1] = 0x410;
	deep.stack[3] = 5;
	Check(StackDepth(deep) == 2, "the depth stops at the first empty slot");
}

}  // namespace

int main() {
	TestMarks();
	TestBowl();
	TestFormIds();
	TestCreate();
	TestDifferences();
	TestUnseen();
	std::printf("%s\n", g_failures == 0 ? "all passed" : "FAILURES");
	return g_failures == 0 ? 0 : 1;
}
