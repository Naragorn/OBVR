#pragma once

// One frame of the hand mode's input (vr::HandMode::Update), gathered by the
// camera hook. Kept apart from vr/HandMode.h so that header stays in its size.

#include "core/Types.h"
#include "game/BlockAngleLogic.h"
#include "game/NiMath.h"
#include "vr/BodyFrame.h"
#include "vr/FingerTip.h"
#include "vr/HandInput.h"
#include "vr/Holster.h"
#include "vr/Quaternion.h"
#include "vr/TabletLogic.h"

namespace obvr::vr {

// Everything one frame of the mode needs to know, gathered by the camera
// hook. Poses are as the backend reads them - OpenVR convention, seated
// space - and converted in here.
struct HandModeFrame {
	float dtSeconds = 0.0f;
	// The hand a thing OBVR keeps in a hand's grab is held by (an item from the inventory, a hand-over;
	// game/HandoverLogic.h): 0 the right, 1 the left, -1 none - the grab's line goes from that hand whatever
	// grip buttons are down (else the right grip down won: handover-item.txt 2026-10-28).
	int grabHand = -1;
	// The menus opened by the A on a book a hand holds (vr/HeldBookRead.h): 1 the weapon role, 0 the off
	// one, -1 none - that hand holds the page (vr::TabletScrollFrame::heldBook).
	signed char heldBookHand = -1;
	bool menuMode = false;
	// The Rest menu (SleepWait) on top: the right B closes it with the Rest key, as T does, not
	// with Escape, which opened the pause menu over it (2026-09-27).
	bool restMenuUp = false;
	// A reached container's menu on top (vr/ReachOpen.h): the sticks walk and turn under it, as in
	// the world. Or the tablet's (walkUnderTablet too): the stick walks, the click goes on.
	bool walkUnderMenu = false;
	bool walkUnderTablet = false;
	bool settingsMenuOpen = false;  // OBVR's own menu: the sticks steer it, nothing else fires
	bool firstPerson = true;
	bool meleeInHand = false;  // a drawn blade, blunt weapon or bare fists: swung, not shot
	bool meleeHeld = false;    // the same, whether or not the hits by motion are on: the trigger never attacks
	// A click of the ready-weapon control from outside the hand mode this
	// frame, followed by StepReadyWeapon like the stick's: the yield raising
	// the fists for the engine's block (vr/Yield.h), and lowering them after.
	bool readyWeaponClick = false;
	bool shieldEquipped = false;  // a shield on the left arm: only then does the raised left hand block
	game::GuardReads guardReads;  // the shield's disc and the blade read: they guard by contact (vr/HandBlockFrame.h)
	bool torchHeld = false;  // a torch in the left hand (the off hand): raised, it blocks with TorchBlocks
	bool menusOnly = false;  // the mode is off but the controllers still steer menus (ControllerMenus)
	// The roles were swapped this frame (vr::AssignHandRoles, left-handed in
	// Full VR): what is about a controller's own shape goes by the physical
	// side (vr::PhysicalLeftOf), and the arms draw mirrored (ArmsRestOffset).
	bool rolesSwapped = false;
	// A game is loaded - the player stands in a cell. Before that (the main
	// menu, the intro) there is no wrist to hang a menu on, so it stays on
	// its big quad and the laser points at that.
	bool inWorld = true;
	// The player is sneaking, as the game has it. What hold-to-sneak compares
	// the stick with.
	bool sneaking = false;
	// The player's weapon, drawn or not, and the action the player's process
	// is in (HighProcess kAction_, -1 none): what the ready-weapon click
	// follows, and whether a swing may press attack.
	WeaponSeen weaponSeen = WeaponSeen::Unknown;
	// The weapon slot, and the place on the body that keeps it (the holster
	// gestures, vr::StepHolster).
	EquippedKind equipped = EquippedKind::Nothing;
	HolsterSlot equippedSlot = HolsterSlot::None;
	// The other hand's shield or torch, worn, and what the four places keep - and whether that is worn now
	// (the equipped weapon, a shield or torch equipped): the holster's memory, game/HolsterSlots.h.
	OffHandItem offHand = OffHandItem::Nothing;
	SlotItem slotItem[kHolsterSlotCount] = {};
	bool slotWorn[kHolsterSlotCount] = {};
	bool torchBesideTwoHander = false;  // HolsterInput's
	bool pullRight = false, pullLeft = false;  // a pull to that hand under way (game/PullHold.h): the toggle keeps it
	// What each hand's lag goes by (vr/HeldItemWeight.h LagWeightOf): the weapon
	// hand's swung weapon or staff drawn, the form's weight; the off hand's drawn
	// bow or worn shield, the form's, or its torch, kTorchLagWeight. 0 for none.
	float weaponWeight = 0.0f, offHandWeight = 0.0f;
	// That weapon is a two-handed blade or blunt weapon - not a staff
	// (vr::IsSwungTwoHanderType) - and the other hand holds its handle
	// (vr::TwoHandHolds): without the other hand it is heavier
	// (vr/OneHandTwoHander.h), with it stiffer (kWeaponLagTwoHandFactor).
	bool twoHanderSwung = false;
	bool bothHandsOnHandle = false;
	// Exhausted (game/ExhaustionLogic.h): how far in, 0 to 1, and the
	// weapon's lag factor at full - the lag is made heavier by them
	// (vr::WeaponLagExhausted).
	float exhaustionEase = 0.0f;
	float exhaustionFactor = 1.0f;
	// The player holds an object (the grab): a fist round it is not a fist.
	bool holdingObject = false;
	// The left grip holds a weapon's handle, or is about to (vr/TwoHandLogic.h):
	// it is the weapon's, not the grab's - an object it brushed stuck to it
	// (the tester, 2026-09-30: "objekte die ich rum haue an der linken hand
	// kleben bleiben").
	bool leftGripOnHandle = false;
	// The left hand holds a weapon's handle: its trigger slides it along the
	// handle, as in Blade & Sorcery, and casts nothing.
	bool leftTriggerOnHandle = false;
	// Arrows in the quiver, while a bow is drawn (game::QuiverHasArrows): with none no arrow is taken.
	bool haveArrows = true;
	// Where the drawn bow shoots, in the DRAWN bow hand's frame (x right, y up, -z forward; its
	// weight's lag, offHandRotation), as the last frame showed the bow (game::BowShotAxis): the
	// arrow's aim. Without it, that hand's laser. Its limbs (the model's y) the same way: upright,
	// the bow blocks (vr::IsBowGuard).
	bool bowShotValid = false;
	NiPoint3 bowShotLocal{0.0f, 0.0f, -1.0f};
	// The drawn index fingers' tips in their controllers' frames, while the fingers follow (vr/FingerTip.h).
	IndexTip rightIndexTip;
	IndexTip leftIndexTip;
	bool bowLimbValid = false;
	NiPoint3 bowLimbLocal{0.0f, 1.0f, 0.0f};
	SInt32 playerAction = -1;
	// The hands are being adjusted (the INI switch or the guided window): a
	// closed grip holds a hand, it does not grab.
	bool adjustingHands = false;
	// The quad the game's menus hang on when they are not on a wrist - on
	// the head or in the room - in tracking space, for the laser.
	MenuQuad menuQuad;
	// The cinema screen, when the frame is a flat one - the main menu, a
	// loading screen, a film - for the laser when there is no quad; and the
	// depth it is shown at ([Render] FlatDepthMetres), where the laser's
	// stand-in plane goes.
	FlatPicture flat;
	float flatDepthMetres = 2.0f;
	// Whether the menu on top takes the trigger as a finger on a touch
	// screen (lists, sliders) or as a button (game::MenuTakesTouchPress).
	bool menuTakesTouchPress = true;
	// OBVR's own panel - the settings menu or the walkthrough - while it is
	// open, in tracking space, with the pixels it is painted on: for the
	// laser to put its highlight on the row it points at.
	MenuQuad settingsQuad;
	float settingsPixelsWidth = 0.0f;
	float settingsPixelsHeight = 0.0f;
	bool headValid = false;
	Quaternion head = Quaternion::Identity();
	NiPoint3 headPosition{0.0f, 0.0f, 0.0f};
	// The body's frame the holster places live in (vr/BodyFrame.h): turned
	// with the body, not with the head; held still while the circles are up.
	BodyFrame body;
	// The head tracker's recenter reference (yaw only): what the walk
	// direction measures each hand's heading from (vr/WalkDirection.h).
	Quaternion reference = Quaternion::Identity();
	// Counts the recenters: a change means one happened since the last
	// frame (the crouch's standing height is taken anew, HandInput.h).
	UInt32 recenterSerial = 0;
	HandPose right;
	HandPose left;
	float unitsPerMetre = 70.0f;
	// For the laser: the pixels the left wrist's quad shows, and where the
	// game's cursor currently is in those pixels.
	float layerPixelsWidth = 0.0f;
	float layerPixelsHeight = 0.0f;
	TabletFrame tablet;  // the tablet's menus up, and the rectangles read for them
	bool cursorValid = false;
	// The engine's tile search found a tile under the pixel placed last
	// frame (the sticky button, vr::StickyCursor).
	bool cursorOnTile = false;
	// The menu is one surface dragged with the button held - the map: a pull
	// holds the button at once, as on a scroll bar, so the map pans with the
	// beam in every direction. Before, an up-and-down drag turned into wheel
	// notches (the map's zoom) and only a sideways one held the button, so the
	// map moved only now and then (2026-09-26).
	bool menuIsDragSurface = false;
	// The tile under the cursor is a slider's or scroll bar's knob (its name
	// ends in "scroll_marker"): a pull there holds the button at once - the
	// knob is the only part a drag moves.
	bool cursorOnScrollKnob = false;
	// The running press's knob, found round the beam at its start
	// (game::MenuCursorKnobOffset): the press goes there.
	bool knobSnapValid = false;
	float knobSnapDx = 0.0f;
	float knobSnapDy = 0.0f;
	float cursorX = 0.0f;
	float cursorY = 0.0f;
	// Whether a teleport may be aimed now: in the world, no menu, no move
	// running, and in combat only when that is allowed. The camera hook asks
	// the game.
	bool teleportAllowed = false;
	// The engine's fly camera is on (game/FlyCam.h): the sticks are its
	// (vr/FlyCamLogic.h) - no teleport, jump, sneak or mouse turn from them.
	bool flyCam = false;
	// The inventory is the menu up: the left A drops the item under the cursor.
	bool inventoryOpen = false;
	// The player swims with the arms' strokes on (vr::SwimArmsNow): a hand that holds the water does
	// nothing else a closed, moving hand would (vr/SwimQuiet.h).
	bool swimArms = false;
};

// A weapon in the hand: a blade or a blunt weapon drawn. meleeHeld counts the
// bare fists drawn as well (game::MeleeInHand, for the strikes) - nothing in
// the slot - and a hand with the fists up holds nothing (Nadi's Windows run
// of 2026-12-03: four tries of the tablet's unroll refused with the fists up).
inline bool WeaponInHand(const HandModeFrame& f) { return f.meleeHeld && f.equipped != EquippedKind::Nothing; }

}  // namespace obvr::vr
