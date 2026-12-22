// Checks the decision behind Render.UnpausedMenus: which menus keep the world
// running, that everything opened from a conversation still pauses, and
// that outside menu mode or with the option off the answer is vanilla's.

#include <cstdio>

#include "game/MenuPausePolicy.h"

namespace {

using namespace obvr::game;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

void TestPlayerControls() {
	std::printf("The player's controls under a menu\n");
	Check(PlayerControlsRunUnderMenu(true, true, kMenuIdContainer), "the sticks walk under a container's menu: run");
	Check(!PlayerControlsRunUnderMenu(true, false, kMenuIdContainer), "the sticks still: gated as vanilla");
	Check(!PlayerControlsRunUnderMenu(true, true, kMenuIdInventory), "walking wanted under the inventory: gated");
	Check(!PlayerControlsRunUnderMenu(true, true, kMenuIdLockPick), "under the lock's minigame: gated");
	Check(!PlayerControlsRunUnderMenu(true, true, kMenuIdNone), "a stack that reads empty: gated");
	Check(PlayerControlsRunUnderMenu(false, false, kMenuIdNone), "outside menu mode: run, as they do");
	Check(PlayerControlsRunUnderMenu(false, true, kMenuIdContainer), "outside menu mode whatever is asked");
	Check(!PlayerControlsRunUnderMenu(true, true, kMenuIdContainer, true),
	      "a merchant's barter: gated as vanilla, the sticks do not walk off");
	Check(PlayerControlsRunUnderMenu(false, true, kMenuIdContainer, true), "outside menu mode a barter flag is moot");
	// The tablet (docs/inventory-tablet-spec.md 4.6, stage 4): the sticks
	// walk under its menus too.
	Check(PlayerControlsRunUnderMenu(true, true, kMenuIdInventory, false, true),
	      "the tablet's menus up and the world running behind them: the sticks walk");
	Check(!PlayerControlsRunUnderMenu(true, false, kMenuIdInventory, false, true),
	      "the tablet up, the sticks still: gated as vanilla");
	Check(!PlayerControlsRunUnderMenu(true, true, kMenuIdInventory, false, false),
	      "the inventory not on the tablet: gated");
}

void TestPlayerControlReads() {
	std::printf("What the player's controls read under a menu\n");
	// The walk: forward, back, the slides, run, always run, auto move.
	const UInt32 walk[] = {kControlForward, kControlBack, kControlSlideLeft, kControlSlideRight,
	                       kControlRun,     kControlAlwaysRun, kControlAutoMove};
	for (UInt32 c : walk) {
		Check(PlayerControlReadUnderMenu(c), "a walking control passes");
	}
	// The click is the attack's button: never an attack under a menu.
	Check(!PlayerControlReadUnderMenu(kControlAttack), "the attack (the menu's click) reads 0");
	Check(!PlayerControlReadUnderMenu(kControlActivate), "activate reads 0");
	Check(!PlayerControlReadUnderMenu(kControlBlock), "block reads 0");
	Check(!PlayerControlReadUnderMenu(kControlCast), "cast reads 0");
	Check(!PlayerControlReadUnderMenu(kControlJump), "jump reads 0");
	Check(!PlayerControlReadUnderMenu(kControlMenuMode), "the menu key reads 0 - the menus take it");
	Check(!PlayerControlReadUnderMenu(kControlGrab), "grab reads 0");
	Check(!PlayerControlReadUnderMenu(kControlSneak), "sneak reads 0");
	Check(!PlayerControlReadUnderMenu(29), "the mouse buttons past the map read 0");
	// A book read from the hand that holds it (vr/HeldBookRead.h): the grab key
	// passes, so walking under the page does not let the book drop.
	Check(PlayerControlReadUnderMenu(kControlGrab, true), "a held book read: grab passes");
	Check(!PlayerControlReadUnderMenu(kControlAttack, true), "a held book read: the attack still reads 0");
	Check(!PlayerControlReadUnderMenu(kControlActivate, true), "a held book read: activate still reads 0");
	Check(PlayerControlReadUnderMenu(kControlForward, true), "a held book read: the walk passes");
	Check(!PlayerControlReadUnderMenu(kControlGrab, false), "no held book read: grab reads 0");
}

void TestPlayerAnimData() {
	std::printf("The player's own anim data during its update under the tablet\n");
	Check(PlayerOwnAnimDataForSpan(true, true), "walking under the tablet, the figure's set: the player's own stands in");
	Check(!PlayerOwnAnimDataForSpan(true, false), "no figure's anim data: nothing to take off");
	Check(!PlayerOwnAnimDataForSpan(false, true), "standing, or under a container: the menus' as vanilla");
	Check(!PlayerOwnAnimDataForSpan(false, false), "neither: nothing touched");
}

// The anim data's play (0x00474530) asks IsMenuMode at three sites that, in
// a menu, hold the player's third-person skeleton to the one sequence played
// last: the walk's beside a torch's arm was cleared and the walk read no step
// (docs/inventory-tablet-spec.md 24).
void TestPlayerSkeletonUnderMenu() {
	std::printf("The player's third-person skeleton while its update runs under a menu\n");
	Check(!PlayerSkeletonSeesMenu(true, true),
	      "the player's update under a walked menu: no menu - the walk and the torch's arm side by side");
	Check(PlayerSkeletonSeesMenu(true, false), "a menu up, outside the player's update: the menu's rule as vanilla");
	Check(!PlayerSkeletonSeesMenu(false, false), "no menu: no menu");
	Check(!PlayerSkeletonSeesMenu(false, true), "no menu, whatever the span says: no menu");
}

void TestPlayerWheel() {
	std::printf("The mouse wheel the player's controls read\n");
	Check(!PlayerControlsReadAxis(true, kMouseAxisWheel), "under a menu the wheel is the menu's alone");
	Check(PlayerControlsReadAxis(false, kMouseAxisWheel), "outside menu mode the wheel zooms as vanilla");
	Check(PlayerControlsReadAxis(true, 1), "under a menu the mouse's x passes (OBVR sends none while walking)");
	Check(PlayerControlsReadAxis(true, 2), "under a menu the mouse's y passes");
	Check(PlayerControlsReadAxis(false, 1), "outside menu mode the x passes");
	// Under the tablet the laser's cursor steps go on while walking: they are
	// the menu's, never a turn of the body.
	Check(!PlayerControlsReadAxis(true, 1, true), "under the tablet the x is the menu's alone");
	Check(!PlayerControlsReadAxis(true, 2, true), "under the tablet the y is the menu's alone");
	Check(!PlayerControlsReadAxis(true, kMouseAxisWheel, true), "under the tablet the wheel too");
	Check(PlayerControlsReadAxis(false, 1, true), "outside menu mode the x passes whatever is said");
}

void TestWhichMenusRun() {
	std::printf("Which menus keep the world running\n");

	Check(MenuKeepsWorldRunning(kMenuIdBigFour), "the F1-F4 stack entry");
	Check(MenuKeepsWorldRunning(kMenuIdInventory), "inventory");
	Check(MenuKeepsWorldRunning(kMenuIdStats), "stats");
	Check(MenuKeepsWorldRunning(kMenuIdMagic), "magic");
	Check(MenuKeepsWorldRunning(kMenuIdMap), "map");
	Check(MenuKeepsWorldRunning(kMenuIdContainer), "a container");
	Check(MenuKeepsWorldRunning(kMenuIdBook), "a book");
	Check(MenuKeepsWorldRunning(kMenuIdQuantity), "the quantity popup");
	Check(MenuKeepsWorldRunning(kMenuIdMagicPopup), "the magic popup");

	Check(!MenuKeepsWorldRunning(kMenuIdDialog), "a dialogue pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdPersuasion), "persuasion pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdNegotiate), "haggling pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdRepair), "repair pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdPause), "the Esc menu pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdOptions), "options pause");
	Check(!MenuKeepsWorldRunning(kMenuIdLoading), "loading pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdMain), "the main menu pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdSleepWait), "sleeping and waiting pause");
	Check(!MenuKeepsWorldRunning(kMenuIdLockPick), "lockpicking pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdLevelUp), "level-up pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdMessage), "a message box pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdQuickKeys), "the quick keys wheel pauses");
	Check(!MenuKeepsWorldRunning(kMenuIdNone), "an empty stack pauses");
}

