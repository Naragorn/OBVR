# Riding by the reins

Nadi, 2026-12-03: "Bauen wir das reiten am pferd mit den reins nach so wie das andere mods
für skyrim vr und so weiter auf in chasm vr oblivion. Dann ein harness dass das und das
reiten in alle Richtungen und hoch und runter testet."

Status: step 1 built 2026-12-03 (the controls and their harness). Not tried in the headset.
Steps 2 to 4 below are open.

## 1. What other mods do

Read 2026-12-03, descriptions only, no code taken.

| Mod | Steering | Pace | Stop |
|---|---|---|---|
| Horse Reins (Skyrim VR, Nexus 196305) | grab the real reins, move a hand left or right, either hand | whip the reins: walk and run toggle | drop the reins |
| DovaVR Locomotion (Skyrim VR, Nexus 154803) | point the controller, raise the hand to lock | two quick whips a step up, 3 to 6 steps | both arms down and back slows, held 1.5 s stops; touching the stick stops |
| Chasms VR Oblivion (`docs/design/riding.md`) | one rein back, or both to a side, measured from where they were taken | a flick or the trigger spurs, speed is fluid | both reins back slow by how far; let go coasts 2.5 s, then eases to a stand |

What players of these dislike, from the rival's research: gestures that fire by accident,
hands that drift into a turn, getting off by accident, a view locked to the animation.

## 2. What OBVR does (step 1)

On a horse, in Full VR with the hands:

- **Take a rein:** close a grip in front of you, either hand or both. The place is generous:
  10 to 75 cm ahead of the head, up to 40 cm to a side, 20 to 90 cm below the eyes. The grip
  has to close there; a hand already closed takes nothing.
- **Go faster:** flick a rein hand down (faster than 1.1 m/s, at least 4 cm, slowed again
  within 0.3 s), or pull its trigger. Each is one gait up: stand, walk, gallop. Oblivion's
  horses have no trot.
- **Steer:** move the hands to a side, or draw one rein back past the other. Nothing inside
  4 cm, the full turn at 20 cm, either way. One hand alone holds both reins.
- **Slow and stop:** draw the reins back 7 cm (with two hands: both). That is one gait down at
  once. Held 0.8 s, the horse stands.
- **Back up:** at a stand, ease the reins, draw them back again and hold 1 s. The horse backs
  while they are held. A pull that stopped the horse never backs it.
- **Let go:** the horse keeps its gait for `ReinsCoastSeconds` (2.5), then stands.
- **The stick** rides as before. Its keys and the reins' are added.
- **Hands at rest:** a hand within 2 cm of where it holds its rein carries that place along
  (over 1 s), so slow drift never becomes a turn or a pull.
- **Haptics:** a tick for a rein taken, a pulse for a spur, a softer one for a gait down.
- A menu holds everything: no keys, the reins and the gait kept. Getting off forgets it all.

Off with `[Hands] Reins=0` (Settings, Moving, "Ride with the reins").

Not in step 1, and why:

- The reins are not drawn. Oblivion's horses have a bridle and no reins; step 2.
- Speed is the game's two gaits, not fluid. The game's pace factor does reach the horse
  (`Actor::PickAnimations` reads it for the player's mount), so a fluid pace is possible; step 3.
- Getting on by the saddle and getting off by a gesture: the game's Activate still does both; step 4.

## 3. How it reaches the game

Read in Oblivion.exe 1.2.416, the player's handler 0x00671620 (tes4decomp's
`PlayerCharacter.cpp` for the names):

- Mounted, the handler reads the same controls as on foot. Forward and Back set the horse's
  move flags; Run makes the walk a gallop; the left and right controls turn the horse.
- For a turn it ramps a speed (`iHorseTurnDegreesRampUpPerSecond` 80 up to
  `iHorseTurnDegreesPerSecond` 45) and calls the actor's turn-by 0x00659B90 on the horse with
  speed x seconds x the turn scale. It sets that scale to 1.5 on every mounted frame, so a
  held control always turns at 67.5 degrees a second. The two calls are at 0x0067247B (left)
  and 0x006724FF (right).
- With the stick as a gamepad axis the game walks only while the stick points more ahead
  than to the side. OBVR sends keys, so forward and a turn go together.

So the reins give the game its own keys (`vr::HandControlsWanted`), and OBVR takes the two
turn calls and hands the turn on times the reins' share (`game/HorseTurn.cpp`). The game
still ramps, flags and animates the turn. With no rein steering the share is 1.

