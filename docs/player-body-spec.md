# The player's body in VR

## What exists

- `game/PlayerBody` shows the third-person skeleton in first person,
  Enhanced Camera's way (docs/vr-modding/ecosystem-and-prior-art.md,
  "Enhanced Camera 1.4b"): the skeleton (`Bip01`) moved each frame so
  `Bip01 Head` stands under the headset, the head collapsed for the draw.
- `[Body] Visible` is on by default since the body IK (2026-10-11). It was
  off after the first two headset runs of 2026-09-07, which had the view
  lurch with every look; that cause was found elsewhere the same day
  (`BlockVerticalLook=0` under `AimAtSource` doubling the pitch, fixed in
  `2b5ec02`; docs/vr-modding/open-questions-and-known-issues.md). The body
  has not been in a headset since - the IK below is its first headset run.

## Built 2026-10-11: the body IK

The tester: "mach als nächstes das ik vom body. es gibt bereits eine stting
für was ähnliches. das als grundlage verwendn" - the setting is `[Body]
Visible`, the body under the headset. The note of 2026-10-09 ("dann notiere
IK für den player body") asked for the picture VRIK gives Skyrim VR: the
arms reaching the controllers, the torso turned towards the headset, the
legs under it. All three are built, each on its own switch
(`[Body] IK`, `IKArms`, `IKTorso`, `IKLegs`; settings rows "Follows you
(IK)", "Arms reach your hands", "Turns with your head", "Knees bend when
you crouch"). The decisions are pure (`game/BodyIkLogic.h`,
`body_ik_test`), the engine side is `game/BodyIk.cpp`.

### The skeleton, measured

Debug.BodyTreeProbe (harness `body-probe.txt`) logs the third-person tree
and each bone's local transform ("Body bones:"). Every Bip01 bone runs
along its own +x: the clavicle 8.48 units to the upper arm, the upper arm
21.85 to the forearm, the forearm 14.78 to the hand, the thigh 33.67 to the
calf, the calf 27.33 to the foot. The forearm's local rotation under the
upper arm, and the calf's under the thigh, are pure turns about z (the idle
pose: -32.5 and -18 degrees for the forearms): the elbow and the knee are
hinges about the upper bone's z, folding towards its -y. The clavicles hang
from `Bip01 Neck`; the twist bones (`UpperArmTwist` 12.44 along the upper
arm, `ForearmTwist` at the forearm's origin) are children of their bone.
The body's hands carry "Weapon" (right) and "Torch" (left); a shield hangs
on `Bip01 L ForearmTwist`; the hands' model is the node "Hand  (<form>)".

### The arms

- **The target** is the first-person hand bone as the pins left it (at the
  controller, after the contact step, the two-hand grip and the bow) - so
  everything that places a hand places the body's arm too.
- **Two bones** (`SolveLimb`): the elbow on the circle the upper arm and
  forearm allow, the forearm's local rotation a turn about z alone (the
  rig's hinge, checked against the probe's -32.5 degrees in the test). A
  hand further than the arm reaches grows both bones up to `ArmStretch`
  (1.15: the body's shoulder-to-wrist is 36.6 units, 52 cm, a grown man's
  about 55-60); past that the arm points straight at it and ends short.
- **The clavicle** turns towards a far or high hand (`TurnClavicle`), at
  most 40 degrees: from two thirds of the reach to half the angle at full
  reach, up to 0.6 with the hand four fifths of an arm above the shoulder.
- **The elbow** (`ElbowPole`): nothing tracks it, so it is guessed from the
  body's habit (down, out, back) and from the hand (the forearm running on
  behind the wrist along the hand's axis), averaged across the
  shoulder-wrist line; VRIK and Parger et al. (VRST 2018, "Human Upper-Body
  Inverse Kinematics for Increased Embodiment in Consumer-Grade VR") guess
  it from the same two things - the numbers are this code's own. And never
  in the torso (`ElbowClearOfTorso`): an elbow inside the torso's box
  (between its back and a little in front of the shoulders' plane, inwards
  of a shoulder, between the pelvis and the shoulder caps) is moved round
  the circle to the nearest place outside. Found by the harness: a right
  hand reaching across to the left shoulder put the upper arm through the
  neck; a swivel clamp after Parger et al. was tried first and took a
  natural elbow-back for one inwards.
- **The twists** take half the change of roll: the upper arm's twist bone
  half its roll, the forearm's half the hand's (pronation), so the skin
  does not wring at one end.
- **The wrist seam**: the first-person arm is laid onto the body's - its
  clavicle, upper arm, forearm and their twists at the body's own world
  poses, the hand at its pin. The bare hand's mesh is skinned to the forearm
  and its twist as well (BonePin.h), its wrist edge the body's "Arms" edge
  (ArmStump.h), so with the same bones at the same places the cuff meets
  the body's sleeve or skin; read back in the harness, the two arms agree
  within 0.01 units and 1.3 degrees.
- **What is hidden** while an arm follows: the body's hand model, what
  hangs on its hand bones (weapon, torch, bow) and on its forearm twists
  (the shield) - the first-person hands and what they hold are the ones
  seen. The bare wrist's taper, the forearm stump, the glove elbows and the
  flat wrist lid are off: the arm is there. (The lid seals the hand's
  opening with the depth test off and was drawn over the arm, a dark
  octagon on each wrist in the first harness run.)
- **The shield** is carried with the hand (`CarriedLocal`): it is held by
  its grip, and the contact step reads its disc in the hand's frame
  (HandContactLogic.h). Carried by the IK's forearm instead it left the
  hand as the elbow moved and the shield-wall harness never held it at the
  floor; locking the wrist (the forearm staying where the pins put it, the
  upper arm coming to it) was tried and left the forearm 19-46 degrees off
  the body's arm. The cost: the shield sits 9-19 units off where the IK's
  forearm would carry it, on its straps rather than on the arm - seen in
  the harness's eye dumps as natural for a buckler held out.
- **Left-handed play** (the hands on each other's controllers) keeps the
  body's own arms for now: the body's right arm would reach across the
  chest to the right hand's bone on the left controller.

### The torso

- **The yaw** follows the head (`StepTorsoYaw`, kept in the headset's
  tracking space so a snap turn or the walk direction turning the player
  leaves it): the head may turn `TorsoFollowDegrees` (40) either way
  before it drags the torso along, and a held turn brings it round over
  about `TorsoFollowSeconds` (1.0). A jump no head makes (a recenter) starts
  it afresh. The body is turned about the vertical at the skeleton's top
  (`Bip01`), and the eyes are then put in front of the head bone the way
  the HEAD faces (`BodyRootInput::eyesFollowHeadYaw`), not the body.
- **The chest's own twist** is taken out: the animation turns the shoulders
  (an idle's 8 degrees, an attack's swing), so the line between the
  shoulder joints is turned back to the torso's yaw over the three spine
  bones, at most 75 degrees.
- **The eyes** are `EyeForward` 5.6 units (8 cm) in front of the head bone,
  the Oculus SDK neck model's 0.0805 m ("an average of the male and female
  averages from ANSUR-88", rifty-business.blogspot.com, 2014-08-04, the
  SDK's `OVR_DEFAULT_NECK_TO_EYE_HORIZONTAL`). Enhanced Camera's 14 was made
  for a monitor camera and put the shoulders 12 cm behind the player's.

### The legs

The body is let down to put its eyes at the headset; crouching, that is
more than the legs' own height and the feet went into the floor. The feet
are lifted back by what it was let down, less 3 units (calibration, not a
crouch: `FeetLiftUnits`), each leg solved as two bones with the knee
forward and a little out (`KneePole`), the foot keeping its angle.

### The booking

Every bone written is booked with what it held before (the animation's
pose) and what was written. At the start of the next frame a bone that
still holds the write - the engine left it - is put back first, so nothing
is computed from last frame's answer, and a body given back to the engine
(third person, a menu, the switch off) is given back as the animation had
it. Measured: of the 16 body bones and 12 first-person arm bones written,
the engine rewrote all of them every frame ("0 still held the writes").

### Logged

"Body IK: the third-person skeleton - 27 of 27 bones found", "the right
arm follows its hand - ...", "the body turns with the head - ...", "the body
let down n units ... the feet lifted back ...", "the body's "Weapon" (on
"Bip01 R Hand") hidden ..."; at a hand script's mark one line for the body
(its yaw off the head, the chest's twist taken out, let down, the feet's
lift, nodes hidden) and one per arm (shoulder, elbow, hand, the hand's axis
and where the elbow was sent, the clavicle, the rolls, how far the
first-person arm ended from the body's, what was carried); "Body: n frames
shown since the last mark - x ms a frame". "Camera: at the mark - the eyes
at ... look along ..." gives the camera's own pitch, for reading the
pictures.

### Tests and harness

- `body_ik_test`: the limb reached, too far (grown, short), too near, with
  nothing to go by, on the measured rig; the elbow for a sword held out, a
  raised hand, across the chest (the harness's own numbers), hanging; the
  torso keep-out and the elbow moved round; the clavicle's share and turn;
  the twist split; the torso after the head (dragged, held, a glance, a
  jump, no lag, no time, across the half turn, no number); the chest's yaw
  and its correction; the knees' lift; the arm's gate; the shield carried.
  `body_placement_test`: the eyes along the head's yaw.
- Harness: `body-probe.txt` (the tree), `body-ik.txt` (hands in front,
  raised, across, 1.2 m out to the side, a 45 cm crouch, a 70 degree turn),
  `body-ik-shield.txt` (a shield held, raised, close, lowered onto the
  floor and pressed on), `head-pitch-probe.txt` (the game window against
  the camera) - results in docs/hand-script-harness.md.

## Round 2 (2026-10-12): the view down the body, the body steady

The tester's first headset run of the IK: "wenn ich runter schaue sehe ich
in die körpermitte hinein statt am körper herunter. view muss wohl weiter
nach vorne um am körper herab zu sehen statt von oben durch die wirbelsäule
zu gucken. außerdem ruckelt und zuckelt der körper und alles auf einmal.
keine flüssige erfahrung!" - and, a little later, "die ellenbogen wechseln
zu schnell beim drehen des handgelenks. die arme wirken auch noch irgendwie
alien haft." The asked-for references, the Max Payne 2 VR mod (evilSheep;
betotron's: "Max's body follows with a delay") and the Titanfall 2 VR mod
(CircuitLord, "Fullbody IK"), publish no source and no write-up of their IK
(their repositories and pages read 2026-10-12), so nothing could be taken
from them; the one open arm IK of that kind, VRArmIK (dabeschte, MIT, the
Unity code of Parger's thesis), was read for how it treats the hand's
rotation: as a small correction to a position-based elbow, eased over
0.08 s (`rotateElbowWithHandDelay`), with a note that its forward term
makes "horrible jumps" at other weights.

### What was wrong, measured

`Debug.BodyTrace` (new: one "Body trace:" line a frame, read by
`tools/body-trace.ps1` as frame-to-frame differences between a hand
script's marks; harness `body-ik-smooth.txt`) on the build of 835f15a:

- **The body moved with the animation.** The body is stood so the head
  bone's eyes land on the headset, and the head bone's offset from the
  root was taken as the animation left it each frame - so every pose moved
  the whole body under the still headset: the walk bobbed it 3.2 units a
  step and leaned it 6 back as it began; the sneak (a crouch in the room
  asks for it) dropped the animation's head 40 units in one frame, and the
  body jumped 44 units with it. A real walk bobs the eyes with the body; a
  headset does not bob, so the body may not either.
- **The view into the chest.** The eyes were put in front of the head bone
  along the head's YAW alone; a look down took the headset down and
  forward and the body followed it, so the camera looked into the chest
  from above instead of down the front of a body that stays put.
- **The elbow flipped.** The hand's hint for the elbow (the forearm
  straight behind the wrist along the knuckles) was made unit even when
  the knuckles pointed nearly along the arm - a sliver across the line, and
  a small turn of the wrist swung the sliver through zero: the elbow to the
  other side. The torso keep-out searched in whole steps of 10 degrees,
  alternating sides: an elbow at the chest popped between steps.
- **The elbow at arm's length twitched.** The cosine rule's slope runs to
  infinity at the straight arm (68 degrees of elbow a unit in the last
  tenth of a percent, 16 at 2 % short): the head's own sway under the
  shoulder and the controller's tremor moved the elbow by degrees.
- With the inputs standing still the body did not move from one frame to
  the next (0.01 units, 0.01 degrees), and every bone write survived the
  draw ("held 16/16 fp 12/12"): the engine does not rewrite the skeleton
  between the write and the draw. So the stutter was not a race.

### What was built

- **The neck's pivot** (`BodyRootInput::eyesFollowHead`, `headRot`): the
  eyes are put in front of the head bone the way the HEAD faces, pitch and
  roll included - the headset's whole rotation. A look down swings the eyes
  down and forward about the head bone and the body stays where it is; the
  camera orbits the neck, as a head nods on its neck. The head bone is the
  pivot: it sits at the skull's base, 8 cm behind and 8.5 cm below the eyes,
  where the Oculus neck model puts the pivot (8.05 cm, 7.5 cm).
- **The trunk held steady** (`StepTrunk`, BodyIkLogic.h "The trunk"): the
  chain from the root to the head - `Bip01 NonAccum`, the pelvis, the three
  spine bones, the neck, `Neck1`, the head - is held at one pose instead of
  the animation's: the standing idle's, taken once the player has stood
  idle for half a second (not sneaking, no action, no step asked of the
  legs - `PlayerStandsIdle`; and the head's offset reads as a standing one,
  `HeadOffsetStands`), once per skeleton. From then on no animation moves
  the body under the headset. The legs keep the animation; each foot is
  solved back to where the animation put it on the ground
  (`FootSolveShare`: sunk by more than 3 units, floating by more than a
  tenth, or off sideways by more than a quarter, all the way a little
  further on) - a body let down for a crouch bends its
  knees, a trunk held higher than the walk's lowered pelvis straightens
  them. Under "Turns with your head" (IKTorso), which already owns the
  trunk's yaw.
- **The elbow**: the hand's hint weighs what it has across the arm's line
  (in forearm lengths) instead of being made unit - a hand pointing along
  the arm says nothing about the elbow, and the body's habit (down, a
  little out and back) decides; the pole is eased from last frame's over
  50 ms (`EasedDirection`, `EaseShare`, after VRArmIK's 80 ms); the torso
  keep-out keeps the elbow 2 units clear of the box, finds the crossing to
  a sixty-fourth of a step, and keeps the way round it went last frame
  while the other is not 30 degrees shorter (`ElbowClear`,
  `kElbowSideHoldRadians`). The two rolls (the upper arm's, the hand's
  against the forearm) are continued the short way from last frame's
  (`UnwrapAngle`, `HalfOfRoll`), so a roll past a half turn no longer flips
  a twist bone round by 150 degrees.
- **The reach softened** (`SoftReach`, `kLimbSoftShare` 0.08): from 92 % of
  the arm's length the distance solved with saturates towards the length,
  the bones grown to land the hand (the zone's own 3 % allowed whatever
  ArmStretch says), so the elbow's slope never exceeds 8 degrees a unit
  and at the full length the elbow keeps 28 degrees of bend. The legs are
  solved exactly (their targets are the animation's own feet).
- Log: "Body IK: the trunk's pose taken from the standing idle after n s -
  the head x y z from the root"; the mark line says "the trunk held at the
  standing pose" or "the animation's"; `Debug.BodyTrace=N` writes the trace.
- The harness's synthetic head now nods and turns about a neck 8 cm behind
  and 7.5 cm below its eyes (`ScriptHeadPosition`, the same Oculus numbers),
  as a real headset moves, its hands placed from the level eyes; before, a
  head pitched in place and the body under it rose with the eye offset.

### Measured after (`body-ik-smooth.txt`, 2026-10-12, four runs)

Frame to frame, the body against the headset: with the hands held still
0.014 units (as before), walking 0.017 (was 0.30 - the bob), the walk's
first steps 0.017 (was 1.45 - the lean), the frame the sneak animation
began 0.03 (was 44); the trunk held at every frame after the first half
second; the feet solved down 3.4-4.1 units while walking (the trunk held
above the walk's lowered pelvis) and up 22-31 for the crouch; the elbow's
direction within 0.3 degrees a frame with a hand slid an inch at a time
across the chest, and never "moved out of the torso" in a step. The eye
dumps show the arms hanging, reaching and crossed, the body looked down at
from in front of its chest. `body-ik.txt` and `body-ik-shield.txt` PASS
again (the wrist 0.00 off its hand, the shield carried, the far hand short
by 20.6 grown x1.15, the turn -35.7 then -1.8).

### Found on the way, not built

- **The game's sneak lowers the view 30 cm on top of the headset's own
  crouch** (the harness trace: the camera 21.7 units lower and 12.7
  further back the frame the sneak began, after the 31.5 the crouch had
  taken it down): the engine's first-person camera sits lower while
  sneaking, and OBVR adds the headset's room offset to it. A crouch in the
  room that asks for the sneak (controls-spec 4.27) therefore drops the
  view twice, in one frame. The fix would hold the engine's camera at its
  standing height above the feet while Full VR sneaks (the headset already
  measures the crouch), as a setting - whether a stick-toggled sneak
  should still lower the view is the tester's call.
- **The camera moves with the pitch on its own** (the trace, runs 3 and 4):
  with the headset's own motion taken out (the script's head pitched in
  place, run 3) the camera stood 2.5 units higher at 60 degrees down than
  level, and in run 4 that share arrived one frame after the headset's
  (0.4 units at a 10 degree step). The engine's first-person camera, or
  OBVR's own arc corrections - not read. The body follows the camera, as
  it must (the camera is what is seen), so it rises those 2.5 units with
  a look down - a slow slide, not a jerk; the view itself shifts against
  the world by the same. A camera item, for Full VR: the headset's motion
  is the truth, the engine's share should be taken out.

### Open

- Not seen in a headset since round 2.
- The trunk's pose is the unarmed idle's, taken once: a save loaded while
  sneaking or fighting keeps the animation's trunk until the player has
  stood idle for half a second ("the animation's" at the mark).
- Leaning forward bends no spine: the body still slides under the head.
- Robes that carry the hands in the upper body (the Black Hand Robe, the
  Shrouded Armor: slots upper body, lower body, hands, feet in one mesh)
  showed the body's hands inside the first-person ones with other fingers
  (a Quest 3 tester, 2026-10-17: "A lot of fingers in some suits"). Fixed
  2026-10-18: their hand geometry is a NiTriShape named plainly "Hand"
  under the node "UpperBody  (<form>)", no "Hand  (<form>)" node, and the
  hides passed it by; BodyNodeHiddenOnArm (BodyIkLogic.h) hides a "Hand"
  under any slot model's node. Harness robe-hands.txt; headset open.
- Rings: a ring hangs by its Prn on "Bip01 R Finger1", on the body's
  skeleton as a node "RightRing  (<form>)" under the finger bone, and the
  body's fingers are never posed, so the body's ring stood straight on the
  body's finger while the first-person finger curled (a Quest 3 tester,
  beta 5, 2026-10-21: "rings behave as if they were extra fingers"). Fixed
  2026-10-21: BodyNodeHiddenOnArm hides whatever hangs on a finger bone that
  is not a bone itself. Harness ring-fingers.txt PASS; headset open.
- Left-handed play keeps the body's own arms.
- Menus, dialogue and third person leave the body to the engine (the body
  goes in a menu that keeps the hands).
- Swimming lays the animation's body flat; the held trunk stands upright
  in it.

## Round 3 (2026-10-12): the open collar, the wrist

The tester, after round 2: "IK: nach unten schauen: ich sehe immernoch in
den körper rein. arme wirken super, nur wenn ich die hände voll drehe
sodass die senkrecht nach aussen schauen (also linke hand daumen runter
handfläche nach links, rechts vice versa) dann verkleinert sich das
handgelenk zu sehr. ruckeln nun weg!"

### Looking down: the open collar

- **What was seen.** Round 2's own eye dump at 65 degrees down
  (`body-ik-smooth`, 2026-10-12) shows it: at the bottom of the picture the
  collar of the body as an open ring, and its inside. The head bone is
  collapsed for the draw (Enhanced Camera's way, `PlayerBody.cpp`), the
  head's mesh with it, and the neck went with the head - so nothing closes
  the body at the neck. The Bip01 chain measured in the body probe: the head
  bone 6.3 units above the neck bone, the clavicles at the neck bone's
  height. A real chin hides that place; nothing here does.
- **Built.** The body steps back under a bowed head, along the way the face
  looks (`BodyLookDownShift`, BodyPlacement.h; `kLookDownBackUnits` 20):
  nothing above 20 degrees down, then the square of the way from 20 to 90
  degrees times 20 units - 8.3 units at 65 degrees, 17.2 at 85, 20 straight
  down. The way back is the headset's up axis's level part, so it is
  defined looking straight down, where the forward's level part runs out.
  Always on, no setting: it was `[Body] LookDownBack` for a day, and the
  tester took it out ("kann als einstellung weg. muss nämlich immer an
  sein"). Logged once "Body: stepped back n units under a head bowed d
  degrees - the open collar out of view".
- **Measured** (eye dumps, `body-look-wrist` and a one-off sweep with the
  then-setting at 16): 8 units hid the ring at 65 degrees but not at 85; 16
  hid it at 85, and at 65 put the whole torso out of view - so the shift
  grows with the look, not linearly. With the curve: at 45 degrees the floor
  and the hands; at 65 the feet, the legs and the belt below; at 85 the
  belly, the belt and the legs from above; no ring at any of them.
- **The cost.** The shoulders are that far behind the headset looking
  down, so the arms reach forward to the hands - unseen in the dumps, to
  feel in the headset.

### The wrist turned: the roll spread

- **What was wrong.** The hand's roll on the forearm (the controller's hand
  against the solved forearm, less the animation's own) went half to the
  forearm's twist bone, held to 75 degrees, the whole to the hand, none to
  the forearm. Read from the game's meshes (pyffi on
  `meshes\characters\_male\upperbody.nif` "Arms" and `hand.nif`, the right
  arm in its bind pose): the twist bone sits at the elbow and weights the
  forearm's skin as a gradient up to the wrist (0.07 by the elbow, 0.74 near
  the wrist); the wrist's ring is blended forearm 0.17, twist 0.41, hand
  0.41. At a roll of 180 degrees that ring, its weights turned 0, 90 and 180
  degrees, kept 0.48 of its width (linear blend skinning), and past 150 the
  twist bone stood while the hand went on.
- **Built** (`ForearmRollsFor`, BodyIkLogic.h): the roll spread evenly - the
  forearm bone a third, its twist bone two thirds, the hand the whole, up to
  270 degrees either way (the memory held a little past it,
  `HoldForeRollMemory`). At 180 degrees the elbow keeps 0.87 of its width,
  the forearm 0.87, the wrist's ring 0.74 (derived from the weights).
- **Measured** (`body-look-wrist`, the controllers turned 30 degrees a tenth
  of a second to 180 and on to 210): the roll followed the whole way, no
  flip (the right hand 61.5 -> -190.7 -> -205.9, the left -102.8 -> -173.9
  -> -160.2); the eye dumps show both wrists full, the forearms as they
  should be.
- **Tried and left out: the elbow swung with the roll.** VRArmIK
  (github.com/dabeschte/VRArmIK, MIT, `rotateElbowWithHandRight`) turns the
  elbow about the shoulder-wrist line by the roll past an offset. Built the
  same way first (the roll past 60 degrees, three quarters of it, at most
  90), it failed in the harness twice: the roll at rest is not 0 - the
  right hand 61-82 degrees, the left -103 to -113, the controllers held
  pointing ahead - so the left elbow swung 36 degrees with the hands at
  rest; and a hand turned half round in one step swung both elbows across
  the chest, since which way round a half turn went is not known from one
  frame. Kept for later, with the rest roll taken out first.

### Open bug (the tester, 2026-10-14): the wrists at the game's start

"die sind auch verdreht und verkleinert beim speilstart. erst nach paar
sekunden sehen die normal aus" - next to the open wrist shrink when the
controllers turn outward (Task #110). The harness did not see it:
`body-wrist-start.txt`, the hands held still at the chest from the start,
gave the same rolls from the first mark on (the right hand 67.6 to 68.1
degrees on its forearm, the left -107.2 to -107.5, the first-person arm 0.00
units off) - but its hands are the script's from the first frame, and the
tester's are the controllers'. The tester's own log of that afternoon shows
the first world frames in third person ("the player was in third person -
put back into first") and the hand bones measured thousands of units off the
grip in the first frame. Not decided from that. Since 2026-10-14 the IK logs
both arms every 0.25 s for the first 8 s after a load ("Body IK: 1.25 s after
the load - ..."; the session's start and the next three times the body is
taken up, `StepStartTrace`, body_ik_test): the hand's roll on its forearm,
the forearm's and the twist bone's, and how far the first-person arm sits
off - a start of the tester's shows what changes in those seconds.

The tester's first start with the trace (2026-10-14, 20:13): the first-person
arm lay on the body's within 0.00 units and 1.3 degrees at every step; the
rolls on the forearms swung with the controllers - the right hand 49, 12, 36,
0, 64, -4, -96, -15, 46, 40 degrees over the first 3.3 s and 55 to 5 over the
rest, the left -11 to -92 and back - large jumps within a quarter second, as
of controllers just picked up. Nothing in the numbers names a shrink; the roll
spread (ForearmRollsFor) narrows the wrist's ring only towards a half turn.
His second start (20:17) the same: the arm within 0.7 degrees throughout, the
right hand's roll -72, -68, -48, 23, 62, -35, -90, -14, 31 over the first
2.1 s. What the tester saw and for how long, with the hands held still, is
still to be matched against these lines.

### The view measured: Debug.BodyView

The tester asked whether the harness measures the view down the body, not
into it (2026-10-12). Until then it did not: "Body: stepped back" said the
step back ran, and whether the collar showed was read off the eye dumps by
eye. Now `Debug.BodyView` (`game/BodyView.h`, `BodyViewLogic.h`) casts each
eye's rays at the body at every mark of a hand script - the body's shapes
skinned on the CPU as the draw skins them, the camera's frustum and near
plane - and says how much of each view is the trunk from outside and how
much its inside, with a picture of the rays (docs/hand-script-harness.md,
"What the pictures cannot show"). `body-look-wrist` expects "down the body"
at 65 and 85 degrees and rejects "into the body" at every mark;
`body-look-into` is its control, the eyes put inside the chest
(`EyeForward=20`, `EyeUp=-17`), where the check has to say "into the body".

- **Checked against the game** (2026-10-12, the headset's display off, so
  the monitor's view was the camera's and no step back ran): the rays'
  outline of the body at 85 degrees down matched the game window's shot,
  and that view came out "into the body" on 3.1 % of it - UpperBody 2.6 %,
  the collapsed face 0.4 % - the collar round 2 showed; at 65 degrees the
  inside began 5.4 degrees below the view's bottom edge.
- **The body read** (the harness's character, a body replacer's meshes:
  UpperBody:0 463 vertices, UpperBody:1 with a NiStencilProperty, Arms,
  LowerBody:0 and :1, Hand, Foot, FaceGenFace, FaceGenHair): nine shapes,
  every vertex's weights adding up to one, every shape wound outward by its
  normals (FaceGenHair 1292 of 1302 triangles, UpperBody:1 715 of 718, the
  rest all), 10 570 triangles, about 4 ms a mark.

### The chest in view (the tester, 2026-10-12 evening - built the same evening, headset open)

In the headset the tester confirmed the look down: "ja schaue nicht mehr in
den körper hinein! das ist schonmal gut" - and asked for more: "hatte mir
aber irgendwie erhofft auch die brust des player chars schauen zuu können
und nicht nur auf den unterkörper wenn ich nach unten schaue. ist das
möglich?" The first answer was a cap over the collar ring, and he asked for
it ("ja bau die kappe"). Measured before building, the cap turned out to be
useless; what is built instead is below.

**What is actually seen, measured** (`upperbody.nif` and `skeleton.nif` read
with pyffi, the view check of BodyView, the harness's dumps of the day):

- The eyes under a bowed head are not above the collar - they are on the
  chest. The head bone stands 2.5 units above the collar ring's centre; the
  eyes sit 5.6 units in front of it and 6 above (`EyeForward`, `EyeUp`)
  and swing with the head. Bowed 65 degrees they are 7.8 units in front of
  the head bone and 2.5 below it - at the ring's own height, 4 units in
  front of the neck; bowed 85 they are 6.5 in front and 5 below, where the
  chest's front is 6.6 (the chest's front runs from 4.9 units before the
  head bone 5 below it to 10.5 at the pectorals 17 below, and 9-10 on down
  to the belly). So the eyes stand on the skin, and below them the chest
  bulges 3-4 units further forward than the eyes.
- The camera's near plane is 10 units (14 cm): nothing nearer the eyes is
  drawn. The chest's wall right under the eyes is nearer, so it is cut
  away, and through the cut the inside shows - the floor through a
  one-sided body, a shirt's inside where a shirt is two-sided (the harness
  character's UpperBody:1 carries a NiStencilProperty). That is the "ring"
  the dumps of round 3 showed: BodyView, run without the headset, found the
  trunk's inside on 3.1 % of the view at 85 degrees, in the middle of the
  body's green, exactly where the cut wall is.
- The collar ring itself is behind and above the eyes at every bow (at 85
  degrees 6.5 units behind, 2.6 above) and never in view. A cap over it
  would never be seen; the step back of round 3 did not hide a ring but the
  cut.

**Built: a nearer near plane, and the step back scaled to it.**

- `[Body] NearPlane` (default 4 units, 0 for the game's own) is written into
  the game's camera every frame beside the field of view
  (`game::SetFrustumNear`, game_camera_test; CameraHook.cpp, the frustum
  block). The log says "Camera: the near plane is 4.0 units (the game's own
  10.0 ...)" the first frames and whenever it changes. With it the chest's
  wall is cut only within 4 units of the eyes.
- The step back follows the near plane: twice it at most, looking straight
  down (`LookDownBackUnitsFor`, body_placement_test) - 20 at the game's 10,
  as measured in round 3; 8 at 4, so 6.9 at 85 degrees and 3.3 at 65. Worked
  through on the measured profile with the headset's 44 degrees under the
  look: at 85 degrees the cut wall lies below the view's bottom edge from 5
  units of step back on, and the chest is in view from 9.5 units below the
  head bone - the collarbones - instead of from 22 (the belly) as with the
  20; at 65 degrees from 8.5 units below instead of 15. The "Body: stepped
  back" line names the near plane it was computed for.
- The cost, stated in the INI: depth precision far away. A 24-bit depth
  buffer tells surfaces apart by about z^2/(n * 2^24) units at depth z: at
  10 the game's own, at 4 the far surfaces fight about 2.5 times sooner (6
  units apart at 300 m instead of 2.4). Whether that shows on the distant
  land is the headset's to say; NearPlane=0 puts everything back as it was,
  the 20 units of step back included.
- Not changed: the eye offsets (bowed, `EyeUp` runs the way the face looks
  and acts as a step back, `EyeForward` raises the body towards the eyes),
  the neck pivot. Not built: the cap (useless, above), the hand's stencil
  lid for the trunk (four openings; a ray in through the neck and out
  through the waist crosses no wall).

**Seen in the headset** the same evening (2026-10-12, the build of
fd9ec72): "jo nun geht IK wie erwartet! GJ" - the look down as expected,
the chest in view. Not said: whether the distant land flickers for the
nearer plane; not run in the harness (the tester was playing).
body-look-wrist runs with the default near plane now and its view check
has to say "down the body" at 65 and 85 degrees still - with more of the
chest in the green. A crouch with the head bowed not tried.

### Open

- The chest in view: built with the near plane at 4 (above) and confirmed
  in the headset ("geht IK wie erwartet"); whether the distant land
  flickers for the nearer plane is not reported on yet.
- Why the rest roll differs between the arms (61-82 against -103 to -113,
  not mirrored): the hands' grip on the controllers, or the solve's frame -
  not looked into. It changes nothing seen now that the roll is spread.
- A crouch with the head bowed - the body let down and stepped back at
  once - not tried in the harness.
- Seen in a headset 2026-10-12 evening: the look down no longer looks into
  the body, and with the near plane at 4 the IK "wie erwartet" (the
  tester). The wrists turned: not reported on.
- **Open bug (the tester, 2026-10-13 afternoon): "die armgelenke
  verkleinern sich noch zu sehr beim drehen der controller nach aussen"** -
  the wrists (and the elbows?) still pinch too much when the controllers
  are turned outwards (supination: the palms up and out). The roll spread
  above (`ForearmRollsFor`: the forearm a third, its twist bone two thirds,
  up to 270 degrees) was measured for the turn inwards (`body-look-wrist`
  turns to 180 and 210 one way); the outward turn's rest roll is not 0 (61
  to 82 degrees on the right, see above), so an outward turn may run the
  twist past where the weights hold the ring open. To do: a harness sweep
  turning outwards with the eye dumps and Debug.BodyView's wrist width,
  then either a lower share on the hand for that side or the elbow swung
  with the roll (VRArmIK's way, tried and left out above). Not built.
- **Measured 2026-11-02** (`body-wrist-outward.txt`, run 20261102-175601: the
  hands held ahead, turned outwards 90, 120, 150, 180 degrees): the hand's roll on
  its forearm went right 63 -> 125 -> 139 -> 153 -> 168, left -106 -> -135 ->
  -147 -> -160 -> -173 (the forearm a third, its twist two thirds of it). The
  eye dumps show the wrists visibly thinner than the forearms at out180, near
  normal at out90. By the mesh weights above (linear blend skinning, derived,
  not measured on screen) a roll of 168-173 keeps the wrist's ring at about
  0.75 of its width, the elbow 0.82, the forearm's middle 0.87. A spread
  favouring the wrist (forearm 0.4, twist 0.8) would keep the wrist 0.81 at
  180 and the elbow 0.74 - the limit of re-spreading; more needs another
  lever.
- **Built 2026-11-02 (option B with A):** the elbow swings with the roll past
  100 degrees, half of the excess, at most 60 (`ElbowSwingForRoll`, `[Body]
  IKElbowSwing`), and the shares favour the wrist (forearm 0.4, twist 0.8).
  Measured (`body-wrist-outward`, 20261102-210251): out180 the roll right 160,
  left -167 (168 and -173 before), the elbows 18-21 units further in; the
  eye dumps show the wrists full. The swing's sign checked by its opposite
  (20261102-205427): the roll grew to 180. A full share (1.0, at most 75)
  brought it to 154 but swung both elbows together in front of the chest
  (20261102-205559) - left out. `body-look-wrist` (the other way) PASS
  (20261102-210029), its far turn -193 (was -206). Headset: open.

## Round 4 (2026-10-16): the skeleton read for sense before the body is placed

Status: **built 2026-10-16 (the guard and the "Body check:" line); the cause
in the reporting user's game open.**

A report on 0.3.0-beta1 (a Quest 3 over Virtual Desktop, Windows, Full VR):
"the screen is constantly being obscured by some blue artifacts ... when I
open my inventory or the menu, the flickering disappears completely and the
game looks normal. Also the sound in game stutters." His OBVR.log.prev:

- Before the load the scene's bound is a worldspace's (centre -19374 68890
  16080, radius 371976). On the body's first frame after the load: "Body IK:
  the body let down 55424.2 units to put its eyes at the headset", "the
  body's upper arm 47455.8 and forearm 32058.1 units" (the measured skeleton:
  21.85 and 14.78), "the wrist at 40185479168.0 -33926496256.0
  591464687976054784.0 for the hand at -2105.1 63035.6 1182.2" - and the
  next probe of the scene's bound reads centre (5702520832, -19320637440,
  293162063759409152), radius 293162063759409152. The body's bones stand in
  the scene graph tens of thousands of units apart, and the arms solved on
  them run across the whole view. "27 of 27 bones found", "0 still held the
  writes": the engine re-poses the bones every frame, so the lengths are what
  its own transforms say, not a leftover write of OBVR's. The ratio to the
  measured skeleton is the same for both arm bones (about 2170), a scale
  rather than noise.
- The hands then read not-a-number: "Measure: right hand - "Bip01 R Hand"
  ... -nan(ind) units ahead of the grip" (the first-person arm laid onto the
  body's), later "Body IK: the right arm left to the body - no solve (... a
  number that is none)" and "forearm stump ... stump ends at (-nan(ind)
  -nan(ind) -nan(ind))".
- The session ends in "Watchdog: no frame has ended for 10 seconds - the
  render thread's last recorded step was "overlays submitted"".
- In menus the hands go ("Hands: menu Pause (0x3F5) - the hands go") and no
  arm is solved, which is why the picture is clean there.

The same build on the tester's own Windows and Linux setups reads "upper arm
21.8 and forearm 14.8 units" and "let down 1.4 units".

**Built:** `JudgeSkeleton` (BodyPlacement.h; body_placement_test: the
measured skeleton, a crouch, races at half and twice the scale, arms not
read, the reported reading, every verdict and its words). Before anything is
written, the skeleton's reading - Bip01's world scale, its parent's scale and
the lengths of the parent rotation's columns, the head's distance from
Bip01, the arm bones' lengths - is judged against a body's: scale 0.05 to
20, columns 0.8 to 1.25, the head 30 to 300 units at scale one, the upper
arm 5 to 80, the forearm 4 to 60. One that reads like no body is hidden
again for the frame, the IK stands down (`StandDownBodyIk`), and the log
says what was read, once per skeleton when sane and whenever the verdict
changes: "Body check: Bip01 scale 1.000 under a parent of scale 1.000
(columns 1.00 1.00 1.00), the head 112.4 units from it, the right arm 21.9 +
14.8, the left 21.9 + 14.8 units (0 = not read) - sane". The harness:
`body-ik.txt` expects the line and rejects "the body is left hidden".

**Open:** what makes that skeleton read so. Candidates, none read: a
skeleton or body replacer with scaled bones, a race at a scale the engine
keeps on a node OBVR reads as the parent, or the engine not placing the
third-person skeleton in first person in that game at all (the setup OBVR
patches in at the POV switch may not have run for his load). His next log's
"Body check:" line names the scale, the columns and the lengths; `[Body]
Visible=0` is the immediate test for him - no body, no IK, the first-person
hands and arms as pinned.

### Beta 3 (2026-10-16, after the beta-2 log): the skeleton comes apart in the placement

His beta-2 log turned the picture round. Frame by frame, lines 1543 to 1569:
"Body check ... the head 123.7 units from it, the right arm 23.9 + 16.2, the
left 23.8 + 16.0 units - sane" (a body a tenth larger than the measured one;
its parent's rotation has a third column of length 1.10, where ours reads
1.00 - something in his game scales the player in that matrix); then "the
body let down 55423.1 units"; then the solve's "upper arm 47455.8 and forearm
32058.1 units" in the same frame. The skeleton is sane before the placement
writes Bip01's position and runs the engine's update of it, and 2170 times
out after. Later checks alternate between sane and off from frame to frame,
which is the flicker. `[Body] Visible=0` took the flicker away for him at
once ("gone absolutely").

The hands followed from it: with the first-person arm laid onto the torn
body, the first-person hand is written under a torn parent and lands off the
controller; every guided fit he ran then froze the hand where the IK had
pushed it, measured that as the hand's place and saved it - his grips grew
0.23, 0.45, 0.62, 0.85 m over four rounds, so the hands stood "far away"
even with the body off, until the twelve calibration keys were put back.

**Built:**

- `ArmBonesReadLikeAnArm` (BodyPlacement.h): the solve refuses an arm whose
  bones read longer than any arm's right before the lay-on ("the arm's bones
  read longer than any arm's - nothing is laid onto them"), so no
  first-person arm is laid onto torn bones whatever came before. The bounds
  tightened to twice the measured skeleton (upper arm 44, forearm 30, head
  200 units at scale one): his "73.0 + 46.7" and "51.2 + 57.7" had passed
  the first bounds and were laid onto.
- The check again after the placement (`SkeletonStillReadsLikeABody`): the
  reading taken once more after the write and the engine's update, the body
  let down further than any body's height counted as off; off hides the body
  for the frame and stands the IK down. Logged once per skeleton and whenever
  it changes: "Body check after the placement (Bip01 let down 2.3 units): ...".
- The dry run (once per skeleton, on its first sane frame): the engine's own
  update of Bip01 with nothing written, the reading taken again and logged
  ("Body check after the engine's own update of Bip01, nothing written: ...").
  Off there means the update tears his skeleton by itself; sane there and off
  after the placement means the write does. His next log decides.
- `FitReadsLikeAHand` (BonePin.h): a fit whose own grip lies more than 0.35 m
  from the controller, or carries a number that is none, is refused and not
  saved ("Hands: the right hand's fit refused - ..."); the hand keeps the fit
  it had.
- Tests: body_placement_test (the arm helper, the torn-but-under-the-old-bound
  case), bone_pin_test (the fit refused). Harness `body-ik.txt` expects the
  dry-run and the after-placement lines and rejects "the body is left hidden".

**Open:** which of the two, our write of Bip01's local position or the
engine's update, tears his skeleton, and what in his game makes the parent's
rotation carry a scale. The write goes through `BodyRootLocalPos`, which
inverts the parent's rotation by its transpose; a rotation with a scaled
column has no such inverse, and a tenth of error there is not 2170 times - so
the dry run is the next fact to read.

### The cause (2026-10-16, the same day): a race's height is a scale in the player node's rotation matrix

The reporting user plays an Altmer and runs no mods. Oblivion's Altmer are
1.10 tall (the race's height), and his log's "columns 1.00 1.00 1.10" is
where the engine keeps that: a scale of the third column of the player
node's rotation matrix, not in the node's scale field. Our tester's
character and the harness character are races of height 1.00, so their
matrices are rotations and nothing of this ever showed.

OBVR took the transpose for the inverse of every engine matrix it derived a
local from - `InverseRotation` (core/Rotation.cpp, "rotation matrices are
orthonormal, so transpose is their inverse"), and `ik::Transposed` in the
body IK for the root's turn, the spine's twist, the clavicle, the thigh and
the first-person arm laid onto the body. The transpose of a scaled matrix
is not its inverse: a local written as `transpose(parent) * target` keeps
the scale, the engine's update multiplies it in again, and where the target
itself carries the parent's scale (the root turned: `transpose(parent) *
(turn * root)`) it is squared at every bone written down the chain. 1.1
squared nine times down to the wrist is what the log showed: the body let
down 55423 units, the arm bones 2170 times long, the wrist at 5.9e17, the
hands at not-a-number. Half the races have a height off 1.00 (Nord, Orc,
Altmer, Argonian, Redguard), so this was waiting for most testers.

**Built (beta 4):** `InverseMatrix` (game/NiMath.h) - the adjugate over the
determinant, the transpose only for a matrix too close to singular to invert
(a node collapsed to scale zero). `InverseRotation` is that now, and every
`ik::Transposed` that stood for an inverse of an engine matrix in game/BodyIk.cpp
and `CarriedLocal` is `InverseMatrix`. Tests: rotation_test (a rotation's
inverse its transpose; a race's height cancelled from both sides; a sheared
matrix; a flat one's fallback), bone_pin_test (the hand under a parent with
the height), body_placement_test (the root under such a parent), body_ik_test
(the shield carried under one). Harness: `body-ik-tall.txt` sets every race's
scale to 1.10 at the main menu before the save loads (the new `console-menu`
line, test/HandScriptConsole.h) and runs body-ik.txt's moves on the taller
body, expecting "columns 1.00 1.00 1.10" and every check sane. The race's
scale set at the main menu did not reach the player built from the save (run
1: every line taken and run, the body still 1.00 and 112.4), so the tester
made an Altmer save (the Imperial Prison cell, `OBVRHarnessTall`): run 2 PASS -
the body read exactly the reporting user's numbers before the placement
(columns 1.00 1.00 1.10, the head 123.7, the right arm 23.9 + 16.2) and
stayed so after the engine's update and after the placement ("let down 1.8
units" where his log read 55423), every arm reached, the far hand fell short
by 15.9 grown x1.15, the trunk held, nothing left to the body. body-ik.txt on
the usual body PASS with the new inverse, the same numbers as before it. The
guards of beta 2 and 3 stay as they are, for the next skeleton that reads
like no body.

## Round 5 (2026-10-28): the lean, the soft push, the body kept in view

- **Kept in view** (`[Body] KeepInView=1`, game/FirstPersonHide.h `KeepTreeInView`): the
  shapes' world bounds hang at the player root, which a step in the room leaves behind;
  looking down, the engine culled the cuirass, then the torso (harness
  body-look-down-cull: 48 units off after a 72 cm step, reproduced and fixed). It changes
  what is drawn, not where the body stands (body-lean-keep0/1: the same bones).
- **The lean** (`[Body] IKLean=1`, game/BodyLeanLogic.h, body_lean_test): the hips held at
  an anchor, the trunk turned at Bip01 Spine to the headset. Harness body-lean-keep1: head
  30 cm forward and 20 cm down - hips 21 units back, trunk 33 degrees. Nadi, 2026-10-28
  night: "der körper mit nach vorne beugen geht nun gut".
- **The soft push** (`[Body] SoftPush`, game/SoftPushLogic.h): reach 13, at most 6 units,
  from the measured palm-to-bone distances (8 to 10 units with a palm on the chest).

### FIXED 2026-10-29 (confirmed in the headset by Nadi: "fixed."): the upper body turned towards NPCs

Nadi, 2026-10-29: "player ober körper dreht sich macnhmal zu anderen npcs... whl in greetings oder
so. das aus".
- *Cause (read in the EXE, ../OBNG/knowledge/actor-head-tracking.md):* the engine's head tracking
  (`0x00603500`) runs for the player too, picks a nearby actor every 0.2-0.4 s and, past 45
  degrees, twists the spine up to 45 degrees (`0x0047CAF0`). The trunk hold does not stop it (the
  log of 2026-10-29 shows the hold taken at 0.5 s); which of the two writes last in the frame was
  not measured.
- *Fix:* `game::StepPlayerHeadTracking` sets the engine's own stop byte (+0x1DA of the
  head-tracking object at the process's +0x15C, both verified by bytes) while the body is shown in
  first person, and clears it after. Side effect: the player's own face animation stops with it
  (the head is collapsed in first person). `[Body] PlayerHeadTracking=1` keeps the engine's.
  Unit flows: player_head_track_test. Not run in the game (Nadi, 2026-10-29: no harness, no game
  start); the log says "Body: the engine's head tracking stopped for the player".

### FIXED 2026-10-29: the body floated over the ground after the first start's T-pose

Nadi, 2026-10-28: "ingame schwebte ich über der erde und wurde vlll immer mehr"; 2026-10-29:
"warum schwebe ich nun über dem boden im spielstand".

- *Measured (OBVR.log, two sessions):* after "Camera: recentered on key 0x2E (frame 0,
  T-pose)" every placement read "the camera 165 units above the body's root ... its head
  bone 112.4", the body let down -48 units (lifted). The engine's eye stood 121 units over
  the feet, so the head offset added 44 units (0.63 m) up. In the 2026-10-28 session a later
  recenter from the settings menu (frame 745) brought it to "let down 2.2 units, the camera
  116.6 above" at once. Not the race heights (scale 1.000, head bone 112.4 throughout).
- *Cause (read in the code):* `HeadTracker::Recenter` took `m_rawPosition`, the pose the
  last `Update` stored. The main menu runs no `Update` (the key's own recenter there opens a
  frame and updates first, `PlanRecenter`'s `freshPoseBeforeTracker`), but the T-pose
  recenter in `UpdateBodyMeasure` calls `DoRecenter` directly - so the zero was a pose from
  before the player stood up, and standing read as the head 0.63 m above it.
- *Fix:* `Recenter` reads the source itself (`ReadSource`, the last WaitGetPoses pose or a
  direct read) and keeps the stored pose only when there is none. In world frames it reads
  the same pose the frame's `Update` just read, so nothing changes there. Unit flows in
  head_tracker_test `TestRecenterTakesTheHeadAsItIsNow` (stood up with no Update between:
  no offset; half a metre down reads half a metre; no pose: the last one stands). Headset
  open: the next start's T-pose, then "Body: let down" should read near 0.
- *For a save already floating:* any recenter in the world (the key, both sticks 3 s, the
  settings row) fixes it at once, the old build too.

### FIXED 2026-10-29: the body leaned on the left stick

Fixed as proposed below: the hips' anchor is carried with the player node each frame, held
where it was in the player's own frame (`CarryLeanAnchor`, BodyLeanLogic.h; the snap turn's
rotation with it), and a jump past 200 units in a frame (a load, a door) starts it afresh.
body_lean_test (walking with the head still: no lean at any frame; leaning while walking: the
head's 20; the uncarried case reading the walk as a lean). Harness body-lean-stick.txt PASS:
the player walked 350 units by the stick with the lean at 0.0 at every mark, and a head lean
while walking gave the same 21 units / 33.5 degrees as standing. Confirmed in the headset
2026-10-29 (Nadi: "das nach vorne beugen geht nun wie erwartet").

The report:

"allerdings bewegt sich der zu weit oder leant sich bereits wenn ich den linken stick
drücke. das sollte whl nicht sein oder." Asked whether the bend itself goes too far, Nadi
said no: "er beugt sich richtig, nur halt mit dem linken stick auch statt kopf". The
lean by the head is right as it is; the only bug is that walking with the left stick
leans the body too, where only the head should.

- *Leans while walking by stick*: right, it should not. Walking by the stick moves the
  player root, and the placement carries the body with the head; the anchor sits in the
  world and only drags when the head is past the reach, so the hips trail and the trunk
  turns until the drag catches up. Likely fix: the anchor moves with the player root's
  own movement each frame (the stick's walk is not a lean), only the head's offset from
  the root counts. Test: a harness walk by the left stick with the head still - the lean
  stays 0.

### The legs as the weapon is drawn (Nadi, Windows test 2026-11-05; built 2026-11-06, headset open)

Nadi: "waffe ziehen: der Körper bzw die beine wackeln und flirren rum vll dreimal statt
stabil zu bleiben..kommt vll von der weapon rdy pose."

Measured 2026-11-06 (Linux harness, `tools/hand-scripts/draw-leg-flicker.txt`, read with
`tools/draw-leg-flicker.py`; Debug.BodyTrace now logs each leg's foot as the animation
left it and the foot and knee as the frame leaves them, against the root). Runs
`artifacts/hand-script/draw-leg-flicker/20261106-123316` and, the control with
`[Hands] WeaponDrawSpeed=1`, `draw-leg-flicker-game-speed/20261106-123521`. 1 unit is
1.43 cm.

- The cause is the draw animation run ten times faster (WeaponDrawSpeed, the default):
  the third-person skeleton - the body shown - plays the hastened Equip sequence too
  (it has to: the player's action ends with it), and the feet follow the animation.
  The stance change from the idle (feet at 7.2 -7.3 / -7.8 0.5) to the weapon-ready idle
  (12.1 -13.8 / -13.7 4.3, 8 and 7 units further out) happens in ten frames (0.13 s):
  the left foot out 2.3 units a frame, the right 4.7; then one frame with both feet
  back at the idle stance exactly (6.9 and 6.0 units in one frame); then out again
  4.5 and 4.0; then four frames of gliding. Largest second difference 11.4 units.
  Sheathing does the same the other way: in, one frame out again by 3.9 and 3.6, in.
- At the game's own speed the same draws are smooth: the feet's largest step 0.83 units
  a frame, the largest second difference 0.9.
- Ruled out by the same trace: the trunk's hold (held on every frame), bone writes
  lost before the draw (none), the body's place against the camera (0.5 units at most
  through the draw).
- A second, smaller twitch, found on the way: standing with the weapon sheathed, a
  foot's solve switches on or off about every 1.7 s (the switch it then was, its half-unit
  threshold sideways, with the idle's breathing; six switches in ten seconds), and the
  foot steps 0.6 units, the knee up to 1.8 in one frame. With the weapon drawn the
  solve stays on and nothing moves (0.02 units).
- A harness artefact, not the bug: a mark taken with the hand at the hip moved the
  animated feet 1.4 to 3.5 units for one frame; with the marks a second before the
  reach it is gone.

Built 2026-11-06 (`game/BodyIkLogic.h`, "The stance"; `[Body] IKStanceSpeed`, default 60,
0 off):

- While the player takes no step, each foot's place - from the root, in the body's own
  frame - follows the animation's at no more than 60 units a second (the game's own draw
  peaks at 61), its speed changed by no more than that in 0.05 s (`StepFootStance`). A
  frame of the animation somewhere else slows the foot by a quarter and no more.
  Walking, a pose further off than 40 units, the first frame: the animation's own.
- The foot's solve is a share that grows with the distance (`FootSolveShare`: sideways
  from a quarter unit to three quarters, floating from 0.1 to 0.4, sunk from the free 3
  units to 4) instead of a switch, and the knee's pole comes in with it from the way
  the animation's knee stands (`KneePoleEased`), held to a turn rate while standing
  (`StepKneePole`).
- Measured, the same scenario, run `draw-leg-flicker/20261106-130430`: a foot's largest
  step through the draws and sheathes 0.92 units a frame (was 6.9), its largest second
  difference 0.82 (was 11.4); a knee's largest step 1.8 (was 6.0); standing, a foot or
  knee 0.11 (was 1.77). `tools/draw-leg-flicker.py <run> --most-step 1.2 --most-flick
  1.2 --most-still 0.3` is the gate. body-ik, kick and crouch-camera pass as before.
- An eased switch (the solve's weight run in over 0.15 s) was tried first and dropped:
  a foot the equip threw 1.6 units off at once then trailed for those frames.

Open, found on the way and not built: the view itself steps as the weapon is drawn.
The camera's place in the world (Camera01 of the first-person skeleton, which the
hastened first-person Equip moves) goes up to 0.5 units a frame there and back with
the head and the player still (the trace's `cam`: -144.57, -144.13, -144.61, -144.73 on
four frames of a sheathe), and 0.55 units in one frame at the draw's start at the
game's own speed too; drawn and sheathed it stands 0.9 units apart. The body's hips
hang from the camera and its feet stand on the ground, so what is left of the knees'
movement is this step, made larger by a nearly straight leg (half a unit of height
moves the knee 2.6). The fix belongs at the camera - the eye's place held against the
first-person animation while standing, the way `camera/SneakEyeHold.h` holds it
against the sneak's drop - small to medium, the camera's place feeds the aim and the
bone lock, headset to judge.

## Round 6 (2026-11-10/11): the body stands still - built, headset open

Nadi in the Windows headset, 2026-11-10 (DLL 5d2352b0): drawing a weapon the view and the
legs wobbled; walking through the room the body came along but its legs did not move;
turning or tilting the head to look left or right moved the body at once; on a horse the body
turned with the head and went through the horse.

Causes (read in the code, measured with the harness on Linux, before = DLL a58ce5c5):

- **The view at the draw**: the first-person Equip moves the engine's eye (Camera01) - the
  open point of "the legs as the weapon is drawn" above. `draw-view-wobble.txt` (the sword at
  the right hip, where the harness character keeps it) read with `tools/body-motion.py`: the
  camera's largest move in a frame with the head still was 0.49 to 0.60 units in every draw
  and sheathe (run 20261111-081755), the feet in the world 0.8 a frame.
- **A look walked the body**: the room follow walked the eyes, and a head that only turns
  carries them round the neck (4.6 cm at 35 degrees, 8.7 at 70; RoomScaleStart is 2 units).
  `body-look-standing.txt`: the skeleton's root went 2.4 units in each look window, and the
  feet took a step each (run 20261111-081241).
- **A look turned the torso**: it closed on the head every frame (TorsoFollowSeconds 1).
- **The legs did not step**: standing, each foot is solved to the animation's place relative to
  the root - the room follow and the torso's turn slid both feet along with it.
  `room-step-legs.txt` (0.6 m forward in 10 cm steps and back): 42 units walked each way, no
  foot ever stepped.
- **The horse**: the torso was turned after the head on a horse as on foot.

Built:

- `camera/StandingEyeHold.h` (camera/StandingEyeFrame.cpp): while the player stands, the
  engine's eye is taken against the feet in the player's frame and eased over 1 s (walking
  0.1 s; 20 units at once taken at once); not on a horse, sneaking, swimming or in a menu.
- `vr::NeckPivotOffset` (vr/RoomFollowLogic.h; camera/RoomFollowFrame.cpp, moved out of
  CameraHook.cpp): the room follow walks the neck - the eyes less the turn of the Oculus SDK's
  neck-to-eye vector (0.0805 m ahead, 0.075 up). What a turn moves the eyes stays a camera
  offset.
- `game/BodyTorsoLogic.h` (moved out of BodyIkLogic.h): standing, a look within 15 degrees
  never turns the torso; past it, only after a second, and then on until it is within 2
  degrees of the head; past the free 40 the head drags it at once; walking or stepping through
  the room it follows as before. `vr::StepBodyFrame` takes the same `moving`, so the holster
  places' frame stays the body's. On a horse the torso is not turned (`TorsoTurnWanted`).
- `game/BodyStepLogic.h` (game/BodyStep.cpp says each step): standing, each foot stays where it
  was put down and steps after the body - 10 cm off or the body turned 30 degrees, one foot
  at a time over 0.3 s, lifted 3 units; a change of stance glides the planted foot in place;
  a jump or fall (10 units up or down), 40 units at once, a kick, a horse or swimming leave the
  feet to the animation.
- `[Body] IKStanceSpeed` 60 -> 25: the drawn stance taken over about a third of a second.

Measured after (DLL 23c1824c, then 68d7c92a with the torso settling on the head):

- `draw-view-wobble.txt` (run 20261111-083808): the camera's largest move in a frame 0.020 to
  0.022 units in every draw and sheathe (was 0.49 to 0.60); `tools/draw-leg-flicker.py` PASS,
  a foot's largest step 0.48 (was 0.80), a knee's 0.73.
- `room-step-legs.txt` (run 20261111-082158): 42 units each way as before, 8 foot steps
  forward and 7 back (was none), none standing.
- `body-look-standing.txt` (run 20261111-084318, turns of 10 degrees a frame or two apart -
  a turn of more than 30 in one frame restarts the torso as a tracking jump): the root 0.14 and
  0.17 units in the look windows (was 2.4), no foot step while looking or tilting (was one or
  two), the body facing 0 at every mark of a 35-degree glance; a look held 3 s at 35 degrees
  turned it to 31.4 with two foot steps, and it came back to 2 when the head did. The player
  walked 0.0 units across the ground from look to glance-back and through the tilts.
- `horse-ride-look.txt` (run 20261111-084428): mounted, the head turned 60 each way - the
  body's world yaw spans 0.0 degrees with the horse standing and 0.1 with it walking (the head
  from -0.1 to 119.9). No before run with the body's mark line; before, the torso was turned
  after the head on a horse by the code as read. Two of four mounts missed the horse (it
  wanders before the aim; the harness's known trap at the priory stable), a PASS on the third.
- Regression PASS: room-follow, room-follow-wall-slide, horse-ride-incline-priory,
  crouch-camera, kick, body-ik, holster-places.

Not checked: the headset (Windows); whether 1 s of easing on the eye is felt as the view
lagging a real crouch's start (the sneak's hold is apart, camera/SneakEyeHold.h); the feet on
stairs and slopes while stepping; the holster frame on a horse (not turned to the horse).

### The body as a weapon is picked up (Nadi, Windows 2026-11-11, DLL 1ddcdfc1) - built, headset open

"When picking up a weapon from the floor, the whole body wobbles for a few frames." Measured on
Linux with `weapon-pickup-wobble.txt` (the head 0.8 m down and bowed 60 degrees to the claymore
at the feet, a real crouch, which sneaks; taken, equipped and drawn at once; head held still)
and `weapon-pickup-wobble-nosneak.txt` (the same with CrouchSneak off), read with
`tools/body-motion.py` and the trace's legs:

- **The legs**: on the frame the weapon is equipped and drawn at once the third-person skeleton
  read back its legs where the IK had put them - the feet 62.8 units over the root against 6.7,
  the body being let down 56 to reach the floor - then the equip's blend from there (42, 36, 30,
  22 ... over eight frames). Over kStanceFarUnits it counted as "another pose", taken at once;
  the plant let the feet follow (more than 10 up is a jump) and set them down 23 units in the
  air, where they stayed until a step. Fix: `StepFootPlace` (BodyIkLogic.h) - standing, a foot
  the animation puts more than 25 units over the root is no stance; the foot stays where it was
  held. Before: the feet 56 units up in one frame, then in the air; after: 0.35 a frame, on the
  ground (runs 20261111-154114 and 20261111-154621, nosneak).
- **The view**: sneaking, the standing eye hold let go altogether (the sneak's drop is
  camera/SneakEyeHold.h's), so the equip moved the view 0.5 to 0.8 units a frame sideways for
  eight frames. Fix: sneaking, the eye is held across the ground and its height passes as the
  engine has it (`heightFree`). Before 0.83 a frame, after 0.11 (runs 20261111-153854 and 20261111-154518).
- Standing upright (the first measuring run, the head not lowered) nothing moved before either
  (the view 0.04, the feet gliding into the drawn stance).

Regression after (DLL 2d8e118b): draw-view-wobble, crouch-camera, sneak-eye, body-look-standing,
room-step-legs, kick PASS. Not checked: the headset; whether Nadi's pick-ups were crouched or
bent (his log has no sneak at them - the no-sneak run is the bent one).

### Open bug, 2026-11-06: "my character is always shorter than me" (a tester on Discord)

A tester: "height seems always slightly off so my character is always shorter than me".
Their height, headset and race are not known.

Read and measured 2026-11-06: the view's height is the character's, never the
player's. The recenter (and the T-pose, which recenters) takes the head's place at that
moment as the zero (`HeadTracker::Recenter`, `m_referencePosition = m_rawPosition`), and
the camera is the game's own eye plus the head's move from there. The game's eye stands
117.9 to 119.4 units over the feet in the harness (1.69 to 1.71 m) with the scripted
head at 1.60 m, and stays there with the player scaled by the console
(`player.setscale 1.1` and `0.9`, probe run `player-scale-probe/20261106-153943`: 119.2
to 119.4 units at every mark) - so the game's own scale is no way to move it, at least
not within five seconds of the command. A player whose eyes are higher than the
character's sees the world from lower than they stand: the floor nearer than their own,
people taller. The T-pose measures the eye height already and uses it for the weapons'
places alone (`vr/BodyMeasure.h`). The first zero, before any recenter, is the first
pose the headset gives - wherever it was then.

Options, none built:
- the view at the player's own height: the camera's height over the feet is the
  headset's over the room's floor (the standing universe, as SteamVR's room setup has
  it), and the shown body scaled to it so its feet reach the ground - medium: the
  camera's zero in height, the body's scale (a visual one; an Altmer's scale in the
  bones' matrices was a bug once), the sneak's eye hold, sitting, riding and third
  person kept as they are; the room's floor is the player's calibration and can be
  wrong; headset to judge. Doorways and low ceilings stay the character's;
- leave it and say so (the README, the T-pose's page): you are as tall as your
  character; a taller race is taller - cheap.

**Built 2026-11-08: the first option, `[Head] RealHeight` (default 1).**
- *How (vr/RealHeight.h, pure, real_height_test; camera/EyeHeight.cpp):*
  - In the same frame the head's zero is taken (the first pose, every recenter,
    the T-pose is one), `HeadTracker::NoteRealEyeNow` reads the eyes over the room's
    floor (`ReadStandingEyeHeight`). It is refused outside 1.2 to 2.1 m, with no
    floor read, or with the setting off.
  - On the first frame after that where the character stands readable (first
    person, on foot, not sneaking, no menu, no load), the lift is the real eye less
    the game's eye over the feet. It is held within ±0.5 m, and taken again after
    every load, since another save can be another race.
  - The lift goes onto the camera's height outside the lean's limit, and onto the
    menus' camera too, so the view does not drop when a menu opens. Third person,
    riding and the death view take none.
  - The shown body takes the scale real eye / character eye, written into Bip01's
    local scale through the body IK's booking (`BodyTorsoFrame::bodyScale`, applied
    in `StepBodyTorso` before the head is read). The booking gives it back every
    frame before the engine's value is read again, so it never compounds. The IK's
    let-down then stays what it was without a lift: the feet stay on the ground.
    Without the body IK the body is not scaled.
  - The sneak's eye hold moved with it into camera/EyeHeight.cpp, unchanged.
- *Measured (harness `real-height.txt`, run 20261108-104239, PASS):*
  - Character eye 117.9 to 118.0 units.
  - First pose at 1.60 m: lifted -5.9.
  - Recenter at 1.50 m: lifted -13.0, body scaled 0.890, the view's eye 104.9
    units over the feet at the mark.
  - Recenter at 1.85 m: lifted 11.5, body 1.098, view 129.3 to 129.5.
  - Setting off by hot reload: 117.9 (the reload took effect between 2 and 6 s).
  - The body IK's let-down stayed 2.2 to 2.5 units at every mark, the same as
    without a lift, and the head bone over the root grew 112.4 → 123.4 at 1.098.
- *Found on the way:* a head lowered 0.35 m under the last zero counts as a crouch
  and sneaks (run 20261108-103342). A recenter during that sneak takes the lift
  only once the character stands; the sneak itself is the crouch's, not changed
  here.
- *Open:*
  - The headset: does the floor feel right?
  - Seated play: the setting has to be turned off, in the settings menu
    (Comfort, "View at your own height", since 2026-11-08) or the INI. The
    table's lookups moved to ui/SettingsLookup.cpp to make room for the row.
  - A room floor calibrated wrong gives a wrong height; the 1.2 to 2.1 m gate
    catches only gross errors.
  - Doorways and ceilings stay the character's.

### FIXED 2026-11-14 (harness; the headset open): the upper body flickers with a two-hander drawn (Nadi, Windows test 2026-11-13)

Nadi: "2händer gezogen: der oberkörper wackelt noch oder flackert (vll kampf anim change) ganz
schnell, hier besser einfach keine anim in obvr." With a two-handed weapon drawn the drawn
upper body shakes or flickers very fast, the whole time it is drawn - not only at the draw
(that one, the legs and the view, is Round 6 above, done for one-handers). Nadi's guess: the
game changing between its combat animations. Nothing in OBVR.log of 2026-11-13 names it.
- **Not known:** whether the game's two-handed idle switches group every few frames, or the
  arms' IK and the animation fight over the spine and shoulders each frame, or the two-hand
  grip's own pose steps (27c6325).
- **Next:** draw-view-wobble.txt with a claymore drawn and held 10 s, Debug.BodyTrace on the
  spine and clavicles, read with tools/draw-leg-flicker.py; then decide. Nadi's way - no game
  animation on the upper body while a two-hander is drawn in Full VR - is the direct fix if
  the trace shows the animation as the cause; if it is the IK fighting it, that is fixed in
  the IK instead.
- Nadi, later: not the whole time - for about a second at the draw.
- **Measured** (Linux, headless, draw-view-wobble-2h.txt: a claymore drawn three times at the
  right shoulder, Debug.BodyTrace read with tools/upper-body-flicker.py), run
  `draw-view-wobble-2h/20261114-093654`: the trunk held (its flag never changed), but the
  chest's correction went 9.7 -> 5.8 -> 8.2 degrees over about a dozen frames as the draw
  ended (largest step 2.0 a frame in each draw), and the left elbow with it (0.8 a frame).
  Still while the weapon is held (0.00). The chest's twist is read from the shoulders, and
  the clavicles hang off the held neck but were not held: the game's draw animation moved
  them, so the whole held trunk was twisted back and forth by the correction - the flicker.
- **Fix:** the clavicles' standing pose is taken with the trunk's and held with it
  (BodyIk.cpp TrunkReference); the arm's IK turns them from there. No game animation reaches
  the trunk or the shoulders now - Nadi's way, for every weapon, not only two-handers.
- **Measured after**, run `draw-view-wobble-2h/20261114-094134`: the chest's largest step in a
  frame 0.00 in all three draws (was 2.03), the left elbow 0.01 (was 0.79). What moves is
  the scripted hand going from the shoulder to the front (the right elbow's bend, the
  clavicle's turn back to 0), smooth over five frames. PASS.
- **Headset:** draw a two-hander - the upper body still for the second after the draw.

### Open bug (Nadi, Windows test 2026-11-14, DLL deec53bf): the arms shake as a weapon is drawn

"ausserdem wackeln nun die arme wenn ich eine waffe ziehe ähnlich wie früher der
oberkörper". New since the clavicles are held with the trunk (dea8345): the trunk
no longer turns, the arms now shake instead. Nadi's log has no `Debug.BodyTrace`, so
which joint moves is not known; draw-view-wobble(-2h).txt measured the elbows calm
(left elbow step 0.79 -> 0.01) - the harness does not see it. Next: a session with
`[Debug] BodyTrace` on, or a harness trace of the upper arms and forearm twists
during the draw, not only the elbows' bend.

### FIXED 2026-11-14 (harness; the headset open): the one-hander flies in to the right hip

"beim einhänder ziehen rechte hüfte sehe ich für paar frames wie die waffe von links
nach rechts anfliegt und sich dann nach unten an die hüfte ausrichtet statt einfach
direkt dort zu hängen". Right-handed, the place at the right hip: OBVR writes
"SideWeapon" mirrored (game/BodyIk.cpp StepBodySheaths; his log: "the sheath
"SideWeapon" mirrored ... now 14.6 to its right"), the game hangs it at the left
hip. Guess, not checked: for a few frames after the sheathe the game's animation or
a renewed node shows the game's left-hip place before the mirrored write lands.
Whether it is the draw or the sheathe is to be asked.

Cause (game/SheathTrace.cpp, sheath-flyin.txt, Linux 2026-11-14 17:20): the
mirrored write to "SideWeapon" stayed in the node until the next frame's step,
and the draw animation blends from the node's local - it blended from the
mirrored place, the step read that back as the game's and mirrored it again:
the scabbard at -13.9 (the left hip) for two frames, then gliding back to
+15.0 over five (trace "mirror 10", the write asked every frame). Fix: the
sheaths' writes are given back after the world is drawn (NoteBodyRenderDone),
so the animation blends from the game's own place. After: 119 mirrored frames
over two draws and a sheathe, SideWeapon 14.2 to 15.9 units right, never left.
holster.txt and sheath-left-handed.txt PASS. The same read-back may be what
shakes the arms on a draw (the arms' IK writes are given back only at the next
step) - not checked.

Arms on the draw (Nadi 2026-11-14: "zwei händer auf jeden fall, ein händer auch.
unterarm"). The sheath trace logs each forearm's and forearm twist's turn
from frame to frame in the root's frame (draw-view-wobble.txt, the left hand
held still by the script): before, at each draw the still left forearm turned
69.6 and 80.9 degrees in two frames (f1862-1863; again 67.4/80.4 at f2813-2814).
All body IK writes are now given back after the world is drawn
(game/BoneWrite.h GiveBackAfterDraw, bone_write_test), as the sheaths' are:
after, the left forearm at the same draws 10.4/6.0 and 10.4/6.2 degrees. The
right forearm's numbers are the script's hand jumps and say nothing either
way; the sheathe's left-forearm step (34 degrees once) is unchanged. Headset
open; whether the two-hander is calmer as well is not read yet.

### FIXED 2026-11-18 (harness; the headset open): the arms still flicker on an equip or a pick-up (Nadi, Windows headset 2026-11-16, DLL of 15:51)

"arme flackern weiterhin wenn ich eine waffe ausrüste/aufnehme". So the give-back
after the draw (GiveBackAfterDraw above) did not end it in the headset, and it is
not only the draw from a place: equipping a weapon and taking one from the
ground show it too. Not analysed yet. The run's log, INI and a pose recording
are kept in `artifacts/reports/20261116-2227-windows/` (no `[Debug] BodyTrace`
in it; 21 weapons taken from the ground and 10 draws from the places in the
log). Unread: whether it is the arms' bones (a frame of the game's own pose
between OBVR's writes - the equip renews the weapon's node and the draw's
animation starts) or the first-person hide flipping the arms' shapes. Next: a
harness trace of the upper arms, forearms and twists, frame by frame, over an
equip from the inventory and a take from the ground (the draw scenarios trace
the draw only), or a headset session with `[Debug] BodyTrace=1`.

- **Measured** (Linux, headless, stand-in runtime): Debug.BodyTrace now writes a
  "Body drawn" line after each traced frame's draw - each arm bone's turn in the
  root's frame since the frame drawn before (game/BodyDiagnostics.cpp, read with
  `tools/drawn-arm-flicker.py`); the sheath trace's arm turns were read before the
  IK step, the animation's pose, not the drawn one. weapon-pickup-wobble.txt, the
  window `pull` (head and hands still, the claymore taken, equipped and drawn):
  the upper arms and hands still (0.0), the right forearm 26.6 and its twist 40.2
  degrees a frame, the left 8.6 / 13.7, for about ten frames
  (`20261118-101504-slot1`). Equips by the console (arm-flicker-equip.txt) showed
  nothing (0.1).
- **Cause, two parts.** (1) The hand's roll on the forearm was measured against
  the animation's hand of the frame (`TwistAboutX(hand->localTransform.rot)`), so
  an animation turning the wrist - a take, an equip, a draw - rolled the drawn
  forearm under a hand held still. (2) The twist bones were written only when
  their parent is the limb; the harness's skeleton, and Nadi's (his log names
  "ReScale R Hand"), hang them under "ReScale R UpperArm" / "ReScale R Forearm",
  so they were never written (held 23 of 27) and stayed the animation's - the
  forearm's skin wrung by the animated twist. With (1) alone the forearm was
  still, the forearm twist still turned 66.7 a frame.
- **Fix:** the arms' rests are taken with the trunk's pose at the standing idle
  (game/ArmRests.h: the upper arm's and the hand's locals, the twists' turns in
  their limb's frame); the rolls are measured from them, and the twists written
  through the nodes between (TurnBetween, game/ArmTwistLogic.h TwistLocalFor,
  body_ik_test). Before the rest is taken (the first half second, IKTorso off)
  the animation's frame as before.
- **Measured after:** weapon-pickup-wobble `pull` the largest turn of any arm bone
  0.1 a frame (`20261118-102753-slot1`, held 27/27); arm-flicker-equip all three
  equip windows 0.1 (`20261118-102757-slot2`); draw-view-wobble and -2h PASS, the
  left arm (held still) 0.1 in every draw and sheathe (was 10.4/6.0 by the old
  trace). The right arm's numbers in the draws are the script's hand jumps.
- **Headset:** equip from the inventory, take from the ground, draw from a place
  - the forearms still under still hands. Also look at the wrists with the hands
  turned (thumb down, palm out): the twists now take their share of the roll on
  this skeleton, which they never did since it hangs them under ReScale nodes.

### Changed 2026-11-21 (unit tests; no run yet): the body gone under a menu with the world running (Nadi, Windows headset 2026-11-20)

With the tablet or a container's menu up the whole body was hidden and only
the hands were drawn: the body check read "the head 2010.9 units from it"
before anything was written and left the body hidden for the menu's length.
In such frames the engine does not update the player, and the skeleton's
world transforms are up to date only in part. The reading is now taken
again after the engine's own update of Bip01, and only that one decides
(`RefreshForVerdict`, game/BodyPlacement.h). The run's lines, what is
derived and what is not read: inventory-tablet-spec.md section 14.

### Changed 2026-11-28 (unit tests; no run yet): the body leaned aside, never straight down (Nadi)

Nadi: the body under the headset always leans to one side, left or right, never
straight down as it should. Read in the code; not measured in the game (the
session that found it had no game). Two causes, derived:

- **The trunk held at a swayed idle frame (the main one).** `StepTrunk` holds the
  chain NonAccum to the head at the standing idle's pose, taken once from any
  frame after 0.5 s of standing. The idle breathes and sways from foot to foot
  (the feet's stance 7.2 -7.3 against -7.8 0.5, the knees' switches with the
  breathing, round 5), and `HeadOffsetStands` accepts the head up to 12 units
  across from the root. Nothing after the take undoes a bend aside: the torso
  turns about the vertical, the chest's correction takes out a twist, and the
  placement hangs the root from the head with the held offset as it is. So the
  body hung aside for the skeleton's whole life, to whichever side the frame
  taken swayed - a new side after each load.
- **The lean held the hips aside (it made it worse).** The hips' anchor came back
  under the head only below the upright line (a drop of 2 units), and there the
  reach jumped from the slack's 3 units to 15 (a trunk of about 38 units, Bip01
  Spine to the head, reaches 12 for a drop of 2). A head 2 or 3 units under its
  standing height - posture, the camera's own rise with a look down (2.5 units,
  round 2), a standing height taken from one frame's spike, since a head higher
  than standing was the new standing at once - held the hips where they were,
  and a weight moved from one foot to the other bent the trunk up to about 20
  degrees aside until the head came back up.

Built:

- **Stood upright as it is taken** (game/BodyUprightLogic.h `UprightTrunk`, the
  bones in game/BodyUpright.cpp `StandTrunkUpright`, called from `StepTrunk`):
  each segment from the pelvis to the head turned about the body's forward until
  nothing of it lies across the body - turns about one axis add, so joint k
  takes the side angle of the segment below less its own - and NonAccum moved
  across so the pelvis stands over Bip01, between the feet. The bow forward and
  back, the lengths and the pelvis's place are kept. A segment leaning past 30
  degrees aside, hips more than 12 units across, numbers that are none: left as
  they are. Once per take, nothing per frame. Logged: "Body IK: the trunk's pose
  stood upright - it leaned x degrees aside, the hips y units across from the
  root".
- **The lean** (game/BodyLeanLogic.h): the reach is the trunk's for the drop past
  the upright line (`LeanReachFor`), so it grows from the slack and does not jump;
  aside it is held to half the trunk (a spine bends aside about 30 degrees);
  past it, an ellipse of the two, the anchor dragged along its own line; while
  leaning, the part aside is drawn back under the head at 0.5 a second
  (`kLeanSideReturnPerSecond`) - forward and back stay as Nadi confirmed them on
  2026-10-29; a head higher than standing becomes the standing over 0.2 s
  (`kLeanStandingRiseSeconds`), not from one frame. The carry and the turn's
  angle moved into the same header (`CarryLeanAnchorWithPlayer`,
  `DegreesBetween`).
- body_upright_test (a swayed chain facing two ways: no segment aside after, the
  bow, the lengths and the pelvis kept; a short segment; the refusals; the hips),
  body_lean_test (the reach from the upright line and aside, the ellipse, the
  side drawn back while leaning, a one-frame spike, the carry, the angle). The
  turn's sign and the side draw-back checked by mutation: flipped, 5 and 4 checks
  fail.

Open: `tools/hand-scripts/body-upright.txt` (the take's log line, the body
bounds at `stand`, a 10 cm sway each way 3 cm down, the forward lean of
body-lean-keep1 as before) has not run, and the DLL was not built in that session
(no clang-cl sysroot) - only the two files compiled with clang. Headset: the body
straight down after a load, standing and walking; the forward lean as before; a
lean aside now moves the hips under the head over a couple of seconds.

### Changed 2026-11-28 night (unit tests; no run yet): the head over the left leg, the body behind after third person (Nadi)

Nadi in the headset, 21:30-22:05, DLL from 1e6554d (log `OBVR.log` of that run,
29934 lines; line numbers below are that log's). R = read, D = derived, G = guessed.

- C: "der kommt mir noch komisch vor als wäre mein kopf immer eher über dem linken
  bein als mittig".
- E: "beim letzten run kams vor dass mods oder auf stuhl setzen in die 3rd person
  ansicht kamen; als ich dann wieder 1st war, war mein körper weit hinter mir in vr
  1st view. richten wir den etwa nicht laufend aus?"

**Is the body aligned all the time?** Yes, its place is. Every first-person frame
the body is shown, Bip01 is written so the head bone lands under the headset
(BodyPlacement.h `BodyRootWorldWanted`, PlayerBody.cpp `ShowPlayerBody`), from
scratch, nothing eased [R]. What is kept from frame to frame is the shape under
it: the trunk's held pose (per skeleton), the torso's turn off the head, the
lean's hip anchor and its standing let-down, and the legs' memory (each foot's
stance, the knees' poles, the planted feet). `ReleaseBodyIk` runs on every frame
the body is not shown (third person, a menu that takes the body, a conversation)
and forgot the torso's turn and the arms' memory, but not the lean's anchor nor
the legs' memory [R]. Those came back from a third-person spell as they were.

**E, the cause** [R code, D effect]: back in first person the lean carried its
old anchor over the whole gap in one step - a sit had moved the player onto the
chair, a knockdown had pushed it away - and kept the standing let-down from
before. Seated, the body is let down about 22 units (line 25680: "let down 22.5
units now - the camera 89.2 units above the body's root", right after the
engine's switch back to first person at 25673). The lean reads that as a head
22 below standing, so the trunk reaches 36 units and nothing draws the anchor
back forward or back: the hips stayed where the carried anchor stood, up to half
a metre behind the head, as long as the player sat [D]. The log has no line that
gives the anchor's distance in that episode (the lean's one line is at 7842,
before it), so how far behind it was in Nadi's run is not read [unverified].
The other returns of the evening (16 switches, five of them "put into first
person" after a knockdown: 13410, 16313, 25142, 27216, 28366) read standing on
their first let-down line (19642 -1.4, 25150 -2.7, 26077 1.9, 27224 -0.9, 28374
-1.3) or printed none, the let-down within 10 units of the last line [R]; there
the old anchor was pulled to within 3 units on the first upright frame [D], so
the seated return is the one that fits "weit hinter mir". (16319's 105.9 is a
frame without the camera pass, below.)

**E, the fix**: `ReleaseBodyIk` now marks the lean to start over and forgets the
legs' memory (game/BodyIk.cpp). The first frame back, `ForgetLeanAfterGap`
(BodyLeanLogic.h) says what the old anchor would have held and forgets it; the
anchor starts at the hips and the standing let-down is learnt again from that
frame. Seated after a chair, the hips are under the head from the first frame.
New line, once per return, 24 a session: "Body IK: the lean starts over - the
body was away ...; its anchor: carried over the gap it would have held the hips
N units from under the head; the standing let-down S, this frame let down L".
An N of 10 or more on a seated return is the fault this removes; N near 0 on
every return would say the lean was not it, and the cause is still open.

**C, the cause** [R code, D size]: after the trunk is held, `StepBodyTorso` took
the chest's own twist out every frame - a turn about the vertical over the
three spine bones - on top of the pose the upright step had straightened. The
held trunk bows forward (the head 6.9 units ahead of the root, line 2024), and a
turn about the vertical swings what lies ahead of a joint to the side. A
positive turn swings it to the left (TurnAbout is right-handed; the first
frame's turn was +19.9 degrees, line 1732). So the head stood a little left of
the root every frame, and the placement, which hangs the root from the head,
stood the feet a little to the right: the head over the left leg. On a made-up
chain bowed 7 units forward, 19.9 degrees moves the head 1.8 units left
(body_upright_test) [D]. The twist on Nadi's held pose after the take is not in
the log (only the first frame's, before the take) [unverified]. A second thing
may add to the feel and is not changed: the harness idle's feet stand staggered,
the right one 7.3 back and the left 0.5 ahead of the root (round 5, measured on
Linux), with the head 6.9 ahead of the root - so the left foot is the one nearly
under the head [D from harness numbers; Nadi's stance not read].

**C, the fix**: with the trunk held the twist is the same every frame (the trunk
and the clavicles are held, so the shoulder line turns with the root). So it is
taken out once, as the pose is taken and before it is stood upright, and not
again each frame (`ChestTwistEachFrame`, BodyUprightLogic.h; the bones in
game/BodyUpright.cpp `TakeOutChestTwist`, moved out of `StepBodyTorso`). Before
the take, or with no take, it runs each frame as before. One per-frame pass of
three bone updates less while the trunk is held. New line, once per take: "Body
IK: the trunk as held - the chest's own twist of T degrees taken out before it
was stood upright; from the root, right and ahead: the head ..., the pelvis ...,
the right foot ..., the left ... - the head X right and Y ahead of the feet's
middle". X near 0 with the feeling still there points at the stance (the
stagger, Y); X clearly off 0 means something else still pushes the head aside.

**Tests**: body_lean_test - the forget after a gap (the anchor carried and said,
the standing let-down said, no anchor yet, a jump past the carry, hips that are
not numbers) and the chair's frames (as before the hips held 15 behind; now
under the head from the first frame, the standing let-down learnt again, and
followed down on standing up). body_upright_test - a bowed trunk twisted after
the upright leans left again; twisted first then stood upright, nothing aside;
the twist each frame only without a held trunk; the reading for the log (the
feet's middle, turned and scaled, no feet, a scale of no use). Written first
against stubs that kept the old behaviour: 8 and 7 checks failed; green after
(72 and 42 checks pass). The suite: 356 of 358 pass, the two Python tests that
need numpy fail as always.

**Found, not changed**: on frames without the camera pass the body is still
stood under the camera node as it is, not posed for the headset that frame.
After the knockdown of 15711 that node stood 9.2 units above the body's root on
every such frame: the first frames back (16319, the menu trace "cinema, camera pass=0"
from 16323) and each container's first frame (16423, 16514, 16605, 16696, 16788,
each with "held, camera pass=0") - the body let down 105.9 there [R]. Those frames
reach the headset as the held pair or the flat picture, and the lean puts its
anchor within 3 units again on the next upright frame [D], so it is not what
Nadi saw; why the node stays that low after a knockdown is not known.

**Open**: no run. `tools/hand-scripts/body-after-chair.txt` (written, not run)
sits on the Weye chair and stands up with the body shown, for the two new lines
and the body's bounds seated and standing. Headset: seated after a chair the
body under the head; back from a knockdown and from a mod's third person, the
same; standing, the head between the feet - read the take's line.

### Changed 2026-11-29 (unit tests; no run yet): the flicker, the legs in a jump, the body after a room step (Nadi)

Nadi in the headset, late run of 2026-11-28, DLL from 9ef7f22 (log `OBVR.log` of that
run, 18711 lines; line numbers below are that log's). Signed off: the body under him
after a chair, a knockdown and a mod's third person; standing, the head between the
feet. R = read, D = derived, G = guessed.

- F1: "außerdem hat der körper nun viel geflackert .. vll auch tracking verloren".
- F2: "die beine flackern frameweise wenn ich auf der stelle springe".
- F3: "wenn ich an mir runter schaue nach links ist der körper auf einmal ein IPD
  sprung weiter links, selbes für rechts".

**What it was not.** The lean's restart of 2026-11-28 (`ReleaseBodyIk` forgets the
lean and the legs on every frame the body is not shown) does not fire in normal play:
the log has 17 "Body IK: the lean starts over" lines, each beside "Body: the engine's
head tracking given back / stopped", which is logged on every change between shown and
not shown, and each at a load, a conversation or a view switch (7813-8007, 9644-9732,
10018-10213, ... 18296-18312) [R]. Both eyes get one pose: the single pass draws the
world once for both eyes (render/SceneRenderHook.cpp `RenderSinglePassFrame`; every
frame of the run "OBNG took the eyes ok", 0 refused, 1609 ... 18540) [R]; the camera
node hangs under the world root (1482), so the cyclopean camera's step back from the
first eye is a world vector [R]; the near plane stayed 4.0 all run (1492, one line of
six possible) [R]. The let-down never moved 10 units between frames in normal play
(11 "Body: let down" lines, all at a view switch or a load) [R]; smaller moves are not
logged [unverified].

**F1, the cause** [R log, R code, D effect]: the right controller was lost and found
91 times in the session (0 for the left; the short session before it: 8), each loss
right after "Poses: the right hand from its pose at the moment of asking - this frame
has no render pose for it": SteamVR gave no valid pose for the right controller,
neither the frame's render pose nor the pose asked for at once
(vr/OpenVRHandPoses.cpp `HandDevicePose`). On such a frame HandMode has no arms
(`armsValid` follows the right controller, vr/HandMode.cpp), so the camera pass pins
neither hand (`g_handArmsWanted`): the first-person arms go back to the animation's
place, both of the body's arms are left to the body and collapsed (HideArms), and the
body's own hand models are shown again. The log shows it at the first loss: 2064 the
right controller lost, 2069/2070 "the right arm left to the body", "the left arm left
to the body", 2073 tracked again, 2076-2078 the body's hands hidden again (the same at
2156-2165 and 2185-2193) [R]. So every loss was a frame (or several) of both arms
gone and back: a flicker of the upper body at each of the 91 losses [D]. Why the
controller drops is SteamVR's or the hardware's [unverified]. Also in that log:
interleaved reprojection 54 times by line 9619 (3530 frames at half rate) [R]; half
rate makes near things judder and may add to what was seen [G].

**F1, the fix**: a controller that was tracked keeps its last pose through a short
loss - in the room, standing still (no velocity), its buttons as they were - and is
let go after `kHandDropoutHoldSeconds` (vr/HandDropoutLogic.h, applied to each hand
as the frame reads them, camera/hands/HandDropout.cpp, from `ReadFrameHeadAndHands`,
after a hand script or a recording took the hands). Nothing downstream sees the loss:
the arms, the pins and the body's arms go on. The hold, 0.5 s, is **estimated**: the
log says how often the controller was lost, not for how long (its lines carry no frame
numbers; one loss, 4024-4111, spans dozens of 2D-pass lines, a few tenths of a second
[D]). New lines settle it: "Hands: the right controller lost for N frame(s) (M ms) and
back - held at its last pose all through (loss K of the session)" and "Hands: the
right controller still lost after N frames (M ms) - its pose held that long, let go
now" (40 a session). The old "Hands: right controller not tracked" line now comes
only for a loss past the hold.

**F2, the cause** [R code, D effect]: a jump on the spot asks no step of the legs
(no direction bits), so `feetStand` held and the feet stayed planted
(game/BodyStepLogic.h). The jump lifts the player node and with it the animation's
feet; the plant's lift-off rule put a foot down again at the animation's place each
time it had risen more than `kFootLiftOffUnits` (10) over the plant - in the air -
and held it there until the next 10 units: up and down, the feet jumped 10 units and
more every few frames, and the landing left them up to 10 units over the floor.
Measured on a made-up jump (300 units a second up, 686 down): a foot's target moved
9.75 units more than the body in one frame (body_step_test, before the fix). The
log's jumps: the controller's state 2 then 0 at 6598/6599, 6627/6628, 7784/7786,
8117/8118, 8125/8126, 8891/8892 (12 lines, the bound) [R]; the legs in them are not in
the log [unverified]. The let-down switching frame by frame is not seen in the log
(above).

**F2, the fix**: the camera pass reads the character controller's state once for the
feet (`NotePlayerStance`: `KickAirborne`, jumping or in the air) into
`BodyFrame::airborne`; while it holds, and on the landing frame, each planted foot is
carried with the body's root as placed (`StepPlantRoot`, the root's move since last
frame), no step begins and the lift-off is no reason to plant again; a teleport in the
air (40 units across) is still taken at once. The legs keep their take-off shape under
the body; on the ground the plant goes on from where the body set it down. New line at
each landing, 24 a session: "Body IK: a jump - the planted feet went with the body for
N frames (its root up to H units over the take-off); the right foot set down X units
across and Y up from the animation's place" - X and Y near 0 is the carry working; Y
past 10 would be planted again at once (a pop).

**F3, the cause** [R code, R log, D effect]: the lean's hip anchor was carried with
the player node (`CarryLeanAnchorWithPlayer`), on the assumption that whatever moves
the player moves the head with it. The room follow (vr/RoomFollowLogic.h) does not: once
the neck leads the player by RoomScaleStart (2 units) it walks the whole lead in one
frame, and what the step achieved is taken off the camera's offset - the player moves,
the camera and the head stay. The log's steps: 2.3, 4.5, 2.1, 2.0, 2.0 units
(1870-1980, "RoomFollow: the room's step -2.4 -3.8 ...") [R]. Carried with the player,
the anchor went the step's way under a still head, the hips with it as far as the lean
holds them, and then slid back as the anchor was drawn back under the head: a jump of
the body of 2 to 4.5 units towards where the head had gone [D]. Looking down at oneself
to the left moves the neck to the left past 2 units - the jump to the left; to the
right, to the right [D]. The measured IPD of that run is 4.4 units (1609: the second
eye's offset -4.048 1.765 0.081) [R]: the size Nadi named. On the made-up frames
(body_lean_test, before the fix) the drawn hips jumped 2.99 units in the frame of a
3-unit room step.

**F3, the fix**: the anchor is carried in the room - the tracking space placed in the
world, the cyclopean camera over the head's pose in the room, the room the controllers
and the mirror stand in (vr/MirrorRoomLogic.h `MirrorRoomOf`; the head noted where the
hands are read, camera/hands/WorldHands.cpp, for game/BodyRoom.h `TakeBodyRoom`). The
game's moves (the stick's walk, a slope, a push, a snap turn) move the room and carry
the anchor as before; a room step does not (`CarryLeanAnchorFrame`, BodyLeanLogic.h).
A frame without a noted head on both ends carries with the player as before. The
mirror's log of the same run reads the room still from frame to frame while standing
("the room carried the glass 0.00 units a frame mean, 0.00 most", 2898-2997) [R], so
the room adds no jitter of its own there. New lines: once, "Body IK: the lean's anchor
carried in the room ..."; at each frame the two carries part by 2 units or more (24 a
session), "Body IK: the player moved N units against the room this frame (a room
follow's step under a still head) - the hips' anchor kept in the room ...". Such a
line at a look down with no jump seen is the fix working; a jump still seen with no
such line means something else moves the body.

**Tests** (written first, red on the old behaviour, then green):
- body_step_test: a jump frame by frame (no foot target moves more than the body, the
  feet keep their place under the body in the air, on the floor after the landing, no
  step), taking off with no plant, carried rather than put down at a tucked foot, a
  teleport in the air, no root read, a landing on a ledge, the input's root and state.
  Red: 5 of 52 checks failed (the worst pop 9.75 units); green: 52 of 52.
- body_lean_test: a room step and a stick's walk frame by frame (the drawn hips' worst
  move past the head's own: 2.99 units before, 0.06 after - the anchor's glide back),
  what the two carries put apart, the fallback to the player, neither, no anchor, a
  quarter turn of the room. Red (the room carry stubbed to the player's): 3 of 80
  failed; green: 80 of 80.
- hand_dropout_test (new): a loss of three frames held at the last pose with its
  buttons, still, back on its own pose; a loss past the hold let go once; never
  tracked; a time of no number. Red (no hold): 10 of 13 failed; green: 13 of 13.
- The suite: 362 of 364 pass; water_visual_harness and grass_flicker_map need numpy
  and fail as always.

**Cost per frame**: one more read of the controller's state is not added (the read the
swim check made is shared); two vector differences for the plant; one 3x3 product for
the room; the dropout's copy of a hand pose only on a lost frame. No allocation, no
file I/O, logs bounded.

**Open**: no run. `tools/hand-scripts/body-jump-lean.txt` (written, not run): three
jumps on the spot and a head 6 cm left and right looking down, for the new lines and
the body's bounds. Headset: the arms through the controller's losses, the legs in a
jump on the spot, a look down to each side - and read the new lines. The dropout's
hold is an estimate until its lines are read.

### Changed 2026-12-03: the arms gone in a conversation and its barter (Nadi, Windows headset 2026-12-03)

Nadi: "in dialogen und inv verschwanden auf einmal meine arme. fix." His OBVR.log (main 84b2b53c)
[R]: at each of the four conversations (5513, 7271, 8417, 9849) "Hands: menu Dialog (0x3F1) - the
hands stay - pinned and drawn as in the world", and in the same frames "Body: the engine's head
tracking given back to the player" (5506, 7265, 8411, 9843) - the body went - and at each close
"Body IK: the lean starts over - the body was away" (5713, 7435, 8885, 10003). The barter at 8572
("a merchant's barter opened over the dialogue", the list of the merchant's goods and the
player's - an inventory) lies inside the third of them. In the F1-F4 inventory the body stayed
(no such lines around 2343-3115, 3223-3520, 3720-3830, 4026-4755, 5820-6496, 6616-7132,
7895-8327).

Why: `camera::MenuTakesTheBody` named the Dialog and Persuasion menus (2026-10-28: "their camera is
the engine's and stands elsewhere"), and `BodyAwayForMenus` asks every entry of the stack - so the
conversation and every menu over it (the barter, a box) took the body while the hands stayed. With
the body went the only arms drawn: [Hands] HideArms hides the first-person ones, the body's arms
reach the hands (BodyIk). The 2026-10 reason no longer holds: the camera's base is held at the eyes
for a conversation, zoom or not (CameraHook "Dialogue view", since 2026-10-07), and the menu frames
build on what the last world frame was (since 2026-11-28).

Fix: the race menu alone of those takes the body (its face view is the engine's camera);
`BodyAwayForMenus` no longer takes the engine's dialogue camera call either (it went on through a
conversation's first frames - flicker-inventory PB-2's per-frame boolean, now gone from the body's
decision). Outside Full VR or with HandsInMenus off every menu still takes it.

Tests: body_in_conversation_test, frame by frame through the conversation as his log had it (the
approach, menu mode with the stack read empty, the Dialog menu with and without the camera call,
the barter, a box over it, back, persuasion, closed): before 8 of 12 frames with the body away
while the hands stay, after none; the Esc menu over a conversation and the race menu still take it,
the setting off and outside Full VR too. frame_logic_test's rows for the old rule changed with it.

Harness: tools/hand-scripts/arms-in-menus.txt (Rohssan's shop: the world, the F1-F4 inventory on
the tablet, the conversation, its barter, a box over it, back) with films.
- Before (main 84b2b53c, plugin ac20ceda830e0252): 20261203-152904-slot1 FAIL - "Body: at the mark -
  shown" at the 7 marks outside the conversation (world and the F1-F4 inventory: both arms reach
  their hands), "away for the menus" at talking, barter, box, box-answered and back-in-dialogue
  while "the hands shown, pinned 1"; the film rec-world shows the robed arms and hands, rec-talking
  neither. In rec-inventory_closed (the A that opens the conversation 1.0 s after the mark) the
  hands and arms are in the lower third up to frame 72 and gone from frame 73 to the film's end (72
  frames; the share of sleeve and blade pixels there 2.0-2.4 % before, 0.7-0.8 % after) - the
  "auf einmal".
- After (plugin b8c9f4a2c27e83ba): 20261203-153259-slot1 PASS - "shown" at all 12 marks, both arms
  "reach its hand" at talking, barter, box, box-answered and back-in-dialogue as in the world, the
  player's head tracking kept stopped ("tracking 1, stopped 1"). rec-inventory_closed: no frame
  without them (the share 2.0-2.2 % on every frame); tools/film-flicker.py finds no one-frame flash
  in either run.
- Films, 1/10 speed, before beside after: artifacts/arms-inv-1203/ in the main checkout
  (dialogue-opens-before-after-slow10.mp4, barter-before-after-slow10.mp4).
- Not verified: the headset. The stand-in runs at a steady 72 Hz with no controllers of its own;
  how the body looks under a conversation's panel and the NPC's eyes on it is the headset's to say.
  Seen in the before films: with the harness's robe (--clothed) no hand was in the picture either
  once the body went; why the robe's first-person hands were not drawn then was not read. With
  Nadi's gauntlets the first-person hands stayed (his log: "Menu near shapes: first person - Hand
  under Hand (0001C6D6)" in the conversation) - hands without arms.

### Fixed 2026-12-03: the rest of the transposes taken for inverses (the race's build, after the NPC fix 01ed49aa)

What the engine does [R] (~/Projects/OBNG/knowledge/actor-race-build.md): `Actor::Update`
(0x00603CA0) sets an actor's 3D root to its heading turn times diag(weight, weight, height) of its
race every frame (`TESObjectREFR::MultipleMatrixByRace` 0x004D7C50); `PlayerCharacter::Load3D`
(0x00667BE0) gives the first-person skeleton the same diag once, under the node the camera turns.
So every third- and first-person bone's world matrix is M times a rotation, M the build in the
world's axes (game/ActorBuildLogic.h). For an Imperial M is the identity; Nadi plays one.

Every transpose in the code was looked at (`Transposed`, `TransposedTurn`, the hand-written
`data[c][r]` products, "the transpose of"). Fixed - each a matrix that carries the build, now its
true inverse (`InverseMatrix`):

- **The kicking foot** (BodyIkLogic.h `FootWithShin`): the calf's world inverted by its transpose,
  so the foot turned with the shin kept the build squared (determinant 1.21 on an Altmer against
  the shin's 1.00, measured below). Now the foot's angle to the shin is the animation's and its size the
  shin's. The log line "Body IK: the kicking foot turned with its shin - the shin's size / NOT THE
  SHIN'S SIZE" (game/BodyStep.cpp `KickedFoot`, at most six a game) says which.
- **Two hands, read before the pins** (vr/TwoHandLogic.h `VanillaGripFrom`, `BladeInHand`,
  `AxialReading`, `InNodeFrame`; camera/hands/TwoHands.cpp): the game's own left-hand grip, the
  blade's line in the hand and the handle's measure are read from the animation's first-person
  bones, which carry the build; the transpose read them with the build squared. The grip line
  ("the game's left hand on the two-hander read ...") now also gives the weapon node's
  determinant: the build the first-person skeleton carries at that moment.
- **Half-swording's poses** (vr/HalfSwordLogic.h `RelativeTo`): a parent read from the bones (a
  hand not pinned this frame) may carry the build.
- **Two log readings**: the hip weapon's place in the pelvis's axes (game/KeptOnBody.cpp, now
  game/NiMath.h `PointInFrame`) and the palm on a taken torch or bow (camera/hands/Grab.cpp).

Looked at and left: the twist bones (game/ArmTwistLogic.h - a product of the skeleton's own
locals, and the solve's forearm: rotations), the left hand on the handle (`LeftHandOnHandle` -
two bones of one skeleton, the build cancelled), the drop's carry (controller poses), the
camera, view, laser, mirror and Havok sites (rotations of OBVR's own or the engine's camera), the
reach box (objects and doors: no race - `GetOrientation` 0x004D7AF0 lays it on NPCs only), the
hand-fit probe (debug, pinned hands), the weapon rest (locals). The cut marks (game/CutMarks.cpp) took the actor root's transpose (`IntoFrame`) for the decal's turn;
the engine's decal (0x0056ECD0, 0x0056D9E0) builds its frame from the direction as passed and applies it
to world positions, so that was wrong for every turned actor, build or none (2026-12-03, cut-mark-turned.txt:
the turn logged "in its root's frame" differed from the world's by up to 3.1 rad at heading 135, Imperial
and Wood Elf; unturned equal). Now the world's turn, no root read (tests/CutMarkTest.cpp TestTurnedActors).

Open, a decision (not built): the body IK writes its solved bones as rotations - the arms' upper
arm, forearm and hand, the legs' thigh and calf (BodyIkLogic.h `SolveLimb`: orthonormal frames,
written with the parent's true inverse, so the bone's world is the rotation) - and so drops the
build there: for a non-Imperial the IK'd limb is drawn at the base race's size beside a trunk
with the build, and its joints stand at lengths measured in the built pose (an Altmer's arm up to
10 % longer than its mesh along it) [R the code, D the numbers]. The pinned first-person hand
drops the first-person build the same way, which is right for VR (that build is in the camera's
frame). The walker grip
had the same and is fixed (below). For the body the cure is the walker grip's - solve in the
actor's unbuilt frame, lay the build back (game/ActorBuildLogic.h) - but the body's forearm then
meets the pinned first-person hand (no build) at the wrist with a 5-10 % different cross-section
on a non-Imperial [D], where now it matches and the elbow does not. Which seam to keep is the
headset's question.

The walker grip (game/WalkerGrip.cpp, WalkerGripLogic.h `SolveGripArm`): the walker's arm is now
solved in its unbuilt frame and laid back with its build, so the holding arm keeps the walker's
size (Walkers' people are Imperials, Redguards, Nords, Orcs, Wood and Dark Elves); its right axis
is made unit (the root's first column carries the weight). The "holds the player's arm" line says
"keeps its size" or "CHANGED SIZE" with the determinants. No harness run: the walker scenarios
need Walkers' INI changed in the game folder.

Tests, written first and run against the old arithmetic (the same tests on a tree with the
transposes): 44 failing checks, every one a male Wood Elf, a male Nord, an Altmer or a female Dark
Elf, none an Imperial (body_ik_test 6, two_hand_test 21, half_sword_test 3, rotation_test 9,
walker_grip_test 5); with the fix all pass, the suite 384 of 384 plain and under ASan and UBSan.
The Imperial cases equal the transpose's within float rounding (1e-6; the walker's solve bit for
bit).

Harness (Linux, headless, `--no-steamvr --parallel --plugin`), `race-build-tall.txt` (new: a kick,
then the Iron Claymore drawn and taken with both hands), the old arithmetic with the new log lines
(before) and the fix (after):

| Reading | Altmer before | Altmer after | The woman (no build), after |
|---|---|---|---|
| the run | FAIL 20261203-195722-slot2 | PASS 20261203-195901-slot2 | PASS 20261203-195906-slot3 |
| the kicking foot's determinant, the shin's, the animation's foot's | 1.2100, 1.0000, 1.1000: "NOT THE SHIN'S SIZE" | 1.0000, 1.0000, 1.1000: "the shin's size" | 1.0000, 1.0000, 1.0000 |
| the first-person Weapon node's determinant at the grip's read | 1.1000 | 1.1000 | 1.0000 |
| the handle measured: pommel below the right palm, tip above the node | 18.7, 89 | 16.4, 79 | 16.4, 79 |
| the left hand took the handle: below the right palm (closed at, off the line) | 15.1 (-15, 8) | 12.7 (-13, 6) | 12.7 (-13, 6) |
| the left palm drawn on the handle (wanted) | -14.6 (-15.1) | -12.7 (-12.7) | -12.7 (-12.7) |

The woman's before run (20261203-195727-slot3) read as her after run, but for the game's own grip
("its palm 6.2 / 6.4 units below", "7.0 / 5.7 from the axis"): that read takes whichever frame of
the idle passes and varies by a unit between runs, so it is no measure here. The eye pictures
(`race-build-tall-pictures.txt`, looking down at the kick; 20261203-200034-slot2 before,
-200039-slot3 after): the trouser leg the same pixel for pixel, the foot drawn larger before. Most
of the squared build lies along the line of sight when looking down, so the picture shows less of
it than the determinant does. Pictures and logs in the main checkout's artifacts/race-build-1203
(not in Git). Not run: SteamVR, Windows, the headset, a walker.

## 2026-11-19: the stump's stand-in bones crashed the engine - fixed

The forearm stump and the glove elbows (game/ArmStump.cpp) put static nodes of OBVR's into the
"Arms" skin's bone list, with no parent. The engine's 0x007E4960 picks a random bone of a skin
and reads its parent's world position without a check: a Quest 2 tester crashed there twice,
in a guard's arrest talk (Oblivion.exe+3E4A11 reading 00000088, the bone inside OBVR.dll's
image, the "Arms" shape in `edi`; docs/controls-spec.md, "Beta 9 reports", C). Every stand-in
now has a stand-in parent at its place (game/FakeBone.h, `PlaceFakeBone`); fake_bone_test. Not
run in the game: the effect that makes the engine read a random bone is not known, so there is
no scenario that provokes it yet.

## State-change audit (2026-11-28)

Checked against `D:/Modding/claude-md-state-changes.md` ("State changes without glitches or side
effects", P1-P8 and its verification section). Code read on origin/main 5214464 (all file:line
below are origin/main's), nothing run. R = read, D = derived, G = guessed. The kept-on-body
copies, the hip sheath hidden for a shoulder-kept one-hander and the place circles are in
holding-objects-spec.md, "State-change audit".

Findings:

1. **Head cull: complies, with one gap** (P8, both eyes). The hidden bit is set where the head
   is collapsed (game/PlayerBody.cpp:162-165). It is taken off in AfterWorldRender, after both
   eyes' passes and after the mirror's render (camera/CameraHook.cpp:7750-7756;
   render/SceneRenderHook.cpp:339, 443, 583). Only bits this code set are touched
   (HeadCullLogic.h). The gap: AfterWorldRender runs only for a world render (renderedTexture
   null). On a frame where the body step ran but no world render followed, the bit stays on
   until the next world render, so a texture render in between (the inventory figure, a save's
   picture) could draw the player without a face. [R the calls; D the gap; whether such a frame
   exists was not checked] Fix: also release the bit at the next frame's start, and before any
   texture render.
2. **The body is shown or hidden from a per-frame boolean** (P3). `wanted` combines the menu,
   a pending dialogue camera, awayForDialog, `body.visible` and the camera node, fresh each
   frame (CameraHook.cpp:7307-7356). There is no explicit state and no hysteresis, so one frame
   of `DialogCameraCallPending` hides the whole body for that frame. [R; D; a flicker was not
   seen] Fix: an explicit Shown / Away state with entry and exit conditions and a log line on
   each change.
   (2026-12-03: the pending dialogue camera and awayForDialog are no longer part of it - a
   conversation keeps the body, see "Changed 2026-12-03" above.)
3. **The arms' rest takes over after half a second** (P5). Until the rest is taken, the roll
   is measured from the animation's frame; afterwards from the rest ("Before the rest is taken
   (the first half second, IKTorso off) the animation's frame as before", line 1189). At the
   hand-over the forearm twist can jump once. [R spec; D the jump] Fix: blend over a few frames
   at the hand-over, and read `tools/drawn-arm-flicker.py` on the first traced frames after a load.
4. **Already recorded, still open** (P4, P5):
   - "the arms shake as a weapon is drawn" (line 1105; parts fixed 2026-11-18, line 1151,
     headset open). [R]
   - "the body gone under a menu with the world running" (line 1201: unit tests only, no run).
     [R]
5. **Complies: body and sheath writes stay for the whole frame's draw** (VR both eyes). Every
   bone and sheath write is held through both eyes and the mirror's render, then given back
   once (game/BodyIk.cpp:1410-1427, called from AfterWorldRender). [R]
6. **Mirror head (belongs to mirror-spec.md)** (P8). The head is shown for the mirror's render
   alone and hidden again in reverse order: the true transform, the FaceGen bits lifted, stale
   skin stamps; after the render, stamps, collapse, bits (render/MirrorGlassPass.cpp:404-406;
   game/MirrorHead.cpp:150-195). The bracket is unconditional around `RunMirrorWorldRender`, so
   the set/reset holds. [R]
7. **Mirror with depth on, taking turns over budget (belongs to mirror-spec.md)** (VR, P4).
   While the pass is over `MirrorBudgetMs`, each eye's reflection is renewed every second frame
   and the other eye keeps its older picture (mirror-spec.md 14.4). Moving things in the mirror
   are then a frame apart between the eyes. [R; G whether it shows] Fix: if it shows in the
   headset, fall back to one picture for both eyes (MirrorDepth 0's path) instead of taking
   turns. Complies: turning depth on keeps the left picture in both eyes until the right one
   exists (14.5). [R]

Not verified:
- Nothing run. No frame-by-frame record across a menu or dialogue opening (body shown / away
  per frame), and nothing across the arms' rest hand-over.
- The head cull gap (finding 1) and the mirror's eyes taking turns (finding 7) were not seen in
  a picture.
- Not stressed: low frame rate, quick menu open/close, a load during a draw.
- game/FirstPersonHide.cpp (which arm shapes are hidden in first person and when the walk runs
  again after an equip) was not audited per frame.


## The wrist that stayed twisted until a load (2026-12-04)

Report (Nadi and a tester, "for a long time"): sometimes the left wrist is badly twisted and stays
so until a save is reloaded.

- [R] SolveArm carries the hand's roll on the forearm from frame to frame, the short way on
  from last frame's (UnwrapAngle), the memory held at about 299 degrees (HoldForeRollMemory);
  only a frame the arm does not follow (a load does that) forgets it. Since d465fafa
  (2026-10-12).
- [M, harness logs] after a 180 degree head turn (obng-popin-probe.txt, Windows, 2026-12-04;
  also 2026-12-01 obng-profile-anvil-harbour and tower runs): the left hand's roll from -74.6 to
  -369.7 degrees, the forearm -108, its twist bone -216, and there it stayed for the rest of the
  run; the right arm the same way at another turn (+326.8).
- **Cause [D]:** a jump of about half a turn in one frame (the elbow switching sides, a
  tracking jump) was taken the short way like any wrist roll; landing on the wrong side, the
  memory ran into its hold, and every frame after came back to it: the wrist twisted most of a
  turn with the hand at rest. Why the report is about the left more than the right is not
  settled [G].
- **Fix:** `ContinueForeRoll` (game/ArmMemory.h, fore_roll_continue_test): a step over 45
  degrees in one frame is a break and the roll starts again from the raw one; and the roll is
  kept within a half turn of `foreAnchor`, the raw roll as the arm began to follow (the hand as
  it is held) - past it, the same pose a turn nearer. A twist bone can then flip only at the roll
  opposite the hand's hold, which no wrist reaches. Tried first and not enough [M]: the break
  alone at 100 and at 45 degrees - the head's turn swept the left arm round in small steps to
  +269 and +243.
- **Harness [M]** (obng-popin-probe.txt's eight 180 degree head turns, Windows, the stand-in):
  before, five runs alike - the left held -364 to -371 degrees in 15 of 49 lines, the right
  326.8 to 345.9 in 13; the break at 100: the right clean, the left at +243/+269 in 6 lines; at
  45: the left at +243.4 in 3 lines, freed later; anchored (20261204-220813): the left -35.5 to
  -74.6, the right 21.7 to 33.4 in every line. Not seen in the headset yet.