void TestAnswer() {
	std::printf("The answer at a redirected site\n");

	Check(!WorldPausesForMenu(false, true, kMenuIdInventory),
	      "outside menu mode nothing pauses, whatever the stack holds");
	Check(!WorldPausesForMenu(false, false, kMenuIdNone), "and not with the option off either");
	Check(WorldPausesForMenu(true, false, kMenuIdInventory),
	      "with the option off a menu pauses as vanilla");
	Check(!WorldPausesForMenu(true, true, kMenuIdInventory),
	      "with the option on the inventory keeps the world running");
	Check(WorldPausesForMenu(true, true, kMenuIdDialog),
	      "and a dialogue still pauses it");
	Check(WorldPausesForMenu(true, true, kMenuIdNone),
	      "an unreadable stack pauses rather than guesses");

	std::printf("The container's own switch\n");
	Check(!WorldPausesForMenu(true, false, kMenuIdContainer, true),
	      "the container runs the world with the option off");
	Check(WorldPausesForMenu(true, false, kMenuIdInventory, true),
	      "... and the inventory still pauses as vanilla");
	Check(WorldPausesForMenu(true, false, kMenuIdContainer, false), "neither switch: the container pauses");
	Check(!WorldPausesForMenu(true, true, kMenuIdContainer, false), "the option alone runs it too");
	Check(!WorldPausesForMenu(false, false, kMenuIdContainer, true), "outside menu mode nothing pauses either way");

	std::printf("The lock's minigame with opening by reaching\n");
	Check(!WorldPausesForMenu(true, false, kMenuIdLockPick, false, true),
	      "the lockpicking runs the world with ReachOpens on");
	Check(WorldPausesForMenu(true, false, kMenuIdLockPick, true, false),
	      "... and pauses as vanilla with it off, the container's switch alone");
	Check(WorldPausesForMenu(true, true, kMenuIdLockPick, false, false),
	      "the unpaused menus leave the lockpicking paused (not one of the player's own screens)");
	Check(WorldPausesForMenu(true, false, kMenuIdInventory, false, true),
	      "the inventory is not the lock: paused as vanilla");
	Check(!WorldPausesForMenu(false, false, kMenuIdLockPick, false, true), "outside menu mode nothing pauses");

	std::printf("A merchant's barter pauses as vanilla\n");
	Check(WorldPausesForMenu(true, true, kMenuIdContainer, true, false, true),
	      "the barter's container menu pauses, both switches on");
	Check(WorldPausesForMenu(true, false, kMenuIdContainer, true, false, true),
	      "... and with the container's switch alone");
	Check(WorldPausesForMenu(true, true, kMenuIdQuantity, false, false, true),
	      "the barter's quantity box pauses too (the unpaused menus would run it)");
	Check(!WorldPausesForMenu(false, true, kMenuIdContainer, true, false, true),
	      "outside menu mode nothing pauses, barter or not");
	Check(!WorldPausesForMenu(true, true, kMenuIdContainer, true, false, false),
	      "a chest's container menu still runs the world");

	std::printf("The tablet's menus run the world on their own\n");
	Check(!WorldPausesForMenu(true, false, kMenuIdBigFour, false, false, false, true),
	      "the pages on the tablet run the world with the option off");
	Check(!WorldPausesForMenu(true, true, kMenuIdInventory, false, false, false, true),
	      "... and with it on");
	Check(WorldPausesForMenu(true, false, kMenuIdBigFour, false, false, false, false),
	      "without the tablet's answer the pages pause as the option says");
	Check(WorldPausesForMenu(true, false, kMenuIdQuantity, false, false, true, true),
	      "a barter pauses whatever the tablet says");
	Check(!WorldPausesForMenu(false, false, kMenuIdBigFour, false, false, false, true),
	      "outside menu mode nothing pauses, tablet or not");
}