The hands are measured in the horse's axes: tracking space into the head's frame, the
camera's rotation into the world, the horse's heading into its axes. They are measured from
a point of the room fixed when the first rein is taken, so leaning is no pull.

| Part | File |
|---|---|
| The logic, plain values | `src/vr/Reins.h` (`reins_test`) |
| Hands, horse, keys, haptics, log | `src/camera/hands/Reins.cpp` |
| The turn's share | `src/game/HorseTurn.cpp` |
| Settings | `[Hands] Reins`, `ReinsCoastSeconds` |

## 4. Tests

Unit: `reins_test` covers every flow of `vr/Reins.h` (taking, the place, trigger and flick,
steering with one and two hands, the pull's three stages, the coast, the rest that follows,
lost tracking, the menu, the dismount, bad numbers).

Harness, on the priory's hill (results in section 5):

| Scenario | What it rides |
|---|---|
| `reins-ride.txt` | the reins alone: take, steer right at a stand, straight, steer left by one rein, flick to a walk, trigger to a gallop, slow, stand, back, let go and coast |
| `reins-off.txt` | the reins switched off (`Reins=0`): the mount and every hand move of `reins-ride.txt`, step for step; nothing may reach the horse |
| `reins-hill.txt` | the reins up and down the hill: gallop up, turn round by the reins, ride down |
| `horse-ride-compass.txt` | the stick in every direction: ahead, left, right, back, the diagonals, the gallop |

The runner got `turned-left`, `turned-right`, `rose` and `fell` for these, and
`--plugin-set FILE:Section:Key=Value` for a setting of another plugin in the run's slot.

## 5. Results (2026-12-03, Linux, no SteamVR, parallel slots)

Run folders are under `artifacts/hand-script/<scenario>/` of the reins worktree. Not in Git.

**What the runs showed of the reins** (measured, the same in every run that rode on free
ground):

