# Alchemy at the mortar

Status: **spec and two probes (2026-12-03); stage 1's bench built on branch alchemy-1203 (see "Stage 1's bench as built"), the card on alchemy-card-1203 (merged in). [Alchemy] Enabled=0 by default until the first headset run.**
Addresses are Oblivion.exe 1.2.0.416. Marks: **R** read (in the EXE's bytes,
the reconstructed source `tes4decomp-public`, a game file, or a harness log),
**D** derived from what was read, **G** guessed.

Nadi's decisions (2026-12-03):
1. Every mortar and pestle in reach is a bench: one lying in the world (on a
   table, or put down by the player) and one held in the off hand.
2. A card over the mortar shows what the bowl's content would make (the
   potion's name and effects) whenever the content changes.
3. A short spec and two probes first; stage 1 is built afterwards, on the
   probes' results.

Design reference: the rival mod Chasms VR Oblivion
(`docs/design/alchemy.md` in github.com/chasmlol/chasms-vr-oblivion, MIT,
Rust; ideas only, no code taken). It draws the mortar and pestle as two
pieces of its own, makes the game's alchemy menu for a moment to work the
potion out, and presses the menu's Create in code.

## What the player does and sees (stage 1)

1. The player stands at a mortar (on a table, on the floor, or held in the
   off hand). Nothing about it changes until an ingredient comes near.
2. The player takes an ingredient (from the world, or from the tablet's
   inventory into the hand) and lets go of it over the bowl's mouth. It drops
   into the bowl, the game's "ingredient down" sound plays from the mortar,
   a short buzz in the hand. It lies in the bowl as itself, shrunk to fit.
3. The card appears over the mortar: the potion's name and its effects, as
   the game's alchemy menu would show them for this bowl at the player's
   skill. With nothing shared yet, it says so ("Nothing in common yet" - the
   wording is for the player, see AGENTS.md "Words the player reads").
4. Up to four kinds, each once (the game's menu rule). A fifth kind, or a
   second of a kind in the bowl, does not go in: it drops beside the bowl as
   any let-go thing does, and a short double buzz says no.
5. The player takes the pestle from the bowl with the main hand and works it
   round in the bowl. Each turn crunches (the game's sound), the hand buzzes
   while it grinds, the ingredients shrink.
6. All ground: the potion is made by the game (skill use, the message, the
   sound, the potion record or the one already made, the ingredients taken
   from the pack), and its bottle rises out of the mortar to be taken. With
   no shared effect nothing is made: the card has said so all along; the
   ingredients stay in the bowl, ground (see "The failure case").
7. An ingredient can be taken back out of the bowl by reaching into it with
   the free hand before it is ground.

## Probe 1: the model - one shape or two?

**Question.** Can OBVR hide the model's pestle and hang a pestle copy in the
hand, or is the pestle baked into the mortar's mesh?

**Answer: the pestle is its own shape in four of the five vanilla mortar
models; the novice mortar has it in the bowl's shape; every mortar's
collision is one convex body, so the bowl is solid to Havok.**

Evidence:
- The records (R, Oblivion.esm read with a script, 2026-12-03): the mortars
  (APPA type 0) are Novice 000105E3 and 000C7968 (`MortarPestleNovice.NIF`),
  Apprentice 0006E312, Journeyman 0006EE57, Expert 0006EE60, Master 0006EE68
  (`MortarPestle<Quality>.NIF`), and the Mixing Bowl 00081E6E / 00081E6F
  (`LowerClassBowl02.NIF`, a mortar by its record, with no pestle at all).
  Nadi's Linux load order adds Maskar's Oblivion Overhaul's
  `MOO\Clutter\Alchemy\mortarpestle.nif`, InfinitumCompendium's "Penny's
  Mortar and Pestle" (the master's model) and Better Cities' Mixing Bowl (R,
  the same script over the plugins).
- The files (R, the BSA read and the NIFs parsed with a script): Apprentice,
  Journeyman, Expert, Master: a root node, one `bhkCollisionObject` with one
  `bhkRigidBody` on one `bhkConvexVerticesShape`, and two `NiTriStrips`, each
  with its own texture. Novice: the same root and collision, one
  `NiTriStrips` (one texture) whose triangles fall into two unconnected
  pieces with exactly the two shapes' extents. Mixing Bowl: two shapes,
  collision a `bhkListShape` of seven boxes.
- In the game (R, `alchemy-probe-tree.txt`, run
  `artifacts/hand-script/alchemy-probe-tree/20261203-120312-slot4`, PASS; the
  four dropped at the feet, `Debug.AlchemyProbe` at mark `alchemy-tree`):

  ```
  apparatus FF000F88, base 0006E312 type 0, scale 1.00
  tree 0 BSFadeNode@@ "BASE Clutter\MagesGuild\MortarPestleApprentice.NIF" ... r 7.28, collision bhkCollisionObject@@
  tree 1 NiTriStrips@@ "MortarPestleNovice:2" ... 185 vertices, data bound -0.43 0.00 -1.62 r 5.94   <- the bowl
  tree 1 NiTriStrips@@ "MortarPestleNovice:3" ... 140 vertices, data bound 1.89 -0.07 0.74 r 5.31    <- the pestle
  its Havok body's world box 219.89 -1612.79 -257.55 to 236.54 -1597.34 -243.65
  apparatus FF000F87, base 000105E3 type 0
  tree 1 NiTriStrips@@ "MortarPestleNovice:0" ... 442 vertices, data bound 0.00 0.00 0.00 r 7.08   <- both in one
  ```
  The master's two shapes are the same (185 and 140 vertices, the same
  bounds). The shape names are leftovers ("MortarPestleNovice:N" in every
  quality), so the pestle is found by its place, not its name: the second
  `NiTriStrips`, the smaller bound, centred above and beside the bowl's.
- Measurements (D, from the file's vertices, object space, game units; 1 unit
  = 1.43 cm): the bowl spans x -5.07..4.21, y -4.64..4.64, z -5.60..2.37, so
  its axis is at x -0.43; the rim at z 2.37, outer radius about 4.6 (6.6 cm),
  inner about 4.0 (5.7 cm); the inner floor about z -5.0, about 7.4 deep
  (10.5 cm). The pestle runs 10.4 units (14.9 cm) from its tip
  (-0.52, -0.07, -3.76), resting near the floor, to (4.51, -0.02, 5.36) over
  the rim. The Havok shape stands 1.6-3.4 units beyond the mesh on every side
  (R, OBVR's `Measure:` line in the create run).

**What it means for the build (D):**
- Apprentice to Master: hide the pestle shape (its hidden flag, bit 0 at
  +0x18, as OBVR hides first-person nodes) and hang a clone of that shape in
  the main hand, as KeptOnBody hangs its copies. Medium, low risk (both done
  elsewhere in OBVR).
- Novice (the commonest mortar): one shape. Two honest routes: (a) clone the
  shape twice and in each clone collapse the other piece's vertices onto one
  point (each clone needs its own `NiTriStripsData`; the pieces are found by
  connectivity once per model and cached) - medium, with the engine unknown
  whether a clone shares its geometry data (open question 4); (b) keep the
  model whole and grind with the closed hand round an invisible pestle -
  small, honest, less physical. Recommended: (a), its first step being the
  probe of the data sharing, (b) the fallback that probe can force. The
  Mixing Bowl and mod models with one piece use (b).
- One convex hull round bowl and pestle: nothing can lie in the bowl by
  physics. The contents must be posed by OBVR (open question 1).

## Probe 2: the potion without the menu on screen

**Answer: route (a) works. The game's own `AlchemyMenu`, made and taken
down within one call in the hand update, gives the potion exactly as the
open menu shows it, and its own `CreatePotion` makes it. No menu mode seen
by the game, nothing drawn, nothing left changed once two fields are put
back. Its cost is the catch: 4-6 ms per call, 59 ms the first time in a
session.**

How the menu works it out (R, the reconstructed source; the shipped bytes
checked for CreatePotion, DoClick, Close, the destructor and
PopFromEnterStack): `AlchemyMenu::Create` (0x00593810) reads
`Data\Menus\dialog\Alchemy.xml` into a tile tree, attaches the menu
(`Menu::SetMenuTile`, which for a modal menu pushes 0x410 onto the
interface's enter stack: `AddToEnterStack` sets menu mode 3 and the menu
background flag at 0x00B42D54) and starts its fade (`PrepForVisibility`, a
timer). Choosing an ingredient (`RepairMenu::SelectIngredient`) sets
`pIngredientItem[slot]` and calls `UpdateIngredient` (0x00594F00), which with
`full` runs `UpdateListofEffects` (0x00593CD0). `CreatePotion` (0x00594CA0) is
the Create button. The menu's destructor (vtable 0x00A6B1B4 slot 0,
0x005936F0) pops it from the stack (forced; on an empty stack that sets menu
mode 4 and the background flag), unregisters it and deletes its tiles.

