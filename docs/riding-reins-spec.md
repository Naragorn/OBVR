# Riding by the reins

## Current brake and feedback, 2026-12-20

The Linux ride on e8714f68 recorded seven stops under pull. At five of them the
combined back and downward travel was 32 to 48 cm, despite full braking at 9 cm.
These are samples at the stop, not the distance needed to start braking.

The new thresholds supersede the earlier design below. Hold the grips and draw
both hands back (one if riding one-handed). The lesser pull controls both straps.
Past 2 cm the straps tighten and the held controllers pulse. After 0.25 s the same
tension reduces effort, reaching full braking at 6.5 cm. Ease to 1 cm to keep
the current pace. The gait still switches between gallop and walk, with the
pace factor varying within each. A continuous pull stops without backing.

A spur discounts only the pull already present when it lands. Giving the reins
back clears that allowance. The previous 0.6 s moving reference is gone.
Natural sag is scaled by the remaining slack before horse contact is resolved.
Brake pulses target a 0.1 s interval and cease once stopped. Native
tests cover these decisions. Headset feel awaits a manual ride.

### Linux harness, 2026-12-20

OBVR 7faecb9d, DLL SHA-256 prefix 8bc039e9cb9f4050, isolated slots without
SteamVR. Run IDs below are under `artifacts/hand-script/<scenario>/`.

- `reins-ride` 20261220-161125-slot1 failed only the slow walk. An 8 cm pull
  for a second stopped the horse (0 units over the next two seconds).
  With the partial pull at 3 cm, 20261220-161629-slot2 passed the same
  limits (20 to 105 units). Pace fell from 0.85 to 0.50 and stayed there
  after easing, with 73.4 units travelled.
- `reins-pull-up-back` and `reins-pull-lap` 20261220-161125-slot2 and
  slot3 each passed all four stops with exactly eight spurs. `reins-hill`
  20261220-161604-slot1, `reins-off` 20261220-161629-slot3 and `reins-drawn`
  20261220-161703-slot4 passed. These checks used light mode.
- `reins-short-brake` 20261220-161810-slot1 used full eyes for the pictures.
  At 2.5, 4.5 and 7 cm, the right strap's logged sag fell from 24.4 to
  6.8 to 0 units and returned to 29.7 on release. Both straps went taut.
  The two-handed pull after a flick and the one-handed pull after a trigger
  each stopped the horse without backing. A local copy of the mock runtime
  logged the arguments to its Haptic callback. The 105 Hz pulses had amplitudes
  0.278, 0.489 and 0.700 on both outputs, then 0.700 on the right alone.
  These are controller requests. The mock has no physical vibration.
- Open visual finding. The eye pictures at `stopped` and `released` show the
  change in strap tension, but the glove fingers still look open. The first
  probe (20261220-161507-slot4) set grip alone. The repeat above also set
  both curls to 0.90. Its log reported both fists at `stopped` and the
  fingers following the controllers. The visible cause remains unverified.

## Original design and history

Nadi, 2026-12-03: "Bauen wir das reiten am pferd mit den reins nach so wie das andere mods
für skyrim vr und so weiter auf in chasm vr oblivion. Dann ein harness dass das und das
reiten in alle Richtungen und hoch und runter testet."

Status: step 1 built 2026-12-03 (the controls and their harness). Not tried in the headset.
Step 2 (the reins drawn, section 7) built 2026-12-06 on branch `reins-drawn-1206`: unit tests
green, not yet run in the game. Steps 3 and 4 are open.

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

Since 2026-12-09 (section 9.8) the pace is fluid, not two gaits; a rein is held by its grip again by
default; and with the reins on the stick does not ride. The list above is step 1 as it was built.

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
`reins_drawn_test` covers `vr/ReinsDrawn.h` (section 7.5), `rein_nif` the strap model.

Harness, on the priory's hill (results in section 5):

| Scenario | What it rides |
|---|---|
| `reins-ride.txt` | the reins alone: take, steer right at a stand, straight, steer left by one rein, flick to a walk, trigger to a gallop, slow, stand, back, let go and coast |
| `reins-off.txt` | the reins switched off (`Reins=0`): the mount and every hand move of `reins-ride.txt`, step for step; nothing may reach the horse |
| `reins-hill.txt` | the reins up and down the hill: gallop up, turn round by the reins, ride down |
| `horse-ride-compass.txt` | the stick in every direction: ahead, left, right, back, the diagonals, the gallop |
| `reins-drawn.txt` | step 2, the reins drawn: lying, in both hands, in one, ridden on, let go, taken again, switched off and on, the dismount (section 7.7; not run yet) |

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
- **Step 2, reins drawn:** built 2026-12-06 (section 7); its harness run and the headset are
  open (7.7, 7.8).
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

## 7. Step 2: the reins drawn (specified 2026-12-05, built 2026-12-06, harness PASS on Windows, headset open)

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

### 7.5 What was built (2026-12-06)

As 7.2, with three changes, each with its reason:

- **The length is 1.6 m, not 1.2** (`[Hands] ReinsLength`, 0.8 to 3). [D] At the horse's bind
  pose the rein ring is 96.9 units (1.38 m) from the saddle's front (measured below), and a
  hand 35 cm ahead and 40 cm below the eyes is about 1.5 m from it [G: the rider's eye height
  over the saddle]. A 1.2 m strap would never hang in the hand: it would always run straight.
  At 1.6 m it hangs a little at rest and runs straight when drawn back. To tune in the headset.
- **The rings are the bridle's own rein rings, not the mouth's corners.** The game's bit is a
  curb: a cheek ring at the mouth (the headstall hangs from it) and a shank down to a lower
  ring. The straps start at that lower ring, where the drawn bit has its rein ring. Chasm's
  point, the corner of the mouth, is 7.3 units above it.