void TestBarterInStack() {
	std::printf("Telling a merchant's barter from a chest by the menu stack\n");
	const UInt32 barter[] = {kMenuIdDialog, kMenuIdContainer};
	Check(BarterInMenuStack(barter, 2), "the dialogue under the container menu: a barter");
	const UInt32 quantity[] = {kMenuIdDialog, kMenuIdContainer, kMenuIdQuantity};
	Check(BarterInMenuStack(quantity, 3), "the quantity box over it: still the barter");
	const UInt32 chest[] = {kMenuIdContainer};
	Check(!BarterInMenuStack(chest, 1), "a chest, a body or a pickpocket: the container menu alone");
	const UInt32 talking[] = {kMenuIdDialog};
	Check(!BarterInMenuStack(talking, 1), "the dialogue alone: no barter");
	const UInt32 inventory[] = {kMenuIdBigFour, kMenuIdInventory};
	Check(!BarterInMenuStack(inventory, 2), "other menus: no barter");
	Check(!BarterInMenuStack(barter, 0), "an empty stack: no barter");
	Check(!BarterInMenuStack(nullptr, 2), "no stack read: no barter");
	Check(MenuStackHas(talking, 1, kMenuIdDialog), "the dialogue found in the stack");
	Check(!MenuStackHas(chest, 1, kMenuIdDialog), "... and not in a chest's");
	Check(!MenuStackHas(nullptr, 1, kMenuIdDialog), "no stack read: not found");
}