Routes:
- (a) the game's menu made unseen, used and taken down in the same call (the
  rival's route): exactly the game's numbers, name, value, weight, Create and
  potion merging; the risk is the interface's state.
- (b) OBVR's own copy of `UpdateListofEffects` (the effect matching, the
  engine's `CalculatePotion*` formulas called) and of `CreatePotion` (eight
  engine calls): no menu at all; the risk is drifting from the game and
  twice the addresses.
- What else hooks the menu: OBVR's own stack hooks (VRMenuBridge) are
  installed only with `Debug.NativeMenuLifecycleProbe` (R, Plugin.cpp).
  MenuQue is loaded in the Linux game (R, Data/OBSE/Plugins) and in Nadi's
  Windows order; whether it raises an "opened" event for a menu living one
  call is not known (G). The runs logged no error and no script reacted
  visibly (R, the Linux game's mods only).

The proof (R, `alchemy-probe-create.txt`, run
`artifacts/hand-script/alchemy-probe-create/20261203-120417-slot2`, PASS; the
apprentice mortar dropped at the feet):

```
interface before - menu mode 1, background 0, stack 0 0 0 (depth 0), 0 timers, alchemy menu none
interface with the menu made - menu mode 3, background 1, stack 1040 0 0 (depth 1), 1 timers, alchemy menu loaded
predicted - "Restore Fatigue", 2 ingredients, weight 0.200, Create on (user1 2)
predicted effect 0 - "Restore Fatigue": "Restore Fatigue 3 pts for 4 secs on Self"
made and filled in 59048 us, read 18 us, taken down in 148 us
interface after the take-down - menu mode 4, background 1, stack 0 0 0, 0 timers, alchemy menu none
the take-down left differences 0A0          <- menu mode and background, nothing else
interface restored - menu mode 1, background 0 ...; after the restore, differences 000
[alchemy-after, a second later] against before the last probe, differences 000
[alchemy-create: Apple x3 + Carrot x2]
before Create, ingredient 0003365D x3, 00033666 x2 in the pack
Create - the potion is new (00000000), x0 in the pack before
after Create, ingredient 0003365D x2, 00033666 x1 in the pack
Create made FF000F8E, x1 in the pack
made and filled in 3884 us, read and made 6545 us, taken down in 170 us
[alchemy-create-four: + Potato + Rice]
to make - "Restore Fatigue", 4 ingredients ... the potion matches one made before (FF000F8E)
after Create: 0003365D x1, 00033666 x0, 0003368C x0, 00033690 x0; Create made FF000F8E, x1 in the pack
made and filled in 5249 us, read and made 2550 us
[alchemy-create-fail: Human Heart + Orange, nothing shared]
to make - "Name Potion", 2 ingredients, weight 1.100, Create off (user1 1)
no effect shared - Create not pressed; not made, 000CD51C x1, 0007588E x1
```

Every `HandScript: state` line at the marks says `menu 0` and `active menu
none`; the monitor pictures at the marks show no menu. The real menu for
comparison (R, `alchemy-probe-menu.txt`, run
`artifacts/hand-script/alchemy-probe-menu/20261203-120422-slot4`, PASS: every
vanilla apparatus taken out, the apprentice mortar in the pack,
`player.equipitem` on it opens the menu the game's way): `the open menu's
mortar 0006E312, alembic 0, calcinator 0, retort 0`, `open menu - "Restore
Fatigue", 2 ingredients, weight 0.200, Create on`, `"Restore Fatigue 3 pts for
4 secs on Self"`; its picture `03-alchemy-menu-game.png` shows that line. The
two agree. Only this mortar, these ingredients and this skill were compared.

What the take-down needs (R, the runs): the fade timer cleared
(`InterfaceManager::ClearTimer` 0x00583CF0) before the destructor, the
mortar's `ItemChange` freed by OBVR (the destructor frees only the
ingredients'), menu mode (InterfaceManager +0x08) and the background flag
(0x00B42D54) put back. The destructor itself leaves the stack, the tile under
the cursor, the top menu and the timers as they were.

What it costs (R; one harness game, Linux, Proton, no SteamVR): the first
make in a session 59 ms (the XML read and parsed), then 3.9 / 5.2 / 4.9 ms to
make the menu and set the ingredients, 0.02 ms to read it, 2.6-6.5 ms for
Create (the game's own, with its inventory change and message), 0.15-0.17 ms
to take it down. **In the headset that is a stutter (11 ms a frame).**

**Recommended route: (b) for the card, (a) for Create.** The card on every
change through OBVR's own copy of the rules (pure logic, microseconds,
tested), checked against the game's menu at every Create (a self-check line
when they differ). Create through the game's menu, where its message and
sound accompany a one-time stall. The first route (a) of a session made while
the player walks up to a bench, so the 59 ms cold read never lands on the
drop. Other options weighed: keeping the menu alive between changes (its
tiles hang under the menu root and would be drawn, G) and caching the parsed
XML (an engine change, larger).

## The rules taken from the game

| Rule | Where the game has it | Mark |
|---|---|---|
| A mortar is needed; the best of each apparatus kind the player carries is used | `Actor::EquipObject` 0x005FAEA0, APPA case: `InventoryChanges::GetBestApparatus` for each of the four kinds, `AlchemyMenu::Create(mortar, alembic, calcinator, retort)`; without a mortar the `sNoMortor` box | R (source) |
| Not in combat unless `iAllowAlchemyDuringCombat` | same place: `IsPlayerCharacterInCombat` and `sCanNotEquipAlchemy` | R (source) |
| Four ingredient slots, each kind once | `pIngredientItem[4]`; `RepairMenu::SelectIngredient` 0x005D0A20 empties another slot holding the same kind | R (source) |
| How many effects of each ingredient count | `MagicSystem::GetWortcraftEffectCount` 0x0041BA00 by the Alchemy skill's level: the `iWortcraftMaxEffects*` settings | R (source) |
| The potion: effects shared by any two ingredients among the known ones; a master's single ingredient gives its first effect | `UpdateListofEffects` 0x00593CD0 | R (source) |
| Strength: mortar quality and luck-modified skill (`CalculatePotionStrength`), then the retort (beneficial), alembic (hostile) and calcinator (both) per effect; each magnitude and duration rounded, at least 1 | same | R (source) |
| Name: the first effect's name unless the player typed one; the value `strength * fPotionGoldValueMult`; weight the ingredients' mean | same, `UpdateIngredient` 0x00594F00 | R (source) |
| Create: skill use (`UseSkill(ALCHEMY, potion creation)`), the potions-made stat, an existing potion with the same effects and name reused (`DoesPotionMatch` 0x0044A750), else the new one registered as a created form (`AddCreatedBaseObject`, so it is in the save), with `Potion01.NIF` or `PotionPoison.NIF`; `sPotionSucceded` shown, the create sound; one of each ingredient removed | `CreatePotion` 0x00594CA0 | R (bytes and source) |
| No shared effect: the Create button is off; nothing is made, nothing lost | `UpdateListofEffects` sets the button's user1 to 1; `CreatePotion` checks nothing itself | R (source) |
| `sPotionFailed` ("Your potion failed and your ingredients were lost") | defined in the settings, no reader found in the reconstructed source (grep over `src/`) | R (grep), D: unused by 1.2.0416 |
| Ingredients lying in the world are someone's | the pickup through `TESObjectREFR::Activate` reads the owner and hands an owned item to the crime (GameAddresses.h kRefActivate notes) | R (OBVR notes) |

The rival's failure rule (the game's failure words, one of each ingredient
lost) is its own design: the vanilla menu never fails, it only refuses. Stage
1 follows the game: nothing shared, nothing made, nothing lost (D).

