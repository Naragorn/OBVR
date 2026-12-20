# Rotation of an opponent's weapon, 2026-12-20

With the earlier contact rule, the opponent's right hand spun relative
to the forearm. The weapon stayed with the hand. Two final runs with the
current rule covered 39 incoming blows and 67 right arm contact samples
without another burst. The original Windows headset case remains unverified.

## Reproduction after a contact block

In `blade-parry.txt` the bandit drew an Iron Warhammer. The player's open left hand
touched the bandit's arm. The log recorded the bodies entering the world. The next
blow was **blocked by weapon contact** at 74 degrees and 25 units. The separate
blade parry never fired, so the two parry expectations failed. This was
`combat-before`, 20261220-163033-slot3, diagnostic DLL 2a2440b51fe86b79.

The right hand began turning rapidly against the forearm about 54 ms after the
block. The burst lasted about 1.83 s. In a continuous 736 ms section of that burst,
the hammer swept **8.83 turns** in the horizontal plane. The torso turned 28.86°.
The hammer's orientation in the hand stayed within 0.001° of its initial orientation
throughout that section. The largest mesh under the weapon, `IronWarhammer:0`,
followed the weapon node. The rotation was already present at the wrist.

[The 54 consecutive samples](warhammer-block.csv) include the normalized weapon
and torso axes in world space and the weapon axis in right-hand space. For either
world axis, take `atan2(y, x)`, unwrap adjacent changes into ±180° and subtract the
initial angle. Each hammer step was positive, from 6.3° to 118.7°. The horizontal
projection stayed above 0.46 of unit length. The 3,178.39° total therefore does
not come from adding back-and-forth motion or crossing a vertical pole. Times
are relative to the hit handler's block check, tick 52306574949.

With the current rule the same script drew a spiked club instead
(`combat-now`, 20261220-163033-slot2, a57a66ebfd96c290, PASS, four full parries).
There were large swings in world space, including one where the torso itself
turned about 335°. The hand moved at most 19.7° per sample relative to the
forearm. Different equipment makes these two runs unsuitable as a controlled pair.

## Method

Linux, headless light slots, stand-in at 72 Hz, `OBVRHarness`, Walkers'
`MessengerHours=0`. Slot-only builds based on 4bfddee4 kept the installed game
untouched. To restore the earlier touch rule, only the last argument to
`TouchGainsFor` in `StepLivingTouch` was forced to false. This re-enables the
pre-e8714f68 arm gains on incidental contact in combat. Intentional holds were
unchanged. This does not recreate the complete Windows build from December 19.

A temporary probe sampled world transforms once per frame before `UpdateHandMode`.
It tracked the root, pelvis, spine, upper arm, forearm, right hand, `Weapon` and
the largest leaf below it. The direct parent of `Weapon` was `ReScale R Hand`.
For each continuous stretch with the same actor, weapon and mesh, remove scale
from each world matrix by polar decomposition. Compute relative orientation as
`transpose(parent) * child`. This works across the extra parent node. Check both
the weapon relative to the hand and the hand relative to the forearm. Keep the
draw animation separate from attacks (process actions 2 and 3). A large change
in the weapon's world angle alone can also be a turn of the whole fighter.

## Fixed longsword

[enemy-weapon-turn.txt](../../tools/hand-scripts/enemy-weapon-turn.txt) gives
0001C45B the Iron Longsword 00000C0C, verified as `LongSword:0`. The player
first takes hits with empty hands, then holds a sword across the body and
finally points it forward. CombatReach is 100 as in the Windows INI.
StaggerSides is off. AI choices and distances vary between runs.

The table covers continuous samples with the drawn sword up to the `touch`
mark. That mark starts a fast left-hand reach that can knock the opponent
down. No shove knockdown occurred in the comparison interval. A step is the
shortest angle between successive right-hand orientations in forearm space.
The 30° count is descriptive, not a gameplay threshold.

| Touch rule | Run on 2026-12-20 | Poses | Blows checked | Full parries | Peak step | Steps over 30° |
|---|---|---:|---:|---:|---:|---:|
| Earlier | duel-repeat 163823-slot4 | 2,951 | 19 | 6 | 175.90° | 524 |
| Current | duel 163429-slot2 | 2,951 | 15 | 5 | 17.03° | 0 |
| LivingPhysics off | duel-off 163429-slot3 | 2,950 | 14 | 7 | 15.92° | 0 |