- **No second place to take the reins.** The lying reins end at the saddle's front, about
  37 cm ahead of and 89 cm below the eyes [D from the bind pose and a guessed eye height]:
  inside step 1's place already (10 to 75 cm ahead, 20 to 90 cm below). So a grip there takes
  them. Whether that holds for every rider is to see in the headset; if not, a grip within
  15 cm of the lying straps is the addition.

| Part | File |
|---|---|
| The curve, the neck, the ends, the switch, plain values | `src/vr/ReinsDrawn.h` (`reins_drawn_test`, 92 checks) |
| Load, clone, hang, place, take off, log | `src/game/ReinsDrawn.cpp` |
| The call, after the hands are pinned | `camera/hands/Reins.cpp` `DrawReins`, from `CameraHook.cpp` `BeforeFirstScenePass` |
| The strap model | `assets/meshes/obvr/rein.nif`, made by `tools/make-rein-nif.py` (`rein_nif` test) |
| A NIF reader and writer without pyffi | `tools/nif_lite.py` |
| The horse measured | `tools/nif-reins-measure.py` |
| The setting | `[Hands] ReinsLength` (metres) |
| The harness scenario | `tools/hand-scripts/reins-drawn.txt` |

**The model** (`rein.nif`, 12960 bytes): a root `OBVRRein` over one skinned shape `Rein:0`
and 13 bones `Rein00` to `Rein12`, flat under the root. 13 rings of 8 vertices (1.5 cm wide,
4 mm thick, each face its own normals), 96 triangles wound as the vanilla meshes are, each
ring wholly on its own bone, one skin partition of 4 weights a vertex. It wears
`textures\creatures\horse\Tack.dds` by path, the saddle's texture, on that texture's plain black
strap (pixels 78 to 102 across, 240 to 444 along), back and forth along the length; its
tangent space is the vanilla meshes' extra data (`Tangent space (binormal & tangent vectors)`,
the vectors along v first, then along u: measured on saddle.nif, 0.886 and 0.897 against the
UV directions). Node flags 0x000E, so a selective update brings the bones up too. The file is
OBVR's own; it ships in the zip and is in the self-check and both doctors' lists.

**Each frame** (only while drawn): the rings from `Bip02 Head`, the rest ends from
`Bip02 Spine3`, seven capsules from the head and the five neck bones, the drawn palms
(`HandPinnedThisFrame` and `ReadHandBoneWorld`, 7 cm along the hand bone). Each strap:
straight when lying or when as long as its span or shorter; else the sag whose curve is the
strap's length (20 halvings over 48 pieces), 13 bones at equal lengths of strap along it.
A bone inside a capsule is moved out square to the strap's run (over the neck when the strap
crosses it, at its side when it runs along it). Each bone's frame along the strap, its face up
where it hangs and out of the horse where it lies on it. The locals are written under the
strap's root and the engine's update `0x00707370` run on the root. Cost [D]: two straps of
about 2000 square roots, 26 bone writes and two node updates of 15 nodes; no allocation.
Not measured.

**Taken off**: on a dismount, a new horse model under the rider (a load, another horse) and
`[Hands] Reins=0`, the straps leave the horse and OBVR's reference goes. A horse model that
died has let go of them already (NiNode's destructor detaches each child, tes4decomp
`NiNode::~NiNode`), so OBVR takes a strap off only while it still hangs where it was put.
A model that would not hang is tried again only on another horse model.

### 7.6 Read, measured, derived, guessed

- [R] A skinned shape is drawn from its bones' world transforms at the draw: the bone
  palette is built from each bone's world transform when it is drawn (`0x007655F0`, OBNG
  knowledge/bone-palettes.md), and its bound is its bones' (`NiGeometry::UpdateWorldBound`
  `0x00722AA0` merges the bones' spheres in `NiSkinInstance::UpdateModelBound` `0x0072BB30`,
  tes4decomp). So each bone of the model carries its ring's sphere; the data's own bound is
  not read for a skinned shape.
- [R] On a horse the player's update updates the horse (`pHorse->Update`, with its
  skeleton's world update in `ApplyAnimData`) and then the camera (`PlayerCharacter::Update`
  `0x00671620`, tes4decomp `PlayerCharacter.cpp`: the horse at line 5421, `UpdateCamera(0)` at
  its end).
- [R, OBVR's own finding] Bones written in the camera hook are overwritten by the animation
  before they are drawn; before the first scene pass they are drawn as written. That is where
  the hands are pinned (`CameraHook.cpp` `BeforeFirstScenePass`), and the straps are placed
  right after the pins, so their hand end is this frame's drawn hand.
- [R] Cloning a whole model maps its skin's bones to their clones (OBNG
  knowledge/skinned-part-attach.md, `0x0072BFA0`). OBVR checks it at the hang: the clone's
  skin must hold the clone's 13 bones, else nothing is hung ("NOT drawn").