## States and transitions

Per mortar ("bench"); at most four benches live at once (G: a cap, nothing
measured). Every visible change follows the no-flicker rule (global
CLAUDE.md, docs/flicker-inventory.md): prepared, then shown; the old state
stays until the new one is ready.

| State | What is in the world | The card | Entered when | Left when |
|---|---|---|---|---|
| Idle | the game's mortar as the game draws it | none | a mortar is in reach (the player's cell, 150 cm) | an ingredient is let go over its mouth -> Filling; out of reach -> gone |
| Filling | the ingredients in the bowl, posed by OBVR; pestle in the bowl | name and effects, or "nothing in common yet" | the first ingredient goes in | the pestle grinds -> Grinding; the last ingredient taken out -> Idle |
| Grinding | as Filling, the ingredients shrinking | unchanged | a stroke with the pestle in a filled bowl | all ground and an effect shared -> Made; all ground, none shared -> Ground (failure) |
| Made | the bottle rising out of the bowl (0.9 s), then waiting above the rim | the card fades out as the bottle rises | Create ran (one frame, see "Making the potion") | the bottle taken -> Idle; not taken in 45 s -> the bottle goes to the pack (G: the rival lets it fall to the game) |
| Ground (failure) | the ground ingredients stay in the bowl | "nothing in common" stays | all ground, nothing shared | an ingredient added (it may share now) -> Grinding; taken out -> Filling |

Transitions, each with its frames:

- **Ingredient over the bowl -> in the bowl.** The decision is the release
  (as the mouth's eat and the chest's stow: `vr::StepStow`): let go with the
  hand's centre over the mouth's disc (radius of the bowl's inner rim plus 2
  cm, D from Probe 1) and above the rim, not faster than 2.5 m/s (the
  rival's number, G for us). Frame N: the release seen, the bowl's rules
  asked (`alchemy::BowlTakes`); frame N: the ingredient's reference posed in
  the bowl and its Havok body made keyframed (or its collision taken off -
  open question 1) before the frame's draw, so no frame shows it falling.
  The card's new text is worked out on the same frame (route b, cheap) but
  its overlay is painted into the back texture first and swapped in only
  when painted: the old card stays until then.
- **Taken back out.** The free hand closed inside the bowl's mouth takes
  the top ingredient (the hand's grab, as today). The card keeps the old
  text until the new one is painted.
- **The mortar picked up with content.** The mortar is a small object
  (form type 0x13, radius under 21 units: `game::IsSmallHeldObject`), so the
  hand holds it fixed (holding-objects-spec part 4). The contents are posed
  from the mortar's node every frame after the hold has placed it, so they
  move with it in the same frame. Tipped past 60 degrees, they spill: each
  ingredient's body is given back to Havok with the bowl's speed.
- **Held mortar in the off hand.** The same bench; the pestle in the main
  hand. Grinding with the off hand moving is allowed (D: the stroke is
  measured relative to the bowl).
- **Walking away.** Out of reach (150 cm from the mortar's mouth, G) the
  bench sleeps: the card goes (fade out), the contents stay posed in the
  bowl as world references (they are where they lie). Back in reach, the
  bench wakes with the same contents (a refresh of the card, old text first).
- **A cell change** (door, fast travel): the contents are world references
  in the mortar's cell; they stay there, posed where the bench left them.
  Whether Havok lets them fall when the cell loads again is open question 2.
- **Saving and loading mid-way.** The contents are ordinary world
  references (their place and ownership save with the cell). What the save
  does not keep is that they are "in a bowl" and how far they are ground.
  Stage 1: after a load, ingredients found inside a mortar's bowl volume are
  taken as in it, unground (D; no co-save). A co-save record (as the potion
  belt's 'OBPB') is stage 2.
- **A menu opens** (pause, inventory, dialogue, the game's own alchemy
  menu): the bench freezes, the card is hidden with the other world overlays
  as menus hide them, the unseen menu is never made while any menu is up
  (`alchemy::UnseenMenuAllowed`). Closing the menu shows the card again as it
  was. The game's own alchemy menu (from the inventory) works as ever.
- **Combat starts** while ingredients are in the bowl: grinding goes on, the
  potion is not made (the game's rule); the card's last line says "Not while
  fighting" (wording G), the bowl waits and tries again once combat ends.

## The card

- **What:** the potion's name (the game's: the first effect's name, or a
  name the player gave it - stage 1 never asks for a name) and each effect's
  line as the menu writes it (the effect tile's text: name, magnitude,
  duration, e.g. "Restore Fatigue 5 pts for 9 secs"; R from the menu's tile
  text, see Probe 2), with the effect's icon from the game's `Icons\` path
  (the tile's user1). With nothing shared: one line, no name.
- **Where:** 12 cm above the bowl's rim, turned to the eyes about the up
  axis only (it never tilts with the head), 14 cm wide (G, to be tried in
  the headset).
- **How it appears:** an OBVR overlay (`ui::CanvasOverlay`, as the enemy
  bars and the hint signs). Painted first, shown after: hidden (alpha 0)
  until its first picture is in the texture, then faded in over 0.15 s;
  a change repaints into the texture while the old picture stays up; out of
  reach it fades out over 0.15 s and only then is the overlay hidden.
- **Why OBVR's own painter and not the game's menu tiles:** the game's menu
  can only live for one call (Probe 2), its tiles are gone before the frame
  is drawn, and making it per change costs 4-6 ms. The text comes from route
  (b) in the game's own wording (the effect name, "pts", "secs", "on Self" as
  the menu's effect line has them - to be matched against route (a)'s tile
  text by the self-check); the picture is OBVR's (the enemy bar's gold frame).

## The card's prediction (built, branch alchemy-card-1203)

The potion the bowl would make, from OBVR's own copy of the game's rule -
route (b) - fed by the game's records and settings at run time.

- **Pure:** `game/AlchemyPredictLogic.h` (`PredictPotion`: which effects, in
  what order, magnitude, duration, poison, value) and
  `game/AlchemyPredictText.h` (the name and each effect line in the menu's
  words). Read for understanding in the reconstructed source, checked in the
  shipped bytes (rea-all `0x593cd0.c`, `0x46afc0.c`); no code copied. The
  rule as built, each point R from the bytes unless marked:
  - known effects per ingredient: `iWortcraftMaxEffects*` by the skill level
    of the Alchemy skill's **base** value (`iSkill*Min`);
  - a master (level 4, base value) with one ingredient: its first effect;
  - else the present pairs of slots in the menu's nested order (0-1, 1-2,
    1-3, 0-2, 2-3, 0-3, then 1-2, 2-3, 1-3 and 2-3 again for a missing slot
    0 or 1), first's effect i against second's j under the known count; a
    match (the same id, and the same actor value when the **first** has the
    skill/attribute flag 0x180000) adds a copy of the first's effect unless
    the potion has it (HasEffect: its own actor-value rule, disabled effects
    skipped);
  - strength `fPotionMortPestleMult * mortar quality + luck-modified skill`,
    the quality being the record's float **truncated to a byte** (10, 25, 50,
    75, 100 in Oblivion.esm, R read with a script);
  - poison: every enabled effect hostile;
  - per effect the apparatus set (retort 1, alembic 2, calcinator 3, retort
    and calcinator 4, alembic and calcinator 5), **kept from the effect
    before** when this one's apparatus is missing (the bytes set it to 0
    once, before the loop) - derived to change no number, since the kept set
    then multiplies by a quality of 0 (D, from the formulas);
  - by the setting's NO_DURATION / NO_MAGNITUDE one of the three formulas, or
    none (1 and 1); the formulas' own quirks kept (set 5 adds the
    calcinator's term twice; set 1 with a hostile effect takes the alembic's
    line in the duration formula; a poison gets no apparatus bonus but the
    calcinator's);
  - each rounded half up, at least 1; the value `(int)(strength *
    fPotionGoldValueMult)`;
  - the name: the first effect's (`Fortify`, `Restore`, `Drain`, `Absorb`,
    `Damage` + the actor value's name for those families), `sNamePotion`
    with none; the line: name, ` %d pts|pt|%|ft`, ` for %d secs|sec`, ` on
    Self|Touch|Target` unless a poison.
- **Readers:** `game/AlchemyPredictRead.cpp` (the ingredients' effect lists
  through the game's dynamic cast, each effect's id, range, actor value,
  script data, its setting's flags and base cost; the player's base Alchemy
  `0x005F1910` and luck-modified skill `0x005E0430`, both the game's own
  functions; the qualities through `TESQualityForm::GetFormQuality`
  `0x0046E3F0`; actor value names `0x00565CC0`; entry bytes checked) and
  `game/AlchemyPredictSettings.cpp` (17 floats, 9 ints, 18 strings of the
  GameSettingCollection, each checked by its own name, read on every
  prediction - a mod's or `setgs`'s value counts at once). Nothing of the
  game's numbers is written into OBVR.
- **Arithmetic (G):** the game's x87 code runs at Direct3D 9's 24-bit
  precision; OBVR's is float per step, double where the reconstructed source
  keeps one, `pow` from msvcrt where the game has its own CRT's. They can
  differ only at a .5 boundary of a rounding; the check below would show it.
- **The check at every Create:** `alchemy::CheckMenuAgainstPrediction(menu,
  when)` compares the prediction for the menu's own slots and apparatus with
  what the menu shows (name, every effect line, the Create button, the
  value). A difference is logged ("Alchemy predict: ... DIFFERS ...", at most
  16 a session); with `[Debug] AlchemyPredictCheck=1` every comparison and
  the menu's lines are logged. **The bench's Create (route a, the core's
  part) calls it after the ingredients are set and before `CreatePotion`.**
- **The check table:** `[Debug] AlchemyPredictCheck=1` and
  `AlchemyPredictCases=` (cases separated by `;`): at a mark `alchemy-check*`
  the game's own menu, opened the game's way, is filled with each case in
  turn as its own selection fills it, read and compared
  (`game/AlchemyPredictCheck.cpp`, scenarios
  `alchemy-predict-table-{a,b,c,d}.txt`). `tools/alchemy-predict-fixtures.py`
  turns the runs' logs into `tests/AlchemyPredictFixtures.inc`, which
  `alchemy_predict_test` runs through the pure function.

### How exactly it matches

R, the runs of 2026-12-03 (Linux, Proton, no SteamVR, the harness's game
with Nadi's Linux load order; DLL of branch alchemy-card-1203): **504 of 504
cases match the game's own menu** in name, every effect line, the Create
button and the value; `tests/AlchemyPredictFixtures.inc` (generated from the
four logs) makes `alchemy_predict_test` reproduce all 504 from the inputs OBVR
read.

| Run (apparatus) | Skill / luck steps | Cases a step | Matched |
|---|---|---|---|
| a: apprentice mortar (25) | 5/50, 30/50, 55/50, 80/50, 100/50, 55/0, 40/100 | 18 | 126 of 126 (`alchemy-predict-table-a/20261203-124852-slot2`) |
| b: master mortar, alembic, calcinator, retort (100 each) | the same | 18 | 126 of 126 (`-table-b/20261203-125544-slot4`) |
| c: novice mortar (10), journeyman retort (50), apprentice calcinator (25) | the same | 18 | 126 of 126 (`-table-c/20261203-125549-slot1`) |
| d: expert mortar (75), expert alembic (75) | the same | 18 | 126 of 126 (`-table-d/20261203-125624-slot2`) |

The 18 cases (the scenario files list them): Apple + Carrot; Apple + Pear
(the fourth effects, expert up); Nightshade + Harrada (a poison); Bone Marrow
+ Harrada (three hostile, Paralyze duration only); Human Heart + Orange
(nothing); Alkanet + Arrowroot (Restore Intelligence vs Agility: no match);
Alkanet + Watcher's Eye (Light in feet); Alkanet + Foxglove (percent);
Clannfear Claws + Mandrake (Cure Disease, neither magnitude nor duration);
Aster Bloom + Bergamot (Dispel, magnitude only); Carrot + Blister Pod
(Night-Eye, duration only); four ingredients (Apple, Pear, Bone Marrow,
Harrada: the pair order, a mixed potion); Apple alone (a master's single
ingredient); Apple + Cheese Wheel (Damage Luck, Fortify Willpower: the
attribute prefixes); Felldew + Greenmote (script effects, base cost 0);
Probe 2's four; three ingredients; Blackberry + Fire Salts. 380 had Create
on, 124 off.

What the runs showed beyond the plan (R):
- **The game's settings are not vanilla in this load order** (Maskar's
  Oblivion Overhaul): `fPotionMortPestleMult` 0.125, `fPotionGoldValueMult`
  0.1, `fMagicCostScale` 1.28, `fPotionT1MagMult` 8, the apparatus factors
  changed too. A copy with vanilla's numbers written in would have been wrong
  in nearly every case; read at run time, it matches.
- **AddActorValues.dll hooks `ActorValue::GetActorValueName` (0x00565CC0)**:
  the first run failed the entry check. The readers only call that entry, so
  a plugin's jump there is the game's function as the game itself calls it
  and is taken (logged once); other bytes still refuse.
- A script effect's base cost of 0 makes the duration infinite; x86's
  truncation gives 0x80000000 and the menu's rule lifts it to 1 ("Felldew
  Effect for 1 sec on Self"). The copy says so explicitly (the conversion is
  undefined in C++; the ASan build caught it).
- Not covered (unverified): a rounding exactly at a .5 boundary where x87
  and OBVR's float steps part (none met in 504); a player-typed name (the
  bench never asks); Open/Lock effects (no ingredient has them); a UI mod
  that renumbers the menu's tiles (the check reads them, the prediction does
  not); Windows.

### What it costs

R, the card run `alchemy-card/20261203-125147-slot1` (the `[Debug]` trace,
2704 frames at the stand-in's 72 Hz; no SteamVR, so the overlay calls go to
the stand-in runtime):

| What | When | Measured |
|---|---|---|
| The prediction and the words (readers, rule, text) | on a change of content, once a second while up | 9-43 us, mean 12 us (28 builds) |
| The effect icons | on a change | 3 us cached; 139-245 us when a DDS is read the first time |
| The card's picture (paint 640x320 and upload) | only when what it says changed | 368-419 us, mean 404 us (5 paints) |
| The step, the card hidden or under a menu | every frame | 0.6 us mean |
| The step, the card up | every frame | 142 us mean, worst 2.3 ms |

The 142 us a frame while up is `CanvasOverlay::Show`'s hand-over: it passes
the texture to OpenVR (interop bracket, `SetOverlayTexture`) on **every**
frame, as it does for the enemy bars and the signs, whether or not the
picture changed (D: the card's own work is the 0.6 us of the hidden frames).
The worst frame (2.3 ms) is the stand-in's once-a-second walk of the cell's
references (`Debug.AlchemyCardTest` only; the bench's view has none) - G,
not separated by the trace. Under SteamVR the hand-over is not measured.
Handing the texture over only after a repaint would take that cost off every
overlay of this kind; it is CanvasOverlay's behaviour for all of them, so it
is a decision with a headset test, not part of this change.

## The card as built (branch alchemy-card-1203)

- **Route: OBVR's own overlay** (`ui::CanvasOverlay`, as the enemy bars, the
  holster and hint signs), not the game's info element. Why: the game's tiles
  live in its 2D menu layer, which in VR is a flat panel elsewhere, not a
  thing in the room over the mortar; the card has to hang over the bowl,
  turned to the eyes, and CanvasOverlay already does that with its paint,
  upload and fade (cheaper: nothing new to build or reverse-engineer). The
  game's own effect icons are used (the effect setting's `TESIcon`, loaded
  and cached by `game::ItemIcon`, shrunk to 32 px).
- **Files:** `ui/AlchemyCardLogic.h` (pure: the fade, which content is
  painted, a gap, a menu; the place; the ground bar's steps),
  `ui/AlchemyCardPainter.{h,cpp}` (the words for the player and the
  picture), `ui/AlchemyCardSource.{h,cpp}` (the bench's view or the stand-in;
  the content built on a change), `ui/AlchemyCard.{h,cpp}` (the frame step),
  `camera/hands/Alchemy.{h,cpp}` (the check table and the card, called from
  the bench's own step `camera/hands/AlchemyBenchHands.cpp`, so
  UpdateHandMode does not grow; the card's overlay warms itself once at the
  first world frame instead of joining CameraHook's warm list).
- **What it says** (AGENTS.md "Words the player reads"): the game's name for
  the potion (gold; a poison's in green with a "Poison" tag), up to five
  effect lines in the game's own words with the effect's icon ("+2 more"
  past five), a thin bar for the ground share while the pestle works; with
  one ingredient and nothing yet "Nothing yet / Add another ingredient.",
  with more "Nothing in common / These won't make a potion."
- **Where:** 12 cm over the bowl's top (the mortar model's rim, Probe 1),
  upright and turned to the eyes about the up axis only; 18 cm wide (G: the
  spec's 14 cm grown so the lines' letters are 3-4 mm; the headset decides).
  The picture is bottom-aligned on its canvas, so the card's lower edge does
  not move when what it says grows or shrinks.
- **States, frame by frame (Nadi's no-flicker rule):** hidden until wanted
  (a bench up with ingredients, Filled or Grinding, a prediction, the head
  seen, Full VR, in the world) and a content exists; the alpha is given
  before the overlay is shown and starts at one frame's step (0.07 at 90
  Hz), rising to 1 in 0.15 s; a new content is copied and painted within the
  same `Show` call (paint and upload before the compositor sees the frame),
  so the old picture is up until the new one is in the texture; a gap in the
  view shorter than 0.12 s changes nothing; out of reach it fades out over
  0.15 s carrying the **old** content (a newer one is not painted while
  fading out) and is hidden only at 0; wanted again mid-fade it rises from
  where it was; a menu hides it at once and gives it back as it was; a long
  frame moves the fade by at most 0.1 s; NaN, negative and zero steps are 0.
- **Cost by construction:** the prediction runs only when the bench's
  revision, the mortar or the ground bar's twentieth changes, and once a
  second while up (the skill can change); the picture is repainted only when
  what it says changed (compared field by field); no allocation per frame
  (the views, the candidate and the potion text are made once); nothing per
  eye.
- **Logs:** a bounded 24 lines (content changes, appears, gone);
  `[Debug] AlchemyCardTrace=1` writes each frame's phase, alpha, overlay
  state, content and painted revisions, the view's revision and the step's
  time; at every hand script mark a line with the state and the measured
  costs, and the picture as painted (`OBVR-AlchemyCard-<mark>.bmp`).
- **Stand-in until the bench feeds the view:** `[Debug] AlchemyCardTest=<up
  to four ingredient form ids>` shows the card over the nearest mortar of the
  player's cell (3 m, searched once a second) as if those lay in its bowl.
- **Evidence (R, `alchemy-card.txt`, run `alchemy-card/20261203-125147-slot1`,
  PASS):** Apple + Carrot "Restore Fatigue" faded in over 10 frames (72 Hz,
  the first at 0.09), then four ingredients, "Nothing in common", "Nothing
  yet", the alchemy menu over it (hidden at once, 213 frames, back at full),
  the stand-in emptied (faded out over 10 frames, then hidden). Over the 1864
  traced frames: no frame up at alpha 0 or without a content, no frame whose
  painted content lagged the newest outside a fade-out, no dip in a fade-in,
  no rise in a fade-out, no frame down outside a menu while shown. The
  pictures as painted are beside the log (`OBVR-AlchemyCard-<mark>.png`).
- **Only a headset shows** (an overlay is composed by SteamVR, which a
  `--no-steamvr` run does not run; its film has no card): the card in the
  room over the bowl, its size and legibility at arm's length, the fades as
  the eyes see them, how it sits against the world (depth, no occlusion by
  the table: an overlay is always on top), and the hand-over's cost under
  the real runtime.

## Stage 1's bench as built (branch alchemy-1203, 2026-12-03)

Code: `game/AlchemyBenchLogic.h` (the state machine, pure), `vr/AlchemyGrind.h`
(the gesture and the lift-out, pure), `game/AlchemyBench.{h,cpp}` (the frame),
`game/AlchemyBenchWorld.{h,cpp}` (benches found, the grab followed, the make),
`game/AlchemyBenchScene.{h,cpp}` (the copies, the pestle),
`game/AlchemyUnseenMenu.{h,cpp}` (the probe's menu code, now shared by the probe
and the bench), `camera/hands/AlchemyBenchHands.cpp` (the hands; called where
the probe was called in UpdateHandMode, before the grab, so a claimed grip is no
engine grab). What the card reads: `game/AlchemyBenchView.h`.

**The content's route, chosen (D): the ingredients are in the pack from the
moment they go in; the bowl shows OBVR's copies.** An ingredient let go over
the mouth is taken into the pack the game's way at once
(`TakeIntoInventoryQuietly`: its activation, owner and crime the game's; the
game's ITMIngredientDown 00089772 at the mortar instead of the pickup sound),
and a copy of its model (`LoadModelCopy`, its collision object let go) hangs
under the mortar's root node in the bowl, shrinking to 40 % as it is ground.
The bench keeps only a record (which kinds, how far ground). Why: the copies
have no Havok body, so open questions 1 and 2 (posed references falling,
settling on a cell reload) do not arise; the copies go wherever the mortar's
node goes (carried, on a table); and nothing can be lost - when the record goes
the ingredients are simply in the pack. Route A (world references posed in the
bowl, keyframed) was **not probed**: route B removes the risk by construction;
the evidence for B is the per-frame trace below. What B gives up: an
ingredient cannot fall out of a tipped bowl (stage 2 if wanted).

**Save, load, cell change (D, chosen):** stage 1 keeps no record across them.
At a load (the player out of the world), a cell change, or the mortar's 3D
made anew, the record is forgotten and the copies go; the ingredients are in
the pack ("Alchemy bench: forgotten <form> - x<n> in the pack"). Also when
another bowl gets an ingredient (one record at a time) and when the bench is
switched off. Walking away keeps it; coming back finds it as it was.

**The states** (`alchemy::BenchState`, the view's values): Empty, Filled,
Grinding, PotionReady (a bottle waits; the potion is in the pack already),
Ground (all ground, nothing shared: nothing made, nothing lost, grinding does
nothing more, the ingredients can be taken out; another ingredient makes it
Grinding again). A menu up freezes everything (no drop, no stroke, no lift, the
bottle's time stands); the game's answer to a make already asked is taken even
then. Not in combat: the ground bowl waits (`PlayerInCombat`) and the make is
asked when the fight ends (`iAllowAlchemyDuringCombat` not read: G). A make
the game refused (the engine not as read, a menu) is not asked again until the
content changes (no 4-6 ms per frame).

**Reach** 2 m from the eyes (G; the spec's 150 cm left a mortar at a standing
player's feet out: 1.66 m, 20261203-124427-slot2). Mortars found by a walk of
the player's cell once a second within 4 m; per frame only those (at most 8)
are measured, the model read again only when the mortar or its 3D changes.

**The pestle** (apprentice to master: the model's second shape, the smaller
bound): the main hand's grip closing within 10 cm of its grip point (two thirds
up from the tip, G) hides the model's shape (app-culled bit, with OBVR's
reference on it) and hangs its clone under the mortar's root, placed each frame
from the controller's pose (the pestle's axis along the controller's up, the
tip under the little finger, G). The first-person "Weapon" node was tried
first: in Full VR the drawn arms are the body's and it stood 25 cm from the
hand (20261203-200700-slot2). The grip opening, the bench out of reach or a
menu: put back. While held, that hand's grip is the bench's (no engine grab).

**A load ends the record**: a load can bring back the same mortar reference
and 3D with the saved state over them (20261203-200043-slot1), so xOBSE's
PostLoadGame message (8) counts loads (`game::GameLoadCount`) and a new count
forgets the bowl like a cell change.

**The novice and the bowls without a pestle** grind with the closed hand
(Nadi's fallback): a hand closed inside the mouth of a bowl with content is the
bench's (no engine grab, so it does not lift the mortar); moved round near the
floor it grinds. The split (Nadi's first choice) is probed, not built: a hand
script mark `alchemy-split*` clones the novice's one shape and logs whether the
clone shares its `NiTriStripsData` ("Alchemy bench: split probe - ..."). **Not
run yet.**

**Taking one back out:** a hand closed inside the mouth of a bowl with content
and lifted 6 cm over the rim having ground less than half a stroke takes the top
ingredient: one of it dropped from the pack into that hand (`DropItemForm`, held
as the inventory's grab holds one).

**The bottle:** Create puts the potion in the pack (the game's); a copy of its
model rises from the floor to 12 cm over the rim in 0.9 s (eased out, never
sinking); a hand closing within 10 cm of it gets one dropped from the pack into
the hand. Left there 45 s, walked away from, or the next ingredient put in: the
copy goes, the potion stays in the pack. Chosen over a world bottle with a
keyframed body: no Havok on a rising bottle, and "goes to the inventory if left"
costs nothing (it is there).

**Create:** the bench's own mortar's quality (not the best in the pack: a
design choice, D), its ingredients in the bowl's order (the effects' order
follows it), the card's prediction checked against the menu before
`CreatePotion` (`alchemy::CheckMenuAgainstPrediction`, the card agent's). The
first make of a session's 59 ms file read happens once while the player is
within 4 m of a mortar ("the game's alchemy menu warmed"; measured 49-112 ms in
the harness runs, the interface after 000).

**Feel numbers** (constants named in `vr/AlchemyGrind.h` and
`game/AlchemyBench.cpp`, not settings until the headset decides, open question
7): stroke 9 cm, 4 strokes an ingredient, the tip counts within 2.5 cm over the
floor (10 cm under it, 2 cm outside the wall), 0.8 m/s cap, 5 mm jitter dead
band, an up-and-down move counts half; haptics 0.8 a stroke, 0.15-0.5 every
0.1 s while grinding, 0.5 on an ingredient in, a double beat (0.09 s apart) on
a refusal; COrganicSmall 00097C61 per stroke.

**Tests** (red first, green now; plain and ASan, 390/390 2026-12-03 20:35 with main merged in):
`alchemy_bench_test` - every state and flow frame by frame with the view's
no-flicker invariants checked on every frame (a state that contradicts the
content, content changed without the revision, a share going back): filling,
refusals (a kind twice, a fifth, not an ingredient), 200 frames of the same
drop (one take), 50 frames of a lift (one give), grinding and making, 50
strokes in one frame, nothing shared, combat, a menu (incl. the answer taken
under it, a minute with the bottle not running out), walking away, another
bench, a load, the pack losing a kind, the bottle (taken, 45 s with jittered
frames 1/120-1/30, walked away, the next ingredient), a refused make not
asked again, the geometry and the pestle's turn, the feed mark's kind. `alchemy_grind_test` -
circles at 90, 72, 30 Hz and jittered frame times (19 strokes each of 1.8 m),
20 s of a still hand with 2 mm noise (0 strokes), a frame lost in every 30 (18
against 19, no jump), a 3 m/s flick (capped: 17), pounding (12.8 cm of 48
counted: the dead band eats the turns), outside the band, the lift.

**Harness** (`--headless --no-steamvr --parallel`; evidence lines: "Alchemy
bench trace:" per frame after each mark with [Debug] AlchemyBenchTrace - the
state, the copies, the tip, and the mortar's root and both hands in the hand
script's frame -, "MISMATCH" on any frame where the record and the copies
shown differ, "cost before mark"). All five **PASS** on one build (main merged
in, OBVR.dll f8d7a89a, 2026-12-03 20:37-20:41), no MISMATCH in any:
- `alchemy-bench-place.txt` (20261203-203902-slot1): the mortar set down,
  found as a bench, the menu warmed (47.0 ms, interface 000).
- `alchemy-bench-drop.txt` (20261203-203714-slot1): an apple pulled into the
  right hand and let go over the bowl - into the pack quietly, its copy in the
  bowl; the carrot fed (`alchemy-feed-00033666`: one dropped from the pack 10 cm
  over the mouth and let go there once its 3D is attached); the left hand closed
  in the bowl and lifted: the carrot back into it; a second apple refused.
- `alchemy-bench-grind.txt` (20261203-203734-slot2): the pestle taken, the
  circle round the floor (the tip in band on 503 traced frames), "Restore
  Fatigue" made through the unseen menu (5.9 ms), the bottle risen and taken
  into the hand, the pestle put back.
- `alchemy-bench-menu-up.txt` (20261203-203922-slot2): a carrot fed under the
  inventory stays out; fed again after it closed, it goes in (2 in the bowl).
- `alchemy-bench-load.txt` (20261203-204039-slot1): the apple in, saved, the
  save loaded: the record forgotten ("a game loaded"), the apple x2 in the pack.
- `alchemy-probe-create.txt` **PASS** after the menu code moved
  (20261203-124502-slot1).
- Not written: carrying the mortar with content (the copies are children of
  its root, so they follow by construction - unproven in a run), the novice's
  fist bench, films (`--record`).

What the first runs of these (20261203-195639 to -200043) failed on, and the
fixes: the console's `player.drop` threw the fed carrot 14.9 m away (now the
feed drops from the pack over the bowl); taking a fed reference in the frame it
was dropped crashed in `TES::IsCellLoaded` from `QueuedReference::Attach`
(0x0043F8C0 from 0x0043B000: the queued model attached to a reference no
more - now it waits for the 3D, one frame in the runs); a load kept the record
(now `GameLoadCount`); the pestle's tip stood 25 cm off (now the controller's
pose); scripted hands jumping a metre in one frame shoved or flung the mortar
(now they come in a centimetre a frame).

**A hand at the mortar stands out of the world** (`vr::StepKeepOut`,
`game::AlchemyBenchKeepsHandOut`, read by camera/hands/WorldPush.cpp): within
30 cm of the mortar's middle (6 cm under the rim) a hand has no Havok body and
no ray push, the way the hands' bodies stand out while a dropped weapon waits,
and the mortar's own body is left alone by every push and contact kick
(`game::AlchemyBenchStillBody`, checked in game/WorldPush.cpp beside the held
body - the hand's contact kick lifted it with the open hand rising out of the
bowl, 20261203-205002-slot2);
back in only past 36 cm, where its body (0.19 m from the grip, any way it
points) cannot touch the apprentice mortar (0.105 m from its middle to its
rim's edge, G for the bigger mortars). Without it the hand working in the bowl
shoved the mortar: 6.7 cm in a drop run that passed (-203714-slot1), 8.6 cm in
-201944-slot1, 21 cm in -202357-slot3, and in the grind run -204354-slot2 the
circling hand moved it 5.6 cm and the bottle's hand then took the mortar up -
both scenarios failed about one run in two. Tried first and taken out: the
mortar in the player's collision group while a hand is near
(`game::PassDroppedBody`) - it still moved 14 cm (-202941-slot1), and its group
came back by the node's bound grown with the bottle, the hand inside its shape:
the mortar flew 5 m (-203107-slot1). What the hand standing out costs: a hand
at the bench pushes nothing else there either (in the headset unverified).

**Performance** (the bench's own step, QueryPerformanceCounter round it, the
five runs above): mean 1.1-2.7 us a frame (16.2 us in the grind run, which logs
a trace line every frame), worst 0.46-1.24 ms on the frames that take an
ingredient in or drop one (the model copy and the take). Apart: the frame that
warms the game's menu, 45.1-48.1 ms once when a mortar first comes within 4 m,
and the make, 5.9 ms. **The warm frame was a 45 ms hitch** - moved from the
first make to the approach, not removed. Since 2026-12-13 it is made while the
view is black after a load (see "The warm in the black" below). Per frame otherwise: at most 8
distance checks, one grab read, the copies' transforms written only when they
change; the cell walk once a second; nothing per eye; no allocation per frame.

**Unverified:** everything in the headset (feel, the pestle's turn in the
hand, the haptics, whether a closed hand in the bowl is ever meant as a grab of
the mortar); Windows; the novice split; carrying; the mixing bowl's and mods'
bowl numbers (from the bound's ratios, G); filling a mortar held in the off
hand (the engine's one grab holds the mortar, so the main hand cannot hold an
ingredient as well - only grinding works on a held mortar in stage 1).

## The warm in the black (2026-12-13)

The menu's first make after a load costs 45-63 ms in one frame; the next make
about 6 ms. Where it is warmed decides whether the player sees that frame:

- **Inside the load** (xOBSE's PostLoadGame, the loading screen the one menu
  up): made and taken down cleanly (45.8 ms, interface 000), but the rest of
  the load drops what it kept - the first make still cost 47.0 ms
  (20261213-212153-slot2). Not used.
- **While the view is black after the load** (`camera/ViewFade.h`
  `ViewFadeNow() >= 0.99`: the load's black and the game's fade-in, both sent
  to the compositor as its fade, so a long frame shows black): warmed 45-63 ms
  there, and the make 7.7, 8.9, 5.3 ms in three grind runs
  (20261213-213111-slot2, -213344-slot1, -213924-slot1); no warm on the
  approach. Before: the approach's frame 44.1 ms, the make 6.0 ms
  (20261213-211939-slot2).
- `warmed` is cleared at every load (`WarmMenuNow`); for 3 s after a load a
  bench near does not warm unless the view is black (the frames' dt clamped to
  0.1 s, the first one after a load carries the load's own seconds). The
  approach stays the fallback: a session without a load's black (a new game).
- Never while a load runs or a menu is up.

Not checked: with SteamVR (the runs used the stand-in runtime, whose fade is
not shown); door loads (the runs loaded saves; a door's load goes through the
same black, G); Windows.

## The grinding gesture

- The pestle's tip (from Probe 1's pestle shape: its lower end) within 2.5 cm
  of the bowl's floor (D: the floor from Probe 1, the rival's number) counts
  while it moves: the path length of the tip in the bowl's own frame, round,
  back and forth or pounding (vertical counts half), capped at 0.8 m/s (the
  rival's numbers, G for us).
- **A stroke** is 9 cm of path (about one turn round a bowl of 6 cm inner
  radius at 2/3 of the radius, D). **Four strokes per ingredient** (G, the
  rival's "three or four"); the ingredients shrink to 40 % (G) linearly.
- **Haptics:** a light texture while grinding (amplitude with speed), one
  pulse per stroke (OBVR's `ContactPulse`).
- **Sound:** the game's organic crunch per stroke (the rival names
  `COrganicSmall`, G for our load order: to be read from the sound records).
- Pure logic in a `GrindLogic.h` (stroke counting from tip samples), tested
  with recorded paths.

## Making the potion

Create goes Probe 2's route (a): the game's own `AlchemyMenu` made unseen,
its ingredients set as its own selection sets them, `CreatePotion` called,
the menu taken down, menu mode and the background flag put back - all in one
call in the hand update, never in a render. The card's prediction goes route
(b), OBVR's own copy of the rules, checked against the menu at every Create. The ingredients in the bowl are taken
into the pack first (the game's own pickup, ownership and crime included,
`game::TakeIntoInventory`), silently; Create then removes one of each, as
the menu does. The bottle: the made potion leaves the pack into the world
(`RemoveItem` with drop, as the console's Drop) at the mouth of the bowl,
its body keyframed while OBVR raises it 12 cm over 0.9 s.

**A potion a mod takes back (found 2026-12-06).** 11 of 19 Windows grind runs
on 2026-12-05 handed no bottle: the potion was in the pack right after the make
and gone about 5 s later ("0 in the pack before", `RemoveItem` returning 0).
Read in Ascension.esp: `ascEvOnCreatePotion` (an `OnCreatePotion` handler)
fails a brew with a chance of 45 % less 0.4 a point of luck-modified Alchemy
(`asc.bAlchemyFailure`), plays SPLPoisonFail, sets the menu's message to
"failed" and starts `ascCraftedPotionQuest`, whose script removes the potion
(`RemoveItemNS`) on its first pass - the quest's default 5 s delay. MOO and
Ultimate Leveling handle `OnCreatePotion` too but take nothing. The bench now
reads the pack once a second and at a take (`ReadPack`): a waiting bottle whose
potion is gone goes, and no hand gets it (`BenchInput::potionGone`,
`StepBottle`; alchemy_bench_test "bottle whose potion left the pack").
alchemy-bench-grind.txt turns Ascension's failure off (`set
asc.bAlchemyFailure to 0`) so every run tests the take. Windows, 2026-12-06,
build b1ca4265: 4 of 4 runs with the failure off handed the bottle over; with
it on, 3 handed it over and 1 failed brew logged "no longer in the pack - its
bottle goes" (20261206-090309); no "NOT dropped" in any.

## Performance

| What | When | Cost (measured / guessed) |
|---|---|---|
| Finding benches (mortars within reach) | once a second, the player's cell walk the torches already do | G: well under 0.1 ms |
| A release over a bowl | on the release event | trivial |
| The potion worked out (unseen menu) | only when the bowl's content changes | R: route (a) 4-6 ms per make, 59 ms the first in a session; route (b): R 9-43 us ("The card's prediction", What it costs) |
| The card's painting | only when its text changes | R: 0.4 ms on the game's thread (paint and upload); the overlay's hand-over 0.14 ms every frame it is up (stand-in runtime) |
| Posing contents, the pestle, grinding | every frame while a bench has content or the pestle is held | G: a few node writes; per eye nothing |
| Create | once per potion | as the predict, plus the game's own Create |

Nothing of it runs per eye. Nothing allocates per frame.

## Harness scenarios

Built now (the probes): `alchemy-probe-tree.txt`, `alchemy-probe-create.txt`,
`alchemy-probe-menu.txt`. For stage 1 (to be written with it):
- `alchemy-drop-in.txt`: an ingredient held over the bowl and let go; it is
  posed in the bowl from that frame (a per-frame log of its place: never
  below the floor, never outside the bowl), the card's text logged.
- `alchemy-refuse.txt`: a fifth kind and a second of a kind dropped: refused.
- `alchemy-grind.txt`: the pestle taken, circles scripted with `right pos`
  steps; strokes counted against the path; the potion made, counts before
  and after, the bottle above the rim.
- `alchemy-carry.txt`: the mortar with content picked up in the off hand and
  walked 2 m; the contents' offsets from the bowl constant every frame.
- `alchemy-menu-up.txt`: the pause menu opened mid-way: no unseen menu made,
  the card hidden, shown again after.
- Each with the flicker check: the card's state per frame (alpha, text
  generation) logged, no frame with an empty card or the old text after a
  new one.

## Stages after 1

- Stage 2: the alembic, calcinator and retort within 75 cm of the mortar
  count (the best of each kind, as `GetBestApparatus` does for the pack);
  the co-save of a bowl's content and grinding.
- Stage 3: the recipe note (the rival's idea: what the player can make from
  what they carry, worked out with the same unseen menu).
- Stage 4: naming the potion with the VR keyboard (the menu's name field).

## Cost, model and effort

| Part | Cost | Builds on | Risk | Model / effort |
|---|---|---|---|---|
| Bench finding, bowl rules, state machine (pure logic + tests) | small | the cell walk, `alchemy::BowlTakes` | low | Sonnet 5.5, medium: ordinary logic with tests |
| Contents posed in the bowl (keyframed refs, spill) | medium | HeldObject's node posing, the stow's release | Havok bodies of posed refs (open question 1) | Opus 5.5, high: engine physics unknowns |
| The pestle in the hand (the novice: plus its split) | medium | KeptOnBody's / the torch's copies | the novice's single shape (a clone sharing its data) | Opus 5.5, high |
| Grinding gesture | small | haptics, game sounds | feel in the headset | Sonnet 5.5, medium |
| The card's prediction (route b: the effect matching, the engine's potion formulas, the self-check against route a) | medium | `UpdateListofEffects` as read above | drifting from the game; the self-check shows it | Opus 5.5, high: formulas exact to the game |
| The card (overlay, painter, fade) | medium | CanvasOverlay, EnemyHealthPainter | flicker on change (the rule), text wrapping | Sonnet 5.5, high: the no-flicker proof |
| Making the potion (route a, from the probe's code) | small | the probe's code | other plugins reacting to a menu living one call (MenuQue, G) | Opus 5.5, medium |
| The bottle rising and being taken | small | the drop, HeldObject | the bottle's Havok while raised | Sonnet 5.5, medium |
| Harness scenarios and the flicker check | medium | the probes' scenarios | the harness has no real hands: feel untested | Sonnet 5.5, medium |

Stage 1 as a whole: **large** (G: about five working units as above).

## Open questions

1. **Posed contents and Havok.** An ingredient posed in the bowl has a
   Havok body that wants to fall (the mortar's hull is solid). Keyframe it,
   take its collision off while in the bowl, or disable the reference and
   draw a copy? The cheapest probe: pose one with its body keyframed and log
   its place over 5 s. Not run yet.
2. **Cell reload.** Do posed contents stay in the bowl after leaving the
   cell and coming back (Havok settles them on load)? Not run.
3. **MenuQue and route (a).** Does MenuQue (or another OBSE plugin) send
   OnMenuOpen-style events for a menu living one call? Not measured; Nadi's
   Windows load order is the one to check.
4. **The novice split.** Does a clone of the novice's `NiTriStrips` share its
   `NiTriStripsData` (then collapsing vertices in the clone cuts the world's
   mortar too)? The first step of the pestle work.
5. **Ingredients from the pack.** Stage 1 takes them from the world and the
   tablet's hand. Should a hand reaching into a pouch at the hip give them
   too? Nadi's call.
6. **Failure.** The game refuses (nothing made, nothing lost); the rival
   invents a failure (ingredients lost, `sPotionFailed`). Stage 1 follows the
   game; Nadi decides if the bench should be harsher.
7. **Grinding numbers** (strokes per ingredient, stroke length, speed cap)
   are the rival's or guesses; the headset decides.
8. **Unverified:** Windows (the runs were Linux, Proton, no SteamVR); higher
   skills (more known effects) and the alembic, calcinator and retort (the
   probe passes none); a UI mod's Alchemy.xml (DarNified, NorthernUI): a mod
   that renumbers the menu's tile ids breaks the tile reads, not the potion.