In all three, during attacks in this interval, the weapon's orientation
relative to the hand stayed within 0.001° of its first attack sample.
The earlier rule produced four sustained bursts before `touch` and a fifth
after recovery. For each burst, a probe in `StepLivingTouch` recorded right
arm contact in combat and a successful `SoftenLivingBones` call within
two samples of onset. The earlier rule applied gains on all 23 frames
with right arm contact. There was no torso or leg contact recorded by this
probe in that run.

- At 28.221 s from the first actor sample, the sword blocked the blow
  by contact. The rapid steps began at 28.234 s and lasted to 29.900 s.
- At 33.595 s they began about 0.75 s **before** the next parry.
- At 52.554 s the angle check let a blow through (49°, minimum 60°).
  The hand was already spinning before the next parry at 52.971 s.

During the knockdown itself in the earlier and physics-off runs the sword
did change orientation in the hand. That separate movement is excluded
above. The first attempt, duel-old 163641-slot4, triggered a yield and was
discarded. The repeat disables that gesture. The scenario's checks establish
that the fight, parries and missed blocks occurred. The angle measurements
require the diagnostic build.

## Fixed warhammer

[enemy-weapon-turn-hammer.txt](../../tools/hand-scripts/enemy-weapon-turn-hammer.txt)
gives the same fighter 00019172 (`Warhammer:1`, different from the bandit's
242ABF78). Both slots used CombatReach 85. The left hand reaches toward
the fighter's right arm before drawing a sword and again while guarding.
`Shove=0` and `PushPeople=0` were set. The last reach still produced a slap
and knockdown in the earlier run, so the same cutoff at `touch` applies.

| Rule | Run on 2026-12-20 | Poses | Blows checked | Full parries | Peak step | Steps over 30° |
|---|---|---:|---:|---:|---:|---:|
| Earlier | hammer-old 164308-slot3 | 3,000 | 18 | 6 | 172.62° | 983 |
| Current | hammer 164308-slot4 | 3,005 | 19 | 2 | 24.98° | 0 |

In the earlier run the first right arm touch was at 11.014 s, rapid
wrist movement began at 11.028 s and the next blow came through without
a guard at 11.211 s. The player had yet to draw a sword. Four sustained
bursts occurred before `touch`. The current run included five blocks by
contact. The weapon's orientation in the hand stayed within 0.001° during
attacks in both intervals.

The two diagnostic builds (earlier 3721ef485676faa1, current 01f601a1a7089c53)
also recorded the part touched, the combat flag and whether any bone gains
were applied. Across the entire scripts the earlier rule applied gains in
178 of 178 right arm contact samples, the current rule in 0 of 13. Only
one of those 13 preceded the cutoff. The trial controls inputs and equipment,
not the number or timing of contacts.

Both initial summaries reported FAIL because the script expected
`a block forced for the weapon by contact 1`. The actual clause is
`for the weapon by contact 1`. Replaying both full logs through
`hand_script_runner.evaluate` with that correction and additional block
and through verdict checks passed. The controller and console commands
were identical.

## Confirmation with the final scripts

Both current-rule scripts passed in fresh slots with the contact probe
(01f601a1a7089c53). The following counts cover the full drawn-weapon
trace through `away`, including the final reach. Neither opponent was
knocked down. Classify each blow once using the parry result, the weapon
contact verdict or an unguarded hit. Ignore blows after the trace closed.

| Weapon | Run on 2026-12-20 | Parried | Contact block | Through or unguarded | Right arm contact samples | Peak wrist step |
|---|---|---:|---:|---:|---:|---:|
| Longsword | duel-current2 165015-slot1 | 10 | 1 | 12 | 26 | 16.91° |
| Warhammer | hammer-confirm 165801-slot4 | 5 | 1 | 10 | 41 | 22.25° |

All 67 right arm contacts were in combat. None applied gains to the arm.
The hammer trace also had 26 torso contact samples where spine gains
were applied. Neither trace contained a wrist step above 30°.

## Interpretation

The earlier incidental touch rule is sufficient to reproduce sustained
wrist rotation with or without a block in this setup. The current rule
keeps the arms animated on combat touches and left the wrist stable in
these comparisons. This supports retaining e8714f68. A block alone is
a poor trigger for a fix. Neither a weapon attachment correction nor
globally disabling physics is indicated by these samples.

These tests do not establish which weapons the Windows session used.
They do not cover deliberate grapples, every animation or real controllers.
OBNG was present throughout. Mirrored staggers were unnecessary for the
reproduction with the fixed weapons.