void TestForeignHookThunk() {
	std::printf("Recognising a foreign hook's IsMenuMode thunk\n");
	const UInt8 exact[] = {0xB8, 0x60, 0x8F, 0x57, 0x00, 0xFF, 0xE0};
	Check(IsAbsoluteJumpTo(exact, 0x00578F60), "the exact mov/jump thunk is recognised");
	for (UInt32 changed = 0; changed < sizeof(exact); ++changed) {
		UInt8 bytes[sizeof(exact)];
		for (UInt32 i = 0; i < sizeof(exact); ++i) bytes[i] = exact[i];
		bytes[changed] ^= 1;
		Check(!IsAbsoluteJumpTo(bytes, 0x00578F60), "every changed thunk byte is refused");
	}
	Check(!IsAbsoluteJumpTo(nullptr, 0x00578F60), "a null thunk is refused");
}

void TestStableMenuId() {
	std::printf("Stable menu identity during one menu episode\n");
	Check(StablePauseMenuId(true, kMenuIdBigFour, kMenuIdNone) == kMenuIdBigFour,
	      "a visible menu becomes the remembered menu");
	Check(StablePauseMenuId(true, kMenuIdNone, kMenuIdBigFour) == kMenuIdBigFour,
	      "a transient empty reading keeps the menu episode running");
	Check(StablePauseMenuId(true, kMenuIdDialog, kMenuIdBigFour) == kMenuIdDialog,
	      "a newly observed menu replaces the remembered one");
	Check(StablePauseMenuId(false, kMenuIdBigFour, kMenuIdBigFour) == kMenuIdNone,
	      "leaving menu mode clears the episode");
}

