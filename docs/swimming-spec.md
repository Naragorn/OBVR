# Swimming with the arms

Nadi, 2026-11-27: "go schwimmen mit den armen". While the game has the player swimming, the player's own arm strokes
move them through the water. The stick keeps swimming as it does today.

Status: built on branch `swim-1127` (WIP 87c7be8), finished on `swim-1127-win` (2026-11-27), in Nadi's game from
2026-11-27 21:12 to 2026-11-28 14:23. His verdict 2026-11-28: "schwimmen ging noch nicht gut. das braucht mehr
arbeit" - no detail given. Taken up again 2026-11-30 on `swim-1130` (the line in his game then, bookhand-1130 +
bookfix-1130, with swim-1127-win merged): the conflicts his two runs show are gated (below, "The other gestures in
water") and the log now says each stroke. Not run in the harness or the headset since: what the strokes do in the
game is still unmeasured. What was read in the EXE, what is derived and what is a first guess is marked in each
place (read, measured, derived, guessed).

## What the two runs with the strokes showed (read in the logs)

Two runs had the strokes: `OBVR-2026-11-27_23-34-05.log` (one swim, five catches) and `OBVR-2026-11-28_13-55-24.log`
(two swims). The logs had no line per stroke, so neither says how far a stroke carried or how fast; what they do say
is that the strokes set off other gestures:

| Seen in the log | Run | What it was | Now |
| --- | --- | --- | --- |
| "Handover: the weapon hand closed 0.0 units from the worn shield - the sides switch, the shield to that hand", 5 times in one swim (the body mirrored each time) | 11-27 | the right hand's catch beside the shield arm handed the shield over and mirrored the body | no shield handover while swimming |
| "Tablet: both grips closed with the hands together, the scroll not begun - the hands' middle 0.14 m past the ring" (3x), "- the controllers 0.20 m apart (at most 0.20)" | both | a breaststroke's start is the tablet's unroll; it missed by 4 cm, and by under a centimetre | no try while swimming, nothing said |
| "Arm swing: running", "AnalogWalk: sprinting - the pace factor 1.40" | 11-28 | the arms against each other were the arm-swing run (ArmSwingRun=1 in his INI) | no arm-swing run while swimming |
| "Hands: grab - left grip closed, reaching for something within 0.10 m" (5x) | both | each catch sent the game's grab | a swimming hand's grip grabs nothing |
| "Hands: a light swing" (3x), "a forward power swing, 58.2 m/s" | both | the bare hands' pull read as a punch | a swimming hand's swing detector idles |
| "Hands: the left hand made a fist" | 11-28 | the body-push fist (WorldPush), not the fists raised; the fists' ready click was already dropped | the fists: a swimming hand's fist is followed but readies nothing |
| "Holster: reach for the one-handed weapon - drawing" after "the right hand is reaching back", a fighter 7.2 m off | 11-28 | a reach to draw in a fight, by all signs meant; the drawn axe then kept that hand from swimming, as designed | unchanged (below) |

The 58.2 m/s of the last power swing (logged after "the water let go", before "out of the water") is no hand speed;
what made it is not known (a tracking jump is a guess).

## What the player does

- Close a hand (the grip) to hold the water, pull it through the water, open it to reach out again. The swimmer is
  carried the other way from the hand.
- Any stroke works: crawl (one hand at a time), breaststroke (both hands), a single hand paddling, up and down. The
  direction is where the hands push, not where the head looks. Nothing turns the player but the player.
- Both hands holding the water count as one stroke (their mean), so a breaststroke's sweeps out and in cancel and only
  the pull back is left.
- A light stroke already swims. The speed grows with the hands' speed, not in step with it.
- After the stroke the swimmer glides and slows over a few seconds. A stroke never slows the swimmer, except one that is
  clearly a push back against the glide.
- The stick still swims. Stick and arms together never go faster than the faster of the two alone.
- A short buzz in a hand as it catches the water.
- A hand that holds something does not swim: a drawn weapon, a torch, a bow, a grabbed object, a grip that is a
  holster's reach. A closed hand with nothing to take in the water holds the water.

## The design, and why

### How the swimmer moves: a step added in the player's Move wrap

Read (Oblivion.exe 1.2.416, OBNG `re/export/rea-all/functions/0x63c730.c`, 0x5efae0.c, `OBNG/knowledge/player-movement-pace.md`):
the player's walk is `UpdateMovement` 0x0063C730 handing a step (x, y, z in the actor's frame) to `Actor::Move`
(vtable 0x1B4), whatever the character controller's state. OBVR already wraps that call for the room walk and the
analog walk (`game/RoomFollow.cpp`, `OBVR_PlayerMove`): its step goes through the character controller, so walls, the
surface and the shore stay the game's. The stroke is one more step there, `velocity x dt`, turned from the world into the
actor's frame.

