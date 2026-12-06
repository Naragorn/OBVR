# Controls in Full VR

Status: the layout in section 1 is **built** (808eecd, 2026-09-27). The target
picture in section 4 is **not built**; it is the tester's, written down on
2026-09-27. Full VR only (`[Hands] Enabled=1`). The seated mode is played
with a gamepad or keyboard and is not touched. With the mode off and
`ControllerMenus` on, the controllers act as a 360 pad (`PlanGamepadControls`,
docs/hand-tracked-mode.md).

## 1. The layout today

Told to the player since 2026-10-15 in three places that have to be kept the
same by hand: README.md "Controls in Full VR" (a table, Index and Quest), the
settings menu's Help row "Show the controls" (ui/NativeControlsCard.h, two
pages by role: the weapon hand, the other hand) and the first start's chain,
which shows that card (ui/FirstStart.h, docs/onboarding-spec.md 3.2). The
Oculus Touch has no trackpad: there the hotkey ring is the right stick's
button held (4.4) and there is no journal key.

Everything reaches the game as the keys and mouse buttons the player has bound
(`game::ApplyHandControls`), so the game's own key map stays the authority. The
decisions live in `vr::PlanHandControls` and `vr::StepTeleportStick`; every
flow is covered by `hand_mode_test` and `teleport_test`.

### In the world

**2026-11-13, the jump and the kick swapped (Nadi):** the right B jumps again
and the right stick's flick up kicks ([Hands] Kick=1; Kick=0: the flick jumps
too). The pause menu stays on the left B held, Tab on its tap, in both cases.
The flick is told from the teleport by time as the jump's was
(`vr::StepTeleportStick`: let go before TeleportHoldSeconds it fires, held
longer it aims), so the kick fires on the flick's release and is never held:
KickHoldMaxSeconds needs the kick on a button (OBVR_Controls.ini Kick=RightB).
In a menu the right B is still back (Escape) - the menu path of
`vr::PlanHandControls` returns before the bindings, so no jump there. Cards,
README, OBVR_Controls.ini, the onboarding's teleport text and the settings
rows say it; button_bindings_test, hand_mode_test, native_settings_test.

| Control | Right hand | Left hand |
|---|---|---|
| Trigger | attack with the weapon drawn (a bow draws while held, a staff fires); with a swung melee weapon the swing itself strikes; with the weapon away it does nothing (2026-11-25, below) | cast, unless Cast is on a button |
| Grip | grab (holding objects, docs/holding-objects-spec.md); cancels a teleport aim; closed at the left hip: one-handed weapon, over the right shoulder: two-handed weapon or staff (4.1) | grab; closed behind the left shoulder: the bow (4.2) |
| A | activate (what the right laser points at); holding a book, note, letter or scroll in this hand: read it there (inventory-tablet-spec 36) | nothing; holding a book in this hand: read it there |
| B (menu button) | Escape | Tab (the menus) |
| Stick | sideways: turn (smooth or snap); flicked up: jump; held up (0.2 s): teleport aim, released: go; flicked down: sneak | walk; pressed in: run |
| Stick click | short: the quick menu's ring (4.4); held: the Rest menu (T: wait, or sleep in a bed) while weapons are drawn by reaching, with `Holsters=0` ready / sheathe the weapon | short: the spell ring (4.44); held: run |
| Trackpad click | held: the quick menu, the ring of the eight hotkeys (4.4, built) | F1: the key the game binds to "Quick Menu" (Oblivion.ini [Controls] `Quick Menu=003BFFFF`; UESP lists F1-F4 as the journal pages) |
| Gesture | a swing strikes by motion | raised hand: block |

- Both stick clicks within a quarter second: OBVR's own menu, on their
  release. Both held in for three seconds: the recenter, as the recenter key,
  and no menu (the tester, 2026-09-30: "beide thumbsticks für 3s gedrückt
  macht ein recenter"; `vr::StepStickChord`, hand_mode_test; harness
  `bow-by-hand` ends with it: "Camera: both sticks held - recentering").
- **The flat picture follows the head** (the main menu, loading screens,
  films, a menu on the cinema screen; the tester, 2026-09-30: "das
  hauptmenu auch wie ingame alle paar momente neuausrichten abhängig wo man
  gerade steht oder hinsieht"). It hangs where the head looked when it
  appeared; turned more than `[Render] FlatFollowDegrees` (30) from it, or
  half a metre off, for a second, it is taken along to where the head is
  (`vr/FlatFollow.h`, flat_follow_test; CameraHook's flat path). 0 keeps it
  in place until the recenter. **Not tried in the headset**, nor in the
  harness (its scripts start after the load).
- **The laser starts beside the controller**: `LaserRightMetres` (-0.01)
  and `LaserUpMetres` (-0.02) in the controller's own frame, the right
  mirrored for the left hand (the tester, 2026-09-30: "der laserpointer muss
  auch noch 2cm weiter runter und 1 cm weiter nach links"). The beam, the
  dot, the crosshair on the hand and every pick made along the laser move
  with it (`vr::LaserOffsetLocal`, laser_geometry_test). Settings rows
  "Laser sideways", "Laser height" and "Laser start" (the origin along it).
- **The HUD on the hands moved on its own face**: `[HandHud]
  OffsetRightMetres` (0) and `OffsetUpMetres` (-0.03), both ways it is
  shown (the tester, 2026-09-30: "die hud an den händen sind auch noch zu
  weit oben. man muss x, y einstellen können"); settings rows "Hand HUD X"
  and "Hand HUD Y" (`vr::AlongOwnXY`, hand_hud_test).
- **Which way the left stick walks** (`[Hands] WalkDirection`, the settings
  row "Walk direction"; the tester, 2026-09-28: "gerade laufen mit linken
  stick [läuft] in eine andere richtung ... weil das recentering wo anders
  liegt").
  - Choices: head, right, left, blend (the default: halfway between the
    head and the stick's hand).
  - Why it went wrong: the stick is the W/A/S/D keys, and the game walks
    them along the player's heading. The head turned only the camera,
    measured from the recenter. So forward was where the player faced at
    the last recenter plus turns, not where they now stand facing.
  - Now, while the stick walks, the body turns to the chosen direction
    through the aim's hand-over (`g_aimBodyOffset`): the camera takes the
    turn back out, so the view holds still. The menus and the HUD keep the
    recenter's place; they are anchored in the room, not on the body.
    Standing still turns nothing. The aim keeps the body while it turns it
    itself.
  - Code: `vr/WalkDirection.h` (walk_direction_test), the headings from
    the recenter in `vr::HandMode` (`WalkYawOf`), the turn in CameraHook
    after the aim's. Harness: `tools/hand-scripts/walk-direction.txt`
    PASS (head turned 90 degrees: heading 0 to 270, the feet moved along
    it, the compass the same before and after).
  - **Not yet tried in the headset.** Unknown: whether the blend's
    turning with the hand while walking feels right.
- Left-handed (`LeftHanded=1`): the controllers swap roles as a whole
  (`vr::AssignHandRoles`); the table reads with "right" as the weapon hand.

**Changed 2026-11-13: the left B's ring from 0.25 s, the quick save's from the chord**
(Nadi: "mach deine Empfehlung"). `MenuRingSeconds=0.25`, equal to `MenuTapSeconds`: a tap
(Tab) is let go before the ring would come, so the ring no longer flashes on every Tab;
a hold shows it from 0.25 s and fills to the pause menu at 1.25 s. The quick save's ring
(left A and B held, `vr/QuickSaveChord.h`) has its own `kQuickSaveRingSeconds = 0`: a
short A and B together means nothing else, so it is up from the chord and shows the whole
second. Why not 0.5 s for both: hold-to-confirm controls show the progress from the press,
linear, as elapsed time (microinteractions.dev/hold-confirm; Paragon UI, DinachiUI), and
delay only against a tap's flicker - about 150 ms in one (getbuttons.tech, "so a quick tap
doesn't flicker"), under about 200 ms reads as instant (spin-delay, antoinecoulon.com). These
are web UI sources, not VR guidance; none was found for VR. A 0.5 s delay would hide half
of the quick save's one second. hand_mode_test `TestRingTimingInHandMode` (red first: the
chord's ring waited for MenuRingSeconds), config_test.

**Changed 2026-10-31: the ring from the press, in Oblivion's look** (Nadi: "den left stick
Kreis kann sofort kommen wenn kein inventar geöffnet wurde. den ring etwas schöner noch obl
style. mit dem drei strichen oder burger menü weiste. aussen der ring"). `MenuRingSeconds=0`:
the ring is up from the press; the tap is its own limit now, `MenuTapSeconds=0.25` (let go
before it: Tab; after it: called off) - `vr::StepButtonHold`'s `tapSeconds`. A tap shows the
ring for its fraction of a second: the press cannot know yet whether it will be a tap. The
ring (`ui/HoldRingPainter.cpp`, 192 px): a dark bronze rim, the band dark where unfilled and
gold where filled (darker inside, lighter out), a see-through gap, and inside a parchment disc
with the menu sign, three dark bars; soft edges. Covered by hand_mode_test,
hold_ring_painter_test, config_test; harness kick PASS 2026-10-31 07:40 (20261031-074038):
called off at 54 % (0.7 s), the pause menu at 1.25 s, the ring's picture
OBVR-MenuHold-ring.png.

**Changed 2026-10-30 (evening): `MenuHoldSeconds=1.25`, `MenuRingSeconds=0.25`** (Nadi:
"left b hold for esc menü verkürzhen auf 1.25s statt 2s zum menü ausserdem darf der kreis
früher kommen"). A press let go before 0.25 s is still Tab; the paragraph below gives the
first values. Harness kick PASS 2026-10-30 21:32 (20261030-213211): "the left B held
1.25 s - the pause menu", a hold let go at 0.7 s called off at 44 %.

**Built 2026-10-30 (`[Hands] Kick=1`, `MenuHoldSeconds=2`,
`MenuRingSeconds=0.5`; Nadi: "mit kreis über dem controller der sich füllt,
wenn voll -> Esc menü", then "der solle ruhig wie in alyx 2s halten müssen.
also nach 0,5s kommt der kreis dann"; in a menu the B buttons stay as they
were - "2. ja"):** the right B kicks (physical-combat-spec 11), the left B
held 2 s opens the pause menu the moment the hold is reached, a ring over
the controller filling from empty at 0.5 s to full at 2 s
(`vr::StepButtonHold`, `ui/HoldRingPainter.h`); let go before the ring it is
Tab on the release, let go while it fills it is called off. A left B held into a menu or out of one opens nothing at its
release (`BlockButtonHold`). The controls card says it (`ControlsCardFor`'s
kick). Covered by hand_mode_test, hold_ring_painter_test,
native_settings_test; harness `kick.txt`. **The wish as it was (the tester,
2026-10-25): the right B kicks, the pause menu moves to the left B held.** "ein kick vom player wie in B&S auf button
druck (whl rechts B und Esc menü wandert zu Links B + long press) ein fuß
schiesst dann voraus wie in B&S und staggert gegner". The kick itself is
physical-combat-spec section 11; here only the buttons. Proposed, nothing
built:

| Control, in the world | Today | Wished |
|---|---|---|
| Right B (the weapon hand's) | Escape: the pause menu | the kick (one per press) |
| Left B, a short press | Tab: the menus, on the press | Tab, on the release |
| Left B, held past `[Hands] MenuHoldSeconds` (proposed 0.5 s) | Tab | Escape: the pause menu, as the hold's time is reached |

- **The left B's short press goes out on the release**, not on the press:
  until it is let go or held long enough, a press could still become the
  pause menu. The journal opens up to that much later than today (the
  quick menu's stick hold does the same with 0.4 s, section 4.4).
- **In a game menu the B buttons stay as they are** (left B Tab, right B
  Escape - the table "In a game menu"): a kick has nothing to do there,
  and the right B closing a menu is what the hands are used to. Proposed;
  the tester's word decides whether the left B's hold opens the pause menu
  from a menu too.
- **Left-handed** swaps the hands as a whole: the kick on the weapon hand's
  B, the left hand's role on the other.
- **What else names the right B for the pause menu** and moves with it:
  the controls card ("B: the pause menu.", `ui/NativeControlsCard.h`), the
  Esc menu after death (below, "The Esc menu after death"), the Rest
  menu's own close on the right B (`vr/HandMode.cpp`, its key T - in a
  menu, so it stays), and the two hand scripts that press the right B
  (`quick-menu-stick.txt`, `wait-menu.txt`; both in menus, so they stay).
- **Cost: small** for the buttons: `vr::PlanHandControls` already turns
  presses into keys (hand_mode_test), the stick's hold time is the pattern
  for the left B's hold (`StickHoldSeconds`), and the flows go into
  hand_mode_test (short, held, held then let go, in a menu, left-handed);
  harness: a held left B opens the pause menu ("Hands: menu ..."), a short
  one the journal. The kick on the right B is section 11's cost.

### In a game menu

| Control | Effect |
|---|---|
| Pointing hand's trigger | click (on the release; a drag scrolls, sideways holds) |
| Left A, inventory only | drop the item under the cursor (vanilla's Shift + click, over four frames: `vr::StepDropPress`); one drop per press, the button has to be let go for the next |
| Left B / right B | Tab / Escape |
| Left stick | the mouse wheel |
| Right trackpad held, inventory or magic menu | the ring sets a hotkey to what the cursor is on (4.5) |

- The drop presses OBVR's `RunKey` (Shift) for vanilla's Shift.
  - At the mode's start OBVR reads the game's `[Controls] Run` from
    Oblivion.ini.
  - It logs a WARNING when Run is not on Left Shift, or when `RunKey` is
    another key (`game::CheckDropBinding`, verdicts tested in
    `control_bindings_test`).
- **One press dropped two or three items** (first headset run, 2026-09-27).
  - The inventory flickers to the HUD and back after a drop.
  - The press was an edge on "A held and the inventory open", so every
    flicker fired it again.
  - It is now the button's own edge.
  - The drop's click also goes past the laser's touch-screen press, which
    would have turned it into a click on the next frame.

### In OBVR's own menu and the walkthrough

The sticks are the arrow keys, a trigger or an A is Right, a grip is Left,
a menu button closes. The laser clicks rows.

### Your own buttons: OBVR_Controls.ini (built 2026-11-07)

- **Wanted.** A tester on Discord, 2026-11-07, on the kick's button: "A kick
  hotkey? That don't sound very appealing IMHO. I would also rather it be
  jumping, as pressing on thumbsticks can cause quicker drift" (a second
  tester: "+1"). Nadi: "can we allow changing controls at least via an ini
  file?", then "b als eigene ini" - a table of actions and inputs, in a file
  of its own.
- **Built.** `OBVR_Controls.ini` beside OBVR.ini, section `[Buttons]`, one key
  per action: Jump, Kick, PauseMenu, Menus, Activate, Sneak, ReadyWeapon, Run,
  Journal, TogglePov. Each takes up to three inputs: RightA, RightB, LeftA,
  LeftB, each also as ...Hold (held until the ring fills, `MenuHoldSeconds`),
  RightStickUp, RightStickDown, RightStickClick (its button held), LeftStickClick,
  LeftTrackpad, or None. The shipped file has every key commented out at its
  default, so nothing changes until a player writes a line
  (config_test checks the shipped file is the defaults).
  - The decisions: `vr/ButtonBindings.h` (button_bindings_test: names,
    parsing with every refusal, the defaults with and without the kick, the
    file over the defaults, one frame onto the actions). The planner reads
    the bound actions (`vr::PlanHandControls`); `vr::HandMode::StepButtons`
    steps the four A and B buttons, a hold only on a button with a hold bound
    - its press then waits for the release (the tap) or the hold, as the left
    B's did for the pause menu. The ring shows over that button's controller
    (camera/hands/Kick.cpp). hand_mode_test covers the tester's wish
    (`Jump=RightB`, `Kick=LeftA`), a hold on the weapon hand's B, a held
    action on a button with a hold, and that nothing bound acts in a menu.
  - Each input does one action: a key given an input takes it from the
    action that had it by default ("Config: buttons - RightB went from Kick
    to Jump"); two keys naming one input, the earlier action keeps it. The
    log says the resolved table once per read ("Config: buttons Jump=RightB
    ..."), and a value it does not understand.
  - With `[Hands] Kick=0` the defaults are the kick-less ones (the right B
    the pause menu) and a Kick line is not used.
  - Hot reloaded with OBVR.ini (core/ReloadGate.h stamps the file too,
    reload_gate_test). A harness scenario sets lines with
    `ini Buttons Jump=RightB`: the test overlay's `[Buttons]` is read over
    the file.
  - The controls card writes the lines of a button whose binding differs
    from the default ("B: jump. In a menu: back.",
    `ui::ControlsCardWithBindings`, native_settings_test). Its drawings stay
    the defaults' - they are pictures.
- **Fixed, not bindable:** walking and turning, the triggers, the grips, the
  gestures, the rings, the stick chord, every button in a game menu, and the
  gamepad layout of the mode off (`PlanGamepadControls`).
- **Not done:** a harness run and the headset. Whether a held action
  (Activate, Run) on a button with a hold is any use - it is then one frame
  at the release.

## 2. Why it is this way

- **Jump on the right stick up, the teleport on a hold of it.**
  - Skyrim VR puts the jump on the right stick up in its standard Index layout
    and in VRIK's, the one most mod lists use (reddit r/ValveIndex f1nqvd,
    r/ValveIndex cwtppr "Cargo-Cult", r/skyrimvr clsav7 by VRIK's author;
    Nexus article 3842, Auriel's Dream).
  - Tried first on 2026-09-27: jump on the left A (the left thumb walks), then
    on the right A (taken by activate). Both were awkward.
  - Skyrim VR's own teleport replaces walking (`bDirectMovementWithWands`, one
    or the other, UESP Skyrim:Skyrim VR). Players asked for both at once
    (reddit r/skyrimvr 8cf15h, 8kjm6c). OBVR has both.
  - The cost: the jump comes on the release, a fraction later than a key.
- **The cone and the threshold on the stick.** In Half-Life: Alyx the teleport
  is the right stick forward and players teleport by accident while turning
  (reddit r/ValveIndex ikzuca). A push counts only past 0.8 and within 30
  degrees of straight up (`TeleportStickStart`, `TeleportStickConeDegrees`).
- **Activate on the right A** as in Skyrim VR's standard layout and
  Cargo-Cult. VRIK puts it on the grip, which here is the grab: a door and a
  cup would be on the same button.
- **The left A never takes an object.** The grips do that; a second button
  that picked things up would compete with them.
- **Yield needs no button.** Vanilla's yield is block and activate together,
  facing the attacker (UESP Oblivion:Controls): the raised left hand and the
  right A. Works in the headset (Nadi, 2026-09-29), also with the right
  hand alone blocking and A.
- **The dodge roll needs no button.** Block and jump (from Acrobatics
  Journeyman): the raised hand and a flick up. UESP Oblivion:Acrobatics:
  "while holding block, you can jump in any direction", so a direction on
  the left stick belongs to it. Works in the headset (Nadi, 2026-09-29).
  Since the left hand blocks only with a shield (section 5), without one the
  roll needs the weapon held across; see 4.9 for a proposal.
- **Quick save and load need no button**: they are in the Escape menu.

## 3. Vanilla's controls and where they are

From UESP, Oblivion:Controls.

| Vanilla (PC), control | Full VR (defaults since 2026-11-13, OBVR_Controls.ini can move the bound ones) | |
|---|---|---|
| Forward, Back, StrafeLeft, StrafeRight | left stick (AnalogWalk: the push's length is the pace) | built |
| UseEquipped (attack) | a swing; the bow on the right trigger | built |
| Activate | right A (held while held) | built |
| Block | the raised shield or weapon (BlockByAngle) | built |
| Cast | left trigger | built |
| DrawSheatheWeapon (F) | the grip at a hip or shoulder ([Hands] Holsters=1); with Holsters=0 the right stick's button held | built |
| Sneak | right stick flicked down, or a real crouch | built |
| Run | left stick pushed in, or both arms swung (ArmSwingRun) | built |
| AutoRun (Always Run, Caps Lock) | [Hands] RunToggle: the left stick's click toggles | built |
| AutoMove (Q) | - | **missing**, not needed in VR (the stick walks) |
| Jump | right B (2026-11-13; before: the right stick's flick) | built |
| TogglePOV (R) | unbound by default (TogglePov=... in OBVR_Controls.ini) | bindable |
| MenuMode (Tab) | left B tapped | built |
| Escape (pause menu) | left B held till the ring fills; in a menu the right B | built |
| Rest / Wait (T) | right stick's button held half a second, with [Hands] Holsters=1 (the default); in the Rest menu the right B cancels it | built; **missing with Holsters=0** (the hold is ReadyWeapon then) |
| QuickMenu (F1, journal) | left trackpad click (Index); on Touch / Quest no default, the journal is in the Tab menus | built (Index only) |
| Quick1-8 (hotkeys) | the hotkey ring: right stick click or right trackpad held; set from the inventory / magic menu (4.4, 4.5) | built |
| QuickSave (F5) | the left A and B held together 1 s (X and Y on Touch), a ring with a floppy disk over the controller from MenuRingSeconds on, blinking full after the save; the game's own key (QuickSaveKey=0x74), so the game's refusals stand; while both are held neither does its own tap or hold; B onto a held A, or A within 0.15 s of B (vr/ChordHold.h, vr/QuickSaveChord.h); QuickSave=None frees them | built 2026-11-13 |
| QuickLoad (F9) | the pause menu's Load | **no key** on purpose: a load by mistake loses the game since the last save |
| Grab (Z) | either grip | built |
| Drop (Shift + click, inventory) | left A (X on Touch) in the inventory: Shift and a click on the item under the cursor (vr::StepDropPress, since 2026-09-27 808eecd; never on B); or the grip takes an item out and lets it fall (4.6) | built |
| Kick (OBVR's own) | right stick flicked up and back ([Hands] Kick=1); a flick is never held, so KickHoldMaxSeconds needs the kick on a button | built 2026-11-13 |
| Yield, dodge | gesture + button, see section 2 | built |
| The prison tutorial's cards | the key names in the mode's words, the mouse-bound cards swapped whole (onboarding-spec 3.4) | built 2026-10-16; review open (onboarding-spec, 2026-11-13) |

**The controls matrix (2026-11-13, Nadi: "jeder Control einmal ausgetauscht und alles geht noch wie erwartet", for the next beta).** Every action above that OBVR_Controls.ini binds is put on another input once, in two harness runs (`tools/hand-scripts/controls-matrix-1.txt`, `-2.txt`, written by `tools/gen-controls-matrix.py` from `tools/controls_matrix_table.py`). What tells: a new log line for every bound action the frame it fires, with its input - "Buttons: <Action> from the <input>", the first 20 of each action (`vr::NoteBoundFires`, `vr::StepBoundFireLine`, button_bindings_test; logged in camera/hands/ControlsOut.cpp beside the jump's line). `tools/controls-matrix.py` reads the runs into a table: the action fired on its new input, its old input stayed free of it, the binding line and its notes (moved, taken, not understood) as `vr::ResolveControlBindings` makes them (checked against the resolver itself, 2026-11-13). **Run 2026-11-13 on Linux, headless (DLL 157c219d): both PASS, every row yes** - every action fired on its new input and on no old one, the binding lines and notes as expected; a button held with no hold bound fires its tap on the press (the table's `as`). Open, wording only: the quick save's log line says "the left A and B held" when another input fired it.

## 4. The target picture

The tester's aim: the weapon is drawn by reaching for it, as with a real one.
4.1 to 4.4 are built (2026-09-27) and were checked in the game with the
hand script harness (docs/hand-script-harness.md). None of them has been tried
in the headset yet.

### 4.1, 4.2 Every weapon from its own place (built)

- **Wanted** (the tester, 2026-09-27).
  - The one-handed blade or blunt weapon: the weapon hand's grip at the left
    hip.
  - The two-handed blade or blunt weapon, and the staff: the weapon hand's
    grip at the right shoulder.
  - The bow: the other hand's grip at the left shoulder.
  - The same reach sheathes again ("ja, soll es").
- **The reach's grip is the hold (2026-10-23).** The fingers closed round the controller's grip, read from the grip's pull with a hysteresis - closed at `GripCloseAt` 0.8, open at `GripOpenAt` 0.4, `[Hands] GripByPull` - instead of the binding's force click, which wanted a squeeze (the tester: "nicht mehr über ein grip also 100% grip an den index knuckles sondern was realistisch ein grip wäre zählt bereits"). vr/GripHold.h, grip_hold_test; the thresholds measured on the tester's two Index controllers in free-weapons-spec 5.4 (at rest 0.0 to 0.1, closed 1.0). A reach is: open the hand, put it at the place, close the fingers - a hand that arrives closed stays a grab, as before. The click holds where no pull reads; the grab, the bow's draw and the stow keep the click for now. Scenario holster-pull.txt.
- **The weapon types.** Oblivion has six (xOBSE GameForms.h:2669-2682, the
  TESObjectWEAP type at +0x90, the same enum as OBVR's `WeaponTypeCode`).
  `vr::KindOfWeaponType` sorts them into the places:

  | Type | Place |
  |---|---|
  | Blade one hand (0), Blunt one hand (2) | left hip |
  | Blade two hand (1), Blunt two hand (3), Staff (4) | right shoulder |
  | Bow (5) | left shoulder |

  With no weapon the hands fight hand to hand (4.3).
- **The shield and the torch (built 2026-10-24, `[Hands] HolsterShieldTorch`).** The other hand's hold closing at the one-hander's or the two-hander's place with a shield on the arm or a torch in the hand stows it there (unequipped, remembered at the place); the empty other hand closing there takes it back. The bow's place stays the bow's. free-weapons-spec 5.4 has the rules and the harness; scenario holster-shield-torch.txt.
- **The staff's and the bow's draw sounds** (the tester, 2026-09-30: "stab und bogen keine equip sounds bekommen im vergleich zu 1 hand oder 2hand").
  - The game plays `WPN<type>Equip` / `WPN<type>Unequip` at the "Enum: Equip" / "Enum: Unequip" text keys of the first-person draw animation (0x006B07F0 builds the name from the weapon's type: WPNBlade1Hand, WPNBlade2Hand, WPNBlunt1Hand, WPNBlunt2Hand, WPNStaff, WPNBow; read from Oblivion.exe). With `WeaponDrawSpeed` those keys are fired by OBVR (`game::StepWeaponDrawSpeed`).
  - The staff's `staffequip.kf` and `staffunequip.kf` have no such key (only Attach/Detach; pyffi over `Oblivion - Meshes.bsa`): the staff is silent in the game itself.
  - The bow's `bowequip.kf` has it at 0.5 s, and the harness logged the span 0.435 to 0.536 s fired through the game's handler ("Draw speed: keys fired", `bow-hand` 2026-09-30 16:30); the sound files are in `Oblivion - Sounds.bsa`. Yet the tester heard nothing. Why is not found (open).
  - So OBVR plays the game's own sound forms for these two when the weapon shows drawn or sheathed (`vr::DrawSoundForm`: WPNStaffEquip 00029BB2, WPNStaffUnequip 00029BB3, WPNBowEquip 00088B2B, WPNBowUnequip 00088B2C). For the bow this is a detour: the direct fix is whatever keeps the game's own key from sounding. If the game does play it somewhere, the bow sounds twice.
  - Harness 2026-09-30: `holster-staff` PASS (…/20260930-163904) with "the staff's draw sound (00029BB2) played" and the sheathe's (00029BB3); `bow-hand` PASS (…/20260930-163431) with the bow's. `holster-staff` now runs with `SwingLight=1000`: the scripted hands jump at 44 m/s, a swing, and the staff's cast held the sheathe off (a runner effect since swings by motion).
  - The tester, 2026-09-30 after that build: the bow's "war da whl schon vorher" - the game plays it, the earlier report was a mistake; OBVR's own bow sound is taken out again (`DrawSoundForm` gives the staff's only). The staff's is "sehr leise": `tes4-combat-staff_ready.wav` as the game has it. **Open:** louder, if wanted - `PlaySoundForm` sets no volume.
- **Draws without a sound** (Nadi, Windows headset 2026-11-28 13:55: "waffen ziehen ja geht aber nun kamen manchmal keine equip sounds obwohl ich die ziehen konnte"; `game/DrawSoundLogic.h`, `game/DrawSound.cpp`).
  - Read in OBVR.log [R]: the holster's "reach for the one-handed weapon - equipping the one kept there, then drawing" with the fists up (24275, 28480): the Iron War Axe on the hand at once (Contact, Weapon weight, "SideWeapon hidden" 24276-24285), no "draw animation's time runs 10x" line before the grip dropped it (24290); the 10x line after (24296) is the fists'. The grabs "equipped and drawn - straight into the hand" (24052-24067, 24359-24369, 28565-28573, the bow 29204-29217): no Equip group either. The ready-click draws ran their Equip group (22748-22782, the span 0.229-0.325 over the key at 0.300). The log cannot tell more: the "Draw speed: keys fired" lines stop at 16 (22771) and nothing logged whether the engine's sound function ran.
  - Read in the EXE [R]: the sound is only the animation's key - the key handler 0x0051AF70 calls 0x006B07F0(actor, 9 Equip / 10 Unequip) at 0x0051B390 / 0x0051B39D (cdecl, `push 9; push edi; call; add esp,8`); 0x006B07F0 builds "WPN" + the equipped weapon's type + "Equip"/"Unequip" and plays it, or returns quietly (a cap of such live sounds, the actor out of range, no weapon equipped, a type past 5). An equip with the weapon out hangs the weapon on the hand with no Equip group (measured 2026-10-25, OBNG knowledge weapon-equip-draw.md), as does the take's hang 0x00656270.
  - Cause [D]: those two ways put a weapon into the hand without the animation whose key is the sound. Not random: the holster's equip-then-draw is silent whenever the fists are up and the place keeps a weapon that is not the equipped one. The "sometimes" in the headset fits that (the ready-click draws had their key) [D]; whether an animation draw also lost its key now and then is not shown [G] - the line below says it next run.
  - Built: the key handler's two calls go through OBVR (`game::InstallWeaponKeySounds`, with the bow's draw sound's reroute). A weapon that came to the hand equipped while out (the weapon-out flag on before and after, the drawn weapon changed; no menu up) or taken straight into the hand (`NoteWeaponTakenToHand` from the grab's hang) gets 0x006B07F0(player, 9) from OBVR once, the frame it shows on the hand. Never twice: an engine Equip of that draw up to 0.25 s before stops OBVR's; once a draw or a sheathe has had its sound, a second engine one is kept quiet (the sheathe at 2260-2284 ran its Unequip key twice - the sequence restarted). A staff taken as it comes out keeps the staff's own sound above; a menu's equip stays silent, as the game.
  - The instrument: one "Draw sound:" line per draw and sheathe (at most 200 a session): the weapon, drawn or sheathed, which way (by its animation, equipped while out, taken straight into the hand, equipped in a menu), how often the engine's sound function was called and how many were kept quiet, OBVR's own played / not owed / not needed. A draw by its animation with the engine's call 0 is a silent key; that settles the open guess. It says the function was called, not that it was heard (its own quiet returns above).
  - draw_sound_test 43 checks, 26 red against the stub (the first red run had five sheathed frames carrying the weapon's id, which the caller never gives - fixed in the test). Harness draw-sound-fists-up.txt written, not run. Open: the headset's ear; the hands' watch steps only while the hands' controls run (`StepControlsOut`), as the staff's sound did; the tablet's equip with the fists up counts as a draw (it is no game menu) [D].
- **Open: where the staff is held.** The tester, 2026-09-30: the staff "sitzt nun ok noch nicht perfekt aber mir ist aufgefallen dass man den eh eher vorne hält oder" - the right hand holds it 30 to 38 units down from the Weapon node (the model's grip as the game places it); held further forward (towards the head) would be a different grip on the weapon hand, not built.
  - The game's own staff pose (`_1stpersonstaffidle.kf`, pyffi, 2026-09-30): the staff hangs on the weapon hand the same way round as a sword (the Weapon node's axis in the hand identical), only moved 37.6 units along it - the Weapon node's key to the hand (13.9, 3.1, 36.7) against the sword's (6.2, 2.0, 0.8), so the right palm is 37.6 below the node, as measured live. Both hands are on it: the left palm 9.4 below the node and 2.8 off the axis - 28 units above the right hand, towards the head (the Staff of Apotheosis's head end is its +y, 67 above the right palm; its butt 47 below). The two-hander idle has the left hand 7 below the right instead.
- **Built.** `vr::StepHolster` (`holster_test`, and `hand_mode_test` through
  the mode).
  - **Where the zones are.** They are in the body's frame: metres from the
    eyes along the head's heading alone, so looking down at the hip does not
    move it.
    - The one-handed zone is 22 cm round (-0.18, 0.02 forward, -0.62 up).
    - The two-handed zone is 18 cm round (0.18, -0.12 forward, -0.15 up),
      over and behind the right shoulder.
    - The bow's zone is 18 cm round (-0.18, -0.12 forward, -0.15 up), behind
      the left shoulder.
    - Left-handed, they mirror.
  - **What a grip there does.** A grip that closes in a zone is the holster's
    until it opens: it does not grab and does not cancel a teleport.
    - A grip already closed when the hand arrives stays a grab, so a held
      object is not dropped at the hip.
    - The draw and the sheathe go through the ready-weapon key and its
      state machine (`StepReadyWeapon`), like the stick click.
  - **One weapon slot.** The last weapon of each kind seen equipped this
    session is remembered.
    - Reaching for another kind equips the remembered one through the
      engine's `Actor::EquipItem` (0x005FAEA0, called with (form, 1, NULL,
      1, false), as the game's own EquipItem command does, xOBSE
      GameObjects.cpp:21).
    - It is drawn once the game shows it in the hand, or given up after 2 s.
    - The swap is silent (the tester, 2026-09-27: the weapon-change sound
      has to go). As xOBSE's EquipItemSilent does it, the `jne` at the start
      of the item-sound picker (0x005E96E7, in 0x005E96E0) is nopped for the
      call and put back after, so the picker answers "no sound". The
      fist's unequip is silent the same way. Whether any other sound of the
      swap remains is not checked; the harness cannot hear.
  - **The draw's animation.** Drawing and sheathing played about a second
    of animation each before the weapon was in the hand or gone (the
    tester, 2026-09-27), and the fists' draw still took 0.66 s after the
    first fix (2026-09-28). `game::StepWeaponDrawSpeed` now runs the Equip
    and Unequip groups' (17, 18) **time** `[Hands] WeaponDrawSpeed` times
    faster (10 by default; 1 is the game's speed).
    - Why the frequency was not enough (measured 2026-09-28, with probes
      on HighProcess::SetAction and NiControllerSequence::Deactivate): the
      player's action (process +0x1F4) ends only when the action's sequence
      is inactive (0x005FD8B3). The engine stops a group when its own time
      reaches the group's end key (0x004774A1), and that time is the
      sequence's offset (+0x48) plus the anim data's clock (+0x94),
      unscaled by the frequency. After the stop comes the group's blend-out
      (0x004733A0). So the fists' 0.2 s draw took 0.25 s blending in, 0.2 s
      playing and 0.2 s easing out, at a frequency of 10 or 40 alike.
    - Now, each frame, a playing sequence's offset is moved on by
      (speed - 1) times the clock's step, and a blend's window (+0x4C,
      +0x50) is shrunk around the clock by the speed, once per blend. The
      frequency is left alone. The keys still fire in order, only sooner.
    - Measured after (harness, 2026-09-28), from the key to the action's
      end: fists 0.66 s to 0.12 s, one-handed 0.88 s to 0.12 s, two-handed
      1.42 s to 0.13 s, sheathing likewise.
    - The two-hander's settle a second after the draw (the tester,
      2026-09-27: in the hand at once, then it slides a few centimetres)
      was this: the engine kept the Equip sequence and its end pose until
      the draw's own length, then the two-hand idle moved the Weapon node
      about 2 cm. The sequence now ends at 0.13 s, so the idle should take
      over at once. **Not yet seen in the headset.**
    - The draw's sound (keys "Enum: Equip" / "Enum: Unequip") went missing
      with the moved offset: the engine's key window skipped the span it
      was moved over. That span's keys are now fired through the engine's
      own handler (0x0051AF70). The harness showed one sound per draw and
      sheathe, and the tester heard them as expected in the headset
      (2026-09-28). The fists have none, as at the game's speed.
    - With none of that kind seen yet, the reach does nothing and says so in
      the log.
  - **Another weapon drawn.** Reaching for one kind while another is
    drawn does nothing ("another weapon is drawn, it goes back first" in the
    log). It has to go back first, by its own reach (the tester, 2026-09-27:
    first sheathe the bow, then draw the sword, and the other way round).
    Raised fists are not in the way.
  - **Placing the places by hand (since 2026-11-09, Nadi: the places as
    circles "wie beim stow area").** The settings row "Weapon places"
    (Holsters & items) and the first start's page after the T-pose show the
    four places as gold circles (`vr::StepHolsterPlace`, `vr/HolsterPlace.h`,
    `holster_place_test`; `tools/hand-scripts/weapon-places.txt`).
    - A grip closed on a circle takes it along, opening it lets go; the right
      stick sizes the circle held. Each circle stays on its side of the body
      and within reach.
    - The hips stay one setting (`HolsterOneHand*`, Nadi 2026-11-09: "Hüften
      bleiben gespiegelt"): a hip moved takes the other along, mirrored. The
      back's right is `HolsterTwoHand*`, its left `HolsterBow*`, each alone.
      A key keeps its X's sign, the weapon's home side (`DefaultSlotFor`).
    - Done saves the twelve keys (position and radius), Cancel (settings)
      or Esc puts them back, Reset puts them where the T-pose would at the
      eye height read now and the circles stay up. The first start's page has
      Done and Reset, no Skip (the rule of 2026-10-28): Done untouched keeps
      the pose's places.
  - **The trigger fit (before 2026-11-09 the settings row).** Reached now
    only from the old panel menu and a hand script (`action holster_fit`):
    a guided fit, `vr::StepHolsterFit` (`holster_fit_test`).
    - A panel in front of the player says what to do.
    - The weapon hand's trigger takes the one-handed place, then the
      two-handed one; the other hand's trigger takes the bow's.
    - Either menu button cancels, and nothing changes.
    - The places are saved to `[Hands] HolsterOneHand*`, `HolsterTwoHand*`
      and `HolsterBow*`. Left-handed they are stored mirrored, as a
      right-handed body.
    - While the fit runs, the triggers and menu buttons reach nothing else.
  - **Settings.** `[Hands] Holsters` and the zone keys; a toggle in the
    settings under Hands.
- **Checked in the game** (`tools/hand-scripts/holster.txt`, PASS):
  - bow sheathed, then a reach to the hip: the sword was equipped and drawn;
  - the same reach sheathed it;
  - the left hand behind the shoulder equipped and drew the bow;
  - with the bow drawn, a reach to the hip did nothing.
  - `holster-two-handed.txt` and `holster-staff.txt` PASS: the claymore and
    the staff were drawn and sheathed over the right shoulder; the hip
    brought the sword; with the sword drawn the shoulder did nothing; sword
    back, the shoulder equipped and drew the claymore or staff again.
  - `holster-fit.txt` PASS: the fit took all three places, wrote them to the
    test run's INI (never to OBVR.ini), and a reach to the new one-handed place
    drew the sword.
- **Open.**
  - Whether the zones sit right on a real body, standing and seated. They
    are starting values.
  - The two-handed zone and the arrow's reach back over the right shoulder
    (`BowNeedsReachBack`, off by default) share a place. They do not clash:
    the reach back arms the trigger while a bow is drawn, and with a bow
    drawn a grip at the right shoulder does nothing. Not tried in the
    headset.
  - Calling EquipItem directly skips the tail the game's command handler runs
    for the player. In the harness the HUD's weapon icon did follow.
  - A weapon never seen equipped this session is not searched for in the
    pack.

**The places in the body's frame, not the head's (2026-11-10, e11c200).** Nadi, placing the weapon
places in the headset: the circles went with the head. The places were in `vr::BodyRelative`'s frame,
the eyes and the head's own heading: a glance aside swung all four round the eyes, a look down moved
them with the eyes' swing about the neck, and straight down the heading was lost. Now
`vr/BodyFrame.h`: the torso's heading (`game::StepTorsoYaw`, the drawn body's rule), held still while
the circles are up, from a head heading that survives a bow; the origin is the eyes as they would be
with the head upright over the neck (7.5 cm up, 8.05 ahead, the hand scripts' neck model). The draws,
the stows, the quiver and the T-pose measure use it too (derived: the same function decided them).
body_frame_test; `weapon-places-look.txt`.
- **Places fitted before move a little.** A place fitted with the head bowed was stored from the
  swung eyes: bowed 45 degrees they sit 7.9 cm lower and 2.9 cm further ahead than upright (the neck
  model), so such a place now stands that much higher and further back than it was put; the shipped
  places were set upright and do not move. Re-placing them (settings, Holsters & items, Weapon
  places) fixes it for good.
- **The harness pins the shipped places** (`tools/hand_script_runner.py`, unless a scenario sets
  one). draw-leg-flicker.txt stopped drawing after e11c200 (the body fork's run). Its hand, by the
  script's numbers, is 8 cm from the shipped left hip in the new frame; the live Linux OBVR.ini's
  left hip, fitted by hand, stands 0.22 m behind the eyes (HolsterOneHandForward=-0.22), 24 cm from
  that hand in the new frame and 23 cm in the old (the script's 45-degree bow). Both are past the
  22 cm radius by that arithmetic, so why it drew before is not settled by it; the run with the
  pinned places decides whether the script reaches the shipped place. The player's places are not
  the scripts' either way.

### 4.3 Fists by making a fist (built 2026-09-27)

- **Wanted.**
  - A fist with the weapon hand: hand to hand is ready, and striking is all
    that is left.
  - The hand opened: hand to hand is put away and cannot strike.
- **Built.** `vr::StepFist` (`fist_test`, and `hand_mode_test` through the
  mode).
  - **The curls.** They come from SteamVR's skeletal summary:
    - `GetSkeletalSummaryData`, entry 20 of IVRInput_011 (openvr_capi.h
      v2.15.6), `VRSummaryType_FromDevice`.
    - The skeleton actions are `/actions/obvr/in/right_skeleton` and
      `left_skeleton`, in the manifest and bound in the knuckles and
      oculus_touch files, in the form the Action-manifest wiki and SteamVR's
      own binding files use.
    - The log says `hand skeletons resolved` at startup, and once per hand
      whether its skeleton reads.
  - **What counts as a fist.** The index, middle, ring and little fingers are
    all past 0.90 (0.80 until 2026-09-28), held for 0.25 s. The hand is open again only once all four
    are below 0.35.
    - The thumb is left out: on an Index it rests on the stick and buttons
      either way.
  - **When a fist counts** (the tester, 2026-09-27: a fist made through the
    touch sensing makes hand to hand active when no weapon is drawn; it can
    be switched off).
    - Nothing in the slot: a fist raises the fists, an opened hand lowers
      them, through the ready-weapon key and its state machine.
    - A weapon in the slot but sheathed: a fist takes it off first. That is
      the game's own UnequipItem path: the worn stack is looked up through
      0x0041E6F0 and 0x00485FA0, then Actor::UnequipItem 0x005F2E70 is
      called, as the command handler 0x005164C0 does. Once the slot is
      empty, the fists are raised. The holster remembers the weapon, so a
      reach to the hip or the shoulder brings it back. The fists are given
      up after 2 s if the slot does not empty.
    - A weapon drawn: a fist is the hand round the handle and does nothing.
    - While the fists are up, a swing strikes by motion only as a fist.
    - When the curls are unknown (no skeleton), fists strike as before.
  - **Not while holding or holstering.** A fist made round a held object, or
    while the grip is the holster's, changes nothing. A squeezed grip alone
    does not block it: on an Index a real fist squeezes the handle too.
  - **Settings.** `[Hands] Fists`, `FistCloseCurl`, `FistOpenCurl` and
    `FistHoldSeconds`; a toggle in the settings under Hands, and the row
    "Fist at" for `FistCloseCurl` (0.40 to 0.95; the tester, 2026-09-28:
    a hand whose little finger reads low, the Index sensing it only with
    the hand close to the handle, needs a lower limit). The open limit is
    kept at least 0.15 below it (`vr::FistOpenLimit`, fist_test): at or
    above it, a hand resting between the two would flip between fist and
    open, a ready click each time.
- **Checked in the game** (`tools/hand-scripts/fist.txt`, PASS, with the
  scripted skeleton reporting every finger at the script's curl):
  - bare hands, curl 1: "fists up", and the game showed them drawn;
  - curl 0: "fists down", sheathed again;
  - `fist-armed.txt` PASS: sword drawn, fist: nothing; sword sheathed, fist:
    "the sheathed weapon taken off for the fists", then "the slot is empty -
    fists up".
- **Open.**
  - Whether a real Index gives the curls this reads. The harness plays the
    skeleton; the device path (`hand skeleton reads` in the log) has not run
    with a controller in hand.
  - Whether the thresholds tell a fist from a relaxed grip on the handle.
  - A fist that squeezes the Index's grip also presses the grab. With
    nothing within reach the grab takes nothing, but an item right at the
    hand would be picked up. Not tried.
  - SteamVR keeps the bindings a player has changed. With custom OBVR
    bindings saved, the skeleton stays unbound until the defaults are
    reloaded.
  - **Open (2026-10-07):** the tester: "die faust in den gegner klappt oft
    nicht richtig". The log of that round shows 17 fist swings after the
    fists came up, the nine with a strike line all striking the same NPC
    (light and power attacks, the health going down each time) and no
    "struck nothing" line; the strike lines stop at their limit, so the
    later swings are unseen. Not pinned: whether swings miss, or land
    without the reaction the tester expects - the tester, later that day: "da
    erwarte ich ein punch sound eig. der kam nicht immer". The punch sound
    is the engine's own: the attack handling OBVR calls (0x005FEBF0) plays
    the weapon sound with the target from three sites (0x005FFB89,
    0x005FFCE5, 0x005FFD61 - the hit variants, a target and a ninth argument
    the miss call leaves 0), OBVR plays only the swish. Not pinned why it
    stays out at times: whether those sites are not reached for some
    strikes, or the sound is there and drowned by the swish played on the
    same swing. Needs the strike lines unlimited for one round, or a fight
    probe in the harness.

### 4.4 The quick menu on the right trackpad (built 2026-09-27)

- **Wanted.** The right trackpad pressed: a quick menu in front of the player,
  chosen from the way Half-Life: Alyx's hand menu is.
- **Built.**
  - The trackpad held down opens a ring of the eight hotkeys where the right
    hand is, standing upright and facing the head. Slot 1 is at the top,
    then round to the right.
  - Moving the hand past 4 cm towards a slot lights it. Letting go there taps
    that slot's number key for 0.08 s, the way pressing it would. A number
    key held longer opens the game's own hotkey ring (0x5C1F70 calls 0x5C1B80
    past a timed threshold at 0xB38BB0), so the tap stays short.
  - Letting go in the middle, or on an empty slot, uses nothing.
  - `[Hands] QuickMenu`, `QuickMenuDeadZoneMetres`, `QuickMenuTapSeconds`
    and `QuickMenuRingMetres`; a toggle in the settings under Hands.
  - The logic is `vr::StepQuickMenu` (`quick_menu_test`), the ring is
    `ui::PaintQuickMenu` (`quick_menu_painter_test`), on a
    `ui::CanvasOverlay`, and the hotkeys come from `game::ReadQuickKeys`.
- **Where the game keeps the hotkeys.**
  - `g_quickKeyList` at 0x00B3B440 is eight pointer lists of 0x10 bytes each;
    the form is at the start node + 8 (xOBSE GameTypes.cpp:9, and the engine's
    own read at 0x5C23AD).
  - The name is the form's TESFullName, found through the engine's
    `__RTDynamicCast` at 0x009832E6 (xOBSE GameAPI.cpp:221).
  - Checked in the game (docs/hand-script-harness.md): an Iron Longsword set
    on hotkey 3 read back as "3 Iron Longsword". Using slot 3 from the ring
    made the game say "Iron Longsword equipped."
- **Icons (built 2026-09-28).** Each slot shows the game's own icon above its
  name, the file the inventory and the magic menu show.
  - The path: an item's TESIcon, armour's and clothing's male icon
    (TESBipedModelForm), a spell's first effect's icon (`game::ReadIconPath`,
    addresses in `GameAddresses.h`). Under `Textures\Menus\Icons\`, TESIcon's
    own prefix (0x0046CAA0).
  - The file: opened through the engine's NiFile::GetFile (0x00748100), so
    loose files and archives count the way the game finds them, and read
    through the stream's read procedure.
  - Decoded on the CPU (`render::DecodeDds`: DXT1, DXT3, DXT5, bit-masked
    RGB(A)) - every format the vanilla icons use, counted in both vanilla
    texture archives. Fitted to 64 pixels and kept, 24 at a time
    (`game::ItemIcon`). Tests: `icon_test`, `quick_menu_painter_test`.
  - Checked outside the game: real vanilla icons (DXT3, DXT5, 16- and 32-bit)
    decoded and painted into the ring by the painter. Not yet run in the
    game: the engine's file opener, the casts, and which icon a spell shows.
  - A spell shows its first effect's icon. Whether the magic menu picks the
    same effect (the first, or the costliest) was not looked up.
  - `[Hands] QuickMenuIcons=0` goes back to numbers and names only.
- **Pages (built 2026-09-28).** Several pages of eight: as many as hold a
  hotkey and one empty page after them to fill, five at most
  (`game::CountQuickKeyPages`, since 2026-10-24; `[Hands] QuickMenuPages`,
  the fixed count of 1-5 and its settings row, went that day - the tester:
  "mach hotkeys auch dynamisch die anzahl setting kann dann weg").
  - The trigger pulled while the ring is up turns to the next page, round to
    the first. Dots above the middle, the page shown gold. The trigger is
    the ring's while it is up and until it is let go, so it neither attacks
    nor clicks (`vr::QuickMenuKeepsTrigger`).
  - The page shown is always the game's own eight: using, setting from the
    inventory and saving stay vanilla. A turn keeps the eight's forms and
    writes the next page's the way setting a hotkey from the inventory does,
    for each slot: the old item's slot extra taken off its stack
    (0x004895B0), the list emptied (0x00573880), the form added (0x005B1E20),
    an item's stack given the slot (0x00422BA0 or 0x00489820). Then the
    engine's own check (0x005C1900) takes out what the player no longer
    has. Read with dumpbin; `game/QuickKeyPages.h` has the detail.
  - Why not the lists alone: an item's hotkey is also an extra (type 0x55)
    on its inventory stack, and the check at 0x005C1900 - called from
    about ten places - drops a list entry whose stack does not carry it.
  - The other pages live in the xOBSE co-save (record 'QKPG'), their form
    ids resolved on load for a changed mod list. Without the co-save
    interface the ring has one page.
  - Fixed 2026-10-24: the pages were never written. xOBSE keys a plugin's
    co-save chunk by its opcode base and skips the save callback of a plugin
    that never claimed one ("HandleSaveGame: plugin with default opcode base
    registered for serialization" in obse.log, Serialization.cpp); the load
    callback still ran, so every load logged "pages none in the co-save".
    OBVR now claims 0x2C00 at load (`obse/OpcodeBase.h`, `opcode_base_test`;
    OBVR.log: "OBSE: opcode base 2C00 claimed"). Found by the OblivionWalkers
    session from its own obse.log. Open: a save-load round of a second page
    in the harness, and the headset.
  - Tests: `quick_menu_test` (turning, whose trigger), `quick_key_pages_test`
    (next page, a turn, the record both ways with every refusal),
    `quick_menu_painter_test` (the dots).
  - Confirmed in the headset on 2026-09-28 by the tester: "funkt wie
    erwartet". What that run covered in detail was not reported; an item
    hotkeyed on two pages was not named as tried. An item that only ever sat in the player's starting inventory (no
    change entry) cannot be given its slot this way; the check then takes it
    out.
- **Not built yet.**
  - Wait in the middle of the ring.
- **The game's own ring instead?** Tried in the game on 2026-09-27
  (`vanilla-quickkeys.txt`, `vanilla-quickkeys-menu.txt`, menus mirrored to
  the monitor):
  - **In the world.** Holding a number key for 2 s opened no menu. The item
    was equipped at once ("Iron Longsword equipped.").
  - **In the inventory.** Holding a number key over an item opened no ring
    either. Holding it and clicking the item sets the hotkey, which is what
    4.5 builds on.
  - The game's QuickKeys menu (0x416) is where hotkeys are assigned, from
    the inventory and magic menus. It is not something the world shows for
    using them.
  - So there is no vanilla ring to show. Opening 0x416 ourselves in the
    world would pause the game on an assignment screen.
  - What carries the vanilla look into OBVR's ring is the game's own item
    and spell icons, built since (the icons above).
- **Needs the action manifest.** On the legacy input path the right
  trackpad's click cannot be told from the stick's click
  (`NormalizeLegacyButtons`), so there it readies the weapon instead.
- **Not tried in the headset yet**: how 10 cm to a slot feels, and whether
  the ring at the hand is easy to read.

- **The stick's button held opens the ring too (built 2026-10-15; the tester:
  "für quest hotkey button wird der rechte stick button long pressed. quest
  button gibts nicht").** The Oculus Touch binding
  (assets/input/oculus_touch.json) has no trackpad: 16 of the manifest's 18
  actions are bound, the two trackpad actions are not, so a Quest had neither
  the ring nor the journal key. Now the right stick's button held past
  `[Hands] QuickMenuStickHoldSeconds` (0.4; the settings row "Quick menu: stick
  hold") is the ring's on every controller (`vr::StepStickHold` in
  vr/HandInput.h, `HandModeResult::ringByStick`, OR-ed into the ring's pad in
  CameraHook's `UpdateQuickMenu`): from the hold on the press belongs to the
  ring, its release uses the slot the hand is on and is no click of the stick -
  no Rest menu, no ready weapon. A press the chord took (both sticks within a
  quarter second) or one made with the ring switched off is never the ring's,
  and a short click stays what it was. The hold is longer than the chord's
  window on purpose. The journal key (F1, the left trackpad's click on the
  Index) still has no Touch binding; the tester wants that press to become a
  spell ring (4.44). Since 2026-10-16 he wants the stick clicks to open the
  rings on a Quest only, the Index's rings on its trackpads alone (the open
  item at the end of 4.44). Tests: hand_mode_test, the hold's flows and the mode's
  (short click, the hold, the chord, the ring off). Harness
  `quick-menu-stick.txt` PASS (Linux, 2026-10-15): the ring opened at 0.9 s of
  hold with the save's slot 3 ("3 Iron Longsword"), "hotkey 3 used" on the
  release and no Rest menu after it; a short click then opened the Rest menu
  (SleepWait), and the right B closed it.
- **Swapped the same evening (the tester: "vertauschen wir auf quest rechter
  stick halten -> warte menü. kurz quickmenü. links same mit halten -> quest
  menü").** The right stick's *short* click is the ring's tap: the ring opens
  latched (`QuickMenuInput::tap`, `QuickMenuState::latched`), the hand moves
  to a slot, the next click is the release (in the middle: closed); the trigger
  turns pages meanwhile. The right stick *held* past `[Hands] StickHoldSeconds`
  (0.4, row "Stick hold"; moved out of the quick menu's settings) is the Rest
  menu's key at the moment the hold is reached (ready weapon with the holsters
  off), its release nothing. The left stick stays the walk's and the run's
  alone (the tester, right after: "linker stick muss frei bleiben auf quest
  für laufen! jaja dann links nur laufen"); a journal key exists on the Index's
  left trackpad only. quick_menu_test (the latch: tap opens, tap uses, tap in
  the middle closes, not allowed unlatches, the trackpad beside it),
  hand_mode_test (the right stick through the mode). Harness
  `quick-menu-stick.txt` rewritten and PASS (Linux).
- **Fixed on the way (2026-10-15): the right B in the Rest menu opened the
  pause menu over it.** The frame's `restMenuUp` reached the plan only on the
  menus-only path; Full VR's `Step` never handed it on, so `PlanHandControls`
  sent Escape instead of the Rest menu's own key (T). One line in
  HandMode.cpp; hand_mode_test "The Rest menu's own key through the mode"; the
  harness run above closed the menu with the right B ("menu 0" at
  `rest_closed`).

### 4.5 Setting a hotkey from the inventory or the magic menu (built 2026-09-27)

- **Vanilla on the PC.** Open the inventory or the magic menu, hold a number
  key 1-8, and left-click the item or spell while it is held (the PC manual:
  "define Hotkeys by holding one of the 1 - 8 Keys while simultaneously
  selecting ... by Left Clicking"; UESP Oblivion:Controls, "press and hold a
  Hotkey, then left click on an item").
- **How the game does it** (read 2026-09-27):
  - The hotkey handler 0x5C1F70 reads the eight quick controls. With the
    Inventory (0x3EA) or Magic (0x3FE) menu up, a held key calls 0x5C1B80 at
    once, with no timer. That opens the QuickKeys menu (0x416) and sets the
    byte at 0xB3B43D.
  - While that byte is set, the menus' click handlers (0x5ABC1C inventory,
    0x5B39BC magic) assign the clicked entry to the held slot
    (0x5C1100 answers which) instead of equipping it.
- **Built: the same ring, in those two menus.**
  - Hold the right trackpad with the laser on an item. The ring opens at the
    hand with "Set hotkey" in the middle; every slot can be chosen, empty or
    not.
  - Move the hand to a slot and let go. OBVR does what the keyboard does:
    the slot's number key down for 0.2 s, a click for 0.08 s while it is
    held, the key kept 0.15 s more, then both up. Each step lasts at least
    one frame.
  - The cursor does not move from the trackpad's press to the end of the
    sequence, so the click lands on what the laser was on, not where the
    hand moved it.
  - Let go in the middle: nothing. The menu closing during the sequence
    lets key and click go at once.
  - Which menu counts is the one under the cursor (`game::ActiveMenuId`).
  - Logic `vr::StepQuickMenu` (assign mode, `quick_menu_test`); the ring's
    "Set hotkey" and gold edges on empty slots in `ui::PaintQuickMenu`.
- **Checked in the game** (`quick-menu-assign.txt`, 2026-09-27):
  - Slot 5 held the Iron Longsword. The laser on the Steel Longsword row,
    the ring, slot 5: the log read "5 Steel Longsword" afterwards, one click
    reached the Inventory menu, and slot 5 from the ring in the world said
    "Steel Longsword equipped."
  - The experiment before it (`vanilla-quickkeys-assign.txt`): number key 5
    held and a trigger click on the Steel Longsword set slot 5. So the key
    OBVR sends is seen as held. The QuickKeys menu itself did not show on
    the monitor mirror; whether it shows in the headset is not checked.
- **Not checked:** spells from the magic menu. The magic menu's click path
  is the same kind of check (0x5B39BC), but no scenario opens that menu yet.
- **Open bug (the tester, 2026-10-15): "hotkeys im inventar belegen geht
  nicht mehr da laserpointer sich wegbewegt vom item wenn man die
  entsprechende slot besetzen will."** Noted, not built ("notiere"). The cause,
  read from the code: the ring's `holdsCursor` only zeroes the mouse steps
  (`g_hand.cursorDx/Dy` in CameraHook's `UpdateQuickMenu`), but since
  2026-10-10 the cursor is also placed directly before the engine's tile search
  (4.36, `LaserCursorDirect`, default on: `HandModeResult::cursorWanted/X/Y`,
  HandMode.cpp `placeCursor`), and that placement is not held - so while the
  ring is up the cursor follows the laser to the slot, and the click lands
  beside the item. The fix is small: with `holdsCursor` the direct placement
  is dropped for the frame (or kept at the pixel of the frame the ring
  opened), as the mouse steps are. The proof is `quick-menu-assign.txt`, which
  passed 2026-09-27 before the direct cursor and has not been rerun since.
  **Built the same evening (the tester: "ja mach"):** with `holdsCursor` the
  direct placement is dropped for the frame too (`g_hand.cursorWanted=false`
  in `UpdateQuickMenu`), so the engine's cursor stays on the item while the
  ring is up. Harness `quick-menu-assign.txt`: PASS 2026-10-16 on Linux, the
  scenario moved to the 2026-10-01 save (slot 5 empty before, the laser on
  the Iron Longsword row): the placed cursor stayed at 856,587 through the
  ring, "setting hotkey 5 to what the cursor is on in the Inventory menu
  (empty until now)", one click on the "Iron_Longsword" tile, "the hotkeys
  now: ... 5 Iron Longsword", "hotkey 5 used (Iron Longsword)". Seen on the
  way (open): with the laser on the top row (Elven Long Sword, rot 68) the
  ring closed "without a hotkey" before the trackpad was let go - the
  `assign` input (the menu under the cursor) must have left the inventory
  for a frame there; the cancel path says nothing about why, a reason in
  that log line would (small).

### 4.6 Stowing at the body, and taking only by hand (built 2026-09-27)

- **What it does.** An item held in the hand, brought to the chest or the
  belly and let go there, goes into the inventory. `[Hands] StowAtBody`, on
  by default; settings "Stow at the body".
- **Taken as activating takes it** (the tester: an owned item must be a
  crime, "genau so wie aktivieren"):
  - Everything but a book goes through the ref's own activate,
    `TESObjectREFR::Activate` (0x004DD260), with the arguments the player's
    activate control uses (player, 0, 0, 1; the call at 0x0067318A). So the
    item's OnActivate script runs, and the item's activate reaches the
    player's pickup (vtable +0x2CC, 0x00660910), which reads the owner
    (0x004DB6B0) and hands an owned item to the crime.
  - A book's activate opens it to read. A book therefore goes to the pickup
    directly, and is refused when it is marked "cannot be taken".
  - Only items a pack holds (`game::IsHandItemType`). Anything else held -
    a body, a basket that is not an item - is let go as usual.
  - The take waits until the engine has let go of the object itself (the
    grab's ref at player+0x578 changes), so its spring never holds a
    reference that went into the pack. It is not thrown on the way. Given
    up after 1 s if the engine keeps holding it.
- **The spot.** A gold circle at the chest (a faint disc with an edge
  line, firmer while the hand is in it - `ui::PaintStowSpot`; a ring with a
  clear middle until 2026-10-07), shown while an item is held: let go there
  and the item is stowed; let go anywhere else and it drops. It is a sphere
  of 0.16 m round a point 0.17 m ahead of the eyes and 0.33 m below them, in
  the body's frame (`vr::BodyRelative`), turned to face the eyes.
  `[Hands] StowForward`, `StowUp`, `StowRadius`.
  - First test: a wide cylinder round the torso missed a sword let go
    0.23 m ahead - the controller is held in front of the body. Moved
    forward, it stowed, but then nothing could be dropped in front of
    oneself (the tester, 2026-09-27). The visible spot is the tester's
    answer: a small target one can see, placed where the hand against the
    chest was measured (0.19-0.23 m ahead, 0.17-0.30 m below the eyes).
  - A release up to 0.3 s after the hand left the spot still stows: the hand
    moves as it opens.
  - **Placed by hand, then hidden** (the tester, 2026-09-28). The ring is
    off by default (`[Hands] StowSpotVisible=0`); the spot stows unseen. The
    settings row "Place the stow spot" opens a window (MenuQue, the
    adjust-hands window with the stow's words) and shows the ring for as
    long as it is open. A grip closed on the ring (or within 6 cm of it)
    takes it along with that hand; opening the grip leaves it. The right
    stick up and down grows and shrinks it (0.12 m of radius a second at
    full deflection, past the stick dead zone; 0.06 to 0.40 m - since
    2026-10-07). Done writes `StowRight`, `StowForward`, `StowUp`,
    `StowRadius` and hides the circle; Cancel or Esc puts spot and size
    back; Reset returns both to the default. Kept within reach: 0.6 m to
    either side, 0.4 m behind to 0.8 m ahead, 1.4 m below to 0.3 m above the
    eyes (`vr::StepStowPlace`, tested in stow_test).
- **Taking only by hand.** `[Hands] TakeOnlyByHand`, off by default; settings
  "Take only by hand". The activate button is kept from the game while the
  laser is on a loose item. A book still opens to read, and doors, chests
  and people are activated as ever. It needs stowing on: with stowing off
  the activate takes items as before, or they could not be taken at all.
- Logic `vr::StepStow`, `vr::ActivateWithheld` (`stow_test`); the game side
  `game::TakeIntoInventory`.
- **Checked in the game** (2026-09-27):
  - `stow.txt`: an Iron Longsword dropped, grabbed, brought to the chest and
    let go - "taken (no owner ...)", and the inventory lists it.
  - `stow-owned.txt`: the same sword first given to Baurus (SetOwnership
    00023F2A through the console) - "taken (owner 00023F2A ...)", and the
    inventory shows it with the red hand of a stolen item. No one saw it, so
    no bounty; a bounty with a witness is not checked.
  - `take-only-by-hand.txt`: A at the sword kept from the game, the sword
    still on the floor, then stowed. `activate-takes.txt`, the option off:
    the same A takes it.
- **Not checked:** how the zone feels in the headset, and a witnessed theft.

### 4.7 Later: putting a weapon or an item on a hotkey without a menu

The tester's idea (2026-09-27), in the style of Half-Life: Alyx. Not built.

- With the ring open in the world, the drawn weapon or an object held in the
  other hand is brought to a slot and let go there: that slot now holds it.
- A held loose object would be taken into the inventory first (as 4.6
  takes it, with its crime), then set on the slot.
- Setting the slot could not use the menu click of 4.5, since no menu is
  up. It needs the game's own assignment function, which the click handlers
  call (0x00489820 on the container changes, and 0x00484BC0 for the spell
  branch). Their arguments are read from the call sites but not tried.
- Open questions: which hand holds the ring while the other brings the
  object; what happens to a slot's old entry; how the drawn weapon is told
  from a held one.

### 4.8 What becomes free

- The right stick click, once the weapon is drawn by gestures.
- The left A in the world.

### 4.9 Proposal: the dodge roll from the free left hand (2026-09-29, not built)

**Wanted.** The tester: "Kann man hier einrichten dass wenn ich hier Anime
style meine linke hand heben als rechtshänder und da ist kein schild und
rechts meine waffe, dass ich dann zwar nicht blocken kann aber die
ausweiche rolle machen kann. oder die nur geht wenn ich eine faust balle
links und dann sogar einfach nur vor links rechts und hinten mache und die
rolle geht dann in diese richtung."

**Why it is needed.** Vanilla's roll is block and jump, in the direction
held (UESP Oblivion:Acrobatics: "while holding block, you can jump in any
direction"; from Acrobatics Journeyman). Since the raised left hand blocks
only with a shield (section 5), a player with a one-handed weapon and a
free left hand has to hold the weapon across to roll - the sword hand is
busy guarding exactly when it should be ready to strike after the roll.

**Two gestures, both for the free left hand (no shield, the right hand
armed or empty):**

1. **Dodge stance: the raised open left hand.** The same pose that blocks
   with a shield - hand up and out in front of the chest (`IsBlockGesture`)
   - becomes a stance without one: it does not block (no block key, no
   block animation, no damage reduction), but it arms the roll. While the
   stance is held, the jump flick (right stick up) rolls in the direction
   the left stick holds, as vanilla's block-and-jump does.
2. **The fist flick: a left fist moved sharply.** The left hand made a fist
   (`HandBodyFist`, the same limits as 4.3) and moved fast - a short flick
   of 15 to 25 cm - forward, backward, left or right relative to the head:
   the roll goes that way at once, without the stick and without the jump
   flick. Like the power attack's direction (`ClassifyPowerSwing`), the
   flick's way decides the direction; mostly up or down is no roll.

The tester's "oder" leaves the choice open; proposed: both, each with its
own settings row, the fist flick on by default (one hand, no stick, the
most "anime"), the dodge stance off by default (it can catch a hand
raised for something else).

**How it would reach the engine.** Two routes, the first to try first:

- **Vanilla's own roll, fed as vanilla wants it.** For the frames of the
  roll, OBVR holds the block control and taps jump with the movement
  direction set - the same inputs a gamepad player gives. Risk: the block
  control for those frames may show a block animation or block a hit for
  an instant; to be measured (harness: the player's action and the block
  state per frame around the roll). The direction for the fist flick is set
  by holding the matching movement key for the roll's first frames.
- **The engine's dodge call directly.** Where HandleInput turns block +
  jump + direction into the roll (the player's input handler around the
  jump, 0x0065EC96..0x0065EEC6 reads the movement flags for the power
  attack's direction the same way) - not read yet. Calling it with a
  direction would need neither the block nor the stick. Needs the research
  first.

**Conditions kept from vanilla:** Acrobatics Journeyman or better (the
engine checks it either way, route 1; route 2 has to check it itself), on
the ground, not while swimming, the roll's fatigue cost. Not while the left
hand holds something (the grip closed) or aims a spell.

**Open questions.**
- How long the stance must be held before the flick counts (a hand that
  passes the pose on its way elsewhere should not arm a roll): proposed
  0.15 s.
- The fist flick's speed and length thresholds: to be tuned in the headset
  from logged values, as the swings were ("m/s at its fastest", "m long").
- Left-handed play: the roles swap (the right hand dodges, the left holds
  the weapon), as everything else under `LeftHanded`.

## 5. Found in the headset, 2026-09-29

- **Fixed: the spell's hand effect floated in the air.** "linker trigger
  macht den zauber ja. aber der zauber effekt bei heal zb erscheint
  irgendwo über der hand in der luft statt an der hand." The engine hangs a
  spell's hand effect on the node `magicNode`, found by name at each cast
  (0x005EDCB8, 0x00602D42) and given the effect as a child (0x00602D71). In
  the first-person skeleton it is a child of `Bip01 Spine2`, and the cast
  animations key it to where the animated hand would be
  (`1stperson_castself.kf`, its own translation track). OBVR's pins move
  the forearms and so the hands, not `magicNode`. Now, after the pins, its
  local position is set to the middle of the pinned left palm (wrist to the
  middle finger's base, `game::PalmCentre`), its rotation left to the
  animation (CameraHook `PlaceMagicNodeAtCastingHand`). Harness
  `cast-effect.txt` PASS: "the casting hand's effect node set to the left
  palm". **Not seen:** the harness picture shows no hands; whether the
  glow now sits in the palm is for the headset. The left hand is taken as
  the casting hand (the game's); left-handed play is not checked.
- **Open bug: a swing in empty air attacks, with the attack sound and a
  step forward.** "wenn ich die touch controller schwinge im leeren raum
  kommt ein h2h attacke mit attack sound und mit ausfallschritt (nausea)."
  **Fixed.** Cause (read): with the fists up and the hand open, the strike
  by motion may not strike (`FistAllowsStrike`), and the swing then fell
  back to pressing the attack control (`SwingPressesAttack` was asked with
  `strikeByMotion`, false) - vanilla's hand-to-hand attack ran, with its
  sound and its movement. Now the fallback is asked whether the swung
  thing belongs to the strike by motion at all (`SwingMayPressAttack`:
  motion hits on and a melee weapon or fists in hand): an open hand waved
  through the air does nothing. The step forward is the attack
  animation's (derived; its root motion not read). Tests in
  hand_mode_test.
- **Open bug: no swing sounds, no attack grunts.** "wir machen gar keinen
  schwing sound von schwert, axt und h2h. auch keine player attack sounds
  also grunzen." The PC's swish sounds are `WPNSwishSmall` 000872C2,
  `WPNSwishMedium` 000887F7, `WPNSwishLarge` 0008976F, `WPNSwishHand`
  00088834 (Oblivion.esm; the `...X` ones point to the 360's files, which
  the PC does not have).
  - **The swing speed in the room (2026-09-29).** "Ja ist da aber passiert
    sogar bei dem kleinsten luftzug. das müssen wir ändern dass der und der
    aktuall schlag nur passieren bei gewisser kraft vom schwung die man
    einstellen kann." The knob was there (`[Hands] SwingLight`, row "Swing
    speed", 1.6 m/s); the cause was the speed: taken from the hand's
    position relative to the head, so a head turned quickly with the hand
    still read a metre or two a second (0.45 m from the head at 5 rad/s is
    2.3). Now from the controller's position in the room
    (hand_mode_test: a head turned at 70 rad/s with the hand still starts
    no swing). Each swing now logs its fastest ("a light swing, 2.4 m/s at
    its fastest"), 60 lines a run, to set the row by.
  - **The power attack by the swing's length (2026-09-29).** "ich finde
    aber um einen powerattack zu machen muss dieser nicht viel stärker sein.
    stattdessen muss er die selbe schwung stärke erreichen UND mehr schwung
    distanz hinter sich zurücklegen." A swing is a power attack once the
    hand has travelled `PowerSwingMetres` (0.7 m) in it, at the swing speed;
    the peak speed (`SwingHeavy`) no longer decides (`SwingIsPower`,
    hand_mode_test: 0.8 m at 2 m/s is one, 0.4 m at 10 m/s is not). Row
    "Power swing length". The log gives each swing's length. Open: the
    swing's direction as the power attack's direction (next-up.md 2) and
    the grunt - under research.
  - **Swish, built.** Vanilla plays it in AttackHandling on a miss only
    (0x005FEC7D..0x005FEC95: 0x006AF880 cdecl(actor, 0.0, 0.0, no target,
    weapon type or -1, -1, -1, 0, 0), which picks Hand, or Small/Medium/
    Large by the weapon's speed, and plays it at the actor); the strike by
    motion calls AttackHandling only for a body it meets, so no swing
    sounded. Now every swing that may strike calls 0x006AF880 as vanilla's
    miss does, once, as it starts (`SwishDue`, `game::PlaySwingSwish`).
    Harness: "a swing's swish (weapon type 0)" per swing in `hand-bodies`
    and `fist-armed`. A hit plays the engine's hit sound as before.
  - **The grunt, built.** Vanilla says the PowerAttack combat topic (index
    10; topic pointer at 0x00B10EA8) for the player as a power attack
    starts, through PlayerCharacter's vtable +0x308 (0x006608A0,
    thiscall(player, target, topic index, interrupt), ret 0Ch; nothing
    while sneaking), when a roll under fCombatSpeakPowerAttackChance lands
    (0x0065EF10). OBVR does the same once per swing that becomes a power
    attack (`GruntDue`, `game::PlayPowerAttackGrunt`). Harness (a 1 m sword
    swing): "a power attack's grunt said (the game's chance 1.00)". Not
    heard yet: whether the player's voice has the lines. No grunt for light
    attacks - vanilla says Attack only for the combat AI (read).
  - **Every swing yelled (a public tester, 2026-12-04: "whenever I swing my
    weapon, my character makes that yelling noise every time as if I am
    doing a heavy swing").** Cause [R]: the swings were power attacks. A
    thrust is a power attack from 0.6 m, a slash or chop from 1.5 m, and
    `ClassifyPowerSwing` called any way whose part ahead beat its part
    across a thrust - so the slashes and chops that arc out in front and end
    ahead met the thrust's 0.6 m (Oblivion.esm's fCombatSpeakPowerAttackChance
    is 1.0: every power attack yells). The same misreading gave those swings
    the forward power attack's damage and, at Master, paralysis. Fix
    (vr/PowerSwingDirection.h, c2ca9767): a thrust needs its way ahead 1.5
    times its larger part across or vertical, along a path at least 0.8
    straight (the way over the path the hand took); anything else ending
    ahead is named by its larger other part and needs the swing's length.
    Both numbers are guesses [G]; the swing log says each swing's
    "straight" now, to tune them by. power_swing_direction_test: five ways
    the old rule all called forward (a diagonal chop, a slash round to the
    front, ahead along a curve, ahead rising, a straight push) - now only
    the push. Not run in the game or the headset.
- **Headset (the tester, 2026-09-29, the next run).**
  - "linke hand heben wenn kein schild equiped, darf nicht als block zählen
    ... wenn schwert in rechter hand ... dann soll ich mit rechter hand das
    schwert blocken können aber nicht mit linker hand ... wenn ich links ein
    schild trage dann soll ich damit weiter blocken können. same für
    zweihänder". **Built:** the raised left hand blocks only with a shield
    worn (`LeftHandBlocks`); the weapon held across (`IsWeaponGuard`, any
    drawn weapon, two-handers and fists included) blocks as before. The
    shield is the process's GetEquippedShieldData(true) (vtable +0xF8,
    0x0064B2D0 in both process tables; worn only, 0x00484E80), as the
    engine asks it at 0x00489A35 and 0x005FF7F5. A first try - something
    hanging on the left forearm's twist bone - read "a shield" as soon as a
    sword was drawn, and was dropped. Harness: `shield-block.txt` (Arena
    Iron Shield 000733ED equipped: "a shield worn", the raised hand blocks)
    and `shield-block-none.txt` (no shield: the same hand does not block)
    PASS. A getter that is not the one read keeps the old behaviour.
  - "keine der Perks ist mir ingame aufgefallen". The log showed the cause:
    of 20 strikes one was heavy - the blade met its target 0.3 to 0.6 m
    into a swing, before 0.7 m made it a power attack, and the swing became
    one only after. **Built:** a body met before the swing is a power
    attack is held and struck when the swing becomes one, or when it ends,
    as what the whole swing was (`SettleHeldStrike`, melee_hit_test); one
    met by a swing already a power attack is struck at once. The log names
    each strike ("struck ... - power attack (group 19)"). Not seen yet.
  - "Weit ausholen: Machtangriff mit Grunzen. Kurz und schnell: normaler
    Schlag. ja geht beides die werte die wir jz haben als default setzen":
    `SwingLight` 2.6 (was 1.6), `ShoveHardSpeed` 3.6 (was 4.0);
    `PowerSwingMetres` stays 0.7.
- **Longer swings (Nadi, 2026-10-25: "Schwünge reduzieren. Leichter
  Schwung braucht mehr strecke. Schwere auch mehr strecke").** A swing
  strikes, swishes and counts only from `[Hands] SwingMinMetres` (0.20 m,
  a constant of 8 cm before; row "Swing length", 0.02 to 1; for either
  hand - the left fist struck from its first frame before), a power attack
  from `PowerSwingMetres` 1.5 m (1.2) and a thrust from `PowerThrustMetres`
  0.6 m (0.45). Read off his evening of 2026-10-24 (59 swings): the light
  ones 0.12 to 1.14 m, a tenth under 0.22; the power slashes 0.69 to 2.07,
  half under 1.42; half the power attacks thrusts, 0.50 to 1.46.
  hand_mode_test; `swing-lengths.txt` PASS 2026-10-25 19:43: 15 cm nothing,
  35 cm light, 1.30 m light, 1.70 m a right power swing, each charged once.
  The live INI's own `PowerSwingMetres=1.20` set to 1.50.

### 4.10 Two hands on a two-hander (built 2026-09-30)

The tester: "bei 2 händern mit der linken hand meine hand an das schwert/axt/whatever andocken kann mit grip und so zweihändig halte".

**Taking hold:** with a two-handed weapon drawn (claymore, war axe, battle hammer; the staff counts too), the left grip closing on the handle takes hold. On the handle means:
- within `TwoHandReachUnits` (12, about 17 cm) of the weapon's line;
- below the right hand, at least 5 units; above it is the blade and does not take hold (the tester, 2026-09-30: "damit es realistisch bleibt und ich nicht irgendwo in der luft dann halte");
- on the handle measured from the weapon's own model, when the grip closes: down to the pommel end (the lowest vertex along the weapon's axis, `game::AxialExtentOf`), and up to 6 units past it (put on the end). Unmeasured: down to 25 units below the right hand.
- The measurement is logged ("the two-hander's model - measured; pommel N units below the right palm ...").

**The hand on the handle - the game's own grip (reworked 2026-09-30).** The first build put the left hand at the handle's line but kept the controller's own turn of the hand, and the tester saw it float in the handle ("die linke hand ist am zweihänder aber nicht am griff sondern schwebt im griff. wir brauchen die vanilla hand die wirklich exakt den griff greift nur eben an der position die wir wollten"). Now:
- **Read from the animation.** While the left hand is not holding, the game's first-person two-handed animation puts the left hand on the handle. Each frame, before the hands are pinned, the left hand bone's pose is taken in the Weapon node's frame, with both palms along the weapon's axis (`vr::VanillaGripFrom`; a palm is halfway from the hand bone to its middle finger's base). It is kept only while the left palm is within 9 units of the axis (`vr::kGamePalmOnHandleUnits`) and below the right palm, and the last good one stays. The threshold is its own, not `TwoHandReachUnits`: widened to 60 for the harness, that let a frame of the draw animation with the palm 29 units off the axis pass (2026-09-30).
  - Measured in the game's files with pyffi (`_1stperson\twohandidle.kf`, 2026-09-30): the left hand bone sits 8.3 units down the axis from the Weapon node and 6.8 from it, steady through the idle. The right hand bone sits 2.1 down: the left hand directly under the right one, around the handle.
  - The attack animations (B-spline keys) were not read. In the game the pose is re-read every frame the left hand is free, and kept from the last frame it held the handle.
- **Put on the handle.** The left hand bone gets that pose against the weapon as the pinned right hand holds it this frame, moved along the axis from where the game holds it to where the grip closed (`vr::LeftHandOnHandle`).
  - It is kept between the pommel end (3 units inside it, half a hand) and the game's own place, right under the right hand.
  - Unmeasured, or a handle with no room below the game's place: the game's own place.
- **The fingers** are the animation's (`FingerPose::Animation`), the game's grip around the handle, not the controller's.
- **No jump (2026-09-30).** The tester: "es wäre cool wenn statt einem sprung der linken hand eine sanfte bewegung der hand an den griff passiert. idealerweise mit allen fingern auch die sich langsam zu einem griff formen ... ähnlich wie alyx".
  - Over `TwoHandBlendSeconds` (0.2 s) the hand moves from where its controller puts it to the handle, eased at both ends (`vr::StepTwoHandBlend`, `vr::TwoHandBlendWeight`). Position is blended straight, rotation by quaternion (`game::BlendRotation`).
  - The fingers blend the same share from their own pose (tracked curls or the grip curl) into the animation's grip (`StepHandFingers`' `towardAnimation`).
  - Letting go runs the same way back. A sheathed weapon ends it at once.
- **The player's own turn of the hand (2026-09-30).** The tester: "ziemlich geil aber noch ein wenig nauseating. denn die linke hand hat eine ausrichtung vom controller. wir zwingen aber die ingame hand an die waffe mit bestimmter position und angle. dieser ist anders als der natürlichen hand am controller ... fix die ingame hand bleibt beim gleichen angle wie die controller hand".
  - A fist round a handle can turn round the handle, and only that, without letting go of it. So the hand on the handle keeps the controller's own turn and is tilted only by the smallest turn that lays the handle it would hold along the weapon (`vr::LeftHandOnHandle` with the controller's hand rotation, `vr::RotationBetween`). The handle then lies through the fist exactly where the game's hand has it, and the animation's fingers still close round it.
  - Held exactly as the game holds it, that is the game's pose unchanged (`two_hand_test`).
  - What is still forced is the tilt: the angle between your hand and the weapon's line. With the controllers held like a real two-hander that angle is small. A hand held across the handle is tilted onto it.
- **Shaped on the way in, like Half-Life: Alyx (2026-09-30).** The tester: "wir machen die annäherung an den griff progressive wie in alyx. also je näher ich komme umso mehr geht die ingame hand schonmal in die passende handposition".
  - With its grip open, the left hand coming near the handle already takes the handle's pose and the fingers the grip's shape, more the nearer it is (`vr::PreshapeWeight`). Nothing from `TwoHandPreshapeUnits` (18, about 26 cm) from the handle's nearest point, all of it at 3 units, eased. `TwoHandPreshapeUnits=0` switches it off.
  - Its target is the nearest point of the measured handle (`vr::NearestOnHandle`), or the game's own place when the handle was not measured. Above the right hand is the blade, far from any of it: no shaping there.
  - Closing the grip goes on from where the approach had got to (`vr::HeldWeight`), not from the controller again. Opening it near the handle goes back only as far as the approach holds it.
  - The handle is measured once per model now (`game::AxialExtentOf`), not at each grip. A model that cannot be read yet is tried again about once a second. The tester's run of 2026-09-30 measured it on the first frame of the draw ("not readable") and never again, so the whole session had no handle. The harness shows the same first frame, then "measured" a moment later.

**Fixes and additions after the tester's run, 2026-09-30:**
- **Objects stuck to the left hand.** The tester: "Wenn ich mit links den 2 händer halte passiert es manchmal das objekte die ich rum haue an der linken hand kleben bleiben". The log showed the cause: the left grip on the handle also armed the grab, and the grab took what came near ("grab - left grip took 2FEC8600 within 1.00 m" while the handle was held).
  - Now the left grip belongs to the handle while it holds it, and while the open hand is near enough to be shaped more than half (`HandModeFrame::leftGripOnHandle`, `g_leftGripOnHandle`). In the hand mode it counts as open, like a grip at a holster: it neither grabs nor takes someone's hand (lead).
  - A grip that closes off the handle is refused, and then it is an ordinary grab again.
- **The grip lost now and then.** Every let go in that run was the grip reading open ("the grip opened", 22 and 35 times), so whether the controller flickered or the hand opened cannot be told from the log.
  - The grip may now read open for less than `TwoHandReleaseSeconds` (0.12 s) and close again without letting go.
  - Each such hold-on is logged, with how long it read open ("the left grip read open for N s and closed again"). That tells a flickering controller from a real release.
- **One-handers with both hands** (`TwoHandOneHanders`, default on; the tester: "ist es möglich den 2 hand auf auf einhänder zu haben?").
  - A one-hander's own animation keeps the left hand at the side, so the grip comes from the two-handed animation. The game's files hold it for when that has not been read yet this session (`vr::GameGripFromFiles`: twohandidle.kf's first key composed with pyffi, quaternions normalised). Its palm is 7.0 units below the right one, as the game showed it live every time.
  - The Weapon node hangs on the right hand the same way for both kinds (the same key in onehandidle.kf and twohandidle.kf).
  - A short handle with no room below the game's place is one place, at its pommel end: the left hand cups the pommel.
  - A grip up to a hand's width (10 units, was 6) past the pommel end still takes the handle. Two controllers sit no closer than that: the harness's left controller closed 13 units down against a longsword pommel 9.5 down.
- **The hand slides with its controller** (`TwoHandSlide`, default on; the tester: "ist es möglich diesen auch abhängig vom left conrtoller zu haben?"). While held, the hand's place on the handle follows the left controller every frame, kept on the handle. It lets go when the controller is more than 30 units from the handle, where before it let go when the controllers came 30 units further apart or closer.
  - **Only with the trigger held, as in Blade & Sorcery** (the tester, 2026-09-30: "machen wir wie bei B&S das das nur passiert wenn man auch während dem halten trigger drückt und hält. beim trigger loslassen klebt die hand dann fest"). With the left trigger held the hand slides; let go of it and the hand stays where it is (`vr::TwoHandSlides`).
  - While the handle is held, the left trigger does nothing else: no spell from that hand (`HandModeFrame::leftTriggerOnHandle`; the hand mode still reads it as `leftTriggerDown`).
  - Harness `two-hand-grip`, 2026-09-30 13:42: PASS (artifacts/hand-script/two-hand-grip/20260930-134250). "slides along the handle with the trigger held - from 12.9 to 13.4 units below the right palm" (13.4 is the handle's end). The sideways move before, without the trigger, is not shown to have left it in place; `two_hand_test` covers that.
- New settings rows (Hands): "Two hands on one-handers" and "Left hand slides on the handle".
- The log says where the game's hand was read ("the game's left hand on the two-hander read - its palm N units below the right palm") and where it was drawn ("the left hand drawn on the handle - its palm N units down the weapon from the right palm (wanted M)").

**While held - the weapon hand leads (2026-09-30):**
- The weapon stays with the weapon hand, exactly as with one hand; the left hand goes to the weapon, never the weapon to it. The tester: "die dominante hand sollte rechts sein wenn nicht linkshänder gesetzt ... sie sollte aber immer zugunsten der dominaten hand ... bleiben ... die linke hand muss dann einen sprung an den griff machen statt andersherum". The build before turned the weapon onto the line between the controllers, so taking hold swung it towards the left hand.
- The weapon hand is the game's right hand. With `[Hands] LeftHanded=1` the two controllers swap roles as a whole (`vr::AssignHandRoles`), so it is always the dominant controller, and the off hand is the one that takes the handle.
- The left hand is drawn on the handle as above, wherever the left controller is.

**Letting go:** opening the left grip for more than 0.12 s, sheathing, or the left controller more than 30 units from the handle for more than 0.12 s.

**Code:** `vr/TwoHandLogic.h` (`two_hand_test`), `game/HandGrip.h` (`finger_test`: the quaternion of a rotation and the blend), and `StepTwoHands` in `CameraHook.cpp`. `PinLeftHandOnHandle` pins the left hand after the right one, so it sits on the weapon where the right hand now holds it.

**Tested:**
- The tester, in the headset, 2026-09-30 (the game's grip, before the weapon hand led): "an sich gut das die hand sich nun um den griff schließt". The log: the game's hand read 7.0 units below the right palm, taken 7.0 to 15.9 below and drawn where wanted.
- Harness `two-hand-grip`, 2026-09-30 11:08, with the weapon hand leading and the blend: PASS (artifacts/hand-script/two-hand-grip/20260930-110821). The hand was taken 13.4 units below the right palm and drawn there. The scripted head shows no hands in the window picture, so the blend itself was not seen - only its end.
- The tester, in the headset, 2026-09-30 (the weapon hand leading, the blend): "ziemlich geil aber noch ein wenig nauseating" - the forced angle of the hand. The log: taken between 8.2 and 13.4 units below the right palm, drawn where wanted.
- Harness `two-hand-grip`, 2026-09-30 11:48, with the hand's own turn and the approach: PASS (artifacts/hand-script/two-hand-grip/20260930-114833). The open hand reached the handle's full shape at 13.4 units below the right palm before the grip closed ("already shaped 1.00"), and was drawn there. The turn and the approach are not seen in the window picture.
- The tester, in the headset, 2026-09-30 13:23 (the own turn and the approach): "jo das ging also super! sehr gut gemacht!" Found: objects stuck to the left hand, the grip lost now and then, and the handle never measured all session (all above).
- Harness 2026-09-30 13:34-13:35, with the fixes above: `two-hand-grip` PASS (artifacts/hand-script/two-hand-grip/20260930-133536) and the new `two-hand-one-hander` PASS (…/two-hand-one-hander/20260930-133443).
  - The longsword: "not readable yet", then "measured; pommel 9.5 units below the right palm". The hand was taken 6.5 below and drawn there, cupping the pommel end.
  - Neither run logged a left-grip grab while the handle was held (a reject line).
  - The slide and the flicker hold-on are covered by `two_hand_test`, not by the harness.
- The tester, 2026-09-30 14:00: "geht gut nun ... klebt nix mehr. mit trigger kan ich gleiten". Still: the grip lost now and then during or after a swing with both hands, one-handers "da passiert noch nix", and staffs working only in the right hand. What the log showed and what was done:
  - **Staffs, and any second weapon: another weapon's handle.** The handle was measured once per "Weapon" node. That node belongs to the skeleton, and every weapon hangs on it. A staff drawn after a longsword and a claymore kept one of their handles all session, so grips 14, 36 and 48 units down its shaft were refused.
    - Now the handle is measured per weapon form, once the draw is over (player action -1). During the draw the node can still carry the old model.
    - Harness `two-hand-switch` (staff, then claymore in one run): PASS (artifacts/hand-script/two-hand-switch/20260930-141437). The staff measured its pommel 84.1 units below and took a grip 25.8 down. The claymore then measured 16.4, refused the same grip ("closed off the handle - -26 units along"), and took one at 12.9. The staff alone: `two-hand-staff` PASS.
  - **The game's grip read from an attack.** Two takes gave "the game's own hand at 14.6" and "16.4": frames of an attack animation that passed the check. The game's grip is now read only while the player does nothing (action -1). The idle holds it at 7.0.
  - **Off the handle during swings.** Three lets go were "the hand left the handle", right after swings, and none of the grip lets go was a short flicker (no "read open for" line). A hand more than 30 units off the handle now has to stay off for 0.12 s, like the grip: a tracking jump of a frame or two holds on. The other 32 lets go were the grip reading open for longer than 0.12 s. The log cannot tell a hand that opened from a controller that did.
  - **One-handers.** Grips were taken (7.0 to 11.7 units down) and let go a moment later, and two were refused at 1 and 5 units down: the left controller closing right beside the right one. `minUnits` is 2 now (was 5).
  - **The weapon turned in the hand by the animations** (found on the way). `_1stperson\twohandattackleft.kf` keys the Weapon node up to 17 degrees from the idle's pose and back. The idle, the block and the one-handed idle hold it still (pyffi). In Full VR the weapon, and a left hand on its handle, turned with it during every strike and draw.
    - `HoldWeaponAtRest` now keeps the pose the Weapon node has while the player does nothing, per model, and writes it back while any action plays. It runs before the hands are pinned, for one- and two-handed weapons, not the bow.
    - The harness logged the draw turning it up to 27.7 degrees ("an animation turned the weapon ... (player action 0) - held at its rest").
    - `hand-bodies`, `holster`, `holster-two-handed` and `shield-block` still PASS with it.
- The tester, 2026-09-30 15:19: two-handed swings "ja besser". Still: a staff has "keine freie Wahl wo ich den anfassen will mit links. scheint nur einen ort zu geben", on some staffs the hand "greift ... ganz weit oben und nur dort"; on a one-hander the left hand "zum griff sich ausrichtet und dann mit offener hand im griff schwebt". What the log showed and what was done:
  - **A staff hangs 37 units further down the hand.** The left hand was put from the right palm as the game's grip file has it (-0.9 along the Weapon node). On the staff the palm is at -37.6 (measured live now), so the harness put a hand wanted 12.9 below the right palm 23.8 above it, and in the tester's run the one take on the staff drew the hand far up the shaft. The right palm is now measured with the handle (`g_twoHandRightPalm`, logged "the right palm ... along it") and each frame the hand is pinned (`LeftHandOnHandle(..., rightPalmAxial)`).
  - **A staff's shaft above the right hand was refused as a blade.** The tester's staff grips closed 24, 26 and 35 units above the right palm ("closed off the handle"). A staff's handle is now its shaft on both sides of the right hand (`HandleSpan::above`, from a fist's width past the right hand to the far end, inset). Sliding keeps the hand on its side of the right hand (`vr::SlideAxial`).
  - **A hand held the other way round** is tilted onto the handle the other way, not turned half round (`LeftHandOnHandle`): a fist holds a shaft either way up.
  - **The open hand on a one-hander.** The left fingers on the handle were the animation's; a one-hander's animation has the left hand open at the side. They are now the game's own grip from `twohandidle.kf` (`game::kHandleLeft`, pyffi, constant keys), on every weapon, and the approach blends towards it (`FingerPose::Handle`, "the left hand's fingers close round the handle").
  - Harness 2026-09-30 15:38-15:40: `two-hand-staff` PASS (artifacts/hand-script/two-hand-staff/20260930-153820): the right palm -37.6 along the staff, a take 12.9 below drawn at 12.9, takes 14.4 and 7.0 above the right palm. `two-hand-one-hander` PASS (…/20260930-153918) with the fingers line; `two-hand-grip` PASS (…/20260930-154009), the claymore's right palm at -0.9 as before. That the fingers look closed in the headset is not seen by the harness (the hands are off the harness view).

- The tester, 2026-09-30 15:53: on the staff and on a one-hander the left hand "ist nicht in einer linie vom stab zur rechten hand sondern greift iwo in den leeren raum"; the two-hander fine. What the log showed and what was done:
  - **The game's grip read from a staff.** The takes on the second staff logged "the game's own hand at 18.0", the one-hander drawn after it "at 1.5". The grip is read live from the drawn two-hander's idle; the staff counted as a two-hander, and its own animation, the left hand elsewhere, passed the check. That grip (the hand's place and turn against the handle) was then used on every weapon after it. It is now read from blade and blunt two-handers only (`IsStaffWeaponType`).
  - **The handle's line.** The left hand was put on the Weapon node's axis. A sword's handle is modelled on it; a staff's need not be. The line is now moved across to where the model's vertices lie within 4 units of the right palm along the axis (`vr::ShaftOffset`, `AxialExtentOf`'s band), and the hand arrived logs how far both palms are off that line.
  - Harness 2026-09-30 15:56-16:01: `two-hand-staff` PASS twice (…/20260930-160153): the Staff of Apotheosis's shaft 0.5 and -0.9 off the axis (26 vertices); a take 25.8 below with the left palm 3.8 off the line, the right 4.3. `two-hand-one-hander` PASS (sword 0.0 0.0 off, palms 3.8 and 3.3), `two-hand-grip` PASS (as before). `two-hand-switch` FAIL twice: the claymore's console equip at a mark did not take (the staff icon stays in the HUD at "claymore"; a SteamVR window was over the game), so no claymore was drawn - the runner, not the two hands.
  - Not reproduced in the harness: the tester's staffs (pommel 44 to 63 below, one with the right palm at -26) and the grip read at 18.0. That the fix puts the hand on those staffs is for the headset.

- The tester, 2026-09-30 16:23: "jo nun viel besser". The staff "ungefähr in einer linie noch etwas versetzt aber schon akzeptabel", the one-hander "passt nun"; wanted: "sobald man das schwert mit links hält gerne noch stärker locken an das schwert sodass beim schwingen nicht der griff verloren wird". What the log showed and what was done:
  - **Locked on the handle.** Both of that run's lets go by distance ("the hand left the handle") came right after a swing. Held, the hand now stays on the handle however far its controller swings away; only the grip opening (for 0.12 s) lets go. `TwoHandSlackUnits` (new, default 0 = locked) gives the old release by distance back.
  - **The staff a little off.** The tester's staff measured "the shaft there 0.0 0.0 off its axis (0 vertices)": no vertex within 4 units of the right palm along a long plain shaft, so the node's axis was kept. For a staff the band now widens to 20 units when the narrow one has too few vertices (`kShaftWideBandUnits`). Not seen on that staff yet: the harness staff has 26 vertices in the narrow band.

### 4.12 Rudeness: the middle finger, the slap, and talking past the things (built 2026-10-07)

The tester's asks of 2026-10-07, all in one round:

- **NPC before items.** "npc vor objekten, damit man immer in dialog gehen
  kann auch wenn objekte eig näher an der hand wären". An NPC under the
  pick hand's laser (`game::ActorUnderRay`, within 3 m and 8 degrees) takes
  the pick from the items (`game::NpcTakesPick`, pick_hold_test): the pick
  runs along the laser and Activate talks to them. Only a touched item still
  wins - a hand on a thing is not pointing past it. Logged once: "Pick: an
  NPC under the laser takes it from the items".
- **The middle finger** (`game/Insult.h`, insult_test; `[Hands]
  MiddleFinger=1`, `MiddleFingerDisposition=10`, both in the menu). From the
  controller's finger curls: the middle finger out (curl 0.35 or less), the
  index, ring and little fingers curled (0.6 or more), the thumb free. Held
  at an NPC under that hand's laser (4 m, 15 degrees) for 0.4 s, their
  disposition drops by the amount, once per gesture; the same NPC not again
  within 8 s. Logged "Insult: the right hand's middle finger at <ref>".
  **Without pointing (the same day, 8e12223):** "mittelfinger muss aber
  auch gehen ohne dass ich mit dem pointer auf npcs zeigen muss" - with no
  NPC under the laser the gesture goes to whoever is ahead of the head
  within 60 degrees, else to the nearest living NPC within 3 m. The tester:
  "mittelfinger nun perfekt" (2026-10-07). The default loss is 30 now
  (`MiddleFingerDisposition=30`).
- **The slap** is the shove (`docs/combat-comfort-spec.md`, 4.9's
  neighbour `game/Shove.h`): an open hand driven fast into someone, weapons
  away. Light (1.5 m/s): they stagger and are pushed, their disposition
  drops, no crime. Hard (3.2 m/s): knocked down, more disposition, and it
  counts as a hit (`ShoveCountsAsHit=1`: friends forgive a few, others call
  the guards). New: a light shove landed in the face - 35 cm or more above
  the body's middle (`SlapInTheFace`) - costs `[Hands] SlapDisposition`
  (10) instead of the light shove's 5 (shove_test). That is the tester's
  "ins gesicht slappen ... crime default off; mit viel wucht haut es den npc
  um, crime default an, mehr dispo verlust".
  **Its sound and the cheek (the same day).** A slap in the face plays
  OBVR's own slap, `assets/sounds/slap.wav` (one slap cut from a CC0
  recording, see the README there), shipped as `OBVR_Sounds/slap.wav` next
  to the DLL and played through winmm (`game::PlayPluginWave`). With Put it
  in its Place - Enhanced Grabbing active (its ESP in Data and on the plugin
  list, `PutItInItsPlaceLoaded`) a coin decides each slap between OBVR's
  and the mod's own noise, and the slapped one grabs their cheek the way the
  mod's slapper script does it: its idle marker token, `pickIdle`, the token
  off again, run as them through xOBSE's console interface
  (`RequestConsoleLineAs`). Without the mod the game's own gasp
  (`NPCHumanGaspMale`) and no idle: the mod's assets are not OBVR's to ship.
  `SlapSoundFor`, `SlapLines` (shove_test). Not seen in the headset.
  **The tester's round of it (the same day):** the sound "zu leise" and to
  be "mehr comic haft" like the mod's - OBVR's slap is now the CC0 slap
  layered with a CC0 whip crack (BigSoundBank 2949), at full scale; the
  mod's lines "hat nicht gestartet": the lines by editor id answered false
  and did nothing, so the mod's forms go by form id with its load index in
  the top byte (`PutItInItsPlaceIndex`: the index under which its slap
  noise and its slapped token are found in the game's form table;
  `SlapLines`, `SlapFormLine`). The tester's log of that build: `pickIdle`
  answered 1, every line with the mod's form id (`addItemNS 0B005335 1`,
  `playSound3D 0B005339`) answered 0 - the console takes the line, not the
  mod's forms by id. Why is open (the same line typed in the console is the
  normal way); nothing of the mod's ran.
  **The mod's own way in (8e12223, then fixed the same day).** What its
  slap actually is, read from its scripts (`zzPiiiPGrabQS`,
  `zzPiiiPzFunctSlapperInit`, `zzPiiiPzFunctSlapperReactionHandler`,
  extracted from the ESP; its readme: "NPCs can be slapped by tapping the
  grab key when pointing the crosshair at their face"): on the grab
  control's down (xOBSE control 28) it takes the crosshair's reference; a
  living NPC starts a count of the frames the control stays down - 12 or
  more is its pickpocket ("Grabby"), let go within 7 is its "Tap-Slap". The
  slap then wants neither side in combat, the player facing the NPC within
  25 degrees and the NPC facing the player within 18 ("I can't slap %po
  from this side - I need to face %po"), the NPC not seated, the two of a
  height (scale within 0.1, origins within 12 units), the origins within 51
  units ("Damnation ..., %ps's out of reach") and the crosshair's spot on
  the head (its `LocationGrabber`: the player's pitch under about 9 degrees
  down at that range). Then both are restrained, the NPC is moved 50 units
  before the player, both play idles (the player's `slapper.kf`, the NPC's
  `slapped.kf` - the hand to the cheek - with its slap noise), the NPC may
  dodge or block by speed and skill, and its handler takes half of their
  disposition, has them curse (over disposition 40), slap back (65 %) or
  challenge the player to a duel (First Blood or To the Death, by level and
  skill). So with the mod loaded a slap in the face is a grab tap with the
  pick on them from the head (`SlapByModsGrabTap`, `SlapGrabTapPressed`:
  one frame of the pick there first, then the grab down for 3), and nothing
  of OBVR's own - no stagger, push, fatigue or disposition
  (`SlapLeftToMod`; its positioner wants them where they stand, its handler
  costs them their liking). Logged "Shove: <ref> slapped in the face ...
  left to Put it in its Place: a grab tap". In 8e12223 the tap never
  reached the game: the grab key was set before the grab reach
  (`StepGrabReach`) decided the same key and overwrote it - the tester's
  "put in place script kam nicht", with no sound either, since OBVR's stays
  out of the mod's way. Fixed: the tap is OR-ed in after the reach. Not seen
  in the headset. What may still stop it there: the mod's 51 units between
  the origins (73 cm - a hand at a face from an arm's length may stand the
  body further off), and the NPC having to face the player; both are the
  mod's own checks and show as its messages. The tester's round of 86225fa:
  seven taps logged, nothing visible of the mod's. Each tap frame now logs
  the key's state and whom the crosshair has ("Shove: the grab tap, n
  frame(s) left - the grab down this frame, the key down before 1, the
  crosshair on <ref> (the slapped one <ref>), the player in combat n") for
  the mod's side.
  **The tester's round of 0987362 (the same day):** four taps logged, the
  crosshair on the slapped one from the tap's second pressed frame, "the key
  down before 0" on every frame - which was the log's own fault: it asked
  for the Z key while the scan code sent (0x2C) is the Y key on the
  tester's German layout (`keybd_event` with KEYEVENTF_SCANCODE takes
  the layout's key; the game binds the scan code, Grab=002CFFFF in its
  INI). Still nothing of the mod's. So the log now reads the mod's own
  state from its quest scripts' variables (`ReadModQuestVar`,
  `ModQuestActive`; xOBSE's TESQuest +0x58 ScriptEventList, m_vars at
  +0x0C; the quests' and variables' ids from its ESP) for 24 frames from
  each tap: its grab quest running or not, sNPCGrab (1 on the down-edge
  with an NPC under the crosshair, counted up while held, 0 once its branch
  ran), sIsGrabbing, rGrabbedItem, sEnabled, sSlapper - and the key by the
  layout. What the next log says decides whether the mod ever sees the tap.
  **Answered by that log (the same day):** the key went down (the layout's
  Y, three frames), the crosshair was on the slapped one from the tap's
  second pressed frame, the mod's grab quest ran with sEnabled and sSlapper
  1 - and sNPCGrab stayed 0 while rGrabbedItem went to 0: the mod took the
  grab's down-edge one game frame before the crosshair reached the NPC,
  found nothing under it, and started no count. So the tap aims for three
  frames before the grab goes down (`kSlapGrabAimFrames` 3, the press 3,
  six in all, within the mod's seven). Not seen in the headset. The hard
  shove on the same NPC knocked them down: "stärker haute den npc um lol
  geil".
- **Yielding by gesture** (`vr/Yield.h`, yield_test; the tester: "waffe
  einstecken ... mit offenen händen ... leicht von aussen nach innen wippen
  ... zählt das als ein yield"). The weapon away, both hands open (index
  curl under 0.5), someone in combat within 6 m and 30 degrees of the
  head's forward: both hands' sideways positions are watched, and four
  direction reversals after strokes of 5 cm or more within 2.5 s - two
  out-and-in cycles - are the yield. Then block is held for 30 frames and
  activate pressed from the 10th to the 16th of them (8 frames with
  activate down at once fired in the log on 2026-10-07 and the NPC fought
  on), and the pick runs from the head at that NPC: vanilla's yield (block
  and activate facing the attacker), which the NPC may still refuse. Not
  again within 3 s. Logged "Yield: the open hands rocked at someone in
  combat". The palms' facing is not checked - open hands rocking at an
  enemy with the weapon away is gesture enough.
  **Open (2026-10-07):** the tester's second round had no yield line at
  all - the gesture never counted, and the log did not say why. Now the
  rocking is watched on its own as well (`YieldBlockedBy`, yield_test):
  when it completes while the gesture is not allowed, "Yield: the hands
  rocked, but no yield - <reasons> (hand curls r/l; under the head: <ref>, in
  combat n)" names what stood in the way. The tester's round of 86225fa
  gave 24 of those and no yield: "no one in combat ahead of the head" on
  every one, and the index curl 0.6 to 1.0 with the hands held open - the
  index rests on the trigger - so a hand is open by its middle, ring and
  little fingers now (`YieldHandCurl`). The tester's "yield mit der geste
  scheint zu klappen" that round was not OBVR's yield: none fired; the round of 212fa21: "yield klappte einmal nicht, dann klappte es sogar mit ingame succces" - the miss had the hands at curls 0.54 to 0.64, so a hand is open under 0.7 now (a fist reads 0.9 and more); the round after (0987362) fired three times, "the player's action -1" (the action unreadable), the crosshair on them twice, and the NPC refused - the tester: "yield klappte paarmal, wurde aber vom npc rejected, was ja ok ist"; and when activate goes down, "Yield: activate goes down after 10
  frames of block - the player's action <n>, the crosshair on <ref>" shows
  whether the engine took the block and whom the pick had. A thing to
  settle with that line: vanilla's block is "with weapon or shield" (UESP
  Oblivion:Controls), and the gesture wants the weapon away - if the engine
  takes no block with the weapons sheathed, the key route cannot yield
  this way, and the yield would have to be called in the engine directly
  (the activate-while-blocking branch; not located yet). The button route
  of 2026-09-29 (raised hand and A) yielded with the weapon drawn.
  **Hardened (the tester, 2026-10-12: "teilweise kann es noch passieren
  dass ich ein yield event bekomme obwohl ich nur waffen oder hände
  schwinge. die mit offenen handflächen zum gegner (egal ob mit oder ohne
  waffe oder schild) und beide hände leicht nach rechts und links wippen
  für ein paar sekunden - geste, muss etwas mehr gehärtet werden damit es
  nicht einfach so im combat passiert").** The first version counted
  sideways reversals alone - of either hand, at any speed, in any pose -
  and the tester's logs of 2026-10-11 show the rocking "complete" twenty
  times a session from ordinary hand movement, held back only by "no one
  in combat ahead" or the weapon in hand. Now (`vr/Yield.h`, yield_test):
  - the weapon in hand or away is no longer a gate. The engine's yield is
    block and activate, and its block needs a weapon or the fists up: with
    nothing readied, activate on the attacker opened their pockets (the
    harness, 2026-10-12: "Container (0x3F0)" on the bandit right after
    "activate goes down ... the player's action -1" - which answers the
    open question above: the key route cannot yield with the weapons
    sheathed). So with the weapons away the fists are raised first (the
    ready-weapon click, followed until the game shows them up, `YieldDrive`
    in CameraHook.cpp), the block and activate follow, and the fists raised
    for it are lowered again after ("Yield: the fists raised first ...",
    "the fists are up after n s", "done - the fists raised for it are
    lowered again"). The pick's target follows the attacker while the
    block is held (one walking on in those 20 frames put the crosshair on
    nobody, harness run 4). The tester's earlier "yield klappte paarmal,
    wurde aber vom npc rejected" with the weapon sheathed was, by this,
    the pocket menu or the talk refusal, not a yield - unverified;
  - each hand has to be tracked and open (as before), held up before the
    eyes (no lower than 50 cm under them, ahead of them) with its fingers
    up (the pinned hand bone's knuckle direction at least 12 degrees above
    level - the palms out), not swinging (the hand mode's swing, and for a
    second after it), and slower than 0.9 m/s over the last 0.1 s;
  - a stroke longer than 30 cm is a sweep, not a rock; a reversal within
    0.12 s of the last is a tremor's and one after more than 1.2 s a
    drift's, neither counted;
  - four reversals within 3 s, at least two from each hand and at least a
    second from the first to the last, are the yield; a gesture complete
    within the 3 s cooldown is dropped, not kept to fire the moment the
    cooldown ends (the unit test found it firing with the hands at rest).
  Any gate failing resets the count. The log's "the hands rocked, but no
  yield - <reasons>" now names these (too fast, too low, not ahead,
  fingers not up, swinging, a stroke too long, one hand alone, over in
  under a second), with the curls, the knuckles' rise and the hands'
  height under the eyes; a hand script's mark logs the count and the
  last reset. Harness `yield.txt`: a bandit attacking an untouchable
  player, the gesture with the hands empty (the yield), fast sideways
  swings of both open hands (no yield, "too fast"), the sword drawn and
  the gesture again (the yield). The pose numbers (50 cm, 12 degrees,
  0.9 m/s) are this round's first guess, to be set from the headset.
  **The palm, not the fingers (the tester, 2026-10-12: "yield geht nun gar
  nicht mehr wenn ich es als geste mache").** His log: all twenty "rocked,
  but no yield" lines came before his first fight (the log budget spent,
  the fights after logged nothing - neither a refusal nor a yield), and of
  the thirteen rockings with both hands open and high enough, twelve failed
  the fingers-up gate on a hand (the knuckles' share up 0.12, 0.09, 0.11,
  -0.05, -0.16 ...; 0.2 needed): how a hand is held open round an Index
  controller does not lift the bone's knuckles. What happened in the fights
  is not in the log. Now:
  - the gate is the palm turned to the front, the way he describes the
    gesture: each palm - the controller's side the fingers close over, its
    -x on the right hand and +x on the left, as the hand HUD and the item
    pick read it - at least half along the head's forward (within 60
    degrees of it; `vr::YieldPalmAhead`, `kYieldPalmAhead`). A fist's
    knuckles, a blade's grip, a shield's strap and a slap's sideways palm
    face elsewhere. The log names it "the right palm not to the front" and
    gives "palms to the front r/l";
  - the log's budgets apart: "rocked, but no yield" 40 lines while
    fighting (the player in combat, someone in combat before the head, or
    the ring counting fighters), 4 outside a fight; the yields and their
    block and activate their own 40.
  - Harness `yield.txt` with the hands turned palms forward (right rot 90 0
    90, left rot 90 0 -90): PASS 2026-10-12 - the hands empty: "palms to the
    front 1.00/1.00", the fists raised, block, "activate goes down ... the
    player's action 6, the crosshair on" the bandit; fast swings: "the right
    hand swinging, the left hand swinging"; the sword drawn: the yield again.
  **Open bug (the tester, 2026-10-14 night): "yield gingen gar nicht mit der
  geste."** His session of 21:39 to 21:49 (Windows, the block reach build):
  44 "the hands rocked, but no yield" lines and no yield. What stood in the
  way, counted over the 44: the left palm not to the front 44 (its share
  -0.80 to 0.27, never near the 0.5 asked), the right hand closed 37 (curl
  1.00 - the longsword in that hand, the fingers round the grip), the right
  palm not to the front 35, too fast 17, swinging 16, the left hand too low
  12, the left hand closed 11, the right hand too low 9, no one in combat
  ahead 8. The one line with every other gate open (in combat, the right
  hand open at 0.44 and its palm 0.63 to the front, both hands 0.37 and
  0.15 m under the eyes, nothing swinging) failed on the left palm alone, at
  -0.12; where the right palm read 0.77 to 0.89 the left read -0.80, -0.48,
  -0.32 and 0.26. Two things to settle, nothing built:
  - *The left palm's side as read.* `vr::YieldPalmAhead` takes the
    controller's x axis from the hand's rotation relative to the head
    (`HandMode.cpp`, the same conjugate-and-convert for both hands), +x on
    the left, as the hand HUD's `PalmNormal` does on the OpenVR pose - the
    sides agree in the code, and the harness cannot tell them apart (its
    left roll of -90 was chosen to satisfy the code, "palms to the front
    1.00/1.00"). What a real left hand reads when he turns its palm to an
    enemy is unmeasured: a debug trace of both palms' shares every half
    second while both hands are up and open, done once on purpose, would
    settle whether the side or his pose is the cause.
  - *The weapon hand counts as closed.* The gesture allows a weapon in hand
    but still wants that hand open, and a hand holding a sword keeps its
    fingers round the grip (1.00 in 37 of 44). The HUD's look already treats
    the weapon hand as open (`MeleeInHand`, above); the yield should do the
    same, or leave the weapon hand's curl out of the gate.
  **Built (2026-10-16, the tester: "wir machen nun: Yield-Geste repariert").**
  - *The side read is not the fault - settled from his own INI.* The fit of
    his hands (`[Hands] LeftHandRoll=157.6445`, `LeftHandPitch=71.0317`,
    `LeftHandYaw=65.8923`; the right -10.2, 53.7, 86.2 - written by adjusting
    the hands on his controllers, `FitHandToPose`) is the rotation from the
    bone's axes to the controller's. The Bip01 hand bone's palm is its +y:
    in `skeleton.nif` the Weapon node hangs 1.37 units along +y of the right
    hand and the Torch node 1.37 along +y of the left, and in
    `handtohandidle.kf` (the fists) every fingertip moves to +y of its hand
    (the index 6.1 units back along the fingers and 4.1 to +y, on either
    side; read with pyffi, `tools/palm-axes.py`). His
    calibrations turn that +y to the controller's (0.99 -0.05 0.12) on the
    left and (-0.99 -0.08 -0.10) on the right: +x and -x, the sides
    `vr::YieldPalmAhead` reads, within 8 degrees. So the -0.80 to 0.27 his
    left palm read were the pose of his controller - the hand itself, or the
    controller turned on its strap in a hand holding nothing - which the
    code cannot tell apart; the gripped sword hand read true (0.52 to 0.69).
  - *The gates now:* a hand holding a drawn weapon
    (`YieldHandInput::holdsWeapon` - a blade, blunt weapon or staff in the
    weapon hand, the bow in the bow hand, from the equipped weapon's type
    and `ReadPlayerWeaponState`) is not asked to open, and it is the hand
    whose palm is asked to the front (its controller lies in the palm; a
    guard's palm faces sideways). An open hand is shown by its open fingers
    alone; its palm's share is read for the log, not gated. The gripping
    hand's cone is 73 degrees (`kYieldPalmAhead` 0.3, the first guess 0.5):
    his session of 2026-10-16 evening, on the build before this one, read
    the same way as the night's - 37 rockings, no yield, the left palm never
    past 0.38, the sword hand closed 31 times - and over both sessions his
    sword hand's palm read 0.31 to 0.46 in a third of the attempt-like
    rockings (the left hand open and high, in combat) and 0.62 to 0.96 in
    the rest; what a guard's palm reads is unmeasured. Either hand's
    palm sign follows the physical controller whatever role it plays
    (`right != leftHanded` - before this a left-handed player's weapon hand
    was read with the right's sign). yield_test: the gripped weapon hand
    with its palm to the front yields, to the side or the face it does not
    (named), the open hand's palm any way yields, the bow hand likewise, both
    gripping both asked, the margins. README and the controls card say the
    gesture as it is: both hands up and open, palms to the foe, rocked
    gently left and right.
  - *For the headset's numbers:* `Yield: the pose - palms to the front r/l,
    the fingers' share up r/l, under the eyes, ahead, curls; the right hand
    gripping a weapon / open ...` twice a second while both hands are shown
    and up before someone in combat, 60 lines a session. The fingers' share
    is the pinned hand bone's x in the world (`ReadHandBoneWorld`). With
    these the open hand's reading is settled next session: a left palm that
    reads to the front when he holds it so says the controller follows the
    hand, and the open hand's palm could be asked again; one that does not
    says it cannot be.
  - Harness `yield.txt` regenerated (`tools/gen-yield-script.py`)
    with two phases more: the hands empty and both open palms turned
    sideways (rot 90 0 0) still yield; the sword in hand with its palm turned
    sideways does not, "the right palm not to the front" at the mark; three
    yields counted.
  **2026-11-11 (the tester: "machen wir das yield nun fertig ... hände öffnen
  zum gegner strecken und hin und her wippen wie als würde man 'nein nein
  nein' gestikulieren. das geht ohne waffen und mit waffen auch"):**
  - *His sessions read (Windows, OBVR-logs 2026-11-03 to 2026-11-10):* 331
    "rocked, but no yield" lines, no yield fired after 2026-11-03 (the five
    before were the unarmed guard of that morning, 51234e0). The gates named:
    the right palm 251 times, the left palm 248, **the left hand closed 101**,
    the left low 90, no one ahead 88, the right low 66, swinging/fast 160.
    54 were held back by the palms alone, both hands open, the palms reading
    -0.73 to 0.62 - the same range as the guard's yields (0.0 to 0.37), so
    the logs cannot tell an attempt from a guard by the palm, and none of the
    331 is known to be an attempt (no session was marked as one).
  - *The shield and the torch (built):* the other hand round a shield's
    strap or a torch read closed (curl 1.00) and the gesture could never
    count "mit waffen" in the usual sword-and-board or sword-and-torch
    hold. `vr::YieldHandHolds`: the weapon hand grips a drawn melee weapon,
    the other hand the drawn bow, a shield up (equipped and the weapon drawn
    - on the back otherwise) or a torch; such a hand is not asked to open
    and its palm is asked to the front like the sword hand's. The other hand
    round a two-hander's handle is not let through - a two-hander held in
    both hands and rocked is a guard. yield_test: the rule's every flow, a
    sword and a shield yield, the same with the shield hand counted closed
    (the old rule) does not, a torch yields, a two-hander in both hands does
    not, a block series with swings between does not.
  - *Unchanged and why:* the palm cone (0.3 for every hand - the guard's
    evidence), the speed (0.9 m/s; never the only gate in his 331 lines),
    the rock's size and rhythm.
  - *Harness `yield-gear.txt`* (`tools/gen-yield-gear-script.py`): the
    hands stretched forward at chest height with the palms to the front,
    rocked together 6 cm either way four times (0.24 m/s): (a) empty, (b)
    the longsword drawn, (c) the shield added (the left hand closed round
    its strap), (d) a block-and-swing series - three yields counted, eye
    pictures at every mark ([Debug] EyeDump: up, rocked right, rocked left,
    the yield).
  - *Harness, 2026-11-11 (DLL 53b34ca4, Linux headless):* `yield-gear`
    PASS - three yields (empty, sword, sword and shield with the shield hand
    at curl 1.00), none in the block-and-swing series; `yield` PASS.
  - **The wave, not the rock (2026-11-11, later the same day).** The tester
    corrected the gesture: "nicht wippen, sondern winken" - hands up and
    open, palms to the foe, the hands tilting like a wiper, a "no-no" wave;
    then "die hand bewegt sich mindestens 2 cm hin und her, mehr ist ok".
    *Decision:* one signal, the fingertip's sideways place - the hand's
    place plus `kYieldFingertipMetres` (0.12 m, a guess from a hand length of
    18-19 cm) along the fingers (what the controller points along - its OpenVR -z, the game matrix's second column - `YieldHandFingers`).
    A wiper's tilt moves the fingertip by the tilt's sine times that length
    (18 degrees: 3.7 cm) while the controller's centre, near the wrist's
    pivot, moves under a centimetre; a hand moved sideways moves it as much.
    So the tilt alone, the move alone and both together count, and a wave
    that does both counts once, by the sum - no second detector whose
    thresholds would have to agree with the first. *Why not the tilt alone:*
    the tester's 2 cm is a distance, and a tilt angle would need its own
    threshold for the same thing; *why not the hand's place alone:* a wiper
    barely moves it. Back and forth by at least 2 cm (`kYieldStrokeMinMetres`,
    was 4 cm); no upper limit (the 30 cm sweep reset is gone, "mehr ist ok")
    - a swing or a hand faster than 0.9 m/s is still none. The pace: a
    reversal sooner than 0.167 s is a tremor's (over about 3 Hz, was 0.12 s),
    a stroke longer than 1.0 s a drift's (under about 0.5 Hz, was 1.2 s) -
    both first guesses. Unchanged: both hands up before the eyes, palms to
    the front (0.3), the allowed items, no two-hander, 4 reversals, 2 each,
    over a second. yield_test: the tilt alone (18 degrees at 2 Hz) yields, 3
    degrees does not, over 3 Hz and under 0.5 Hz do not, one hand does not,
    a 1.1 cm move with a 6-degree tilt yields by the sum, 2.5 cm of move
    yields, 1.5 cm does not, 35 cm strokes yield, the fingers' axes.
    Harness `yield-gear.txt` now waves (the controllers tilted 18 degrees
    either way about the axis to the front, the hands still); the rocking
    pictures of the first run are kept as `contact-sheet-rock.png`.
  - **The drawn palm beside the controller's palm** at every mark: "palms to
    the front r/l (drawn r/l)" - the hand bone's +y along the head's forward.
  - **The drawn palm agrees (measured 2026-11-11, yield-gear on the wave
    build, DLL 1ddcdfc1, Linux).** At every mark of the gesture the
    controllers read the palms 1.00/1.00 to the front and the drawn hand
    bones 0.99/0.99 (their +y along the head's forward); before the hands
    are raised both read about 0 (drawn 0.03/-0.13). The eye pictures show
    the backs of the hands, palms away from the eye - to the bandit. The
    first run's "palms up and inward" was a misreading of the pictures. The
    fit is the Linux live INI's; Windows' own fit is not measured.
  - *The fingers' axis measured:* the first wave build read the controller's
    third column (its top) as the fingers - 1.00 outward at the pose, and the
    wave moved only its up share; the second column is the pointing axis
    (`YieldHandFingers`, corrected before the run that passed): fingers up
    1.00, tilted 0.31 outward either way by the 18-degree wave.
  - *Harness on the wave build:* `yield-gear` PASS (three yields - empty,
    sword, sword and shield; none in the block-and-swing series), `yield`
    PASS (the old 8 cm rocking still counts - at least 2 cm). **Open:** a
    fourth yield came 2 s after the script's end, the hands held still in
    the pose (sword and shield up, palms to the front) while the bandit
    attacked - something moved a hand relative to the head by 2 cm or more,
    back and forth at a wave's pace (unknown what: the player rocked by the
    blows, or the head turning to face the bandit). With 2 cm a hit taken
    in the yield's pose may yield; the counted runs stop at the script's end
    and did not see it.
  - **Fixed the same day ("go yield A"): the hands in the body's frame**
    (`vr/YieldBody.h`, `YieldHandInBody`). *Cause, derived and reproduced in
    yield_test:* the hands were read relative to the eyes in the head's axes,
    and the eyes swing about the neck as the head turns (kEyesFromNeck): a
    head following a circling bandit 5 degrees to and fro moved still hands
    about 4 cm sideways relative to the eyes - a wave. Now each hand is read
    against `vr::BodyFrame` (the torso's heading by game::StepTorsoYaw, the
    holster places' frame since e11c200): its place for the gates relative
    to the upright eyes, its fingers in the body's axes, and the wave's
    fingertip sideways along the body's right **anchored in the room** (no
    origin taken off), so a head that turns or jolts while the hands stand
    still moves nothing the wave counts. The palm stays asked against the
    gaze: it is shown to the one looked at, whom the enemy-ahead check finds
    along the gaze too; the body faces where the player stands, not always
    where he looks. yield_test: the head turning 30 degrees either way at
    1 Hz, the hands still - no yield; the head following 5 degrees read the
    old way - a yield (the cause), read against the body - none; the head
    jolting 3 cm and 8 degrees at 2 Hz - none; a real wave with the head
    still - the yield; the same wave while the head turns 20 degrees to and
    fro - still the yield; no body frame - the head reading stays.
    Harness: `yield-gear` holds the head's yaw from the swings on (`head
    face 0` - the script's hands follow the head's heading, a real hand does
    not) and adds 5 s of the pose held still after them, counted (still 3
    yields); `yield-hold-hits` holds sword and shield up, palms to the front,
    still for 12 s while the bandit attacks - no yield expected. A scripted
    head turn with world-still hands cannot be played (the script's hands
    follow the head's heading); the unit tests carry that case.
  - *Harness on the body-frame build (2026-11-11 evening, DLL 0b9c90fc,
    Linux):* `yield-gear` PASS (three yields, none in the swings or the 5 s
    held after them), `yield-hold-hits` PASS (sword and shield held still
    12 s under the bandit's blows, no yield). Both needed the script's head
    to stop following the bandit (`head face 0` after facing it once, and a
    re-face with the palms turned away before each pose): the script's hands
    follow the head's heading, so a following head carried still hands round
    it in the room - in the body's frame that is a real move, and it yielded
    (7 yields instead of 3 in the first run). **Open:** the old `yield.txt`
    (8 cm rocked by moving the hands) yields with the hands empty but not
    with the sword in hand - at the mark "reversals 2 (right 1, left 1)",
    the rest of the count reset; cause not found (not the palms at that
    mark, not the draw: the sword is drawn). Its generator
    `tools/gen-yield-script.py` is older than the script (hand edits of
    2026-11-03), so the script was edited, not regenerated.
  - *The pose line* gives, beside the controller's palm, the drawn one, and
    beside the drawn fingers the controllers' pointing in the body's frame
    (outward, ahead, up) - for the next headset session: the tester's of
    2026-11-11 (OBVR-13-50.log) read the drawn fingers -0.5 to -0.9 up with
    the hands 0.6 to 0.78 m out, palms -0.75 to 0.69 - reaching and fighting
    poses, no attempt identifiable, and the drawn fingers say nothing of the
    controllers' axis (55 to 70 degrees apart in the harness).
  - **Open: an attempt in the headset.** Whether his gesture reads the palms
    to the front is still unmeasured - the next session should rock once on
    purpose and say so, the "Yield: the pose" lines then are the attempt's.
- **The trigger never attacks with a melee weapon or the fists in hand**
  (the tester: "powerattacks mit trigger verbieten nun für alle waffen und
  ohne waffen"): `HandFrameInput::meleeInHand`, set whether or not the hits
  by motion are on (hand_mode_test). The bow keeps its trigger draw for the
  vanilla way; by hand its draw sets the attack itself.
- **The hand HUD with a weapon drawn** (the tester: "wenn waffe gezogen
  sehe ich das hud nicht mehr an der rechten hand"): the look at a hand
  wanted it open, and a hand gripping a drawn weapon is not; the weapon
  hand now counts as open for the look (`MeleeInHand`). And the first look
  at a hand stuttered: SteamVR makes an overlay's shared texture on its
  first SetOverlayTexture (~100 ms), so every hand HUD overlay is handed the
  atlas once, hidden, on the first submit after a load
  (`HandHudLayer::m_warmed`).
- **Open bug (2026-10-12): the take needs a firm grip.** The tester: "bisher
  braucht es ein festes grip bis die sich an der waffe einklinkt. das soll
  auch mit weniger druck möglich sein sodass man nicht "press" machen muss
  sondern einfach nur druck." The take is the grip's click, and on the Index
  the shipped binding clicks at a force of 0.3 (assets/input/knuckles.json,
  `click_activate_threshold`); the force itself is not read on the action
  path. Wanted: a force action with OBVR's own, lower threshold for the take -
  docs/free-weapons-spec.md section 4.1, with the rest of the tester's
  free-weapons wishes of that day (the weapon hand unlocked, world weapons
  equipped by their handle, half-swording) in section 4.
### 4.11 The bow by hand, as in Blade & Sorcery (built 2026-09-30)

The tester: "Pfeil und Bogen wie in blade and sorcery. Linke hand hat ja bereits den Bogen. Jetzt muss rechte noch auf rechter schulter den Pfeil bekommen und an den bogen führen. Beim loslassen Schuss. Zielen im groben mit links mit dem bogen, im feinen mit rechts dem Pfeil. Crosshair muss voll sichtbar sein wenn Optionen dafür an ist und man zielt damit."

**The shot, step by step** (`vr::StepArchery`, `vr/Archery.h`, `archery_test`; reworked 2026-09-30 evening after the tester's second round, see below):
1. **Take:** with the bow drawn (the bow hand already holds it, 4.2), the weapon hand's **trigger** pulled at the quiver takes an arrow (`ArrowWithGrip=1`, settings row "Arrow with grip": the grip instead). The quiver is over that hand's shoulder, behind it: `QuiverX/Forward/Up` (0.15, -0.12, -0.10 m from the eyes), `QuiverRadius` 0.20 m, mirrored with `LeftHanded`. **With no arrows left** nothing is taken - no sound, nothing to draw (the tester, 2026-10-01: "wenn ich keine pfeile mehr habe, dann kann ich auch keinen mehr graben und den bogen nicht spannen. also keinen sound beim grab"): the quiver has to hold an "Arrow:0" (`game::QuiverHasArrows`, `HandModeFrame::haveArrows`; the engine takes the quiver away with the last arrow, a harness run with none equipped found none). The game's ITMAmmoUp (0008B095) sounds at the take, ITMAmmoDown (0008B096) at the put-back (the tester, 2026-10-01, asked for a sound at the take; vanilla's draw has only WPNBowDraw and bowShoot).
   - A button already down when the bow comes out takes nothing.
   - From then on that button is the arrow's: it neither grabs nor attacks.
2. **Nock:** the arrow brought **from behind** within `NockMetres` (0.12 m) of **where the string rests** - `BowStringMetres` (0.15 m) behind the bow hand along the bow (`vr::NockPlace`; without the bow's axis, the bow hand) - is on the string. **Led there:** from `BowGuideMetres` (0.35 m) off that place the arrow in the hand and the hand are pulled towards the string, the more the nearer - with the square of the way come, so far off it is barely felt and near it pulls hard - all the way at the nock's reach (`vr::NockGuide`), and on the string the rest of the way; the arrow turns from where the fist points it onto the bow's line by the same share, not at the first pull (`vr::ArrowEasedOntoString`; the tester, 2026-10-01, of the even lead that turned it at once: "der pfeil am bogen spannt sich nun viel zu früh auf. dachte da eher an man nähert sich dem punkt und je näher man kommt umso mehr wird man geführt"); the distances are settings rows ("Bow: nock reach", "Bow: lead from" and the others under Hands); the pull follows at 5 a second (`vr::StepNockPull`), so neither the nock nor an ease or an arrow taken off jumps (the tester, 2026-10-01: "je näher ich zum anlege bereich komme je mehr gleitet die hand schonmal in diese richtung sodass ich geführt werde. das muss auch schon viel früher passieren als jetzt"). Before: the reach measured from the bow hand (0.15, 0.25, 0.20 m) with the hand sliding back from there onto the string; then 0.10 m around the string's place ("Ich muss sehr nah dran und suchen"). From behind: at least 2 cm behind the bow along it and no further across than behind - a 45-degree cone (`vr::FromBehind`), for the lead as for the nock. Harness `bow-by-hand` 2026-10-01 17:11: PASS - 20 cm off the string's place "led towards the string (0.27 of the way, the guide 0.68)", nocked 14 cm behind the bow hand.
3. **Draw:** pulled back **along the bow** past `BowStringMetres` (0.15 m, the string's rest; apart from the nock's reach, so the wider nock does not make the draw begin later) and `BowDrawStartMetres` (0.08 m) further, the engine's own draw begins: its attack control held.
4. **Loose:** the button let go lets the control go, and the engine looses as vanilla does on release - at once (below).
5. **Ease** (the tester: "oder wieder zurück wie am anfang"): the hand brought back to the bow while drawn (the pull along the bow within `BowStringMetres`) takes the draw back - no shot. **The arrow is back in the hand** (since 2026-10-01; before it stayed on the string): to be put back in the quiver, or nocked again once the hand has left the nock's reach and come back (`ArcheryState::awayFromNock` - at the bow it would go straight back on). When the cancel is through (`denockDone`) the quiver's arrows are shown again (`game::RefreshQuiverArrows`, below).
   - Vanilla cannot take a drawn arrow back (reddit.com/r/oblivion/comments/piwuhr: "You supposedly can't without a mod"). OBVR does what the DenockArrow mods do (github.com/dannywarren/Oblivion-DenockArrowToo, src/DenockArrowScript.txt): `player.playgroup unequip 1` while the attack control is still held, the control let go 0.3 s later (`kDenockHoldSeconds`), then `player.playgroup idle 1`. The lines run through xOBSE's console interface from an xOBSE task (`game/ConsoleLine.h`).
   - The interface answers false for both lines and they take all the same: the harness saw the player's action go 5 -> 12 (ScriptAnimation) -> -1, never 3 (the follow-through of an arrow that left); a real loose goes 5 -> 3 -> -1.
6. **Off the string:** nocked, the hand moved `BowUnnockMetres` (0.12 m) off the bow's line - and out of the nock's reach, or it would come off as it goes on - takes the arrow off the string, into the hand. **Put back:** let go at the quiver, the arrow is put back ("inklusive pfeil wegstecken"); let go elsewhere it is dropped. No arrow is spent either way - the engine takes one only when it looses.
- The bow put away with an arrow out: dropped, no shot.
- **The trigger no longer draws the bow** while `BowByHand` is on (settings row "Bow by hand", default on). Off, it draws as before.
- **The fist near the eyes (fixed 2026-10-24).** A beta tester, 2026-10-23, with a video: "A minor bug with drawing the bowstring - when this happens, part of the arm disappears". On the string the fist is put onto the bow's line (`vr::ArrowOnBowLine`'s grip target), at most a full draw back - 43.7 units (0.62 m) behind the arrow's rest. With the bow at arm's length and aimed by eye that is at the eyes, and the line runs through them: the harness (`bow-draw-arm.txt`) drew to the cheek and found the first-person hand moved from beside the line onto it between the eyes, its wrist 1.1 units behind them - the near plane (`[Body] NearPlane`, 4 units) cut the hand open and the forearm running back from it lay behind the camera. In the video the hand jumps in and out of the middle of the view within a frame as the bow turns (6.43 to 6.67 s): the line's end swings 62 cm from the rest. Now near the eyes the fist keeps the controller's offset across the line - all of it while the line's place is within `kFistOffLineNearMetres` (0.15 m) of the eyes, none from `kFistOffLineFarMetres` (0.30 m), linearly between (`vr::FistTargetOffFace`, archery_test); along the line it keeps the full draw's stop. The arrow and the string stay on the line, where the shot goes. The cost: within 0.3 m of the eyes the fingers can be beside the string by the controller's offset from the line. Log: "Bow by hand: the fist kept off the bow's line near the eyes - the line's place ... units from the eyes, the fist ... units off it".
- **Open bug (2026-10-24): a hand held near the eyes is still cut.** With the fist where the controller is, a drawing hand the player holds within about 20 cm in front of the eyes is cut open by the near plane all the same (`bow-draw-arm.txt`, marks `face_20` and `cheek`: the right eye's dump shows the hand's inside): the first-person hand's bone lies 12.6 units (0.18 m) behind its grip, so its wrist reaches the 4-unit near plane. Ways: a nearer near plane for everything (`[Body] NearPlane` 2 instead of 4 - cheap, depth precision far away halves again), or one for the first-person pass only (its projection changed while the engine's first-person accumulator draws, 0x0040CE1B to 0x0040CE79 - medium, the depth test against the world's surfaces is the risk). Not decided.
- **Seen with it (2026-10-24, not a bug yet):** with the hand 20 cm in front of the eyes the body's right elbow was put behind the head and above the eyes ("the elbow sent -0.18 -0.92 0.35", 13 units behind them): the forearm runs through the head. The torso's keep-out (`ElbowClearOfTorso`) ends 10 units above the shoulders, the head is not in it. The forearm (14.8 units) cannot reach from an elbow out at the shoulder to a wrist in front of the face, so the elbow has to come forward; where to is open.

**Block with the bow** (the tester, 2026-10-01: "dass man mit bow blocken kann wenn ich den senkrecht vor mir hochhalte"): the bow hand up and out in front (as the weapon guard: no lower than 20 cm below the eyes, at least `BlockMinForward` ahead) with the bow's limbs (its model's y, `game::BowLimbAxis`) within about 37 degrees of upright blocks (`vr::IsBowGuard`) - always, no setting, since it is vanilla's (the tester: "das ist vanilla funktionalität daher immer drin"). Vanilla blocks with a bow too, at half a shield's share (UESP Oblivion:Block: "Blade/blunt weapons or bows block 0.5% damage per skill level"), but "only if you don't have an arrow nocked" (UESP Oblivion:Marksman). OBVR goes one step further: no guard once an arrow is out of the quiver, because the bow is held just so to nock, and a block raised on the way to the string would still be coming down as the draw begins. With the bow by hand the empty weapon hand across the body no longer blocks. Harness `bow-block`: PASS 2026-10-01 - upright "blocking" (player action 6), laid flat released, upright again blocking, an arrow taken released.
 **Open bug (2026-10-01, test more later):** the bow's guard flickers - in the tester's log about half its blocks end within a few frames, so only some blows meet it; measurements and the proposed fix in `docs/next-up.md` ("Block with the fists and the bow").

**Stab with the arrow** (the tester: "dass ich mit dem pfeil rechts in der hand zuschlagen kann wie Legolas"): the arrow in the hand (not on the string) **thrust** into someone strikes - only a thrust, head first along the arrow within about 37 degrees (`game::IsArrowThrust`, measured once a frame by the bow's step; the tester, 2026-10-01: "Nur zustechen soll gehen, nicht schwingen wie eine klinge!"); a swing across is no stab. The blade is the arrow as the fist holds it (not as it is led towards the string), from nock to head, carried from the first-person skeleton into the world by the hand (`game::ArrowBladeInWorld`: that skeleton's world is shifted from the bodies' - the first version struck from there and met nobody in reach) (`vr::ArrowStabs`, `game::StrikeKindFor`, `game::ArrowInHandWorld`; settings row "Arrow stabs", `ArrowStabs=1`; needs strikes by motion). Vanilla has no such blow. The engine's hit function (AttackHandling 0x005FEBF0) does not turn a bow away (read 2026-10-01): with the bow drawn and no projectile it strikes for the bow's damage by Agility and Marksman (0x00484F80, type 5), the skill table 0x00B086A0 gives Marksman for the experience, and block, sneak, crime and the hit reaction are its own. So: the bow's damage, not the arrow's; no arrow is spent; the bow loses condition and its enchantment or poison applies; each stab is struck at once (no power attack). Harness `arrow-stab`: 2026-10-01 18:47 (before thrust-only) the engine's hit landed, health 26.0 -> 23.8; 20:38 the verdicts hold (the sweep across "swung, not thrust - no stab" at 0.13 along, the thrust "it stabs" at 0.99) but the beggar was out of reach - the headset was awake and tracked, so the harness anchored on its pose and the synthetic head stood 1.1 m too high (eyes at -28 instead of -140): the run FAILS on the hit until it runs with the headset asleep.

**Block with both fists** (the tester, 2026-10-01: "als h2h wenn ich beide fäuste vor mir hebe das muss auch als block zählen im unarmed combat"): with the fists up (hand to hand), both hands raised in front of the face - each as high and as far ahead as the weapon's guard, neither punching - block (`vr::IsFistGuard`). Vanilla blocks bare-handed (UESP Oblivion:Block: "using a shield, weapon, or your hands"; "Hand to hand blocks 0.25% damage per skill level, but only against unarmed opponents"). Harness `fist-block`: PASS 2026-10-01 - both up "both fists are up - blocking" (player action 6), one lowered released, both up again blocking. **Open (2026-10-01, test more later):** in the tester's fights no block was felt, though the engine counted 8 blows on the fists as blocked - vanilla's fists block nothing against weapons, the arms are hidden so nothing shows, and the guard flickers; see `docs/next-up.md` ("Block with the fists and the bow").

**Aim** (the tester, 2026-09-30: "zielen doch nur noch mit linker hand wo der bogen ist"; that evening: "wenn der bogen equipped ist den aim ändern auf dahin wo der pfeil fliegen würde"):
- The shot goes **where the bow points as the game holds it**: its model's +x, read each frame after the hands are pinned (`game::BowShotAxis`), taken into the bow hand's controller frame (`vr::ControllerLocalOf`) and carried by that controller the next frame (`HandModeFrame::bowShotLocal`). Before the bow is seen, along the bow hand's laser. The drawing hand does not steer it.
- **The bow hand's laser goes the same way** while the bow is drawn by hand: its angles are the shot's (`vr::LaserAnglesOf`, CameraHook's `LaserAnglesFor`) for the crosshair on that hand, its pick and the item search. The beam itself is only drawn at menus, which keep the settings' angles.
- Before (2026-09-30 afternoon) the bow model was turned onto the laser instead (`vr::BowFacing`, removed). The tester wanted the bow back in the game's own grip: "linke hand wieder wie sie in vanilla war vor unseren changes einfach normaler griff 90 grad am bogen".
- **How it has to be held:** with the live INI's hand calibration the shot runs down the controller's handle, (-0.07 -1.00 -0.04) in its frame (harness 2026-09-30, at the nock). To shoot ahead the controller's handle has to point ahead - in the harness it is turned up 90 degrees, and the bow stands upright. Whether that is comfortable in the hand is the headset's to say; the hand calibration decides it.
- It goes into the aim-at-source pose ahead of `AimWithHand` and the gaze; the line is kept 0.4 s after the loose (`vr::StepArrowAimHold`), as the engine makes the arrow a few frames later.

**The crosshair:**
- While an arrow is nocked or drawn, the crosshair hangs on the shot's line, ahead of the bow at the crosshair's distance, facing the eyes (`CrosshairLayer::SetRoomPlacement`).
- It is wanted while aiming whatever "only when needed" says (`CrosshairVisibility::aiming`), and still not with the crosshair switched off or under a menu (`frame_logic_test`).

**What is seen** (built 2026-09-30, `game::StepBowVisual`, `game/BowVisual.h`; the tester, 15:19, had seen nothing of it: "da passiert nix ausser dass ich die motion mache und dann wenn ich spanne oder loslasse ... dann kommt die ingame animation"; 2026-09-30 evening: "also schonmal super das es geht!"):
- **The arrow, from the quiver on.** At the take OBVR makes the arrow the way the engine makes its own at the draw's Attach key: the ammunition's quiver model holds an "Arrow:0", and 0x005FCFD4-0x005FD03F clones it (NiObject::Clone, 0x00700900) and adds the clone to the bow's `ArrowBone`. OBVR clones the same "Arrow:0" (its length read from the model, 46.6 units head to nock on the iron arrow) and places it each frame after the hands are pinned:
  - **in the fist: through its middle, straight ahead along the hand** - the line from the hand's bone to its middle finger's knuckle (`Bip01 R Finger2`), turned 15 degrees down from it, away from the fist's grip axis (the tester, 2026-10-01: "der pfeil muss noch 30 grad runter damit er geradeaus schaut", then "fast da. jetzt bitte 15 grad hoch"; `vr::kArrowInFistDownDegrees`) - the nock 3 units behind the fist's grip point (the tester, 2026-09-30 evening: "rechte hand der pfeil zeigt nicht wie der laserpointer sondern hier auch einfach mittig in der hand gerade aus"; `vr::ArrowInFist`). Before it lay on the laser, and before that along the fist's grip, pointing up.
  - **on the string: on the bow's line** through the arrow's rest, (0, 2.8, -2.45) in the bow's frame, where `bowattack.kf` lays it at full draw; the nock as far back as the fist, no nearer than the string at rest and **no further than a full draw** (the tester: "wenn man maximale spannung des bogens erreicht hat ist stopp. mehr spannen geht dann nicht"; `vr::ArrowOnBowLine`). The drawing hand is moved onto that point, so it stays on the string and stops with it ("kann man den nur noch in einer linie ... ziehen").
  - It hangs on the first-person root, not on the hand's bone, and its bound is kept in view like the hands'. It goes when the arrow is loosed, dropped or put back; a new ammunition makes a new one.
  - The right hand's fingers close round it while it is held.
- **The bow as the game holds it** in the bow hand, not turned by OBVR (the aim follows it, above).
- **The draw sound in its parts** (the tester, 2026-09-30 evening: "den bogen spann sound müssen wir whl stückeln so dass das spannen des bogens und andere teile davon einzeln abspielen"; `game/BowDrawSound.h`, `vr::BowSoundsFor`):
  - The engine plays one sound for the whole draw: `bowattack.kf` has "Sound: WPNBowDraw" at 0.033 s, made by the key handler at 0x0051B059 (call 0x006AE0A0). WPNBowDraw is 00097C38, `fx\wpn\wpn_bowdraw.wav`: 1.58 s, 16-bit mono 44100 Hz; silent to 0.30 s, a first part to 0.98 (two clicks), silent to 1.04, a louder second part to the end. Which part is the string's stretch is read off the loudness and the animation's timing, not heard.
  - While the bow is drawn by hand that call answers "no sound" for WPNBowDraw (the handler skips the key), and OBVR plays the parts itself: 0.30-0.98 s at the nock, 1.04-1.60 s as the draw begins, the second cut off whenever the bow is not drawn (loosed, eased, off the string, dropped). Each cut fades over 5 ms.
  - The file is read from a loose `Data\Soundx\wpn\wpn_bowdraw.wav`, else from `Oblivion - Sounds.bsa` (`game/SoundSlice.h`, sound_slice_test); played on a DirectSound device of OBVR's own on the game's window, at the game's master times effects volume (OSGlobals' sound system +0xB8 and +0xC4, from Oblivion Reloaded's `SoundControl`; the harness read 1.00 and 0.80). Not placed in 3D. If any of it fails the engine's sound stays whole.
  - The loose sound (`bowShoot`, at the release key) is the engine's, untouched.
- **The engine's own arrow is hidden** while the bow is drawn by hand (`ArrowBone` culled), and `ArrowBone` is put where the hand's arrow is, so what the engine reads off it at the release is the arrow the wearer saw.
- **The string follows the hand.** The bow's `BowMorph` weight is written after the animation and blended by the morpher's own blend (0x006D0CF0; its weights at +0x44, the flag it waits for at +0x58, found in its Update 0x006D13C0 and blend 0x006D0C30). The weight is how far the nock is behind the string's rest along the bow over the full draw's travel; rest and travel are read from the morph itself (the iron bow: -15.6 and 28.1 units).
  - After the loose the string is held at rest until the engine's shot is over (its action back to -1, at most 3 s). After a dropped arrow it is set to rest once. Otherwise it is the game's (`vr::StepBowString`).

**The loose at once** (the tester, 2026-10-01: "nach dem loslassen erwartet man einen direkten schuss. oftmals kommt aber eine sekunde verzögerung! das muss weg!"; `game/BowRelease.h`, `vr::StepReleaseSnap`, archery_test):
- Cause, read from Oblivion.exe (static, 2026-10-01): the engine looses in the attack update's action-5 case (0x005FD106) only when the draw's slot-3 key counter (ActorAnimData +0x54) reaches 3 - the Release key, 1.433 s into `bowattack.kf`. Held, the draw pauses at Hold (1.367 s; 0x0065EF38-0x0065F045); let go before it, the draw plays on to Release first. A hand draws in half a second: the arrow left up to a second after the trigger.
- So, a frame after the loose (the engine sees the control up first, or it would pause at the Hold again) and only with the arrow attached (action 5; before the Attach key there is no arrow, and the counter steps once a frame), the draw's sequence is put at its Hold: its offset set to KeyTime(2) - clock, the same write the engine makes reaching it (0x004771B5-0x004771D8), on the first- and third-person draws. The engine then plays Hold to Release, 66 ms. Let go before the Attach (0.267 s) it waits for it; given up after 2 s.
- The power is not changed by it: it is a timer of its own (player +0x640, grown while the control is held; power = min(1, fArrowBowTimerBase 0.25 + fArrowBowTimerMult 0.4 * timer), 0x005FD278-0x005FD2BF): full power after about 1.9 s held, about 0.8 at the Hold. A quick shot is a weak one, as in vanilla.
- The tester, 2026-10-01, after that build: still "wenn ich nur kurz spanne ist 1s pause dann kommt der pfeil". The log of that run shows the snap working ("put at its Hold (1.367 s, it was at 0.268 s)", then 5 -> 3 within frames): the engine looses at once. What was left was the arrow itself: let go after a third of a second the bow timer gave power 0.36, and the arrow's speed is 1500 * (p + (1 - p) * 0.01) units/s with fArrowWeakSpeed's floor - the harness probe saw such an arrow 304 units from the eyes a second after the loose, crawling. That is fixed by the power from the draw (below).

**Legolas-quick** (the tester, 2026-10-01: "wenn ich sehr schnell spanne dann gibts die pause. also Legolas Style Schiessen net möglich!"):
- Cause: the Hold snap above waited for the arrow to be on the string (action 5, the Attach key at 0.267 s). Let go before it, the draw played on to the Release key: the harness measured "the arrow left 1.515 s after the let-go" with no snap at all, 0.381 s with the Hold snap alone.
- So the draw is moved on key by key (`vr::StepReleaseSnap` ToAttach then ToHold, `game::SnapBowDrawToAttach`): to its Attach while the action is still 4, the engine attaches the next frame as if the draw had reached it, then to its Hold. One key at a time - the counter steps once a frame, and case 4 attaches only on 1. A draw not yet showing (the action still -1 on the loose's frame) is waited for up to 0.25 s.
- Harness `bow-by-hand` 2026-10-01 13:12: PASS (artifacts/hand-script/bow-by-hand/20261001-131202): a draw let go 0.1 s in, "put at its Attach (0.267 s, it was at 0.000 s)", "the arrow left 0.135 s after the let-go"; the 0.5 s draw "0.092 s". Each loose now logs that time ("the arrow left ... after the let-go", or "NO ARROW" after 3 s).
- Harness only: the console's `player.equipitem` equips the arrows one at a time, so each shot left none equipped - the quiver gone, the next draw refused (re-equipped after a shot the next one drew). The tester's game equipped from the inventory shot one after the other. The script equips again after its first loose.

**The power from how far the string is drawn** (the tester, 2026-10-01: "in vanilla scheint das ja iwas mit wie lange der bogen gespannt wird. das geht in vr nicht. wir müssen das ändern auf wie weit der bogen gespannt wurde vom user. kommen noch ander faktoren dazu? skill oder so?"; `vr::BowTimerForDraw`, `vr::StepBowPower`, `game::WriteBowPowerForDraw`, archery_test):
- Vanilla, read from Oblivion.exe (2026-10-01): for the player, power = min(1, fArrowBowTimerBase + fArrowBowTimerMult * timer) at 0x005FD278-0x005FD2BF; other actors shoot at 1. The timer is player +0x640, zeroed when a draw starts and grown by the frame's time only while the control is held (0x0065ED7B). The settings: fArrowBowTimerBase 0.25 (initialised 0x009E9AA0 from 0x00A41304), fArrowBowTimerMult 0.4 (0x009E9AD0 from 0x00A47E6C); no .esm/.esp in Data names either. Full power after 1.875 s held.
- **No skill in it.** The one other factor: power times 0.1 when the actor's process reports movement flag 0x800 (0x005E0530, process vtable +0x2C0; 0x005FD3FF). Which movement that is was not looked up - left as the game has it.
- What the power does (the arrow's constructor 0x0060C940, from the analysis of 2026-10-01): its speed is the ammunition's speed * fArrowSpeedMult (1500) * (p + (1 - p) * fArrowWeakSpeed 0.01); its damage is (the weapon's + the ammunition's damage, both through 0x00484F80 with the actor) * p - the skill, strength and the rest of the hit's formula stay the game's, apart from p; fArrowWeakGravity (1.75) is mixed in by (1 - p) (0x00547700, its caller not traced).
- So the timer is written instead of grown: while the string is drawn by hand each frame, and from the loose until the engine looses, for the string's weight w (0 at rest, 1 at full draw, the weight its morph is given): timer = (1 - base) * w / mult, so power = base + (1 - base) * w - vanilla's least at rest, full at a full draw, by the game's own settings. A draw whose weight was never read keeps the game's timer.
- Harness `bow-by-hand` 2026-10-01 10:53: PASS (artifacts/hand-script/bow-by-hand/20261001-105303): "Bow power: the draw 1.00 gives the bow timer 1.87 s - power 1.00 (fArrowBowTimerBase 0.25, fArrowBowTimerMult 0.40)"; the second draw let go 0.5 s in at "a draw of 0.63", put at its Hold, loosed; the run before (10:51) saw that arrow 1068 units off 1.5 s after the loose, where the slow one of 10:45 was 304 units off after a second.

**The arrow back in the hand after an ease** (the tester, 2026-10-01: "hätte aber erwartet den pfeil zurückzubekommen und wieder in den köcher legen. ist so aber auch ok recht gamey"; analysed, then built the same day - step 5 above):
- No arrow is spent by an eased draw: the ammunition is taken only in the loose's path (0x005FD4A4, the actor's vtable +0x2E8, the player's 0x00662590); the Attach takes none (read 2026-10-01). So the arrow is still in the inventory - putting it "back" is OBVR's picture and state only: after the ease go to `InHand` instead of `Nocked`, the arrow in the fist, put back at the quiver as today.
- One clash found: the Attach hides one arrow of the quiver's model (`or word [node+0x18], 1` at 0x005FD0D6, "Arrow:0" or "Arrow<count-1>"); after an ease it stays hidden. 0x005F8300 (thiscall actor, root, 0; ret 8 - the player calls it with both roots at 0x00660C58/0x00660C68) shows the quiver's arrows again from the count; OBVR would call it after the ease. Not verified: whether the engine's clone on ArrowBone is taken off on the eased path (OBVR hides it anyway).
- Built: the state change in `vr::StepArchery` (archery_test, hand_mode_test) and the quiver's refresh at the cancel's end, 0x005F8300 checked by its first bytes before it is called. **Not run in the game yet** (the tester needed the monitor): `bow-by-hand` now eases, leaves the nock's reach, nocks again, takes it off and puts it back, and expects "the quiver shown again" and both quiver sounds. Not checked: the arrow count before and after an ease.

**The hand eased onto the string** (the tester, 2026-10-01: "wie beim 2 händer die hand progressive annähnern an die position statt direkt hinzuspringen"; `vr::StepNockBlend`, `vr::ArrowEasedOntoString`, archery_test): nocked, the drawing hand no longer jumps onto the bow's line. Over 0.2 s (eased in and out, as the two-hander's left hand onto its handle) the nock goes from where it lay in the fist to its place on the string, the arrow pointing through its rest on the bow so it swings onto the line, and the fist and the string's weight follow by the same share. Off the string it starts again from 0. Not seen yet.

**The bow hand's fingers** (the tester, 2026-10-01: "das die hand am bogen nicht ausgehöhlt ist wie sie jetzt ist sondern sich genauso verhält wie die leere hand"): while the bow is drawn by hand its hand's fingers follow the controller's (`game::FingerPose::Tracked`), as an empty hand's do; before, the bow on the hand's Torch node made it a hand holding an item (`game::HandHoldsItem`), which keeps the animation's hollow grip. Without finger curls from the controller they stay the animation's. Logged: "the bow hand's fingers follow the controller's, as an empty hand's". Not seen yet.

**What the engine still decides:**
- The draw's power: the time the control is held (the timer above). How far the hand pulls does not change it.
- Where the arrow starts: only its direction is set.

**Not built:**
- Power from the pull's length.

**Tested (what is seen):** harness `bow-by-hand`, 2026-09-30 18:19: PASS (artifacts/hand-script/bow-by-hand/20260930-181935).
- "an arrow made for the hand from the quiver's ..., 46.6 units head to nock"; "the string measured - at rest -15.6 along the bow, 28.1 units to full draw"; drawn at weight 0.54; after the loose "at rest", then the game's.
- The eyes' dumps (SteamVR's, `dump-*-eyes.png`) show the arrow in the closed right fist, then on the string from the fist through the bow.
- The game window's picture is NOT the check: in it the arrow on a drawn string did not show while the eyes had it (the runs of 17:38-17:58). Cause not found; the dumps are what the headset gets.
- Not seen in a picture: the string's bend itself (the log's weight and the morph's blend are the evidence), and a real headset.
**Tested (the second round):** harness `bow-by-hand`, 2026-09-30 19:50: PASS (artifacts/hand-script/bow-by-hand/20260930-195023): the trigger took, "the arrow in the hand along the laser", nocked, drawn along the bow, "at full draw - stopped" (weight 1.00), eased ("the player's action 5 -> 12", "the eased draw ended with no arrow loosed"), off the string, "put back in the quiver", a second arrow taken, drawn and loosed (5 -> 3), then both sticks held: "Camera: both sticks held - recentering".
- The eyes' dumps of a variant with the bow held ahead (the script's positions along the laser, the head level) show the bow upright, the arrow along the fist's laser, and drawn the arrow from the fist through the bow.
- Not seen in a headset: all of it. Not measured: whether the eased draw's `playgroup unequip` shows a sheathe flicker, and whether the engine's power still follows the time the control was held after an ease.

**Tested (the third round):** harness `bow-by-hand`, 2026-09-30 22:06: PASS (artifacts/hand-script/bow-by-hand/20260930-220616). "the bow shoots along (-0.07 -1.00 -0.04)", "the arrow in the fist along the hand", nocked ("the first (nock) part played"), drawn ("the second (stretch) part played", "the engine's WPNBowDraw at the draw's key kept quiet"), full draw stopped, eased (5 -> 12 -> -1, no arrow loosed), off the string, put back, a second draw loosed (5 -> 3), the sticks' recenter.
- The eyes' dumps show the bow upright in the left fist as the game holds it, the arrow lying straight ahead out of the right fist, and drawn the arrow from the fist through the bow.
- Not run this round: the other harness scenarios. Not heard: the parts themselves - the log says they played, nobody has listened. Not seen in a headset: all of it.

**Tested:** harness `bow-by-hand`, 2026-09-30 14:52: PASS (artifacts/hand-script/bow-by-hand/20260930-145217).
- The arrow was taken (the hands 0.56 m apart), nocked at 0.10 m, and drawn at 0.38 m "along the arrow's line".
- The attack update ran at action 5 with "heading 0.0000 set to 6.1524 and pitch -0.0000 to 0.0521": 7.5 degrees left and 3 degrees down. That is the line from the scripted right hand through the bow, which sat 5 cm left of and 2 cm below it, 38 cm ahead.
- After the loose an arrow reference (form FF000B9E, type 0x22 ammunition) lay 669 units away.
- The crosshair's placement is not in the window picture: not seen.
- The runner's console at a mark leaves the menu state up for some seconds; the script waits 12 s for it.

**Open bug (Nadi, Windows headset 2026-11-16): the arrow's stab makes no swing sound.**
"mit pfeil stossen macht kein schwung sounds sodass man gar nicht weiß das das ein
angriff sein kann". A thrust with the arrow in the hand is silent, so nothing tells
the player that the arrow is a weapon at all. Derived from the code, not checked in
the game: the swish (camera/hands/Swings.cpp StepSwingSounds, game::SwishDue) is
asked only for a swing with `strikeByMotion`, and that is set only with a melee
weapon in the hand (vr/HandMode.cpp, `f.meleeInHand`); the arrow's stab is
`arrowStrike` beside it and never reaches the swish. The fix would be the swish
(and the grunt for a power thrust, if wanted) for an arrow thrust as well - a
thrust only, as the stab itself (`game::IsArrowThrust`), so drawing the bow stays
quiet. Test: a SwishDue flow for the arrow, and `arrow-stab.txt` saying the swish.

**Fixed 2026-11-22.** `game::ArrowSwishDue` (melee_hit_test): with the arrow strike on and
the arrow thrust head first in a swing long enough, once per swing; swung across, not
thrust, it stays silent as it does not stab. The sound is the engine's swish for no weapon,
the hand's (`PlaySwingSwish(true)`; which file plays is the engine's choice, not heard).
No grunt for a power thrust (not asked). `arrow-stab.txt`: before (976812d) FAIL on the
one new expect, "the arrow's thrust swishes" missing (20261122-213208); after PASS
(20261122-213458): the swing across "swung, not thrust" and silent, the thrust "the
arrow's thrust swishes" then "it stabs". Its last motion, pulled back and pushed on in one
swing, swished too - the stab's own rule reads the same frames. Not run: the headset.

### 4.13 The tester's round of 331a7d9 (2026-10-07, evening)

- **The slap** "scheint nun zu gehen", at too much force: `ShoveSpeed` 1.3
  m/s now (was 1.5). The mod's "I can't slap %po from this side - I need to
  face %po": its check is the player's heading, which in Full VR is the
  walk's or the gaze's, not the hand's. For the tap's frames the body is
  turned to face the slapped one (`WritePlayerYaw`, Oblivion's heading:
  zero at north, clockwise). Not seen in the headset.
- **The dialogue's view** ("sobald der npc mit mir dialog startete ... die
  kamera wechselte runter zur hand ... während er die alte position
  anschaute die eigentlich richtig wäre"). The eyes the NPC looks at are
  the frozen headset eyes (DialogFocus) and were right; the view itself
  dropped. The menu frame's camera is built from `g_menuBasePos` (the
  engine's own camera, taken in the last camera pass) plus the head offset
  and the vertical offset - the same terms as a world frame - so where the
  drop comes from is not read yet. Logged once per conversation: "Dialogue
  view: the menu frame's camera at ... (base ..., offset z ..., vertical
  ...) - the last world frame's at ..., the eyes the NPC looks at ...". The
  next log decides. Open.
- **The pick caught on a small thing before a door** ("der pointer bleibt
  manchmal an objekten hängen obwohl ich direkt vor einer tür stehe"): a
  door, a container, an activator or furniture under the laser (within 3 m
  and 8 degrees, `game::ActivatorUnderRay`) takes the pick from a held item
  the way an NPC does (`NpcTakesPick`), unless the item is touched. Logged
  "Pick: a door or the like under the laser takes it from the items".
- **Taking by pointing and A** ("können wir ... per setting entfernen,
  default an"): `[Hands] TakeOnlyByHand` is that setting and is on by
  default now (it was off); `StowAtBody` was on already. A live INI that
  says `TakeOnlyByHand=0` keeps the old way until switched.
- **The crosshair quad over things** (CrosshairPlace=target): no higher
  than 10 units over a small thing's middle (`kTargetHoverCapUnits`; the
  bound spheres are generous - "schwebt der tooltip noch weit über den
  objekten"); it stays over the thing when the hand comes near instead of
  moving into the reach ring ("das sollte einheitlich sein"); and while the
  pick has moved on and the row's anchor has not followed (the 0.08 s
  settle) the quad is hidden rather than shown over the old thing ("für
  paar frames in der luft an einer falschen position"). The row's place
  (the name): `[HandHud] InfoPlace` - `target` in the world under the
  thing (the default), `view` the flat HUD, or a hand - in the HUD section
  of the menu. The "Crosshair place" row is in the Hands section (the
  Aiming section is VR View's and was hidden from Full VR, which is why
  the tester found no row).

### 4.14 Typing in the headset: SteamVR's keyboard (built 2026-10-07)

The tester: "für die wenigen stellen im spiel für die man ein keyboard zum
text eingeben braucht ... den standard best practice weg ... ein keyboard
zu rendern mit dem man mit dem laserpointer interagieren kann und text in
textfelder einfügen kann".

**Where the game takes text** (its menu XMLs, read from Oblivion -
Misc.bsa; the menu ids from xOBSE's GameTiles.cpp and UESP's entity list):
- TextEditMenu (0x41B): the character's name at the end of the tutorial, a
  custom class's name, anything else asked through CreateTextEditMenu - the
  `textedit_text` field with OK and Back.
- SpellmakingMenu (0x411) `spell_name_text`, EnchantmentMenu (0x412)
  `ench_name_text`, AlchemyMenu (0x410) `name_text`: a name field each,
  typed into once clicked.
- The RaceSexMenu (0x40C) has no text field (`race_name` is the race's).
- The console: not a place for the headset.

**The keyboard** is SteamVR's own (IVROverlay `ShowKeyboard`, entry 74 of
IVROverlay_028's table, counted from the header; the characters back as
`VREvent_KeyboardCharInput` through IVRSystem `PollNextEvent`, entry 30),
drawn by the runtime in the headset and typed on with the controllers'
lasers - the way every SteamVR title takes text. OBVR's part
(`vr/VrKeyboard.h`, vr_keyboard_test; `OpenVRBackend::ShowKeyboard`,
`PollKeyboard`; `game::TapKey`):
- it opens as the TextEditMenu comes up, and in the three naming menus
  when the laser's click lands on the name field or its background (the
  tile under the cursor, `game::ActiveTileName`), with a line over it
  naming what is being named (`KeyboardPromptFor`);
- each character the runtime sends becomes the key that carries it on a
  US keyboard, with Shift for a capital (`KeyStrokeFor`; letters, digits,
  space, `- _ , . ' "`; the runtime's `\b` is Backspace) - Oblivion reads
  its text from scan codes by the US layout - pressed one key a frame, a
  frame down and a frame up (`KeyTapQueue`): the game polls the keyboard
  once a frame, and a press with its release in the same frame is never
  seen. A character not on those keys (an umlaut) is left out and counted
  in the log;
- Done presses Enter for the TextEditMenu's OK; in the naming menus it only
  closes the keyboard;
- the keyboard goes with its menu, and with `[Hands] VrKeyboard=0` (Hands,
  "VR keyboard") it never opens.
Logged "Keyboard: SteamVR's keyboard opened for the ... menu", "Keyboard:
n character(s) typed ...", "Keyboard: closed with its menu". Not seen in
the headset; the harness cannot press the runtime's keys.

**The race and sex menu's view** (the tester: "beim char gen beim new game
die kamera kurz wie in vanilla vor dem player char setzen damit man sich
ansehen kann"): not built yet. The probe for it (`race-menu.txt`,
`showracemenu` from the console at a loaded save) crashed the game on the
menu's opening (c0000005 at 0x0051FE90, 2026-10-07, before any trace of
the menu in OBVR's log); whether OBVR's hooks are the cause is being told
apart with the hooks off (`race-menu-plain.txt`).
  **The probe's crash, read (the same evening):** the fault is in a
  four-instruction getter at 0x0051FE90 (`movzx eax, [ecx+0x48]; shr 3;
  and 1` - a TESHair's FixedColor flag, xOBSE GameForms.h), called from
  the race menu's own code at 0x005C350F, 0x005C5E31, 0x005C61A3 and
  0x005CBCB6 on the object at [player's virtual 0x170 result + 0x1C8] -
  TESNPC's `hair` (GameForms.h, 0x1C8) - which was not an object. The
  same crash with the hand mode off (`race-menu-handsoff.txt`), so not the
  hands'; whether OBVR's camera or render hooks are involved could not be
  told apart: with them off the script runtime does not run. The harness
  save was made from the player's own save (a character who went through
  the character generation), so a hair of none is not expected there
  either. Open: a run of `showracemenu` without OBVR at all, by hand, is
  the next evidence; and the chargen view itself is not built - it would
  be built blind otherwise, which the tester asked not to do ("mache
  keine fehler").

### 4.15 A tick at every button (built 2026-10-07)

The tester: "ein leichtes klicken der vibrationsmotoren der controller an
jedem button ... wenn man über dem hovert oder klickt, gleich wie beim
steamvr menü". `vr/MenuHaptics.h` (menu_haptics_test): a light pulse
(12 ms, 180 Hz, 0.25) as the laser comes onto a new thing it can press, a
firmer one (30 ms, 200 Hz, 0.6) as it clicks, through the hands'
vibration actions (`OpenVRBackend::Pulse`), in the hand that points. The
things: in the game's menus the engine's own tile under the cursor
(`game::ActiveTile`, InterfaceManager's activeTile, which the engine sets
for the tiles that take the cursor - the main menu's buttons, a list's
rows, the native settings' buttons included); OBVR's settings and
walkthrough panels by their row (`PointAtPanel`); the quick menu's ring by
its slot (the trackpad's hand). Leaving a button onto nothing pulses not.
`[Hands] MenuHaptics` (Hands, "Menu haptics"), on by default. Not seen in
the headset.

### 4.16 Open: the main menu's laser (2026-10-07, evening)

The tester: "kann im hauptmenü nicht mehr buttons anvisieren oder klicken
mit den laserpointer" (with 8716238). His log: the laser's hits on the
cinema picture are found and steps sent ("flat laser hit pixel 2138,88 -
cursor at 0,0, step 60,44", then 60,60 every frame), but the engine's
cursor reads 0,0 throughout, and its pick ("Cursor pick: (0, 0)") was at
0,0 from the main menu's first frame - in the session before (DLL 212fa21)
the same first pick read the middle of the screen (2020, 1107) and the
cursor followed the steps. So the engine's cursor never left the corner,
whatever OBVR stepped. Nothing in the commits since (331a7d9, b7e9d48,
8716238) writes the cursor or the mouse differently: the keyboard polls
the runtime's events only while its keyboard is up (never, in that log),
the key taps only with characters queued (none). Not pinned. Logged now,
once, when the cursor stays put through 90 frames of steps: "Menu cursor:
the engine's cursor stayed at x,y through 90 frames of mouse steps - the
moves are not reaching the game (its window not in front, or its cursor
clamped)". The telling test: whether the physical mouse moves the game's
cursor in that state - if it does, the injected moves are refused; if not,
the engine's cursor is stuck.

### 4.17 The tester's round of eafd1c3 (2026-10-07, late)

- **The main menu's laser works again** ("geht wieder. liegt vll daran das
  das game nicht im focus war"); his log of the round has the new line
  "Menu cursor: the engine's cursor stayed at 2013,1171 through 90 frames
  of mouse steps" once, later in the session, so the game's window not
  being in front is the reading for both. Not OBVR's.
- **The ticks** "müssen weniger stark sein ... nur ein tick wie in
  steamvr": 5 ms at 0.08 for the hover, 12 ms at 0.2 for the click (were
  12 ms at 0.25 and 30 ms at 0.6).
- **The slap** "geht nicht so toll, beim 3ten versuch"; the log has the
  mod's sNPCGrab count 1, 2, 3 on every tap - the mod sees the tap each
  time, so what refuses is its own checks (the NPC facing the player
  within 18 degrees, the origins within 51 units). The tester: "wäre doch
  besser wenn wir seinen sound nehmen statt unseren 2 und unsere slap
  mechanik und dann irgendwie die mod triggern". So: OBVR's own slap runs
  always (the stagger, the push, the fatigue, the liking), the mod's slap
  noise is played at the slapped one by the engine on every slap
  (`PlaySoundFormAt`: the sequence of the script command PlaySound3D's
  handler at 0x00509520 - made with flags 0x102, placed by 0x006B7360,
  attached by 0x006AC3E0, started and handed over; the mod's SOUN by form
  id), and the mod is set off on top by the grab tap as before
  (`SlapTriggersMod`); when its own sequence follows, its noise comes once
  more from it. OBVR's own noise stays out with the mod loaded.
- **The reach ring's icon is back** ("die tooltip an objekten zum aufnehmen
  ist eine regression, nun schweben die in der luft und nicht mehr im
  kreis"): within reach the icon goes into the ring again, over the thing
  only beyond it.
- **The row's first frames** ("der text kommt oft mittig oder in der luft
  für paar frames und dann springt"): while the settle still showed the
  thing before and the pick's hit was already the next thing's, the row for
  the old thing was placed at the new thing's hit. Now the row is hidden
  until its own anchor is known or the pick is on it.

### 4.18 The tester's round of dccfbb5 (2026-10-07, 20:00)

The round's own log was gone by the time it was read (two sessions after
it rotated it out), so this is built on the tester's words.
- **The ticks** "5 % stärker": 0.084 and 0.21.
- **The slap** "kommt. schubst aber den npc leider auch bisschen": a slap
  in the face staggers and is not pushed any more; the push stays the
  body shove's.
- **"der text must face usw kommt und die mod triggert nicht"**: the mod's
  one message for two of its checks (the player's heading within 25
  degrees, the NPC's within 18). The heading written in the camera pass
  was taken straight back by the gaze's own heading write the same frame;
  now both are written at Present for the tap's watch (24 frames): the
  player's heading to the slapped one (`WritePlayerYaw`) and the slapped
  one's rotZ (+0x28) to the player (`HoldSlapFacing`). Logged once per
  slap, before the writes: "Shove: facing for the mod - the player n deg
  off the slapped one, they n deg off the player, n units apart (the mod
  wants 25, 18 and 51)". Not seen in the headset; the distance the mod
  wants is the one thing OBVR cannot give it.
- **The laser and items** ("das können wir nun entfernen aus dem game mit
  einem toggle (default an) ... aufnehmen mit stow (default an)"):
  `[Hands] LaserPicksItems`, off by default - the laser's classes are never
  given to an item (`g_laserPicksItems`, pick_hold_test), and the engine's
  own pick on an item no hand holds is shown and acted on as nothing
  (`LaserItemFiltered`: no name row, no icon, no crosshair depth to it;
  `TakeOnlyByHand` already keeps Activate from it). Doors, people,
  containers and the rest take the laser as before. Reach, pull, touch and
  the stow at the body are the way to items.
  **Since 2026-10-25 the ring's item keeps its name** (Nadi: "momentan
  kommt der ring zuerst dann bücke ich mich dann kommt erst der text"): the
  reach ring stands on what a closed grip takes, within ReachMarkerMetres of
  a hand, but the name and the icon came only once a hand was within
  kPickNearHandUnits (60 cm) - measured in reach-name.txt, every ring
  without its name, "filtered 1". `LaserPickFiltered` now lets the ring's
  item through (`ringRef`), so the name and the icon come with the ring;
  Activate is unchanged (`TakeOnlyByHand`).
- **"Text für paar Frames in der Luft: immer noch hier und da"**: the
  pick's hit read for the row can be the previous thing's for a frame
  (the hit lags the pick's reference); now a hit farther than the thing's
  bound plus 10 units from its middle is no hit, and the row waits.
- **"namensfeld und keyboard geht nicht"**: no keyboard line in any log
  seen; the click log now names the tile under the cursor and the menu on
  top ("Hands: click sent to the ... menu (on top: ...) ... the tile under
  it \"...\"") - what the next log needs for the field's real name.

### 4.19 The tester's round of 65e776a (2026-10-07, night)

- **The ticks** "15% stärker": 0.097 and 0.24.
- **The slap** "musste ihn ein paar mal slappen before die andere mod
  triggerte". His log's facing lines: the player 0 degrees off the slapped
  one, they 0 degrees off the player, 69 units apart - and the mod wants
  fewer than 51 (`getDistance < 51` in its tap check), so the facing was
  right and the distance was the gate, until a slap landed from closer.
  Now the tap's watch also pulls the slapped one's origin (+0x2C, x and y)
  to 45 units from the player's feet along the line between them, when it
  is farther (`HoldSlapFacing`, `kSlapModReachUnits`); the NPC steps the
  rest of the way itself. Not seen in the headset: whether the engine lets
  an actor's origin be written mid-frame without its Havok body snapping it
  back, or the actor jolting visibly.
- **The dialogue view** "sobald er mich ansprach war die dialog kamera
  wieder zu tief auf höhe der hände. immerhin sah der npc die höhe meines
  kopfes an". His log: the menu frame's camera base 108.3 with the eyes at
  150.7 - the engine's dialogue camera lowers its own camera base for the
  talk, and OBVR's head offset went on top of the lowered base. The base is
  now held where it was as the conversation began, for as long as
  `game::PlayerDialogActive` says it lasts, in the camera pass before the
  menu frames take their base from it ("Dialogue view: the camera's base
  held at ..." once per conversation, the first eight). The NPC's gaze at
  the eyes was right already (4.11) and is unchanged. Not seen in the
  headset.
- **The hand's tooltip over items** "Laser auf Gegenstände: ok ist weg
  aber nun ist auch die hand tooltip weg auf objekten": with the laser off
  items, the hand's own reach (`ReachingForWithHand`) was still asked for a
  palm that pointed at the item; now, with the laser off items, an item
  within 42 units of the hand's surface is the hand's whether the palm
  faces it or not (`kPickNearHandUnits`, pick_hold_test), so the ring, the
  name and the reach pull are back for the hand near a thing.
- **The keyboard** "immernoch nicht da": his log's click lines name the
  tile under the cursor in the race menu as "race_name" (the character's
  name at the top of the menu, not the race's - the earlier reading of the
  XML was wrong); a click on it now opens the keyboard with "Your name"
  over it (`NameTileTakesKeyboard`, vr_keyboard_test). The alchemy,
  spellmaking and enchantment fields still rest on the XML's names and have
  no click line yet.
- **The stow circle** "sollte eher ein kreis sein den man platzieren und
  auch vergrößern oder verkleinern kann im adjust setting. by default in
  der brust": the ring is a filled circle, the placing window sizes it with
  the right stick, Done keeps the size (4.6), and the default spot is 0.33 m
  under the eyes (0.30 before; the live INI had 0.29), still over the hand
  measured against the chest on 2026-09-27.
- **"text zeilen machen noch einen luftsprung manchmal ... erst mittig
  oder woanders"**: open after this round; see 4.20 for what its log
  showed. Read through this
  round: the crosshair quad over the thing is already hidden until the
  row's anchor is the pick's (`targetSettled`), the row's anchor snaps on a
  new thing (`game::StepAnchor`), and the overlay's transform is set
  before it is shown (`HandHudLayer::Submit`). The one path left that
  shows the text "mittig" is the Info element not lifted for a frame: its
  tiles give no rectangle (hidden or unsized) while the engine still
  draws HUDInfoMenu at its vanilla place in the middle of the view, and the
  next frame it is lifted and jumps to the thing. Two logs for the next
  round, both limited: "Hand HUD: the Info element lifted / its menu
  there, no rectangle / ..." at every change of that state with the pick's
  ref, and "Hands: row on <ref>, frame 1..3 - hit ..., wanted ..., hang
  ..., m from the head" for the row's first three frames on a thing. A
  jump in the headset now has its frames in the log.

### 4.20 The tester's round of f62ce58 (2026-10-07, 21:45)

"1) ja passt 2) jetzt gehts glaube ich 3) nein 4) keyboard ist nun da!!
aber egal was ich drücke auf dem keyboard keine buchstaben kommen ins
textfeld 5) ja das war die tür wenn ich von rechts mit pointer auf die
tür gehe springt ein textfeld". Read from his log (OBVR.log.prev, 21:46).

- **The stow circle** (1): placed and kept - "Stow place: kept at 0.07
  right, -0.00 forward, -0.05 up, 0.54 m across"; the live INI has them.
- **The slap** (2): the tap's facing lines say 8 and 0 degrees, 33 units
  apart - within the mod's 51 by itself this time, the origin pull not
  needed; the mod's counter ran 1, 2, 3.
- **The dialogue view** (3), still "zu tief": his log in order -
  "Dialogue focus: eyes frozen=1 at .../148.30" (the first SetDialogCamera
  call, the live eyes at 148), then "Dialogue view: the camera's base held
  at 2328.6 4127.6 107.0" on the very next camera pass. So the engine's
  base was ALREADY at 107 by the first pass after its call, and the hold
  of f62ce58 held the lowered base. The shim's own path ran ("nothing to
  do", the original not called), so what lowers it is the caller's doing
  around that call, within one frame; not found. The hold now takes the
  base from TWO passes before the conversation was first seen
  (`g_dialogBaseHistory`), and its line prints this pass's base with the
  two before it, so the next log says whether two is enough. The other
  two conversations of the log (the tester's own) began with the base at
  141 and 168.5 - at the eyes - and were not lowered.
- **The keyboard** (4): "Keyboard: 0 character(s) typed for the RaceSex
  menu, Done" twice - the Done event came, no character event ever did.
  Valve's own sample (openvr, samples/unity_keyboard_sample/Assets/
  KeyboardSample.cs) reads the whole text with GetKeyboardText on each
  character event and on Done when not in minimal mode; the keyboard's
  ordinary mode keeps the text itself. So the text is now read back from
  the runtime on a character event and on Done, and the game is typed what
  changed in it since the last read: backspaces for what went from the
  end, then the rest (`vr::QueueTextDifference`, vr_keyboard_test).
  Character events with an empty buffer (the minimal mode) are typed as
  they come, as before. The line now says how many character events came
  and what the buffer held. Whether the race menu's name field takes the
  key taps once the keyboard is up is not shown yet.
- **The door's text** (5): his log's row lines on the door (181976D4):
  frame 1 "hit the pick's", frames 2 and 3 "hit none (the anchor's)" with
  hits 27 units from the first - the engine's own hits on the door,
  refused by the bound-plus-slack test of 4.18, so the row froze at the
  first hit and caught up in one jump when a hit passed the test again. The
  test is now only for the pick's first two frames on a thing (where the
  lagging hit of the last thing is possible), `vr::PickHitTrusted`
  (hand_hud_test); from the third frame the engine's hit on that thing is
  taken. The row's frame lines now print the bound (centre, radius) and
  whether the hit was within its slack - what the door's bound is, and why
  it refused, the next log says. The Info element stayed lifted through
  the whole log (its state changed only at the start): the "mittig" path
  of 4.19 is ruled out for that run.

### 4.21 The tester's round of 7fa4771 (2026-10-08, 19:37)

"1) buchstabe kommt. aber der nächst gewählte ersetzt dann den vorherigen
2) dialogs starteten bisher super 3) ah muss ich noch testen".

- **The dialogue view** (2): "Dialogue view: the camera's base held at
  ... 149.5 ... (this pass's ... 130.2, the one before ... 149.5, two
  before ... 149.5)" - seven conversations, the pass that first sees the
  conversation already lowered by 10-20 units, the one before it not. The
  hold from two passes before (4.20) stands; one would do.
- **The keyboard** (1): the log's lines, one per character event - "the
  buffer "y"" four times over for four presses of y, then "g", "h", "j"
  ... and "g" alone at Done after a dozen keys - so the runtime's
  GetKeyboardText answered the LATEST key and never an accumulated text
  (an accumulating one would have been "yyyy" and a dozen letters at
  Done), and every character event came with cNewInput empty. The
  difference-typing of 4.20 therefore backspaced the last key and typed
  the new one: "der nächste ersetzt den vorherigen". Now the keyboard is
  opened in its minimal mode (KeyboardFlag_Minimal, openvr.h SDK
  1.10.30: "makes the keyboard send key events immediately instead of
  accumulating a buffer") and each character event's key is typed as new
  input: the event's own cNewInput when it has one, the runtime's text
  when it is empty (`vr::KeyboardNewInput`, vr_keyboard_test); Done is no
  input. The log line prints both.

### 4.22 The tester's round of 69811f8 (2026-10-08, 19:54)

"1) ja nun geht es wie erwartet 2) ja passiert noch + neu dazu: bücher
hatten nun zwar den kreis aber keine namen mehr und kein hand symbol BUG".

- **The keyboard** (1): words type now; the minimal mode and the key per
  event (4.21) stand.
- **Books** (2, the bug): with the laser off items (4.18) a book under the
  laser was filtered like any item - no name, no reading hand, only the
  plain reticle's circle - although its Activate still opens it to read
  (4.6). A book is now never filtered (`game::LaserPickFiltered`,
  pick_hold_test): the laser gives its name and the hand as before.
- **The door's text** (2), still jumping. His log's row lines on the door
  (1AC6CE50, bound radius 52) were all "within its slack" this time - the
  4.20 freeze is gone - and what the log shows instead is the pick leaving
  the door for a thing with a bound of radius 482 at the room's middle
  (1AC6CD90; 1C2396C8 the run before), hit at floor height all over the
  room (496,-6,-89 ... 853,7,-59), which the engine's own grab once took
  ("the engine TOOK it (target now 1AC6CD90 ...)"). Its row hangs under
  the hit and trails a fast sweep (710 to 770 in three frames, the hang
  713 to 719); coming from the right onto the door the row goes from that
  thing to the door, or the other way. What it is the log does not say
  yet: the row's first-frame line now prints the thing's form type and
  name, so the next log names it. The pick's one-frame flicker to another
  thing (frame 2 of 4227, "the pick's frame 1 on it") is held off by the
  row's settle as meant.
- **The Info element** without a rectangle while the pick was on 191936CC
  (bound radius 160), three times: the game drew no info for it in those
  frames; noted, not pursued.

### 4.23 Hands "komplett verzerrt" after loading a female character (2026-10-08)

The tester: "ich hatte new game getestet -> ging. aber dann einen anderen
spielstand mit nem weiblichen char geladen -> die Hände waren komplett
verzerrt! BUG".

- **His log** (OBVR.log of 19:54): the new game's hands were drawn as
  4047 and twice 2162 triangles; after the second load (the Load menu at
  5918, closed at 6183) the hand shapes were new ones ("Hand" at 1C81765C
  hidden, 2239 and 2214 triangles sealed) while the skeleton stayed - the
  same Torch, ForearmTwist and Weapon node addresses before and after, so
  the engine kept the first-person skeleton and replaced the body shapes.
  No "a glove's skin ..." line came for the new hand shapes, though their
  skins were new objects: their addresses were the old skins' (freed and
  made again at the same place), and `StepGloveElbows` found its old
  records for them.
- **The cause**: a swap record (`Swapped`) was keyed by the skin's
  address alone, and held the old skin's bone list. For a skin "already
  known" the step wrote `bones[i] = original[i]` - the male hand skin's
  bone pointers, in the male skin's order and count - into the female
  hand skin's bone array, whose weights index bones by their own order.
  Every vertex was then skinned to the wrong bone: "komplett verzerrt".
  The Arms skins (`StepForearmStumps`, `GiveAllBack`) had the same hole.
- **The fix**: a record is used only while the skin's bone array is still
  the one it was made from - the same count, every slot the recorded bone
  or one of OBVR's own nodes (`SwapRecordHolds`, arm_stump_test). A record
  that fails is dropped without a write and logged once ("Hand bones: the
  skin ... came back with another model's bones ... the old record
  dropped, the skin taken as new"), and the skin is recorded afresh from
  its own bones. **Confirmed** (the tester, 2026-10-08, 20:15: "hände sind
  nun fixed"): his log of a new game followed by the load - "Hand bones:
  the skin 131A2B2C came back with another model's bones (36 now, 6
  recorded) - the old record dropped, the skin taken as new" - the
  6-bone skin's address taken by a 36-bone one, as read above.
- **Left as is**: `PinHandBone` keys its bone on the first-person root; a
  skeleton replaced under the same root address would keep a freed bone.
  His log shows the skeleton kept across loads, so not reached here.

### 4.24 The tester's round of ebd89f3 (2026-10-08, 20:11)

"1. ja 2. ja jetzt schneller, ich denke das problem kommt wenn man von
einem objekt zum anderen springt. der übergang könnte generell weicher
sein."

- **The hands** (1): right again. His session loaded the female
  character straight from the main menu (the bare hands' lid from the
  first frames, no new game before it), so the stale-record path of 4.23
  had nothing to drop in this log; "came back with another model's bones"
  is still to be seen after a new game followed by that load.
- **The row from thing to thing** (2): the freeze of 4.20 is gone ("jetzt
  schneller"), and what is left is the snap itself - the row, the ring and
  the quad jumped to the next thing the pick settled on. His log of this
  session shows it on a bookshelf: the pick going between "Darkest
  Darkness" and "The Locked Room" (books 23 units apart) and to
  "Denyiir" (an NPC) over and over, a snap each time. Now the three glide
  (`game::StepAnchor` with a glide: a time constant of 0.12 s from where
  the last thing was, the ordinary 0.08 s again within two units of the
  new one; a thing taken up within 0.3 s of losing the last one glides
  from where that one was left; pick_hold_test). The row's text changes
  at the settle as before, its place slides. The quad's hover is eased
  on its own from the row's wanted hang (`g_hoverAnchor`), not built from
  the row's eased point - that way its height does not jump to the new
  thing's bound while sliding sideways. The pick's aim (`g_aimAnchor`)
  never glides: a ray aimed between two things hits neither.
- **Open**: the pick itself still alternates between two things the ray
  sits between (#69); the glide softens what is shown, the settle of
  0.08 s decides how often. Not seen in the headset.

### 4.25 Two slap noises with the mod on (2026-10-08)

The tester: "beim slappen von npcs höre ich 2 slap sounds whl unserer und
er vom 'put it in place'. das fixen i guess aber nur wenn dieser mod in
der load order da ist und das feature in seiner ini an ist."

- **What played**: with the mod loaded, OBVR played the mod's own slap
  noise (its SOUN, by the engine) the moment the hand struck, and set the
  mod off by the grab tap; the mod's sequence then played the same noise
  itself with its animation (zzPiiiPAnimTimerOS: "playSound
  zzPiiiPSlapNoise" at 1.02 s of a 1.6 s clock set in
  zzPiiiPzFunctSlapperInit - about 0.6 s after the slap). Two noises, the
  same one.
- **Now**: OBVR plays nothing at the slap with the mod on and waits
  through the tap's watch (24 frames). The mod's sequence begins with
  "modAV encumbrance 2000" on the player (zzPiiiPzFunctSlapperInit); a
  step of the player's encumbrance of 1000 or more within the watch says
  it has started, and the noise is the mod's with its animation ("Shove:
  the mod's slap sequence started ..."). The watch over without it - the
  mod's own checks refused the slap - OBVR plays the mod's noise then, for
  the slap that was dealt ("... did not start within the tap's watch ... the
  mod's noise played by OBVR"). `game::ReadPlayerEncumbrance` (actor value
  11, as the dodge's fatigue cost reads it); `game::StepSlapNoiseWait`,
  shove_test.
- **The mod's switches**: its part is taken only with the mod loaded AND
  its master switch (zzPiiiPVarsQ.sEnabled) AND its slap feature
  (zzPiiiPVarsQ.sSlapper, the INI's) set - both read from its quest
  variables at the slap (`SlapModOn`). Loaded but off, the slap is OBVR's
  own throughout, with OBVR's own noise and the game's gasp, as without
  the mod; the log line says so.
- Not seen in the headset.

### 4.26 The tester's round of 915c1dd (2026-10-08, 20:40) and the next asks

"getested: slappen geht gar nicht mehr", and before it: "wenn ich gekilled
werde dann bleibt mein char ... halben meter über dem boden schweben und
droppt dann nach paar sekunden erst zu boden", "waffen ziehen soll nicht
gleich als hit zählen", "wenn ich schwinge zählen oft mehrere swings".

- **"slappen geht gar nicht mehr"**: his log of that session (OBVR.log,
  20:28-20:40, the first with 915c1dd) has no "Shove:" line at all - not
  even the "Put it in its Place ... is loaded" line the first slap writes -
  so no slap reached the shove code; the session before (c392ccb) slapped
  as ever. What the log shows through his attempts: "both fists are up -
  blocking", "the weapon's body made", and every yield line saying "a
  weapon or the fists in hand" - the weapon or the fists were readied, and
  a shove or a slap wants the weapons away (`ShoveFor`: not with the weapon
  drawn, not with a fist, not with the grip held). Nothing in 915c1dd
  touched that path. Not proven, since a refused hand left no line: now it
  does - "Shove: the right hand at n m/s towards <ref> refused - the weapon
  or the fists are readied; / the hand is a fist; / the grip is held;
  (...)", once a second, twenty lines - so the next log says why.
- **The body half a metre over the ground when killed**: `[Look]
  DeathBodyUpMetres` is 0.50 in his live INI (the template and the
  default are 0), and the held death view draws the body that much above
  where it lies (game::ShiftDeadPlayerBody, "Death: the body is drawn 35
  units ahead of the held view" in his logs - 35 units, the offset's
  length, is that half metre) until the load prompt releases the view, when
  the body is drawn where it is: the "drop". OBVR did not change his INI;
  the settings row "Death body up" (or the INI key) at 0 is the fix he
  asked for: the body falls with its ragdoll, drawn where it falls.
- **A weapon drawn counted as a swing**: his log - "ready weapon done - the
  game shows the wanted state after 0.12 s" then at once "a light swing,
  2.7 m/s at its fastest, 0.08 m long". Now the frame a melee weapon comes
  into the hand starts a grace of 0.6 s (`vr::StepDrawGrace`,
  hand_mode_test) with the swing detectors kept idle and no strike; a
  weapon in the hand from the first frame of the mode starts none.
- **Several swings for one**: his log - swings of 0.24, 0.15, 0.19, 0.27,
  0.31 m ending frames apart, each striking the same man (health 34 -> 26.6
  in five), and "a light swing ... 0.03 m long". The detector ended a swing
  on the first frame under half the speed, and the rest of the stroke was
  the next swing; the way back another. Now (`vr::StepSwing`,
  hand_mode_test): a swing ends only once the speed has stayed under half
  the threshold for 0.06 s (a dip is the strike's own jolt); after a swing
  nothing starts for 0.25 s (the way back); a swing shorter than 0.10 m is
  a twitch with no verdict, and strikes and the swish wait until a swing
  has travelled that far (`SwingLongEnough`). Not seen in the headset.

### 4.27 Crouching in the room sneaks (built 2026-10-08)

The tester: "bau ein dass wenn ich in real life crouche dass auch ingame
als crouch/sneak mode on zählt und vice versa".

- `[Hands] CrouchSneak` (on by default; settings "Crouch to sneak") and
  `CrouchDropMetres` (0.30; "Crouch depth"). The head's height in the
  tracking space (the seated universe OBVR poses in, metres) against a
  standing height: the head's highest since the last recenter, followed
  slowly downwards while standing (30 s time constant - a player who
  settles lower), never while crouched, taken anew at a recenter
  (`HandModeFrame::recenterSerial`). Under it by the drop: crouched; back
  above it by half the drop: standing - a hysteresis against a head that
  bobs at the line.
- A crouch begun or ended asks the game's sneak to follow by its key, the
  way the hold mode taps it (`StepSneakTap`: once, then again after 0.5 s
  until the game shows the wanted state), and gives up after 2 s - a sneak
  the game refuses is not asked for all day. A sneak toggled by the stick
  while standing is left alone; only a change of the crouch speaks. Not
  judged in a menu or out of the world; the standing height is kept
  across. `vr::StepCrouchSneak`, hand_mode_test; the log says "Hands:
  crouched in the room - the game's sneak asked for (sneaking now n)" and
  "stood up ...".
- Not seen in the headset. Open: a player who plays seated has the seated
  head as the standing height; leaning down 30 cm would sneak - the depth
  is theirs to raise, or the switch to turn off.
- **Fixed 2026-10-24 (the tester, the same day): a real crouch also made the
  camera jump down.** "notiere in specs dass crouchen in real life auch einen
  kamera sprung nach unten verursacht. wegpatchen (default an)."
  - Measured (crouch-camera.txt 19:32, the head 45 cm down): the engine's
    eye stood 117.9 units above the feet and 93.2 once the sneak was on -
    24.7 units (0.35 m) lower, eased over 8 frames (about 0.1 s at 75 Hz) as
    the sneak began and back over 8 as it ended. The eyes fell 56.1 units
    (0.80 m) for the head's 31.5 (0.45 m): the head's drop and the sneak's.
    The first-person camera is the skeleton's Camera01 (FUN_0066b710 reads
    its world translation); Camera01's own local height stayed at 118, its
    parents carried the drop. With the head pitched (body-ik.txt) the drop
    was 21.1, and the standing eye moves 118.7 to 119.9 with the pose.
  - Built: `[Hands] KeepEyeHeightSneaking` (default 1, Settings "Hands:
    moving", "Sneak keeps eye height"; camera/SneakEyeHold.h). In Full VR the
    engine's eye is held at its height above the feet on the last frame
    before the sneak: the lift is what the engine took away, frame for frame,
    so its ease cancels. After the sneak the lift follows the eye back up;
    once the eye is within 1.5 units of the height held and has stopped
    moving (under 0.2 a frame) what is left fades out over 0.3 s, and an eye
    still low after 1 s fades out the same way. Every sneak in Full VR, the
    stick's too: the head is the only height there (the question this entry
    left open, decided so - a standing player sneaking by the stick keeps
    the standing view; the sneak eye on the HUD still shows the sneak).
    Third person or a ride keeps the standing height for the first person
    after it, a load forgets it (the next character's height is its own).
  - Log: "Camera: the sneak lowers the engine's eye - held at the standing
    height", "... back at the standing height - the hold ends, the rest
    fades", and the engine's eye with the lift for 40 frames after each
    change of the sneak (six a game) and at every mark.
  - sneak_eye_hold_test with the measured frames; crouch-camera.txt PASS
    19:51 on the final build: the eyes 31.5 units down crouched (-140.6 to -172.1, the head's
    45 cm alone), the engine's eye plus the lift 117.8 to 118.0 in all 170
    traced frames of both changes, a stick sneak standing at -140.6;
    crouch-camera-off.txt (the setting 0) FAIL on the hold's lines, the eyes
    56.1 down (19:39, 19:48); body-ik.txt PASS 19:47 (0.6 left after the
    sneak, faded - the build before third person kept the height).
  - Not covered: a save loaded while sneaking has no standing height until
    the sneak ends (the game's drop shows till then); swimming and a sneak
    are not looked at; in the headset not seen.
- **Fixed 2026-10-26 (the tester, after his headset): the stick's sneak no
  longer crouched.** "sneaken mit button geht nun nicht mehr. in real life
  geht, der kamera sprung ist dann auch weg sogar. aber nun geht der button
  nicht mehr. er geht zwar in den sneak mode aber der player body bleibt
  stehend". The decision above (every sneak held, the stick's too) was the
  wrong one: in his log of 2026-10-25, 8 of the 11 sneaks were the stick's,
  each held 24.5 units up - sneaking, but the view and the body standing.
  - Built: only a real crouch's sneak is held - the head crouched in the room
    when it begins (`SneakEyeHoldInput::crouched`, the hand mode's
    `StepCrouchSneak`, a frame old in the camera update), or crouching during
    it, the lift then coming in over 0.3 s ("the head crouched during the
    sneak - its drop held from now, coming in"); it stays held to its end, as
    standing up ends that sneak a few frames later. A sneak by the stick or a
    button with the head standing is the game's own: the engine's eye and the
    body go down with it, said once ("a sneak with the head standing (the
    stick's or a button's) - the game lowers the eye and the body, not
    held"). Without `CrouchSneak` no crouch is known, so nothing is held.
  - sneak_eye_hold_test: the stick's sneak not held through the measured
    ease and rise; a crouch during it held from then, rising to the whole
    drop in a third of a second; standing up held to the sneak's end; the
    measured flows as before with the head crouched.
  - crouch-camera.txt PASS 2026-10-26 19:55 (Linux, headless, c888c3bafaefa0ea):
    the real crouch -140.6 to -172.1 (the head's 31.5 units alone, lifted
    24.6) as before; the stick's sneak standing -140.6 to -165.2 (the game's
    24.6, lifted 0) and back to -140.6; the stick's sneak then a crouch during
    it -172.1 (lifted 24.7). crouch-camera-off.txt FAIL as it must (the hold's
    lines missing). The body crouching with the stick's sneak is the game's
    own pose and was not looked at in a picture; the headset's to see.

### 4.28 A container's menu over the container, the world running (built 2026-10-08)

The tester: "bau mal ein dass wenn ich einen container markiere und A
drücke das inventory menü des containers geöffnet wird (und zwar als
overlay über dem container und nicht als cinema screen) aber mit dem game
unpaused (neue setting mit default on). ähnlich wie die fallout mods".

- `[Look] ContainerInWorld` (on by default; settings "Container over the
  chest"), `ContainerPanelScale` (0.6; "Container panel size"),
  `ContainerPanelRaiseMetres` (0.35; "Container panel height").
- **The place**: as the ContainerMenu opens (one episode, the dialogue's
  shape: `g_containerMenuEpisode`), the thing activate was last pressed on
  (`g_activatedRef`, within the last 180 world frames) gives its bound; the
  menus' room anchor is set the menus' distance short of a point the raise
  (0.15 m) over the bound's CENTRE - not its top: the bound is a sphere
  round the diagonal, a chest's 0.66 m, and over that the panel "schwebt"
  (the tester, 2026-10-08) - along the level line from the head, heading at it
  (`vr::ContainerAnchor`, dialog_panel_test) - so the panel, which hangs
  that distance ahead of its anchor, lands over the chest, facing the
  head, at the container scale of the menus' width. Needs the menus in
  the room (`Render.Menus=world`, `HudAnchor=world`), as the dialogue's
  panel does; a container menu opened with nothing activated lately (a
  script, a pickpocket) keeps its usual place, said once in the log.
- **The world running**: the IsMenuMode sites of the update step
  (game/MenuPause.cpp) answer "no pause" for the ContainerMenu on this
  switch alone, whatever `Render.UnpausedMenus` says
  (`WorldPausesForMenu(..., containerRuns)`, menu_pause_policy_test); the
  sites are redirected when either is on.
- The laser works the panel wherever it hangs, as on every menu. Not seen
  in the headset. Open: a body looted from close by puts the panel low
  over the corpse; the raise is the knob.
- **The crash of 2026-10-10** (fixed the same day): the tester dropped a
  weapon in the inventory and the game crashed in OBVR
  (CobbCrashLogger: EIP OBVR+0x71BAF, `game::RefWorldBound`, `movq
  xmm0,[edx+20h]` with edx 0x3F800000). The bound was read every frame for
  the 180 frames after an activation, whatever menu was up - and the thing
  activated was a weapon picked up: deleted as it went into the
  inventory, its memory handed to the next allocation (the drop's), so the
  node pointer read through the old address was a float, 1.0. Now the
  bound is read only while the panel waits to be placed
  (`DialogRecentreDue` wants nothing else), and only while the address
  still holds what was activated - the same vtable and form id, neither
  deleted nor disabled (`game::RefFingerprint`, ref_fingerprint_test). The
  same check guards the other references remembered across frames: the
  reach's target and the next one of a switch (4.31, 4.35: one gone is
  "gone" and never activated), and a thrown thing in flight (picked up
  again: no longer followed).
- **The crash of 2026-10-12** (fixed the same evening; the tester took the
  shield from the floor once more that night on the fixed build - "kein
  crash"): the tester pressed A on a Steel Shield lying in the world - TakeOnlyByHand
  off, so the game's own Activate took it - and the game crashed in OBVR
  (CobbCrashLogger: EIP OBVR+0x808AB, `game::RefBaseFormType`, from
  `UpdateHandMode` at Present; esi the shield's reference 1C8A325C, eax
  0x3F7E0010 - a float where its base form pointer had been). The same
  class as 2026-10-10, two holders further on: the pick's hold
  (game/PickHold.h, 2026-10-06) kept the held item through its 0.15 s grace
  once no hand reached for it - and the cell's walk no longer met the
  deleted shield, which to the hold looked like "not reached for" - and the
  ring's settle (`StepRefSettle`) kept the thing it showed 0.08 s more;
  the engine deleted the reference the frame it took the shield and its
  memory went to the next allocation. Three things changed. `FindNearestItem`
  says whether the held item was met in the cell at all (`keepAlive`,
  `KeepAliveVerdict`: gone only after a complete walk did not meet it) and
  the hold lets a gone one go at once ("Pick: ... is gone from the cell -
  let go at once"). The settles for the ring and the info row carry the
  fingerprint of what they show and drop it the frame it fails
  (`SettledRef`; a gone thing is nothing that frame even where the engine's
  slot or the pick still name it). And the engine's crosshair slot is taken
  for a reference only while what is there is one (`RefLooksLive`: a game
  vtable, neither deleted nor disabled) - whether the engine clears that
  slot itself the frame it deletes a thing is not known. Every item the pick
  finds now carries its fingerprint (`NearItem::print`), asked before the
  aim's ray and the harness's items line read through it. pick_hold_test
  and ref_fingerprint_test cover the new flows; `activate-takes.txt` is the
  crash's own path (the hand on a dropped sword, A pressed; PASS 2026-09-27,
  before the hold existed) and expects the "gone" line now - to be rerun.

### 4.29 The tester's round of 0bbd454 (2026-10-08, 21:18) - read 2026-10-09

"1) joa geht nun. slap sounds kommen manchmal nicht oder abgehackt ...
aber es ist okay 2) jap das geht. nur kam dann das Esc menü nicht musste
es mit B herholen 3) ja geht. etwas den wert verringern though 4) geht wie
erwartet. die 30cm sollten in den settings einstellbar sein 5) tafel
schwebt über der kiste ... das das menü wirklich auf dem objekt liegt
aber ausgerichtet zu meinem sichtfeld. außerdem muss noch der orange
shader weg."

- **The slap** (1): nine slaps in his log, all through the shove code
  ("staggered ... in the face ... the mod set off by a grab tap - its
  noise waited for"); five "the mod's slap sequence started (the player's
  encumbrance 39 -> 2039)" - the mod's noise - and four "did not start
  within the tap's watch (39 -> 39) - the mod's noise played by OBVR":
  the mod refused those (its own checks; a dialogue opened right after
  most slaps, the slapped one addressing him), and OBVR's noise came
  0.27 s late. "manchmal nicht oder abgehackt" fits a noise cut by the
  dialogue menu opening on it; left as is, as he said.
- **The Esc menu after death** (2): his log has "the death view is held
  still", then the Pause menu 729 scene calls later; the session before
  (c392ccb) 720 - the same pattern, and neither log can tell a menu he
  opened from one the game opened. New line: "Hands: the menu key n s
  after death - the game had shown no menu of its own by then / had a
  menu up already", so the next death says whether the game's own load
  prompt was late or never came. Oblivion.ini holds no death reload time
  (only bForceReloadOnEssentialCharacterDeath, bTrackAllDeaths).
- **The swing's values** (3): the rest after a swing 0.25 -> 0.18 s, the
  twitch length 0.10 -> 0.08 m, the draw's grace 0.6 -> 0.45 s.
- **The crouch depth** (4): it is in the settings already - Hands,
  "Crouch depth" (0.1-0.6 m), `[Hands] CrouchDropMetres`.
- **The container's panel** (5): it hung over the bound's top, and a
  chest's bound is a sphere round its diagonal (radius 46 units: 0.66 m
  over the middle, 0.35 m raise on top): "schwebt über der kiste". Now
  over the bound's centre plus the raise (0.15 m by default, -0.5 to 1 in
  the settings), facing the head as before - on the thing, as the ring
  and the hand's row sit on it. And no menu shade behind it: the world
  runs there and is meant to be seen ("der orange shader muss weg"). The
  switch he asked for is the "Container over the chest" row (Screen),
  `[Look] ContainerInWorld`.
- **Weapon weight**: a proposal, docs/physical-combat-spec.md section 6:
  the drawn hand and weapon pulled after the controller by a spring whose
  time constant grows with the weapon's weight, capped, the strike fed the
  drawn blade, one slider `[Hands] WeaponWeight` 1-100 %. Built the same
  day, 4.30.

### 4.30 The weapon's weight: the drawn hand trails the controller (built 2026-10-09)

The tester: "und setze jetzt um deinen vorschlag. Mir ist nur wichtig das
der ingame weight wert der waffe in die gewichtung mit einfliesst".

- The item's own weight, read from the WEAP form (`game::WeaponWeightOf`,
  `addr::kWeaponWeightOffset` 0x7C), sets the lag and nothing else does:
  the time constant is `0.12 s * clamp((weight - 3) / 40, 0, 1) *
  slider`, so an iron dagger (3) sits on the hand and a warhammer (42)
  trails a fast swing by a hand's breadth; both hands on the handle cut
  it to 0.4. A cap of 0.25 m and 35 degrees (times the slider) bounds the
  gap. `vr/WeaponWeight.h`, pure; the design, the decisions and what is
  open are in physical-combat-spec.md section 6, "Built".
- The lag is of the controller's pose in the room (tracking space), then
  put relative to the head: a turned head does not swing the weapon.
- Who takes the drawn pose: the weapon hand's pin, the two-hand grip,
  the strike by motion (the hit lands where the weapon is seen), the
  hands' Havok bodies and the push. The laser, the ring, the reach, the
  grab and the swing detector keep the controller's. Bows, staffs and
  the fists do not lag; nor anything while the hands are adjusted.
- `[Hands] WeaponWeight=40` (1-100 %; settings "Weapon weight (%)"), hot
  reloaded. 1 % is the controller.
- `[Hands] WeaponSwingThrough=1` (settings "Weapon swing-through"; the
  tester: "ja machen wir das nachschwingen auch aber hinter einem feature
  toggle (default on)"): the weapon trails a moving hand as the plain lag
  does - the weight - and has momentum besides: a hand that starts leaves
  it further behind for a moment, a hand that stops is overrun by it, by
  about half the trail, and it swings back (a spring, a drag against the
  room and a mass; the damped oscillator's closed form, damping ratio
  0.4, omega 2 x 0.4 / tc). Off, the plain lag that only trails. The
  first version damped relative to the hand and lost the weight; see
  physical-combat-spec.md section 6.
- The log: "Weapon weight: <name> <weight>, time constant n ms at n %,
  cap n m / n degrees" once per draw - the first headset run checks the
  figure against the inventory row - and the largest gap of each of the
  first six swings with a lag.
- Tests: `weapon_weight_test` and `TestWeaponWeightInMode` in
  `hand_mode_test`; 123 pass. Not seen in the headset.

### 4.31 Opening by reaching: chests, bodies, locks and pockets (built 2026-10-09)

The tester: "fang an. alles hinter einem feature flag. default an. Eine
offene, leere Hand nah am Container, aber auch nicht kurz gehalten, ich
muss mich nur mit der hand nähern. Verschlossene Container auch hier wenn
ich mich näher kommt dann das Schlossknacken minigame wie das neue menü.
wenn das bestanden ist das neue menü. stimmt dann bei taschendiebstahl wir
schauen mal." Feasibility in docs/container-touch-spec.md.

- `[Hands] ReachOpens=1` (settings "Open by reaching"), `ReachOpenMetres`
  (0.10; "Reach to open (m)"), `ReachCloseMetres` (0.45; "Away to close
  (m)", kept beyond the open one by `vr::ReachCloseMetresFor`).
- **Opening**: a free hand (`vr::HandFreeToOpen`: tracked, grip open, not
  a fist, holding nothing, no weapon or fists drawn) within the open
  distance of a container (base form 0x17), a body (a dead Character or
  Creature) or - with the player sneaking - a living one not in combat
  (`game::FindReachTarget`, the player's cell's references) activates it
  at once, no dwell: `TESObjectREFR::Activate(player, 0, 0, 1)` as the A
  button ends in (0x004DD260, `game::ActivateByPlayer`). Not while the
  stick walks the player (passing by opens nothing), not with a menu up,
  and not when an item the same hand is at is nearer than the container
  (`vr::ItemGoesFirst`: the bottle on the desk is taken, the desk stays
  shut).
- **The distance**: a container's, to its model's box in its own frame
  (`vr::DistanceToBox`; the vertices read the way NearbyItems reads them,
  checked against their bound) - a chest's bound sphere reaches 0.66 m
  from its middle; an actor's, to its "Bip01" bones less 8 units of flesh
  (`vr::DistanceToBones`); the bound at 0.6 of its radius when neither
  reads (said in the log).
- **What comes of it** (`vr::StepReachOpen`, phases Idle, Opening, Open,
  Lockpicking, Rearm): the ContainerMenu - its panel over the thing as for
  A (`g_activatedRef`), the world running; the LockPickMenu for a locked
  chest - over the chest too, the world running (`WorldPausesForMenu`'s
  `lockRuns`, `ContainerPanelUp`), no shade; when the lock gives with the
  hand still there, the chest is activated again and its menu comes, or
  the game's own opening is taken as open; any other menu (a
  conversation, a message, an arrest) is left to the game; nothing for 30
  frames (a key needed, no picks) is left too.
- **Closing**: the hand (any tracked one, free or not) beyond the close
  distance closes the container's menu or the lock's minigame the reach
  opened - the engine's close-all-menus (0x00579770, verified by its first
  twelve bytes; `game::CloseMenus`) - never under the quantity popup,
  never a menu the reach did not open. Then the reach waits for the hand
  to leave before the same thing opens again (closed with B while the
  hand is still there: not reopened).
- **The panel faces the eyes** (the tester, 2026-10-09: "achte noch darauf
  dass die overlays so geneigt sind dass sie direkt zum headset schauen
  also nicht in der luft schweben senkrecht"): `vr::ContainerAnchor`
  turns the container's and the lock's panel along the full line from the
  head to the thing - tilted back over a chest below the eyes, down under
  a shelf above them, its edge kept level (a pitch, never a roll) - and
  `HudLayer::AnchorAt(pose, keepTilt)` keeps that tilt (every other anchor
  is levelled as before). The tilted anchor is dropped as the container's
  menu goes, so the next menu is placed level where the head looks. The
  dialogue panel and the HUD already hang at eye height, facing the eyes.
  The log's panel line gives the tilt (88 degrees in the hand script: the
  chest lay under the player).
- **Episodes by the top of the stack**: the container's and the lock's
  menu episodes now also look at `TopVisibleMenu`, not only at
  ActiveMenuId (the menu under the cursor): a menu opened by reaching
  never had the cursor on it, and its panel was not placed (hand script
  reach-open, first runs).
- Log: "Reach: <ref> reached - activated / its menu opened / the hand left
  - closed / the hand is away - armed again ..." with the hand's and the
  target's distances and the top menu; at a hand script's mark a state
  line (free hands, weapon, grips, fists, moving, the nearest thing within
  2 m and its bound).
- Tests: `reach_open_test` (every phase and its exits, the distances, the
  hand and kind rules), `menu_pause_policy_test` (the lock's switch).
  Hand script `reach-open.txt`: PASS 2026-10-09 (an empty chest placed by
  the console - it landed under the player, not 60 units ahead - the open
  hand brought down onto it: activated, its menu up with the world
  running, the panel over it, the hand away: closed, armed again).
- **Not exercised yet**: the lock (`game::RefIsLocked` reads ExtraLock as
  xOBSE lays it out, vtable 0x00A357B8 checked - not read in a run), the
  minigame over the chest with the world running, the reopen after a
  picked lock, a body, a pocket. Headset test open.

### 4.32 The weapon stops at walls (built 2026-10-09)

The tester: "waffen kollisionen mit allem ... fang an", with the decisions
of docs/weapon-collision-spec.md section 8 (2026-10-09): past the cap the
weapon lets go and passes through ("Variante A"), the blade rests on a
person held there slowly, a parry stops the whole blow, a short hit-stop
on a landed hit. This is phases 1 to 3 of that spec - walls, the clutter a
fast swing passes, and the measuring; bodies, parries and shields follow.

- `[Hands] WeaponStopsAtWalls=1` (settings "Weapon stops at walls"),
  `WeaponLetGoMetres` (0.60, 0.30 until 2026-10-10 - the tester: "das waffen stoppen bei 0,3 ist generell zu früh"; "Weapon lets go at (m)"), `WeaponLetGoDegrees`
  (45, INI only); `game::BladeContactSettingsFor` holds them to 0.05-2 m
  and 5-180 degrees.
- **The step** (`game::StepBladeContact`, game/BladeContactLogic.h): the
  drawn weapon hand HandMode answers - behind the controller by the
  weapon's weight - is swept from where it was drawn the frame before:
  five points of the blade (guard, quarters, tip), each a ray of the
  world's pick reaching 1.5 units past its end. The first thing on a ray
  that is fixed (a fixed or keyframed body: layers STATIC, TERRAIN, a door)
  holds the blade 1.5 units short of it; what is left of the move along
  the surface is swept once more (a blade pressed to a wall scrapes along
  it); a ray goes on past clutter and the dead (dynamic bodies) and past
  water, triggers, controllers and the pick layers. A pose across
  something along its length (a post between two points) is not taken -
  the stop, then where it was, then letting go.
- **Let go**: held more than the cap from where the spring would draw it,
  or turned more than the angle: the weapon goes back to the hand and
  passes through. **Through, it strikes nothing** (the strike by motion is
  skipped) until the blade is free again: nothing across it along its
  length, nothing between the eyes and its guard. A blade taken up inside
  something (the first frame, a jump of the camera over 40 units or 15
  degrees: a teleport, a snap turn) passes through the same way.
- **Written back** into `g_hand.weaponHandRotation` and
  `weaponHandOffsetUnits` before the strike, the push and the Havok body
  read them, so the bones are pinned where the blade stopped; the two-hand
  grip follows it. The blade's span is the drawn weapon node's
  (`BladeSpanFromNode`) read against the pose the bones were pinned to,
  kept until it has stood apart for 90 frames (`StepBladeSpanCache`), anew
  for another weapon.
- **Clutter**: what a sweep's ray passed that moves is given the passing
  point's speed (`KickBodyByBlade`, WorldPush's push) - the cure for the
  open bug "the sword's tip sometimes passes through" thin things between
  two physics steps.
- **Felt and heard**: a pulse on the weapon hand at each touch by the
  speed into the surface (the lightest up to 0.45 m/s, full from 3 m/s), a light one
  every eighth frame while it scrapes; from 1.5 m/s the weapon's knock
  (Oblivion.esm's WPNHitBladeX 0000C3C4, WPNHitBluntX 0000C3C7), at most
  four a second.
- Log: "Contact: the blade met body <b> (layer, motion) at ... - its point
  0..1 of the way to the tip, m/s into it", "Contact: let go - ...",
  "Contact: the blade free again", "Contact: <n> frames with a blade drawn
  - rays a frame, ms a frame"; at a hand script's mark a state line.
- Tests: `blade_contact_test` (every kind, the ray past clutter, turns,
  the sweep and its margin, every flow of the step, the jump, the span
  cache, the settings, the feel). Hand script `blade-wall.txt`: PASS
  2026-10-09 - a longsword drawn by the holster, pointed down and lowered:
  it met the floor (layer 1 STATIC, motion 7 fixed) at -256 with the feet
  at -258.5, held its tip at -254 while the hand's went to -261 and -272,
  let go at 24.2 units, through, and was free again raised; 2.0 rays and
  0.004 ms a frame.
- **Not exercised yet**: a wall (only the floor was met), the slide along
  it, a fast swing's kick of a cup, the knock's sound and the pulse (the
  harness has no controllers to feel), a two-hander. Headset test open.

**The living (built 2026-10-09, the same day; spec section 4 C and decisions 2 and 4):**

- `[Hands] WeaponStopsAtBodies=1` ("Weapon rests on people") and
  `WeaponHitStop=1` ("Weapon hit-stop").
- **Capsules on their bones** (`game::CollectBladeBodies`, game/BladeBodies.h):
  the high-process actors near the blade (the strike's own walk), alive,
  not the player; 18 "Bip01" bones found by name through the root's
  GetObject once per actor and root, kept and checked by name each frame;
  13 capsules (`BodyCapsulesFromBones`: a head reaching 9 units past its
  bone, neck, three torso links, arms, legs; radii 3.5-10 units times the
  actor's scale - proposed for a human, not measured on the meshes); with
  fewer than six bones the bound's column.
- **Slow, the blade rests on them** like on a wall (`SweepBlade` with
  `BladeLiving`), sliding along; pressed on past the cap it goes into them
  - let go, but not "through": they are passed and the blade still strikes.
- **A swing goes in and passes** (PLANCK's rule): a swing into someone, or
  a blade that finds itself in them (they walked into it), passes them
  until it has been out of them for 0.22 s (`BladePassLedger`). The hit is
  still the strike by motion's, unchanged.
- **The hit-stop** (`HitStopShare`): from the frame a swing goes into
  someone, the blade goes a quarter of its way for three frames, then a
  half, three quarters, all - the weapon only, never the view. A strong
  pulse on the weapon hand as it goes in, a light one when it comes to rest
  on someone (no knock sound on a body).
- Log: "Contact: <actor>'s skeleton read - n of 18 bones", "Contact: the
  blade rests on <actor> ...", "Contact: pressed on into <actor> ...",
  "Contact: a swing went into someone ..."; at a mark "Contact: people - n
  near (capsules), passed, resting on, swinging, hit-stop frame" and the
  first three capsules.
- Tests: `blade_contact_test` (segment into capsule, segment distances, the
  capsules from bones, the column, the ledger, every flow with people: rest,
  press in, swing in, pass while in, free again, walked into, a wall behind
  someone, taken up inside; the hit-stop).
- **A limb between two points** (found in the hand script): held slowly,
  the blade crossed a thin arm between two swept points, and the next frame
  found it in them and passed them - it went straight through. A pose with
  the blade across someone not passed is now refused like a post
  (`PersonAcross`), and they hold it.
- **The rest found by sliding**: the blade held by the floor and slid along
  it into someone lying there now rests on them (the slide's contact is
  the one that holds it); "rests on" is said whenever the person it rests
  on changes, not only on a touch from the air.
- **Harness**: `blade-body.txt` PASS 2026-10-09 - a beggar placed and
  frozen (`tai`; PlaceAtMe put them behind the player, lying, 80 to 120
  units off), the blade turned slowly round the player at chest height and
  then level just above the floor: "rests on" the beggar, "pressed on into"
  them at 21.2 units, and in the fast circle "a swing went into someone"
  in the frame the strike by motion met them, the hit-stop running; at most
  4.4 rays and 0.008 ms a frame. `blade-wall.txt` PASS again on the same
  build.

**The living hold a swing and a punch (built 2026-10-15; spec section 17,
the tester: "mach es wie in blade and sorcery"):**

- `[Hands] SwingsStopAtBodies=1` ("Swings stop at people") and
  `PunchesStopAtBodies=1` ("Punches stop at people"): the living hold the
  weapon and the free hand at any speed, as the stoppers of section 15 do
  - a swing is held at the person it meets instead of going into them, a
  punch, a slap or any hand at the shove's speed is held too - for good by
  default (`[Hands] BodyLetGoMetres=0`, "Lets go at people (m)": Blade &
  Sorcery's "block" - the hand comes back, the shape comes free), or into
  them once the hand is `BodyLetGoMetres` past where they hold it (passed,
  the blade still striking) when that is set; walls and the stoppers keep
  `WeaponLetGoMetres`. The hit stays the strike by motion's and the
  shove's own; both read the controller, not the held pose, so the blow
  lands as before. Off, the old way: a swing or a fast hand goes through,
  the hit-stop slows the swing (`BladeLiving::hold`,
  `BladeContactFrame::bodiesHold`; blade_contact_test "the living hold a
  swing"). In B&S the body's colliders stop the weapon's and the hand's
  rigid bodies while spring-damper drives with a force cap pull them after
  the controller; the collision is the blow (spec section 17.1).
- Felt by the speed into them (a slow rest stays the light pulse); log
  "Contact: a swing is held by <actor> at N m/s ...", "Contact: a fast
  <hand> is held by <actor> ...".
- `[Debug] ContactTrace=N`: N lines "Contact: trace - ..." per step while
  people are near and the shape swings, is held or goes in (the tip from
  and to, drawn where, held by, entered, event, gap, through, passed).
- `[Hands] EnemyKnockback=0` ("Hits push enemies (%)") and
  `EnemyKnockbackPowerOnly=0` ("Only power attacks push"): the game's own
  knockback on the player's hits - every landed blow shoves the one hit
  through their Havok proxy, 19 units from a light sword hit - kept at this
  share (0 none, as a B&S body stays; 100 the game's own), or only for power
  attacks. game/HitKnockbackLogic.h, PlayerStagger.cpp (the proxy call
  through a stub with the attacker and the power flag, the push call scaled);
  spec section 17.3. Hits on the player stay `[Look] NoPlayerStagger`'s.
- Harness `blade-held.txt` (the defaults: held for good, the knockback
  off), `blade-held-cap.txt` (0.30 m, the game's knockback) and
  `fist-held.txt` PASS 2026-10-15 afternoon (docs/hand-script-harness.md).

**The hit by touch, the shallow band, the fist by the grip (built 2026-10-15;
spec section 19):**

- `[Hands] MotionHitsByTouch=1` ("Hits need the touch"): the strike by
  motion lands only where the drawn blade's own span (a fist: 12 units of
  itself) comes within 4 units (a fist 6.5) of one of the actor's capsules
  the contact steps collected this frame; an actor with no capsule in the
  list is not hit; no list, or off: the bound's ball (`HitBoundFactor`,
  `HitPadUnits`) as before. Log "Hands: the blade touched ...".
- The shallow band (`kBladeShallowUnits` 3, at most half a capsule's
  radius): a shape only just inside a person - their idle moved the capsule
  over it - is held at them, not passed. Log "Contact: <actor> walked into
  the blade where it was ..." whenever a person is passed by lying in.
- `[Hands] FistGripForce=0.6` ("Fist by grip (force)"): a grip squeezed
  this hard is a fist as well, for a controller whose fingers do not read;
  released 0.15 below. Log "Hands: the <side> hand's fist by the grip's
  force ...".
- The grab: a hand that outruns the held body at the shove's speed throws
  it instead of losing it; the pull four times stronger; the take's reach
  14 units (spec, physical-combat-spec 8).
- Harness left-fist, blade-held, fist-held, grapple-ragdoll PASS
  2026-10-15 afternoon.

**The parry (built 2026-10-09; spec section 4 E, decision 3):**

- `[Hands] WeaponParries=1` ("Weapon parries"), `ParryStopsAll=1`,
  `ParryFatigue=10` (INI only).
- **Their blades** (`game::CollectBladeBodies` with foes): each living
  actor near with a weapon in hand - their "Weapon" node, found once by
  name and kept with the bones, along its own y axis to its bound's far end
  (`TheirBladeFromNode`) - with the frame before's and their process action
  (HighProcess +0x1F4, only in high process).
- **Meeting**: while they attack (action 2 or 3), their blade and the
  player's, both moving, looked at in four steps of the frame, within 4
  units (`BladesMeet`); or their blade within the worn shield's ball (the
  bound of "Bip01 L ForearmTwist" times 0.8, only a shield's size,
  `ShieldBall`, `BladeMeetsBall`). They are then parried for 0.8 s
  (`ParryLedger`): a strong pulse on the hand that met them, the block
  sound (WPNBlockBladeX, WPNBlockBluntX, WPNBlockShieldLightX).
- **Their blow** in that window is blocked by the engine's own path: the
  hit handler's block check (0x005FF7DF) answers yes for the player when
  someone is parried, the cone (0x005FF83E, game/BlockCone) yes for the
  parried attacker and no for any other under that forced block, the share
  (0x005FF8C7) 1 - all of it - with ParryStopsAll. The engine then plays
  the block, gives Block its experience and makes the attacker recoil. The
  fatigue is spent in the next frame, outside the hit handler.
- Log: "Parry: the hit handler's block check (005FF7DF) and blocked share
  (005FF8C7) rerouted" at start-up; "Parry: the blades met - <actor>'s
  attack ..." / "their blade met the shield"; "Parry: <actor>'s blow
  parried - blocked 1.00 of it (the engine's own share ...)"; and for the
  first two dozen blows at the player, "Parry: a blow at the player - the
  engine says blocking ..., blades near: <actor> action <n> tip <d> from
  the eyes, <d> from ours" - the timing the parry depends on.
- Tests: `parry_test` (attack actions, their blade, two moving blades, the
  shield's ball, the ledger, every answer of the hit handler).
- **Hand script** `blade-parry.txt` (a bandit, 00069AD1, attacking a
  player made untouchable with tgm while the blade circles at the chest):
  PASS 2026-10-09 as a measurement: the hooks ran on 24 blows, no parry -
  at every blow the bandit's blade tip was 131-191 units from the eyes, its
  torso 140-165 away (fCombatDistance 128); see weapon-collision-spec 11.
  With CombatReach 85 (below): PASS with parries, "blocked 1.00 of it".
- **Combat reach** (`[Hands] CombatReach=85`, settings "Combat reach
  (units)", 0 the game's own; game/CombatReach.h): the game setting
  fCombatDistance (0x00B36F20, checked by its name) held while Full VR runs
  and given back after - fighters strike from about 1.3 m instead of 2 m,
  their blades within the player's reach (measured: the bandit's tip 24-55
  units from the eyes at each blow, from 131-191). Not kept in the
  savegame, not an INI setting. The player's strike reaches 85 units too.
- **Found in the tester's run of 2026-10-09:** a power swing struck an NPC
  by the strike by motion (the blade 52 units from its bound's centre,
  within the 71 the sphere test allows) with no "a swing went into
  someone": the blade never entered the capsules, so no hit-stop. The
  strike's sphere is far wider than the body; taking the hit from the
  capsules is the open step that would make the two agree.

**The hands and the shield (built 2026-10-11; spec section 14):**

The tester: "Gib nun einhand Waffe und Schild oder freier Hand Kollisionen.
Same für alle anderen Waffen mit der freien Hand."

- `[Hands] HandsStopAtWalls=1` ("Hands stop at walls") and
  `HandsStopAtBodies=1` ("Hands rest on people"); the weapon's
  `WeaponLetGoMetres` and `WeaponLetGoDegrees` are the hands' caps too.
- **Which hand** (`game::FreeHandShape`, game/HandContactLogic.h): every
  hand the weapon is not drawn in - the off hand with a one-hander, a
  two-hander (when it is off the handle), a staff, and both hands with
  nothing drawn or the fists up. The off hand with a shield on its arm is
  met as the shield. Left to what they hold: the weapon hand with a swung
  weapon drawn (the blade's own step), both hands with a bow drawn, a hand
  on a two-hander's handle or about to take it, a hand round a held object,
  one leading someone, one holding a fighter. A staff or a torch in the
  hand passes through: only the hand is swept.
- **The step** (`StepHandContacts`, CameraHook.cpp, right after the
  weapon's): the weapon's own `StepBladeContact`, run per hand with the
  hand's span from its drawn bones - the wrist to the fingertips, the one
  its Havok body has (`HandSpanFromBones` on "Bip01 L/R Hand" and "Finger2",
  read against the pose the bones were pinned to the frame before) - held
  2.5 units (its capsule's radius) short of a surface. Walls, the floor and
  furniture hold the hand; the slide, the let-go past the cap, the pass
  through until free, the jump of the camera: all as the weapon's. The
  living (`CollectBladeBodies` round the eyes, 130 units, once a frame for
  both hands): held slowly the hand rests on them; at the shove's speed
  (`ShoveSpeed`, 1.3 m/s - the speed that shoves or slaps them anyway) or in
  a fist's swing it goes through and they are passed (`HandSwinging`).
- **Written back** into the hand's pose - `leftHandRotation` and
  `leftHandOffsetUnits`, or for the weapon hand `weaponHand*` and
  `rightHand*` (the same thing with nothing drawn) - before the strike, the
  push, the Havok body, the shove, the grab and the pin read it, so the hand
  is seen where it stopped. The pick, the laser and the reach run earlier in
  the frame on the controller's own pose, as they do for the weapon. A fist
  that went through a wall strikes nothing until it is free again.
- **The shield** (`ShieldDisc`, game/ShieldShape.cpp): read from the shield
  model's vertices under "Bip01 L ForearmTwist" into the hand's frame - the
  principal axes of their scatter (Jacobi on the 3x3 covariance): the two
  directions of most spread are the disc's spokes, the least its normal; a
  second pass measures the reach along each. The step sweeps the two spokes
  end to end (`BladeContactFrame::span2`) and holds the disc half its
  thickness and a little short of a surface (1.5 to 4 units: a boss would
  hold the rim far off). Only a shield's size and flatness is taken (spokes
  6-60 units, the thickness under 0.6 of the short spoke); a model that
  cannot be read leaves the bound's ball (`ShieldBall`) to stand in, swept
  as one point with the radius as its margin - too early face-on, said in
  the log. The disc is read again when the node or its bound change, or
  every 90 frames. Measured on the Arena Iron Shield: 695 vertices, spokes
  20.9 units, 13.1 thick (the boss and the handle), the normal 0.95 -0.11
  0.29 in the hand's frame.
- **Felt and heard**: a pulse on that hand at each touch by its speed, a
  light one while it scrapes; the shield's knock from 1.5 m/s
  (WPNBlockShieldLightX), a hand's touch no sound.
- Log: "Contact: the left hand meets the world now (the hand's span from
  its bones)" / "the shield meets the world now (the shield's disc)";
  "Contact: the shield's shape - n vertices, its centre ..., spokes ...,
  thick; its normal ..."; "Contact: the <left hand|right hand|shield> met
  body <b> (layer, motion) at ... - its point 0..1 of the way along, m/s
  into it; held n units and d degrees from the controller"; "... let go -
  ..."; "... free again"; "... rests on <actor>"; "Contact: a fast <hand>
  went into someone"; "Contact: n frames with a hand or the shield met -
  rays a frame, ms a frame"; at a hand script's mark a state line per hand
  and "Contact: hands - n near (capsules), rays this frame".
- Tests: `hand_contact_test` (which hand, the swinging speed, Jacobi, the
  disc from a synthetic shield's vertices and what is refused, the spans and
  the margin, the ball, when it is read again, a hand and a disc lowered
  onto a floor flat and upright, the ball swept once);
  `blade_contact_test` (the sweep's margin, a one-point span, a shape of
  two spans at a wall ahead and to the side, across a post, taken up across
  it, the ledger with two segments, the second span on someone and through
  them).
- **Harness**: `hand-wall.txt` PASS 2026-10-11 - nothing drawn, the left
  hand pointed down and lowered: "the left hand met body 188401C0 (layer 1,
  motion 7)" at -256 with the fingertips held at -253 while the controller
  went to -288, "let go - 31.8 units (at most 21.0)", "free again" raised;
  then the right hand the same (met, let go at 33.2, free again); 2.0-2.9
  rays and 0.011 ms a frame. `shield-wall.txt` PASS 2026-10-11 - the Arena
  Iron Shield (000733ED) on the arm and a longsword drawn by the holster:
  the blade's step took the right hand ("state - active 1, the blade 67.2
  units"), the left met the floor as the shield's disc ("the shield met
  body 181CA4F0 (layer 1, motion 7) at -256 - its point 0.00 of the way
  along", the rim, held 1.6 units from the controller), was pressed on
  (gap 12.2), "let go - 22.7 units (at most 21.0)", "free again";
  2.0-3.7 rays and 0.005-0.012 ms a frame. The "13 m/s into it" of both
  runs is the harness's step (15 cm in one frame), not a swing.
- **Not exercised yet**: a wall (only the floor), a two-hander's free hand
  and a staff, the torch hand, the fists' through-gate, the grab with the
  hand resting on someone (the reach stays 6 units, the hand rests 2.5
  short). Headset test open: whether a hand on a table or a wall feels
  right, whether the shield's rim stops where it is seen, and whether 1.3
  m/s is the right speed to go through people.
- **The tester's round of 287bcd1 (2026-10-11)**: "hands in menüs sind da";
  the hand and the shield did not meet the own weapon - see the stoppers
  below.

**The stoppers: the blade at the shield, the hand at the blade, the foes'
blades and shields (built 2026-10-11; spec section 14):**

The tester: "schild kollidieren nicht mit schwert. hand nicht mit waffe."

- **What** (`BladeLiving::stoppers` and `::discs`, game/BladeContactLogic.h):
  shapes of OBVR's own the blade and the hands are held at whatever their
  speed - a swing stops at them as at a wall. The own shield on the left
  arm as its disc (`ShieldDiscInWorld`: the read disc carried by the left
  hand's pose, round at the longer spoke, half its thickness and a little;
  the bound's ball until the model is read); the drawn blade as a capsule
  2.5 units round for the hand that does not hold it (`AddOwnBladeStopper`);
  the foes' blades (BladeFoes, 2.5 round) and their shields (their
  "Bip01 L ForearmTwist" node's model read as the player's is,
  `BladeBodies.cpp`; `AddFoeStoppers`, ParryLogic.h). The blade's step takes
  the shield and the foes'; each hand's step the blade (the off hand), the
  shield (the weapon hand with nothing drawn) and the foes'.
- **How they hold**: a disc is a new shape of the sweep (`SegmentEntersDisc`:
  the slab of its thickness met with the cylinder of its radius, the face
  or the rim entered; `SegmentTouchesDisc` samples nine points of the
  segment). Pressed past the cap (`WeaponLetGoMetres`) a stopper is passed
  as a person is - through the ledger, by its id (`kStopperOwnShield`,
  `kStopperOwnBlade`, a foe's address with bit 1 or 2 set) - and the blade
  goes on striking; it is held again once out of it for 0.22 s. A pose
  across a stopper (the shield arm swung across the blade) is not taken,
  and a blade taken up inside one is passed, not "through". A swing into a
  foe's blade is held by it; their body behind it is not reached (the sweep
  meets the stoppers and the discs before the living, and a person past
  the point where it is held is left alone).
- **Felt and heard**: the pulse by the speed into it; from 1.5 m/s the
  shield's block sound on a shield (WPNBlockShieldLightX), the blade's or
  the blunt's on a blade (WPNBlockBladeX / WPNBlockBluntX); on a person only
  the light pulse, as before.
- Switches: the own shield and blade with `WeaponStopsAtWalls` /
  `HandsStopAtWalls`; the foes' with `WeaponStopsAtBodies` /
  `HandsStopAtBodies`. The parry is unchanged: its foes are the same list,
  with a foe listed for a shield alone (`bladeValid`) skipped by it.
- Log: "Contact: the blade rests on your shield / your blade / <actor>'s
  blade / <actor>'s shield ...", "... pressed on into your shield ...";
  "Contact: <actor>'s shield read - n vertices, spokes ..." once per foe;
  at a mark "stoppers n capsules and n discs" and "Contact: disc 0 (your
  shield) - centre ..., normal ..., round, thick"; the hands' mark line
  "stoppers a+b and c+d (capsules+discs)".
- Tests: `blade_contact_test` (the disc's geometry and every way in, the
  ids; the step held by a disc at any speed, no hit-stop, pressed past and
  passed - not through - and held again, a capsule stopper against a swing,
  the body behind it, across a thin stopper, taken up inside one, the
  ledger with discs, no stoppers), `hand_contact_test` (the disc in the
  world, the blade's capsule), `parry_test` (the foes' stoppers).
- **Harness**: `blade-shield.txt` and `hand-blade.txt` (see
  docs/hand-script-harness.md for the results).

### 4.33 Fighters walk near you (built 2026-10-09, harness PASS)

The tester: "baue es dass gegner zwar wie vanilla zum player rennen
dürfen, aber sobald sie im umkreis von 10 metern sind dürfen sie nur noch
langsam gehen, so wie in blade & sorcery. (neue settings, default an)
kämpfe in vr müssen entschleunigt werden."

- `[Hands] SlowApproach=1` ("Enemies walk near you"), `SlowApproachMetres`
  (5; "Walk within (m)", 2-50; 10 at first - the tester, having played it,
  2026-10-10: "Walk within (m) muss per default auf 5m").
- **How** (game/SlowApproach.h): an actor's movement flags (HighProcess
  +0x1FC; xOBSE: Walk 0x100, Run 0x200) are set by the AI through two of
  HighProcess's own virtuals, read in the binary - vtable +0x2C4
  (0x00A71AD8 -> 0x00631B90, SetMovementFlag(flag, on)) and +0x2C8
  (0x00A71ADC -> 0x00631B50, SetMovementFlags(flags)). Both entries are
  rerouted; for an actor in combat (Actor vtable +0x334) within the radius
  of the player a run asked for becomes a walk - the game's own walking
  legs and walking speed - and a flag already set is turned once a frame.
  A metre of slack on the way out, so one at the edge does not flicker.
  Beyond it, and for everyone not fighting, nothing changes; the player is
  never touched.
- Log: "Slow approach: <actor> is near - walks - ... moving N units/s",
  "... is no longer near - runs as it will"; a state line at a hand
  script's mark with the flags and the speed seen.
- Tests: `slow_approach_test` (the flag turn, who walks and the slack, the
  speed seen, the radius). Hand script `slow-approach.txt`: PASS 2026-10-09
  with the radius at 2 m (the scripted player only walks, so the bandit
  never fell past 11 m in the first run): the bandit walked within it
  (flags 0101, "moving 58-104 units/s"), ran again past 3 m ("0201 (run 1),
  moving 357 units/s"), and walked again when near.
- The tester's round of f76558f: "parade geht, wände geht, npcs geht";
  "gegner kommen jetzt sehr nah ran, die wollen einen wrestlen" - that is
  `CombatReach` 85 (4.32: they strike from 1.3 m instead of 2 m so a parry
  can reach their blade), and now they walk the last metres; "Combat reach
  (units)" is the knob (100 is 1.4 m, 0 the game's own 2 m).

### 4.34 The off hand strikes and grabs, as in Blade & Sorcery (built 2026-10-09/10, the ragdoll hold 2026-10-13, headset open)

The tester: "man kann mit der off hand gegner packen oder hauen wie in
blade & sorcery" - "ne starte jetzt". game/GrappleLogic.h (grapple_test),
the off hand being the one without the weapon (the left; the right for a
left-handed player, the roles swapped before anything here sees them).

- **The strike** (`[Hands] OffHandStrikes=1`, "Off hand strikes"): with a
  blade or a blunt weapon drawn the off hand, its grip loose and not on a
  two-hander's handle, driven fast into someone is the shove's blow
  (4.12): from ShoveSpeed they stagger and are pushed, from ShoveHardSpeed
  knocked down - a fist (a punch: the hand-to-hand hit WPNHitHandX
  0000C3CA, a pulse, never a slap) or an open hand alike. With the weapons
  away the hands are the shove's and the fists' already, so nothing there
  changes. Logged "Shove: the left hand at n m/s towards <ref> - light
  (the off hand's punch, a weapon drawn)". With the torch in that hand
  (`TorchKnockdownPowerOnly=1`, since 2026-10-26) the speed only staggers,
  and only a power swing of that hand knocks down - free-weapons-spec 5.9.
- **The grab** (`OffHandGrabs=1`, "Off hand grabs fighters";
  `GrabHoldSeconds` 4, "Held for (s)"; `GrabFatigue` 15): the off hand's
  grip closed within 6 units of one of the capsules on a fighter's bones
  (4.32's capsules, each now named: head, neck, torso, arms, legs) holds
  them: they stagger, their legs are held still (the same two movement
  setters as 4.33: no step, no run, the turn kept), the hand drags them
  across the ground (placed where it wants them each frame, SetPos's own
  way, at most 2 m/s - the character proxy's knockback did not move them,
  harness 2026-10-10), and held by the head, the neck or the weapon arm (the
  right) their blows at the player do not land - the parry's forced block
  and cone (4.32), all of the blow, nothing owed for a parry. Let go with
  the hand moving at ShoveSpeed they are thrown - staggered and pushed
  along it; at ShoveHardSpeed knocked down along it. They break free after
  GrabHoldSeconds; a hand dragged 40 units from where it wants them (they
  are stuck) loses them; dead, knocked down, out of reach or the mode off
  ends it. The grip on someone not fighting is refused (leading by the
  hand, 4.12's neighbour, keeps those) and said once. The grab by reach
  (the Z key) is kept off that grip while someone is held.
- Hand script `grapple.txt`: PASS 2026-10-10 on the fifth run (docs/hand-script-harness.md):
  held by the torso, the legs held, kept within 0.3-12 units of the hand
  for 0.8 s against the stagger and the AI, thrown down at the open. The
  first runs taught two things: the bandit stands to the scripted player's
  left and behind (the grid was ahead), and the character proxy's knockback
  does not move a held actor (a frame's push: nothing; re-issued over 0.3 s:
  a few units while the stagger carried them off) - so the drag places them
  (game::PlaceActorAt). Not seen in the headset. What to watch: how the
  drag feels (a placed actor, not a pushed one), whether a held bandit
  still swings (held by the torso or a leg they do), and the punch.
- **The punch with a little finger that never reads (the tester,
  2026-10-12: "gegner mit linker hand slappen geht (cool!) aber mit faust
  hauen nicht (mein linker controller da geht der kleine finger nicht zu
  krümmen für die faust)").** His log: the left little finger read 0.00 in
  all 52 curl lines of the run while the left middle and ring closed to
  1.00 (the right little finger reached 1.00). A fist needs all four
  fingers past the close limit, so the left hand was never one and every
  blow was a slap; no "Fist at" setting helps a sensor stuck at 0. Now a
  finger whose sensor has never gone past 0.1 since the start is left out
  of the fist, closing and opening, as long as three of the four have read
  (`vr/FingersRead.h`; `game::HandBodyFist` and `vr::StepFist`); a working
  finger reads the first time it closes and from then on counts again, so
  the pointing hand and the middle finger stay no fist. Logged once "Hands:
  the left hand's fist goes by 3 fingers - one never read (index read,
  middle read, ring read, little never; ...)", and "the left hand made a
  fist" / "opened" with the curls. The fist decision also moved out of the
  hand bodies' block: with `BodyCollision=0` it was never made, and the
  off hand never punched. Harness `offhand-punch.txt` (a longsword drawn, a
  beggar frozen ahead, the left hand closed with `left little 0` and driven
  into them): PASS 2026-10-12 - "fist goes by 3 fingers", "made a fist
  (curls 1.00 1.00 1.00 0.00)", "the left hand at 54.4 m/s towards ... -
  hard (the off hand's punch, a weapon drawn)", the beggar knocked down.
  The script's second blow, the hand open, met nobody (the beggar lay
  where the punch put them), so the open hand's slap was not tried again
  here; it is the slap of 4.12, unchanged.

- **The ragdoll hold (`[Hands] GrabRagdoll=1`, "Grab takes them down";
  `GrabThrowStrength` 1.5, "Grab throw strength"; built 2026-10-13, the
  tester: "npc ragdoll halten und mit kraft wegschubsen oder sogar auf dem
  boden zu schubsen mit linker hand während des kampfes").** The off hand's
  grip closed on a fighter's torso, an arm or a leg knocks them down into
  their ragdoll - the engine's own knockdown, no push - and holds the part
  under the hand: its Havok body is driven to the hand each frame, the rest
  of them hangs from it (game/RagdollHold.h; physical-combat-spec section 8
  has the engine's side). One already lying knocked down is taken as they
  lie. Let go with the hand moving at ShoveSpeed - in any direction - the
  held part flies with the hand's speed times GrabThrowStrength: away, up,
  or shoved along the ground; a slow hand, or the strength 0, drops them.
  While held the engine is kept from standing them up (its get-up clock is
  stamped anew every half second); the hold ends when it stands them up
  anyway ("stood up"), after GrabHoldSeconds, with the body 40 units from
  the hand, or with them dead or gone. The head and the neck keep the
  standing hold above (the choke), as do creatures and a part without a
  Havok body on its bones. The player's fatigue as for the standing hold.
  Logged "Grapple: the off hand takes <ref> by the <part> (n units off it)
  - knocked down into its ragdoll by the engine's knockdown, no push (knock
  state 2); the <bone> bone's body <id> is held by the hand" (or "already
  down - taken as it lies"), each change of the knock state with its time
  ("knock state 2 -> 1 after 0.01 s"), "Grapple: holding <ref>'s <part> as
  a ragdoll n s - the body n units from the hand, driven at n m/s (motion
  type 4), moved n units so far, knock state 1, the engine's clock stamped
  anew n times, the drive refused 0 frames", and at the end "Grapple: <ref>
  thrown - the hand at n m/s, held n s as a ragdoll by the <part> ... the
  held part sent off at" with the units a second on the next line.
  Harness `grapple-ragdoll.txt` PASS 2026-10-13 (docs/hand-script-harness.md):
  two holds, by the left arm and the torso, the body 1-5 units from the hand
  through 0.8 s, thrown at 40 m/s; the bandit stood up between them.
- **The weight (`GrabWeight` 1, "Grab weight (x)"; built 2026-10-13 after
  the tester had the hold in the headset: "ja geht geben wir den gehaltenen
  gegnern noch gewicht").** The held part is no longer snapped to the hand:
  the change of its velocity each Havok step is cut to a pull from the
  player's Strength against the part's Havok mass (physical-combat-spec
  section 8 has the budget and the engine's side), so the body lags behind
  a fast hand, sags under a still one, and one too heavy to lift stays on
  the ground and is dragged; the throw is as before. 0 is weightless (the
  hold as first built), 2 twice as heavy. Logged at the take "Grapple: the
  pull on <ref> - the <bone> body's mass n, the ragdoll n in n bodies
  (Havok's masses), gravity n; Strength n, GrabWeight xn: a budget of n,
  which lifts n (0: no limit)", and the holding line carries "pulled at n
  m/s^2 (n of n changes cut to the budget)". Harness `grapple-ragdoll.txt`
  PASS 2026-10-13 15:54 with the weight (physical-combat-spec section 8 has
  the numbers: a Strength-25 character's budget lifts 75 of the ragdoll's
  530, the held arm 20 to 31 units behind the hand, every change cut, the
  throw as before); not seen in the headset.

### 4.35 Walking with a reached menu open, and switching containers (built 2026-10-10)

The tester: "es muss möglich sein weiterhin sich normal zu bewegen mit
stick links bei den neuen offenen menüs, wenn ich zu weit weg gehe
schließt es sich automatisch. und ich kann zwischen container und deren
menüs wechseln ohne probleme indem ich meine hand dem jeweiligen container
annähere" - with Loot Menu (Nexus 48027, a Fallout-4-style container panel
with no menu mode at all) as the picture.

- **The engine's gate.** The update step asks IsMenuMode once more at
  0x0040DC61 to choose between the player's own update (vtable +0x228, its
  input and walk in it) and a short menu-mode one (0x0065E900, which only
  stops an animation group) - the site deliberately left alone by the
  unpaused menus (GameAddresses.h). It is now redirected the first time it
  is wanted (`game::SetPlayerWalksUnderMenu`) and answers "no menu" only
  while the sticks move the player under a container's menu the reach
  opened (`PlayerControlsRunUnderMenu`, menu_pause_policy_test; logged
  "Menu pause: the player's controls run - the sticks walk under menu
  Container"). In those frames the laser's cursor steps and the click are
  held back - the player's input would take them as a turn and an attack
  (`PlanHandControls` with `walkUnderMenu`, hand_mode_test; the left
  stick walks and runs, the right turns, the right stick alone keeps the
  wheel). The walk-direction steer runs under it too.
- **The wheel kept from the player (2026-10-25).** Nadi on Windows, 2026-10-24: crouched to
  a body, opened it by reaching, and was in third person until R. His log: the first
  "the player's controls run" and "Camera: switched to third person" in the same frame;
  a second walk under a container later did not switch. Cause, read in the disassembly:
  the player's input reads the mouse wheel itself (axis 3 of 0x00403190, called at
  0x00671973) and in first person a notch back calls 0x0066C580 to third person
  (0x00671AE9) - and the wheel OBVR sends while the right stick or a laser drag scrolls
  the list reached it in the frames the player's controls ran. Whether a notch went out in
  that frame is not in his log (the wheel line is said six times only). Fix: that call
  reads through OBVR (`PlayerControlsReadAxis`, menu_pause_policy_test), the wheel 0 in
  menu mode - the list still scrolls, the view stays; logged "the player's wheel read
  (00671973) now asks OBVR" and "kept from the player's controls". Scenario
  `reach-walk-wheel.txt` (a chest opened by the hand, the left stick walking, the right
  stick scrolling both ways): FAIL 2026-10-25 09:37 without the fix - the first notch back,
  "mouse wheel -1 notch(es) sent to the Container menu", then "Camera: switched to third
  person" in the same frame, Nadi's report reproduced; PASS 09:36 and 09:39 with it - every
  notch "kept from the player's controls", no switch. With Nadi's Pimax Dream Air the game
  got VR_Init 105 (Interface Not Found) at every start that morning; with the Beyond back it
  connected. **Accepted in the headset 2026-10-25** (Nadi, Windows: "3rd person switch bug
  auch").
- **Closing** (vr/ReachOpen.h, reach_open_test): once the player has
  walked with the menu up - the stick, or the feet 35 cm from where they
  stood at the open - the hand's leaving no longer closes it ("the player
  walks with it open - now only walking away closes it"); the player's own
  distance from the container does, `[Hands] ReachWalkAwayMetres` (1.5;
  "Walk away to close (m)"), measured from the feet lifted to the thing's
  height to its shape. Before any walk the hand away closes it as before
  ("hand weg -> menü weg", 4.31).
- **Switching**: a free hand within ReachOpenMetres of another container
  while one's menu is up closes it for the other (phase Switching) and
  activates the other once the menu is down ("a hand at another - closed
  for it", "the other one reached - activated"); if the menu never closes
  (30 frames) it is left to the player.
- Hand script `reach-walk.txt`: two chests a metre apart (the second placed
  after a walk), the second opened by reaching, the player walking back
  with it open, the hand onto the first (the switch), then walking off (the
  walk-away close). docs/hand-script-harness.md has its result.
- Open: the tester's two notes of 2026-10-09 for the reached menus - the
  hand not to vanish while the panel is up, and the panel touch-sensitive
  (docs/container-touch-spec.md section 6).

### 4.36 The laser as the cursor: placed, not steered (built 2026-10-10, headset open)

The tester: "wie kann man das hauptmenü noch verbessern damit die buttons
gut mit dem laserpointer funktionieren. bisher wirkt das nicht sehr
robust" - the analysis is docs/main-menu-laser-analysis.md; "setzt das
um". Items 1, 2, 3, 5 and 7 of it, nothing seen in the headset yet:

- **The cursor is written, not walked** (`[Hands] LaserCursorDirect=1`,
  "Laser places the cursor"; game/MenuCursor.h). The engine's tile search
  (0x00581390, the one that decides the hover highlight and what a click
  activates, called once an interface update) is detoured at its entry:
  with a laser or a finger on a game menu this frame, the two floats it
  reads as the cursor (InterfaceManager +0x2C/+0x34) are set to the beam's
  own pixel right before it runs. No gain, no step cap, no mouse route and
  no dependence on the window's focus - the 2026-10-07 class of "the
  cursor stayed at 0,0" cannot happen for the hover any more (the click
  still goes through the mouse button and its route). The mouse steps are
  not sent while a pixel is placed (until 4.37: they are again, for the
  drags); 0 restores the old steering. Logged
  "Menu cursor: the tile search at 00581390 takes the laser's pixel as the
  cursor" and, the first six times, "Menu cursor: placed at x,y before
  the tile search (the engine's own stood at a,b)".
- **A button, not a touch screen, where there are only buttons**
  (`game::MenuTakesTouchPress`, menu_type_test): on the main menu, the
  pause menu, a message box, the level-up, the credits and training the
  trigger's pull with the beam on the menu puts the mouse button down and
  holds it 0.12 s (`vr::StepButtonPress`, hand_input_test; the ready-weapon
  tap's lesson), the beam's wobble changes nothing, the trigger has to
  come up before the next; the cursor is frozen for the press. Everything
  with a list, a slider or a page to drag keeps the touch-screen press
  (the click on the release, a drag that scrolls, 4.4's neighbour).
- **The flat picture at a depth** (`[Render] FlatDepthMetres=2.0`,
  "Flat picture depth (m)"; render/EyeMirror): each eye's copy of the main
  menu, a loading screen or the cinema screen is moved towards the nose by
  the parallax of a point that far ahead (`FlatParallaxPixels`,
  `FlatShiftThatFits`, eye_geometry_test; about 13 pixels an eye on this
  headset's numbers), so the eyes fuse it where the laser's plane and its
  dot are, instead of at infinity with the dot two metres nearer. The
  laser's plane takes the same depth. 0 is the old infinity. Takes effect
  when the eye copies are made - at the start and again as the camera
  frustum arrives.
- **A dead band** on the laser's pixel (`vr::CursorHold`, 0.15 % of the
  layer's height, three or four pixels): a tremor smaller than that keeps
  the cursor where it is, a larger move takes the new point whole.
- **The flat picture is never taken away from under a laser on it**
  (`StepFlatFollow` with `pointing`, flat_follow_test): the follow's
  second starts over once the beam leaves.
- Not built: the direct tile click (item 4 - with the cursor placed, the
  engine's own click path lands on the same tile), one cursor route (6; the
  click's mouse button still goes by the window's state), a main-menu hand
  script (8; the runner loads the save first).
- To check in the headset: the main menu's buttons light where the beam
  is and take the click on the pull; an in-game list still scrolls by the
  trigger's drag; the flat picture reads at a comfortable depth and the
  dot sits on it; the log's "Menu cursor:" lines.

### 4.37 Drags with the cursor placed: the engine's own cursor leads them (fixed 2026-10-10, harness PASS)

The tester, on 4.36: "super fühlt sich besser an, aber: slider kann man
nicht ziehen. sidebar scrolls auch nicht. die map im Tab menü auch nicht."

- **Why** (read in Oblivion.exe): a drag never looks at the two floats the
  laser writes. While the left button is held the interface update calls
  slot +0x20 of the pressed tile's menu every frame (0x0058341A, the tile
  at InterfaceManager +0x98, its menu at +0x9C); the press itself went to
  slot +0x08. The map's pair (MapMenu, vtable 0x00A6CC9C by its RTTI:
  0x005B68F0 and 0x005B69B0) stores the cursor on the press and on every
  drag frame adds its move since to the world map's pan traits
  0xFB8/0xFB9 - read from the manager's +0x20/+0x28, the cursor sprite's
  own translation. Only the cursor update 0x0057E7C0 moves that, from the
  mouse's own deltas (0x00403190 axes 1 and 2), and only then derives
  +0x2C/+0x34 and sets the moved flag +0xB9. 4.36 sent no mouse steps
  while it placed the pixel, so the engine's own cursor stood still and
  every drag moved by nothing.
- **And the search**: the tile search runs only while +0xB9 is set
  (`je 005833FC` at 0x005823FD). The harness's control run (the 4.36 code,
  the map opened with F4) never reached it: no "placed at" line, the
  active menu "none", the laser dead on the map. In the tester's session
  the flag was set (his log has the pixel placed from the first menu on),
  so 4.36 worked there for everything but the drags; what set it there is
  not known - one writer is the manager's reset at 0x0058043E, another the
  cursor update itself.
- **Now** (vr/HandMode.cpp `PointAtMenu`, game/MenuCursor):
  - The mouse steps go out again in the placed mode too, reckoned from
    the engine's own cursor: taken in the search's entry before the write,
    whenever the floats hold something other than the pixel written last
    (`game::EngineMenuCursor`, `CursorReadIsEngines`, menu_cursor_test).
    The engine's own cursor follows the beam, the search runs, the pixel
    is placed as before.
  - While the touch-screen press holds the button (a sideways drag, a
    scroll bar, the map) nothing is written: the engine's own cursor -
    walked after the beam - leads the drag and the hover with it
    (`HandModeResult::menuDragging`).
  - While the press runs and has not become a hold, or while it scrolls,
    the point stays where the trigger was pulled (as the button press's
    did): the button goes down on the slider's marker, not the drag's 2 %
    beside it, and the wheel's notches go to the list the drag began on.
  - hand_mode_test `TestLaserDragDirect`: the slider, the scroll bar, the
    map, the list, and the same with the steering mode.
- **Proof** (`tools/hand-scripts/laser-drag.txt`, harness PASS): the map
  opened with F4, the trigger pulled on "map_world_map" and the hand turned:
  "the engine's own cursor went from 1323,961 to 1680,1349, the map's pan
  from 2037.7,1657.4 to 1886.7,1493.4". The control run on the old code
  did not even reach the search. The game window's screenshots kept the
  map where it was - the monitor's copy of the menu is not redrawn - so the
  pan is read from the map menu itself (`game::MapMenuPan`).
- Not run in the harness: a slider and a list's scroll bar (the save has
  two weapons, no list long enough to scroll; a slider needs the options
  menu or the quantity popup). Both go through the same per-frame call to
  the menu's slot +0x20 with the button held; their own slot +0x20 was not
  read.
- Logged, the first twelve times: "Hands: a drag held in the X menu - the
  engine's own cursor at a,b, the beam at c,d" and "Hands: the drag let go
  - the engine's own cursor went from a,b to c,d" (on the map with its pan).

### 4.38 The race menu's name empties on the next click: vanilla (read 2026-10-10)

The tester: "bei textfeldern ... man kann eingeben mit dem vr keyboard aber
wenn man dann accept drückt, und man erneut auf das textfeld drückt,
verschwindet der text den man vorher eingegeben hat. ist das vanilla
behaviour?" His log has it in the race menu (`race_name`): the keyboard
opened, letters typed, Done; opened again on the next click, Done with
nothing typed.

It is the game's own (read in Oblivion.exe): RaceSexMenu (vtable
0x00A6D38C by its RTTI) handles a click in 0x005CC200. A click while the
name is being edited ends the editing and keeps the text (0x0057DD90 with
0, then 0x005C30C0 writes it to the name tile and the player's name). A
click on the name (id 0x0A) while it is not being edited calls 0x005C2730,
which sets the name editor's text to "" (0x0057FF20 with 0x00A2F7EC, an
empty string) and only then starts the editing (0x0057DD90 with 1) - the
only place in the race menu where the name's editing starts. So every new
edit of the name begins empty, with a mouse as with the laser. Left as it
is, as he said.

Not changed, for later if it bothers: Done in the naming menus types no
Enter (4.14), so the game's editing is still running after it;
a click on the name then ends the editing (the text stays) while OBVR opens
the keyboard again - and what is typed then goes nowhere until the next
click starts a new, empty edit. Whether the click that ends the editing
came from the trigger still held as the keyboard closed (the controllers
are gone from OBVR while SteamVR's keyboard is up: "right controller not
tracked" in his log right after each opening) was not told apart.

### 4.39 Sliders by their knob, and the trigger near a menu (fixed 2026-10-10, harness PASS)

The tester, on 4.37: "slide gehen nicht ... wenn ich ans menü rangehe dann
ist es nicht mehr klickbar im hauptmenü".

- **The slider** (read in Oblivion.exe and measured in the harness): the
  options pages' drag handler (slot +0x20 - GameplayMenu, vtable 0x00A6BD0C,
  0x005A3460) moves a slider only for the pressed tile with id 2 (trait
  0xFA8): the knob, "horizontal_scroll_marker", 39 layout units wide. The
  wide "gameplay_difficulty_slider_marker" under it is the track (id -1),
  and the bar's sides and arrows are -1 too. Every pull in his log landed on
  the track, 20-40 pixels under the knob; a harness drag pressed on the knob
  moved it (x 0 -> 292, value -1 -> 0.6), one pressed 20 pixels under it
  moved nothing - on the 4.37 build and in the old steering mode alike. So
  it was never the drag: the knob is a small target.
- **The knob snap** (game/MenuCursor `DecideKnobSnap`, menu_cursor_test): a
  laser press whose first tile is a slider's or scroll bar's part other than
  the knob (`IsScrollPartName`) tries the engine's own tile search at rings
  round the beam - four rings 1 % of the layer's height apart, eight points
  each, up and down first (`KnobProbeOffset`) - and takes the first knob
  (`IsScrollKnobName`, a name ending in "scroll_marker"). The press and its
  drag carry that offset (`HandModeFrame::knobSnap*`); the knob under the
  press holds the button at once (`StepLaserPress`: a Pressed press over a
  knob becomes a hold). Logged "Menu cursor: a press on "..." takes the knob
  "..." dx,dy pixels off the beam" or "- no knob within n pixels".
  `tools/hand-scripts/slider-knob.txt`: the pull 20 pixels under the knob
  takes it 23 pixels up, the drag moves it (x 3.6 -> 292.4).
- **Near the menu** (hand_mode_test `TestNearMenuLaser`): with the tip within
  10 cm of the panel the finger took the cursor (the poke's hover, 4.4's
  neighbour), so a pull aimed with the laser clicked under the finger. Now
  the finger presses only while it is out - the trigger under 0.2 and, with
  the skeleton, the index not curled (`FingerPokes`); a pulled trigger is
  always the laser's. A hand pushed through the panel still reaches nothing
  (the beam starts behind it).
- The Pause menu's buttons take the laser's click at every distance short of
  that (`pause-near` probe, 2026-10-10). The main menu (a flat picture) has
  no finger and was not changed.
- Not seen in the headset.

### 4.40 The main menu's laser after a step (fixed 2026-10-10)

The tester: on the main menu at the game's start "gehen buttons nicht mehr
wenn ich nicht ganz im fokus bin, zb einem m vor gehe".

- The flat picture (the main menu, loading screens) is drawn into the eye
  images: its direction stays where it was anchored, but it goes wherever
  the head goes, `FlatDepthMetres` ahead of it. `LaserOnFlatPicture` put its
  stand-in plane that far ahead of the ANCHOR's position. Since 4.36 the
  anchor is no longer taken along while the laser is on the picture
  (`StepFlatFollow` with `pointing`), so after a step forward the plane stood
  a metre short of the picture the eyes saw, and the pixel the head saw the
  beam's end against slid by the hand's distance from the head - the
  buttons stopped taking the beam. Before 4.36 the follow re-anchored the
  picture after a step, which hid the same error.
- Now the plane stands that far ahead of the HEAD, along the anchor's
  forward (hand_input_test: a metre forward, the same pixel for the same
  hand, the beam still two metres long).
- Not run in the harness: the runner starts from a save, and the main menu
  reached by quitting from the Pause menu is shown on the room's quad, not
  as the flat picture (`mainmenu-step` probe, 2026-10-10; the hand script's
  marks now log the flat picture's anchor when there is one). Not seen in
  the headset.

### 4.41 The hands stay in the game's menus (built 2026-10-11)

The tester, 2026-10-11: "mach es sodass Hände in game in allen Menüs außer
ESC Optionen Menü erhalten bleiben und nicht ausgeblendet werden".

- Before: every menu, and a conversation from its first frame, took the
  hands away - "Hand,Weapon,Torch,Bip01 L ForearmTwist" hidden
  (`ComposeHandsHideList` with `handsAway`), and the pins stood down, since
  the camera pass that decides `g_handArmsWanted` does not run while the
  simulation is paused and the hands would have hung where the controllers
  last put them (2026-09-25).
- Now `[Hands] HandsInMenus=1` ("Hands stay in menus"): the hands stay -
  pinned to the controllers and drawn as in the world - over the inventory,
  the magic, map and stats pages, a container, a book, the quantity and
  magic popups, the lockpick, sleeping, a message box, a level-up and a
  conversation. They go only for the Esc menu and what opens from it (the
  options, saving, loading, a quit box over it), the main menu, a loading
  screen and the credits (`camera::MenuTakesTheHands`). The decision reads
  every entry of the interface manager's menu stack
  (`game::MenuStackEntries`, the ten slots GetTopVisibleMenuID scans), not
  the top alone, so the options or a message box over the Esc menu still
  find it beneath them (`camera::HandsAwayForMenus`). An empty stack read
  in menu mode keeps the hands. Off, every menu takes them as before.
- **How**: `HandsAwayNow` decides at Present (UpdateHandMode) and again at
  the render (`BeforeFirstScenePass`, for the first frame of a menu); the
  hide list and the forearm stump follow it. In a menu frame the render
  pins the hands itself when they stay (`pinHands`: Full VR, first person,
  the headset on, the arms valid) - the camera pass does not run there - and
  HandMode now gives the arms' placement in menus too (`armsValid`), so the
  arms are placed first and the hands under them as in the world. Where the
  camera pass does run under a menu (UnpausedMenus, the container panel),
  `g_handArmsWanted` keeps the arms placed while the hands stay
  (`g_handsStayInMenu`).
- **The body with them (2026-10-28)**, Nadi: "Im Inventar und menüs nun auch
  den restlichen Körper rendern nicht nur Hände wenn das ingame auch schon so
  eingestellt ist". With `[Body] Visible=1` in Full VR and HandsInMenus on,
  the body stays wherever the hands stay (`camera::BodyAwayForMenus`,
  `BodyAwayNow` at the camera pass and again at the render), except the race
  menu (`camera::MenuTakesTheBody`): its face view is the engine's camera, so
  a body under it stands in the picture. Outside Full VR, or HandsInMenus off,
  every menu takes it as before. Log at each harness mark: "Body: at the mark
  - shown / away for the menus / not shown"; scenario
  tools/hand-scripts/body-in-menus.txt.
- **A conversation and its barter keep the body too (2026-12-03)**, Nadi's
  Windows run: "in dialogen und inv verschwanden auf einmal meine arme. fix."
  Until then a conversation, persuasion and every menu over them (a merchant's
  barter, a box) took the body while the hands stayed - and with the body the
  only arms drawn, since [Hands] HideArms hides the first-person ones (his
  log: "the engine's head tracking given back" at each conversation's open,
  "the lean starts over - the body was away" at its close, 5506/5713 and
  8411/8885, the barter between). The reason given in 2026-10 - the engine's
  dialogue camera standing elsewhere - no longer holds: the camera's base is
  held at the eyes for the conversation, zoom or not, and the menu frames build
  on it. The engine's dialogue camera call, which goes on through a
  conversation's first frames, is no longer asked either. Tests:
  body_in_conversation_test (frame by frame: the approach, the menu with the
  stack read empty, talking, the barter, a box over it, persuasion, closed;
  the Esc menu over it and the race menu still take it). Harness:
  tools/hand-scripts/arms-in-menus.txt (docs/player-body-spec.md, 2026-12-03).
- Log: "Hands: menu <name> (0x...) - the hands stay - pinned and drawn as in
  the world" / "- the hands go", "Hands: no menu - the hands as in the
  world"; at a hand script's mark "Hands: at the mark - menu <0|1> (<name>),
  the hands <shown|away>, pinned <0|1>".
- Tests: `frame_logic_test` (which menus take the hands, the stack with the
  Esc menu beneath the options or a quit box, a message box in the world, a
  conversation, a container with its quantity box, the empty read, the
  setting off); `hand_mode_test` (the arms placed in a menu with the setting
  on, not with it off).

### 4.42 No black HUD frame while a game loads (fixed 2026-10-11)

The tester: "beim spielladen ist kurz das hud als schwarzer rahmen zu sehen,
vll können wir den entfernen."

- **What it was** (the tester's log of 2026-10-11): a loading screen is a
  flat picture (cinema delivery, the 2D layer's overlay hidden), but the
  first stereo world frames after a load - the cell loaded, the loading
  menu still on the interface manager's stack - captured the loading
  menu's 2D into the layer and showed it on the overlay ("Hud: live" came
  while "menu Loading" was still the top): the loading menu's frame on a
  black ground, hanging 1.2 m in front of the eyes until the menu closed.
- **Now** (`camera::HudOverlayShown`): the 2D layer's overlay and the hand
  HUD are hidden on any frame while the game loads - the loading menu on
  top of the stack, or the loading thread active - and shown again once
  the menu is gone. Logged once per load: "Hud: a world frame while the
  game loads - the 2D layer and the hand HUD stay hidden".
- Tests: `frame_logic_test` (shown on a world frame alive and not loading;
  hidden off a world frame, for death, while loading). Harness: in the
  `hands-in-menus` run of 2026-10-11 the line came between "menu Loading"
  and "menu none", and "Hud: live" only after. Headset: open.

### 4.43 No drop from the inventory with the left A behind another window (the tester, 2026-10-12 night; fixed 2026-10-13, unproven in the game)

- **Reported:** "kann im inventar nicht mehr items droppen mit links A" - on
  the builds of the evening of 2026-10-12. The drop by the left A over an
  item in the inventory worked on 2026-09-27 (`inventory-drop.txt`, PASS:
  Shift held, a click under the cursor, one item dropped).
- **Found 2026-10-13.** The harness reran `inventory-drop.txt` on the build
  of fd9ec72 and the drop worked: the items line at "held" names a new
  weapon reference with a dynamic form id 102 units from the eyes, the
  dropped sword. The difference to the tester's game is the window in
  front: his log says "Input: the game's window is behind another window -
  the controllers go straight into the game's input" before the inventory
  rounds, so his keys went through the engine route (4.36's background
  input of 2026-10-09), while the harness's drop went through Windows with
  the game in front. His log also holds three clicks on "Steel_Longsword"
  with the triggers at 0.00 - the drop's own clicks, the left A - and after
  each the sword's scabbard hidden: the item EQUIPPED, as a plain click
  does.
- **Why, read in Oblivion.exe 1.2.0.416:** the engine reads the keyboard
  two ways. Its state (GetDeviceState into CurrentKeyState, +0x18F4 of
  OSInputGlobals) is what the controls answer, and what the engine route
  writes. Its buffered EVENTS (GetDeviceData, one at a time, through the
  reader at 0x00403C90: 1 for a down, 2 for an up, the DIK code through a
  pointer) are what the interface manager drains each frame (0x005834B9)
  and keeps its modifiers from (0x0057F7A0: Left or Right Shift down sets
  bit 2 of its +0x118, up clears it; Ctrl bit 1, Alt bit 0) - and
  `InventoryMenu::HandleClick` (0x005ABBC0, the vtable's third entry) takes
  the item click for a drop by that bit (0x005ABD80: `[manager+118h] >> 2 &
  1`). With the game behind another window the keyboard device is not
  acquired and yields no events, so a Shift held in the state alone was
  never a modifier, and the click was a plain click. (The flag 0xB3B43D
  tested first in HandleClick is the quick-key wheel's, menu 0x416, not the
  drop's; and the game imports no GetKeyState.)
- **Fixed:** a second detour at the reader (`addr::kInputNextKeyEvent`,
  game/EngineInput.cpp): every change of a key's held state through the
  engine route queues an event (`EngineKeyEvents`, InputRoute.h - a down
  once, an up once, none for the mouse buttons, which the game reads from
  the state), the reader hands the queue out before the device's own, and
  letting everything go (the route changing, the hand mode off) queues an
  up for each key held. The same events carry a text field's letters, so
  the VR keyboard's typing is expected to reach a field with the game
  behind another window now - not tried. input_route_test covers the
  queue; the detour's install is logged ("Input: the key event reader at
  00403C90 hands out ...") and refused with a log line when the bytes
  differ.
- **Open:** not run in the game (no game starts on 2026-10-13); the
  scenario for it is `inventory-drop-background.txt` (its one run that
  morning was spoiled by the runner's console text, see the harness doc).
  The tester's headset is the proof: the left A in the inventory with the
  game behind another window.

### 4.44 A spell ring on the other hand (the tester, 2026-10-15; built 2026-10-16)

"neue hotkey für linken controller. linker stick press nicht mehr quests
sondern eine zauberbuch als hotkey wie wir das schon rechts haben." Wanted:
the other hand's press opens a ring of spells, chosen and used as the hotkey
ring is (4.4), in place of the journal (F1).

- **Built (2026-10-16).** The other stick's *short* click opens the player's
  spellbook on the quick menu's ring at that hand, latched, the way the right
  stick's opens the hotkey ring: the hand moves to a slot, the next click
  makes that spell the active one - `PlayerCharacter::SetActiveSpell`
  (0x00664700), what the magic menu's click ends in, handed the SpellItem's
  MagicItem (the form + 0x18) as OBSE's SetActiveSpell command hands it
  (xOBSE Commands_Player.cpp) - a click in the middle closes it. The stick
  *held* past `[Hands] StickHoldSeconds` stays the run: held, the run control
  is down from the press on (a short click runs for that moment, nothing
  more); with `[Hands] RunToggle=1` the hold reached switches the run, the
  click being the ring's now. A press the chord took is neither.
- **The slots: the spellbook, not a list of its own.** Every spell the player
  knows that the magic menu would cast - spells, greater and lesser powers;
  not diseases, not abilities (a SpellItem's type at +0x38) - read from the
  player's base form's TESSpellList (TESActorBase +0x54, its first node
  embedded at +0x58; xOBSE GameForms.h, OBSE's GetSpells reads the same) each
  time the ring opens, in the order of the names (the case left out, the same
  name by form id), eight a page, up to ten pages (eighty spells; more are
  left out and logged), the other hand's trigger turning the pages - kept
  from the rest of the hands while the ring is up, as the quick menu keeps
  the weapon hand's (`vr::QuickMenuKeepsTrigger`). The page shown is kept
  between openings. A gold dot at a slot's corner marks the spell that is
  active now (`GetActiveMagicItem` 0x0065D4A0, matched against the book by
  its MagicItem); "Spells" stands under the middle. The icons are the game's
  own (a spell's first effect's, 4.4) and `QuickMenuIcons`, `QuickMenuRingMetres`
  and `QuickMenuDeadZoneMetres` are shared with the quick menu. `[Hands]
  SpellRing` (default on; the settings row "Spell ring" under Hands: menus)
  gives the click back to the run alone.
- **One ring at a time:** neither ring opens while the other is up; neither
  opens in a menu (the spell ring sets no hotkeys - the quick menu's 4.5 does
  that for spells as well).
- **Where.** `vr/SpellRing.h` (pure: the book, its order, the pages, the
  active slot; `spell_ring_test`), `game/SpellBook.h` (the engine reads and
  the two calls), the hand mode's `spellRingTap` and the left stick's hold
  (`hand_mode_test`: the short click's tap, the hold's run, the chord, the
  ring off, the toggled run moved to the hold), the painter's active dot and
  title (`quick_menu_painter_test`, with the ten-page dot row clear of the
  side slots), `UpdateSpellRing` in CameraHook.cpp over the quick menu's own
  `StepQuickMenu` with its own state. Log lines "SpellRing: opened at the
  other hand ... page N of M: 1 Flare, 2 ...", "SpellRing: slot N used (...)
  - the engine took it; the active spell now ...", "SpellRing: closed without
  a spell"; budget 30 lines.
- **Harness** `spell-ring.txt`: Flare added by the console, a short left
  click, the hand up to slot 1, the next click; then the stick held 0.9 s
  (the run, no ring on its release). See docs/hand-script-harness.md for the
  run.
- **Not tried in the headset yet.** Whether the ring at the left hand reads
  as well as the right's, and whether the active spell's HUD icon follows the
  set at once (the engine's own hotkey path for a spell was not read; the
  harness reads the active spell back through GetActiveMagicItem).
- **Open.** The Index's left trackpad click is still the journal (F1); the
  controls card's other-hand page names the spell ring in its place and the
  README's table keeps the journal row. A spell cast by the trigger right
  after a set was not timed.
- **Open (the tester, 2026-10-16: "thumbstick drücken öffnet spell menü oder
  quickmenü NUR auf quest controller. wenn ich index controller habe dann
  nicht. dort geht beides über linkes oder rechtes trackpad").** Wanted: the
  stick clicks open the spell ring and the quick menu on a Quest's Touch
  controllers only, which have no trackpad; on the Index both rings are the
  trackpads' - the left trackpad's click the spell ring, the right's the
  quick menu - and the stick clicks there open neither. Today the Index has
  both: the right trackpad's click is the ring's pad (CameraHook's
  `UpdateQuickMenu`, `in.pad`, the 2026-09-27 design) and the right stick's
  short click its tap (4.4, the swap of 2026-10-15); the left stick's click
  is the spell ring on every controller and the left trackpad's click the
  journal. Not built ("notiere"). The way: a hand knows whether its
  controller has a trackpad - the controller type string of the device
  (`Prop_ControllerType_String`: "knuckles", "oculus_touch", "vive_controller")
  read once when the hand connects, or whether the two trackpad actions have
  an origin bound (`IVRInput::GetActionOrigins`); with one, the rings' taps
  are the trackpads' clicks and the stick clicks are left to the walk, the
  run, the sneak and the Rest menu's hold; without one, the stick clicks as
  now. An INI override (`[Hands] RingsOnTrackpad=auto|stick|trackpad`) for
  the harness, whose scripted controller reports every action bound and
  would otherwise count as an Index, and for a wand. Cost: small to medium -
  the ring and spell ring inputs exist and only their source changes, the
  controller type is one property read, hand_mode_test gets the two
  controllers' flows; the risk is the harness scenarios built on the stick
  (`quick-menu-stick.txt`, `spell-ring.txt`) needing the override, and the
  journal losing its only key on the Index (the Tab menus' B keeps it).

### 4.45 Index controllers: the rings on the trackpads held (Nadi, 2026-10-22; built the same day)

"wir erkennen automatisch ob index controller oder andere controller. wenn index dann ist spellmenü
links das halten auf dem trackpad statt linker stick press und hotkeys rechtes trackpad halten statt
linker stick press. wenn andere controller sticks click wie bisher. erstelle dafür die bilder mit
index controller auch."

- **The detection.** Each hand's controller type is SteamVR's `Prop_ControllerType_String` (7000,
  openvr.h; read through deepwiki ValveSoftware/openvr): "knuckles" is the Index
  (`vr::ControllerKindFromType`), any other named type is another controller, none is unknown and
  asked again every 90 frames. Read once per device in a hand (`OpenVRBackend::HandControllerKind`),
  logged once ("the right hand holds a "knuckles" controller - an Index: its ring on the trackpad
  held"). The kind travels with the hand's pose, so a left-hander's swap carries it.
- **An Index** (`vr::RingsOnTrackpad`): the weapon trackpad held is the hotkey ring (as before, on
  every controller with a trackpad) and the weapon stick's short click taps nothing - its hold is
  still the Rest menu; the other trackpad held is the spell ring (`HandModeResult::spellRingPad`,
  open while held, a release on a spell makes it the active one), and the other stick's click is
  the run's alone, as with the ring off. The other trackpad's click no longer presses the journal
  (F1) while the spell ring is on; the journal stays in the Tab menus. With the spell ring off the
  trackpad is the journal's again.
- **Other controllers, and unknown:** the stick clicks as before.
- **The controls card:** with an Index in either hand (`game::IndexControllers`, the last known) the
  pages that show the controllers - 1, 3 and 5 - show an Index's drawings (pic10..pic15,
  `controls_{1,3,5}_{right,left}_index.dds`, `ui::ControlsCardDrawing`), and page 5 says the
  trackpads ("Weapon trackpad held: the hotkey ring.", "Other trackpad held: the spell ring."). The
  other controllers' page 5 no longer mentions the Index.
- **Tested:** hand_mode_test (the type's words, an Index's stick clicks free, the pad level while
  held, the journal key held up, the ring off giving the trackpad back, another controller's pad
  never the spell ring), native_settings_test (the sixteen drawings, the Index's pages and words,
  every line within 56 characters), the asset test (pic10..pic15 and their DDS). Harness PASS
  headless: `spell-ring-index.txt` (both scripted controllers `index 1`: the stick clicks open no
  ring, the other trackpad held opens the spell ring once, slot 1 lit, let go - Flare the active
  spell), `controls-card-index.txt` (drawings 10, 2, 12, 6, 14), and the other controllers'
  `spell-ring.txt` and `controls-card.txt` unchanged. Not covered: a real Index's type string
  through SteamVR (the harness's hands are scripted) - the log line above says it in Nadi's next
  session.

## Beta reports of 2026-10-17 (two testers, Quest 3 over Virtual Desktop; the small items built 2026-10-18)

What was built on 2026-10-18 from these, each marked **Built** below: the corpse panel's edge
(`vr::ContainerAnchor`), the stow zone at the drawn hand (`vr::DrawnHandInTracking`), the
hands' pitch rows and the stick's turn speed row in the settings menu, the controls card's
door and chest lines with the stow ring on by default, the engine's auto vanity camera held
off (`game/VanityCamera.h`), and a log line for actions that stay dead
(`vr/ActionsWatch.h`). Open: the analogue stick speed, the left-handed mirror, a Touch
preset, the shudder's measurement, the sprint latch's cause.

**Tester A ("yellow landen", 0.3.0 beta 4, Windows, OBSE 21 - not xOBSE 22 as the README asks; his
OBVR.log and OBVR.log.prev of 2026-10-17 in the tester's Downloads, a 148 s recording of the Imperial
Substructure at 68 to 71 fps of a 72 Hz target, 45 to 48 ms latency):**
- *"super shuddery movement"*: the recording's frame rate sits under the headset's; his log has the
  monitor present without vsync. What OBVR itself costs on Windows is measured only in part (13.6 %
  reprojection on the developer's machine). Theirs and ours; the `[Performance]` capture and the
  SteamVR frame timing would settle it. Cost of the measurement: medium.
- *"cant open doors not sure how to pick up items"*: `[Hands] TakeOnlyByHand` is on by default, so
  the activate button takes no loose item - the grip holds it and the chest stows it (vr/Stow.h); his
  log shows two stows ("Stow: the held item is at the body") and "Pick: a door or the like under the
  laser takes it from the items (the laser's pick, Activate opens)". A door is the laser and A. Ours as
  words: the controls card says neither; the stow spot ring (`StowSpotVisible`) is off by default.
  Cost: small (the card's lines, the ring on by default for the beta). **Built 2026-10-18:** the
  weapon hand's card says "A: open a door, talk, use what the laser points at - not pick up" and
  "Grip on an item: hold it. Let go at your chest: kept. Mid-swing: thrown" (ui/NativeControlsCard.h,
  README's table the same; native_settings_test checks the words), and the stow ring shows while
  an item is held by default (`StowSpotVisible=1`, vr/Stow.h, the template INI).
- *"ui of dead bodies is oftend flipped the wrong way"*: `vr::ContainerAnchor` (DialogPanel.h) takes
  the panel's right edge from the horizontal part of the line of sight; over a body at the feet that
  part is a sway of the head, so the edge turns round between frames and the panel shows its back. His
  log: "its face tilted 58 to 68 degrees" on the corpses. Ours. Fix: the head's own right edge once
  the line is steeper than about 60 degrees. Cost: small (pure, dialog_panel_test).
  **Built 2026-10-18** (`vr::ContainerAnchor`, `ContainerEdge`): two mechanisms, both turning the
  panel upside down to the viewer, since the geometry allows both and his log (41 to 84 degrees
  steep, placed over the body's bound centre, which for a ragdoll is where the body's middle
  lies, not where the hand is) does not say which he saw. Over a line steeper than 60 degrees
  the edge is the head's own right, levelled and squared to the line (the level part of such a
  line is a residual of where the head stands over the body). Over a shallower line the edge
  stays level across the line of sight, but an edge that points against the head's right - the
  body's level direction behind the head's facing, as when one stands over or beside a corpse
  and reaches it - is turned round. dialog_panel_test covers both, the chest rule unchanged.
  The Container log line names the edge taken. Harness: `reach-open-body-behind.txt` PASS
  (a corpse 0.8 m ahead, the head turned round over it, 46 to 49 degrees: "turned round to the
  head's right"); `reach-open-body.txt` for the steep case: not produced in five runs (the corpse lies 0.8 m
  ahead whatever placeatme is asked, a line of 56 to 58 degrees, and walking onto it shoves
  it) - docs/hand-script-harness.md; the rule is covered by dialog_panel_test. The headset
  check is open.
- *"smooth turning is waaaay too slow"*: `[Hands] TurnSpeed` (12) is mouse pixels a frame at full
  deflection (game/HandControls.h), so the turn rate hangs on the game's mouse sensitivity and the
  frame rate, and the row is not in the settings menu (only `[Look] TurnSpeed`, the eased turn).
  Ours. Fix: the row (small); the turn in degrees a second through the camera's yaw as the snap turn
  does (medium). **Built 2026-10-18:** the row "Stick turn speed" under Hands: moving, 1 to 60
  (settings_list_test). The degrees-a-second turn stays open.
  **2026-12-01, "drehen mit rechtem stick sorgt noch f�r slows":** the pixels were sent per frame
  without the frame time, so at SteamVR's half rate (45 Hz) the turn halved and juddered. Now the
  turn a frame = rate x the frame's real time (`vr/StickTurnLogic.h`, `stick_turn_logic_test`):
  `TurnSpeed` keeps its number and means mouse pixels a frame at 90 Hz, so existing INIs turn
  exactly as fast per second at 90 Hz as before, and at 45 Hz the same degrees a second. The
  part under one pixel is carried to the next frame; a frame over 0.1 s counts as 0.1 s. Snap
  turning is a separate path and unchanged. Headset check open.
- *"left handed mode inverts hands to face the wrong direction"*: `LeftHanded=1` swaps the
  controllers' roles as a whole and the pin puts the game's right hand, with the right hand's
  calibration, on the left controller - a mirror image. Known as a limitation (section 4; the body
  keeps its own arms). Proper support pins each physical hand as itself and moves the weapon to the
  other bone: medium to large; not now, play right-handed. **Built 2026-10-20 another way:** the
  whole first-person skeleton is drawn mirrored with LeftHanded - the root's rotation turned over
  about the head's midplane, the hands pinned with their calibrations mirrored, the renderer
  culling the other way in the first-person pass - so a left hand holds the weapon and the right
  the shield, torch and spell, each on its own controller, and the body's arms reach them across,
  the first-person arms laid onto them through the skins' bind-pose partners (game/BoneMirror.h);
  with it the beam's yaw and the palm's side go by the physical controller (they went by role, a
  left-hander's beam 10 degrees off) and the arms' rest offset mirrors. left-handed-spec.md 2.1 has
  the how and the measurements, `left-handed-mirror.txt` the harness.

**Tester B (avolpe, Quest 3 over Virtual Desktop, 120 Hz, RTX 5070 Ti; his 15 s clip shows the
Hands page with Right hand roll 90, yaw 175, Left hand roll 95, Hand forward 15):**
- *the joystick emulates WASD, no analogue speed*: true - the stick presses the move keys
  (game/HandControls.h, HandKeyMap) and the direction is continuous only because the body turns to
  the walk direction (vr/WalkDirection.h); the speed is walk or run. Analogue speed needs the engine's
  movement speed set each frame from the deflection: medium, unmeasured in the engine.
- *no pitch row for the hands*: the settings menu carries roll and yaw rows only
  (ui/SettingsList.cpp); `RightHandPitch`/`LeftHandPitch` exist in the INI, and the fit (Adjust hands:
  on, close a grip to hold the hand still, move the controller to where the hand should sit, open the
  grip) writes all three. His Touch numbers: pitch 50 both, `HandGripUpMetres` 0.04,
  `HandGripForwardMetres` -0.23. Ours. Cost: small (two rows); a Touch preset by controller type: small.
  **Built 2026-10-18:** "Right hand pitch" and "Left hand pitch" beside the roll and yaw rows
  (settings_list_test). The Touch preset stays open: the controller type is read nowhere yet.
- *robes and the Shrouded Armor show two sets of hands*: known (player-body-spec: robes that carry the
  hands in the upper body cannot hide the body's hands, they sit inside the first-person ones).
  Workaround `[Body] Visible=0`. Fix idea: the body's hand bones shrunk to nothing under such a robe,
  the way the bare wrist is shrunk (BonePin.h). Cost: small to medium, a robe in the harness.
  **Fixed 2026-10-18** with the third tester's fingers (below): the suit's hand is a shape named
  plainly "Hand" under the suit's node, hidden now (`BodyNodeHiddenOnArm`); the Shrouded Armor is
  cut like the Black Hand Robe.
- *performance drops with human NPCs in view, not with creatures*: unmeasured. The humanoid-only work
  is the contact capsules (`HandsStopAtBodies`, `SwingsStopAtBodies`, `PunchesStopAtBodies`,
  `WeaponStopsAtBodies`), `SlowApproach`, `CombatRing`, the attack tempo, the enemy bars and the NPC
  look-at. The `[Performance]` capture (docs/performance-profiling.md) names the cost; the toggles
  find it by halves. Cost to find: medium.
- *cannot put a held item into the inventory, letting go at the chest drops it*: the stow zone is
  measured at the controller (`BodyRelative(f.head, f.headPosition, cr.position)` in HandMode.cpp),
  0.17 m ahead and 0.33 m under the eyes, 0.16 m round; with his `HandGripForwardMetres` of -0.23 the
  drawn hand is 23 cm behind the controller, so when the drawn item touches his chest the controller
  is 0.40 m out - outside. Ours. Fix: the zone at the drawn hand (the controller plus the grip
  offset). Cost: small (stow_test, the harness stow scenario). The tester's call (2026-10-17):
  first point him to the settings - "Place the stow spot" and "Adjust hands" under Hands, and
  MenuQue for the menus - before anything is built. **Built 2026-10-18:** the zone and the
  ring's placing measure the drawn hand - the controller plus the shared grip and the hand's own
  (`vr::DrawnHandInTracking`, `DrawnHandTracking` in CameraHook; stow_test) - so the item that
  touches the chest is at the spot whatever the fit. Harness `stow-drawn-hand.txt` PASS with his
  -0.23: the controller 0.40 m out, the drawn hand 0.17 m out, "at the body", taken; the same
  script measured at the controller reads "away from the body" and drops the sword.
- *sprint and jump stop working, a restart helps, maybe the arms away from the chest*: the gesture
  block holds the engine's block key - the fist guard (fists readied, both hands no lower than 20 cm
  under the eyes and 12 cm ahead, `IsFistGuard`) or the bow guard (the bow upright; tester A's log:
  "the bow is held upright - blocking" 12 times). Blocking walks; whether it also refuses the jump I
  could not verify (UESP names a dodge jump while blocking at Journeyman Acrobatics). The "until a
  restart" part is unexplained - a guard that never let go, or a readied weapon he did not notice.
  His log would show "blocking". Cost: a toggle for the fist guard small; the cause of the latch
  needs his log. **Built 2026-10-18** for the log he will send: a tester's log of 2026-10-17 (OBSE
  22, the one with `[Performance]` on) read "bound mask 00" four times - every action of the set
  inactive on both hands, the sticks and buttons dead meanwhile, SteamVR giving the input to
  something else (its dashboard, an overlay, the headset put down) - and the one line for it was
  written on the change alone. `vr/ActionsWatch.h` (controller_actions_test) now counts the
  seconds and the log says "the right hand's actions have been inactive for N s" at one second
  and every ten after, and "are back after N s" - whether the sprint went with such a stretch
  will be readable. The fist guard's toggle stays open.


## Beta report of 2026-10-17 (a third tester, artemis, Quest 3; measured 2026-10-18)

The report: "1) A lot of fingers in some suits (looks funny) 2) Every time I get on a horse, I
end up hovering about two meters above it and start swaying from side to side. Furthermore,
while riding, if I turn my head to the left, the camera turns to the right, and vice versa.
3) During every vampire feeding, I just drift away. 4) Some outfits are not rendered in full
detail (though certainly not all of them)." Three clips and a picture of the inventory, no
log.

- *the fingers*: reproduced in the harness (`robe-hands.txt`, run 1): the Black Hand Robe
  (DBBlackHandRobe 000651D2, biped slots upper body, lower body, hands, feet - 0x3c - in one
  mesh; the Shrouded Armor, DBLeatherCuirass 000347F7, is cut the same) showed the body's
  gloved hand inside the first-person one with other fingers, the picture at "robe-closed".
  The cause, read off the body tree (Debug.BodyTreeProbe at the mark): the hand slot's model
  is a node "Hand  (<form>)" under "Player", which the body IK's hides match; such a suit builds
  no hand node - its hand geometry is a NiTriShape named plainly "Hand" under the node
  "UpperBody  (000651D2)" (the nif's shapes: five "UpperBody", "Arms", "Foot", "Hand" with 36
  bones), and the walk passed it by, two nodes hidden instead of three. Fixed: `BodyNodeHiddenOnArm`
  (BodyIkLogic.h, body_ik_test) hides a "Hand" under any slot model's node too; the scenario
  expects the hide line. Cost was small.
  **The rings (beta 5, 2026-10-21: "The rings behave as if they were extra fingers", his video:
  a ring on each index finger standing straight out over the knuckle while the finger curls).**
  A ring's mesh is rigid and hangs by its Prn on "Bip01 R Finger1" (Clothes\Ring\RingBrass.nif
  read with pyffi); the engine hangs one on the first-person skeleton and one on the body's,
  the body's as a node "RightRing  (<form>)" under the finger bone (`ring-fingers.txt`, run 1,
  Debug.BodyTreeProbe: flags 000E, shown, three nodes hidden). The body's fingers are never
  posed - only the arm bones are laid onto the body - and the hides took only what hangs on
  the hand bone or a forearm twist, so the body's ring stood on the body's straight finger
  while the first-person finger curled: the stub. Fixed: `BodyNodeHiddenOnArm` hides whatever
  hangs on a finger bone ("Bip01 R Finger*", "Bip01 L Finger*") that is not a bone itself
  (body_ik_test: a ring on either index finger's bone hidden, a finger's next link left, a
  thumb's link left, a "Ring" on the forearm left). Run 2, 12:44 PASS headless: the hide line
  for "RightRing  (00038015)" on "Bip01 R Finger1", four nodes hidden, the tree's ring flags
  000F, and the picture at "ring-curled" with the gold ring on the curled first-person finger.
  Headset: open (the tester had rings on both hands; the left ring's node is the same rule by
  name, not seen in the harness - two more console lines would have run into the four-line
  bug). Cost was cheap.
  **Accepted in the headset 2026-10-21** (Nadi: "ring am finger. abgenommen!") with one ring on; two rings at once are the same rule by name and were not tried.
- *the horse*: reproduced in the harness (`horse-ride.txt`, run 5 of 2026-10-18, the mount by
  the crosshair on the horse and A - the engine's activation ray is the head's, and
  "0002008C.Activate player" from the console mounts nobody): the engine switches to third
  person at the mount (Enhanced Camera's source hooks that very switch, its POV02 site
  0x0066CEEE after the mount zoom at 0x0066CED2; the dismount 0x0066CF5D, the vampire feed
  0x0066CCBD) and sets the player's byte at +0x71C ("Sit Down, Mount Horse, Vampire Feed" in
  Enhanced Camera's reading; verified: 1 from the mount's switch, 0 again 116 frames later,
  when the ENGINE switches back to first person by itself). Full VR put the player back into
  first person one frame after the engine's switch (`HandModeForcesFirstPerson`), and the
  mounted first-person camera the engine then built stood 245 units over the horse against 118
  on foot - the picture at "mounted" looks down on the horse's ears from under the stable's
  roof, the tester's two metres - and swung 53 to 59 units sideways and back with the head and
  the horse still (the sway). Not the visible body: `horse-ride-nobody.txt` ([Body] Visible=0)
  read the same 245 and the same sway. Left to the engine (`horse-ride-third.txt`,
  ForceFirstPerson=0), its own first person after the animation stood 175 units over the horse
  and still. The turn's sense: the view's heading follows the head on the horse as on foot (a
  head 45 degrees left turned the view 45 degrees left in every run); what the tester saw as
  "turn left, the camera turns right" is the camera's PLACE moving - on a head turn the
  engine's camera dipped 110 units and swung 90 to 220 units off the horse, the world swinging
  the other way. Fixed (small): `HandModeForcesFirstPerson` takes the engine's animation (the
  bytes at +0x71C and +0x71D) and forces nothing while one plays, the engine switches back
  itself; the final run (`horse-ride.txt`, run 18) reads 175 over the horse, the camera riding
  on the horse's own position through its walk (no sway), the head turns right clean and the
  head turn left still dipping 64 units - the remainder is open: the engine's mounted
  first-person camera on a turned head, with the horse itself turning in that run (medium: the
  engine's mounted camera unread, REA on 0x0066C580's callers; the look-at gate tried and
  reverted, unproven). **Measured further 2026-10-18 afternoon:** not the body - the same ride
  with `[Body] Visible=0` (`horse-ride-nobody.txt`, with the fix) dips MORE: at the mark with the
  head 45 degrees left the engine's camera stood 52 units over the horse against 175 ahead, 80
  units off it sideways, and the horse itself had moved 110 units with no stick input; with the
  head 45 degrees right the horse's heading had turned 24 degrees (4.368 to 4.794), the camera 53
  over it; with the head ahead again 175 over it, on its position, whatever the heading. So the
  dip is the horse moving and turning while the head is turned, and the camera is the engine's
  own on the moving horse. Read with REA (Ghidra): the engine's camera update is
  `FUN_0066b710` (0x0066B710..0x0066C1FA). In first person it builds the camera's rotation from
  the player's heading (vtable +0x1E0) and pitch (0x004A9720), adds the first-person skeleton's
  own camera node's bob (the node at [0x00B3BB0C]: its local rotation's +0x3C and +0x40 taken as
  angles times pi/2, unless 0x005E6C10 says no), and takes the camera's POSITION from that node's
  world position (+0x88), blending it towards a second node [0x00B3BB10] by
  [0x00B36BD0]*t while a transition runs; third person and the vanity orbit are the other
  branch. The first-person skeleton's root is what OBVR turns and moves with the hands
  (game::PlaceFirstPersonArms, the root's rotation = the controller's relative rotation times
  the base), and its camera node hangs under that root - so on the horse the engine's camera
  position is wherever OBVR's arms root puts that node, and what steers the horse when the head
  turns is still unread (OBVR writes the player's yaw only for the aim and the walk steer,
  neither active; the mounted yaw at +0x61C stayed 0.0000 in every run). Next (medium): log the
  first-person camera node's world position against the arms root at the riding marks, and read
  the mounted steering - the sites that touch +0x61C at 0x0065DC10 (a save/restore through
  0x00B3BB7C), 0x00671CD0 (the per-frame add of the mouse's turn, clamped to +-pi/2 when the
  process state (vtable +0x36C) is 4) and 0x0066CAFD. The camera node stays under WorldRoot on the horse (the ancestry logged
  at the mount, `CameraLineageChanged`); "Camera: riding at the mark" logs the engine's own
  camera, the player's rotZ and rotX, the mounted yaw (+0x61C), the horse's heading, the bytes
  and the third-person zoom (300 throughout).
  **In the headset (Nadi, 2026-10-18 evening, the build of fc2de59):** the ride works - the
  third-person mount animation "maybe not quite centred", then first person on the horse.
  Two things seen on the horse, open: (a) the view slides a little to the left or right
  (the dip and drift measured above, the horse moving and turning under a turned head);
  (b) **no snap turn on the horse** - the right stick does nothing, only the left stick
  turns, and smoothly. Vanilla turns a mounted player's heading by the mouse through the
  mounted yaw at +0x61C (0x00671CD0, the per-frame add clamped to +-pi/2 while the process
  state is 4); OBVR's snap turn writes the player's yaw, which the horse's steering reads
  through another path. Next: the snap turn on the horse as a write of +0x61C, or of the
  horse's heading itself (medium, the mounted steering still unread).
  **Measured 2026-10-19 midday (horse-ride.txt, twelve runs, the riding detail and flag
  lines in the log):** (1) on the horse the engine hangs the whole first-person skeleton
  under the horse's "ActorParent" bone on its spine - the chain read: Camera01 < Bip01
  NonAccum < Bip01 < BASE Characters\_1stPerson\Skeleton.NIF < Player1stPerson <
  ActorParent < Bip02 Spine2 - and takes the mounted first-person camera's position from
  the Camera01 in it; the body's own skeleton ("Bip01" under "Player") is not in that
  chain. (2) With the head turned 45 degrees and the sticks still, the horse turns in
  steps of 18-22 degrees a few seconds later (5.498 to 5.106 to 4.772 rad), shifts 30-80
  units and comes back, with its process's movement flags 0000 throughout - so neither
  the stick's keys nor the mouse turn it; while it turns, the engine's camera on its spine
  swings up to 90 units sideways and dips up to 150 (the view that slides). (3) OBVR's
  placement of the first-person root (PlaceFirstPersonArms) was gated off under
  ActorParent (`ArmsRootUnderHorse`, FirstPersonArmsLogic.h, its unit flows) - the root
  then still moved with the horse's bone, so the slide is the horse's turn animation, not
  OBVR's write; the gate stays, since those writes landed in the engine's camera anchor.
  (4) Who turns the horse: `[Debug] HorseTurnProbe=1` (game/HorseTurnProbe.h, a detour at
  the actors' turn-by 0x00659B90 that logs the mounted horse's turns with the caller) is
  built; with the AI off (`tai`) the horse never turned but the mount never completed
  either, and four runs with the AI on pressed A at a horse that had wandered off. Next:
  `tai` at the "mounted" mark, then the head turns (small, one run): the probe's caller
  names the steering, and no turn at all says the AI does it.
  **Found and fixed 2026-10-19 afternoon (runs 13-20):** not the engine. The per-frame
  log of the headings showed the horse's heading and the player's rotZ set to the same
  new value in the same frame, in jumps of 8 to 34 degrees, the horse's place with them
  (up to 110 units) - with the AI off after the mount, with nothing through the actors'
  turn-by (the probe saw no call), with the stick still. With every piece of hand
  physics off the jumps were gone and the camera stood within 7 units through the head
  turns; the bisection: the hands' stop at bodies alone, the stops at walls alone and
  the mount taken out of the bodies' list did not take them away, the shove alone did.
  The log named it: "Shove: the right hand at 6.5 m/s towards 4101A318 - hard",
  "4101A318 knocked down ..., taken as a hit, in the face" - the horse the riding line
  named. The rider's hands sit inside the horse; the shove's search for the living
  actor at the hand (game::LivingActorAt) found the horse, knocked it down as a hit,
  and the engine set the horse and its rider down anew - the camera on the horse's
  spine swinging with it, the hands moving fast with the camera, the next shove. Fix:
  the horse the player rides is never a body for the hands, the blade, the strikes, the
  grapple, the lead or the shove (`ActorMayBeABody`, BladeContactLogic.h, its unit
  flows; game/BladeBodies.cpp and game/MeleeHits.cpp read PlayerMountedHorse). Proof:
  `horse-ride-turnprobe.txt` with all hand physics on - no jump, no shove line, the
  camera within 7 units of its place at every mark and second through the head turns.
  What the view still does on a horse: ride the engine's camera on the horse's spine
  through its walk, as vanilla does.
  **In the headset (Nadi, 2026-10-19 evening, the beta 5 build), two open bugs:**
  (a) **looking right or left while riding does not turn the view** - neither side,
  during the ride; (b) **the camera moves too much with the horse's motion -
  "nauseating"**: the engine's mounted camera rides the horse's spine through its walk
  (the chain of 2026-10-19 midday, Camera01 under ActorParent under Bip02 Spine2), and
  what passes on a monitor is a bob and sway the headset cannot take. Not measured yet;
  the shove fix of the afternoon is proven only to have stopped the jumps. Hypothesis
  for (a), unverified: on the horse the engine takes the view's heading from the mounted
  yaw at +0x61C (0x00671CD0, the mouse's per-frame add), which OBVR's head yaw never
  writes - the same path the missing snap turn sits on. Next for (a): one harness run
  of horse-ride.txt with head turns at the marks, reading the "Camera: riding at the
  mark" lines (engine camera heading against the head's yaw) - small; then the head's
  yaw into +0x61C (medium, the mounted steering still unread, and it would also give
  the snap turn). For (b): the mounted first-person camera placed by OBVR from the
  horse's root and the head, not from the Camera01 on the spine - the position smoothed
  or held at the saddle's height, the rotation the head's own - medium: the chain and
  the anchor are known, PlaceFirstPersonArms is gated off under ActorParent precisely
  because writes there landed in the engine's camera anchor, so this is the place to
  write deliberately; risk is the feel (how much bob to keep so the ride still reads as
  a ride), headset only. Beta 5 went out with the horse line softened to this.
  **(a) measured and fixed 2026-10-20 (horse-ride-steer.txt):** the standing turns of
  every earlier run turned the view fully - the walk was the difference. With the left
  stick forward and the head turned 45 degrees, the eyes' heading stayed at 34.2 at
  ride-left and ride-right alike, "Walk: the body turns to the walk direction (head) -
  first step 45.0 degrees" and "Aim: a written heading did not land (wrote 6.0945, found
  0.5968 after a step of 0.7854)" in the log: the walk direction's steering wrote the
  player's heading towards the head every frame, booked the step out of the view, and the
  engine set the heading back to the horse's each frame - so the view never turned, and
  on the frame of each write the engine's camera flashed to the new heading and shifted
  7 units sideways over the horse (the riding trace). Not the mounted yaw at +0x61C.
  Fix: no walk steering on a horse (`WalkSteerWanted` takes `riding`, its unit flow); the
  proof run of 09:54 turned -77.9 to -122.9 and -32.9 at ride-left/ride-right (45 degrees
  each way), no steering line, no "did not land". What the harness still cannot say is
  how the ride feels; headset open. (b), the bob: the riding trace (`Debug.HorseTurnProbe`,
  every frame the horse moves, the engine's camera over the horse's place in its frame)
  over 300 clean walking frames of the 09:44 run: height 170.8-174.9 over the horse
  (range 4.1 units), forward surge range 7.9, sideways 4.0, a cycle of about 76 frames
  (a second at 75 Hz), no tilt at all (the camera's up stays 0 0 1), the camera's yaw
  exactly the horse's heading - a position bob only, smooth frame to frame (0.6 units at
  most).
  **(b) built 2026-10-20 (camera/RidingBase.h, `[Look] HorseBob`, Settings "Horse bob
  (0-1)" under Comfort):** on a horse, in first person with the headset, the base of the
  eyes is held in the horse's own frame instead of taken from the camera node on its
  spine. Each frame the engine's camera offset from the horse's place (the reference's
  position and rotZ, `ReadActorPlacement`) is turned into the horse's frame (along its
  heading, to its right, up); that offset settles with a first-order lag of 2 seconds
  (`kRidingSettleSeconds` - a one-second walk cycle leaves 8 % of itself in it, the
  saddle's height after the mount and the terrain's rise are followed within a few
  seconds); the base is the horse's place plus the settled offset plus HorseBob (0 to 1,
  default 0.3) of what the camera is off it. 1 is the engine's camera untouched, 0 a
  steady saddle. A difference of more than 30 units from the settled offset in any
  direction in one frame is taken whole (`kRidingSnapUnits`): the engine's camera
  arrives at the saddle in one frame after the mount (57.9 units over the horse's place
  on the switch to first person, 175 a frame later), and a re-placement of horse and
  rider must not be chased over two seconds. The first frame on a horse, and on another
  horse, takes the camera as it is; off the horse the state is dropped. The rotation is
  left to the engine (the horse's heading, no tilt) with the head's on top as before;
  the head's own position tracking is added after the base as on foot. Unit flows in
  tests/RidingBaseTest.cpp (the frame and back, the first frame, the settle, the share
  at 0, 0.3 and 1 and clamped, a horse that turns and moves, another horse, a bad frame
  time, the reset, the snap and a bob under it).
  **Measured 2026-10-20 (horse-ride-gallop.txt 10:43 and horse-ride-steer.txt 10:45,
  the riding trace and the riding base line joined by frame, Debug.HorseTurnProbe):**
  the horse's reference place and the drawn horse's scene node are one (the node 0.1
  units from the place sideways, 1.8 up, every frame), and the place moves every frame
  while the horse is free - at a gallop 5.3 units a frame with no still frame in 300,
  at a walk 0.98 - so it is a smooth carrier for the base; the still frames of the
  earlier runs (20 % at 10:13) were the horse pushing against the priory's buildings,
  not a physics rate. The engine's camera over the horse at a gallop (300 frames, the
  priory's hill north-west, the horse climbing 380 units in 8 seconds): height 165.5 to
  185.8 (a range of 20.3 units), sideways 6.4, forward 32.4 of which a slow drift is
  most (the camera sits further behind the place the steeper the climb, -1 to -35 units
  over the ride, at most 1.2 units in a frame); with HorseBob 0.3 the base: height 7.1,
  sideways 2.1, forward 19.4 (the drift followed). At a walk on the flat the camera
  bobs 2.1 up, 4.0 sideways, 7.6 forward; the base 1.1, 1.7, 3.2. The base moves frame
  to frame as the horse's place does (its largest step 5.0 up at the gallop against
  the camera's 5.2, both the hill), the head turned 45 degrees each way during the ride
  turns the view 45 degrees each way with it, the eyes at the three mounted marks within
  0.2 units. Headset open: how much of the bob to keep is a matter of feel (HorseBob,
  hot reloaded; 0 for a steady saddle), and whether the drift's two-second lag on a
  steep climb reads as the horse sliding under the rider.
  **Accepted in the headset 2026-10-20 evening (Nadi): the ride with the view turning with the head
  and the bob damped - "ok und abgenommen".**
  **The tilt on a slope (a Quest 3 tester, beta 6, 2026-10-22: "whenever a horse starts moving
  uphill or downhill (tilting its body relative to the horizon), the camera gets 'thrown' out of
  the saddle. Once the horse returns to level ground, the camera snaps back into the saddle";
  his clip the eyes down at the horse's shoulder, the mane before them) - measured and fixed
  2026-10-23.** The riding trace was given the horse node's pitch and roll, the camera's offset
  in the node's full frame, the reference's rotX and rotY and the Bip01 bone's up shares, and
  `horse-ride-slope.txt` (the gallop scenario with the horse placed and turned by the console
  at the mounted mark, its AI off, to where the 10:43 run of 2026-10-20 began its climb;
  `setpos` and `setangle` at the priory mark with the AI running did not hold) rode the
  priory's hill: 2026-10-23 11:04 on the build before, +85, +169 and +61 units over the three
  riding phases, 11:17 on the fix, +94, +316 and +125. What tilts: the horse's scene node -
  its pitch 4 to 13.6 degrees nose-up on the first climb, up to 18.3 on the second, its roll 0
  throughout; the reference's rotX and rotY stay 0.0000, the Bip01 bone's axes keep their up
  shares (x -0.1 to 0, y 0.1 to 0.3, z 1.0). The pitch moves smoothly, at most 0.3 degrees a
  frame at the gallop - no stride rocking in it. In the yaw-only frame the engine's camera
  read up to 53.8 units behind the horse's place on the first climb and 58.9 on the second
  (the correlation of that forward reading with the pitch -0.88); in the node's full frame it
  stayed -12.6 to -3.3, the flat run's own range (the correlation 0.01). So the base's settle
  lagged a saddle that had not moved: the settled offset 25.8 units behind the actual on the
  first climb, the eyes 18.1 units ahead of the saddle at most (the tester's "thrown"). Fix:
  `RidingBase` holds the offset in a frame (`RidingFrameFromHeading`, `RidingOffsetInFrame`,
  `StepRidingBase` with a `NiMatrix33`), and CameraHook passes the horse node's world rotation
  (the heading alone when the node cannot be read); the heading's arithmetic stays as the yaw
  matrix of it, and the heading overloads as the tests' contrast. RidingBaseTest, "The frame
  with the horse's tilt" - nine flows, red before the implementation (no such functions):
  the heading's frame as a matrix the same offset; a 12-degree body's saddle in the world and
  back; the heading's frame reading it 35 back and 4 down; a body pitching to 13 degrees over
  60 frames keeps the base in the saddle within 0.05 units where the heading's frame lags it
  over 15; the settled saddle unchanged by the tilt; a 4-unit stride bob on a level body still
  settled to under half a unit at bob 0. The riding base line logs "the node's pitch N deg".
  Harness, the fixed build 66844eb80bccde58, `horse-ride-slope.txt` 11:17 PASS: the eyes off
  the engine's camera 2.8 to 6.1 units (mean 4.7) through the steep gallop and 1.2 to 5.2
  (mean 3.0) at 18 degrees - the bob's own 30 % share - against 1.6 to 18.1 (mean 9.4) and 1.3
  to 8.8 on the build before. Headset open: the climb's feel, and whether the mount (the
  priory's horse walks off in the second between its AI going on and the A press - one run in
  four today) wants a steadier scenario.
- *the vampire feed*: not reproduced (a sleeping victim and vampirism are a scenario of their
  own). What the data says: the feed's idles are third-person animations only
  (`vampirefeedbedleft.kf`, `...right`, `...bedroll_crawl`, `...bedroll_side` under
  characters/_male/idleanims; nothing under _1stperson), and the engine forces third person for
  them the way it does for the mount (Enhanced Camera's POV04 site 0x0066CCBD after the feed
  zoom at 0x0066CCA0; it reads the feed from the actor virtual at +0x358, which xOBSE names
  HasVampireFed, and names the feed among the animations of the +0x71C byte). Full VR put the
  player back into first person at once, so the feed played with a first-person camera the
  engine had not built for it - the horse's 245 units, and "I just drift away" most likely the
  same camera carried by the feed animation. The mount's fix covers the feed on Enhanced Camera's
  word for the byte: no first person forced while the byte is set, the engine's third person for
  the animation's seconds with OBVR's third-person camera, the engine's own switch back after.
  Unverified for the feed itself: his next feeding, and its log ("Camera: the player's
  sit/mount bytes 0001 ... third person" at the feed, the switch back after), will say.
  **2026-10-18 night, his feed log (beta 4), in the Finery:** the Message menu's button
  clicked, the menu closed, then "Camera: switched to third person (frame 238)", "switched
  to first person (frame 239)" and "Hands: the player was in third person - put back into
  first" one frame later - beta 4 forcing first person a frame after the engine's own
  switch, exactly the mount's case. Beta 4 has no sit/mount line, so the byte itself is
  still unread for the feed; what beta 5 does there rests on the feed setting +0x71C as
  the mount does (Enhanced Camera's reading). His beta 5 feed log will say.
  **Verified in the harness 2026-10-20 (vampire-feed.txt, Bethesda's TestVampireInterior
  with "Vamp Chow" asleep at all hours, the console adding Vampirism100 and PCVampire 4,
  the laser pressing Feed in the game's message box):** the feed sets the byte - "Camera:
  switched to third person (frame 2211, sit/mount bytes 0001)" - and the beta 5 gate
  holds: the engine's own "switched to first person (frame 2584, sit/mount bytes 0000)"
  373 frames (5 seconds at 75 Hz) later, OBVR's "put back into first" only after it; the
  eyes at the bed's side after the feed 4 units from their height before it, the head's
  45-degree turns turning the view 45 degrees each way, no hover and no drift. What the
  harness also found: the game's message box is laid out by the engine at the frame's
  centre ("button_1" from 1287,713 to 1288,765 of 2568x1444, "button_2" at 816, the
  buttons narrow between "background") although the pictures draw it high when the head
  is bowed - the flat picture stays level ahead of the head - so a scenario that presses a
  button aims the laser at the engine's layout, not the picture (vampire-feed-sweep.txt;
  "Hands: at the mark - the laser hits the flat picture at pixel ...; the game's menu
  under the cursor ..., the tile ..." names the tile under the laser at every mark).
  The vampire script's own message box follows the feed and pauses the world, vanilla.
  Open: the tester's own setup (his feed log of beta 5 or later).
  **Accepted in the headset 2026-10-20 evening (Nadi): the feed without the force, one switch
  each way - "ok und abgenommen".**
- *the engine's other third persons - the chair, the fatigue collapse, the paralysis*
  (Nadi, 2026-10-20: "lass die mal ähnlich umsetzen", the comfort settings that skip the
  falls are settings a player may turn off). Enhanced Camera's source hooks five engine
  switches to third person in all: 0x0066C63D for "chair, fatigue knockout, paralysis",
  the mount 0x0066CEEE, the dismount 0x0066CF5D, the feed 0x0066CCBD and the death
  0x00600BCC. **Built 2026-10-20:** `EngineOwnsThirdPerson` (camera/FrameLogic.h, its unit
  flows) takes three sources - the animation bytes +0x71C/+0x71D as before, the high
  process's sit/sleep state at +0x11D (3 sitting down, 4 seated, 5 getting up, 8 and over
  asleep, Enhanced Camera's reading; `PlayerSitSleepState`) and the knock state at +0x11C
  (1 to 4 down, 5 and 6 getting up; `PlayerKnockState`, read directly - game/Shove.h's
  ActorKnockState answers -1 for the player) - and Full VR forces first person only when
  none holds. "Hands: the engine's third person left alone / no longer its own - sit/mount
  bytes, sit/sleep state, knock state" says what held it, and the three stand in a mark line.
  The death keeps its own rule. **Measured (chair-sit.txt 12:07, Aelwin Merowald's chair in
  Weye; fall-third-person.txt 12:08 with [Look] Exhaustion=0, the tutorial quest MQ01
  stopped so its "Your Fatigue is low" box does not pause the world):** the chair - third
  person at the sit-down with the byte 0001, the ENGINE back to first person by itself 62
  frames later with the seat state 4, so vanilla sits in first person and the eyes stay at
  the headset's height over the chair (4 units from standing - the player's own posture is
  the seat in VR), the head's turns turning the view; A again stands up: third person with
  the byte 0100, the engine back after 67 frames, the stick walks on; two switches in the
  run. The paralysis - third person at the fall with knock state 3 held through the eight
  seconds (OBVR's third-person camera behind the body, the head turning it), the knock
  state 0 the frame the paralysis ends and one switch back; the fatigue collapse the same
  with knock state 4 then 3; two switches in the run against 257 without the hold (12:02,
  the knock state unread: third and first every three frames, the eyes 230 units off - the
  "view flickers until you stand" of the beta notes). The chair's first-person sitting is
  the engine's: no seated camera of OBVR's own is needed.
  **With `[Hands] ForceFirstPerson=0` (chair-sit-noforce.txt, fall-third-person-noforce.txt,
  12:21):** the engine comes back to first person by itself in all four cases - the
  sit-down (frame 1887), the get-up (2458), the paralysis (1741) and the collapse (2639),
  no "put back into first" in either run - as it did after the mount, the dismount and the
  feed. So none of the engine's own switches measured so far needs the force; what the
  force still does is undo a third person the engine did not start: the game's own POV key
  (R on the keyboard - Full VR binds no controller input to the view switch, the right
  stick's click is the hotkey ring and, held, the rest menu; the gamepad layout alone has
  it on the right stick's click) and a mod's `ToggleFirstPerson` (xOBSE)
  or tapped POV control for a scripted scene - which it then fights every frame, the old
  knockdown flicker in another coat. Vanilla's own script animations (`PickIdle`,
  `PlayGroup`) do not change the view at all (Enhanced Camera's source handles "a special
  idle playing on the player" in first person, 0x00472EA0). The setting came in with
  c271455 ("keep the player in first person while the mode is on - the hands are only drawn
  there") before any engine switch had been measured. Open, Nadi's call: the default (off
  now that the engine's switches are catalogued and hold on their own, or on as a net for
  an unmeasured switch that does not restore), or a narrower rule that only swallows the
  POV key in Full VR and leaves mods alone (small). The dialogue with the force off
  (dialog-noforce.txt, 12:42 - the vampire's box's Talk, the woken sleeper's dialogue, Esc,
  which opens the Pause menu over it): not one switch, the engine's SetDialogCamera
  answering "third person=0 - nothing to do" every call, the Dialog menu in first person
  throughout - the force does nothing for the dialogue either. So the toggle serves none of
  the engine's own switches, and only fights a third person somebody chose.
  **Removed 2026-10-20 (Nadi: "ganz weg"):** `[Hands] ForceFirstPerson`, its Settings row,
  `HandModeForcesFirstPerson` and `EngineOwnsThirdPerson` with their unit flows, the hold's
  log line and OBVR's call of the engine's ToggleCamera are gone; the readers of the three
  states stay for the mark line ("Hands: at the mark - sit/mount bytes, sit/sleep state,
  knock state, third person"). What this means for mods: a scene a mod shows in third
  person (xOBSE `ToggleFirstPerson`, a tapped POV control) now stays as the mod left it
  and the mod switches back itself; vanilla's `PickIdle` and `PlayGroup` on the player
  never change the point of view. **Measured 2026-10-20 (idle-play.txt, 13:33, the mark
  line "Hands: at the mark - the player's animation" with the five slots of both animation
  data and the engine's own idle answer, 0x00472EA0, game/PlayerAnimProbe.cpp):**
  `player.pickidle` in first person starts a special idle on the FIRST-PERSON skeleton
  (its slot 3, group 02; the third-person body untouched) and the idle's own motion moves
  the camera node with it - OBVR's eyes rose 50 units and went 45 forward with the head
  still (255.4 -1663.8 -145.6 to 260.5 -1618.3 -95.9) for the idle's nine seconds, the
  arms and hands riding along with the wrist still on the hand, back when it ended. In
  third person `player.pickidle` plays on the body (slot 3 of the third-person data) and
  OBVR's chase camera stands. xOBSE's `PlayIdle` started nothing in either view while that
  idle ran, unverified on its own. So a mod's first-person idle does not fight the body IK
  - it moves the whole view, a metre up for a dance. Option, Nadi's call: hold the
  camera's base while a special idle plays on the first-person data (the engine's answer
  is read; the dialogue view holds its base the same way) so only the head moves the eyes
  and the hands stay with the controllers - small to medium, the probe and the held-base
  pattern exist, the harness proof is idle-play.txt with the eyes within a few units.
  The view switch stays the game's keyboard R: Full VR binds no controller input to it
  (the right stick's click is the hotkey ring, held the rest menu - `PlanHandControls`;
  only the gamepad layout puts the switch on the right stick's click, `PlanGamepadControls`),
  so in third person the player has OBVR's own third-person camera and no hands (the hands
  are drawn in first person only) and R brings first person back - the escape from a third
  person a mod leaves behind, keyboard only; a Settings row that switches the view would be
  the controller's (small, open). The scenarios that had the force off
  (horse-ride-third.txt, chair-sit-noforce.txt, fall-third-person-noforce.txt) are gone
  with it, their measurements kept above; dialog-noforce.txt is dialog-talk.txt.
- *outfits not in full detail*, his inventory picture (a robe, the fists up, bare feet
  hanging under the hem with nothing between): not reproduced - the harness paperdoll with the
  Black Hand Robe and the Black Robe (`robe-hands.txt`, "robe-inventory", "black-inventory")
  shows a whole body. The fists up are vanilla's hand-to-hand stance for the paperdoll; the
  missing shins are not understood. Needs his item name, whether every time, and the log.
  **2026-10-18 evening, the item named:** "The Deceiver's Finery", the Dark Brotherhood's
  reward of the Bad Medicine quest - DBUpperShirt01 to 30 (0003489F..000348A5, levelled),
  BMDT 0x0c (upper body and lower body in one), Clothes\UpperClass\02\M\Shirt.NIF and
  F\Shirt.NIF. Read with pyffi: the male shapes are "Arms" (the arm bones to the hands),
  "UpperBody:0" and "UpperBody:2" (the trunk, with the thighs, calves and feet skinned into
  these two), "UpperBody"; the female "Arms", "Upperbody:0/1/2" the same way. No shape
  named "Hand", so the suit-hand hide is not what takes the shins; what does is open.
  **In the headset (Nadi, 2026-10-18 evening):** the Finery on, "nur 10 Finger" - one hand
  a side, the suit-hand hide (BodyNodeHiddenOnArm) confirmed on this outfit; the shins not
  looked at.
  `finery-paperdoll.txt` ran the same evening on a woman and on a male Altmer (the tester's
  race and sex): OBVR hides none of the shirt's shapes - every one reads flags 000E in the
  body tree at every mark, the inventory open as well, only the hand slot's node is hidden -
  so the gap in his picture is not a node hidden by the body IK. The harness pictures cut
  the paperdoll at the hips, so whether the shins are drawn is still unseen here. Asked of
  him: the same inventory picture with the body switched off ([Body] Visible=0, the row
  "Your own body" under Body) - the shins back means the body code, still gone means the
  engine or the mesh - and his log with `[Debug] BodyTreeProbe=1`.
  **2026-10-23: the harness had reproduced the gap on 2026-10-18 after all, and narrowed it to the
  engine's paperdoll camera inside the 2D pass against OBVR's screen-size belief - the beta 6 report
  below, the Finery.**
- *the sun* (2026-10-18 evening: "daylight, especially the sun, is extremely bright ...
  looking directly at the sun is blinding"): new, unmeasured, nothing in OBVR touches the
  sun or the HDR; whether it is the launcher's HDR against Bloom, and whether 0.2.2 looked
  the same for him, is asked. Open.
  **2026-10-18 night:** solved on his side - "disable HDR or Bloom in options". Nothing of
  OBVR's; worth one line among the README's tips (small).
- *water reflections distorted* (the same message): known and open since the rendering
  checkpoint of 2026-09-20 (reflections missing and the body displaced in the right eye
  with live reflections on; docs/rendering-checkpoint-2026-09-20.md). Cost unestimated.
  **2026-10-18 night, his video (Reflections.mp4, 11 s, Lake Rumare from its shore towards
  the city):** one part of the water reflects the sky and the city, the rest is a flat teal,
  the two met by a straight seam that stands still in the world while the head turns, a
  dark or a bright streak fanning out along it. Read against the code: the stable capture
  (`[Render] WaterReflectionMode=2`, the default) renders the reflection once per stereo
  pair from a camera that faces the game's own heading - camera::GetHeadIndependentWaterCameraTransforms
  builds it on g_menuBaseRot, the rotation before the headset's - with the frustum three
  times the eye's across (about 76 degrees to each side) and 1.5 times up and down
  (render/WaterReflectionHook.cpp); each eye then samples that one picture through the
  capture's projective matrix (c13-c16). Water the eye sees past the capture's edge samples
  the edge column (the streak); past 90 degrees off the capture's axis the projection's w
  turns negative (the flat colour). In Full VR the heading does not turn with the head, so
  a look round at a lake brings the seam into the picture, and a steep look down at the
  near water runs out of the 1.5x rows the same way. **Reproduced 2026-10-19** in the lake
  under the Talos Bridge (`water-seam.txt`, `cow Tamriel 1 15`): the seam at yaw 225, the
  bridge tower's reflection as long streaks at 270 and 315; the control with
  WaterReflectionMode=0 (`water-seam-vanilla.txt`, the engine's own reflection from each
  eye's camera) shows none of it. Options: (A) the capture turned with the head's yaw each
  frame, its position left head-independent - the seam gone whichever way one looks; small
  to medium: one rotation in BuildHeadIndependentWaterCamera and its unit flows, a
  water-seam run; the risk is the engine's reset-on-move coming back with every head turn,
  which the head-independence was there to avoid. (B) WaterReflectionMode=0 as the
  default - no seam, each eye its own reflection, the engine's second reflection render per
  frame and its resets as the head moves; small, a default and the INI comment. (C) two
  captures, one per half space, blended at the seam; large. His quick way out, told him:
  `WaterReflectionMode=0` in OBVR.ini.
  **Built 2026-10-19, option A** (`[Render] WaterCaptureFollowsHead=1`, the default): the
  capture camera takes the head's rotation each frame and keeps the engine's pre-HMD
  position (render/WaterReprojection.h, BuildHeadIndependentWaterCamera; a unit flow each
  way). `water-seam.txt` headless, run 10:32: at yaw 225 the bridge and its arch reflected
  whole across the water, no seam, no flat side; at 270 and 315 the tower and the pier
  reflected as what they are, no streaks. Against the vanilla control the stable
  reflection is softer - the 3x/1.5x capture frustum spreads the reflection target over
  three times the width, which the head-facing capture no longer needs; narrowing it
  (small: two constants in render/WaterReflectionHook.cpp and a water-seam run) is the
  next step if the softness shows in the headset. **Headset 2026-10-19 evening (Nadi):
  "reflections sind nun fixed."** What he saw instead: the waves and the reflections
  on them flicker - a plugin of its own, docs/water-shimmer-plugin-spec.md. 0 restores
  the old behaviour for a comparison.
  **Beta 5, 2026-10-21 (the same tester): "the artifacts on the water are gone, but the
  reflections are now low-quality and jittery (quite seizure-inducing, especially when
  moving)", a 22 s video of the lake by the bridge's north shore.** Read off the video (a 30
  fps stream, the head turning): the far shore's reflection is coarse blocks whose edges
  move from frame to frame while the bridge pier stands; no isolated jump - the water band's
  frame-to-frame difference runs with the shore's. Read in the code: the capture still
  rendered with the fixed 3 x 1.5 frustum into the engine's own reflection target, a texel
  three eye pixels wide, and since the capture turns with the head it re-renders with the
  head's rotation every frame - the coarse grid laid over the reflected shoreline anew at
  every turn. The 3 x width was only ever needed while the capture faced the game's heading.
  **Built 2026-10-21:** the capture's frustum is the eyes' - the furthest either eye looks
  (HeadsetRenderer::GetHeadsetFrustum, which is the game camera's frustum in Full VR) times
  `[Render] WaterCaptureMargin` (1.1, 1 to 2, hot reloaded) - `render::WaterCaptureScalesFor`
  (WaterReprojection.h; its flows in water_reprojection_test: the margin alone when the
  eyes are the base, wider eyes scale the capture, narrower never narrow it, the fixed
  3 x 1.5 without the eyes or with a base that is no perspective, 16 as the ceiling). Logged
  once and on every change: "Water capture: the eyes look out to tangents ... so the
  capture is scaled ...". Harness, headless, the tester's place (`water-shore-tester.txt`:
  the lake under the bridge, `cow Tamriel 1 15`, then `player.setpos y 66400` - which left
  the player in the water by the north shore, not on it - the round in 30-degree steps),
  10:51 PASS: tangents 1.152 across and 1.165 up, the base the same, the capture 1.10 x
  1.10 - 2.7 times the texel density across against 3.0 and 1.36 up against 1.5; bridge,
  towers and shore reflected whole at every heading, no seam, no flat colour, reprojection
  3.5 %. `water-shore-sweep.txt` (a degree a picture across the bridge, 61 pictures, the
  weather forced clear) run with the DLL of before and with this one, 11:08 and 11:12: the
  far shore's reflection changes 7.7 (old) against 7.8 (new) a degree after the land is
  aligned and the open water 23 against 26 - the waves' own animation (uSurfaceFPS 12)
  swamps any texel step at 1.6 s a picture; the reflection's fine detail 12 % up across
  with the land 4 % up as the control. With the game's statics, trees, actors and misc
  reflected (Oblivion.ini's four flags, which the tester has on and this installation
  off; put back after the run) the tower's reflection shows in the water, 11:17 PASS, and
  is as smooth as before. So the harness proves the frustum, the seam's absence and a
  small gain in detail; it cannot show the tester's blocks (the monitor mirror is a 0.62
  downscale of the eye and the engine's wave offset blurs the reflection) - whether the
  jitter is gone is the headset's to say. Open. The waves' own flicker (the shimmer spec's
  H1 and H2) is untouched by this.
  **Accepted in the headset 2026-10-21** (Nadi: "wasser seems fine. abgenommen") at the default margin 1.1. What remains is the waves' own flicker and shimmer, which vanilla Oblivion has too (uSurfaceFPS, the per-pixel wave offset): not OBVR's capture, and to be solved later as its own plugin (docs/water-shimmer-plugin-spec.md), not now.
- *the torch's flame* (2026-10-18 night, his second video, 13 s): the flame over the held
  torch keeps one shape - neither the flipbook (Fire\FireTorchLarge.nif, which the engine
  hangs on the torch's FlameNode1: a NiFlipController over 20 textures a second on
  "FireTorchLarge:0") nor its Fire and Sparks particle systems move; the torch's own mesh
  (Lights\Torch02.NIF) carries only the static FlameCap. **Not reproduced after all:** the
  harness pictures of 2026-10-19 morning (`torch-flame.txt` and its three controls) showed one
  flame in every picture because the marks were 2.00 s apart and the flipbook loops in one
  second - the probe (`torch-flame-probe.txt`, Debug.FlameProbe) shows the engine's
  Fire\FireTorchSmall.nif on the torch, every controller active and started at the equip,
  the flip index following the running time (18 at every 2.00 s mark; 11, 19, 6, 14 at marks
  2.37 s apart). His video is from a 30 fps stream with head motion in every frame, and its
  flame region changes no more frame to frame than the ground does - so it says "static"
  without proving it. `torch-flame-fast.txt` (eight marks 0.31 s apart, 2026-10-19 10:14):
  the index 14, 0, 6, 12, 18, 5, 11, 17 and eight different flames in the eight pictures - the
  flipbook runs and is drawn here. So the harness does not reproduce his flame. Not OBVR's
  node updates either: NiNode's downward pass (0x0070A0D0, vtable 0x00A7E38C slot
  0x60) runs UpdatePropertiesAndControllers (0x0047C930) only when Update's second argument
  is set, and OBVR's kUpdateNodeTransforms passes 0 everywhere (objdump 2026-10-19; xOBSE
  names the argument updateProperties). Whether a fire of the world animates under OBVR is
  unanswered (`fire-world.txt` and `fire-placed.txt` had the fire out of the picture,
  `fire-placed2.txt` was stopped before its pictures). **Open on his side.** The probe is in
  (`[Debug] FlameProbe=1`, game/FlameProbe.h): at every hand script mark and, without the
  harness, every three seconds, the controllers under the first-person Torch and the body's
  with their raw words, and for the flipbook whether the texturing property holds the
  texture the index names. Asked of him: whether the flame animates without OBVR (and in
  0.2.2's flat mode), whether fires in the world animate with OBVR, which torch mod if any
  (his flame is the crisp large flame, not the engine's own FireTorchSmall on Torch02), and a
  minute with a torch and FlameProbe=1 in beta 5.
  **Reproduced by Nadi 2026-10-24 in the headset:** "konnte den bug eines testers
  reproduzieren: eine ausgerüstete torch in meiner linken hand hat keine sich natürlich
  bewegende flamme sondern einfach nur ein statisches bild einer flamme, wie vom tester
  beschrieben." So it is not his setup alone. The harness still says the flipbook runs and
  is drawn (`torch-flame-fast.txt`, also the left hand); what differs between the two is
  not known. Candidates, none checked: the real headset against the synthetic head (the
  frame rate, the stereo passes, what the harness pictures capture), the install's mods
  since 2026-10-23 (Ragdolls for Oblivion, MOO, Ascension, PiiiP), the torch itself (which
  one Nadi equipped, and whether its flame is FireTorchSmall or a mod's), the flipbook
  against the particle systems (a standing flipbook and moving particles, or both
  standing). Next: Nadi's OBVR.log from that run; a run of Nadi's with `[Debug]
  FlameProbe=1` and a torch held a minute (the probe's flip index over time in the
  headset); which torch it was; a world fire in the headset.
  **FIXED 2026-10-24 (root cause found in the harness, headset open).** The harness did
  reproduce it all along: the eight pictures of `torch-flame-fast.txt` on 2026-10-19 show
  one flame, the reading "eight different flames" was wrong; Stereo=none and aer show eight.
  The probe got "Flame times" lines around the dual frame's renders, a trap on the particle
  controllers' Update named the caller of the time-0 updates, and the cause is this:
  Gamebryo's NiBillboardNode keeps the time of its last downward update (0x007219C0, at
  +0xE0) and, when it is culled, runs its children again with that time and the controllers
  on (0x00721B70). OBVR's `game::PlaceFirstPersonArms` moves the first-person tree after the
  engine's update and calls the engine's `Update(0.0f, 0)` on "Player1stPerson" for the world
  transforms - only in the dual frame's late hand work, which is why mono and aer were
  fine. The flame's billboards took 0 as their time, so every culled frame updated the
  flipbook at time 0 (one frame) and the particle controllers at time 0 (their weighted time
  -890 and falling by the game time, about 13 a frame: no particle moved). Fix
  (game/BillboardTime.h, `[Render] KeepBillboardTime=1`): a detour on the billboard's
  downward pass keeps the controllers' time through a transforms-only update; the engine's
  own updates are as they were, and every billboard under OBVR's transform updates is
  covered, not only the torch. billboard_time_test; `torch-flame-fast.txt` PASS 15:52 with
  eight different flames and rejects on the two signatures, FAIL with the setting off.
  Headset: whether Nadi's flame now moves.
- **Headset, Nadi on Windows, 2026-10-24 evening:** the flame moves ("fackel: geht").
  **Fixed 2026-10-25:** a second fireball in the middle of the view that turned with the
  head ("sehe aber mittig im bild noch einen feuerball der whl zur fackel gehört ... dreht
  sich mit dem Kopf mit"). The harness pictures had it since KeepBillboardTime (72fb0b8),
  up and left of the held torch, none with the setting off. Cause, measured with
  torch-flame-ghost.txt: the torch's "FireParticles" and "Sparks" are world-space particle
  systems (NiParticleSystem+0xC0 = 1) - a particle is born at the emitter's world position
  and stays there. Their births (NiPSysEmitterCtlr::Update, 0x00750260) and their update
  (NiPSysUpdateCtlr::Update, 0x00753BE0) run in the engine's update of the first-person
  tree, before OBVR moves the arms to the controllers, so they were born where the game's
  own torch idle holds the torch (the emitter at 230.9 -1633.8 -129.3 before the pins,
  253.9 -1614.5 -159.5 after; the fire's particles round the first). Before 72fb0b8 their
  time ran backwards and none was born. Fix (game/ParticlesAfterPins.h, `[Render]
  FirstPersonParticlesAfterPins=1`): both controllers' vtable slots point at OBVR; while the
  hand pins run, an update of a particle system under the first-person tree is held back and
  run with its own time right after the pins (`RunDeferredParticleUpdates`), so the fire is
  born at the torch in the hand and trails as the engine meant it to; a frame without the
  pins disarms it. particles_after_pins_test (28 checks); torch-flame-ghost.txt PASS 10:01
  (the particles' sphere at 253.5 -1606.0 -159.0 round the emitter in the hand, no second
  fire in either eye), torch-flame-ghost-off.txt with the setting 0 shows the old birth
  (235.9 -1628.8 -128.0); torch-flame-fast.txt and cast-effect.txt PASS after (the casting
  hand's particles are held back the same way). **Accepted in the headset 2026-10-25**
  (Nadi, Windows: "torch fix auch").
- **A crash after torches dropped and stowed (Nadi, Windows, 2026-10-26) - cause found and
  fixed: OBVR's flames on a dropped torch's 3D already in the scene** (free-weapons-spec
  5.7). Nadi: "gab einen crash als ich eine fackel droppte und dann eine weitere ausrüstete
  und diese an der linken hüfte holstern wollte". CrashLogger
  (artifacts/nadi-win-live/20261026-125500): an access violation at 0x007659A9 in
  NiDX9Renderer's vtable slot 0x170 (0x00765990), a null read at renderer+0xC, the torch's
  "Sparks" particle system in edi. His log's last lines: a torch dropped, one taken by the
  quick key, stowed at the hip, taken again, the torch off the hand once more - not by the
  holster (that line's budget was not spent), likely a drop - and the crash within frames.
  - **Reproduced** [M, torch-drop-stow-cycle.txt 2026-10-26 14:27, his sequence ten times]:
    the same fault at 0x007659A9, Sparks in edi, at the third drop. The instrument
    (game/FlameStateLogic.h) read before it: in the first two drops the 3D "hangs under
    nothing yet" when OBVR put the flames on - four of the new shapes without a property
    state (NiGeometry +0xAC, read as NiPropertyState@@ where set), all six with one a frame
    later; in the third the 3D already "hangs under NiNode" - four shapes without, and the
    crash. OBVR's flames were put on in the frame the 3D was first seen, assumed to be
    before the engine hangs it into the cell; at times it already hung there.
  - **Fix:** the drop is made lit by the engine itself - the light's "off by default" bit
    off for the RemoveItem call, so the new reference is not "fire out" and the engine's
    set-up puts the flames on (TorchGroundLogic.h LightFlagsForLitDrop, EngineLightsDrop);
    OBVR adds only the light, and never puts flames on a 3D already in the scene
    (FlamesMayBePutOn). A first build kept OBVR's flames as well: two flames per torch in
    nine of ten drops (14:35). torch_ground_test 9 new flows, flame_state_test 14.
  - **Measured with it** [14:38]: torch-drop-stow-cycle.txt PASS - eight drops (two of the
    ten rounds' lets-go fell in the harness's timing and the torch went on to the hip), every
    one "fire out 0", one flame, all six shapes with their state, no crash; torch-drop-lit,
    torch-drop-relight, torch-drop-pickup, torch-relight-restart and torch-stow-cycle PASS.
  - **Also found on the way, fixed in 8f109ea:** the first-person particle updates held back
    for the pins kept pointers to a stowed torch's particle systems (torch-stow-cycle.txt:
    at each of six stows held only by the queue); the queue now holds references. Not the
    crash's cause - its vtable check most likely skipped the freed ones.

## Beta report of 2026-10-18 (mcgizmoo, Varjo Aero with Index controllers): the beta closes two seconds after the start with his mods

- **What he saw:** "a small window in the top left for 2 seconds then it closes"; the 0.2.2
  DLL from Nexus starts with the same mods; the beta starts with the game vanilla plus
  OBVR's requirements. He sent two CobbCrashLogger logs (with and without NorthernUI) and
  the two OBVR logs of beta 4.
- **Read 2026-10-19 (measured):** both crash logs are the same fault 5.5 s into the
  game - EXCEPTION_ACCESS_VIOLATION at Oblivion 0x005EAD78, `Actor::GetBaseAV`, called
  from `Player::GetActorValue_F` (0x0065E110+0x96), ecx the PlayerCharacter (00000014)
  with "BaseForm: NULL" and "Not Linked", no cell; the stack could not be walked. Both
  OBVR logs end in the intro videos ("Menu trace: cinema", "2 flat frames since the last
  camera pass") after "OBVR ready". The disassembly of GetBaseAV (objdump): it asks the
  reference for its base form (vtable +0x170), and with none it calls through a null
  pointer at 0x5EAD78 - the engine's getter has no guard. OBVR's StepExhaustion (the
  exhaustion instead of the collapse, 2026-10-13) read the player's fatigue through that
  getter at every Present, from the first flat frame on; 0.2.2 had no such read, which is
  why it starts for him.
- **Derived, not measured:** why only with his mods. The player object exists before its
  base form is linked (the player's NPC record comes with the master file), and OBVR's
  first Present frames fall into that window; with his plugin list the window is long
  enough, with a vanilla Data folder it closes before OBVR's first read. His logs show the
  object and the missing base form, not the loading order.
- **Fixed 2026-10-19:** no actor value is read or changed on an actor whose base form is
  not yet an object (game/ActorLink.h, `ActorValuesReadable`, its unit flows): the player's
  readers in game/PlayerTeleport.cpp (fatigue, paralysis, strength, encumbrance, the dodge
  cost, the jump height, the fatigue spend), the stagger's readers for the knock state
  step, the enemy health bars' and the melee hits' health reads. The exhaustion step then
  reads "unknown" until the player is linked, as it does without a player. Harness:
  `exhaustion.txt` headless (the readers at work in the world). The intro race itself the
  harness cannot stage - his next start is the proof.

## Nexus request of 2026-10-19 (imoody): the headset steering nothing - the view by mouse or stick, the picture fixed before the face (built 2026-10-20, harness PASS)

- **The ask:** he plays seated and wants the head out of the camera: the view by mouse-look
  or the gamepad's thumbsticks, the way VorpX's cinema mode and the Helix fixes play, so he
  can look at the floor for an item without bending the neck. He had tried the in-game row
  for it, which did nothing and switched itself back on. The reply on Nexus promised it for
  the next version.
- **What he had switched (read in core/Config.cpp):** the "Head steers the view" row was
  `[Look] BlockVerticalLook` - only the vertical look from the head instead of the mouse,
  never the heading - and with `AimAtSource=1` (the default) Config forced it back to 1 at
  the next reload ("overridden to 1 because AimAtSource=1 writes the pitch the headset
  already supplies", the rule of 2026-09-07). That is his "quickly re-enables the option".
  Nothing let the heading go to the mouse.
- **Built:** `[Head] HeadLook` (vr/HeadTracker.h `TrackerSettings::headLook`, default 1,
  hot reloaded). Off, `HeadTracker::Update` hands the camera the identity rotation and no
  offset whatever the pose; the raw pose is still read and kept, so switching back on
  starts from the head as it is, and every frame is still submitted against the real pose -
  the compositor shows the game's own camera where the face is, head-locked, a flat
  picture in 3D. Config: with HeadLook=0 the AimAtSource override is skipped and
  BlockVerticalLook is cleared, with the line "Config: Head.HeadLook=0 - the headset steers
  nothing, the view is the game's own camera under the mouse and the stick;
  Look.BlockVerticalLook is off with it" - the mouse and the stick are then the only look
  there is. Settings (ui/SettingsList.cpp): a new "Headset steers the view" row under
  Looking, and the old row renamed "Head steers the vertical look" with a hint saying when
  it is forced. A README bullet and table row, the OBVR.ini key with its comment.
- **Unit flows:** tests/HeadTrackerTest.cpp `TestHeadLookOffIsNeutral` (the Fixed and the
  Simulated source answer the identity with head look off, the Fixed angles are back
  through Configure); tests/ConfigTest.cpp `TestHeadLook` (default on; the AimAtSource
  override still on with HeadLook=1; HeadLook=0 clears the block against AimAtSource=1).
- **Harness (headless, 2026-10-20):** `headlook-off.txt` and the control `headlook-on.txt`:
  the seated mode (`[Hands] Enabled=0`), the synthetic head yawed 45 degrees each way and
  bowed 30, then the console standing in for the mouse (`player.setangle z 90`, `x 30`,
  `x 0`), the live INI with AimAtSource=1 and BlockVerticalLook=1. The eyes' heading and
  pitch of "Camera: at the mark":

  | mark | head look on: heading / pitch | head look off: heading / pitch |
  |---|---|---|
  | head-left (head yaw 45) | -45.0 / 0.0 | 0.0 / 0.0 |
  | head-right (head yaw -45) | 45.0 / 0.0 | 0.0 / 0.0 |
  | head-down (head pitch -30) | 0.0 / -30.0 | 0.0 / 0.0 |
  | turned-2 (setangle z 90) | 90.0 / 0.0 | 90.0 / 0.0 |
  | pitched-2 (setangle x 30) | 90.0 / 0.0 - the head's pitch wins | 90.0 / -30.0 |
  | straight (setangle x 0) | 90.0 / 0.0 | 90.0 / 0.0 |

  Off, the eyes stayed at one point through every head move (255.4 -1666.4 -140.4); on,
  they moved with the neck pivot. Both runs PASS; "Config: Head.HeadLook=0" stands in the
  off run's log.
- **Not measured:** how the head-locked picture feels (some find it sickening, he asked
  for it), and Full VR with the head off: the hands and the laser were not in the runs,
  so where the controllers land against a view that does not follow the head is open.
  The stick as the look is the engine's own gamepad look in the seated layout; the hands'
  stick turn in Full VR together with HeadLook=0 is unmeasured.

## The main menu's buttons measured, and the button that sticks (2026-10-21)

Nadi, 2026-10-20: "im hauptmenu die buttons sind ja nicht richtig und man trifft sie teilweise
nicht". The harness can now start on the main menu itself (`start main-menu` in a scenario,
the runner with `--save continue`; the laser's mark line logs after the mode's update, since the
main menu has no world camera), and three scenarios measured the engine's own buttons against
the beam - the first numbers of the main menu since 4.36 was built blind:

- **The map (`main-menu-laser.txt`, `main-menu-row.txt`):** the beam crosses the believed
  2568x1444 picture at about 27 pixels a degree of hand pitch or yaw. The six buttons are ONE
  row, 95 pixels tall (y 1095 to 1190, pitch 35.5 to 32.5 of the hand - three and a half
  degrees), and the engine's tiles lie exactly where the picture draws the words: Continue
  x 601-798, New 920-978, Load 1093-1204, Options 1312-1528, Credits 1582-1804, Exit
  1862-1981 and on, with gaps of 50 to 60 pixels between them where nothing is under the
  cursor (the mark line names the tile: main_continue, main_new, main_load, main_options,
  main_credits, main_exit). So the buttons are not misplaced - they are small: two degrees of
  pitch out of the row, or a wobble into a gap, and nothing is lit.
- **The click (`main-menu-click.txt`):** the trigger pulled on main_options sends the click
  ("Hands: click sent to the Main menu ... the tile under it main_options") and the Options
  menu opens ("Hands: menu Options (0x3F7)"). The click route works in the harness; Escape
  does not close the Options menu (its own Return button does).
- **Built, the button that sticks (`[Hands] LaserStickyPixels=60`, "Button sticks (pixels)"
  under Hands: laser; `vr::StickyCursor`, hand_input_test):** on a menu of buttons alone (the
  main menu, a message box - `MenuTakesTouchPress` false) the cursor keeps the last pixel
  that lay on a tile while the beam strays less than 60 pixels (about two degrees) from it,
  so the button stays lit and the click lands on it; a larger move takes the new pixel whole.
  The engine's tile search under the pixel placed last frame tells whether it lay on a tile
  (`HandModeFrame::cursorOnTile`). The row map with it on: the beam five pixels below the row
  still reads main_options, the gap between Load and New still reads main_load. The anchor is
  the pixel where the beam first lay on the tile and does not creep with it, so a beam that
  moves in 54-pixel jumps (the harness's two-degree steps) releases a jump early; a hand
  moves in small steps and keeps the anchor near.
- **Not measured:** how it feels in the headset. The rest of the analysis stands: the tile
  itself as the target (its bounds read from the engine, the click through its handler -
  medium) would make the stick exact instead of a radius round an anchor; the sticks as the
  way through the main menu (medium) are the fallback for a beam that fails.
- **Headset 2026-10-21 (Nadi): "hauptmenü neh nicht besser" - the stick is no improvement he can feel. And
  a new observation: "wenn man einen schritt geht in vr die buttons nicht mehr gehen" - after a physical
  step in the room the main menu's buttons stop taking the laser.** Read, not yet measured: the flat
  picture is submitted with the frozen anchor pose (`HeadsetRenderer`, `m_flatPose`: the levelled head
  pose of the moment it appeared, position included) and the compositor reprojects it from there; the
  laser's plane is ahead of the HEAD along the anchor's forward since 595159a (4.40, the same symptom
  on 2026-10-10 after a step), and `vr::FlatFollow` takes a fresh anchor once the head is more than
  0.5 m or 30 degrees away for a second, never while the beam is on the picture. What is not known: how
  the compositor places a picture drawn at `FlatDepthMetres` 2 m once the head has moved a metre from
  the pose it was submitted with - if it keeps the picture where it was in the room, the beam's drawn
  end and the pixel OBVR clicks part by the parallax of that step, and no stick radius helps. I could
  not verify this from the code. The harness never stepped the head on the main menu (595159a was built
  without a step scenario; `main-menu-click.txt` keeps the head where it started). Next, in this order:
  (1) `main-menu-step.txt`, the click scenario with `head pos` a metre forward and half a metre aside
  before the trigger (cheap) - a PASS proves OBVR's own arithmetic and leaves the compositor; (2) in the
  headset `[Render] FlatDepthMetres=0` (the picture at infinity, no parallax; takes effect when the eye
  copies are remade, so a restart) - buttons that keep working after a step name the depth as the
  cause; (3) the main menu on the menu overlay quad the in-game menus use (`MenuQuad`, the laser's quad
  path, whose quad is known in tracking space, so a step cannot part the beam from the pixel) instead of
  the eye pictures - medium to large: the flat frames come while no world camera runs (main menu,
  loading, films) and the frame would have to reach the overlay layer there; (4) the sticks as the way
  through the main menu (medium, section 3 of docs/main-menu-laser-analysis.md) as the fallback.
- **Built 2026-10-21 evening: the main menu on the overlay quad** (Nadi: "quad umbau - go"). A new
  delivery, `FrameDelivery::CinemaOverlay` (camera/FrameLogic.h): a menu the laser works (not the
  loading menu, not a running load - `MenuOnOverlayThisFrame`) with no world pair to hold and menus
  in the world (`[Render] Menus=world`, the live setting) - the main menu and what it opens. The eyes
  get the flat picture blacked out (`EyeMirror::BlackOut`, ColorFill after the copy, so the flat
  anchor and its follow stay as they were), the 2D layer leaves the frame for the overlay quad the
  in-game menus hang on (1.2 m ahead, 1.6 m wide, anchored in the room), and the laser meets that
  quad - a transform in tracking space that the compositor draws and the laser computes alike, so
  a step cannot part the beam's dot from the clicked pixel. The flat follow (vr/FlatFollow.h) takes
  the quad along with the flat anchor; the recenter key moves both. Unit flows (frame_logic_test):
  the overlay ask with every other input, a pair to hold wins, menus on the cinema screen by
  setting stay there, the loading menu keeps the screen, the redirect invariant over all sixteen
  input combinations with the ask on, the recenter plan. **Found on the way, fixed at its cause:**
  the main menu presents from inside its own 2D pass (logged: the redirect still on in the Present
  hook), so the monitor's copy of the layer, aiming at the back buffer, was handed the layer itself
  by the redirect's SetRenderTarget substitution - the monitor black. OBVR's own back-buffer draws
  now aim past the redirect (`render::OwnRenderTargets`, InterfaceRenderHook.h). Harness, headless,
  all PASS on the final build: `main-menu-step.txt` (Options lit at pitch 41; a step 0.3 m forward
  keeps Options, pixel 1420 to 1452; 0.17 m right lands on Credits at 1725 - the beam moves over the
  quad like a pointer, and the game's own highlight follows in the pictures; back on Options; 1 m
  away the quad is taken along after a second, "the flat picture taken along, and the menu's quad
  with it - 1.04 m", the same aim is Options again and the click opens it), `main-menu-layer.txt`
  (the captured layer at the mark carries the whole main menu, the monitor shows it),
  `main-menu-click.txt`, `main-menu-row.txt` (aims moved 6 degrees up for the quad: the row read
  tile by tile from Exit at yaw -24 to Continue at +28) and `main-menu-laser.txt` (expects the quad,
  rejects the flat picture), and `main-menu-slider.txt` (below). What the harness cannot show: the
  headset's picture of the quad - the overlay is the compositor's; the layer's content at the mark
  and the monitor are what was seen. **Seen, not changed (as before the quad):** the trigger's pull
  clicks Options, and its release a frame later is clicked into the Options menu that opened under
  it ("click sent to the none menu ... the tile under it """ in every main-menu click run, before
  and after) - harmless where the cursor rests on nothing, a stray click where it rests on a button.
- **Accepted in the headset 2026-10-22** (Nadi: "hauptmenü: geht jz wie erwartet"). **Open bug, same
  test:** "nur sehe ich hinter dem menü nochmal ein weiteres menü (das ist nicht schlimm kann aber vll
  weg)" - a second copy of the main menu shows behind the quad. Not looked at. What to read first:
  whether it is the flat picture in the eyes - `EyeMirror::BlackOut` runs on every CinemaOverlay frame
  after the copy, so frames delivered as plain Cinema in between (the menu trace's "cinema" against
  "cinema+overlay" lines while the main menu is up: a frame whose `MenuOnOverlayThisFrame` said no,
  a loading flag, the menu id unread for a frame) would put the flat menu back for as long as the eyes
  are held; or the compositor's own image of the last flat submit before the first overlay frame; or
  SteamVR's desktop or game-window view behind the overlay. The harness's "Menu trace" lines and a
  run with `Debug.CursorProbe` (the back buffer dumps) answer the first; a SteamVR mirror screenshot
  from Nadi the last two.
  **Read 2026-10-22, not found in OBVR's pictures.** Two instruments built: every OpenVR overlay OBVR
  shows is now logged when the set changes and at every harness mark ("Render: OpenVR overlays
  shown ..."; `OpenVRBackend::DescribeShownOverlays`), and `Debug.EyeDump` writes both eye pictures
  at the marks. `main-menu-eyes.txt` (the start guide over the main menu, as in Nadi's session, and
  the main menu behind it): one overlay shown, obvr.hud, and both eyes black at both marks. Nadi's
  session log of 2026-10-22 morning: every traced main-menu frame "cinema+overlay", no copy or
  black-out failure. So in the harness nothing of OBVR's shows a second menu; what is left is the
  real compositor - SteamVR showing the game's desktop window (the monitor copy of the menu) behind
  the scene, a theater or desktop view - which the headless harness has no SteamVR to show. Next:
  Nadi's next session logs the overlay set itself; one look in the headset says whether the second
  menu stays fixed in the room or follows the head and whether it is the size of the monitor window,
  and SteamVR's "Display VR View" window would show it on the desktop. Not fixed: no cause found
  in OBVR to fix.
  **Seen again 2026-10-27** (Nadi: "hauptmenü: zwei mal eins hinten groß, eins vorne ...
  Harness zum fixen"). Read again, same answer: Nadi's Windows log of the day traces every main-menu
  frame "cinema+overlay" (the 30 plain "cinema" frames are the intro's loading menu, before the main
  menu), the overlays shown at the main menu are the laser and obvr.hud, no black-out failure.
  `main-menu-double.txt` (2026-10-27 PASS): the captured layer at the bare main menu holds one menu,
  both eye pictures are black, one overlay (obvr.hud) - straight ahead and with the head turned 30
  degrees. Linux and Windows read the same OBVR.ini (a link). The "big one behind" would match the
  flat picture's size (2 m away, 66 % of the view) but OBVR's pictures do not carry it; SteamVR's
  theater (`autoShowGameTheater`) is already off in Windows' steamvr.vrsettings. Still open, no cause
  in OBVR found; what settles it is one look in the headset - does the back copy stay in the room or
  turn with the head - or SteamVR's "Display VR View" with the main menu up.
  **Found and fixed 2026-10-27** (Nadi in the headset: the back copy stays fixed in the room, the
  interactive one before it). It is the eyes' flat picture after all: `EyeMirror::BlackOut` filled
  the eyes with a whole-surface ColorFill, and DXVK defers that (`DxvkContext::clearRenderTarget` -
  "Unconditionally defer clears", `deferClear`) until the image is next used by DXVK; at the end of
  a command list it flushes deferred clears only for shared images (`prepareSharedImages`: "Only
  flush clears for shared images"), and `FlushRenderingCommands` is `Flush()` plus a CS-thread sync
  (dxvk master, src/dxvk/dxvk_context.cpp, src/d3d9/d3d9_interop.cpp, read 2026-10-27). The eye
  textures are not shared, so the compositor read them through the interop with the copied main
  menu still in them, the black still pending; the next frame's copy flushed it first and was then
  shown again. `Debug.EyeDump` reads back through Direct3D 9, which runs the pending clear first -
  why every harness dump was black. Now BlackOut blits a 16x16 black render target over the eyes
  (StretchRect, recorded in order, not deferred). Not provable in the harness (any read-back runs
  the clear); headset open. Same class, not changed: HudLayer's per-frame transparent ColorFill is
  deferred too - a frame whose 2D pass draws nothing into the layer would hand the overlay last
  frame's HUD.

## Fixed 2026-10-22: setting a hotkey lost the item when the hand moved sideways

Nadi in the headset (Index): "hotkey ring kann hier auch keine hinzufügen weil das markierte objekt
den focus verliert wenn ich mit trackpad halten nach rechts gehe logischerweise geht dann der pointer
mit und verliert das objekt". The cause: the ring's hold of the cursor (`v.holdsCursor`, 2026-10-15)
cleared the laser's cursor after the frame had already handed it to the game
(`game::SetMenuCursorWanted` runs earlier in the frame than the ring's step), so the direct placement
kept walking the cursor with the hand. Moving down to slot 5 only slid it a row; moving right took it
off the item, and with the menu under the cursor no longer the inventory the ring closed without a
hotkey. Fixed: the placement asks the ring's state first (`vr::QuickMenuHoldsCursor`: open to set a
hotkey, or the setting's key and click still running). quick_menu_test covers the state's flows;
`quick-menu-assign-right.txt` FAILED on the build before ("closed without a hotkey") and PASSES now
(the cursor held at 618,424 while the beam went to 1448,529; slot 3 the Elven Long Sword);
`quick-menu-assign.txt` PASSES with its slot now the item the laser was on at the press - its old
expectation, the Iron Longsword a row lower, was the bug.

## Open bug, 2026-10-22: an old save loads in third person

Nadi in the headset: "teilweise ich alte spielstände lade und ich nicht in 1st person lande sondern
3rd. (wenn dieser spielstand in 3rd p gespeichert war)". Not measured. What is known: since
`[Hands] ForceFirstPerson` was removed (2026-10-20, above) nothing of OBVR's puts the view back into
first person, and a save keeps the point of view it was made in - so a save made in third person
(before Full VR, in VR View, or by the POV key) loads in third person, where Full VR's hands are not
drawn. "Teilweise" is unexplained: whether every such save does it, or only some (the cell, a mod, the
moment of the load). What to read first: the third-person byte the mark line already reads ("Hands: at
the mark - ... third person") right after a load of a save made in third person, in a hand-script
scenario that saves in third person, loads it and marks.
Fix options, not built:
- **Once after a load** (best, small): with Full VR on, the first frame in the world after a load
  that finds third person switches to first person once through the engine's own ToggleCamera, and
  never again until the next load - so a mod's or the player's own third person later is left alone,
  which was the reason the every-frame force was removed. A pure decision (Full VR, loaded, third
  person, not yet done this load) with its unit flows, and a harness scenario: save in third person,
  load, expect first person and one switch.
- The removed force back (cheap, but it fought every third person somebody chose - rejected
  2026-10-20).
**Built 2026-10-23, the first option (`[Hands] FirstPersonAfterLoad`, default on; Settings "Hands:
menus", "First person after a load"):** camera/FrameLogic.h `StepFirstPersonAfterLoad` - a load is
seen through the loading thread or the Loading menu on top; the first frame in the world without a
menu reads the view, and third person there is switched once through the engine's own ToggleCamera
(0x0066C580 with 1), logged "Hands: the save was made in third person - put into first person once
after the load". Never again until the next load: a third person chosen later (the POV key, a mod's
scene) stays. Not while the engine's own third person plays (`EngineOwnsThirdPerson` is back as a
pure gate: the sit/mount bytes, the sit/sleep state, a knock - a save made seated or mid-mount waits
until it is over), not dead, not in VR View, not with the setting off; a new game's race menu is
kept out by the menu itself - its third person is switched as the menu opens and restored by the
menu, and the first frame without a menu is first person again. 36 unit flows (frame_logic_test, red
first). **Harness `load-third-person.txt`** (the POV key R by keybd_event - it gets through the
mode's own key writing, "third person 1" at the mark after it - a save and a load from the console):
13:51 FAIL on the first build, no switch; 13:55 with every input logged at the frame the view is
read: "third person 1, the engine's own 0, chargen 1" - the player's chargen byte at +0x6E5 (xOBSE's
isInCharGen, the console's SetInChargen) reads 1 on the harness save, a character long past the
character generation, and the gate on it swallowed the switch. The byte tells nothing about a new
game (a guess at why: the CharacterGen quest's `SetInChargen 0` sits at the tutorial's end, and a
character who left the sewers another way keeps the 1 for good - unverified); the gate is gone, the
byte logged for the record. **14:00 PASS** on the build 90f3a36c419528d8: the view read at frame 1753
after the console's load, "Camera: switched to first person (frame 1753)", the switch's line, and
"third person 0" at both marks after it.

### Open bug, 2026-10-28 night: Oblivion Combat Extender leaves the player in third person after its scene

Nadi: "obce hat nach seiner scene den player in 3rd person gelassen" - OBCE (Oblivion Combat
Extender) plays a scene of its own, and after it the view stayed in third person, where Full VR's
hands are not drawn. Not measured. The fix above switches back to first person only once after a
load, so a mod's own third person later is left alone on purpose - and that is exactly what stays
here. What to read first: which OBCE scene it was, and whether OBCE switches the camera itself and
does not switch back, or switches back in a way the engine does not take while OBVR holds the view
("Camera: switched to third person (frame n, sit/mount bytes ...)" in OBVR.log gives the frame;
the 2026-10-28 log has one at frame 73236). Fix options, not decided: after a third-person switch
that neither the player's POV key nor a ride/sit/knockdown caused, switch back to first person
once the scene ends (OBCE's scene state to be found); or a setting that keeps Full VR in first
person always. The plugin's name in Plugins.txt to be confirmed (it does not read "OBCE").

**Read 2026-10-29:** the plugin is `OblivionCombatExtender.esp` (v11, a renamed Lovers Death Denied;
the archive's ESP hashes the same as the installed one). Its scripts carry no camera command at all.
It makes the player essential (`SetEssential 00000007 1`, the INI's `setPlayerEssential 1`), catches
the death and throws the fatigue to -1000. OBVR.log.prev of 2026-10-28: "Camera: switched to third
person (frame 19102)", then "the death view is held still", the fatigue -999, the knock state 0 (Look
Exhaustion spares the collapse) - an essential player at no health reads as dead while unconscious,
the engine's death view goes to third person, and nothing switches back when they live again (first
person came back only at frame 22252, ~35 s later, from a switch not attributed). **Built
2026-10-29 (`[Hands] FirstPersonAfterKnockdown`, default on; Settings "Hands: menus", "First person
after a knockdown"):** camera/FrameLogic.h (since 2026-11-29 camera/ViewAfterKnockdown.h) `StepFirstPersonAfterKnockdown` - down is the knock state
above 0 or the player reading dead; begun in first person if standing in first person within 0.25 s
before (the engine's switch can land a frame before the player reads dead); once up and alive, the
engine gets 1 s to switch back itself, then one ToggleCamera(1), logged "Hands: up after the knockdown
and still in third person"; waits behind menus and the engine's own furniture/mount third person; a
knockdown begun in third person is left. Unit flows in frame_logic_test (red first). **Harness
`obce-knockout.txt` (OBCE active, `player.kill`, W to get up) 08:54 PASS** with `-Direct -Save
OBVRHarness` (plain runs before it stopped short of the world: the start guide, fixed in 3aab62b, then
Continue taking a save of another load order): "switched to third person (frame 1416)", "the death
view is held still", "knocked down (knock state 4) - begun in first person"; at the mark up-2 the
knock state 0 and still third person - the engine does not switch back, the cause reproduced; at
frame 3245 "up after the knockdown and still in third person 1.0 s on - put into first person"; first
person at up-6 and up-10. **Harness `real-death.txt` 09:01 PASS** (the player not essential, OBCE's
death replacer off, `player.kill`): the death view at frame 1417, "knocked down (knock state 0)" as
the player reads dead, third person at all three marks over 13 s, no switch back - a real death stays
down until the next load. The load after a death is not run in the harness.
OBCE's own god mode check (it turned the mod off and showed message boxes under `tgm`, which the
harness scenarios use) is patched out of the installed ESP: `GetGodMode == 1` and the `doOnce == 1`
after it read `== 2` in the compiled script and the source, four bytes, the original in
`D:\Modding\_mod-backup-2026-10-29-obce`.

**2026-11-28 - settings row "Back to first person" (Start & help, Full VR's menu only; Nadi: for
when a mod or the game leaves him in third person):** an action row (`SettingAction::BackToFirstPerson`),
help "Stuck looking at yourself from outside? This puts you back behind your own eyes". Decision in
camera/hands/ViewBack.h `DecideViewBack` (unit flows in tests/ViewBackTest.cpp, 24 checks, red first -
the header absent, the build failed - then green): no world -> "Start or load a game first."; dead
-> refused, the death view stays until a load; already first person -> "You're already looking through
your own eyes."; the engine's own third person (`EngineOwnsThirdPerson`: sit/mount animation bytes,
sit/sleep state, knock state 1 to 6) -> refused, "Try again once you're up" - the engine switches
back from those by itself (measured 2026-10-20) and a forced switch mid-animation would fight its
state; everything else, riding after the mount's animation included, switches through the same
`ToggleCamera(1)` as the after-load and after-knockdown switches (ViewAfterLoad.cpp). A refusal shows
in the help line and the menu stays open; an allowed press closes the menu and the switch runs on the
first frame without a menu (not run under a menu, as the after-load switch is not), decided again
there with the state as it then stands. Logged: "Native settings: Back to first person pressed - ..." and
"Hands: Back to first person - put into first person / not switched, <reason>" with the three state
bytes. Not in VR View's menu: the hand step that runs the switch is Full VR's, and third person is the
game's own choice there. **Untested:** the game, a headset or a harness run - no run was made; the
ToggleCamera call under a riding player; a mod that holds third person every frame (it would switch
back); the chargen byte is no input (it reads 1 on a character past the chargen).

**2026-11-29 - up after a knockdown into a conversation, third person given back at its close.** Nadi,
late run of 2026-11-28: "LoversDeathDenied hat meinen char aufstehen lassen aber er blieb in 3rd
person" - three times, each fixed with the row above. Read in that run's OBVR.log (2026-11-28 23:07):
the fall at frame 26555 ("switched to third person", line 14593), "knocked down (knock state 3) -
begun in first person" 26557 (14604), the death view held; then the attacker (814F4798, the one in
the fight) speaks to the player as they get up - "Dialogue focus", "switched to first person" 28194
(15272), "Menu pause: behind menu Dialog" - and the knockdown step read "up after the knockdown - left
as it is, the view first person" at 28196 (15280) under that menu; the menu closed at 29408 with
"switched to third person" (15605) in the same frame, and nothing held it (the row's line at 15938:
sit/mount 0000, sit/sleep 0, knock 0, dead 0). The same at 30442/32220/33256 and 34330/35995/36725.
Who switched (read in the decompiled EXE): the conversation gives back the view it began in - the
Dialog menu's opening `0x0059ED30` keeps the player's +0x588 in the menu's +0x7C before
SetDialogCamera `0x0066C6F0` turns to first person (`ToggleCamera(1)`), its destructor `0x0059E580`
calls `ToggleCamera(+0x7C == 0)`; OBVR's own dialogue shim (game/DialogZoom.cpp) undoes its flip the
same way. The conversation began in the knockdown's third person, so its close restored it. Why OBVR
missed it: the step ended the knockdown on the first frame up in first person, before it looked at the
menu - it took the conversation's first person for the get-up. Which mod started the conversation is
not established (OblivionCombatExtender.esp, the renamed Lovers Death Denied, has no camera command;
the speaker was the fighter). **Built:** the knockdown step moved to camera/ViewAfterKnockdown.h; first
person under a menu or in a conversation's approach (SetDialogCamera called, its menu not up yet) is
that menu's, and the knockdown waits for its close; the first frame without it that finds third person
and nothing of the engine's holding it (sit/mount bytes, sit/sleep state - the knock state read 0 all
through) switches on that frame through the same `ToggleCamera(1)`, without the 1 s grace (the get-up
ended before; the grace would show the restored third person for that second). A close into the
engine's own third person (a seat, a mount) drops that and falls back to the grace. Not widened to
"any third person nothing holds": Lovers with PK's scene scripts switch to third person once
(`if IsThirdPerson == 0` / `ToggleFirstPerson 0`, read in the installed ESP's script text) and expect
it to stay - a general rule would turn their scenes back to first person. The player's own choice:
a knockdown begun in third person is left (as before), and pressing the switch-view control (OBVR's
bound TogglePov) during the knockdown or its wait makes the view theirs - the step lets go. One switch
per knockdown: if third person comes back within the same 1 s after it with no menu, nothing of the
engine's and no press of the player's, it is logged once ("something holds it on purpose, not fought")
and left to the Back to first person row. Unit flows in tests/ViewAfterKnockdownTest.cpp (the logged
sequence frame by frame red first - 1 of 7 checks failed on the old step - then 50 checks green, beside
frame_logic_test's knockdown flows unchanged). Logged: "up after the knockdown into a menu, the view
first person - that is the menu's own; waited for its close", "up after the knockdown, the menu closed
and gave back third person - put into first person on that frame", "knockdown - the player pressed
switch view", "after the knockdown's switch back the view went to third person again". **Untested:**
no game, headset or harness run; whether the frame the menu closes is drawn before the switch (the
switch runs in the hand step of that frame, after the menu's close - one frame of third person would
show if the engine drew it first); the physical keyboard R and the mouse wheel's zoom into third person
are not seen as the player's (only the bound control is).

## Beta report of 2026-10-22 (artemis, beta 6; read 2026-10-23)

Discord, 21:39: seven points, two clips (the torch, the horse) and three pictures (the Body
page, the inventory's paperdoll, the sticky hand); Nadi answered his question about grabbing
people the next morning. Read 2026-10-23 off the channel, nothing measured yet.

The report: "1) Horses. Riding is now possible, which is a huge step forward! However ...
whenever a horse starts moving uphill or downhill (tilting its body relative to the horizon),
the camera gets 'thrown' out of the saddle. Once the horse returns to level ground, the camera
snaps back into the saddle. 2) Torches. Still not working. And no, I'm not using any third-party
plugins - just the official version of Oblivion with all its official expansions. 3) Feeding as
a vampire. In third-person view, everything looks perfectly fine - no complaints there! 4) The
'magical' disappearing outfit - I've tried toggling the body display on and off (I've gone
through every single setting in that section), but it makes no difference. 5) Main Menu. The
pointer accuracy has improved; however, when trying to load a save file in-game, the issue with
hitting the button remains (it's not critical, but it's worth fixing). 6) Bows. Bows work great,
but there's one catch: the zones behind the shoulders (where I reach to grab the bow and arrows)
seem too small. I often have to try 5-6 times before I hit the right spot. This might be due to
an issue with height calibration or the character's actual height. 7) 'Sticky' hands. If you
approach a character and touch their body, your hand sometimes (actually, quite often) gets
'stuck' to them. When you try to move away, your arm stretches out like a piece of spaghetti!"
And: "Does the 'grab' button work the same way it does for objects? And if it does, do the
weight of the character being lifted and my own strength affect the action?"

- *the horse on a slope* (his clip: the eyes drop to the horse's shoulder, the mane before
  them, the road close): **the riding base's frame, derived, not yet measured.** Read:
  camera/RidingBase.h takes the engine's camera offset from the horse's place in a frame made
  of the reference's rotZ alone (`RidingOffsetInHorseFrame`: along the heading, to the right,
  up along the world's z; `game::ReadActorPlacement` reads rotZ and the position, nothing of a
  tilt) and settles it with the 2-second lag. The gallop up the priory's hill (2026-10-20,
  above) had the engine's camera up to 35 units further behind the horse's place the steeper
  the climb - what a saddle 170 units up on a body pitched some 12 degrees gives (170 sin 12 is
  35) - so the horse's body does pitch with the ground, and in a yaw-only frame the saddle
  moves. Derived: at the start of a climb the camera's offset shifts tens of units within a
  second, the settled offset follows over two or more, and the eyes stay where the level saddle
  was - ahead of it and into the neck going up, behind it when the ground levels again, 70 % of
  the shift at HorseBob 0.3, for a few seconds each time; the flat priory of the headset
  acceptance never showed it. Not verified: that the tilt sits on the horse's scene node
  (`worldTransform.rot`; the riding trace reads the node's position only) and not on a bone
  below it. Next, in this order: (1) the riding trace extended by the node's pitch and roll and
  the camera's offset in the node's full frame, one run of horse-ride-gallop.txt (cheap;
  SteamVR) - a full-frame offset that holds within a few units through the climb while the
  yaw-frame offset drifts 35 proves the cause; (2) the fix: RidingBase takes the horse's
  rotation, the offset in its full frame, so a tilt no longer reads as a bob (small to medium:
  the arithmetic and RidingBaseTest's flows are small - a pitched horse keeps its offset, a
  changing pitch keeps the base in the saddle; the risk is the node's tilt reading, and the
  feel if the node rocks with each stride, which (1) shows too - the camera's height bobbed 4
  units at a walk, so a stride's pitch is small or none; harness: horse-ride-gallop.txt
  expecting the base within a few units of the engine's camera through the climb).
  **Measured and built 2026-10-23** (the horse section above, "The tilt on a slope"): the
  node pitches with the ground, up to 18.3 degrees on the priory's hill, the reference's rotX
  and rotY stay 0, the Bip01 bone stays level; in the yaw-only frame the camera read up to 59
  units behind the horse's place (the correlation with the pitch -0.88), in the node's full
  frame -12.6 to -2.6, as on the flat (0.01). RidingBase takes the node's rotation now: the
  eyes off the saddle on the climb 2.8 to 6.1 units (mean 4.7, the bob's own share) against
  1.6 to 18.1 (mean 9.4) before. Headset open.
  **Sideways, found and fixed 2026-12-06** (Nadi in the headset, 2026-12-05: "ich rutsche mit
  dem player body nach rechts vom pferd und schwebe dann in der luft"; likely the beta 8
  tester's "camera shifts sideways during ascents or descents" too): the walk to the horse
  turns the body by the head ("Walk: the body turns", -34.7 degrees in his log) and that held
  turn, `g_aimBodyOffset`, was given to the aim arc (FrameLogic.h `AimArcCorrection`) every
  mounted frame, which swung the eye about the horse's place - though the mounted eye is
  Camera01 under the horse's ActorParent and was never swung by it. Small on the flat, 20 to
  30 units on a climb where the saddle sits far behind that place. Now a rider's first-person
  share of the arc is 0 (`RiddenAimArcShare`, camera/RidingBase.h); the view's rotation keeps
  its share, so the horse still faces where the player looks in the room. The scenarios had
  never walked before a mount; `horse-ride-drift.txt` does (head turned 45 degrees). Windows,
  2026-12-06, the final eye right of the horse's centreline on the priory's climbs: before
  (20261206-091047) median 37.1 units, up to 51.7 (74 cm); after (-091350) median 2.5, up to
  4.0 (6 cm); level 5.3 and 5.9 both, Camera01's own 4 units. His ride: 19.1, up to 30.2.
- *the torch*: no new data - he has no plugins; a mesh or texture replacer is not a plugin and
  is not asked yet. The asks stand: a minute with a torch and `[Debug] FlameProbe=1` (in beta
  6), his OBVR.log, whether the flame is frozen or the torch gives no light at all, whether
  fires in the world animate, and the flat game without OBVR. **Cause found and fixed
  2026-10-24** (the torch entry above: NiBillboardNode's kept time, `KeepBillboardTime`);
  the asks are answered unless his flame still stands in the next beta.
- *the feed*: fine in third person, as built 2026-10-20.
- *the Finery*: his two pictures - the Body page with every row off (Your own body, Follows
  you, Arms reach your hands, Turns with your head, Knees bend all off), and the inventory's
  paperdoll in the Finery with nothing under the hem: no shins and, unlike his first picture,
  no feet either. So the gap is not the body IK's hides (the tree probe, above) and not the
  Body switch. Left: the engine or the mesh on his install, or OBVR's drawing of the
  paperdoll's skinned shapes - which the harness has never looked at: its pictures cut the
  paperdoll at the hips. Next (cheap, SteamVR): finery-paperdoll.txt with the paperdoll's legs
  in the picture on the male Altmer save, and the same with Stereo=none and the body rows off
  as the control; legs there means his install (asked of him: a mesh or texture replacer, a
  body replacer first, and the flat game's inventory), legs gone means OBVR's rendering, to
  bisect (medium). His pending ask: the log with `[Debug] BodyTreeProbe=1` after the inventory
  opened.
  **Measured 2026-10-23, the cause narrowed, not fixed.** The harness had it since 2026-10-18:
  the 21:04 picture of `finery-paperdoll.txt` (the male Altmer) shows the paperdoll's robe
  ending at the hips with nothing beneath - no skirt, no legs, no feet - and was read then as the
  picture cutting it off. The 2026-10-23 runs: the woman of the harness save the same; with the
  head pitched 15 and 25 degrees down the figure stays where it is in the picture and the cut
  stays at 57 % of the height; `finery-paperdoll-plain.txt` (the body off, the IK off,
  `Render.Stereo=none`) the same cut - so neither the body code nor the dual pass, and not the
  tester's install. The cut sits at 1444 of 2568 rows: the believed 2D rectangle's bottom edge
  in the frame-sized layer. The probe (`Hud model draw`, InterfaceRenderHook) shows the
  paperdoll drawn INSIDE the engine's 2D pass, four indexed draws with a vertex shader (109, 24,
  670 and 106 primitives), the viewport the believed 2568x1444 at 0,0 itself, the projection
  45.7 by 26.6 degrees at the believed 16:9 (x 2.378, y 4.229 - a camera of its own, narrower
  than the world's 75) - and the fixed function's world and view at the draw are stale (the
  view the y-z swap without a translation, the world -253 1666 140: not the figure), so the
  figure's own camera lives in the shader's constants. The figure is framed about 1.6 times
  too tall for the rows and centred too low (the head at a fifth of the believed rows, the belt
  at their bottom): the engine's paperdoll camera stands too near or too high for the belief.
  A viewport of another shape is no fix: the largest believed square (1444 at 562,0; tried and
  taken out again 2026-10-23 11:30, its six unit flows with it) only narrowed the figure, the
  cut unchanged - the rows were never the problem, the camera is. Guess, not read: the engine
  places that camera from one screen height (the device's 2568, the camera distance or height)
  and builds its projection from the other (the believed 1444 rows' aspect) - OBVR's belief
  split, which nothing else of the 2D needs. Next (medium): the camera from the vertex
  shader's constants at the four draws (GetVertexShaderConstantF, c0 to c7), or the engine's
  paperdoll camera setup in the EXE (the function writing the 45.7-degree projection), then
  the camera corrected for the belief at those draws. Nothing more to ask of the tester.
  **Read in the EXE and fixed 2026-10-23 (Nadi: "go finery"; render/MenuModelFit.h, `[Render]
  MenuModelFit`).** The way in, with Ghidra over REA: the INI names `fMenuPlayerLight...:Interface`
  are strings in the EXE; the setting that carries one is referenced from the code that reads
  its value, 0x57E663 inside FUN_0057E510; that function is a method of the interface manager
  (its caller 0x578CD0 fetches the manager with 0x582160 and jumps in) and builds the manager's
  own scene: a root at +4, a shadow scene node at +0x64 (0x130 bytes, "shadow scene node"), the
  light "PlayerSceneLight" at +0x18 coloured by those settings, and at +0x60 an NiNode (0xDC
  bytes, the NiNode vtable 0x00A7E38C) the player's model "PlayerInventoryPC" is hung on at no
  offset. The scene's camera is at its origin looking along +y (the view matrix the y-z swap
  alone); the probe read the holder at 33.3 right, 168.0 ahead and 98.8 below the axis, turned
  to face the camera, and the vertex shader's c0 to c3 as the world-view-projection (c1.z the y
  scale 4.229: 13.3 degrees up and down). The feet at the root, 99 below the axis at 168 ahead,
  are 30.5 degrees below it; the view ends 40 below the axis, 40 above the feet is the hips.
  Why the engine stands it there is not read; the view and the figure are, and that is the
  fix: before each frame-layer pass (`FitMenuModelHolder`, InterfaceRenderHook) the holder is
  moved so the model's world bound - the sphere round everything on it, the drawn weapon
  included - sits centred on the axis at the distance its radius times 1.05 over the
  half-angle's tangent wants, the engine's own angle to the side kept, the engine's place
  remembered from before the first move; not while the chargen's face view (0x40C) is up, not
  without a model on the holder, not before a model draw has given the y scale. Measured on the
  way: the head bone with a head on top (119) placed the figure with no margin (the sword's tip
  and the feet past it, 144 tall - 12:31, 12:34); the bound (-26 to 160 over the root, radius
  93) placed it whole with room (12:37) and 1.05 fills the rows. menu_model_fit_test, 18 flows,
  red first (no header). `finery-paperdoll.txt` expects "Hud model: the paperdoll's holder
  moved"; the pictures at finery-inventory and -15 show the whole figure, head, hem and bare
  feet, at the right of the menu where it stood. Headset open. Not covered: the chargen's face,
  which has its own framing problem (open before), and any other menu that hangs a model on the
  holder - the fit takes them all but the chargen.
- *the load menu*: the in-game Load menu (0x40E) takes the touch press (`MenuTakesTouchPress`,
  vr::StepLaserPress): the click comes on the trigger's release and only when the beam moved
  less than `kLaserDragStart`, 2 % of the layer's height - 29 pixels of 1444, about 1.1 degrees
  of the hand at 27 pixels a degree - between pull and release; more, up or down, is a scroll
  of the list and no click. The main menu's stick (LaserStickyPixels) is for button menus
  alone; the pause menu (0x3F5) is one, the Load menu is not. Guess: a trigger pulled and let
  go moves a Quest controller more than a degree, and the click becomes a scroll. Not measured;
  which button he means - the pause menu's Load, a save in the list, the Load menu's own
  button - is not said. Next: a harness scenario `load-menu-click.txt` (the pause menu, Load,
  a save aimed, pull and release still, then with a 1.5-degree wobble between pull and release;
  expect the load's confirmation on the first and the miss on the second - cheap, SteamVR).
  Fix options: (a) a click is the same tile at the pull and at the release, however far the
  beam wobbled, when the release comes within a short hold (best, small: what a finger on a
  touch screen does; hand_input_test flows; the drag stays for a release on another tile or a
  long hold); (b) the sticky cursor on list menus' buttons too (small; risk: a drag that cannot
  start); (c) a larger kLaserDragStart (cheap; the scroll starts later everywhere).
  **Measured 2026-10-23** (`load-menu-map.txt`, `load-menu-click.txt`): the pause menu's buttons
  on the quad at yaw 5 - Return at pitch 64, Save 61, Load 55 to 58, Options 52, Quit 49, about
  24.5 pixels a degree, three degrees a button - and the trigger on Load opens the Load menu
  (its pull's release a frame later clicks into the Load menu on nothing, the main menu's stray
  click, harmless there). The Load menu's saves are tiles with an EMPTY name on the left (yaw
  +12, x 1121, from pitch 44 down); the first aimed at pitch 48 and clicked with the hand held
  still opens the game's confirmation box ("Hands: menu Message (0x3E9)") - so the load click
  itself works, and what is left for the tester's misses is the hand's movement between the
  pull and the release, or the beam between the list's rows. **`load-menu-click-wobble.txt`
  (11:43): the same pull on the same save with 1.5 degrees of pitch between pull and release
  sends no click at all - the touch press takes the move for a drag of the list - so a Quest
  trigger that moves the hand over 1.2 degrees while it is pulled and let go loses the load.
  Reproduced; not fixed.** The fix is a design choice, Nadi's: (a) the release on the tile the
  pull began on counts as the click, however far the beam wobbled, when it comes within a short
  hold (small; the tile by identity - the engine's tile pointer under the cursor - since the
  entries have no name; a drag still starts on a release elsewhere or a long hold); (b) the drag
  start raised from 2 % to 4 % of the layer's height, 2.4 degrees (cheap; every list's scroll
  then wants a bigger move); (c) a time rule - a release within a quarter second is a click
  whatever the move (cheap; a quick flick-scroll is lost). Best (a): it fixes the click without
  touching the scroll's feel, and the tile pointer is what the engine's own hit test answers
  already (`cursorOnTile`). **Nadi chose (b), built 2026-10-23 12:12:** `kLaserDragStart` 0.04
  (58 pixels of 1444, 2.4 degrees of the hand on the quad; the notch stays 4 %). hand_mode_test:
  "twenty pixels down while pressed: a wobble, no drag, no notch" and "let go: the click, at the
  pixel the trigger was pulled on" - the second red on the 2 % build, green on the 4 %; the
  slider's thirty-pixel drag, the scroll bar's hold and the hundred-pixel list drag unchanged.
  `load-menu-click-wobble.txt` FAIL 11:43 on 2 % (no click sent, no box), PASS 12:17 on 4 % (the
  click sent, "menu Message (0x3E9)"). What it costs: every list wants 2.4 degrees of pull before
  it scrolls. Headset open.
- *the shoulder places*: read: the bow's place is a sphere of `HolsterBowRadius` 0.18 m at 0.18
  m left, 0.12 m behind and 0.15 m below the eyes, the quiver's `QuiverRadius` 0.20 m at 0.15 m
  right, 0.12 m behind, 0.10 m below, both scaled by the T-pose's `placeScale` (his eye height
  over 1.6 m, clamped 0.8 to 1.25 - the character's height plays no part, his own does), the
  radii unscaled; a grip closed outside every place logs "Holster: the other hand's grip closed
  at ... from the head - not at ..." with the distance to each place, and the T-pose logs "Body
  measure: eyes N m over the floor, hands N m apart - the places scaled N". Guess: a Quest 3
  tracks its controllers with the headset's cameras, and 12 cm behind the eyes at the ear a
  controller is at or past their edge, carried by its IMU for the moment - a position some
  centimetres off, or standing - so the sphere is missed where an Index with its base stations
  is not. His OBVR.log decides: misses of 25 cm and more are the tracking, misses just past the
  radius the size. Relief now, his INI: `HolsterBowForward=-0.05`, `QuiverForward=-0.05` (the
  places beside the head, in the cameras' view), `HolsterBowRadius=0.25`, `QuiverRadius=0.25`
  ("Quiver size" under Hands: bow is the one Settings row; the places have none). Fix options
  once the log is read: (a) the shoulder places as a half-space - behind the eyes' plane, above
  the shoulder line, on the place's side - instead of a sphere (small: holster_test flows, the
  holster scenarios plus a reach a hand off the sphere; risk: a grip closed at the headset's
  strap draws the bow); (b) the defaults moved forward and widened (cheap; a feel question for
  Index players too).
- *the sticky hands* (his picture: a guard idle, the sleeve across the picture to the hand at
  his belt): **the hold at people for good, read.** The hands' contact step (CameraHook,
  `StepBladeContact` with `BladeContactSettingsFor(..., config.hands.bodyLetGoMetres)`) holds
  a hand at a person for good by default - `[Hands] BodyLetGoMetres` 0 (Nadi, 2026-10-15: "bau
  die eigene grenze für personen, default 0 wie B&S block"; weapon-collision-spec 17.3): each
  frame the hand's shape is swept from where it was drawn last frame to where the controller
  is; a person in the way holds it at their surface and it slides along them; it comes free only
  when that sweep no longer meets them. The release never asks where the controller is, only
  whether the line from the held hand to it crosses the body. So a player who, after touching
  someone, walks or turns away with the stick instead of drawing the hand straight back carries
  the controller round them: the line still crosses them, the hand slides along their surface
  and stays, and the body IK draws the arm from the player to the held hand - the spaghetti. A
  slow rest holds the same way ("resting slowly for good", the unit flow). Relief now:
  `BodyLetGoMetres=0.3` ("Lets go at people (m)" under Hands) - past 30 cm the hand goes into
  them, which frees a walk away too. Fix options: (A) the hand's hold ends when the controller
  itself is outside the person - within none of their capsules plus the margin
  (`CapsuleDepthAt`) - so a body stops a hand only while the controller is inside it, which is
  the rule the design meant and what Blade & Sorcery's hand does when forced through; the blade
  keeps its hold for good (best, small: blade_contact_test flows - a controller outside on the
  far side frees, inside holds, the slide unchanged, the blade as before; a harness scenario
  from fist-held.txt with the stick walked away after the touch, expecting the let-go line and
  the hand within a few units of the controller); (B) the hold ends on the player's own
  movement - the tracking origin moved or turned past a threshold since the hold began (small;
  keeps the hold for good while standing, but a threshold to tune); (C) a cap for hands alone,
  `HandLetGoMetres` 0.3, the blade's 0 kept (cheap; a deep press pops the hand through, and a
  walk away frees only past 30 cm). **Built 2026-10-23, option A** (weapon-collision-spec
  section 20): `hand-held-walk.txt` FAIL on the build before (the hand held through the walk,
  the gap to the controller 9.7 to 44.3 units until the pass ledger took him), PASS after
  ("came free of ... the controller outside them, 16.5 units from where it was held"); 16 unit
  flows. Headset open.
- *his question, grabbing people* (Nadi's answers of 08:28 and 09:00 stand: in combat, the off
  hand, anywhere on the body, B&S-like; outside combat the slap, the punch, the push, the hard
  push to the floor, the middle finger). What they left out, read off game/GrappleLogic.h and
  4.34: the grip is the same button as for objects but the off hand's alone (the left for a
  right-hander), on someone fighting the player (alive, in combat; the grip on anyone else is
  refused by design, kept for leading by the hand), the off hand free - no handle, no shield -
  with or without a weapon drawn; the Strength against the part's Havok mass decides lifting or
  dragging (`GrabWeight`: a Strength-25 character drags a human ragdoll and lifts no more than
  75 of its 530), the throw takes the hand's speed times `GrabThrowStrength`, they break free
  after `GrabHoldSeconds` 4.

## Fixed 2026-10-25: the inventory's figure blown up until nothing was seen

Nadi on Windows, 2026-10-24 evening: "Der Inventar body ist irgendwann bugged out worden";
2026-10-25: "war dann extrem vergrößert sodass man gar nichts mehr sah". The log
(`artifacts/scratch/OBVR-win-20261024-2229.log`) has six "Hud model: the paperdoll's holder
moved" lines, all from the first inventory and all right (13.3 degrees, 339 ahead), and nothing
after them: the fit logged its first six moves only [R].

**Cause, measured.** The fit (MenuModelFit, above) took the view's y scale from c1.z of every
vertex-shader draw in the 2D pass, the last one before the next pass winning. c1.z is the y
scale only for a piece whose own z axis stands up - the body. A rigid piece turned in the
scene gives the scale times the cosine of its tilt: `paperdoll-size.txt` (new, 2026-10-25 20:07,
the Iron Longsword sheathed) read 4.229 from the body and 0.075 and 0.027 from two pieces of
the sword in the same frame [M]. In that run the body was drawn last every frame, so the figure
stood right. In a frame where such a piece is drawn last, the fit takes 0.027 and stands the
figure 2.6 units from the camera instead of 405 [D, from the fit's formula]: the camera inside
the figure, nothing to see. Which piece came last in Nadi's game is not known; the draw order
is the engine's, and the run did not hit it.

**Fix.** The y scale is the length of the y row over the length of the w row
(`render::MenuViewYScaleFromRows`): both turn and scale with the piece, so the ratio is the same
for every piece - 4.229 from all three measured draws. Only rows that read as a perspective's
world-view-projection are taken (the depth row along the view's direction, the x and y rows
square to it and to each other); the draws of another layout in the Windows log (the projection
in c1 to c4) are refused. menu_model_fit_test, 11 new flows, red first (no function).
`paperdoll-size.txt` now rejects a y scale read under 1 (the 20:07 log has 26 such lines, the
red) and expects 4.2. New log lines: "Hud model: the view's y scale read as" on each change
(12 lines) and "Hud model: the fit stands the figure N ahead" on each change of more than 3 %
(20 lines), so a later change in a session is in the log. PASS 2026-10-25 20:15: one y-scale line, 4.229, through the sword sheathed and drawn, the torch and the shield.
**Accepted in the headset 2026-10-25** (Nadi, Windows: "fix abgenommen"); the log of 21:17 has
one y-scale line, 4.229, for the whole evening [M].

**Seen in that log, not reported:** in one inventory visit the model's world bound jumped between
97.9 and 158, 281, 291, 834 and 878 from one frame to the next, and the fit with it - 435 ahead,
then 703, 1247 and 1291, and 284 where the radius passed 400 and the fit fell back to a human of
128 [M]. For those frames the figure stands up to three times smaller. The jumps filled the
20-line budget, so how long it went on is not in the log. What inflates the bound is not
known: something on the model reaching far out in some frames, a particle system or an effect
being the guess. Next, small: log the child with the largest bound when the radius jumps, then
take the figure from what it is (cost of a fix then small to medium, a harness scenario with
the same state). Nadi did not mention it, so it may not show.
**The log line built 2026-10-26 (Nadi: "ja setzt das log").** When the model's bound grows by more
than 30 % over the frame before, and once at its first read as the baseline
(`render::MenuModelBoundWorthNaming`, `MenuBoundReach`; menu_model_fit_test, 14 new flows, red
first), the model's tree is walked and the drawn piece whose bound reaches farthest from the
root is named: "Hud model: the bound grew to R (R before) - the farthest piece \"name\" (class)
under \"parent\" / \"grandparent\", its bound ... off the root with a radius of ..., reaching
...; hidden or shown" (16 lines). `paperdoll-size.txt` expects the baseline line, which walks the
tree. First run 2026-10-26 07:33, PASS: the baseline named the empty node "Camera01" under the
head - a bound of radius 0 at the scene's origin, 197.7 from the root - which the model's bound
(91.2) does not take in [M]; so nodes without children and bounds of radius 0 are left out
since (menu_model_fit_test one more flow, red first). PASS 07:43 with that: the baseline names
"LongSword:0" (NiTriStrips) under the "Weapon" node, radius 39.7, reaching 148.1 from the root,
within the model's 91.2 round its middle [M]. Deployed in both installs (54026f7d1721f286) for
Nadi's next Windows run.

## The race menu's view: the character seen from behind (built 2026-10-23, harness open)

Nadi, 2026-10-23: "beim new game kommt der ja und obvr zeigt einfach unsern char von hinten. im
original game zeigt es den ja von vorne. finde heraus wie das og game das macht und lass uns das in
obvr full vr mode genauso machen. wie macht obvr das im seated vr mode?"

**What the game does (read in Oblivion.exe, Ghidra, 2026-10-23).** The race and sex menu's opening
(0x005CA010, loading `Data\Menus\CharGen\race_sex_menu.xml` at 0x005CA065) keeps the player's point
of view (+0x588) in the menu at +0x894 (0x005CC167) and switches to third person: `push ebp` with
ebp zeroed at 0x005CC129, `call 0x0066C580` (ToggleCamera) at 0x005CC17A. Then it places its own
camera, 0x005C2BF0, with 0 degrees (0x005CC18F; 1.0 and 0.0 pushed as floats): the face is the
world bound's centre (+0x20) of the node the player's virtual at 0x134 returns when called with 0 -
xOBSE's `GetFacegenNiNodeSkinned` (slot 0x4D of TESObjectREFR, GameObjects.h) - the yaw the virtual
at 0x1E0 (`GetZRotation`, slot 0x78); the camera stands 30 units from the face along the yaw turned
by the angle (the vector 0,30,0 rotated), looking at a point 11 units beside the face (11,0,0
rotated), which puts the face at the right of the picture with the menu's rows at the left; the
look-at goes through 0x0065F080 and the position and rotation are written straight into the camera
node (`[ebx+0xB0]`, the same node the camera hook reads). The menu's click handler 0x005C3BE0 calls
the same camera on a drag over the model with (the cursor's x less the press's x) / 5 degrees: the
drag orbits the camera, the model does not turn. So the camera is written at the opening and on
drags, not every frame - the player's own camera update (0x0066B710, hooked at 0x0066BE6E) does not
run behind the menu, or the chase camera would overwrite the face view each frame. The race
selection's completion (0x005C28F0, xOBSE's OnRaceSelectionComplete hook address 0x005C2B36) ends
with `ToggleCamera(saved == 0)`: back to first person when the menu opened in it. `SetInChargen`
(the console command, "A value of 1 will be in chargen.") sets the player's byte at +0x6E5, xOBSE's
isInCharGen; nothing of the camera reads it.

**What OBVR did, in both modes.** OBVR's menu frames place the camera themselves
(`PlaceMenuCamera`), from the base of the last world frame - "the game's own values, taken after the
engine wrote them and before OBVR did". With the engine switched to third person for the menu that
base is its chase camera behind the body: the character seen from behind. The same in VR View and
in Full VR, since the menu path is one; the race menu's own camera write is overwritten by OBVR's on
every menu frame. (Derived from the code, not measured - the harness probe for the race menu
crashed on 2026-10-07, 4.14, so no run has shown the race menu through OBVR yet.)

**Built (camera/ChargenView.h, `[Look] ChargenView` default on, `ChargenDistanceMetres` 0.9;
Settings "Comfort", "Race menu before your face" and "Race menu distance (m)"):** while the race
menu is the top visible menu, the menu frame's base is the engine's own framing instead - the face
read as the engine reads it (`game::PlayerFaceCentre`, the FaceGen node's bound centre through the
same virtual), the facing the last world frame's levelled heading, the eyes the setting's distance
in front of the face at its height, the view level and aimed beside the face in the engine's own
proportion (11 over 30, 20 degrees to the player's right, so the face sits at the right of the
picture as in the game). The head's own rotation and offset go on top as on every menu frame. 0.9 m
rather than the engine's 30 units (0.43 m): that is a monitor's close-up, in a headset a face at
arm's length; the setting is hot reloaded. Logged once per menu: "Chargen view: the race menu is up
- the eyes N units (M m) in front of the face at x y z, facing it, aimed S units beside it as the
game's own camera (30 and 11); the last world frame's base ..." - or, when the face or the facing
could not be read, that the base stays. A bounded probe in the camera update says if the engine's
update runs behind the race menu after all ("Chargen view: the engine's camera update ran with the
race menu up") - measured 14:10: once, at a new game's first frame, where the race menu is already
open (the chase camera at 422.2 -89.8 11.7, which the menu frames then held as "the last world
frame's base", the character 152 units ahead of it: the view from behind), and never again while the
menu is up - so the menu path is the only one that needs the base. Not built: the drag's
angle (the mouse orbit over the model; the laser's drag would have to feed it), the Class and
Birthsign menus (2D, no camera of their own). The once-after-a-load switch (above) does not fire at
the race menu's own third person: the menu is up on every frame of it (race-menu-newgame.txt
rejects the switch's line). The side (the player's right) is derived from the
engine's matrix convention and the vanilla picture, not measured: the eye pictures of the harness
run will show it, and a flip is one sign. 21 unit flows (chargen_view_test, red first); 143 tests
green on Linux, config_test under wine.

**Harness `race-menu-newgame.txt`, 14:16 PASS** (the main menu's New clicked by the laser, the
game's "Start new game?" box's Yes found by a stepped beam at pitch 57.5, the intro movie skipped
with one Escape, Debug.EyeDump at the race menu's marks; five runs to get there, the table in
docs/hand-script-harness.md): the eye pictures and the monitor copy show the character face on
before the eyes, head to the waist, at the right of the picture with the menu's panel at the left -
the side as derived. The 14:10 run, with the Pause menu opened over the race menu by a second
Escape, showed the bug's own picture: the chase camera's view from behind, the character 152 units
ahead. The showracemenu probe of 2026-10-07 (4.14) is not used, since it crashed in the menu's own
hair read on the harness save. Headset open: the distance (0.9 m) and the quad over the character.

Cost, for the record: the view as built, small (the pure fit and the menu path exist; the risk was
the engine's face point, now read as it reads it); the drag's angle, medium (a detour on 0x005C2BF0
to read the angle and recompute, or the laser's own drag mapped to it, both unmeasured); the hook
path if the probe fires, small.

### The race menu's colours: the character grey (fixed 2026-11-26)

Nadi, 2026-11-26: "beim racemenu am anfang ist das bild grau. glaube das istn bug. mann muss den
char ja sehen."

**Cause.** OBVR's menu shade (`[Render] MenuShade`, the sepia of the game's paused menus) went on
every live menu frame except a conversation's, a container's panel and the tablet's. The race menu
is a live menu frame: the game draws the world behind it every frame. So the new character was
shown grey-beige (`MenuShadeColor` FFE3B2 at strength 1). Nadi's Windows log of 2026-11-23 says so
at the race menu: "Render: live stereo menu frames carry the sepia dressing". The game itself never
tints the race menu.

**The game's rule (read in Oblivion.exe with objdump, 2026-11-26).** The main loop (0x0040D9D4)
takes its tinted snapshot only in menu mode, with the interface manager's byte at +0x08 not 4, no
conversation (0x0057AB70), none of the race menu, the main menu, a Generic menu or a message box
open (0x005790E0 for each), the console closed (0x00579BC0) and the player in a cell with 3D (the
checks at the top of 0x0040D160). It lets a kept snapshot go when menu mode ends or the main menu, a
conversation, the race menu or the console comes up, but not while the screen fader 2 is on. So a
message box over the inventory keeps the inventory's tint, and one over the walking world shows the
world as it is. What the byte's 4 stands for is unread. The console check is derived, not proven:
0x00579BC0 reads a byte that the console's print (0x00579B60) also asks before it prints. OBVR calls
the same functions, so neither needs to be known for the rule to match.

**Fix.** `game/MenuSnapshotRule.h` is that rule as a pure step (menu_snapshot_rule_test, red first).
`game::StepGameMenuSnapshot` asks the engine's own functions once a frame and keeps the answer the
way the game keeps its snapshot; the shade is wanted only where it says yes. The container panel and
the tablet keep their own exceptions. It also takes the tint off the console and off a message box
over the walking world, where the game does not tint either. Logged: "Menu background: behind
RaceSex (0x40C) the game shows the world as it is (the race menu) - no menu shade".

## Open wish, 2026-10-23: the crosshair at the weapon hand off, shown only when it is wanted

The tester, 2026-10-23, at the end of the evening: "note for future: crosshair an haupthand ausschalten endlich und es soll nur situational kommen". The crosshair that follows the weapon hand (AimAtSource, the head-based crosshair of #23 and its quad) is to be off in play by default, and to appear only in the situations that need an aim - a bow drawn, a spell held ready, the laser on a menu or a far activator - and go again after. Not built; the situations and their gates are to be listed with the tester first.

**Built 2026-10-28 for Full VR in first person (Nadi: "entfernen wir das crosshair auch mal mehr, das soll nurnoch kommen bei bogen und pfeil gezogen dann rechte hand oder wenn target spells ausgerüstet dann whl linke hand. tooltips sind davon nicht beeinflusst").** With `CrosshairOnlyWhenNeeded` on, the plain crosshair comes only for an aim - an arrow on the string, or a target spell at the raised casting hand (below) - and for the sneak eye; a drawn weapon or something under the laser no longer brings it. The tooltip over something activatable is shown as before (`camera::CrosshairVisibility::handMode`, FrameLogicTest). Third person keeps its rule.

## Built 2026-10-28: a target spell from the casting hand

Nadi, 2026-10-28: "das projektil muss aus der casting hand (whl linke oder?) kommen statt irgendwo von rechts wie jetzt ... mit linker hand hochheben dann kommt das crosshair um zielen können und dann linke hand trigger drücken dann kommt das projektil aus der linken hand dahin wo das crosshair ist". `vr/SpellAim.h`, `[Hands] SpellFromCastingHand` (on), `SpellRaiseBelowEyesMetres` (0.45), `SpellRaiseAheadMetres` (0.15).

- **The crosshair:** with a spell whose widest effect reaches a target (`game::ActiveSpellReach`, the effect's range at +0x10) active, the casting hand - the left, the right for a left-hander - raised no lower than 45 cm under the eyes and at least 15 cm ahead along the levelled view brings the crosshair onto that hand's laser, at `CrosshairDistanceMetres`; let down, it goes. Over a tooltip the tooltip keeps its place.
- **The aim:** while the cast is under way (the cast control held or the cast window open) the spell leaves along that hand's laser - the source swap (`game/AimAtSource.h`) takes the hand's turn and pitch instead of the gaze. A touch spell (Nadi, 2026-10-28: "Berührungszauber starten an der Hand, sollen aber auch das ziel an der hand nehmen nur halt direkt nach der hand") is aimed from the eyes at the point 25 cm past the palm along that laser (`vr::TouchReachPoint`): the engine picks a touch target by the caster's heading and reach (FindTouchTarget 0x00699500 - the hit cone 0x006131D0 and the distance 0x00612F50 to each actor, from the caster, not the hand). A self spell keeps the gaze.
- **The origin:** the engine starts a caster's projectile at the world position of its `magicNode` (0x0069A060 reads `[node+0x88..0x90]` of the node the caster's virtual +0x24, 0x005EDC40, answers; GameAddresses.h). That node stood where the cast animation put it, 38-42 units from the scripted left palm in the harness - the "irgendwo von rechts". For the factory call the node is moved to the casting hand's palm and put back after (`game::SetSpellOrigin`).
- **Harness:** `tools/hand-scripts/spell-casting-hand.txt` PASS 2026-10-28 19:04 - Flare's reach read "self" before `SetActiveSpell` and "target" after (so the range offset holds); lowered no crosshair, raised the crosshair on; both casts "the spell starts at the casting hand ... 38.0 / 41.6 units off"; the hand turned 30 degrees moved the player's heading at the factory from 0.0873 to 5.8469 (-0.524 rad); the bolt seen leaving at the left hand in the eye pictures. Not shown by the pictures: the crosshair overlay itself (OpenVR overlays are not in the eye dumps).
- **The crosshair's depth (built 2026-10-28, Nadi: "go for Ein eigener Messstrahl für die linke Hand und auch beim bogen für die rechte sobald der pfeil sitzt"):** a Havok pick along the casting hand's laser (layer 7, OL_SPELL) and along the nocked arrow's line (layer 6, OL_PROJECTILE) each frame they are shown, from 0.6 m along for 80 m (`StepAimRayDepth`, `vr::AimRayDepthMetres`); the crosshair hangs at what it meets, eased at `CrosshairDepthSpeed`, the fixed distance when it meets nothing. Harness 2026-10-28: the laser met the hall at 2.08 m (spell-casting-hand 19:20), the arrow's line at 15.67 m (bow-by-hand with the expect, 19:26), touch spell-touch-hand PASS 19:24 (turn 0.308 ahead, 1.025 with the hand out to the left). Not shown: that the pick meets an NPC (no actor in the harness hall) and the touch spell landing on one.
- **Not done:** the wish below (charging, either free hand, stages).

## Built 2026-10-28: sneaking without the crosshair

Nadi, 2026-10-28: "auch hier crosshair WEG das sneak auge soll nun mittig oben whl direkt am headset befestiggt oder hast du ne bessere idee?" - and on the options: "als fallback bauen wir 1. als default 4. (vignette hat selbe farbe beim heller werden wie 1.) im onboarding und settings sollen dann user entscheiden". `vr/SneakIndicator.h`, `[Hands] SneakIndicator=vignette|eye` (vignette), `SneakVignetteStrength` (0.8); in the settings menu (Hands: laser) and on the walkthrough's Comfort page.

- **Read in the game:** the sneak eye is the HUDReticle tile `hudreticle_sneak` (`MenusIconsicon_small_eye.dds`), under the interface's menu root, not in the tile menu array. Its alpha is 0 standing and 50 sneaking unseen (the harness's tile tree, 2026-10-28); seen it rises towards 255 - vanilla's, not measured here (no NPC in the harness hall). Its gold from the capture: the brightest pixels 79:73:50 at alpha 50, so 1.0 : 0.924 : 0.633.
- **vignette (default):** a held ring at the snap vignette's radius (`[Look] SnapTurnVignetteRadius`) in that gold (a white ring tinted by the overlay's colour, `VignetteLayer::UpdateHeld`), its alpha `SneakVignetteStrength` x the eye's alpha / 255 - 0.16 unseen, 0.8 seen. Head-locked as the snap vignette is; it is the edge of the view, not a thing in it.
- **eye:** the crosshair quad carries the game's eye 18 degrees above the view at 1.5 m, following the head lazily: inside 12 degrees it stays, beyond it eases after at 3/s (Meta: "loosely follow the user using smoothing"; head-locked status UI "should be avoided", VRC.Quest.Functional.10). Not while an aim or a tooltip has the quad.
- **The crosshair:** `CrosshairWanted` in Full VR first person no longer counts sneaking, only with `SneakIndicator=eye` (FrameLogicTest).
- **Harness 2026-10-28:** sneak-vignette PASS 19:50 ("the game's eye at alpha 50, the vignette on at 0.16", "Vignette: \"OBVR Sneak Vignette\" shown", off after standing), sneak-eye PASS 19:51 ("the eye above the view on", no vignette). Not shown: the overlays themselves (not in the eye pictures), and the seen state (no NPC).

## Open wish, 2026-10-24: spells charged and released from either free hand

The tester, 2026-10-24: "spells mit target muss man bisher mit der haupthand zielen und mit der linken hand trigger drücken. neues ziel: stufenvolle spells: welche hand vorne ist und trigger gedrückt hält bekommt das crosshair eingeblendet (soll nämlich eigentlich aus sein und nur situational kommen) loslassen schiesst den spell ab egal welche hand (nur wenn diese frei ist). vll kann der sound, anim und spell effect dann auch in stufen kommen."

- **Today (Read, hand-tracked-mode.md rung 7):** the other hand's trigger holds the cast control and the cast leaves along the weapon hand. A target spell is aimed with one hand and cast with the other.
- **The goal (Proposed, not built):**
  - Charged spells: a trigger held on a **free** hand (no weapon, no item, no shield in it) begins the cast and charges it; letting go releases the spell from that hand, whichever hand it is.
  - The crosshair comes only then: the hand that is in front and holds its trigger gets the crosshair (along that hand), and it goes again at the release. This is one of the "situational" moments of the wish of 2026-10-23 above (the crosshair off in play by default).
  - Maybe in stages: the sound, the hand's animation and the spell's effect grow with the charge (for example a first stage at the press, more after a held time).
- **To decide with the tester:**
  - "In front": the hand further ahead along the head's view, or simply the hand whose trigger was pressed (one held trigger - no choice needed; both held - which wins).
  - The weapon hand when free: its trigger attacks today (the fists). Free and with a spell ready, does its trigger cast instead, or only when the fists are not raised?
  - Whether the stages are only what is seen and heard, or also change the spell (magnitude, cost). Vanilla's spells have no charge; a stronger spell by the charge would be OBVR's own rule.
- **Unknown (not researched):** whether the engine casts from either hand (the cast's origin and heading - the cast aiming fix of #34 sends it along the weapon hand; docs/vr-modding/failed-approaches.md has two failed ways of turning the spell inside CastMagicItem), whether the vanilla cast sound and the hand's cast effect can be started, held and grown in steps, and how the release maps onto the engine's cast (held control and release, or a cast of OBVR's own at the release).

**Decided (Nadi, 2026-11-20).** "alle zauber chargeable / in stufen unterteilt ähnlich wie das bogenschiessen. also trigger drücken schiesst und castet wie bisher. mit trigger halten lässt den zauber in der hand geladen und loslassen schiesst dann erst. ähnlich zu B&S. sounds und verhalten wie erwartet." Asked and answered the same evening:
- Every spell (target, touch, self). A short press casts as today, at full strength. Held, the spell stays charged in the hand; letting go casts it.
- From the casting hand only (the left, the right for a left-hander), as the spell from the casting hand of 2026-10-28. The weapon hand's trigger is not touched.
- What the stages do is a setting, offered in the start guide (onboarding) and in the settings: **strength and cost** (default) - each stage more effect for as much more magicka (for example 100 / 125 / 150 %) - or **look and sound only**, the spell as vanilla.

**Plan (not built).**
1. Read the engine first (REA, only when no other session measures): what releases the spell in the 53-frame cast animation (the factory call at its end, OBNG's knowledge/spell-projectile-origin.md) and whether the cast can be held before that point or the release made at once on letting go; where the player's cast takes its magicka and when; where an effect's magnitude goes into the active effect, so one cast can be scaled; the effect's own sounds (casting, bolt) and the hand's cast effect, to start, hold and grow them.
2. The decisions as a pure state machine with tests (a press shorter than the hold time casts as today; held, the stages by time; the release; the stage held back to what the magicka pays for; a menu or the hand untracked in between).
3. The wiring, `[Hands]` keys for the mode and the stage times, the settings row and the start guide's row.
4. Harness: a tap unchanged; a held cast through its stages with the magnitude and cost logged; look and sound only; too little magicka for the next stage. Then the headset.

Cost: large - the hold and the per-cast strength are engine unknowns. Look and sound only on its own would be medium.

**Step 1, read in the EXE (2026-11-22; OBNG knowledge/spell-cast-release.md).** The cast has a start and a release. `CastMagicItem` (0x00699190) only starts the animation. The release is `0x0069BEC0` on the MagicCaster, called by the animation update 0x005FCAB0 at two sites (0x005FCE1D, 0x005FCF6E): it checks that the item can be paid for, makes the spell (0x0069AF30, the projectile through the factory) and **takes the magicka after that**. Derived, not run: holding the spell is holding back that one call at the two sites while the cast is held and making it when the hand lets go; the hold costs nothing until then. Still open: what the cast state does when the animation ends before its release, and where a strength per cast can go - the effect's magnitude in the spell form is shared and read again at the hit, so scaling it around the release would not reach the hit; the hit's own active effect (magnitude at +0x18) would have to be found from the projectile. Next: a probe that logs both sites and the caster's state through a held cast (harness), then the hold itself.

**Step 1b, the probe (2026-11-22, game/SpellRelease.h, `spell-hold-probe.txt` PASS 20261122-224758-slot1, Linux headless, the stand-in runtime at 72 Hz).** Both sites are wrapped and pass the call on (no change in play). Flare from the raised left hand:
- A short press (0.15 s): released at 0x005FCF6E **44 frames after the press** (0.61 s at 72 Hz), one spell made ("the spell starts at the casting hand").
- The trigger held 3 s: released at frame 44 and **again at frame 140** - two spells. Held, vanilla casts again and again; it never holds a spell.
- The word at [caster+8] read 0 before and after every release, so it is not the cast's state on the player's caster (the decompiler's `in_ECX[2]` misread, or written back at once - not looked into). The hold does not need it.
- So the hold, derived: while the trigger is held past the tap time, OBVR sends the cast control once (not held, so no second cast), holds back the call at the two sites, and makes the call itself when the hand lets go. Open: whether a release made after the cast animation has ended still makes the spell - the next run's question.

**Step 2, the hold built (2026-11-23).** `vr/SpellCharge.h` (spell_charge_test, every flow), `camera/hands/SpellCharge.cpp` (the cast control a 0.1 s pulse at the press, the hold said each frame), `game/SpellRelease.h` (the release held back at the two sites; made in the player's animation update when the hand lets go; dropped by a menu), `[Hands] SpellCharge` (on), `SpellChargeTapSeconds` (0.25), `SpellChargeStage2Seconds` (0.75), `SpellChargeStage3Seconds` (1.5), read with the spell from the casting hand as one step (core/ConfigSpell.cpp).
- **The release after the animation's end:** the caster's active item ([caster+0x18C], virtual +0x30/+0x34) is gone by then (read 0 at frame 180), so the release made nothing until OBVR gives the item back first (and the word beside it, +0x38/+0x3C). Then the spell is made and paid for. While the spell is held its aim and its start at the palm stand as during a cast (`SpellChargedInHand` in the spell aim's cast-under-way).
- **Heard:** each stage plays the spell's own casting sound (its first effect's MGEF +0x80), at 0.4, 0.7 and 1.0. **Not seen:** the engine's hand effect glows only near the animation's release (0.6 s); held past it nothing shows in the hand until the bolt (`spell-charge-look.txt`, filmed). Growing the "magicNode" by the stage showed nothing and was taken out. A look of OBVR's own is open.
- **Harness, Linux headless, the stand-in runtime:** before, `spell-hold-probe` 20261122-224758: held 3 s, two spells (frames 44, 140), each 10 magicka. After, `spell-charge` PASS 20261123-094627 (filmed): a tap one spell at frame 44 (50 -> 40 magicka); held 2.5 s the release held back at frame 44, the spell made at the let go at stage 3 from the casting hand (41.4 -> 31.4); held 1 s and the menus opened: dropped, no spell, no magicka; two spells in all, the casting sound at each stage. spell-casting-hand, spell-touch-hand, spell-aim-tilted, hand-aim-tilted, spell-hold-probe PASS (20261123-0939..0941, with the build before the look's removal).
- Not done: strength and cost by the stage, the switch in the settings and the start guide, a look; not run: the headset, Windows.

**Step 3, the look built (2026-11-23).** Nadi: "warum sieht man an der hand nichts? das wäre eig der hauptgrund das zu bauen", then "wieso können wir nicht den feuer ball nehmen der wegschiesst?". So the spell's own bolt model sits in the casting palm while it is charged, growing, and goes at the let go (`vr::SpellOrbFor`, spell_charge_test; `game/SpellOrb.h`).
- **The model:** the first effect's MGEF model (EffectSetting's TESModel at +0x18, the path's characters at +0x1C, xOBSE GameForms.h). Oblivion.esm read: FIDG `MagicEffects\Fireball.NIF`, FRDG `frostCloud.NIF`, SHDG `shockbolt.NIF`, REHE `restoration.NIF`.
- **Read in the EXE:** the hand effect (0x005EDCE0) makes its copy with 0x0069FBF0 (the model loader, a clone, the cull bit cleared, the collision object dropped), hangs it on the caster's magicNode and starts the model's sequence "SpecialIdle_Cast" (manager 0x00560920 with RTTI 0x00B3CAC0, lookup 0x0055E000 on +0x58, all let go 0x004715C0, activate 0x006C9BA0, manager flag 8, the sequence's start +0x48 to -FLT_MAX). The bolt plays "SpecialIdle_Projectile" (0x006950C4). Each frame no cast runs the engine empties magicNode (0x005F42EF), so OBVR's copy cannot hang there.
- **What the harness showed:** under magicNode the copy was taken off each frame (its bound 0). "SpecialIdle_Cast" is a flame in world space, emitted where the animation had the hand before the pins - never at the controller. Hung on the casting hand's bone at the palm's middle with "SpecialIdle_Projectile" (the core and its flames in the model's space), it is seen in the hand and moves with it. At the model's own size its flames covered the forearm, so it grows from 0.15 to 0.5 of it (a guess for the headset).
- **Harness, Linux headless:** before, `spell-charge-look` 20261123-094429: nothing in the hand while charged. After, `spell-charge-look` PASS 20261123-130311 (filmed): the fireball in the palm from the charge's start, bigger by stage 3, gone at the let go as the bolt leaves. `spell-charge` PASS 20261123-130610 (the menu drops it too), spell-casting-hand, spell-touch-hand, spell-aim-tilted PASS.
- Open: the size and the look in the headset; other spells' models (frost, shock, restoration) not filmed.

**Step 4, strength and cost built (2026-11-23).** `vr::SpellChargeFactor` (stage 1 and a tap 100 %, stage 2 125 %, stage 3 150 %), `vr::AffordableChargeFactor` (no more than the magicka pays for, never below 100 %), `vr::ExtraChargeCost` (spell_charge_test); `game/SpellStrength.h`; `[Hands] SpellChargeStrength` (1; 0 = look and sound only).
- **Read in the EXE:** the release's apply (0x0069AF30) makes each effect and scales it by the caster's spell effectiveness through 0x0068E170 (ActiveEffect: magnitude +0x18 or duration +0x1C times it), called at 0x0069B466 - self and touch. A bolt is queued at 0x0069F6A7 (0x00673A90 on 0x00B3BD00). Where a bolt reaches its target the caster applies the item through 0x0069BA90 (called by the bolts at 0x00695617, 0x0069730A, 0x0069C5E9, 0x0069CD4A): the effectiveness is read again there, live, times its ninth word. So the strength goes in three places: the effectiveness at the release while OBVR makes the held release, the bolt noted when it is queued then, and its ninth word where that bolt hits. The cost: the engine takes the spell's own (MagicCaster +0x18 after the apply); OBVR takes the rest after the release (actor +0x2A4 on magicka). The spell's cost before the release: the item's effect list's virtual 0 for the player (EffectItemList::GetMagickaCost, xOBSE) - read 10 for Flare and 17 for the novice heal, the same the engine took.
- **Harness, Linux headless:** before, `spell-charge` 20261123-094627: stage 3 cost what a tap costs (41.4 -> 31.4). After, `spell-charge-strength` PASS 20261123-140210: Flare at stage 3 at a beggar - its effects 6 -> 9 at the release, its bolt noted at 1.5 and multiplied 1.5 where it reached the beggar, 50 -> 35 magicka (10 + 5); the novice heal 10 -> 15 points for 17 + 8.5; with 24.5 magicka the heal made at 1.44 and the magicka to 0. With `SpellChargeStrength=0` (look-only copy, PASS 20261123-140230) stage 3 costs 10 and 17 as a tap does, no strength lines. spell-charge (now 41.4 -> 26.4 at stage 3), spell-casting-hand, spell-touch-hand PASS.
- Open: the switch in the settings and the start guide; the headset; area spells and spells on items (staves) not run; a bolt whose target is reached after it was noted and freed is cleared only when another bolt is queued at its address.

**Step 5, the cast's animation in two halves (2026-11-24).** Nadi: "die animation halbieren! die erste hälfte am anfang, dann wird gehalten, und erst beim loslassen des triggers kommt die 2te hälfte". `vr::StepCastAnimPause` (spell_charge_test), `game/SpellRelease.cpp` PauseCastAnimation.
- **Measured:** the cast is the anim data's slot 1 - group 0x22 for the novice heal (CastSelf), 0x23 the fire touch (CastTouch), 0x24 Flare (CastTarget) - and the engine comes to its release at key 1 (0.403 s Flare, 0.278 s touch, 0.375 s heal, sequence time).
- **Built:** while the release is held back, the cast's sequence is kept at the time the engine came to it (its offset written to that time minus the anim data's clock each frame after the engine's animation update, the write the engine makes itself for the bow's Hold), on the first- and third-person anim data. The frame the release is made or dropped it is left alone and plays its second half from there.
- **Harness, Linux headless, 72 Hz, filmed (--record 15 --clothed):** before, palm-self/palm-touch/aim-target 20261124-0841..0843: the hand opened (the second half) about 1 s after the press while the spell was still held. After, split-palm-self/split-palm-touch/split-aim-target 20261124-1327 PASS: the hand stays in the release pose until the let go and opens with the spell. The caster's item is now still there at the let go (no give-back needed). spell-charge-look and spell-charge (tap, held, menu drop - "plays on" at the drop) PASS.
- **Not moved:** the novice heal's bright white-blue star at 0.9-1.3 s after the press comes in both films. Where it comes from is open (step 6).

**Step 6, a touch spell without its animation while held (2026-11-24).** Nadi: "Berührungszauber: da wärs cooler am anfang und während des charges keine anim zu haben. und dann wenn ich loslasse die volle". `vr::StepCastAnimPause` with `castHeld` (spell_charge_test), `game::SetSpellCastHeld`; harness `spell-charge-touch.txt`.
- **Built:** a touch cast (group 0x23/0x26) is kept at its start, time 0, while the trigger is held, so the engine does not come to its release. Let go, the whole animation plays and the engine releases at its own key; that release gets the stage's strength and cost (the stage noted at the let go, `MakeChargedRelease` in the release wrapper). A tap: the animation waits for the let go, then one spell as before. Dropped by a menu: the cast ends without its release (measured); a release that still came would be swallowed.
- **Measured:** on its first frame the cast's sequence still reads its last play's time (14.2 s); kept there, the engine ended the cast unreleased - so the wait is at time 0. Harness Linux headless: `spell-charge-touch` PASS 20261124 (tap: released at frame 35; held 2.5 s: let go at frame 180, the engine's release at frame 199 at stage 3, 13 + 6.5 magicka; the menu: no spell, no magicka), `split-palm-touch` film PASS.
- **The heal's star (2026-11-24, corrected the same evening):** the two first tries were void, not proof. Hiding the "magicNode" the caster answers (its virtual +0x24) hit the wrong node: it picks the skeleton by the third-person root's hidden bit, which the body's draw changes within a frame, and in the animation update it answered the empty third-person node. Playing OBVR's orb "past its opening" moved its offset the wrong way (a sequence's time is its manager's time plus its offset). A probe then read both skeletons at 0.4-1.4 s: the first-person magicNode (under "Bip01 Spine2", put at the palm by CameraHook) holds "BASE MagicEffects\restoration.NIF" and a NiPointLight (the casting light); the third-person magicNode holds nothing; OBVR's orb hangs on the first-person "Bip01 L Hand". With the orb moved on past 1.5 s (sign right), the star still came at 0.9-1.3 s - so it is the engine's hand effect's own burst (derived).

**Step 7, the flame stays until the spell goes, and the star held (2026-11-24).** Nadi: "wenn die anim kommt ist die flamme weg, die sollte noch bleiben" (the touch film) and "der helle stern beim selbst zauber zurückhalten".
- **The flame:** the orb stays while the release is awaited - let go before the engine came to it (a touch spell always), until the engine's own release (`vr::SpellOrbFor`'s `releaseAwaited`, `game::SpellReleaseAwaited`). A cast that ends without its release lets it go too. Harness `spell-charge-touch` PASS 20261124-200332: let go at frame 180, the release at 199, "gone from the hand" after it.
- **The star:** while the cast's animation waits, the engine's hand effect's "SpecialIdle_Cast" is kept still on both skeletons' magicNodes (found by name at the pause's start; its offset back by the anim clock's step, `vr::StillSequenceOffset`, `vr::AnimClockStep`) and plays on with the cast. Harness films 2026-11-24 23:00 (Linux headless, 72 Hz): the novice heal shows no star at 0.9-1.3 s any more, and its star comes after the let go (in the harness after a plugin's quest box that pauses the world for about 1.2 s at the heal's release - not OBVR's, it came in every heal run before too). Flare keeps its flame cloud while charged and flares at the hand at the let go; the fire touch keeps its flame through the push. split-aim-target, split-palm-self, spell-charge-touch, spell-charge, spell-charge-look PASS; split-palm-touch's script still expected the old first log line, its film shows the flame staying.

**Step 8, a target spell waits at its start too (2026-11-25).** Nadi: "nein machen wir Flare also target zauber analog zu touch, soll heißen die animation kommt erst beim loslassen vom trigger, und NICHT mehr zweigeteilt." `vr::CastWaitsAtStart` (0x23, 0x24, 0x26, 0x27) in `vr::StepCastAnimPause` (spell_charge_test); only the self cast (0x22, 0x25) keeps step 5's two halves.
- **Built:** a target cast is held at time 0 while the trigger is held, as the touch cast is (step 6). Let go, the whole animation plays and the engine releases at its own key with the stage's strength (`MakeChargedRelease`). A menu drop ends the cast without a release (swallowed if one still came).
- **Harness, Linux headless, DLL 427db869 (with the grip toggle, off):** spell-charge PASS 20261125-095517 - Flare "paused at its start, 0.000 s - all of it waits for the let go" on both skeletons; held 2.5 s: let go at stage 3 at frame 180, the engine's own release at frame 208 (0.39 s, the animation's way to its release key); the menu drop: "the dropped cast ended without its release - the dropped charge made no spell, no magicka". spell-charge-look, spell-charge-strength, spell-casting-hand, spell-aim-tilted PASS. The hand effect: at the pause's start no sequence ran ("0 sequence(s) (none running)"); by the let go one was there and was kept still for the 2.5 s ("kept still 2.50 s, 1 sequence(s)") - whether Flare's flame cloud shows while charging is the film's to tell.

**Bug fixed, 2026-12-04: the orb crashed the game at a load.** Nadi's session 2026-12-03 22:28 (Windows) crashed at 0x006C6E0E (NiControllerSequence::SetInterpsWeightAndTime) in the first frames after a save's load; the harness `crash-fire-load.txt` (OBVR branch crash-fire-load-1204 b28da56f, 2026-12-04 09:52) reproduced it on the first load after a charged Flare. EngineCrashFixes' probe StaleBlendInterpolator named the sequence: the orb's "SpecialIdle_Projectile" on "BASE MagicEffects\Fireball.NIF", nine items whose controllers (NiVisController, NiPSysEmitterCtlr, NiPSysModifierActiveCtlr, NiPSysGravityStrengthCtlr) lie in the orb's own copy and hold no interpolator, the items' blend interpolators freed.
- **Cause [read, Oblivion.exe 1.2.0.416 and tes4decomp-public]:** a load runs PlayerCharacter::Revert 0x0066CF80, which (flag 0x2000000) calls Animation::Revert 0x00473AA0 on the first-person animation data (+0x5CC); that calls Animation::ClearControllersInterpolators 0x00473120 on the first-person root, which sets every NiSingleInterpController's interpolator to none (SetInterpolator 0x006CE210 through vtable +0x84) all the way down - the orb on "Bip01 L Hand" included. The orb's own manager keeps its sequence active, and the sequence's items keep raw pointers to the blend interpolators just let go (InterpArrayItem::m_pkBlendInterp holds no reference), so the next update writes into freed pool blocks (the crash's held a KF file name). TESObjectREFR::ClearInterpolators 0x004DC550 (a death) strips an animation root the same way. The engine rebinds only its own sequences after the strip (ReloadTargets); OBVR's orb is the one model with an active sequence of its own under the first-person root [derived: PlayNodeSequence is called by the orb alone].
- **Not the copy [read]:** the orb is cloned as the engine clones its own projectile model (MagicProjectile::Clone3D 0x0069FBF0: NiObject::Clone with a cloning process, the same NiObject::CreateClone/ProcessClone as NiObject::Clone 0x00700900), and Gamebryo's clone gives the copy's controllers and sequence their own blend interpolators (NiSingleInterpController::CopyMembers, NiControllerSequence::ProcessClone). No other way to copy would survive the strip either: the strip reaches whatever hangs under the root [derived].
- **Fixed:** `game/SpellOrbRevert.h` - a detour at 0x00473120's entry lets the orb go (off its bone, OBVR's reference given back) when it lies under the node about to be stripped; the next charge makes a new copy and plays its sequence again. Decisions in `game/SpellOrbRevertLogic.h`, every flow in spell_orb_revert_test. KeptOnBody's weapons and the bow's arrow are copies too, but OBVR plays no sequence of theirs: a strip only stops their controllers, as it stops the engine's own [derived].
- **Open:** the crash-fire-load run with the fix (before: crash at load1); a death while the orb is held (the strip at a death walks the root GetAnimation answers, not checked which); the engine's own hand effect on magicNode, held still by the charge, would meet the same strip if it is still there at a load [guessed, not seen in the probe's lines].

## Open bug, 2026-10-27: an armour piece in the view in the inventory

Nadi (Windows, 2026-10-27): "Im Inventar hatte ich itgendein Rüstung teil im
Blick was störte". Not looked into: which piece, and whether it is the player's
own body (since 86c4ae8 the body stays in the inventory with Full VR) or the
paperdoll's. First step: a harness picture in the inventory with armour worn,
body on and off. Noted 2026-10-28.

**Instrument built 2026-10-28 (Nadi: "go B").** The four Windows logs of
2026-10-26/27 (53 inventory openings) name only what OBVR hides ("Arms",
"Hand", HGEC's "Foot:upperHGEC_D"), never what is drawn near the eyes, and
the paperdoll stood steady (445.7 / 471.1 ahead each time) - the piece could
not be told from them. `[Debug] MenuNearShapes=40` (default on, the first 20
menus a session, an opening's walk, no frame's): as a menu opens, every shown
shape of the first-person tree and of the body within 40 units of the eyes is
logged - "Menu near shapes: the body - "UpperBody" (NiTriShape@@) under
"UpperBody (0001C6D1)", its bound ... from the eyes" - and a count line
"Menu near shapes: F1-F4 stack entry opened - n first-person and m body
shape(s)". game/NearShapesLogic.h, near_shapes_test. Limit: OBVR keeps the
hands' and the body's bounds round the eyes, so those read 0 units off - the
line names them, the distance does not place them. inventory-near-shapes.txt
PASS on Linux (an iron set worn, the body shown): the hands, the cuirass's
"UpperBody" and "Arms", the greaves, the face, the sword. Linux has none of
Windows' armour mods; the next Windows run's lines name the piece there.

## Open bug, 2026-10-27: the hand part of the loading screen's picture

Nadi (Windows, 2026-10-27): "In Ladebildschirm kann die hand Teil des Bildes
werden was komisch ist wenn die sich dann nicht mit der echten hand bewegt".
Read as: the loading screen's flat picture holds the hand as drawn at the
load's start, standing still while the real hand moves. Not looked into; the
hands should be out of the frame the loading screen keeps. First step: a
harness picture during a load (coc) with the hand ahead. Noted 2026-10-28.

## Open wish, 2026-10-26: walking by swinging both arms

Nadi (Windows, 2026-10-26): a new toggle, offered in the onboarding: instead
of pressing the left stick down to walk (run), swing both hands forward and
back as when walking for real, similar to Blade & Sorcery. Not built, nothing
read for it yet: the hands' speeds are there (the throw's velocities), the
walk input the stick drives is the place to feed. Noted 2026-10-28.

**Built 2026-10-28 (Nadi: "als Schalter default an. wenn an dann ... stick
press läuft nicht mehr"; asked: the swing makes the stick's walk a run, not a
walk of its own; the left stick's press is the one that stops running).**
`[Hands] ArmSwingRun` (default off since 2026-10-28 - the first start's page "How do you run?" asks, onboarding-spec; settings row "Run by swinging arms"):
both hands moving along the body against each other (more than 120 degrees
apart, the head's forward and up axes, so looking down still reads it), each
at `ArmSwingSpeed` (0.7 m/s) or faster, run; the run holds
`ArmSwingHoldSeconds` (0.35) over the turn of each swing. One arm (a blow),
both the same way (a two-hander), sideways (a clap) or a hand untracked is
no swing. With it on the left stick held - and RunToggle's click - no
longer run; the inventory's drop key still holds Shift. Off: the stick runs
as before. Both values are first guesses (guesses-overview.md). vr/ArmSwing.h,
arm_swing_test; hand_mode_test "Running by swinging the arms" (the stick held
no run, the swing runs, both the same way walks); the stick's older tests
run with it off. The controls card: "Stick: walk. Swing both arms: run." "Arm
swing: running / walking again" in the log. Not built: the onboarding step
offering it (onboarding-spec, open wish). Harness arm-swing-run.txt PASS 2026-10-28 headless: the stick alone walked 233.5 units in 2 s, the stick pressed in 233.6 (no run), the arms swung every 0.15 s 663.5 ("Arm swing: running").

**Fixed 2026-11-26: a pump of the run or a weapon's stroke (`[Hands] ArmSwingBalance`).**
The tester, Windows 2026-11-26 (DLL 8095bfd): "wenn man die waffe gezogen hat dann ist 'swing
arms' zum sprinten schwierig oder buggy, weil er nicht weiss ob sprint oder schwung, sodass er
den lauf abbricht usw." - with the weapon drawn the arm-swing sprint is hard or buggy, it cannot
tell a sprint from a swing, so the run breaks off.
- **His log** (artifacts/win-run-2026-11-26/OBVR.log, the katana drawn, the torch in the left
  hand) [R]: eight sprints at 21425-22569, each over a few log lines after it began ("Arm swing:
  running", "AnalogWalk: sprinting - the pace factor 1.40", "walking again", "the sprint over");
  the sprint's lines stop there, their budget of 16 spent. Six weapon swings fell inside the
  arm-swing runs: 2.7-3.7 m/s at their fastest and 0.22-0.75 m long, the median 2.9 m/s and 0.34
  m (21432 a forward power swing, 3.7 m/s, 0.75 m - the thrust's 0.6 m), against the 54 outside
  them: the median 5.5 m/s and 0.71 m. Each was charged a swing's fatigue (8.8, the power one
  17.6), on top of the sprint's 10 a second; at 23321 "the sprint spent ... (fatigue 1.0)". The
  torch hand went "up - blocking" and "down" with his pumps: 25 of the session's 225 block starts
  fell inside the arm-swing runs the log names (its "Arm swing" lines stop at 25324, their budget
  of 40 spent).
- **Cause, three parts** [R in the code, M in the harness]:
  - The weapon hand's swing detector (vr/HandInput.h StepSwing: 2.6 m/s, 0.2 m) never knew of
    the run: a pump past 2.6 m/s was a swing - its swish, its fatigue, a power attack's grunt, a
    strike on whatever the blade met.
  - A stroke with the other hand drawn back was "both hands along the body against each other",
    a run for ArmSwingHoldSeconds - the stick's walk sprinting at 1.4 for a moment.
  - The torch (or a shield) in the left hand blocks when that hand is raised ahead
    (IsBlockGesture: no lower than 30 cm under the eyes, 12 cm ahead), and a forward pump takes
    it there; the engine walks a blocking player. Measured [M]: the push's run backwards, 482
    units in 1.5 s with the torch low, 160 in 1.5 s with it raised into the block - 107 units a
    second, the harness character's walk (114.5). So each pump of his torch arm broke the run.
  - Nothing else in a swing ends the run: the arm-swing run itself ends only when the arms stop
    meeting the rule, which his log cannot show (his arms are not recorded) [D].
- **Measured before the fix** (arm-swing-weapon.txt, old DLL fe4eaf76, 20261126-162811-slot1;
  the first probe 155451-slot3 the same) [M]: the sword drawn, the torch in the left hand, 4 s of
  both arms swung against each other at 1.5 Hz (0.28 m forward and back, 0.10 m up and down, 2.8
  m/s at the most): one run held throughout - and six light swings, each charged 10.6 fatigue; 3 s
  with the torch arm at 60 %: four more; one slash of the sword at 6.1 m/s with the torch hand
  drawn back and up at 2.1 m/s while walking: "Arm swing: running", "AnalogWalk: sprinting - the
  pace factor 1.40". Twelve swings charged where two were meant.
- **The rule** (vr/ArmSwing.h ArmSwingPump, StepArmSwing; vr/HandMode.cpp; arm_swing_test,
  hand_mode_test "Swung arms with a weapon drawn"): a runner's arms swing alike. Both hands
  against each other along the body (as before) with the slower's whole speed at least
  `ArmSwingBalance` (0.5) of the faster's is a **pump**: it starts the run, and the swing
  detectors of both hands are given no speed through it - a pump never strikes, swishes, grunts
  or costs a swing's fatigue. One hand far faster than the other is a **stroke**: it attacks as
  ever and starts no run. A run once going holds on any swing against each other, a lopsided one
  too, as before. While the arms run (the hold over each turn included) no raised hand blocks -
  the left hand's shield or torch, the weapon's guard, the fists', the bow's
  (ArmSwingHoldsBlocks; the block's decision moved into vr/HandBlockLogic.h, DecideHandBlock,
  for it): to block, the arms stop, and the hand blocks ArmSwingHoldSeconds (0.35 s) later.
  `ArmSwingBalance=0`: the rule before (every swing against each other runs, every fast hand
  swings, every raised hand blocks). The balance is a first guess (guesses-overview.md).
- **Measured after** [M]: arm-swing-weapon with the pump rule (20261126-162952-slot1, e7359275,
  before the block's part): PASS - the pumps and the lopsided pumps one run each, no swing and
  no swing's fatigue; the slash with the hand drawn back a swing and no run; the plain slash a
  swing; again with the block's part (163957-slot1, a5a6a73a): PASS, and the torch raised after
  the run still blocks. arm-swing-torch-block.txt (the pumps 0.15 m higher, the torch past the block's height for
  a third of each forward swing, 2.5 s): the old DLL FAIL (20261126-163650-slot1) - the torch
  blocked four times, 874 units covered; the fix PASS (163823-slot1, a5a6a73a) - no block, no
  swing charged, one run, 1104 units covered. arm-swing-run (165259-slot1) and sprint
  (165354-slot1) PASS with it.
- **Open:** the tester's own arms are not in his log: whether his torch arm pumped at half his
  sword arm's speed or more is not known. A pose recording of a sprint with the weapon drawn
  (Help / Save the last minute) gives both hands' speeds; `ArmSwingBalance` lowers to 0.3 for a
  lopsided pumper. Where the engine turns a blocking player's run into a walk is not read
  (../OBNG/knowledge/player-movement-pace.md).
- **Options** weighed, the first built:

  | | What | Cost | What it risks |
  |---|---|---|---|
  | A (built) | the balance: a pump alike, a stroke one-sided; no raised-hand block while the arms run | small: one pure rule, one hook in the hand mode, the block's decision moved into a pure header | an arm pumping under half the other's (a torch held up to light the way) starts no run and its partner's pumps still swing; a slow stroke with a strong counter-move reads as a pump; a block wanted straight out of a sprint comes 0.35 s late |
  | B | the rhythm: the run starts only after a back-and-forth of both arms, and while running every swing of the weapon arm is a pump | medium | the sprint starts some 0.3 s later; an attack made while still pumping is eaten |
  | C | no arm-swing sprint with a melee weapon drawn; the stick's click sprints then | small | the arms do nothing in a fight - the tester asked for them to work |
  | D | a stroke counts only after a grace | medium | every attack late by the grace |

## The engine's fly camera (`tfc`) - built 2026-10-31

Nadi, 2026-10-31: "manche mods schalten tfc an also die fliegende kamera. auf
keyboard kann man die steuern. in obvr mit sticks nicht ... linker stick, vor
zurück seitlich. rechter stick, dreht oder snappt je nachdem ob das an ist.
rechter stick hoch lässt einen hoch fliegen, runter runter fliegen".

- The engine's own step (0x006643A0, `../OBNG/knowledge/fly-camera.md`) moves
  the camera from the movement keys at 10 units a frame along the look, with
  no up or down; under OBVR's stick keys it stood still (harness probe
  2026-10-31 07:22).
- So OBVR flies it itself (`game/FlyCam.h` reads and writes the player's
  +0x748 flag, +0x754 place and +0x74C yaw; `vr/FlyCamLogic.h` the steps):
  the left stick along the head's heading, level, at `[Hands] FlyCamSpeed`
  (350 units a second); the right stick's x turns (snap steps with
  `SnapTurning`, else `FlyCamTurnDegrees` 120 a second); its y flies straight
  up or down. The head looks around on top.
- While it is on the right stick neither jumps, sneaks nor aims a teleport,
  and the left stick sends no walking keys (`HandModeFrame::flyCam`).
- Full VR only (the hands' controls); the seated gamepad keeps the engine's
  own fly camera.
- Covered by fly_cam_test, hand_mode_test, config_test; harness flycam PASS
  2026-10-31 07:34 (20261031-073416): forward 1 s 327 units along +y, up 1 s
  331 units, turned 112 degrees, forward again along the new heading
  (+303 x, -124 y); the eye pictures follow (above the ceiling, turned).

## The left stick walks analog, as in Blade & Sorcery - built 2026-10-31

Nadi, 2026-10-31: "mit linkem stick analog steuern statt schritt vor ja/nein
wie in B&S machbar in OBVR?", then option A, "bau a": the push sets the pace,
the direction the heading, the gait follows the push.

- Before, the stick was four keys past `StickDeadZone` 0.4 (vr/HandInput.h
  `StickToDirections`): eight directions, always the full walk.
- The pace is the engine's own gamepad route (read in Oblivion.exe 1.2.416,
  `../OBNG/knowledge/player-movement-pace.md`): the float 0x00B14E58, which
  the player's handler 0x00671620 writes only from a gamepad's stick, scales
  the movement animation's rate (0x005FCAB0), and the walk's step is that
  animation's root motion. OBVR writes it each frame for the push
  (`game/AnalogWalk.h`), so the legs and the step slow together - no feet
  sliding - and puts it back to 1 when the stick is not walking.
- The gait: under `[Hands] AnalogRunFrom` (0.65 of the push past
  `AnalogDeadZone` 0.15, a round dead zone of its own) it walks, the factor
  rising from 0 to the walk's pace; past it, it runs, the factor from walk /
  run (the run's legs at the walk's pace, no jump) up to 1; a band of 0.05
  either side keeps it from switching. The walk and run speeds are the
  actor's own (0x005E3590, 0x005E3750). The stick pressed in, the run toggle
  and swung arms sprint (below, "The sprint").
  (Built first with ArmSwingRun making the push only walk; the sprint the same
  day gave the arms their own job.)
- The run key follows Always Run (PlayerCharacter +0x58B): it is turned over
  while Always Run is on, as the handler walks on the key held then.
- The heading: the octant's keys still go to the game, and the wrap of the
  player's Move (`game/RoomFollow.cpp`) turns their step to the stick's exact
  direction, its length kept - through the character controller as before.
- Not on a horse, not in the fly camera; under a reached container's menu
  too. `AnalogWalk=0` walks as before.
- Covered by analog_walk_test, hand_mode_test ("The analog walk through the
  mode"), config_test. Harness analog-walk PASS 2026-10-31 13:50
  (20261031-135011): the rim 30 degrees right went 68.6 x, 119.2 y in the
  first second (29.9 degrees); half a push walked 71 units in its first second
  at the pace factor 0.63 (the walk 114.5 a second: 72 expected); the rim ran
  at the run's 355 a second (346 in the first second) until a wall.
- Open: the feel in the headset, swimming (the run's bit and the swim speed
  unread; since 2026-11-27 the arms swim by a step of their own, docs/swimming-spec.md,
  and the stick's pace in water is still the engine's), and a real gamepad plugged in at the
  same time (its stick writes the same factor when deflected).

### The sprint - built 2026-10-31

Nadi, 2026-10-31: "dann brauchen wir rennen gar nicht mehr durch stick
reindrücken oder arme schwingen. dann bräuchten wir ja sprinten" - option A,
"10 pro sekunde passt".

- With the analog walk on, the run asked otherwise - the stick pressed in, the
  run toggle, swung arms (`ArmSwingRun`) - is a sprint: the run's legs with the
  pace factor at `[Hands] SprintFactor` (1.4; 1..2, 1 = no sprint, the old full
  run), costing `SprintFatigue` (10 a second) on top of the run's own
  (`vr::StepSprint`, `FatigueCostKind::Sprint`, not made dearer by a two-hander).
  The push alone runs past `AnalogRunFrom`, with ArmSwingRun on too.
- Under one point of fatigue it is spent and runs by the push until 10 are
  back (`kSprintFloorFatigue`, `kSprintResumeFatigue`); it never takes the
  fatigue under half a point itself, as 0 knocks the player down.
- Over 1 the factor cannot go through 0x00B14E58: the player's handler
  0x00671620 clamps it to 1 every frame (`if (1.0 < factor) factor = 1.0`,
  outside the gamepad's branch) - the first harness run wrote 1.40 and still
  ran 355 a second. So OBVR takes the handler's call of the animation update
  (`call 0x005FCAB0` at 0x00672E0D, `ret 8`), chained behind the aim's own
  wrap of the same call (game/AimAtSource.cpp), and hands the sprint's factor
  on there.
- Covered by analog_walk_test (the sprint's flows), hand_mode_test,
  one_hand_two_hander_test, config_test. Harness sprint PASS 2026-10-31 14:15
  (20261031-141546): a run 347 units a second, the sprint 494 (x1.42); with
  SprintFatigue 60 for the test the fatigue fell 109 to 48 in the sprint's
  second, then spent at 0.9 on the way back and ran on. analog-walk again
  PASS (30.0 degrees), arm-swing-run (AnalogWalk=0 now: the digital walk)
  PASS.
- Open: the feel in the headset, the controls card still saying "Pushed in:
  run", and the first start's question about running by the arms.

### The card, the settings and the first start since the sprint (2026-10-31)

Nadi, 2026-10-31: "go 3 4". The controls card says the push runs and the
stick pressed in (or the swung arms) sprints when the analog walk and a sprint
over 1 are on ("Stick: walk, push far to run. In: sprint.", "... Arms:
sprint.", "Other stick in: sprint" on the rings page; `ControlsCardFor`'s
`sprint`). The settings menu has rows for the analog walk, "Run from", "Sprint
speed" and "Sprint fatigue" (Hands: moving) and for "Heads come off", "Blood
at the cut" and "Wound caps" (Hands: people); "Run by swinging arms" now says
it sprints. The first start's page asks "How do you sprint?". Covered by
native_settings_test; the pages not seen in the headset yet, and
`tests/NativeMenuAssetsTest.py` not run (no Python on the Windows machine).

## Open bug, 2026-11-01: fix the water reflections at the tester's place

Nadi, 2026-11-01: "füg in die specs als offene task hinzu das wir die wasser reflexionen fixen, an der
stelle die der tester gemeldet hat". Not started.

- **Where:** the Quest 3 tester's place, the rocky north shore of Lake Rumare by the Talos Bridge's
  west end, a bridge pier close on the right, the city across the water. That is his video of
  2026-10-21, where he says "the reflections are now low-quality and jittery". The harness reaches it
  with `tools/hand-scripts/water-shore-tester.txt` (`cow Tamriel 1 15`, then `player.setpos y 66400`)
  and the `water-margin-100/110/130/160.txt` runs.
- **What is wrong:**
  - With the stable capture (`[Render] WaterReflectionMode=2`) the reflections reset or come back as
    the head turns sideways, up or down. Nadi saw this in the headset on 2026-10-22: "artifakte bei
    reflexionen. diese resetten oder kommen erneut".
- **Today:**
  - Since beta 6 the reflections are off by default (070ca9a). `WaterReflectionMode=1` gives the
    static colour, so the water mirrors nothing.
- **Ruled out:**
  - The capture's edge. W1 in the headset (`WaterCaptureMargin` 1.3 and 1.6, hot reloaded, both
    reached the capture according to the log) changed nothing (docs/water-shimmer-plugin-spec.md,
    "The capture's margin measured").
- **Suspected cause (derived from the code, not measured):**
  - The capture turns with the head (`WaterCaptureFollowsHead=1`, BuildHeadIndependentWaterCamera).
  - So every head movement renders the reflection from a new angle into the engine's small target,
    and its texels land elsewhere on the water. This is the same kind of fault as the leaves and the
    distant trees, which faced the view.
- **Next step (free):**
  - Test `WaterCaptureFollowsHead=0` with `WaterCaptureMargin=2` in the headset at that place, with
    small head turns only.
  - Calm reflections there name the head-turned capture as the cause.
  - The fix then depends on the result. One route is a capture anchored to the body or the world
    instead of the head (Nadi's idea of 2026-10-22). Its cost can only be estimated once the cause is
    measured.
- **Separate:** the waves' own flicker and shimmer, which vanilla has too, stays with
  docs/water-shimmer-plugin-spec.md.

### Measured and fixed, 2026-11-02

Nadi, 2026-11-02: with the reflections off (the waves alone) the water is perfect; with them on
it is fine in shallow water and flickers and "resets" under the head's movement in the deep lake at
the tester's place.

- **Read first (Oblivion.exe, `../OBNG/re/export/rea-all/functions/0x49bef0.c` and the bytes):**
  WaterManager::RenderReflections 0x0049BEF0 makes the reflection map as a 256 x 256 rendered
  texture - `push 0x100` at 0x0049BFAE (`68 00 01 00 00`), the size handed to the renderer's
  create-by-size 0x007C2420; TES Reloaded writes its ReflectionMapSize to the same 0x0049BFAF
  (Hooks.cpp line 186). The first hypothesis was that the map's texels, ten eye pixels wide, re-quantise
  the reflected shore at every small turn. Built for it: `[Render] WaterReflectionMapSize=1024`
  (render/WaterReflectionMap.h, every flow in water_reflection_test; 0 keeps the engine's 256; the
  first capture of a session logs "Water reflection target: N x N texels").
- **Measured (the harness, four runs 15:28 to 16:00):** `water-turn-jitter.txt` (1024) against
  `water-turn-jitter-engine.txt` (256): the head still for thirty frames, then `head spin 0.1` (a tenth
  of a degree a frame) for thirty, the right eye at every frame (`[Debug] EyeDumpFrames`, half size),
  `toolswater-turn-jitter.ps1` reading the far shore's reflection (the box x 214-700, y 500-620 of the
  half-size picture): the difference between frames in a row after the best horizontal shift. The land
  moved one pixel every frame, evenly. **The reflection stood still for four frames and jumped on the
  fifth - at the same frames (f05, f09, f14, f18, f23, f27) in every run, with the map at 256 and at
  1024, with the waves running and with them all but stopped (`sgtm 0.01`).** So the map's size was not
  the reset. `[Debug] WaterCaptureTrace` then showed the capture camera's heading advancing evenly
  every frame, but the player's feet dropping 0.6 to 1.0 units at exactly those frames (-6.28, -6.82,
  -7.52, -8.17, -8.80, -9.44, -10.48), and the engine's eye-position constant (c9) and the camera's
  base with them. The Move trace (game/RoomFollow.cpp) showed why: the engine calls the player's Move
  every frame with a zero step, and the feet moved only in the frames OBVR's room follow had a step
  pending - the synthetic head's turn moved its lead 0.016 units a frame, under the follow's 0.05-unit
  floor, so a 0.05-unit step went out every four to five frames, and at every such Move the engine
  re-grounded the player on the rocky shore, 0.7 units lower each time. The reflection of the near
  shore, mirrored about the water, shows a camera 0.7 units lower as a jump; the land at distance does
  not. `water-turn-jitter-nofollow.txt` (RoomScaleBody=0): the feet still, no jumps.
- **Fixed:** `[Hands] RoomScaleStart=2` (vr/RoomFollowLogic.h, RoomFollowState): the body walks after
  the head only once the lead passes two units (2.8 cm), then every frame until it has caught up; a
  sway, a breath or the tracking's wander stays a camera offset and never moves the player. Every flow
  in room_follow_test (TestStart) and config_test. With it both scenarios PASS 16:17 and 16:19: the feet
  at one place through all thirty turning frames, the far-shore band without a spike (256: mean 5.1 over
  the still run's 4.6; 1024: 6.7 over 5.9 - the reflection re-rendering under the turn, evenly).
- **Kept:** the 1024 map, for the reflection's sharpness (the tester's "low-quality", 2026-10-21); it is
  not the reset's cure. `WaterReflectionMode` stays 1 (the static colour) until Nadi has seen mode 2
  with the fix in the headset.
- **Open:** the headset; whether Nadi's own case is the same mechanism (his head moves, the follow
  steps, the ground under him is uneven) - the harness reproduced it on the tester's rocky shore, and
  flat ground would re-ground the player by nothing; a 0.7-unit drop per step on that shore says the
  character controller's ground probe sinks the player a little at every move there (unread). The fill
  cost of the 1024 map (unmeasured). The 2048 map under native Direct3D 9 (unverified). The same
  mechanism may be avolpe's stick-walk judder of 2026-10-16 only if the walk's steps also arrive in
  bursts - not measured.
- **Confirmed in the headset (Nadi, 2026-11-03, Windows):** the water and its reflections behave as
  expected. What stays open is the next bug.

### Several samples a texel for the reflection map (built 2026-12-02, not run in the game yet)

Nadi, 2026-12-02: with the map at 1024 texels a side the reflected walls' edges at Anvil crawl under a
head turn; 2048 stops it and costs 0.4 to 3.2 ms of GPU time facing the harbour
(docs/performance-spec.md, "The water's reflection map at Anvil's harbour"). Asked for: the same at 1024.

- **Proposed first, not built:** reading the map with four taps in the water's pixel shader. The map
  holds one sample a texel, so four taps blur an edge's staircase and the edge still moves a whole
  texel a step (derived, not measured).
- **Built:** `[Render] WaterReflectionSamples` (0 the default; 2, 4 or 8; read at every capture). While
  the engine's reflection render runs (WaterReflectionHook.cpp, both of its paths), the SetRenderTarget
  hook answers the map's surface with a multisampled surface of the map's size and a D24S8 depth buffer
  of the same samples (render/WaterReflectionStandIn.cpp; the decisions in
  render/WaterReflectionMsaa.h). The engine's SetDepthStencilSurface calls are held back meanwhile - a
  new hook on device entry 39, set at the first stand-in - and the last one is handed on afterwards.
  When the engine binds its next target, or its render ends with the map still bound, the stand-in is
  resolved into the map with StretchRect, so the water's shader and the stable capture's copy read the
  engine's own texture. D3DRS_MULTISAMPLEANTIALIAS is turned on for the capture where the engine has
  it off, and put back.
- **Refusals, each leaving the engine's own render:** a stand-in the device will not make, bind or
  resolve is logged once and not asked for again for that map and sample count; a map that is
  multisampled already is left alone; one surface a reflection render has the stand-in (the first),
  so a second target of another size cannot have it made anew twice a frame; outside the reflection
  render nothing is answered differently (two flags read a SetRenderTarget call).
- **Tested:** `water_reflection_msaa_test` (25 checks, every decision); `water_reflection_standin_test`
  on a real Direct3D 9 device (47 checks; RTX 4090, Windows' own d3d9 and the game's DXVK 3.1.1 beside
  the test): a slanted white triangle on black in a 64-texel map has 1462 white texels and none in
  between with one sample, 1399 white and 122 in between with four; the engine leaving the map inside
  its render and after it, the map bound twice, another target between and before, the render state
  off, and the three refusals by patched device entries.
- **Measured in the game, 2026-12-02 evening** (the harness on Windows with the real SteamVR, RTX 4090,
  DXVK 3.1.1; OBVR.dll MD5 36341ed0... and, for the maps, 3fdacfa8...):
  - *The engine's render takes the stand-in.* Every run with the key logged one candidate target, "a
    stand-in of 1024 x 1024 texels with 4 samples each made for the map (format 21, depth D24S8)" and
    "the capture rendered with 4 samples a texel and resolved into the 1024 x 1024 map"; no refusal in
    the six runs with the key.
  - *The map's edges* (`water-map-edges-*.txt` at Anvil's harbour, the map written with
    `[Debug] WaterCaptureTrace`, read with `tools/water-map-edges.ps1`; a texel is on an edge when its
    two neighbours across it differ by 150 grey units or more of 765, and between when it is a quarter
    of that away from both):

    | map | samples a texel | texels on an edge | of them between |
    | --- | --- | --- | --- |
    | 1024 | 1 | 6131 | 72 (1.2 %) |
    | 2048 | 1 | 12830 | 207 (1.6 %) |
    | 1024 | 4 | 6129 | 1659 (27.1 %) |

    One sample a texel is a staircase at either size - 2048 halves the step and sharpens the picture,
    it does not soften the edge. Four samples soften the edge and leave the picture at the 1024 map's
    sharpness (the same cut of the three maps enlarged shows it: a roof's edge and a hill against the
    sky). Whether the softened edge at 1024 crawls less under a turning head than the 2048 map's finer
    staircase is derived, not measured: the frame-to-frame measure at the lake
    (`water-edge-crawl-*.txt`) does not tell the three apart, the waves' own change is several times
    an edge's texel step (docs/hand-script-harness.md). The headset decides it.
  - *The cost* (`perf-anvil-water-*.txt`, six runs in turn, docs/performance-spec.md): on the harbour
    8.41 and 8.68 ms of GPU time at 1024, 8.95 and 9.44 ms at 2048, 9.16 and 9.34 ms at 1024 with four
    samples. The samples cost what the bigger map costs, about 0.65 ms; they buy no time.
- **Decided by that:** the default stays 0. The samples are no cheaper way to the 2048 map's result;
  they are a different picture at the same cost (soft edges at 1024's sharpness against sharp, finer
  steps), and 2048 is the one confirmed in the headset. Not measured: two samples, and the samples on
  top of the 2048 map (the fill of both together).
- **Still open:** leaves and grass in the reflection gain nothing - their edges are cut by the alpha
  test inside one colour a texel. A device reset is not handled: the stand-in's surfaces are in the
  default pool, like OBVR's other surfaces on the game's device. With OBNG's stereo route in the same
  game the runs above passed (OBNG.dll loaded as deployed); no picture of the headset's own was taken.

## Open bug, 2026-11-03: water far away still shimmers a little (Nadi)

Nadi, 2026-11-03, in the headset after the reflection fix: the water and the reflections are fine,
only the very distant water still flickers somewhat - "notiere zum fixen später". Not started, nothing
measured: which water (the far lake surface, the LOD water, the reflection on it), whether it moves
with the head or with the head still, and whether the flat game shows it too are all unknown. First
step when picked up: a still-head frame series looking out over open water (the `grass-flicker.txt`
way, both eyes), the difference picture saying whether it is the edge of distant geometry, the
reflection map's own aliasing at a grazing angle, or the water's normal map shimmering. Cost unknown
until that is measured.

## Open bug, 2026-11-02: the grass flickers (Nadi, after the water fix)

Nadi, 2026-11-02 evening: "nun ist mir noch aufgefallen dass grass flickert. vll ähnlicher bug?
... auch bei stillem kopf, eher nah vor mir, da entferntes gras eh ausgeblendet wird. aber eig alles
gras".

- **Not the water's bug:** that was the body's step bursts under a moving head, fixed by
  `RoomScaleStart`; the grass changes with the head still and the feet at one place
  (`grass-flicker.txt`, the Move trace unchanged).
- **Measured (`grass-flicker.txt`, 2026-11-02 21:29, both eyes at every frame):** with the head
  still the tall flowering grass by the path changes 17.4 grey units a frame, the lawn and the wall
  0.6; the difference picture lights the blades' and the leaves' edges, nothing else. That is the
  engine's wind on the grass (fGrassWindMagnitudeMax 125) drawn with an alpha test and no
  anti-aliasing of the alpha edge - the same class as the leaves' shimmer that FoliageAA treats
  (docs/water-shimmer-plugin-spec.md names the class; FoliageAA's coverage was switched off for grass
  and hair on 2026-10-08, "[Coverage] Enable Default 0 (Haare/Gras wieder Vanilla)").
- **Not settled:** whether the dual pass adds to it. The Stereo=none control (`grass-flicker-mono.txt`,
  the back buffer written at every frame) looked along the wall instead of at the grass, since the
  synthetic head's yaw maps differently without the dual pass; the heading that shows the grass in
  that mode is not found yet. The eyes are filled by StretchRect from the back buffer
  (render/EyeMirror.cpp), so both modes carry the same iMultiSample resolve.
- **Built, 2026-11-03 (FoliageAA, "Grass supersampled like the leaves"):** FoliageAA draws every grass
  draw in passes as the leaves, the grass vertex shaders known by their constant table (ModelViewProj
  at c9 in all 48 vanilla builds), the grass shader's own alpha cut evaluated at each sample.
  Measured with `grass-flicker.txt` at 08:09: the tall grass 9.2 grey units a frame (17.4 before),
  the lower picture 2.2 (4.2). What is left is the wind's real motion of the blades and the aliasing
  of a 4-sample target with one sample a pass; 8x antialiasing in Oblivion.ini with Passes=8 would
  halve it again at the fill cost. Deployed on Windows; the headset's word and the frame rate in a
  grassy place are open. The earlier fix path, for the record: FoliageAA's supersampled alpha passes
  for the grass shaders as for the leaves - a plugin of its own, flat too. Cost: medium (the grass shader's recognition, the same
  8-pass draw with c0-c3 shifted; the fill is grass times the passes, which is far more screen than
  leaves - 4 passes may be the budget). A cheaper knob with less effect: a smaller
  fGrassWindMagnitudeMax, which slows the motion but leaves the edge aliasing.
- **Confirmed in the headset (Nadi, 2026-11-03, Windows):** the grass no longer flickers with
  FoliageAA's grass supersampling. Closed; the frame rate in a grassy place stays unmeasured.

### The headset turning the view only (built 2026-11-03)

A Nexus user's request (2026-11-02): the mouse and the stick turn and tilt the
view and the aim, the headset turns and tilts the view on top of that but not
the aim - the crosshair the reference point the head looks around, in third
person the character. `[Look] HeadTurnsViewOnly` (default 0; settings row
Looking, "Headset turns the view only"), seated only, with `HeadLook=1`.
- On, `HeadTurnsViewOnlyStep` switches AimFollowsGaze, AimAtSource and
  BlockVerticalLook off (the three that hand the aim to the head) and logs it.
- The view is not base * head: with the mouse's tilt in the base a turn of the
  head about the tilted up axis tips the horizon (the 2026-09-07 headset
  report). `camera::FreeAimView` takes the head apart into turn, tilt and
  roll and lays them on the base's turn and tilt, the tilts added and held at
  89 degrees: the horizon level, the head's roll its own.
- The crosshair hangs along the aim seen from the head (`AimInHeadset`,
  `AimQuadMatrix`, `CrosshairLayer::SetAimPlacement`); the engine's pick goes
  along the aim, not the view, so what the crosshair is on is what is
  activated.
- free_aim_test, config_test. Harness head-turns-view-only PASS
  (20261103-162126) [M]: the head 45 left - the view 45, the aim 0, the
  crosshair at 0.71 0 -0.71; the head 30 down - the view -30, the aim level,
  the crosshair 0.5 up; the mouse 20 down with the head 30 left - the view 30
  and -20, the aim -20. headlook-on and headlook-off PASS unchanged.
- Open: the headset (the crosshair's placement and the feel); third person
  not run in the harness.

## Open bug, 2026-11-06: lockpicking is finicky with its panel made larger (a tester on Discord)

A tester: "lock picking is very finicky when you increase the lock picking UI".

Measured 2026-11-06 (`tools/hand-scripts/lockpick-trace.txt`, `[Debug] LockpickTrace`,
`tools/lockpick-trace.py`; run `artifacts/hand-script/lockpick-trace/20261106-141035`;
the lock's menu as a plain menu in front of the head, `[Look] ContainerInWorld=0`,
`[Render] MenuScale=0.9`, the game's own lockpick_menu.xml). The minigame is the
mouse's, and the laser's cursor does not fit it:

- **The pick does not go where the beam points.** Which tumbler the pick stands under
  follows the cursor's distance from the screen's middle, a band of about 156 units a
  tumbler - three times the 51 units a tumbler is drawn wide. Going right the pick went
  from the third tumbler to the fourth with the cursor 102 units right of the middle
  and to the fifth at 258; coming back, at 241 and 67. The fifth tumbler is drawn 68 to
  119 units right of the middle: a beam on it leaves the pick under the third or fourth.
  Only the middle tumbler is under the beam that selects it. With the mouse nobody sees
  this - the game shows no cursor in the minigame.
- **The push is a movement, not a place.** Each step of the cursor upward (27 pixels of
  the layer's 1444 in the run) threw the pick up 38 units and let it fall back, whatever
  the cursor's height; steps downward did nothing. A beam that drifts upward pushes.
  How small a rise still pushes was not measured (a pixel of jitter did not).
- The first lock of a save brings the game's own tutorial box (a GenericMenu, "Continue")
  over the minigame; the pick stays until it is clicked away.

Not measured: the default way - the minigame as the panel over the chest
(`ContainerInWorld=1`, `ContainerPanelScale` 0.6) - and what a larger panel or `MenuScale`
changes. The cursor is counted in the layer's pixels whatever the quad's size, so the
bands should stay the same in units and grow with the panel in metres (derived, not
run). A UI mod's lockpick_menu.xml has other numbers.

Built 2026-11-06 (Nadi: the beam chooses, and the sticks "wie erwartet" instead of
buttons): `[Hands] LockpickByHand`, default on, Full VR (`vr/LockpickLogic.h`,
`camera/hands/Lockpick.h`). While the LockPickMenu is on top the game is not given the
beam's pixel but a cursor made from the tumbler chosen:

- the beam chooses the tumbler it is on (the nearest when beside them) each time it
  comes onto another one; a stick flicked left or right - either hand's - steps one
  tumbler from there; the cursor goes to the middle of that tumbler's band (170 units
  a tumbler: the 51 between two over the three tenths the pick moves for the cursor);
- the cursor's height rests a little over the buttons' row whatever the beam does, and
  a stick pushed up raises it 24 units for six frames - the push. The cursor goes down
  to its rest at once and up to it a pixel a frame: taken up at once from where a click
  on Close or on the tutorial's Continue had left it, it threw the pick up and the pick
  stuck under that tumbler for two seconds (run 144333); a rise that slow pushed
  nothing. A click is held back while the cursor is still on the buttons' row;
- the trigger is the click that secures; with no beam on the menu either hand's
  trigger past 0.7 is, and the cursor's mouse steps go out without a beam
  (`HandModeResult::cursorMade`) - the pick followed the written cursor alone not at
  all, it follows the engine's own cursor the mouse steps walk (run 143257);
- on the buttons' row (from 30 units over the exit button down) the beam's own pixel
  goes to the game.

Harness, 2026-11-06, both PASS:
- `tools/hand-scripts/lockpick-by-hand.txt` (run
  `artifacts/hand-script/lockpick-by-hand/20261106-145110`, the minigame as a menu in
  front of the head): the tutorial's box clicked away - nothing rose; the beam on the
  fifth, first and third tumbler - the pick under each; the right stick right twice -
  the fifth; the left stick left four times - the first; the beam off the menu and a
  flick - the second, and the trigger's click sent; a stick up - the pick rose 39
  units, twice; the beam drifting up and down on a tumbler - nothing rose; the beam and
  the trigger on Close - "lockpick_exit" clicked, the menu closed.
- `tools/hand-scripts/lockpick-by-hand-panel.txt` (run
  `artifacts/hand-script/lockpick-by-hand-panel/20261106-144707`, the default way: the
  minigame as the panel over the chest, the two settings switched in the running game
  after the tutorial's box): the panel up, nothing risen as it came; the sticks alone -
  the pick under the fifth, the first, and pushed 38 units.

A secures as well, 2026-11-14 (a tester on Beta 8, which had the vanilla minigame
under the beam and the trigger: "the picking minigame would work better if you used A
to open the lock instead of trigger"): either hand's A held is the click
(`vr::LockAClicks`), with the beam on the menu or without; the trigger stays. A pulled
trigger moves the hand that holds the beam, a pressed button hardly does (a guess at
why A felt better, not measured). In a menu A is otherwise only the inventory's drop
(`vr/DropPress.h`), so nothing else takes it here. The tutorial card 70, the settings
row and OBVR.ini say "the trigger or A". `lockpick-by-hand.txt` presses the right and
the left A with the beam on the fifth tumbler and counts three clicks on the
background (the trigger's and the two A's).

Open: the headset; a whole lock opened (pushed, secured at the top, all five) was not
run; on the panel only the sticks were run, not the beam (the cursor's pixels are the
same layer's, so the tumbler under the beam should hold - derived), and with a lock
opened by reaching the reaching hand has to stay at it; a UI mod's
lockpick_menu.xml (other tumbler places are read from its tiles, another gear than
three tenths is not); the left trigger takes the beam over to the left hand as on
every menu.

## Beta 8 report, 2026-11-06 (a Quest 3 tester): measured 2026-11-08

- **Pressed against a wall, the body ran along it** - fixed (dcf063f), see next-up.md section 6.
- **Kick on B** - `OBVR_Controls.ini` [Buttons] (7bf6861) lets it be moved; the defaults stay.
- **The horse: "the camera shifts sideways during ascents or descents"** - not reproduced.
  `horse-ride-slopes.txt` (mount, gallop, turns on the left stick, the head turned 45 degrees,
  dismount; `tools/riding-trace.py` now prints the eyes over the horse in its yaw frame and their
  sideways step a frame) and the climb of 2026-10-23 (up to 18.3 degrees nose-up): the eyes'
  sideways place over the horse spans 2 to 5 units in every phase (the stride's bob), at most
  0.4 units a frame; the node's roll reads 0.0 throughout. What does move on a slope is forward:
  the eyes ride the node's pitch about its origin at the ground, 59 units back of the horse's
  place at 18 degrees (the engine's own rider leans the same way; the camera in the node's frame
  holds). Seen with the head turned that backward shift is a sideways one. The priory's yard
  stops the horse after a few hundred units (2026-11-08 runs 16:58, 17:04: the turns took, the
  climb did not), so a steeper and longer ride needs another place. Open: whether the tester's
  shift is this pitch ride (fix option: the eyes held upright over the saddle point instead of
  turned with the whole node - small, RidingBase) or something unmeasured.
  **Built 2026-11-10: the eyes upright over the seat**, always (no switch, decided the same
  day; `camera/RidingBase.h` UprightFrameOf, UprightOverSaddle and StepRidingBase with a saddle;
  `camera/RidingView.cpp`, moved out of CameraHook.cpp). The seat is the rider's own pelvis -
  "Bip01 Pelvis" of the first-person skeleton the engine hangs under the horse's ActorParent bone,
  read in the node's frame every frame: 124 to 138 units over the node on the priory's hill, where
  the ActorParent bone itself stands at 52 to 67, inside the horse's body and too low to stand
  upright over (an upright over it would put the eyes as far ahead of the seat uphill as the old
  ride put them behind). The saddle rides the tilted body; the eyes' offset from it is turned by
  the heading alone (the forward laid level, the right when the nose is straight up; the node's
  scale kept), coming upright over half a second from the mount and going back over the same
  when the seat cannot be read. The stride's settle and HorseBob stay as they were. Unit flows
  (`riding_base_test`): the level unchanged, up and down 8 to 40 degrees, rolled 15 and 30 each way,
  both together, the nose straight up, a scaled node, a collapsed or NaN node, the mount on 18
  degrees (under a unit a frame while it comes upright), the seat lost and NaN, the seat's settle
  and snap, another horse, the reset, a bad frame time. Harness: `horse-ride-incline-priory.txt`
  (the ride of horse-ride-slopes.txt; its contrast run of 16:39 was made while a switch still
  turned the upright off, the old code's path), read with
  `tools/riding-inclines.py --uphill 315` - the rides sorted by the heading the horse reached
  against the hill's uphill, each one's eyes over the seat against the level frames' (forward and
  sideways in the heading's frame). 2026-11-10 16:36 upright: up (pitch to 15.6), diagonally up to
  the right (to 23.3), across (-11.4 to 5.2), diagonally up to the left - median 1.1 to 1.8 units
  off the level, p95 2.7 to 4.1: PASS. 16:39 turned with the body: up (to 20.2) 14.7 back
  (p95 18.2), across 9.3, diagonally 5.4 to 6.9 (p95 to 16.6) - 4 of 5 rides over the bounds.
  The node's roll read 0.0 on every frame of both runs: the engine pitches the horse with the
  ground and never rolls it, so across a slope the horse stands level sideways and there is no
  roll to stand upright against (the roll's flows are covered by the unit tests alone).
  **Open (harness): the steep slopes.** Oblivion.esm's LAND heights (read 2026-11-10) give
  consistent slopes of about 9, 17, 26 and 35 degrees 1 to 4 km east of the priory (-54445 90169,
  -53037 87737, -52589 89529, -50989 89913), but the harness cannot set the horse there: every
  console line on the horse - by form ID (0002008C.setpos, .moveto, prid 0002008C) or by its
  editor ID (WeynonHorsePlayer.setpos, .moveto) - leaves its place as it was (probe 2026-11-10:
  the player moved to the horse after each line found it where it had wandered), and a mounted
  horse takes neither the player's setpos nor a setangle. The priory's hill reaches 23 degrees
  of the node's pitch (on a hill whose ground climbs 8 to 11 degrees - the horse's pitch is its
  own, more than the ground's). A ride from the priory to the steep slopes on the stick, or a
  save made on them, would close it. Headset open.
  **Nadi in the Windows headset, 2026-11-10: "fast perfekt"** - but looking left or right on the
  horse turned the body on the saddle with the head, and it went through the horse. **Built
  2026-11-10: the body faces the horse** (`game/BodyTorsoLogic.h` TorsoTurnWanted: on a horse the
  torso is not turned after the head; the head turns alone). Harness `horse-ride-look.txt`, read
  with `tools/body-motion.py <run> --facing ...` (the body's world yaw at each mark): see
  player-body-spec.md, round 6. The holster places' frame (vr/BodyFrame.h) is not turned to the
  horse yet. Headset open.
  **Planned, later: horse combat** (Nadi, 2026-11-10: "später horse combat enablen") - weapons,
  blocks and strikes from the saddle; not built, nothing measured for it yet.
- **The Deceiver's Finery invisible** - not reproduced. `finery-views.txt` and
  `finery-views-nobody.txt` on both harness saves (a woman; a male Altmer as the tester's),
  2026-11-08 17:14 to 17:18, eye pictures (`Debug.EyeDump`): with `[Body] Visible=1` the shirt is
  on the body looking down, on the arm, and whole in third person; with `Visible=0` only the
  hands are left in first person, the shirt in third person. The tester switched every Body row
  off in beta 6 (his picture of the Body page): asked of him whether "Your own body" is still off.
  **Checked by OBVR itself since 2026-11-12** (`[Debug] WearCheck`, game/WearCheck.h, harness
  `finery-checks.txt`): at each mark the hands drawn a side with their fingers, every shape of each
  worn item shown and drawn (read from the renderer's draws, render/DrawnShapes.h) on the body and
  on the paperdoll, and the paperdoll's crown and soles in the menu's view. Green on both saves
  and with the Windows mod list (the Finery every shape drawn looking down, with the hands up, in
  third person and on the paperdoll; one hand a side, five fingers); red with `[Body] Visible=0`,
  where the Finery's trunk is not drawn in first person - the tester's likely setting. Still not
  reproduced: the check runs at a hand script's marks only, so not in the tester's game; his
  setting and his mod list are still the question.
  **Beta 9 (artemis, 2026-11-19): "The deseivers'e outfit remains invisible".** So the check
  runs in the player's own game now: with `[Debug] WearCheck=1` and no hand script, 10 s into
  the world, then every 60 s, and at each opening of the player's menus (inventory, stats, magic,
  map; the paperdoll drawn beside each page), at most 12 a run, each with the `[Body]` settings
  it ran under (game/WearCheckLogic.h StepWearCheckClock, PlayerMenuOnTop; game/WearCheck.cpp
  StepWearCheck from the present). A menu check is judged five presents after the opening; with
  the world paused behind it the body and the hands are not judged (said so in the log). Harness:
  `finery-checks-player.txt` PASS, FAIL on the build before; `finery-checks-player-control.txt`
  (Visible=0) logs the shirt 0 of 3 on the body. **Next:** the tester runs with
  `[Debug] WearCheck=1`, wears the Finery, looks down and opens the inventory once, and sends
  OBVR.log - the lines "Wear check ... [Body] Visible=" and "item ... on the body" answer it.
- **The view beside the head after a load, a dismount, a feed, a chair, a knockdown** - the
  engine's own third person, measured. `MarkEyes` logs the body's head (the face's world bound
  centre) against the eyes at every mark; `view-offset-events.txt`, `chair-sit-view.txt`,
  `vampire-feed-view.txt`, `horse-dismount-view.txt` mark every quarter second. Standing: 6
  units level. Chair: the sit-down and the stand-up each switch the engine to third person for
  about a second - the eyes 162 to 222 units off the head, back to 13 and 4 at the switch back.
  The paralysis fall: third person for the whole fall and the getting-up, 75 units at once,
  growing to 187, back to 6 at the switch (8.5 s). A load and a coc: no switch, 6 units
  throughout. The feed and the dismount runs of 17:3x missed their event (the known flakes:
  the feed's box, the mount); the dismount's third person was measured 2026-10-20 (frames 6817
  to 6962). So the "shift" is the third-person camera the engine takes for these animations,
  not a lag of OBVR's. Fix options were (a) the eyes at the body's head through it, (b) a fade.
  **Every engine third person, both option states (Nadi, 2026-11-11).** The moments, from
  Enhanced Camera 1.4b's own hook sites (docs/vr-modding/ecosystem-and-prior-art.md; it turns
  each into a "fake first person") and OBVR's measurements, each with its harness pair
  (`tp-<moment>-on.txt` with `FirstPersonAnimations=0`, `-off.txt` with 1; the weather pinned;
  read per mark by `tools/third-person-moments.py`: the moment's marks, the mode, the eyes'
  distance from the body's head, the vignette's alpha, first person after):
  | Moment | Enhanced Camera | Scenario pair | Trigger |
  | --- | --- | --- | --- |
  | sitting down on a chair or bench, getting up | 0x0066C63D "chair" | tp-chair | A on Aelwin Merowald's chair, Weye |
  | the paralysis fall and getting up | 0x0066C63D "paralysis" | tp-fall | `player.setav paralysis 1`, then 0 |
  | the fatigue collapse and getting up | 0x0066C63D "fatigue knockout" | tp-fall | `player.forceav fatigue -100`, then back |
  | the mount | 0x0066CEEE | tp-horse | A on the Priory horse 0002008C |
  | the dismount | 0x0066CF5D | tp-horse | A while riding |
  | a vampire's feed on a sleeper | 0x0066CCBD | tp-feed | PCVampire 4, A on the sleeper in TestVampireInterior |
  | the player's death | 0x00600BCC | tp-death | `player.kill`; its own view (DeathViewStill) in both states, never the eyes in the head |
  Not moments (read or measured, no scenario): the dialogue (SetDialogCamera answers "third
  person=0" every call, dialog-noforce.txt 2026-10-20); a special idle on the player (Enhanced
  Camera handles it in first person, 0x00472EA0 - vanilla's PickIdle/PlayGroup change no view,
  measured 2026-10-20); the lockpick and the other menus (no camera switch). **Test gap:**
  sleeping in a bed - Enhanced Camera names no bed site and the player gets the Rest menu
  without a lying animation (derived, not run: no bed reference picked for a scenario yet);
  the knockdown by a blow or a shove takes the knock state as the paralysis does (same code
  path, not run on its own); the idle camera's vanity spin is third person by the game's own
  timer (fAutoVanityModeDelay), not an animation - not covered by the option.
  **Run 2026-11-11, Linux headless, DLL 3f973d98 (the eyes' distance from the body's head at
  the marks inside the moment; vignette 0.70 at every such mark in both states):**
  | Moment | ON (third person) | OFF (eyes in the head) |
  | --- | --- | --- |
  | chair: sit down, get up | PASS, 141 to 226 units | PASS, 10 to 15 |
  | paralysis fall, fatigue collapse | PASS, 278 | PASS, 5 |
  | mount | PASS, 133 to 162 | PASS, 4 to 19 |
  | dismount | PASS, 301 to 327 | PASS, 5 to 10 |
  | vampire feed | PASS, 83 to 197 | PASS, 7 to 21 |
  | death | PASS, own view, no eyes in the head | PASS, the same |
  First person again after every moment in both states (8 to 9 units). Fixed in the scenarios
  on the way: the feed's player 80 units off the sleeper (at 110 the pick read 156 units, past
  iActivatePickLength 150, and A fed no one - both states, twice); no weather pin there (an
  interior). Flaky, not the option: tp-horse-on once found no horse under the crosshair (pick
  00000000 at "aimed", 1 of 2 runs). The feed's end lags the head by up to 21.2 units (the bob
  damped at 0.08 s, feed-18), inside the reader's 25.
  **Built 2026-11-10 (Nadi, after the Windows headset run: "vignette, default an, und auch die
  option ... zu 3rd person zu wechseln, default off"):** `[Look] AnimationVignette` (default 1)
  and `AnimationVignetteStrength` (0.7, a first guess): black edges at the snap vignette's
  radius over the engine's own animations, in either view, faded in over 0.2 s and out over
  0.4 s (`vr/EngineAnimViewLogic.h` `EngineAnimMomentHeld`, `StepAnimVignette`; the layer in
  `camera/EngineAnimView.cpp`, warmed hidden at the first world frame). The third-person option
  is `FirstPersonAnimations=0`, its INI comment now says so. All three are in the settings
  menu under Comfort since 2026-11-11 (ui/SettingsPartView.h, after the table's split
  a47f13b): "Game's animations from your head" (off: third person), "Animation vignette" and
  its strength. Harness: chair-sit-vignette.txt and
  chair-sit-third-person.txt. Open: the headset - the vignette's strength, and whether third
  person for a chair is comfortable at all.
  **Built 2026-11-08, option (a) (Nadi: "go 5a"):** `[Look] FirstPersonAnimations` (default 1,
  INI only - SettingsList.cpp is at its size ratchet). `vr/EngineAnimViewLogic.h`: wanted in
  the engine's third person when the sit/mount bytes are set, sitting down or getting up
  (state 3 or 5) or knocked down (knock state over 0); not for a third person with none of
  these (the POV key, a mod), not dead, not without a headset; held on after the reasons go
  while the third person lasts, half a second at most (the get-up's bytes clear one frame
  before the engine's switch back - the first run showed that frame at 162 units). The eyes 5
  units under the face's centre, the animation's bob damped (0.08 s), a jump over 60 units
  taken at once. `camera/EngineAnimView.cpp` puts the camera there before the headset's offset,
  hides the head from the draw (`HidePlayerHeadForThisDraw`, as ShowPlayerBody does) and drops
  the chase camera's height for a pitched look (75 units at a 35-degree bow). engine_anim_view
  test (27 flows), config_test. Harness on 31ef3ad7: chair-sit-view PASS - the sit-down 1 to 5
  units level from the head, the get-up 3 to 7 (before 162 to 222); view-offset-events PASS -
  the fall 0.5 to 7 level, the getting up 0.3 to 8 (before up to 187); load and coc unchanged
  at 6; eye pictures of the fall from the head's height down to the floor, no head parts in
  view. Not run on it: the feed and the dismount (their scenarios' flakes); they set the same
  bytes. Headset open: the bob of the animations (sit-down and fall) in the headset.

## Open bug, 2026-11-10: a hand floating high and ahead with the right hand at the shoulder

Nadi, Windows headset (DLL around a58ce5c5): raising the right hand to the shoulder showed a
hand floating high up and far in front, above him. Not reproduced: `hand-shoulder.txt`
(Linux, headless, 2026-11-11 10:25, DLL 783f1291; the harness save's character) - the right
hand in front, rising, at the shoulder, behind it, above the head and at the shoulder with
the head bowed: both first-person hand bones 0.0 units from where their controllers put
them at every mark ("Hand bones: at the mark"), no stray hand in the eye pictures. Not
covered: a male character (since 7296d37 its hand "Foot:handRM" is shown again; before it was
hidden, so the hand seen then was not that one), the Windows mod list, the session's own log -
the newest Windows log is of 22:20, before that DLL. Cheapest step: Nadi's OBVR.log of that
session, or the scenario on a male character.

## Built 2026-11-11: a script's GetMousePos reads the interface cursor (LINK's sliders snapped back)

Nadi (2026-11-11, Windows headset): "in LINK mod menü war es schwierig einträge
mit dem laserpointer zu ändern. wenn ich einen schieberegler bewegte dann
sprang er nach paar s wieder zurück".

- **Read, LINK++'s own script** (LINK.esp, `LINKMenu1011OnDragging256HorizontalFunctionScript`):
  every OnDragging of a mod-config slider sets the slider's value from
  `GetMousePos x * (960 / iSize H)` (`user5` written -999999, the value, 0),
  then `LINKUpdateSliderValueStringFromSettingKeyFunctionScript` stores the
  slider's `user7` as the setting. The slider itself is the engine's own
  horizontal scroll (`horiz_floating_scroll.xml`, marker id 6), dragged by the
  engine's cursor.
- **Read, xOBSE** (llde/xOBSE, `Cmd_GetCursorPos_Execute`, via deepwiki):
  GetMousePos is user32's `GetCursorPos` - the operating system's cursor in
  screen pixels, not the game's.
- **Derived, the cause:** in the headset nothing moves the operating system's
  cursor - the laser and every drag move the engine's interface cursor
  (game/MenuCursor.h) - and the 2D believes a raised screen size besides
  (render/UiScreenSize.h). So LINK's handler kept writing the slider to the
  desktop mouse's resting place, under LINK's mapping a place that has
  nothing to do with the knob: the knob followed the laser through the
  engine's drag and was set back by the script. Not measured in the headset:
  no Windows log of the session reached this repo.
- **Built** (game/OsCursor.cpp, game/OsCursorLogic.h, os_cursor_test): xOBSE's
  import of `GetCursorPos` (in obse_1_2_416.dll) is replaced. In menu mode it
  answers the engine's own cursor (the drag's; else the interface floats),
  mapped from the believed height to iSize H as the setting holds it - the
  mapping LINK's `960 / iSize H` undoes, so the script lands on the knob's own
  menu unit. Out of menus, or with the cursor unreadable, the real
  `GetCursorPos` answers. Log lines "OS cursor: ...". No switch: the desktop's
  mouse is never the right answer while a menu is up in the headset, seated or
  standing.
- Vanilla sliders and OBVR's own settings never call GetMousePos; they were
  not affected (derived from the code, not re-run).
- **Open, test gap:** the Linux test install has the base LINK (LINK.esp of
  128 074 bytes, active in Plugins.txt) but not LINK++ (Windows: LINK.esp of
  273 485 bytes plus Menus/generic/link, prefabs/link, icons/LPP, the LPP
  textures and ini/LPP/LINK.cfg). Installing LINK++ there would overwrite the
  Linux LINK.esp, which the install rule forbids without Nadi's word, so the
  LINK drag has no harness run yet; the headset is the first check.

### 2026-11-11, measured on Linux: LINK++ installed, Walkers' page dragged by the laser

**LINK++ is part of the Linux test install since 2026-11-11** (Nadi: "go LINK
ersetzen"). The base LINK.esp (128 074 bytes, sha256 bc1f64ea...7dc01b5) is kept
as `Oblivion/OBVR-backup/LINK.esp.base-2026-11-11`; the manifest with every
file's sha256 is `Oblivion/OBVR-backup/linkpp-install-2026-11-11.txt`. Written:
`Data/LINK.esp` (LINK++, 273 485 bytes, sha256 bb847376...), `Data/Ini/LINK.ini`,
`Data/Ini/LPP/LINK.cfg`, `Data/Menus/generic/link/` (10 XML),
`Data/Menus/prefabs/link/` (3 XML), `Data/Menus/icons/LPP/LPP_64x64.dds`,
`Data/Textures/Menus/Icons/link/empty64x64.dds` and the two
`shared_button_long_*_northern.dds`. Every file is byte-equal to the Windows
install's. Plugins.txt unchanged (the esp keeps its name). Restore: the backup
over Data/LINK.esp, the other files deleted.

**The run** (`link-walkers-slider.txt`: pause menu > Options > Mods >
OblivionWalkers.esp; the knob of "Seconds until rising",
`Walkers.ini_rise_after`, pulled at 66,3 and dragged; navigation found by
exploratory pulls that log the tile under the beam), Walkers with LINK v31 and
b021941, the value read from the pictures at the marks:

| OBVR.dll | drag | dragged | released | 5 s later |
| --- | --- | --- | --- | --- |
| before 4207827 (58a6c1db) | past the end | 120 | 120 | 120 |
| main 399be39 (f21ff702) | past the end | 120 | 120 | 120 |
| main 399be39 | to the middle | 46 | 46 | 46 |
| before 4207827 | to the middle | 46 | 46 | 46 |

- **The snap-back did not reproduce,** with or without the GetMousePos answer.
- **LINK's OnDragging handler did not run** in these drags: the answer's log
  line ("OS cursor: a script's GetMousePos answered") never came with the new
  DLL, so no GetMousePos was called; the knob moved by the engine's own drag
  alone. The cause named above (the desktop's mouse read by LINK) is therefore
  **not confirmed** - it rests on reading LINK's script, and would only show
  where the handler fires (on Windows, with a real mouse step; unmeasured).
- **The seeding cause** (Walkers writing its INI over LINK's values at the
  first sync after a load) is the measured one in Nadi's Windows Walkers logs
  of 2026-11-10 ("version 30 was 0", twice in one session) and is fixed on
  Walkers' side in b021941 (the first sync at the first tick after a load).
  These runs saw "version 31 was 0" at the load, before the menu opened.
- **Open:** the headset on Windows with Walkers b021941 and OBVR main: a
  slider moved in LINK holds after Return and after a save and load.

### 2026-11-11, Nadi's Windows test: the LINK sliders could not be taken

Read in Nadi's Windows log of 2026-11-11 (OBVR-13-50.log, DLL 1ddcdfc1 with
4207827): in LINK++'s page the presses landed on the sliders' tracks
("horizontal_scroll_leftside", "horizontal_scroll_left"), and the knob snap
found the knob three times and then ten times "no knob within 91 pixels" -
the knob sat further along the bar than the rings reach. No "OS cursor: ...
answered" line in the whole session: LINK's OnDragging never called
GetMousePos on Windows either, so 4207827 changed nothing there; it stays in
as harmless. The sliders were not snapping back - they could not be taken.

Fixed (game/MenuCursor.h `KnobLineOffset`, menu_cursor_test): past the rings
the snap sweeps the bar's line, right and left in turn, then its column, to
40 steps (40 % of the layer's height) - the engine's search at each point
decides, so the knob of the bar under the beam is found first.

Measured on Linux the same day (link-slider-track.txt, a press on the
"Seconds until rising" track's right side): the first build took the knob of
"Chance to rise" 43 pixels straight up - the rings reach the bar above. So a
press on a part named `horizontal_scroll*` now searches its row alone, a
`vertical_scroll*` part its column alone (`KnobAxisOf`, `KnobSearchOffset`);
anything else (a vanilla slider's separate track tile) the rings first, then
the line, as before. Second run: "takes the knob ... -144,0 pixels off the beam
(along the bar)", dragged to 62, still 62 on release and 5 s later.
link-walkers-slider.txt (the knob pressed directly) PASS. slider-knob.txt
(vanilla gamma) fails as it did before this change on Linux ("no knob within
58 pixels" in os-cursor.txt's run of the same morning, before KnobLineOffset):
open, its knob is not on the track tile's row or column.

Also seen, for Walkers (OblivionWalkers.log of the same day, lines 9537 ff.):
after "loaded - the save's values decide" every LINK setting went to 0 or its
minimum at once ("ini_rise_enabled now 0", "ini_speed_multiplier now 0.20",
...) - passed to Walkers; not caused by the laser (no slider press before it
in the OBVR log is known to line up - the two logs have no common clock).
### Open bug, 2026-11-13: the LINK sliders still do not move for Nadi on Windows

Nadi, Windows headset, 2026-11-13 (relayed by Walkers 2026-11-14): "die schieberegler
liessen sich nicht bewegen". OBVR.log of that session (DLL cac356a8, main 70ed278,
which has f0f7e54) lines 10155-10163: three presses on LINK's bar
("horizontal_scroll_leftside" twice, "_rightside" once), each "takes the knob
horizontal_scroll_marker" along the bar, a drag held, the engine's cursor moved
2281 -> 2696, 2671 -> 2238, 2331 -> 2941 on release. The next press found the knob
23 px from where the drag before let go, so the knob seems to have gone along -
derived from the log, not seen. Walkers saw four values changed after the attempt
(LINK cut them to slider positions, fixed on Walkers' side in a4432df).
- **Not known:** whether the knob did not follow while dragging (moved only on
  release), jumped back, or moved and the value shown did not. Only three drags in
  the whole session.
- **Nadi, 2026-11-14:** "glaube a oder c" - the knob did not move at all, or went back.
- **Measured on Linux, 2026-11-14 07:49** (link-slider-track.txt, DLL 25c223e1, PASS by its
  expects): the press takes the knob ("-144,0 pixels off the beam (along the bar)"), the
  drag holds, the engine's cursor goes 1505 -> 1408 - and "Seconds until rising" shows 62
  on the ontrack, dragged, released and later pictures alike: **LINK's slider does not
  follow the engine's cursor.** The run of 2026-11-11 ("dragged to 62, still 62") most
  likely saw the same - 62 was the value before the drag; its pictures are gone. The
  scenario's expects only prove the knob is taken; it needs one on the value.
- **Next:** read how LINK moves its knob while dragged (its menu XML and OnDragging
  script: what it reads - GetMousePos was never called on Windows, 2026-11-11), then
  move what it reads. Cost: medium (LINK's script is unread; the drag itself works).


### Open bug (Nadi, Windows test 2026-11-14): "yield geste geht gar nicht"

The hint showed three times (against a lawful foe, as built), no yield came. His
44 "rocked, but no yield" lines: the palm not to the front 76 times (left 40,
right 36), a hand too low 43, the left hand closed 28, a hand swinging 17, too
fast 16, nobody ahead 8. In many pose lines both controllers point ahead and up
(ahead 0.6-0.8, up 0.6-0.9) and the palms read -0.3 to 0.3 to the front - his
hands held up with the palms facing each other or turned in, as the
kYieldPalmAhead 0.3 gate refuses. The harness yield (hint-yield.txt, palms
scripted to the front) passes. Decision open (Nadi): loosen the palm rule, or a
simpler gesture.

### Fixed 2026-11-15 (Nadi, Windows headset 2026-11-14): the bow - the arrow flew beside its line, the draw was taken back at once

"bogenschiessen oft fliegt der pfeil noch ganz woanders hin als wo man zielt. auch das
anlegen vom pfeil ist flaky und man denock sofort." His log of 13:29-14:13 (DLL deec53bf):
18 arrows taken, 20 nocked, 20 draws begun, 16 loosed, 4 eased.

**The arrow's flight (cause, read and derived; fixed).** The arrow leaves along the player's
heading and pitch, swapped in around the attack update (game/AimAtSource). The heading given
was the head's heading (the camera's right axis laid flat, `HeadingOf`) plus the shot's turn
*measured in the head's own frame* (`vr::ReachDirection` on the bow's axis taken into the
head's frame). With the head level the two add up; with the head looking down or tilted to
the side they do not: a bow 30 degrees to the side of a head looking 45 degrees down read 39,
a bow ahead and 25 degrees up under a head tilted 20 degrees read 8 to the side. The crosshair
and the arrow shown lay on the true line, the arrow left beside it - the more, the more the
head was tilted: "oft". Now `vr::LevelAim` (vr/Archery.h, archery_test): the shot's heading
less the head's, both laid flat in tracking space; the tilt against the true vertical as before.
- Harness `bow-aim-tilted.txt`, 2026-11-15 13:43 PASS: the head 45 degrees down, the bow
  upright and 30 degrees to the right: "the shot's line -27.7 degrees to the left of the head's
  heading, 5.7 up" (the bow's own line lies 2 degrees off its controller's and a little up),
  and the engine's call got "heading 0.0000 set to 0.4834 and pitch 0.7854 to -0.0988" -
  27.7 degrees to the right, 5.7 up. The old reading of the same pose: 39.9 degrees (derived).
- **Not changed, the same kind:** the weapon hand's aim (`aimYawTurn`, HandMode.cpp: the
  hand's heading in the head's own frame) and with it the spell's line have the same error
  with a tilted head. Open. **Fixed 2026-11-22:** the weapon hand's aim is the hand's
  heading less the head's, both laid flat (`HeadingTurn`, core/Rotation.h; rotation_test,
  hand_mode_test); the spell's line from the casting hand the same way (`vr::AimAlong` now
  takes the head's right axis, spell_aim_test). Harness, Linux headless, the stand-in
  runtime, the head 45 degrees down:
  - `hand-aim-tilted.txt` ([Hands] AimWithHand=1, the right hand 30 degrees to the right,
    a cast): before (976812d) "heading 0.0000 set to 0.3876" (22.2 degrees, 20261122-213128),
    after "set to 0.5236" (30.0 degrees, 20261122-213228).
  - `spell-aim-tilted.txt` (Flare from the left hand turned 30 degrees, cast with the head
    level, then looking down): before the turns -0.611 and -0.455 (20261122-213148), after
    -0.611 and -0.611 (20261122-213248).
  - Not run: the headset.
- **Not looked at:** where the engine's arrow starts (the bow's arrow node, 0x005FCAB0) against
  the arrow shown, and the engine's own tilt for the player's arrow (player +0x640 with two
  settings, read in the pseudocode of 0x005FCAB0 only).

**The draw taken back at once (cause read in the log and the rule; fixed).** The draw began
with the pull along the bow at 0.23 m and was eased at 0.15 m - and the pull is the hands'
distance *along the bow's line*, so a turn of the bow hand's wrist shortens it without either
hand moving. All four eased draws of the log were eased at "pull 0.15 m" straight after
"drawn", with the hands 0.24 to 0.25 m apart at the draw. Now (`vr::DrawEased`, archery_test):
a draw that went 0.10 m past its start (`easeDeepMetres`) is eased at the string's rest as
before; one that had barely begun only with the hand 0.04 m before the rest
(`easeForwardMetres`); both only with the hand there for 0.15 s (`easeDwellSeconds`).
bow-by-hand.txt (eases a full draw) and bow-draw-arm.txt PASS 2026-11-15.
- **Not changed:** the nock itself (within 0.12 m of the string's place, from behind) and the
  arrow coming off the string 0.12 m off the bow's line. The log shows no nock lost that way
  (no "off the string" line); if the nock still feels flaky in the headset, the log's lines
  around it say which gate.

## Beta 9 reports, 2026-11-19 (a Quest 2 tester and a Steam Frame tester)

Discord, the day after beta 9 (`OBVR-0.3.0-beta9.zip`, packed from ce777e9). The Quest 2
tester: GOG GOTY 1.2.0416, xOBSE 22.15, DXVK gplasync, Blue's Engine Fixes, LAA, heavily
modded (MOO, Put it in its Place - Enhanced Grabbing 0.5, kuertee's Crime Has Witnesses and
NPCs Yield). Their files: `OBVR-0326-crash.log`, `OBVR-0310-crash.log`, `OBVR-grab-bug-0505.log`,
CobbCrashLogger.log, a written crash summary, a video (not seen here) and two minidumps (not
sent). The Steam Frame tester: `OBVR-creator-render-disabled-test-20261118-190652.zip`
(OBVR.log with `[Render] Enabled=0`, the previous OBVR.log, both INIs). Fixed here, unit tests
only - **nothing below has run in the game, the harness or a headset; the DLL was not built
(no xwin in this session) and the unit tests ran as 64-bit host builds, not the 32-bit CI build.**

- **C. A crash in a guard's arrest talk with an object grabbed** (twice, 2026-11-18 23:30 and
  2026-11-19 03:26) - **root cause found, fixed.** Access violation reading 00000088 at
  Oblivion.exe+3E4A11 (0x007E4A11), called 0x007E53E0 <- 0x006A1B20 <- the scene walk at
  0x0070AC00. By the tester's disassembly (not yet read in rea-all): 0x007E4960 picks one bone
  of a skin at random (`rand() % count` over NiSkinInstance +0x14) and reads the world position
  of its parent - `[bone+0x1C]`, then +0x88..+0x90 of it (NiAVObject's worldTransform.pos,
  game/GameTypes.h). At the crash `esi` = 67A38510 lies inside OBVR.dll's own image
  (0x675D0000..0x67D08000, CobbCrashLogger's module list): the bone was one of OBVR's
  stand-ins, and `edi` = 316AEE80 is the player's "Arms" shape the log names just before
  ("First person hide: "Arms" (NiTriShape@@) at 316AEE80"). The forearm stump
  (game/ArmStump.cpp) swaps that skin's upper-arm and spine bones for static nodes with **no
  parent**; a real bone always has one, so the engine never checks. The cuts' nodes
  (game/Dismember.cpp) are made the same way. **Fix:** game/FakeBone.h - every stand-in bone has
  a stand-in parent beside it (a copy of the same bone's first bytes, itself without a parent,
  the way a tree's root ends), kept at the bone's place (`PlaceFakeBone`, `SyncFakeBoneParent`
  after Dismember's `Place`). Not the real bone's parent: the stand-ins outlive the skeleton a
  load rebuilds. fake_bone_test. What starts the engine's random-bone read (an effect on the
  player in that talk) is not read; the guard, the held jug and the yield gesture are context,
  not cause.
- **D. "Accused of theft when trying to interact with NPCs" (not sneaking)** - **cause found,
  fixed.** OBVR-0326-crash.log: "grab - right grip took 29EB51C4 within 0.10 m, key 5A down" -
  29EB51C4 is the NPC talked to a moment before; the guards' arrest followed. A closed grip
  within the grab's reach of someone put the grab key down with them under the crosshair. The
  vanilla grab takes no living actor, but Put it in its Place reads the key (its scripts, read
  2026-10-07, this spec's slap section): the grab control held 12 frames or more on a living
  NPC is its pickpocket ("Grabby"), shorter its slap. **Fix:** the grip's grab key never goes
  down on a living person or creature (`game::GrabMayTakeTarget`, camera/hands/Grab.cpp
  `GrabMayTake`, a line "Hands: grab - <ref> under the hand is alive - the grab key stays up");
  the dead are still dragged, OBVR's own slap tap is its own key. frame_logic_test.
- **G. A held dagger kept following the hand after the grip opened** - **fixed at its cause
  (2026-11-19).** OBVR-grab-bug-0505.log: "grab - grip open, the object let go" and no "let go
  of 32EAED68" after it - the engine's grab kept the dagger, hung upright a metre before the
  hand. **Cause:** Put it in its Place's toggled grab (its INI's `Set zzPiiiPVarsQ.sToggleGrab
  to 1`, the mod's default). Its grab script zzPiiiPGrabQS (read from Enhanced Grabbing.esp,
  2026-11-19): with the toggle on, the grab control's down makes the mod hold the grab key
  itself (OBSE `holdKey`, "Toggle Grab fired"), let go only on the next down ("Untoggle Grab
  fired"). The grip's key went up, the mod's hold of it stayed. The tester confirmed it the same
  morning: "This was due to Enhanced Grabbing being set to toggle in the ini". **Fix:** a grip
  is a hold already, so OBVR turns the mod's toggle off (`game::PiiiPToggleGrabToTurnOff`,
  `game::KeepPiiiPToggleGrabOff`: zzPiiiPVarsQS's variable 29 written 0 in the quest's own
  variables) on every frame the grab key may go down - the mod's INI sets it again at each load.
  Logged "Hands: Put it in its Place's toggled grab (sToggleGrab 1) turned off". The first
  remedy (a tap of the key a quarter second after a grab outlived it, game/GrabLetGo.h) is gone
  with it. shove_test; harness `grab-mod-toggle.txt` (the toggle set to 1 by the console): PASS
  with the fix, the line logged and the apple let go. **Open:** the run before the fix (78723f8)
  let go of the apple as well - the harness does not reproduce the mod's hold of the key (not
  found out why: the key may not reach the mod the same way under the harness), so the red
  half of the evidence is the script and the tester's word, not a run.
- **F. "Add a Cast action to OBVR_Controls.ini ... can't go hand to hand without casting my
  spell"** - **built.** `[Buttons] Cast=` (vr::ControlAction::Cast, unbound by default: the
  other hand's trigger casts as before). Given an input, that input casts while held and the
  trigger no longer does (vr::PlanHandControls); the controls card's other-hand page then says
  "Trigger: free. Your spell is on a button." and the button's line "cast". The INI documents it
  with `;Cast=LeftA`. button_bindings_test, hand_mode_test. Not in the controls matrix runs
  (tools/controls_matrix_table.py) yet.
- **B. The hand-fit window "isn't worded very well", nothing adjusted, the default sits low,
  in the wrist** - **wording and feedback fixed; the default not changed.** The old guide never
  named the button nor said that the controller goes to the frozen hand; the tester "clicked all
  buttons and even tried to move them as you would a virtual object". Moving the controller away
  from the frozen hand makes a fit that `FitReadsLikeAHand` refuses (over 0.35 m) - before, only
  the log said so. Now the guide says the three steps (squeeze and hold the grip, bring the
  controller into the frozen hand like a sword hilt, let go), a refused fit opens the guide
  again with what went wrong (`ui::kHandAdjustRefusedMessage`, `game::NoteHandFitRefused`), and
  Cancel there ends the adjusting. native_settings_test. **Open:** the default for Oculus Touch
  - the defaults were set on Index controllers; a Touch-specific default needs a measured
  offset from a Quest (the tester's kept fit in OBVR.ini, `RightHandGrip*`/`LeftHandGrip*`, would
  give it). No guessed numbers.
- **A. "The controls are Index that are shown rather than Quest"** - **not reproduced, open,
  a question to the tester.** The controls card shows its Index drawings only when SteamVR names
  the controllers "knuckles" (`vr::RingsOnTrackpad`); the tester's logs say "oculus_touch" in
  both hands, so the generic controller (a head with a stick and two buttons, no tracking ring,
  no trackpad) and the stick words are shown. The controllers drawn in the eyes are SteamVR's own
  render models for the device (render/ControllerModels.cpp), and the action manifest ships an
  oculus_touch binding (assets/input/oculus_touch.json). No place found that shows an Index to a
  Touch user; which screen they mean is asked. A Touch drawing (with its ring) would be
  tools/make-controls-drawings.py's work (its font is installed on the Linux machine).
- **E. Steam Frame tester: New Game and loading a save freeze with rendering on; with
  `[Render] Enabled=0` New Game reaches character creation**, and **H. Quest 2: a crash in
  OBVR.dll in the same place** (2026-11-19 03:10, once) - **cause found for H, fixed; E derived to
  be the same.** Both logs end "Message box Start new game? ... button_1" -> "menu Main - the hands
  go" -> "Render: a film the engine plays owns the screen - the cinema screen shows it"; then E the
  watchdog ("no frame has ended for 10 seconds ... the render thread (id 440) would not give up its
  registers", the last step "no step recorded yet"), H "CRASH: access violation reading 131C516A
  at obvr.dll+16F86D", eax 131B2F88, ecx 131C2F88. Symbolized with beta 9's own map
  (dist/OBVR-0.3.0-beta9.map): +16F86D is `InFirstPersonPass`+0x2D, called from
  `DrawBackfacesAfter`+0x3B (+16AFDB) in `HookedDrawIndexedPrimitive` (+16D8AA), FoliageAA's draw
  calls under it. The closed hands asked on every indexed draw whether the engine's first-person
  pass runs, by the byte +0x21E2 of the accumulator at the renderer's +0x08 - and 131C2F88 + 0x21E2
  = 131C516A, the read that faulted: what the renderer held there during the film did not reach
  that far. That byte is set and cleared only inside the scene render (0x0040CE34 / 0x0040CE72 in
  0x0040C830, whose one ret is 0x0040D150, read in the binary). **Fix:** it is read only while the
  scene render runs (`render::MayReadFirstPersonByte`, render/FirstPersonPass.cpp,
  `SceneRenderRunning`); outside it the answer is no without a read. Measured on Linux
  (newgame-intro-accumulator.txt, headless, stand-in runtime, 20261119-130428-slot1 and
  -130848-slot1, PASS): the renderer's +0x08 is 12000850 at the main menu and another object,
  12007038, from the frame the film owns the screen - the line "Closed hands: outside the scene
  render the renderer's accumulator is ..."; the film is shown as before. Not reproduced: the
  fault itself (on Linux the read past that object lands in mapped memory - derived, the run
  before the fix did not crash in newgame-intro.txt either). That E is the same fault is derived:
  the same last steps, and an access violation in the render thread that FEX on the Frame does
  not hand on would leave the thread stopped as the watchdog says - not verified on ARM.

## A tester's wishes and a bug, 2026-11-25 (Quest 2, beta 9)

Discord, the morning of 2026-11-25, a Quest 2 tester on beta 9 (OBVR.dll of 2026-11-16): three
wishes for the next build and one bug. The first two are the controls' and stand here; the
arrows and the dummies are the hands' own and stand in docs/holding-objects-spec.md ("Arrows
that stick", "Things with a fixed part").

- **"Bindable action keys ... My left trigger casts spells and cant be rebound even with ...
  Cast=LeftA"** - **built on 2026-11-19 (F above), not in beta 9.** Beta 9's source has no Cast
  action: `git show ce777e9:src/vr/ButtonBindings.h` lists exactly the eleven actions the
  tester names. Measured on Linux 2026-11-25 with the build of this day (headless, the
  stand-in runtime): `cast-on-button.txt` with `[Buttons] Cast=LeftA` - the other hand's
  trigger pulled twice casts nothing, its A held and let go casts once ("Buttons: Cast from
  the left A", one "Aim: the spell starts at the casting hand"), PASS (20261125-112315-slot2).
  Without the line (`cast-on-trigger-default.txt`, 20261125-112507-slot2, PASS) the same two
  pulls cast twice and the A nothing. Beta 9's own DLL cannot run in this harness (it is older
  than the stand-in runtime), so its side is the source and the tester's word, not a run.
- **"Stop equipped weapon popping into hand when right trigger is pressed"** - **cause found,
  fixed.** The weapon hand's trigger pressed the game's attack control whenever no swung
  weapon and no fists were drawn (`vr::PlanHandControls`), and the attack control readies what
  is away. On a Touch controller a fist is the grip and the trigger together, so the hand
  closed to box drew the equipped weapon - and the fist's own way (4.3: a sheathed weapon is
  taken off, the fists come up) never ran, because a fist round a drawn weapon is the hand on
  its handle. **Fix:** with the weapon away the trigger is kept from the attack control
  (`vr::TriggerHeldBackAway`, vr/AttackControl.h). What is away has its own way out: a weapon
  from its place on the body (Holsters) or by the ready-weapon input (Holsters off), the
  fists by a fist or by that input. One corner keeps the trigger: nothing equipped, no fist
  to be made (Fists off, or a controller that reads no fingers) and Holsters on, where the
  ready-weapon input opens the Rest menu - there nothing else would raise the fists. With the
  weapon's state unreadable the trigger is as before. The trigger still draws the bow's
  string (the bow by hand off) and fires a staff: those are drawn weapons. hand_mode_test
  (`TestTriggerHeldBackAway`: every state, kind and setting; `TestTriggerWithWeaponAway`
  through the mode; red without the line, 8 checks).
  - **Measured** (Linux, headless, the stand-in runtime, `trigger-weapon-away.txt`: a sword
    equipped and sheathed, the trigger held 1.5 s, then the trigger, the grip and the curled
    fingers together). Before (main a9ff91a, OBVR.dll 32026f9e, 20261125-105303-slot4, FAIL):
    half a second into the trigger the state line reads "weapon 2 (slot 1)" - the sword is
    out; the fist then says "nothing to ready", and when the hand opens the weapon hold lets
    the drawn sword fall ("Weapon hold: let go - dropped where the hand is"). After
    (20261125-112315-slot3, PASS): "weapon 1 (slot 1)" through the trigger; the fist takes
    the sheathed sword off and raises the fists ("weapon 2 (slot 0)"), the open hand lowers
    them. Filmed both ways (the right eye, 5 s from the trigger's mark): before, the sword
    appears in the hand as the trigger goes down; after, the hands stay empty.
  - **Not done:** the headset. No setting brings the old way back - a player who drew by the
    trigger reaches for the weapon now, or plays with Holsters off and the ready-weapon input.
- **The A button on loose items is on by default again (Nadi, the same day).** `[Hands]
  TakeOnlyByHand` is 0 by default: activate takes the item the ring is on, as in vanilla,
  and the grip with the chest's ring works beside it. The setting stays for whoever wants
  only the hand ("Take only by hand" under Grab & throw). It had been on by default since
  2026-10-07 (4.13); two testers of 2026-10-17 did not find how to pick things up with it
  ("cant open doors not sure how to pick up items"), and with it on a stuck arrow could not
  be taken at all before this day's fix. Nadi's own games had it at 0 all along, the harness
  with them (it copies the live INI). `vr/Stow.h`, the shipped OBVR.ini, README, stow_test.
  A live OBVR.ini that says `TakeOnlyByHand=1` keeps that until it is switched.
- **The fist on a controller that is not an Index is the trigger (Nadi, the same day: "trigger
  gehalten zählt bei quest als faust rdy. loslassen faust weg"; after the Touch was laid out to him,
  "ja mach den fix").** What a Touch reports (Meta's developer documentation; OpenXR's
  `oculus/touch_controller` profile): the grip is an analog squeeze, 0 to 1, with no touch sensor
  and no force; the trigger is analog with a touch sensor; the thumb is sensed on the stick, the
  face buttons and the thumb rest. There is no fist without the grip: Blade & Sorcery Nomad's
  players describe its fist as "hold down the grip buttons and then the trigger" (r/BladeAndSorcery,
  2022), and its grab is the grip. Cause, measured in the Quest 2
  tester's own log of 2026-11-19 (`OBVR-grab-bug-0505.log`, 120 "curls" lines): a Touch reads
  the middle, ring and little finger from the grip itself - the three alike to 0.01 at every
  step (0.57 0.57 0.57, 0.91 0.91 0.92, 1.00 1.00 1.00) while the index finger goes its own way
  with the trigger. So a fist (4.3: all four fingers past 0.9) was always the grip squeezed past
  its click, and the grip is the grab: the same log has "grab - right grip took ... key 5A down"
  and "Fist: the weapon hand closed - nothing to ready" in the same moment again and again (lines
  7053/7054, 7203/7204, 7310/7323) - the fist grabbed what it met, the training dummy's frame
  among it (holding-objects-spec "Things with a fixed part"). An Index reads its fingers apart
  from the grip's squeeze, so there a fist needs no click.
  - **Built.** On any controller that is not an Index (`vr::ControllerKind::Other`: Touch,
    Pico, Vive, WMR) the fist reads the weapon hand's trigger for all its fingers
    (`vr::FistFingersOf`, vr/Fist.h): held past the close limit ("Fist tightness", 0.9) for a
    quarter second the fists come up, let go below the open limit (0.35) for a quarter
    second they go down - the grip plays no part. And while that trigger is held past the
    close limit, or the fist it made is still closed, the weapon hand's grip grabs nothing
    (`vr::FistKeepsGripFromGrab`): a Touch fist, the grip squeezed with the trigger, punches
    and takes nothing. Not while the hand holds something (the grab keeps it), not with a
    weapon drawn in it, not with `[Hands] Fists=0`. To take a thing on a Touch the grip
    closes without the trigger. An Index, and a controller whose kind is not known, keep the
    fingers as before. fist_test (`TestFistFingersOf`, `TestFistKeepsGripFromGrab`),
    hand_mode_test (`TestTriggerFist`).
  - **What the player reads:** the controls card's line "Make a fist to fight bare-handed."
    reads "Hold the trigger to fight bare-handed." on a controller that is not an Index; the
    setting "Make a fist to fight" adds "Not on Index: hold the trigger". The log says
    "Fist: the weapon hand closed by its trigger ..." and, at the first frame a grip is kept,
    "Fist: the weapon hand's grip kept from the grab - that hand is a fist by its trigger".
  - **Harness:** a scripted hand is no Index unless the script says `right index 1`. The 21
    scenarios that close the weapon hand by `right curl` (fist.txt, fist-armed.txt and the
    rest, finery and yield among them) now say `right index 1`, so they keep their Index fist
    by the fingers; `fist-touch.txt` is the Touch's.
  - **Measured** (Linux, headless, the stand-in runtime, `fist-touch.txt`: an apple at the feet,
    the weapon hand at it, trigger, grip and the fingers' curl closed together as a Touch reports
    them, then the trigger let go with the grip still closed). Before (main a53b22c, OBVR.dll
    18cdb5ce, 20261125-150517-slot1, FAIL): "grab - right grip took 22361900 ... key 5A down",
    "Hands: holding 22361900 (form type 19 ...)" - the fist took the apple at once, and the fists
    came up only after the hand let it go. After (20261125-150517-slot2, PASS): "Fist: the weapon
    hand's grip kept from the grab - that hand is a fist by its trigger", "closed by its trigger -
    the sheathed weapon taken off for the fists", "fists up", the apple left where it lay; the
    trigger let go: "opened - fists down", and the grip still closed took the apple. The Index
    scenarios with the same build: fist, fist-block, left-fist, slap-fists-up,
    two-hander-from-fists, dummy-fist, trigger-weapon-away PASS (20261125-1458xx to -1503xx).
  - **Not done:** the headset (no Touch here), the other hand (its trigger casts; its strike
    needs no fist), an Index's squeeze-fist (`FistGripForce`) - its grip still grabs.

## The same tester's evening report, 2026-11-25 (Quest 2, beta 9)

Discord, 2026-11-25 19:50: mod conflicts with their INI fixes, bugs A to F and the tester's
OBVR.ini changes. Sorted against what is built since beta 9 (read 2026-11-27, nothing run):

- **Put it in its Place (Enhanced Grabbing 0.5): `sToggleGrab` and `sGrabby`** - fixed on
  2026-11-19 (Beta 9 reports G and D above): OBVR turns the toggle off itself, and the grip's
  grab key never goes down on a living actor. The tester's INI fixes are no longer needed with
  that build. Its "SetAngle requires a reference" spam (its script, line 58) is the mod's.
- **Basic Personal Hygiene: `ini_key=-1` makes the grab its wash key; a grip near water calls
  `ToggleFirstPerson 0` and leaves the player in third person** - open, not OBVR's call. The
  tester's fix (`ini_key 87`) stands. OBVR could take first person back after a mod's toggle;
  not decided.
- **AutoHUD (`con_ToggleMenus`) with Simple Saves Plus: a save made while hidden loads with
  every menu invisible** - the mods', not OBVR's; noted for "invisible menus" reports
  (`tm` restores them).
- **A. Crash as the dialogue menu opens (Oblivion.exe+3E4A11 reading 00000088)** - fixed on
  2026-11-19 (C above, game/FakeBone.h). New from this report: with BPH's aura off, 0 crashes
  in about 37 dialogue openings. That fits the cause: the engine's random-bone read in
  0x007E4960 places a particle on a random bone of a skin, so a particle effect on the player
  (the aura) is what reaches the forearm stump's stand-ins. Derived, not run.
- **B. After death the auto-reload never starts** (Loading menu up, no "loading from" in
  obse.log, 30 s and more; one eye the held world, the other DeathGrey and the laser; the menu
  key refused, "menu up already") - open. The line "the menu key n s after death" (2026-10,
  above) says the game had a menu up already; which one and why the load never ran is not
  read. Needs the OBVR.log of such a death.
- **C. Crash at obvr.dll+16F86D as the main menu's film starts** - fixed on 2026-11-19 (H above).
- **D. Access violation reading 40000020 at Oblivion.exe+25C640 while swinging, the game
  window behind another** - open, seen once, no pattern; needs the crash log.
- **E. Adjust Hands logs "saved", but only `HandsAdjusted=1` is written** - not reproduced.
  The fit writes its six keys a hand (`RightHandRoll` ... `RightHandGripZ`) through the same
  `SaveSetting` as `HandsAdjusted` (camera/CameraHook.cpp, the fit's commit) and logs "saved"
  only when every write returned true. Needs the tester's OBVR.ini after a fit and the log's
  "Config: OBVR wrote ..." lines (only the first eight are logged).
- **F. The controller pictures show Index controllers on a Quest 2** - open, as A above: the
  logs say oculus_touch and the card's Index drawings need "knuckles". Which screen is meant is
  still to be asked.

## State-change audit (2026-11-28)

Checked against `D:\Modding\claude-md-state-changes.md` ("State changes without
glitches or side effects": 1 hidden first, 2 prepare then show, 3 explicit
state machine, 4 old state stays, 5 clean animations, 6 no pop-in, 7 robust
input, 8 side effects reset; VR: both eyes; proof by a per-frame log or a
frame-wise test). Scope here: SteamVR's keyboard, the race menu, the menus'
shade, the HUD around loads and death. The main menu's laser and click are in
docs/main-menu-laser-analysis.md's audit, OBVR's own windows in
docs/native-menus.md's, the HUD in docs/hud-on-hands-spec.md's. Code read at
origin/main 5214464 (this working copy is 88dae75; the cited files are the same
unless a line says otherwise); nothing built or run. **read** / **derived** /
**guessed** as usual.

Findings:

- **SteamVR's keyboard closed in the text edit menu opens again the next frame
  (principles 3 and 7).** When the runtime closes the keyboard (Done or its own
  close), the session goes to closed; on the next frame the text edit menu is
  still on top (Done's Enter is still in the tap queue, or the player only
  wanted the keyboard away), and `TextMenuTakesKeyboard` opens it again. With
  Done that is a keyboard that flashes back for a frame or two before the menu
  closes; with the keyboard's own close it cannot be dismissed while the menu is
  up. Evidence: `src/vr/VrKeyboard.h:223-241`; `src/camera/CameraHook.cpp:1768-1772`
  (origin/main). Read (the step); derived (the reopen); vr_keyboard_test has no
  case "runtime closed, text menu still up" (`tests/VrKeyboardTest.cpp:110-135`).
  Fix: after a runtime close, open again for the same menu only on a new click
  or a new menu.
- **The keyboard and the game's name editing disagree (principle 3).** Done in
  the naming menus types no Enter, so the game is still editing; the next click
  ends the game's editing while OBVR opens the keyboard again, and what is typed
  then goes nowhere (4.38, "Not changed, for later"). Read (spec). Fix: send
  Enter on Done in the naming menus too, or open the keyboard only when the
  game starts an edit.
- **A covering menu closes the keyboard and drops the queued keys (principle
  4).** Any other menu on top closes it and clears the tap queue
  (`KeyboardMenuStillUp`, `VrKeyboard.h:76`; `CameraHook.cpp:1778-1780` on
  origin/main); in a naming menu it does not come back by itself. Read;
  derived (lost letters if a message box comes mid-typing). Low.
- **After a death the reload never starts; one eye the held world, the other
  DeathGrey (both eyes; principle 3).** origin/main, "The same tester's evening
  report, 2026-11-25", item B: the Loading menu up for 30 s and more, no load
  in obse.log, "one eye the held world, the other DeathGrey and the laser", the
  menu key refused with "menu up already". Read (spec); cause not read. Fix:
  first the OBVR.log of such a death; the two eyes must come from one decision
  per frame.

Complies (read): the menus' sepia shade now follows the game's own snapshot
rule, so the race menu, the main menu, generic menus and message boxes over the
walking world are no longer tinted (`game/MenuSnapshotRule.h`,
menu_snapshot_rule_test; the grey race menu of 2026-11-26); the HUD's black
frame during a load is gone (4.42); the keyboard's queued keys go to its menu
or nowhere, never the world; the race menu's emptied name is the game's own
(4.38).

Not verified (needs a per-frame log or the headset):

- The keyboard's reopen: a hand script on the text edit menu (the class name)
  that sends Done and logs the session per frame for half a second.
- The death reload and the eyes: the tester's log; then a harness death with a
  per-frame trace of the delivery mode per eye.
- Every item above in the headset; none was run for this audit.

## 2026-12-03: "feels awkward swinging no matter where I calibrate my wrists" (a tester on Discord; Nadi the same) - the built-in fit replaced by the controller's grip

A tester on beta 10: "Could we see a better way of calibrating hands in the future? Feels
awkward swinging no matter where I calibrate my wrists." Nadi, the same day: "i noticed this
too that swords and everything seems way off."

[M] measured or read, [D] derived from it, [G] guessed.

**What decides how a sword lies in the fist.** The hand fit (`RightHandRoll/Pitch/Yaw`,
`RightHandGrip*`; Adjust hands, `FitHandToPose`) says only where the hand's bone goes on the
controller. The blade is the animation's Weapon node on top of that bone
(`HoldWeaponAtRest`). So the fit is the one thing a player has to get the blade's angle
right, and he sets it by eye on a frozen hand. [M, the code]

**The instrument.** `[Debug] HandFitProbe=<frames>` (camera/hands/HandFitProbe.h,
vr/HandFitProbeLogic.h, hand_fit_probe_test): for that many frames after each mark, each
hand's bone against where its controller puts it (cm, degrees), the Weapon node's place and
the blade's line in the right controller's axes (x right, y forward, z up), and the blade's
line in the hand bone's own axes - the game's hold, which no fit changes.
`tools/hand-scripts/hand-fit-probe.txt` draws the longsword and holds it through a turned
controller, the head pitched, turned, leaned and crouched, a walk and a swing;
`tools/hand-fit.py <OBVR.log>` reads it into a row a mark (hand_fit_reader).

**The pin does what the fit says** (runs 20261203-103835-slot2 with the default fit,
20261203-103838-slot4 with Nadi's fit of 2026-11-15 and 20261203-110217-slot4 with his fit
of 2026-12-02, the build of test6-water-msaa-1202 f4643d6f with the probe; 30 frames a
mark; the same in all three): [M]

| Mark | Right bone off its controller | Left bone | Blade turned against "drawn" | Its grip moved |
| --- | --- | --- | --- | --- |
| fists, drawn, controller turned 30/20/40 degrees | 0.00 cm, at most 0.04 degrees | 0.00 cm, 0.04 | 0.0 degrees | 0.0 cm |
| head pitched 40 down, turned 60, leaned 20 cm, crouched to 1.15 m | 0.00 cm, 0.04 | 0.00 cm, 0.04 | 0.0 | 0.0 |
| walking | 0.00 cm, 0.04 | 0.00 cm, 0.04 | 0.0 | 0.0 |
| a swing of 40 cm in 0.06 s | 10.00 cm | 4.2 to 7.7 cm, 3.6 to 16.8 degrees | 0.0 | 10.0 cm |
| after the swing | 0.00 cm, 0.03 | 0.00 cm, 0.04 | 0.0 | 0.0 |

Nothing moves the hands or the blade off the fit while the hand is still. In the swing the
right hand trails by the weapon's weight, at its cap of 0.10 m (`WeaponWeight=40`, the
Elven Longsword's 36; vr/WeaponWeight.h), and the left hand rests on the passing blade
(game/BladeContactLogic.h): both as built. The Windows log of 2026-12-02 agrees: the right
hand's bone 10.5 units behind the controller and 3.3 aside is the live fit's grip. The
drawn longsword in 99 harness run logs from 2026-10-27 to 2026-11-26, all with the
2026-11-15 fit, reads 25 degrees off the controller's forward every time ("Measure:
blade"), as the probe does now (24.9): no regression. [M]

**The game's hold** (the same in all three runs, at every mark): the blade's line in the
right hand bone's axes is 0.211 0.031 0.977 - the bone's z, tipped 12 degrees towards the
fingers - and the Weapon node sits 8.8 2.8 1.1 cm from the bone in its axes. The node's x,
out of the knuckles (the edge's way), is 0.977 -0.054 -0.209 in the bone, and its z, the
back of the hand, -0.046 -0.998 0.042: from the "Weapon node read" lines of two logs with
two fits (the Linux run of the 2026-11-15 fit and the Windows log of 2026-12-02), alike to
0.001. With these the sword in the controller's axes follows from any fit: blade =
calibration x line, grip = the fit's grip + calibration x place. Checked against the
measured runs of the 2026-11-15 fit (blade -0.143 0.907 0.396 measured, 0.395 computed;
grip 0.4 -12.7 -1.6 cm measured, 0.5 -12.7 -1.5 computed) and of the 2026-12-02 fit (blade
-0.185 0.823 0.537 and grip -0.7 -8.3 -1.7 cm, measured and computed alike), and against
the Windows log of 2026-12-02, whose "Weapon node read" and "Torch node read" lines carry
the same lines in OpenVR's order of axes (x z -y): right -0.185 0.537 -0.823 read and
computed from the live fit; left 0.267 0.593 -0.760 read, 0.267 0.595 -0.758 computed with
the right hand's line mirrored (a b c in the right bone is a b -c in the left). [M the
runs and the logs, D the rule]

**What a controller's own grip is.** SteamVR ships each controller's grip pose with its
render model, and answers for it without a headset: `IVRRenderModels_006`
`GetComponentState(model, component, a zeroed controller state)` gives the component's
transform from the device's tracked pose, which is the model file's `component_local`
(asked of the SteamVR client 2.19.6 on Linux, 2026-12-03, for the Index, Quest 2, Rift CV1
and Vive models; the files are
`<SteamVR>/drivers/indexcontroller/resources/rendermodels/valve_controller_knu_1_0_right/`
and `<SteamVR>/resources/rendermodels/oculus_quest2_controller_right/`). In OBVR's
controller axes, with the fist's axis the pose's -Z (OpenXR: little finger to thumb), the
knuckles its -Y and the back of the right hand its +X (to the wearer's right in either
hand; the left controller's pose is the right one's mirror image): [M]

| Controller, component | The fist's axis (the blade) | Rise above forward | The fist's middle from the origin |
| --- | --- | --- | --- |
| Index, `grip` (no `openxr_grip`; `handgrip` the same turn, 5.4 cm further forward) | -0.033 0.964 0.266 | 15.4 degrees | 13.0 cm back, 1.5 cm down |
| Quest 2 / Pro / Rift S / CV1, `openxr_grip` | 0.000 0.936 0.352 | 20.6 degrees | 10.2 cm back, 0.7 cm aside |
| the same, `handgrip` (a Quest's `grip` too; the Vive wand's the same turn) | 0.000 0.996 0.088 | 5.0 degrees | 9.7 cm back |
| Rift CV1, `grip` | its grip button, turned 94 degrees, not static | - | - |

**The fits against it.** Nadi's fits, all on Index controllers (the Windows INI and its
backups in the plugin folder), and the built-in one, against the Index's `grip`: [D from
the measured hold; the rows marked M were run]

| Fit | Blade's rise | Right hand: blade / knuckles off, handle from the fist's middle | Left hand: the same |
| --- | --- | --- | --- |
| built-in (0 / 0 / 90, grip 0) [M] | 77.7 degrees | 62.4 / 62.6 degrees, 22.1 cm | 62.4 / 62.6 degrees, 22.1 cm |
| 2026-09-25 (`OBVR.ini.bak-2026-09-25-before-new-user`) | 15.0 | 5.0 / 1.2 degrees, 9.4 cm | 2.4 / 8.0 degrees, 7.3 cm |
| 2026-11-15 (`OBVR.ini.bak-2026-11-15-perf`; the Linux INI's since) [M] | 23.3 | 10.3 / 11.9 degrees, 0.6 cm | 10.0 / 10.6 degrees, 1.7 cm |
| 2026-12-02 (the live Windows INI) [M] | 32.5 | 19.6 / 17.6 degrees, 4.8 cm | 26.2 / 32.0 degrees, 5.8 cm |

- **One built-in fit for every controller, and it fits none**: the blade stands 78 degrees
  up out of the controller, 22 cm from where the hand is. Nobody can play on it; every
  player had to fit by eye.
- **Fits by eye scatter.** The same player on the same controllers: 5, 10 and 20 degrees
  off with the right hand, each fit about 9 degrees more upright than the one before, and
  2, 10 and 26 with the left. One fit had the turn nearly right and the place 9 cm off,
  the next the place right and the turn off: the frozen hand shows no blade and no handle
  to line up with, and a blade 10 to 20 degrees more upright than the handle has to be
  swung with the wrist bent forward.
- The live Windows fit changed on 2026-12-02 between the session whose log ended 14:46
  (`OBVR.log.prev`: the blade -0.244 0.476 -0.845 in the log's axes, a rise of 28
  degrees) and the INI backup of 15:38 (32.5 degrees): Nadi's "way off" came with his
  furthest fit. [M the files; G that this is what he felt, the headset has to say]

**Read:** no fault in the pin; the cause is the calibration's design - no usable built-in
fit, and a fit whose result (the blade's angle) the player cannot see while he makes it.

### Built 2026-12-03: a hand nobody fitted takes its controller's grip

`game/GripFitLogic.h` (pure, grip_fit_logic_test), `camera/hands/ControllerGripFit.h`,
`vr/OpenVRGripComponent.cpp`.

- The controller that plays a hand is asked once for the grip pose of its render model:
  `openxr_grip`, else `grip`, else `handgrip`, the first that reads like a grip - static,
  a rotation, the fist's axis within 60 degrees of forward, the fist's middle within 30 cm
  (`ControllerGripFromComponent`; this is what refuses the CV1's grip button).
- The fit that lays the held sword into it is one product: calibration = grip's axes x the
  hold's transposed, own grip = the fist's middle - calibration x the Weapon node's place -
  the shared grip (`HandFitFromGrip`). The left hand's is the right's on the mirrored
  controller turned over, as the built-in 180/0/90 is 0/0/90's; with the roles swapped
  (left-handed) the controller is taken as its mirror image, since the keys hold the
  right-hander's fit.
- A hand whose six keys are the built-in values takes that fit, in the running settings
  only (`StepGripFit`). The INI keeps the built-in values: another controller the next day
  gets its own grip, and "reset both hands" comes back to the controller's. A fit made by
  hand stays - Adjust hands, or a settings row stepped, which makes all six values the
  player's (saved once, since a row saves one key). A controller without a usable grip
  pose keeps the built-in fit.
- It is asked where the frame's pins take the hand settings, so a hand's first pin is
  already placed with it. Per frame: two counters and twelve compares; SteamVR is asked
  once per controller in a hand (again every 90 frames, 40 times, while its model has no
  name), the hand's device looked up every 90th frame.
- The first-fit guide no longer opens by itself for hands in their controllers' grips
  (Nadi, 2026-12-03: "Fenster geht nicht mehr von selbst auf"; fits by eye made it
  worse). It opens only for a hand known to lie outside its controller's grip while no
  fit has been kept - the controller has no grip pose, or SteamVR never named its model -
  and waits while a controller has not answered, so it never opens over a hand about to
  move (`game::GripFitStateOf`, `game::HandsCountFitted`; the state goes to the menus'
  thread as two flags, the new one raised before the old one falls). "Adjust hands" in
  the settings is as it was.
- For Index controllers the fit is roll 8.1, pitch 62.3, yaw 98.4 degrees, grip
  0.034/-0.180/0.056 m (left 171.9 / 62.3 / 81.6, grip x -0.034); for a Quest 6.5 / 57.1 /
  94.9, grip 0.025/-0.159/0.064.

Runs (`tools/hand-scripts/hand-grip-fit.txt`, both hands' keys at the built-in values, the
stand-in runtime with a pair of controllers, `--env OBVR_MOCK_CONTROLLERS=index`; the same
longsword, 30 frames a mark, the same at every mark): [M]

| Run | Blade in the controller | Rise | The sword's grip from the origin |
| --- | --- | --- | --- |
| before, no controller named (20261203-112216-slot2, and -103835-slot2 before the change) | -0.031 0.211 0.977 | 77.7 degrees | -2.8 8.8 1.1 cm |
| Index pair (20261203-111959-slot2) | -0.033 0.963 0.266 | 15.4 | 0.0 -13.0 -1.5 cm |
| Quest pair (20261203-112003-slot3) | 0.000 0.936 0.352 | 20.6 | -0.7 -10.2 -0.2 cm |
| Index pair, the fit of 2026-11-15 in the INI (20261203-112007-slot4) | -0.143 0.907 0.396 | 23.3 | 0.4 -12.7 -1.6 cm (its own, untouched) |
| a pair whose model has no grip pose (`=bare`, 20261203-113829-slot3) | -0.031 0.211 0.977 | 77.7 | -2.8 8.8 1.1 cm (the built-in fit kept, and said in the log) |

The Index pair again on the build committed: 20261203-113833-slot4, the same numbers.
Both hands' bones 0.00 cm and at most 0.04 degrees off their controllers at every still
mark in all of them; the hand took the grip before its first pin (the log's "takes its
controller's grip" line stands before the first "body placed at the hand"). Films of the
before and after: hand-grip-film 20261203-112443-slot2 and hand-grip-film-index
-112447-slot3 (`rec-held.mp4`).

The guide (`hand-first-fit-grip.txt` with the Index pair, `hand-first-fit-bare.txt` with
the pair without a grip pose; HandsAdjusted 0, both hands at the built-in values): with
the Index pair both hands take their grips and no window opens in the run
(20261203-120602-slot4); with the pair without a grip pose the window opens by itself,
once (-120606-slot2); with no controller at all the guide waits (-120738-slot3). The
grip fit itself on this build: 20261203-120558-slot3, the Index pair, 15.4 degrees and
0.0 -13.0 -1.5 cm as before. [M]

**The live INIs and the harness, 2026-12-03.** Nadi had both games' hands reset to the
built-in values (the twelve keys in the Linux and the Windows OBVR.ini; backups
`OBVR.ini.bak-1203-handreset` beside them), so his hands take the controllers' grips.
Every harness run had read its hands' fit out of the Linux INI until then - the fit of
2026-11-15 - and without controllers in the stand-in runtime a run would have had the
built-in fit. The runners now write that fit into OBVR-test.ini themselves, key by key
where the scenario sets none (`tools/hand_script_runner.py` `HARNESS_HAND_FIT`, the same
in `hand-script-run.ps1`, which has not run with it): the scenarios' hands are where
they were, and no longer the player's. Run with the reset INI in the slot
(`hand-fit-probe.txt --plugin <the reset OBVR.ini>`, 20261203-120903-slot1): the blade
-0.143 0.907 0.396, 23.3 degrees, its grip 0.4 -12.7 -1.6 cm - the numbers of the run
that read the fit of 2026-11-15 out of the live INI (20261203-103838-slot4). [M]

**The headset and the reset, 2026-12-03 evening.** Nadi's Windows run of the afternoon
(OBVR.dll 69f9ed22 of 84b2b53c, Index controllers; his log kept in
`artifacts/win-run-1203/OBVR.log`, not in Git): SteamVR on Windows answers what it
answered on Linux, to the digit - `"{indexcontroller}valve_controller_knu_1_0_right" has its
grip in "grip" - the fist's axis -0.033 0.964 0.266, its middle 0.000 -0.130 -0.015 m`, the
left hand mirrored - and both hands took it before their first pin; a draw with the left
hand (the sides switched) asked the controllers again with the roles swapped. Nadi after
the run: the hands' fit is fine ("Handkalibrierung ok", the OBVR session's record). [M the
log; Nadi's word]

A Quest 3 over Virtual Desktop names its controllers `oculus_quest_plus_controller_right`
and `_left` (the Quest 3 tester's log, 2026-11-11); SteamVR's files give that model the
Quest 2's `openxr_grip` and `handgrip` to the digit (SteamVR 2.19.6), so the Quest rows
above hold for it. [M the files]

"Reset both hands" (game/HandAdjust.cpp `ResetHandsToDefaults` writes the twelve keys) run
through its write and the hot reload: `hand-grip-reset.txt`, the hands at the fit of
2026-12-02, a Quest pair, the built-in values written into the INI at a mark
(20261203-190608-slot2, OBVR.dll 27dc0aa2 of main 6729fe2d, with beta 10's OBNG.dll 9168b201
in the slot). Before: the blade -0.185 0.823 0.537 (32.5 degrees), its grip -0.7 -8.3 -1.7
cm. The INI re-read once (170.8 ms), both hands' "takes its controller's grip" lines. After:
0.000 0.936 0.352 (20.6 degrees) and -0.7 -10.2 -0.2 cm, no "changed from its controller's
grip by hand"; the single pass through beta 10's OBNG as through today's. The page's button
itself was not clicked by the run. [M]

**Not verified:** how it feels on a Quest (a test build for the Quest 3 tester, 2026-12-03
evening: `dist/OBVR-0.3.0-handfit-test.zip`, not in Git - OBVR.dll 27dc0aa2 of main 6729fe2d
with the menus, sounds, staggers and textures changed since beta 8, the loading dome left
out); a two-hander, a blunt weapon, the bow hand and the fists, whose hold in the bone may
differ from the one-handed sword's; left-handed play in the game (the roles swapped are
covered by the unit test, and asked once in the Windows run above); in the game also not
run: a settings row stepped on a hand that has the controller's grip, the reset page's
button itself, and a controller SteamVR names late (their decisions are the unit test's,
the lines that act on them were not exercised); a player's height (the Weapon node's 8.8
cm scale with the figure).

**Open, to decide:**

1. Decided 2026-12-03: the first-fit guide does not open by itself for a hand in its
   controller's grip (above).
2. Which of a Quest's two poses feels right (`openxr_grip`, 20.6 degrees, is taken first;
   `handgrip` would be 5.0).
3. A controller with no grip pose at all (none seen yet): today's built-in fit stays.
4. *A "Blade angle" row* that turns the fit about the palm's axis in steps, for the one
   thing people want to tune. Small.
5. *The guide shows what is fitted:* the sword, or a handle through the fist, drawn in the
   frozen hand. Small to medium.