| Step | Asked | Measured |
|---|---|---|
| Take both reins, 2 s | nothing moves | 0.0 units |
| Flick, then 4.2 s | the walk | 220 to 301 units |
| Both hands 12 cm right, 3 s at the walk | a turn right at the share 0.55 | 100.0 to 100.7 degrees (100.9 from the game's ramp and rate) |
| Both hands 12 cm right, 3 s at a stand | the same turn, on the spot | 100.6 to 100.9 degrees, 0.0 units moved (31.9 beside another horse, see below) |
| One rein 12 cm back, 3 s | the same turn left | 99.5 to 100.7 degrees, 0.0 to 0.1 units moved at a stand |
| Trigger, then 2.2 s | the gallop | 925 to 1077 units on free ground |
| Both reins back 12 cm | the walk at once, the stand after 0.8 s | "a gait down" at once, 0.0 to 1.0 units between `halted` and `standing` |
| Eased, drawn back again, held 4 s | backing | 163 to 168 units backwards |
| Spurred, let go | 2.5 s on, then the stand | 103 to 108 units after letting go, then 0.0 |
| Both hands 20 cm left at the walk, 2.6 s (hill) | the full turn | 156.8 to 157.8 degrees |
| Gallop up the hill, 2.5 s | the player rises | 1161 to 1170 units, 403 to 407 up |
| Gallop down, 3 s | the player falls | 1405 to 1413 units, 437 to 439 down |

The stick, for comparison (`horse-ride-compass.txt`): 2.5 s left at a stand 148.4 to 149.4
degrees, right 149.0 to 149.4, 0.8 to 2.3 units moved; the diagonals 1.5 s each 79.2 to 81.9
degrees while riding; backing 3 s 126 to 173 units; the gallop 1194 to 1348 units.

**The reins off** (`reins-off.txt`, 20261203-190419-slot1, on the deployed OBVR.dll
27dc0aa2): the same hand moves moved the horse 0.0 units and turned it and the eyes 0.0
degrees in every step, 0.0 units over the whole ride; the reins never saw the horse (each
mark's reins line says "not riding"), and the game's two turn calls stayed as they are (no
"Horse turn:" line: the hook goes in only once the reins ride). The same checks read on the
reins-on run's log find 14 problems, so the scenario tells the two apart. `reins-ride.txt`
right after it on the same DLL
(20261203-190710-slot1), measured over the same marks with the runner's own parsers:

| Step (marks) | Reins off | Reins on |
|---|---|---|
| Both hands 12 cm right, 3 s at a stand (`reins-still` to `steered-right`) | 0.0 degrees, 0.0 units | 100.6 degrees right (the eyes 101.1), 0.0 units |
| One rein 12 cm back, 3 s (`straight` to `steered-left`) | 0.0 degrees, 0.0 units | 100.6 degrees left (the eyes 101.2), 0.0 units |
| Flick, then 4.2 s (`ahead` to `walking`) | 0.0 units | 299.5 units |
| Trigger, then 2.2 s (`walking` to `galloping`) | 0.0 units | 933.5 units |
| Both reins back and held, 3.8 s (`galloping` to `standing`) | 0.0 units | 102.5 units to the stand |
| Eased, drawn back again, held, 5 s (`standing` to `backing`) | 0.0 units | 166.9 units backwards |
| Let go at the walk, 4.5 s (`walk-again` to `coasted`), then 2 s more | 0.0 units | 186.0 units, then 0.0 |
| The whole ride (`reins-taken` to `rested`) | 0.0 units | 1500.6 units |

Both runs were filmed (`--record 3 --clothed`); the films of the two side by side are on an
evidence page, not in Git.

**Which runs passed.**

| Scenario | Passed | Failed, and why |
|---|---|---|
| `reins-hill.txt` | 20261203-182952-slot1 (main merged in), 20261203-180857-slot1 (as it is now); 20261203-123807-slot2, 20261203-124630-slot1 (placed once) | 20261203-180621-slot1, 20261203-135448-slot2: the game ended, see below |
| `horse-ride-compass.txt` | 20261203-183147-slot1 (main merged in), 20261203-181057-slot1 (as it is now); 20261203-120724-slot2, 20261203-123807-slot3, 20261203-124550-slot4, 20261203-135528-slot1 | 20261203-120120-slot2: the game ended |
| `reins-off.txt` | 20261203-190419-slot1 (the deployed OBVR.dll 27dc0aa2, filmed) | none |
| `reins-ride.txt` | 20261203-201147-slot1 (main 6c057c91, the OBVR.dll 7f19374a deployed at 20:09), 20261203-190710-slot1 (the deployed OBVR.dll, filmed), 20261203-184719-slot1 (main 6729fe2d, the deployed OBVR.dll 27dc0aa2), 20261203-182713-slot1 (main merged in), 20261203-182020-slot1 (as it is now); 20261203-172813-slot3 (the other horses still there); 20261203-125825-slot1 (the turns at the walk); 20261203-115700-slot1 and 20261203-120120-slot1 (one rein still counted half then: 80 degrees) | 20261203-181554-slot1: the horse turned of its own and left the free line |

Since 17:28 the three ran one slot game at a time, nothing beside them. The unit tests ran
plain and optimized under AddressSanitizer and UBSan, 381 of 381 each
(`tools/build-linux.sh --test --no-deploy` on 316251fa); with origin/main 0233be8e merged in
(ec075952) 385 of 385 each, and the three scenarios green again on that build (OBVR.dll
0a1af2ea): the turns on the spot 100.6 and 100.7 degrees with 0.0 units moved, the gallop
929 units, the hill 406 up and 437 down, the stick's turns 149.4 and 149.2 degrees. With
main 9c4b6d1d merged in too (6729fe2d) 385 of 385 each again, and `reins-ride.txt` green on
the very DLL deployed to both games on 2026-12-03 18:49 (27dc0aa2): 100.6 degrees each way
with 0.0 units moved, the gallop 925 units. The next deploy (main 6c057c91 with the player
body's race build fix, OBVR.dll 7f19374a, 20:09; the reins' code unchanged) passed it too,
on that very file: 100.1 degrees right and 100.7 left with 0.0 units moved, the walk 299.6,
the gallop 933.6, backing 167.6, the coast 107.3.

**What the failed runs were.** None was a fault of the reins. Each is fixed in the scenarios
or the harness, except the game that ended, whose cause is not known.

- The mount missed: Activate takes the right hand's laser, and with `LaserPitchDegrees=40`
  the scripted hand pointed into the ground. The hand is tilted up 30 degrees now.
- The horse took no console line. A line with a form ID that starts with a digit before it
  (`0002008C.setpos ...`) never reached the game. OBVR now runs such a line as that
  reference (`SplitScriptConsoleRef`), so the horse can be put anywhere. That was the
  harness doc's open point of 2026-11-10.
- A conversation opened in the saddle: Oblivion Walkers' runner for help. `--plugin-set
  OblivionWalkers.ini:Dungeons:MessengerHours=0` (new) is the switch Walkers has for him
  (read in its code). No conversation in the eight runs with it that reached the saddle.
- With everyone's AI off the horse turns but does not walk. The AI stays on for the ride.
- In its first seconds under the rider the horse took steps of its own (up to 61 units and
  20 degrees). It is put in place a second time four seconds later; from then on it stood
  (0.0 to 1 unit from `settled` to `seated` in the reins runs, 11.5 in the stick run, then
  0.0).
- A wall and rocks beside the yard stopped the horse at -54842 89545 and -55240 90169. The
  reins ride turns at a stand and rides the line that was free in every compass run.
- The turn on the spot slid the horse 31.9 units while it turned (20261203-172813-slot3,
  frame by frame about half a unit a frame, only while it turned). One of the priory's
  other horses stood about 90 units off, where the horse's head swept past. With the two
  taken away (`disable`) the same turns moved it 0.0 units in two runs. That the head
  touched the other horse is derived from the places, not seen.
- Once the horse turned 25 degrees of its own while it stood with no rein drawn, 1.3 s
  after the turn right (20261203-181554-slot1; the movement flags 0000 throughout, so no
  turn key, and the reins' turn hook only acts on those keys). The ride then left the free
  line and stood against a rock. The ride turns the horse back to 315 before it starts now
  (mark `aligned`). The cause is not known; its AI, which stays on, is the first guess.
- The game ended during the script in 3 of the day's 45 runs (20261203-120120-slot2,
  -135448-slot2, -180621-slot1), each in the first 45 s in the world, before the reins
  were taken. No crash line in `CrashLogger.log`. The kernel's journal shows no
  out-of-memory kill at 18:07 (its two kills at 13:47 and 13:55 were of Steam's web helper,
  not of the game), so the earlier reading "part of the out-of-memory kill" was wrong.
  Cause not known. In the last one, Oblivion Walkers had just set a horde of eight walkers
  going. The runner kept only `OBVR.log` then; the other plugins' logs in a slot were
  written over by the slot's next run. Since 6a91d952 it keeps them in the run's
  `plugin-logs/`.

## 6. Open

- **Headset:** every number in section 2 is a first guess. To feel: the dead zones, the
  flick's threshold, whether a turn at a stand looks right, the coast.
- **Step 2, reins drawn:** from the bit to the hands. The bit's place has to be measured on
  `horsehead.nif`; a strap that bends is new drawing code. Medium to large.
- **Step 3, fluid pace:** the pace factor for the mount, a trot-like slow gallop. Small to
  medium, feel in the headset.
- **Step 4, on and off by hand:** grab the saddle to mount, a gesture to get off. Medium.
- **A grip at the hip.** The place a rein is taken reaches down to the lap, and the sword on
  the body is drawn by a grip within 17 cm of it. A grip closed right at the hip can do both.
  Not seen in the harness (the scripted hands hold the reins 40 cm from the sheath); to try in
  the headset. If it happens: the rein's place ends short of the sheath.
- **A menu in the saddle** (someone starts a conversation) holds the reins as any menu does.
  The gait is kept and goes on when the menu closes. Whether that feels right is open.
- **The horse turning of its own** at a stand (25 degrees once, no key held): how often, and
  whether it shows in the headset. A scenario that sits still in the saddle for a minute
  and logs the heading would show how often; the probe of the turn's callers
  (`Debug.HorseTurnProbe`) would show who turns it. Small.
- **The game ending in the harness** in its first 45 s in the world (3 of 45 runs, no crash
  log). The runner keeps the slot's other plugin logs with the run now (`plugin-logs/`,
  6a91d952), so the next such end leaves them to read. No end since (two runs).
- The trigger of a rein hand also reaches the game as Attack. The game ignores it in the
  saddle; if a mod allows mounted combat, the trigger has to be taken from the game there.

## 7. Step 2: the reins drawn (specified 2026-12-05, not built)

Nadi, after riding in the headset on 2026-12-05: "mit reins reiten ging aber ich sehe keine
reins und habe auch keine in der hand, fügen wir die hinzu. wie macht es chasm wie machen es
andere mods." Build after the drift bug of the same ride (the body sliding off to the right),
and not while Nadi plays.

Labels: [R] read, [D] derived, [G] guessed, to measure or tune.

### 7.1 How others do it

- **Oblivion's horses have no reins** [R: the rival's notes, below, and step 1's runs]: the
  bridle (`bridle.nif`) is rigid on `Bip02 Head`, with a morph for the bit; nothing runs from
  the bit to a rider. So whatever OBVR shows has to be drawn by OBVR.
- **Chasms VR Oblivion** (github.com/chasmlol/chasms-vr-oblivion, MIT, `docs/design/riding.md`
  section 5 and `crates/oblivion/src/riding.rs`, read 2026-12-05) [R]: two straps from the
  bit's rings to the hands, hanging by their slack, drawn as a model that bends (each
  cross-section a bone) with the body, so the game's depth hides them and its lights light
  them. The leather is the saddle's own material (`Tack.dds`, its normal map). Where a strap
  would pass through the neck or head it is laid on top (cross-sections of the neck bones).
  Without the leather, flat ribbons of its colour. The bit was measured on `horsehead.nif`: the
  corners of the mouth, 6 units behind the muzzle's tip, 70 % down it, the rings 1.5 units out.
  A rein is taken by a grip within 15 cm of where it lies.
- **Horse Reins** (Skyrim VR, Nexus 196305, GPL-3.0, page read 2026-12-05) [R]: Skyrim's
  horses wear reins, so the mod lets the hands grab the real ones: steer by moving a hand,
  whip to switch walk and run, drop them to stop. On foot the reins lead the horse, and
  dropped against a tree or a fence they tie it there. NPCs use them too.

### 7.2 The design

- **What is seen:** two leather straps, one from each bit ring. A hand that holds a rein
  holds its strap; one hand alone holds both, as in step 1. With no hand on them they lie on
  the neck from the bit to the front of the saddle, where a hand goes to take them.
- **The model:** a small strap of OBVR's own (`assets/meshes/obvr/rein.nif`, made by a script
  in `tools/` as the stagger mirrors are), about 1.5 cm wide [G], cut in 12 pieces [G] skinned
  to 13 bones, wearing the game's `Tack.dds` by path (no texture shipped). Loaded once,
  cloned per strap and hung under the horse's scene node, as game/DismemberCaps loads,
  clones, skins and hangs the wound caps [R]. So the engine draws it in both eyes, with its
  depth, light and fog, and culls it with the horse.
- **The shape, every frame while mounted:** the 13 bones along a curve from the bit ring to
  the hand. Shorter than the strap, it sags (a parabola of the strap's length, [D] close
  enough to a hanging rope at these lengths); as long or longer, it runs straight. A point
  inside the neck is lifted onto it (the neck as capsules round its bones). The strap's
  length from the bit: 1.2 m [G], tuned in the headset.
- **The bit:** measured on `horsehead.nif` by OBVR's own measurement, Chasm's numbers as the
  check; the rings mirrored left and right on `Bip02 Head`.
- **Taking a rein:** step 1's place stays. A grip within 15 cm [G] of the lying reins takes
  them too, so the drawn reins are where the hand expects them.
- **The switch:** drawn whenever the reins steer (`[Hands] Reins=1`); off with them.
- **Cost per frame** [D]: two straps, 26 bone transforms and a few capsule tests, only while
  mounted. No allocation after the first load.

### 7.3 Not in step 2

- Leading the horse on foot and tying it to a tree, as Horse Reins does: Nadi's call, later.
- The rider's body posed in the saddle (Chasm's `BodySolver::ride`): see the drift bug first.
- A bit that opens as the reins pull (`BridleBitOpen` morph): later, if it is missed.

### 7.4 Cost, model, tests

- **Cost: medium.** Reused: the reins' hands and grips (step 1), loading, cloning and
  skinning a model at run time (DismemberCaps), the horse's nodes (step 1's log reads them).
  New: the strap model and its script, the bit's measurement, the curve with the neck, the
  bones written every frame. The risk: a skinned model whose bones are moved by OBVR outside
  the engine's animation update (when to write them so the skin follows in the same frame),
  and the strap clipping through the neck or the hands.
- **Model: Opus 5.5 high**: run-time skinning in the engine's scene graph and the order of
  its updates are engine unknowns.
- **Tests:** unit flows for the curve (slack, taut, one hand with both, two hands, none
  holding, the neck lift, the mirrored rings); the harness's `reins-ride` filmed in both eyes
  (`--record`, the head lowered) before and after; the look and the length in the headset.