Why not the stick route alone (the analog walk's pace factor 0x00B14E58): that factor is the animation's rate, at most 1
(the sprint goes past it at 0x00672E0D). Its direction is the stick's horizontal octant step; the vertical part and a
pace of several swim speeds with a glide behind it are not in it. A step in the wrap takes any 3-D velocity and leaves
collision and the surface to the game.

The game still sees a swimmer: while the arms swim and the stick is idle, the analog walk is given a tiny push in the
stroke's horizontal direction (`SwimNudgeDirection`, `kSwimNudgeAmount` 0.05). Its own step is then a few per cent of
the swim speed (derived: the pace factor 0.05 / 0.65 = 0.08 of the walk's pace), the swim animation plays (guessed),
and the move keys show a direction. The engine's own step and the arms' are not added: the sum is cut to the longer of
the two (`CombineSwimStep`), so the tiny push costs nothing.

Athletics trains from those keys, with no code of OBVR's own (read 2026-11-27, see "Read in the EXE" below): the
game counts a swim use of Athletics for every second the movement flags hold "swimming" and any direction. That is the
vanilla rule; the nudge only has to set a direction key, and it does whenever the glide is faster than
`kSwimNudgeShowsAbove` (6 units a second). A glide slower than that trains nothing, as vanilla's swimmer who lets go
of the keys.

### Speed

The game's own swim speed scales the strokes: `0x005E3920`, the swim walk speed (units a second; same shape as the
walk and run speed getters the analog walk already calls, first bytes `83 EC 10 56 8B F1 8B 06`, read in the EXE; its
body is the formula over Speed, encumbrance and Athletics). A stroke with the hands at 1 m/s swims at 3 swim speeds, the
hands' speed raised to 0.375 (the rival mod's 0.4, as three square roots: no pow in the plugin's runtime), at most 4
swim speeds, times `[Hands] SwimStrength` (held at 3, the settings menu's top, when the INI says more; 0, below or not
a number: no stroke). These numbers are the rival mod's playtested values; here they are a guess until the headset
(docs/guesses-overview.md).

### Hand speed

Each hand's velocity relative to the head: SteamVR's controller velocity less the head's velocity (differenced from the
head's pose), so walking about in the room and leaning swim nothing. A head jump faster than 4 m/s (a recenter) counts
as no motion.

### The catch

A hand holds the water when the player is swimming, the hand is tracked, its grip is closed (the same hold the holsters
read, `HandModeResult::rightHold/leftHold`: pull or click, GripToggle included) and it is not busy. Busy:

| Hand (role) | Busy when |
| --- | --- |
| weapon hand (right role) | a weapon, staff or spell is drawn; its grip is a holster's (`holster.rightClaimed` or at a place); a grab holds something with it |
| other hand (left role) | a torch is in it; a bow or a two-hander is drawn; its grip is a holster's; a grab holds something with it |

The roles are the game's roles, so a left-hander (roles swapped) is mirrored for free; the buzz goes to the physical
controller (`vr::HandDeviceForRole`).

A fist made to catch the water would raise the fists by the fist feature (a closed hand with no weapon drawn, read
from the fingers' curl or, on a Touch controller, the trigger). Since 2026-11-30 the fist of a swimming hand is
followed but readies and puts away nothing (`vr::StepWeaponHandFist`, below); the blanket drop of every ready click
for half a second after a catch (`SwimDropsReadyClick`) is gone - it also dropped a holster's draw by the other hand.
The grip is read through `HandModeResult::rightHold` / `leftHold`, so a hand-tracked hand's closed fist (its grip
value) catches the water the same way.

### The stroke

- The held hands' velocities are averaged: one stroke, `w`.
- A hand slower than 0.15 m/s is the tracking's wander, no stroke.
- The stroke counts only while it goes on away from where it started: the way the held hands have gone since the catch
  (`reach`) must not point against `w`. A hand held through its recovery pulls nothing. The reach starts again when the
  set of held hands changes.
- The pull is `-w`'s direction, `StrokeSpeed` long. The swimmer's glide velocity takes it:
  - along the glide or from rest: the glide's part along the pull is raised to the pull's speed, the sideways part fades
    in 0.25 s (the glide turns with the stroke);
  - already faster that way: nothing, a stroke never slows;
  - against the glide: only a clear push back replaces the glide with the pull. Clear is: the held hands' mean goes at
    least half as fast as they move apart or together (one hand alone is always clear). A breaststroke's sweep out is
    not a push back.
- The glide: the speed falls by e over 6 s when it is slow; the rate grows by one for every two swim speeds of
  speed (`SwimGlideRate`), so a fast glide ends sooner. Under 2 units a second it stops: the game has no momentum in
  water, so the swimmer hangs where they stop (the rival mod's note, not checked here).
- No stroke or glide outside the game's swimming state (`PlayerCharacterState() == 5`, `KickSwimming`): leaving the
  water clears the glide.

### Gates

On when `[Hands] SwimStrokes=1` (default on), Full VR with the hands running, the player in the world with no menu up, not
riding, no fly camera, and the game's own state "swimming".

### The other gestures in water (2026-11-30)

The hand mode is told the frame swims (`HandModeFrame::swimArms`: the setting, the hands live in the world with no
menu, the game's state 5 - `camera::hands::PlayerSwimsWithArms`). Then (`vr/SwimQuiet.h`, `swim_quiet_test`):

- A hand that can hold the water (nothing in it, its grip no holster's: `vr::SwimHandBusy` false) is a swimmer's: its
  swing detector idles (no punch, no power attack), its grip grabs nothing (no game grab key), and - the weapon hand -
  its fist is followed but readies and puts away nothing, so a hand still closed as the player climbs out raises no
  fists either.
- A hand with something in it keeps its gestures: a drawn sword still swings in water, a held thing stays held.
- The run by swung arms is off, at once on the frame the swim begins; out of the water the arms run again as before.
- The tablet's two-grip unroll is no try and says nothing (`TabletScrollFrame::swimming`); the left B still opens the
  tablet in water.
- The shield is not handed over to the weapon hand closing by it (`Handover.cpp`).
- Unchanged: the holsters. They act on a grip that closes at a place; a catch carried to the hip stays a catch
  (checked in `swim_quiet_test`). Drawing a weapon in water stays possible, and the drawn weapon's hand then swims no
  more (the busy rule). The grapple, the yield and the body-push fist were not seen firing off a stroke and are not
  gated.

No visible state changes on the frames the swim begins or ends: the fist's state is followed throughout (no fists come
up or go down then), the arm-swing run ends at once (the walk's pace goes back to the stick's), the swing detectors
are cleared (nothing is drawn by them), and the tablet and the shield only lose a begin they never had.

### The log (2026-11-30)

No line a frame (`vr/SwimLog.h`, `camera/hands/SwimLog.cpp`, `swim_log_test`). Each with a budget for the run (400
strokes, 60 refusals, 60 summaries):

    Swim: stroke 3 - both hands, 0.62 s (its pull counted 0.48 s), the hands up to 1.31 m/s, the pull asked up to 182
    units a second; the glide 40 before, 175 after; the player's move given 95 units by the arms, 3 by the game's own
    step, 96 applied (56 moves)
    Swim: the other hand's grip closed but holds no water - it holds a torch
    Swim: out of the water after 42.0 s - 12 stroke(s), 3 with both hands; the arms asked 30.1 m, the game's own step
    5.2 m (the stick, or the push that shows the game a swimmer), 31.0 m applied in 3780 moves; the feet 25.3 m from
    where the swim began

(The numbers above are an example of the format, not measured.) A stroke runs from the catch to the let go, or to a
hand joining or leaving it. "The player's move given" sums the steps `game::AddSwimStep` saw in the player's Move wrap
over the stroke: what the arms asked, what the game's own step was, what was applied after `CombineSwimStep`. A stroke
with "0 moves" means the wrap did not run; "applied" far under "by the arms" means the game took little of it.

## The settings

| Key | Default | Meaning |
| --- | --- | --- |
| `[Hands] SwimStrokes` | 1 | arm strokes move the swimmer |
| `[Hands] SwimStrength` | 1 | the stroke's strength, 0.5 to 3 in the menu; the INI past 3 is held at 3 |

Row "Swim with your arms" and "Stroke strength" on the Moving page of the settings menu. Not asked on the start guide
(a default-on switch with no surprise; the guide's revision is raised by hand with every beta, `ui/GuideRevision.h`).

## What was not built, and what only the headset answers

- The picture: the game's own render; no under-water changes, no body in the water.
- The engine's breath, drowning and Water Breathing are untouched.
- Whether the stroke feels like swimming, whether 3 swim speeds at 1 m/s is too fast or slow, the glide time, fatigue in
  the arms, whether the grip-close detection catches reliably at the speed of a stroke, and whether `GripToggle` players
  find a toggled catch odd (one grip catches, the next lets go).
- Open: whether a vertical stroke moves the swimmer up and down (below). Not decided by reading; the harness's dive
  marks answer it. Read again 2026-11-30 (`0x65af30.c`): the step's z reaches the controller's input unchanged and the
  controller's own step is its vtable slot `+0x80`; which function that is needs the vtable's data, which the
  decompiled files do not hold - still open.
- Open: whether the game tilts the arms' step by the player's pitch, so a crawl with the head down also dives (below).

## Read in the EXE (2026-11-27, Windows session; OBNG `re/export/rea-all/functions/`)

### Athletics: settled, no code needed

- Read, `0x00671620` (the player's control handler): with the movement flags (the process's vtable `+0x2C0`) holding swim
  `0x800` (`0x005E0530`) and any direction `0xF` (`0x005E05B0`), not on a horse, a timer at `+0x5A0` grows by the frame
  time; past 1 second it calls the skill use (`vtable +0x39C`) with `(0x0D, 1, 0)`: Athletics, its use 1 (the swim
  use; use 0 is the run, a few lines above under `0x200`), and starts again. The same `+0x39C` call with `0x1A`
  (Acrobatics) is the landing's in `Actor::Move` 0x005EFAE0, which is how the slot was told apart.
- Derived: the nudge's direction keys (`vr::AnalogStickKeys`, then `game::ApplyHandControls`) are the keys the analog
  walk already walks with (measured in analog-walk.txt), so they set the direction flags and Athletics counts its swim
  use as for a vanilla swimmer. Not measured: the harness can read the skill's use only from the stats, it does not.
- So no own skill-use call: it would count twice whenever the stick swims too.

### The step's height: read up to the character controller, open after it

- Read, `Actor::Move` 0x005EFAE0 calls the controller's move `0x0065AF30` with the step as given. There the step is
  turned into the world and back by `0x0070FDD0`, a rotation about z alone (cos, sin, 0 / -sin, cos, 0 / 0, 0, 1): the
  step's z goes into the controller's input (`fStack_9c..94`) unchanged, in both branches (with and without the
  controller's flag bit 11). The actor's three angles (`+0x20..+0x28`, pitch among them) go in beside it.
- Not read: what the controller's swimming state (vtable `+0x80` of the controller, the Havok side) does with the input's
  z and with the pitch. Vanilla's swimmer dives where it looks while moving forward, so the pitch is used somewhere past
  this point; whether the input's z is kept, dropped or overruled by buoyancy is not known.
- What follows for the code: `AddSwimStep` hands the stroke's z to Move as it is. If the harness shows the dive marks'
  feet z not falling, the vertical part has to go another way (for instance as a pitch while the arms swim); if a level
  crawl with the head pitched down falls, the arms' step needs the pitch taken out first. Neither is built.

## What the Linux harness must check

`python3 tools/hand-script-run.py tools/hand-scripts/swim-arms.txt --headless --no-steamvr --parallel --plugin build-linux-clangcl/OBVR.dll`

The runner asserts: the "Swim: the player swims" and "Swim: a hand holds the water" lines, `still water_a water_b 40`,
`still open_a open_b 40`, `moved crawl_a crawl_b 150`, `moved breast_a breast_b 100`, `moved stick_a stick_b 150`, and
no "HandScript: WARNING". Read by hand from the "Swim: at the mark" lines (the controller's state, the swimmer's speed,
the units carried by the arms, the feet):

- `placed` .. `water_a`: the state 5 (swimming); if the player stands on the lake's floor or the shore, the coordinates
  (5400, 64600, z 300 after `cow Tamriel 1 15`) are wrong and the scenario proves nothing.
- `crawl_b` and `breast_b`: the feet moved forward (the heading's way) and z about level.
- `dive_a` .. `dive_b`: the feet's z. Falling: the step's z works. Level: the vertical stroke needs another way (above).
- `stick_a` .. `stick_b`: the stick swims as before ("AnalogWalk: at the mark" lines too).
- The old build (origin/main) for the before run: the crawl and the breaststroke leave the player where they were.

## Code

- `src/vr/SwimStroke.h`: the pure stroke logic (tests/SwimStrokeTest.cpp, `swim_stroke_test`).
- `src/game/SwimStep.{h,cpp}`: the velocity asked of the player's Move, added in the wrap (`RoomFollow.cpp`).
- `src/camera/hands/Swim.{h,cpp}`: the thin caller from the analog walk's step (`Locomotion.cpp`).
- `src/vr/SwimQuiet.h`, `src/vr/WeaponHandFist.h`: what a swimming hand keeps quiet (`swim_quiet_test`, which runs
  them through `vr::HandMode::Update`); `src/vr/HandModeFrame.h` holds the hand mode's frame (moved out of
  `HandMode.h` to keep it in its size).
- `src/vr/SwimLog.h`, `src/camera/hands/SwimLog.{h,cpp}`: the stroke's, the refusal's and the summary's lines
  (`swim_log_test`).

## What the next headset run should show

In `OBVR.log`, per swim: one "Swim: stroke" line per stroke and the "out of the water" summary. Read from them:

- whether the strokes move the player at all: "applied" and "the feet ... from where the swim began" against the
  stick's share ("the game's own step");
- how fast: the pull asked against the glide after;
- whether a closed grip failed to catch: the "holds no water" lines and their reason;
- that none of these appear while swimming any more: "Handover: ... the sides switch", "Tablet: both grips closed",
  "Arm swing: running", "Hands: grab - ... reaching", "Hands: a light swing" with empty hands.

What only Nadi can say: what felt wrong in the first place (he gave no detail), and whether the speed, the glide and
the catch by the grip feel like swimming.
- Harness: `tools/hand-scripts/swim-arms.txt`.
