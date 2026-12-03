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
| `reins-hill.txt` | the reins up and down the hill: gallop up, turn round by the reins, ride down |
| `horse-ride-compass.txt` | the stick in every direction: ahead, left, right, back, the diagonals, the gallop |

The runner got `turned-left`, `turned-right`, `rose` and `fell` for these, and
`--plugin-set FILE:Section:Key=Value` for a setting of another plugin in the run's slot.

## 5. Results (2026-12-03, Linux, no SteamVR, parallel slots)

Run folders are under `artifacts/hand-script/<scenario>/` of the reins worktree. Not in Git.

**What the runs showed of the reins** (measured, the same in every run that rode):

| Step | Asked | Measured |
|---|---|---|
| Take both reins, 2 s | nothing moves | 0.0 units |
| Flick, then 4.2 s | the walk | 241 to 301 units |
| Both hands 12 cm right, 3 s at the walk | a turn right at the share 0.55 | 100.0 to 100.7 degrees (100.9 from the game's ramp and rate) |
| One rein 12 cm back, 3 s | the same turn left | 100.6 to 100.7 degrees |
| Trigger, then 2.2 s | the gallop | 977 to 1077 units on free ground |
| Both reins back 12 cm | the walk at once, the stand after 0.8 s | "a gait down" at once, 0.0 to 1.0 units between `halted` and `standing` |
| Eased, drawn back again, held 4 s | backing | 163 to 167 units backwards |
| Spurred, let go | 2.5 s on, then the stand | 103 to 108 units after letting go, then 0.0 |
| Both hands 20 cm left at the walk, 2.6 s (hill) | the full turn | 156.9 to 157.8 degrees |
| Gallop up the hill, 2.5 s | the player rises | 1161 to 1170 units, 403 to 405 up |
| Gallop down, 3 s | the player falls | 1405 to 1407 units, 437 to 439 down |

The stick, for comparison (`horse-ride-compass.txt`): 2.5 s left at a stand 148.4 to 149.4
degrees, right 149.0 to 149.4, 0.8 to 2.3 units moved; the diagonals 1.5 s each 79.2 to 81.9
degrees while riding; backing 3 s 126 to 173 units; the gallop 1194 to 1348 units.

**Which runs passed.**

| Scenario | Passed | Failed, and why |
|---|---|---|
| `reins-hill.txt` | 20261203-123807-slot2, 20261203-124630-slot1 | scene, see below |
| `horse-ride-compass.txt` | 20261203-120724-slot2, 20261203-123807-slot3, 20261203-124550-slot4, 20261203-135528-slot1 | scene, see below |
| `reins-ride.txt` | 20261203-125825-slot1 (the code as it is now); 20261203-115700-slot1 and 20261203-120120-slot1 (one rein still counted half then: 80 degrees) | scene, see below |

**Not shown yet.** `reins-ride.txt` in its last form (the turns at a stand, the ride along
the free line) and the second placement in all three have not run: at 13:47 and 13:55 the
kernel's out-of-memory killer took Steam down (swap full; three slot games of mine beside
another session's, an Android emulator and the browser), and no game starts without Steam.
Every reins step in the table was seen before that, in the older order of the scenario
(the turns at the walk). The
unit tests ran plain (381 of 381); the sanitizer build has not run since the last two changes
(one rein counts whole; the console line run as its reference).

**What the failed runs were.** None was a fault of the reins; each is fixed in the scenarios
or the harness, the last two fixes unproven for the reason above.

- The mount missed: Activate takes the right hand's laser, and with `LaserPitchDegrees=40`
  the scripted hand pointed into the ground. The hand is tilted up 30 degrees now.
- The horse took no console line. A line with a form ID that starts with a digit before it
  (`0002008C.setpos ...`) never reached the game. OBVR now runs such a line as that
  reference (`SplitScriptConsoleRef`), so the horse can be put anywhere. That was the
  harness doc's open point of 2026-11-10.
- A conversation opened in the saddle: Oblivion Walkers' runner for help. `--plugin-set
  OblivionWalkers.ini:Dungeons:MessengerHours=0` (new) is the switch Walkers has for him
  (read in its code). No conversation in the three runs since; too few to prove it.
- With everyone's AI off the horse turns but does not walk. The AI stays on for the ride.
- In its first seconds under the rider the horse took steps of its own (up to 61 units and
  20 degrees). It is put in place a second time four seconds later. Not run yet.
- A wall and rocks beside the yard stopped the horse at -54842 89545 and -55240 90169. The
  reins ride now turns at a stand and rides the line that was free in every compass run.
  Not run yet.
- One run's game ended ten seconds after the mount (20261203-135448-slot2), three seconds
  before the out-of-memory kill of Steam. No crash log; taken as part of that, not proven.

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
- The trigger of a rein hand also reaches the game as Attack. The game ignores it in the
  saddle; if a mod allows mounted combat, the trigger has to be taken from the game there.