// A reached container walked from, frame by frame: the stack reads none for a
// frame while it is open (the transient reading StablePauseMenuId exists
// for), then none through the close's fade until menu mode ends. The world's
// sites and the player's controls ask in the same frame; the walk has to run
// on every frame the world does (docs/flicker-inventory.md TAB-4, CON-3).
void TestControlsSiteFrameByFrame() {
	std::printf("The world's sites and the player's controls, frame by frame\n");
	const UInt32 raw[8] = {kMenuIdContainer, kMenuIdContainer, kMenuIdNone, kMenuIdContainer,
	                       kMenuIdNone,      kMenuIdNone,      kMenuIdNone, kMenuIdNone};
	const bool menuMode[8] = {true, true, true, true, true, true, true, false};
	UInt32 remembered = kMenuIdNone;
	int framesApart = 0;
	for (int f = 0; f < 8; ++f) {
		const UInt32 worldTop = StablePauseMenuId(menuMode[f], raw[f], remembered);
		remembered = worldTop;
		const bool worldRuns = !WorldPausesForMenu(menuMode[f], false, worldTop, true);
		const UInt32 controlsTop = ControlsSiteTop(menuMode[f], raw[f], remembered);
		const bool walks = PlayerControlsRunUnderMenu(menuMode[f], true, controlsTop);
		if (controlsTop != worldTop || (menuMode[f] && worldRuns != walks)) {
			++framesApart;
			std::printf("    frame %d: the world's top 0x%03X (%s), the controls' 0x%03X (%s)\n", f, worldTop,
			            worldRuns ? "runs" : "paused", controlsTop, walks ? "walks" : "stands");
		}
	}
	Check(framesApart == 0, "no frame where the world runs and the player stands, or the two read other menus");
}

// A conversation forced on the player while menus of its own are up.
void TestDialogueOverMenus() {
	const UInt32 pages[] = {kMenuIdBigFour};
	Check(MenusGiveWayToDialogue(pages, 1), "the inventory on the tablet closes for the guard");
	const UInt32 quantity[] = {kMenuIdBigFour, kMenuIdQuantity};
	Check(MenusGiveWayToDialogue(quantity, 2), "and with a quantity box over it");
	const UInt32 book[] = {kMenuIdBook};
	Check(MenusGiveWayToDialogue(book, 1), "a book held in the hand");
	const UInt32 chest[] = {kMenuIdContainer};
	Check(MenusGiveWayToDialogue(chest, 1), "a chest reached into - or its stack would read as a barter");
	const UInt32 lock[] = {kMenuIdLockPick};
	Check(MenusGiveWayToDialogue(lock, 1), "a lock being picked");
	const UInt32 hud[] = {kMenuIdHudMain, kMenuIdBigFour};
	Check(MenusGiveWayToDialogue(hud, 2), "the HUD's own entry is no obstacle");

	const UInt32 hudOnly[] = {kMenuIdHudMain};
	Check(!MenusGiveWayToDialogue(hudOnly, 1), "the HUD alone: nothing to close");
	Check(!MenusGiveWayToDialogue(pages, 0), "no menu up: an ordinary conversation");
	Check(!MenusGiveWayToDialogue(nullptr, 1), "no stack read: nothing closed");
	const UInt32 barter[] = {kMenuIdDialog, kMenuIdContainer};
	Check(!MenusGiveWayToDialogue(barter, 2), "a barter is the dialogue's own");
	const UInt32 question[] = {kMenuIdBigFour, kMenuIdMessage};
	Check(!MenusGiveWayToDialogue(question, 2), "a question waiting for its answer stays");
	const UInt32 pause[] = {kMenuIdPause};
	Check(!MenusGiveWayToDialogue(pause, 1), "the Esc menu stays");
	const UInt32 loading[] = {kMenuIdLoading};
	Check(!MenusGiveWayToDialogue(loading, 1), "a loading screen stays");
}

}  // namespace

int main() {
	TestWhichMenusRun();
	TestAnswer();
	TestBarterInStack();
	TestPlayerControls();
	TestPlayerWheel();
	TestPlayerControlReads();
	TestPlayerAnimData();
	TestPlayerSkeletonUnderMenu();
	TestForeignHookThunk();
	TestStableMenuId();
	TestControlsSiteFrameByFrame();
	TestDialogueOverMenus();

	if (g_failures != 0) {
		std::printf("%d check(s) FAILED\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