- [M, `tools/nif-reins-measure.py`, the game's meshes] The rein rings in `Bip02 Head`'s
  frame: (29.41, 28.25, -5.98) on the right, z mirrored on the left (82 vertices each, the
  lower ring of the bridle's shank, half size 1.11 by 1.61). Both head parts hang on
  `Bip02 Head` under a root turned so a point p of the part is (p.y, -p.z, -p.x) on the bone.
  Chasm's point in the same frame: (28.32, 21.0, -6.96).
- [M] The neck's capsules (the body's vertices each neck bone owns most, their widest to a
  side): Neck1 to Neck2 10.8, Neck2 to Neck3 9.7, Neck3 to Neck4 8.4, Neck4 to the head 8.8;
  OBVR uses 11, 10, 9 and 9. Neck to Neck1 had 2 vertices (17.0): 14 there [G]. The head from
  its slices: half widths 8.4 to 12.0 over the cheeks, 5.4 to 7.1 over the nose; two capsules
  of 9.5 and 5.5.
- [M] The saddle's front at the top: (-5.95, 20.04, 123.81) in the skeleton's frame; the rest
  ends 5 units to each side, (9.66, -21.58, -5.0) in `Bip02 Spine3`'s frame. At bind a ring
  is 96.9 units from its rest end.
- [M] The model: read back by `nif_lite`, the same bytes again; `nif_lite` reads the vanilla
  saddle.nif and horse.nif (every block type the model has, in its version) to their last
  byte (`OBVR_TEST_GAME_DATA=<Data> tools/make-rein-nif-test.py`).
- [D, `reins_drawn_test`'s bind-pose flow] With the horse at its bind pose (horse.nif's bone
  nodes) the rings land where the measurement put them (the right one at the horse's right),
  a lying strap runs 96.9 units with 4 of its 11 inner bones laid onto the neck and none inside
  a capsule; to a hand 35 cm ahead of and 40 cm below eyes 0.85 m over the seat [G] it spans
  107.4 units and hangs 15 units at 1.6 m, and at 1.2 m it is taut.
- [G] The strap's width (1.5 cm) and thickness (4 mm), the length (above), the clearance over
  the horse (0.5 units), the spread of two straps in one hand (0.6 units each side).

### 7.7 What the harness must show

`tools/hand-scripts/reins-drawn.txt` (needs `Meshes/obvr/rein.nif` in the game's Data:
`tools/build-linux.sh` deploys `assets/meshes`):

    python3 tools/hand-script-run.py tools/hand-scripts/reins-drawn.txt --run-timeout 400 --headless --no-steamvr --parallel --plugin build-linux-clangcl/OBVR.dll --plugin-set OblivionWalkers.ini:Dungeons:MessengerHours=0 --record 3 --clothed

reins-ride's mount, the head lowered 45 degrees from the seat on, then each state with its
line at the mark: lying on the neck (`lying`), a strap to each hand (`held-both`), both in
the right hand (`held-right`, a walk on it, the once-a-second "riding" lines), drawn back to a
stand, lying again (`let-go`), both hands again (`taken-again`), `Reins=0` taking them off and
`Reins=1` hanging them again, lying (`on`), the dismount taking them off. It rejects "NOT
drawn" and "the straps hidden". The films at those marks are the look: the straps from the
bit's rings to the fists, lying on the neck, not through it.

Read off the run's log, beyond the expects: each strap's span against its sag (slack in the
hand at rest, taut when drawn back), the number laid on the horse when lying, the ring's world
place against the horse's head in the film.

### 7.8 Open, not verified

- **Run in the game, Windows, 2026-12-06** (headless, no SteamVR, filmed): the model loads and
  hangs twice under the horse, each skin on its own 13 bones, 7 of the horse's 7 bones found;
  the engine draws the straps where OBVR writes their bones, seen in the films (lying on the
  neck, in both hands, both in the right hand with a sag of 22 to 25 units, in the fist at a
  walk; 20261206-093007). The texture reads as dark leather; from the saddle the mane hides much
  of the strap and the bit lies under the horse's head, so mostly the part to the hand shows.
  Final check on main (20261206-094432, -094632, -094849): reins-drawn, reins-ride and
  horse-ride-drift PASS.
- **Found by that run and fixed (step 1):** off the horse, and with the setting off, the
  caller gave the reins no grips (`in.hand` was filled only while riding), so `Forget` kept
  every grip as open and a grip held into the mount, or through the setting switched on, read as
  a fresh close and took a rein - against section 2 ("a hand already closed takes nothing").
  At "on" in 20261206-093645 both held grips took a rein; now the grips and triggers go in off
  the horse too (camera/hands/Reins.cpp) and at "on" the reins lie on the neck (-094432).
- **The headset:** the look, the strap's width and length, whether the lying reins are where
  the hand goes for them.
- The engine's own update of the horse may run a selective pass over the straps later in the
  frame; with the same locals it gives the same world [D], not seen.
- Whether the hand script's hands land the straps' ends in the fists: the palm is 7 cm along
  the hand bone [G as `HeldObject.h`'s palm].
- The cost per frame is derived, not measured (the profiler's spans while riding would show it).
- Not built: a second place to take the lying reins (7.5), and 7.3's items.

## 8. The reins in hand (built 2026-12-06, removed 2026-12-09)

Removed on 2026-12-09 (Nadi: "Reins in your hands setting entfernen", after asking for grip-held reins): the
switch `[Hands] ReinsInHand`, its row, the put-in and the taking up are out of the code, and reins-in-hand.txt with
them. What follows is the record of what was built.

Nadi, reading the test hints for step 2 ("Greif vor dir in die Luft, um die Zügel zu
nehmen"): "warum nicht direkt dem player in die hand geben nachdem er aufgestiegen ist";
after the trade-offs (the grip held was step 1's guard against steering by accident; the
lying reins are hard to see from the saddle; a grip held for a whole ride tires the hand;
the game allows no fighting or casting in the saddle, so free hands gain little): "ja bau
das so, go".

- `[Hands] ReinsInHand=1` (the default; Settings, Moving, "Reins in your hands"): once the
  mount is over - 2 s of live riding (`kReinsInHandAfterSeconds` [G]; the view went back to
  first person 1.4 s after the mount began in Nadi's ride of 2026-12-05) - both reins are put
  into the hands and stay there with the grips open. A menu holds that clock; an untracked
  hand gets its rein once it is seen again.
- A grip pressed lets that hand's rein go (the other hand then holds both, as in step 1); a
  grip pressed in front (step 1's place) takes it again. A rein is put in once a mount: one
  let go stays let go until taken. A rein taken by hand before the mount is over keeps it,
  and only the other is put in.
- Everything else is step 1's: the trigger or a flick spurs, the hands' way steers, both
  drawn back slow and stand, the dead zones and the rest that follows a still hand guard
  against steering by drift.
- Two guards, found by the first in-hand runs (2026-12-06): in reins-in-hand.txt the hands
  brought down to the belly after the put-in read as a flick (a walk, steer +0.22) before
  any input; in horse-ride-drift.txt, a stick ride, the reins in hand steered full left
  (-1.00) and the ride went south instead of up the hill. (The scripted hands move with the
  head, so its turns moved them - a harness trait, but a player's hands move while riding by
  the stick too.)
  - **Taking up:** a put-in rein follows its hand until the hand has been slower than
    0.15 m/s for 0.3 s, at most 2.5 s (`kReinsTakeUp*` [G], as the rival's notes do it):
    settling the hands is no spur, pull or turn. A rein taken by the grip has none: it is
    held where it was taken, as in step 1.
  - **The stick rides alone:** while the stick moves the horse (`ReinsInput::stickRides`,
    from the caller's stick keys) the reins give no key, their gait goes back to a stand and
    their rests follow the hands; let go, the reins steer from where the hands are. This
    holds in both modes (step 1's reins are never ridden with the stick by its scenarios).
  - reins_test "the in-hand reins' guards": settling with no input, taken up once still or
    after the whole time, none for a taken rein, the stick's ride and the hand-over back.
- `ReinsInHand=0`: step 1 as it was, a rein held only while its grip is. reins-drawn.txt,
  reins-hill.txt and reins-ride.txt pin it (they test that mode).
- Logic: vr/Reins.h (`ReinsSettings::inHand`, `ReinsHandState::given`,
  `ReinsState::riddenSeconds`, `ReinsVerdict::givenNow`, `StepHands`); the log says "the rein
  put into the right hand (in hand, the mount over)". reins_test "the reins in hand": 24
  checks (put in after the mount and not before, kept with the grips open, the trigger
  spurs, a press lets go, a held grip takes nothing back, not put in again, a press in front
  takes it, a press out of reach takes nothing, a rein taken early, a menu, an untracked
  hand, a remount, the mode off).
- Harness: tools/hand-scripts/reins-in-hand.txt (mount, put in, spur with the grips open,
  stand, a press lets the right go, a press takes it again, dismount).
- Open: the hand stays as the fingers are - an open hand shows holding a rein; whether 2 s
  is right after the mount, the taking up's numbers, and whether resting hands ever steer,
  in the headset.

## 9. Nadi's ride of 2026-12-07: what works, two bugs (fixed 2026-12-07, headset open)

Nadi in the headset (main 9afe3480): the reins in hand "ging gut". Two bugs, read from the
log and the capture of that ride (saved in `D:\Modding\OBVR-run-logs\2026-12-07-ride`, the
capture `OBVR-performance-2026-12-07_12-56-54-2`); no harness run yet (Nadi: "keine harness
runs"). Labels as in section 7.

### 9.1 The dismount: a jump, then a load that never ends

"am ende vom ritt hab ich a gedrückt zum absteigen, die camera view war auf einmal 100 m in
der luft dann black screen forever."

- [M] The dismount itself took about 1.35 s (the capture's present clock: A at 871.07 s,
  "dismounted" at about 872.42 s, the Loading menu at 873.06 s). The log's two "frame"
  numbers (CameraHook's `frameCount`, ViewFade's presented frame) are different counters.
- [D, from the once-a-second "Reins drawn" lines timed by the capture] The horse moved about
  450 units/s before; between 870.40 s and 871.42 s it moved about 6350 units along its own
  heading and 911 units up, almost all in one step, then stood. A one-off displacement, not
  a gallop. Whether it came just before or just after the A press is not settled.
- [R] Vanilla blocks the player's movement input during the dismount
  (`InitiateDisMountHorsePackage` 0x0066CF20 sets +0x71D; the handler 0x00671620 reads input
  only when not under AI control); OBVR's reins, stick and horse turn all go through that
  handler, AnalogWalk is off while riding, room follow is off in third person, no teleport
  line. [D] None of OBVR's input moved the horse.
- [D] About 1.5 cells in one step is past the loaded grid's recentre (0x00444FB0), which
  opens the Loading menu while cells are queued. The menu stayed open 20.7 s until Nadi quit;
  the main loop ran on (world renders, menu input). OBVR blacked the view for it, hence "black
  forever". Why the menu never closed is unread.
- [G] What moved the horse: the engine when a moving horse switches to the dismount idle; or
  OBVR's hand bodies or capsule (they once made a horse jump, 2026-10-19); or the physics
  step going from 1/90 s back to 1/60 s on that frame. The harness never dismounted a horse
  that was moving freely.
- Next (needs Nadi's go for harness runs): `horse-dismount-moving.txt` - gallop on open
  ground, A with the stick still held, a per-frame line of the horse's and the player's
  places from the press to "dismounted"; bisect with `[Hands] Enabled=0`, `Reins=0`, the
  stick let go before A, and Full VR off. Expect no horse step over about 30 units, the
  dismount within 2.5 s, no load after it. Small (Sonnet 5.5, medium); the fix once the
  trace names the frame and the caller (Opus 5.5, high).

### 9.2 The body shakes on the horse and the legs clip into it

"der körper zittert ausserdem auf dem pferd ständig ... unterkörper clippt oft in das pferd
hinein."

- [R] While riding, `ShowPlayerBody` (game/PlayerBody.cpp) still moves `Bip01` every frame
  so the head lands under the camera, and the camera is RidingBase's steady one (a 2 s
  settle, 0.3 of the bob, upright over the seat). Only the torso turn has a riding case.
- [M] The engine's own camera stayed 118.5-120.4 units over the rider's root through the
  ride; OBVR's camera stood 99.5-125.8 units over the engine's `Bip01` (the "let down" lines,
  logged only on 10-unit moves). [D] The body takes that spread against the saddle: 0.7 of the
  bob (about 15 units at a gallop), the settle lag on slopes and pace changes, about 20 units
  from the upright eyes over a tilted horse, the look-down step back. The legs add to it:
  riding, the feet keep the animation's height while the hips move, so the knees pump.
- [R] No per-frame alternation found; the shake is the counter-bob [D].
- Fix (Chasm's way, `BodySolver::ride`, their design doc; their code is not public): while
  mounted leave the skeleton where the engine seats it on the horse's `ActorParent`, bend the
  trunk so the head meets the camera (a capped hip lift, then a gap), no feet IK, no lean
  anchor, no look-down shift; RidingBase stays. A pure `game/BodyRideLogic.h` with its test.
  Medium if the first-person body plays the rider's seated pose, large if OBVR has to build
  the seat from the horse's model - unread [the key unknown].
- Next (needs Nadi's go): one run of `horse-ride-gallop.txt` and `reins-ride.txt` with
  `ini Debug BodyTrace=600` and a film, at HorseBob 1 and 0.3: the legs' animated feet tell a
  seated pose from a standing one, `Bip01` minus its seat over time separates the bob from
  any flicker. The same runs after the fix are the evidence.

### 9.3 What the harness then showed, and the fixes (2026-12-07 afternoon)

Nadi released harness runs ("oder ja mach harness"), then stopped them again ("keine harness runs mehr ich
teste selber alles"); the last fix below is built and unit-tested but its own harness check was cut off.

**The dismount** (horse-dismount-moving.txt, horse-dismount-stuck.txt, `[Debug] HorseTurnProbe`'s dismount
trace, game/DismountTrace.h):
- [M] A at a gallop does nothing: the dismount needs a standing horse (13:44, the bytes stayed 0000).
- [M] The jump is one frame, the dismount's third (the idle's start), the horse moved 514 to 2340 units while the
  player stayed; the player is put at the horse's entry point at the dismount's end (the load in Nadi's ride).
- [M] Its source: the horse's ActorAnimData accumulation (AccumRootTranslate, +0x18) grows by the whole ride's root
  motion (8707 units in the stuck run), and on that frame movementDelta (+0x0C) came out as all of it at once
  (15:02). The same with `[Hands] Enabled=0` (8707, a 865-unit jump, 15:07) and with `[Hands] Reins=0` (8707, 572):
  not OBVR's hands or reins. A run with OBVR off was not possible in the harness. [R] The engine zeroes the
  accumulation each frame for the rider (tes4decomp Animation.cpp 3271-3275), not for the horse.
- Tried first: zeroing it every frame of the ride (15:16 build): no jump (the dismount's largest horse step 55 and 36
  units), but the ridden horse barely moved (195 units in four seconds of gallop, horse-ride-drift.txt 15:22). Not
  kept.
- **Fix (42e96826):** game/HorseAccum.h - the engine's own ZeroGlobalTransform (0x004728C0) on the horse's
  animation once, on the frame the player's dismount byte comes on, two frames before the idle hands it out.
  [D] At the dismount it acts as the per-frame zero did there (the horse stands from that frame on); **not run in
  the harness** (stopped by Nadi). Check: a long ride, stop, A; expect "Horse: the dismount begins - the horse's
  animation accumulation zeroed" in the log and no jump.

**The body** (horse-body-seat.txt, films of the head bowed 60 degrees at a stand, a walk and a gallop):
- [M] The seated third-person body is the engine's own riding pose (the thighs either side of the saddle). The
  engine's first-person camera on the horse sits about 10 units ahead of that body's eyes; the body stood with its
  head under it sat that far behind the seat, on the saddle's back - the clipping.
- Tried: the hips pinned on the seat and only the trunk bent to the head (a pure SeatBend, kept out): looking down
  the chest filled the view; the eyes' pivot model and pinned hips do not go together. Not kept.
- **Fix (28f07b40):** the riding base holds the seated body's own eyes (camera/RidingBase.h RiderEyesOffset: noted
  by the body pass before it moves the body, laid on the next frame's engine camera), and the body is stood under
  the view with the base's hold given back (RidingSeatHold), so it rides the seat's bob and settle while the view
  stays steady; the lean's room carries the hold too. [M] The eyes over the seat moved from 2 to 5 units behind it
  to 4 to 6 ahead (the rider's head), sideways from 3-4 to under 1; horse-ride-drift.txt: climbs median 1.4, level
  1.7 units (before 1.6 / 5.9); on foot body-lean-keep1.txt the same numbers as the old DLL; reins-in-hand PASS.
- Open: whether the shake is gone in the headset (the body now moves with the horse under a steady view, as a
  rider's does); the trunk's bend to a head moved in the room is the on-foot lean's.

### 9.4 Nadi's test of 2026-12-07 16:00 (OBVR.dll ca62188d) and the step back

Nadi in the headset: "jetzt clippt mir der körper in die vr sicht. war davor eig besser .... aufsteigen: der 3rd
person char ist nun rechts von mir statt vor mir. absteigen: immernoch sicht 100m in der höhe, dann wars ok. beim 2.
mal absteigen: sicht 100m höhe dann falle ich und pferd aus 5m höhe auf den boden." Log saved in
`D:\Modding\OBVR-run-logs\2026-12-07-ride2`.

- [M] Both dismounts zeroed the accumulation at their first frame ("Horse: the dismount begins") and the horse still
  jumped: 2691 and 2829 units (the second 600 up, then it fell with the player), the player left where the horse had
  stood until the dismount's end. So the pile comes back between the dismount's first frame and the idle's.
- **2a7b7b89:** the rider's own eyes and the seat's hold (28f07b40) reverted - the body is stood as before
  2026-12-07 (section 9.2's causes stand, the fix is open); the horse's accumulation is now zeroed on every frame of
  the dismount (the per-frame zero of 15:16 had no jump). Built and unit-tested; not run in the harness (Nadi: "kein
  harness run"). Deployed on Windows as OBVR.dll 5c213a36.
- Open: whether the mount's view (the rider to the right instead of ahead) came with 28f07b40 - unverified; the
  body in the saddle needs a way that keeps the view clear of the body (the rider's own eyes put the chest at the near
  plane).
- **2a7b7b89 in the harness** (Nadi: "harness go", 17:05-17:18, the DLL deployed as 5c213a36): horse-dismount-stuck.txt
  - a ride's accumulation of 8707 units, the dismount's largest horse step 39.8 units (798 before the fix, same
  place); horse-dismount-moving.txt - 2846 units piled, largest step 0.9 (about 250 before); horse-ride-drift.txt
  rides the hill as before (the climb mark at 93138 against 93137), climbs median 1.9 units; reins-in-hand PASS; no
  crash. [M] The trace still reads a movementDelta of the whole pile on the idle's frame, and the horse does not
  move by it - what of the zero keeps it from moving is not read. Headset open.

### 9.5 The rider's own eyes with a faster settle (tried 2026-12-07 evening, not kept)

Nadi: "den körper vorschlag, harness go" - 28f07b40 again with kRidingSettleSeconds 0.35 (the rival's ease) instead
of 2, so the body in the saddle would not run ahead of the view after a change of pace. Measured with
horse-body-seat.txt and horse-ride-drift.txt (the riding base's lines; the gap is the rider's eyes against the view,
what the body in the saddle stands ahead of it; tools in the job, numbers here) [M]:

| | stand | walk | gallop | climb | down the hill |
|---|---|---|---|---|---|
| engine's camera, 2 s (before 2026-12-07), gap median / p95 | 2.1 / 4.4 | 4.6 / 9.2 | 7.3 / 9.4 | - | - |
| rider's eyes, 2 s (28f07b40), gap | 1.4 / 2.8 | 5.0 / 10.5 | 6.1 / 8.7 | - | - |
| rider's eyes, 0.35 s, gap | 0.7 / 1.6 | 4.8 / 7.8 | 6.8 / 9.0 | 19.5 / 24.4 | 16.9 / 24.4 |
| the view's height over the horse, range, 2 s / 0.35 s | 2.3 / 3.0 | 4.9 / 7.7 | 4.2 / 6.3 | - / 22.7 | - / 24.2 |

[D] The gap is the stride's bob and, on a slope, the view stood upright over a tilted seat - the very things the base
holds steady - not the slow settle: a faster settle gave more bob in the view and no smaller gap. A body held rigid in
the saddle under a view held steady moves against that view by whatever the view leaves out, up to 25 units on the
priory's hill, into the near plane. Not kept (stash "rider-eyes + seat hold + settle 0.35"); main keeps the body under
the view (as before 2026-12-07) and the dismount fix. What would take it up: the hips in the seat and the trunk and
neck taking up the gap (the rival's spine bow), with the eyes' pivot and the look-down step back - not tried.

### 9.6 Both, behind a switch (built 2026-12-07 evening, headset open)

Nadi: "Bauen wir mal beide mit schalter ingame dann teste ich beide und kann umschalten". `[Body] SaddleSeat`
(Settings: Moving, "Body in the saddle", off by default), ad1efe6a:
- **Off (A):** the body stood under the view as on foot, as before 2026-12-07.
- **On (B):** the hips stay where the engine seats the rider; the view holds the seated rider's own eyes
  (RiderEyesOffset, noted by the body pass before the bend); the trunk turns at Bip01 Spine towards the head wanted
  under the view - back by the eyes' offset the way the head faces and by the look down's step back - at most 35
  degrees, the hips up to 12 units in the stirrups for a head above, the rest a gap (game/BodySeatLogic.h,
  BodyUpright.cpp StandTrunkSeated, BodyIk StepBodySeat, PlayerBody SitBodyInSaddle; body_seat_test).
- [M] horse-body-seat.txt with B: the crotch right behind the pommel at a stand, a walk and a gallop, no chest in the
  view looking down; the trunk 0 to 12.5 degrees, the head 0.1 to 6.2 units short. horse-ride-drift.txt with B over
  the priory's hill: the trunk 4 to 24 degrees (24 at the gallop, 15 uphill, 20 down), the hips up to 3.2, the gap
  at most 3 units (it was up to 25 with the hips held and no bend); sideways climbs median 1.0 units. A films as
  before. Films and table: https://claude.ai/artifact/NhYHWHG4RyrQ3mNTzpUpTP (private).
- Open: the feel in the headset, the trunk leaning up to 24 degrees at a gallop.

### 9.7 Nadi's ride of 2026-12-09 (OBVR.dll c0bda48c): three fixes

"beim aufsteigen ... mein player char und pferd RECHTS von mir statt vor mir ... beim absteigen wieder view 50m in der
luft. und dann körper und pferd in der welt aber iwo anders. dann body auf pferd angeschaltet. geht nun besser. view
ok. aber body flimmert. und beim absteigen 100m view in der luft, dann 150, dann 200, dann black screen." Log in
`D:/Modding/OBVR-run-logs/2026-12-09-ride`.

- **The dismount, again.** [M] All four dismounts of that ride zeroed the accumulation on every frame (2a7b7b89) and
  the horse still went. The harness check of 2026-12-07 17:05 was wrong: it looked only at two scenarios whose horse
  stood against a fence; horse-body-seat.txt of the same evening, in the open, has a 1585-unit step at the dismount
  with that build, and its trace shows the delta coming on the idle's frame although the accumulation read 0 the
  frame before. What piles the motion up and hands it out is still not read.
  **Fix:** game/DismountDelta - the engine's three calls of Animation::GetDelta (0x0060445A, 0x0063C872, 0x00654725;
  the function clamps a person's delta to four times the frame's way and leaves creatures out) go through OBVR; for
  the horse last ridden, while the player's dismount byte is on and a second after, a delta over 30 units is handed on
  as none. [M] horse-body-seat.txt: the step of 3268 units arrives at 0x0063C872 and is dropped, the horse's largest
  step through the dismount 1.0 units (1585 before); horse-ride-drift.txt after an 18594-unit ride: 1.7. A guard at
  the place the engine takes the step, not the cause's removal.
- **The mount's picture beside the view.** [M] The third person's base is the chase camera, which looks at the
  player; the headset's turn from the room's forward goes on top, less the body's share. With the head 45 degrees to
  the left at the press (horse-ride-drift.txt) the rider stood at the left edge of the mount's picture. **Fix:**
  vr/EngineAnimViewLogic.h AnimFacingShare - through the engine's own third-person animations shown in third person
  ([Look] FirstPersonAnimations=0) the head's yaw of the animation's first frame is what is taken out of the base, so
  the character is ahead of wherever the head faced then. [M] The same run: the rider in the middle of the picture,
  at the mount and at the dismount.
- **The body flickering with SaddleSeat.** [D] The seat's bend and the rider's eyes were read from the bones' world
  places, which after the body IK's give-back (locals only) could still be last frame's bent ones: a loop. Nadi's
  ride had the view 6 to 43 units ahead of the engine's eye (median 27) where the seat puts it 8 ahead; without
  SaddleSeat -14 to 24 (median 0 to 6). Not reproduced in the harness (the trunk read the same every frame there).
  **Fix:** the skeleton's world places are made again from its locals before the seat is read (PlayerBody.cpp
  SitBodyInSaddle). Headset open.

### 9.8 Nadi's ride of 2026-12-09 22:29 (OBVR.dll f974df7e): the seat for good, grip-held reins, a fluid pace, reins or stick

Nadi: "jo geht nun perfekt. mach body in the saddle auf pferd on und standard und entferne den toggle ... die
reins ... soll man mit grip halten ... ab und aufsteigen der 3rd person view war immer rechts von meiner vr sicht
... wenn ich die reins aufs pferd haue passiert direkt danach oft ein slow down zu früh", then "jo machen wir
auch stufenlos. außerdem ins onboarding und obvr settings menu ob spieler mit reins spielen wollen oder mit stick
reiten, und dementsprechend ausschalten dann jeweils".

- **The saddle seat is the only way** ([Body] SaddleSeat and its row are gone; a key left in an OBVR.ini is ignored).
- **The mount's and dismount's view, second fix.** [M] 9.7's fix took the head's yaw out of the camera in place of
  the body's share; that is right only while the share is 0. Nadi's ride: the head 8.4 to 59.3 degrees from the
  room's forward with shares of 23.6 to 55.0, the character to the right each time. Both belong out: the share
  (the body turned in the room) and the head's yaw at the animation's first frame (vr/EngineAnimViewLogic.h
  AnimFacingShare returns their sum). [M] horse-ride-drift.txt, 20261209-225141 and -230739: the mount with the
  head at -45 and the share -45, the dismount with the head at 0 and the share -45 - horse and rider in the
  picture's middle third both times (the same case had them at the left edge before). Headset open.
- **A slow-down right after a whip.** [M] Nadi's log: 22 of 30 spurs had a gait down a few lines before or after.
  [D] The hand's way down and back of a whip passes the pull's 7 cm for a moment, and a pull was a gait down at
  once. Now: a pull counts only once the reins have been back for 0.25 s (kReinsPullDwellSeconds); for 0.6 s after
  a spur the reins are given - their rest follows the hand, so where the whip ends is the new middle
  (kReinsSpurGiveSeconds); and a spur is heard whatever the pull. reins_test TestWhip.
- **Held by the grip again**, and only so: the in-hand reins of section 8 and their switch are removed (a
  `ReinsInHand` key left in an OBVR.ini is ignored).
- **The pace is fluid.** The reins keep an effort, 0 a stand to 1 the full gallop:
  - a spur adds 0.25 (the trigger, the lightest flick) to all of it (a flick falling at 3.5 m/s or more), and the
    effort then eases over 8 s to 0.7 of where the spur took it (the cruise);
  - a pull takes off up to 1.5 a second, by how far the reins are back past 4 cm (all of it at 15 cm); where the
    horse is slowed to it stays; at 0 it stands; drawn back again at a stand and held 1 s, it backs, as before;
  - let go, the effort is kept for ReinsCoastSeconds and then falls 0.5 a second to a stand;
  - up to 0.30 the horse walks, over it it gallops (back to the walk under 0.26), and the game's pace factor for
    the gait is written to 0x00B14E58 (game/AnalogWalk.cpp SetRidingPace): the walk from 0.35 of its own pace to
    all of it, the gallop from 0.6 to all of it. [R] 0x005FCAB0 takes that factor for an actor whose rider
    (vtable +0x388) is the player. [M] reins-ride.txt 20261209-225709: at a pace of 0.89 to 0.85 the horse walked
    134.4 units in 2.2 s from a stand, at 0.56 it walked 82.7 in 2.0 s; the hardest flick from that walk was a
    gallop at pace 1.00, 282 units in 0.7 s; 15 cm back brought it to a walk and a stand.
  - The numbers are first guesses until the headset. Not fluid: the gait itself - Oblivion's horses have a walk
    and a gallop, so between them the horse changes its legs at one point (0.30 up, 0.26 down).
- **Reins or stick, one of them.** With `[Hands] Reins=1` the stick's keys are not handed on while riding (the fly
  camera aside); with 0 the stick rides as in the game and there are no reins. The row "Ride with the reins" says
  so and is on the guide's comfort page after the walk direction (kGuideRevision 3: the guide comes back once).
  [M] reins-ride.txt: the left stick pushed 1.5 s on the horse with the reins on, 0.0 units; horse-ride-drift.txt
  with Reins=0 rides by the stick as before (PASS). 25 stick-ridden scenarios pin Reins=0 since.
- Runs, Windows, no SteamVR, DLL 0f23ed04: reins-ride, reins-hill, reins-drawn, horse-ride-drift PASS;
  reins-in-hand failed on one expected line's old wording and passed with it fixed (the scenario went with the
  setting afterwards). 0 crashes.
- **The reins pulled up and back, again and again (2026-12-12).** [M] Nadi's ride 2026-12-11 15:30 (Windows,
  68e425a8, OBVR-run-logs/2026-12-11-play2): one pull stood the horse, then 37 spurs in a row, the gallop at pace
  1.00 to the end. Nadi (2026-12-12): "ich habe die nach oben und hinten gezogen am ende sehr sehr oft". Each hand
  brought back down and ahead after a pull fell at 1.1 to 3.8 m/s (12 of 37 past 2.5) and read as a flick. 0619c9dc's
  2.5 m/s peak caught the slower two thirds only. The fix (vr/Reins.h): a fall that ends 7 cm or more ahead of where
  the hand was drawn back to within 0.6 s is the reins given back, never a flick (kReinsGiveBack*); and the rest no
  longer follows a raised hand up at once (a hand raised and lowered back to where it rode read as a pull toward the
  lap for as long as it stayed there). [M] reins-pull-up-back.txt (two hard flicks, then five pulls up 10 cm and back
  15 cm held 0.5 s, the hands back down at about 3.5 m/s; four rounds): PASS 20261212-134630-slot1, 8 spurs, 4 of 4
  stood; on main 6b6e8f6f FAIL 20261212-135151-slot1, 28 spurs, 0 stands. reins-pull-lap.txt (the reins lowered
  toward the lap, 0619c9dc's case): PASS 20261212-134918-slot1; on 68e425a8's Reins.h FAIL 20261212-120339-slot1
  (12 spurs, 0 stands). reins-ride PASS 20261212-134309-slot3. [D] A pull of half a second takes about 0.2 off the
  pace (kReinsBrakePerSecond 0.6 after the 0.25 s dwell): from the full gallop five short pulls, or one held about
  1.8 s. [D] A flick that ends 7 cm or more ahead of a hand drawn back within 0.6 s is lost: the trigger still spurs.
- Open: the headset for all of it; the hands' light flicker Nadi saw off the horse (not looked into yet).

### 9.9 The dismount's leap: the cause was OBNG's far-actor route (found 2026-12-19 by the OBNG session)

Section 9.7 left open what piles the ride's motion up and hands it out. It is OBNG, `[Route] ActorFarWhole=1` (on in
its player INI): it takes Actor::Update (0x00603CA0) and sums the animation's steps for an actor whose own update is
left out. A ridden horse is updated through its rider, so OBNG saw no update of it for the whole ride, and gave its
first one after the dismount up to half a second and every step of the ride.

- [M] horse-dismount-moving.txt, 2026-12-19 19:25, OBVR.dll aed39d4d in all runs, read from their logs:
  - ActorFarWhole=1, OBNG as it was: OBVR's guard (9.7) drops one step of 1390.9 units at 0x0063C872.
  - ActorFarWhole=0, the same OBNG: no step for the guard to drop.
  - ActorFarWhole=1, OBNG with its fix: none either; with more logging (19:30) OBNG names the horse (0002008C),
    1567 frames without an update and 1392.7 units owed until then.
  One run each. The horse itself did not leap in any of them, because the guard caught it.
- [D] This is the leap of Nadi's rides (2700 to 6350 units: the longer the ride, the farther), and why zeroing the
  engine's accumulation did not help: the sum was kept in OBNG's own table.
- The fix is in OBNG's coming 0.1.2. **The guard stays:** OBNG up to 0.1.1 has the fault, and one compare a call is
  what it costs. Headset open with the fixed OBNG.

## 10. Mounted combat: a rein in one hand, the sword in the other (asked 2026-12-18, not built)

Nadi, 2026-12-18: "horse combat, also rein in einer hand (egal welche), schwert in der
anderen. alles geht wie erwartet." The player rides with one hand on the reins - either hand,
not only the off hand - and fights with a sword in the other, and everything else behaves as
it does on foot.

What "as expected" asks for, read against what exists (to check before building, nothing here
is measured yet):

- **Either hand on the reins.** Step 2 (section 7) already lets one hand alone hold both
  straps and steer. The hand that holds them must be free to be either: a sword drawn in the
  right hand leaves the reins to the left, and a left-handed player (or one who swaps) the
  other way round. The rein hand's grip must not draw the weapon at the hip (section 6, "A grip
  at the hip") and the sword hand's grip must not take a rein.
- **The sword drawn and swung in the saddle.** Drawing by the holster, the blade's contact, the
  physical hits, blocking by contact and the stamina rules all work as on foot. The game itself
  forbids attacks on horseback (section 6, the last point: the trigger of a rein hand reaches
  the game as Attack and the game ignores it in the saddle), so the blade's own hit test
  (game/MeleeHits) has to land the blow, not the engine's attack; whether anything in the engine
  refuses damage from a mounted player is to be read in the EXE first.
- **Steering with one hand while fighting.** The rein hand keeps all its gestures (turn, flick,
  pull, the trigger's spur) while the other hand swings; the sword hand's motion must not be
  read as a rein gesture, and the horse's own motion must not be read as a swing.
- **The body and the horse.** A swing must not hit the player's own horse (its capsules are no
  target of the player's blade), and the blade's contact must not hold the sword at the horse's
  neck or head.
- **Enemies at saddle height.** Foes on foot are lower than the rider: the hit zones and the
  hand's reach are measured from the rider's eyes as they are; a dismount by a heavy blow (the
  game's knockdown) is the engine's.

Cost: medium to large - most parts exist (one-hand reins, holsters, blade contact, physical
hits); new are the rein hand chosen by what the other hand holds, the attack routed past the
game's saddle refusal, the own horse excluded from the blade. Risk: the engine's mounted
attack rules (unread), and the feel of steering one-handed mid-fight in the headset.
Tests to write first: a harness ride with the reins in the left hand and a longsword drawn in
the right against a frozen beggar, and the same mirrored.
