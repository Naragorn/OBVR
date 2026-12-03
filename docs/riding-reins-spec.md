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
  4 cm, the full turn at 20 cm. One hand alone holds both reins.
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
| `reins-ride.txt` | the reins alone: take, flick, steer right, straight, steer left by one rein, trigger to a gallop, slow, stand, back, let go and coast |
| `reins-hill.txt` | the reins up and down the hill: gallop up, turn round by the reins, ride down |
| `horse-ride-compass.txt` | the stick in every direction: ahead, left, right, back, the diagonals, the gallop |

The runner got `turned-left`, `turned-right`, `rose` and `fell` for these.

## 5. Results

(filled in below by the runs)

## 6. Open

- **Headset:** every number in section 2 is a first guess. To feel: the dead zones, the
  flick's threshold, whether a turn at a stand looks right, the coast.
- **Step 2, reins drawn:** from the bit to the hands. The bit's place has to be measured on
  `horsehead.nif`; a strap that bends is new drawing code. Medium to large.
- **Step 3, fluid pace:** the pace factor for the mount, a trot-like slow gallop. Small to
  medium, feel in the headset.
- **Step 4, on and off by hand:** grab the saddle to mount, a gesture to get off. Medium.
- The trigger of a rein hand also reaches the game as Attack. The game ignores it in the
  saddle; if a mod allows mounted combat, the trigger has to be taken from the game there.
