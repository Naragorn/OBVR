# Holding objects in the hand

Status: **parts 1, 2 and 4 built (2026-09-26), untested in a headset.**
Parts 3 and 5 are proposals. Addresses are Oblivion.exe 1.2.0.416.

## The problem

A grabbed object floats over, in front of or inside the hand, "like a
magician" (tester, 2026-09-26). Three causes:

1. **The hand does not close.** The first-person finger bones take whatever
   the animation gives them, usually an open hand.
2. **The wrong point goes to the wrong place.** The engine pulls the point
   of the object that the grab's ray touched towards a target. The target
   was the controller's tracked origin, which sits on the tracking ring above
   the fingers, not in the palm.
3. **The object hangs and lags.** The engine's spring pulls one point and
   holds no rotation. The object dangles from the touched point, swings, and
   trails a moving hand. It does not turn with the wrist.

## How the engine holds (read in the disassembly)

- **The spring.**
  - The grab's spring is a `bhkMouseSpringAction` (RTTI vtable 0xA3D524,
    wrapper built by 0x0047DE90 at 0x0066D84C).
  - It is stored at player+0x574; the grabbed reference is at +0x578, the
    mode at +0x57C and the distance at +0x584.
  - Its creation info carries the body, a **pivot in body space**, a target
    in the world, damping 0.5 and a maximum relative force.
- **The pivot is the ray's hit point**, turned into body space
  (0x0066D7D8..0x0066D828: hit minus the body's translation, times the
  transposed rotation).
  - With no ray hit the pivot is the body's own position (0x0066D4BC).
  - The grab's start is aimed at the laser's pick hit (AimAtSource), so the
    pivot is the point the laser touched.
- **Each frame** the update (0x0066D930) writes one thing, the target
  (0x00605DC0 → 0x008B8A10 → hk+0x30). Strength and damping are fixed at
  creation.
  - It releases the grab when the pivot gets too far from the target (a
    compare against 96.0 at 0xA73DE0, scaled by 6.999).
  - **The spring has no rotation target**, so no setting of it can make the
    object turn with the hand.
- **Target arithmetic.** The target is the first-person camera node's world
  translation plus the player's forward times +0x584 (the added constant at
  0x00A2FC68 is 0.0). OBVR swaps the rotation and the distance so that this
  lands on a point it chooses (`camera::GrabHoldTarget`).
- **Scene side.**
  - A reference's scene node is at TESObjectREFR+0x3C (vtbl+0x154, 0x00422DE0,
    returns it), its base form at +0x1C, and the form's type byte at +0x04
    (xOBSE GameObjects.h, GameForms.h).
  - The node's world bound radius is at NiAVObject+0x2C.

## The five parts

### 1. Grip pose while holding — built

While the engine holds something (the mode at +0x57C set, the grab key
down), the fingers of the hand that grabbed close:

- Every node under that hand's bone whose name contains "Finger" is a
  finger link. They are found by name, not from a list, and logged once.
- Each link is turned about its own z by `[Hands] GripCurlDegrees` (default
  45, settings row "Grip curl"), on top of the rotation it had when the hold
  began. The thumb (the "Finger0" links) turns half as far.
- When the hold ends, the links get their old rotations back.

Code: `game::HandGrip` (`HandGripWanted`, `FingerCurlDegrees`,
`CurledAboutZ`, `StepHandGrip`). Tested in FrameLogicTest.

- The axis: each link bends about its own z. This was an assumption at
  first (3ds Max Biped's finger axes). It was measured on 2026-09-28 in the
  game's own fist animation (part 1b): +z closes the hand.
- **Limits.**
  - One pose for every object: a pen and a pumpkin get the same fist
    (part 5).
  - Fingers go through the object where the pose does not fit it.

### 1b. Fingers that follow the controller — built, not yet seen running

With nothing held, each finger of a hand follows the controller's finger
(SteamVR's skeletal summary, the curls the fist gesture reads):

- 0 is the game's open hand, 1 the game's fist, and each link in between is
  blended. Both poses are the game's own local rotations, read with pyffi
  from `_1stperson\idle.kf` (open) and `_1stperson\handtohandidle.kf`
  (fist) on 2026-09-28. The left hand is the right's mirror image, x and y
  negated, as the files have it.
- The measurement also settles part 1's assumption: in the game's fist
  every link is turned about +z from the open hand.
- The order of precedence (`game::FingerPoseFor`):
  1. an object the engine holds for that hand closes it (part 1);
  2. otherwise the tracked curls, when `[Hands] FingerTracking` is on
     (default on, settings row "Finger tracking"), the device gives curls,
     and the hand holds nothing of its own;
  3. otherwise the animation.
- "Holds something of its own" means a node under the hand bone, other than
  a finger link, that carries a child: the drawn weapon's "Weapon" node, the
  "Torch" node. That hand keeps the animation's grip on the handle. The
  first transitions are logged per hand. A node hidden by the cull bit holds
  nothing (`game::HandChildHoldsItem`, since 2026-11-26, below).
- **Bug, 2026-11-26: the left hand stopped closing and tracking after a
  charged spell.** Nadi's Windows run (14:09-14:44, 8095bfd): "konnte ich die
  linke hand nicht mehr zumachen, finger tracking ging auch nicht mehr".
  - Cause [read in the code, shown in the harness]: the charged spell's orb
    (`game/SpellOrb.h`, since 2026-11-23) is a copy of the spell's model hung
    on Bip01 L Hand. Between charges it stays there, hidden by the cull bit.
    `HandHoldsItem` counted any node with a child under the hand, hidden or
    not, so from the first charge on the left hand "held"
    `MagicEffects\Fireball.NIF` and `FingerPoseFor` gave the animation: no
    fist, no tracking, until the game was loaded again. The bow bypasses the
    check, so the bow hand still tracked. The right hand has no orb.
  - In his log [read]: the first orb at line 18493 ("Spell orb: the spell's
    model made for the casting hand"), the fireball spells around 18484-19095.
    The line that would have shown the hold ("the left hand holds ...") had
    used up its budget at line 8584, so the moment is derived, not logged. His
    grip and curls kept arriving (his bug replay of 14:37:50: curls valid on
    every frame, a full fist read in its first 2.5 s).
  - Not reproduced by the replay alone: played on his autosave of 14:36 the
    left fingers tracked - a load rebuilds the skeleton and the orb is gone.
  - Fix: a hidden child is no held item (`HandChildHoldsItem`, finger_test
    every combination). The game's own holders are not culled: a torch or
    bow leaves the hand by its model going. A hand script's mark now logs each hand's finger pose
    ("Hands: at the mark ... - the left fingers follow the controller").
  - Harness `tools/hand-scripts/spell-orb-fingers.txt` (Flare charged and let
    go, then the left hand curled and opened): Linux
    headless, no SteamVR, 2026-11-26. Old DLL 7bc5f795 (main ae3afdc): FAIL
    (20261126-213502-slot1) - "the left hand holds nothing of its own" once,
    never again after the orb went, no "follow the controller" at the fist.
    The same code with a probe line on each finger pose change (213655-slot1):
    tracked until the orb was made, then the animation's pose with
    "holdsItem 1", for the rest of the run, while the fist was read
    ("the left hand made a fist (curls 1.00 ...)"). Fix (baf3443b): PASS
    (213558-slot1): "holds nothing" again at the orb's hide, the left fingers
    follow the controller at after-cast, fist-after-cast and open-after-cast.
    Filmed with `--record 1.5` (old 214300-slot1, new 214401-slot1, hand
    turned and centred): the fingers point away from the eye, so the films do
    not show the fist either way - the log lines are the evidence.
  - Open: the headset.
- **Changed 2026-11-26 (the tester said yes): the fingers follow the controller
  while a spell charges too.** The orb is never a held item, shown or hidden
  (`game::HandChildHoldsItem` takes `spellOrb`, set by `game::IsSpellOrbNode`
  for the node `game/SpellOrb.cpp` owns). Everything else `HandHoldsItem`
  gates - the torch's and the bow's "Torch" node, the weapon - reads as before.
  - Unit: `finger_test` every combination of the five inputs.
  - Harness `spell-orb-fingers.txt` (now also a fist at the charged mark),
    Linux headless, no SteamVR, 2026-11-26. Old DLL (the deployed one, md5
    28c95223): FAIL, 20261126-221341-slot2 - the orb shown counted: "the left
    hand holds ... Fireball.NIF - its fingers stay as the animation has them",
    "holds nothing" twice, no "follow the controller" at the charged-fist mark.
    New DLL: PASS, 20261126-221453-slot2 - "holds nothing" once, the fingers
    follow the controller at the charged-fist mark and after the cast. Not
    filmed: the fingers point away from the eye in the harness, as above.
  - Open: the headset - whether the fist during a charge looks right with the
    orb in the palm. [guess]
- When OBVR lets go, a link gets the animation's rotation back, unless the
  animation has written it since.
- The first tracked frame logs the index finger's first link as the
  animation left it, next to the table's open hand and fist. It is a
  constant in both files, so one of the two should match to about 0.003.
  That is the check that the quaternion-to-matrix convention is the
  engine's.
- Code: `game::HandGrip` (`FingerPoseFor`, `FingerLinkOf`, `RotationOfQuat`,
  `BlendQuat`, `TrackedLinkRotation`, `StepHandFingers`, `HandHoldsItem`).
  Tested in finger_test. Scenario: `tools/hand-scripts/finger-tracking.txt`.
- Seen in the headset (the tester, 2026-09-28): open hand, fist, single
  fingers, the sword hand keeping its grip, the grab. The bow hangs on the
  left hand's "Torch" node (harness log), so the bow hand keeps the
  animation.
- **The thumb, joint by joint** (the tester: on an Index the thumb was
  either straight or folded into the fist, "wie ist das in alyx"). The
  summary has one thumb curl, and on an Index a thumb on any button reads
  as a fist's thumb. Now each thumb joint comes from the full skeleton
  (`vr/ThumbPose.h`): SteamVR's bone rotations with the controller's range
  of motion, measured as a share of the way from SteamVR's open hand to
  its fist (`GetSkeletalReferenceTransforms`), per joint, and the game's
  thumb links (Finger0, 01, 02) blended each by its own joint. Without the
  skeleton the thumb follows the summary curl as before.
  - The harness (`tools/hand-scripts/thumb.txt`, the new `thumb` command)
    shows three distinct thumbs: lifted (a thumbs up), its base turned in
    with the rest straight, and across the fingers.
  - **Not yet known:** what an Index actually reports for a thumb on A, B,
    the stick or the trackpad. The log says it (`OpenVR input: right thumb
    joints ...`, the first 80 changes) for tuning after a headset run.
  - A sideways turn of the thumb that does not lie on the open-to-fist path
    is dropped: the game's hand has only its two poses to blend between.
    So the OK sign can only be approximated.
- **Solved, not in OBVR (the tester, 2026-09-28): the left little finger
  stayed straight.** It works once the hand sits closer to the controller
  ("musste näher an controller ran"). The fist's limit is now a settings
  row, "Fist at" (docs/controls-spec.md 4.3), for a hand whose fingers read
  low. The finding as it was: whatever the hand does on the controller ("der linke kleine
  finger/pinky bleibt immer gestreckt egal wie ich den controller
  berühre"). The tester's own guess is old controllers. Nothing settles it
  yet:
  - The log has no per-finger curls, only the thumb's lines, so it is
    unknown whether SteamVR reports the left pinky's curl as 0 (the
    controller or its driver) or reports it and OBVR drops it.
  - Derived from the code, not measured: the pinky takes the same path as
    the other four fingers (summary index 4, links Finger4/41/42, the
    left-hand mirror is the same for every finger). A fault only in OBVR
    would have to be in that index or those link names.
  - Next: log the five summary curls per hand on change, as the thumb's
    lines do, and compare the left pinky with the right. If SteamVR already
    reads 0, the cause is outside OBVR (the controller's capacitive sensor
    for that finger). Otherwise the fault is in OBVR's mapping.
  - Built for the tester's next run (2026-09-28), both hands, so the right
    is the comparison:
    - `OpenVR input: <hand> curls thumb to little ...` - the five device
      curls each time one moves a quarter step (the first 120 changes),
      with SteamVR's own animation curls beside them;
    - `Hands: the <hand> little finger curled ...` - once per hand, the
      first time its tracked curl reaches 0.8: the angle OBVR writes to
      Finger4, 41 and 42 and whether last frame's write was still there.
  - **Measured (the tester's run, 2026-09-28): the cause is the left
    controller, not OBVR.**
    - In all of the 120 curl lines, the left little finger's device curl
      is 0.00. This includes lines where the left middle finger reads 0.73
      and the ring finger 0.62 (the lines around 590 to 600).
    - The right little finger moves with its ring finger: 0.98/1.00,
      0.67/0.33, 0.12/0.40, 0.23/0.64.
    - SteamVR's own animation shows the same thing: 0.12 to 0.15 for the
      left little finger all run long, so SteamVR's hand keeps it straight
      too.
    - When the left little finger did read high once, 0.88 late in the
      run, OBVR bent it like the right's: 64, 75 and 79 degrees (right at
      0.82: 61, 71 and 74).
    - "kept no" on both hands: the animation writes the links each frame
      and OBVR writes over it after, the same on both sides.
  - What remains is the controller's sensor for that finger. Index owners
    report the same and the fixes they give (not tried here):
    - drumming the fingers along the handle, from the little finger up,
      which the controller uses to learn the hand (Valve's
      troubleshooting page,
      https://help.steampowered.com/en/faqs/view/57B5-E574-406A-4E61, as
      quoted in r/ValveIndex e5nndh);
    - turning the controllers on with the hand resting on them unpressed
      (r/ValveIndex kxwyfp, a user's report, unverified).
  - Not built, and only if the sensor stays dead: letting the left little
    finger follow the ring finger when its own curl never moves. This
    would be a workaround for the hardware, not a fix.
- **Open bug (the tester, 2026-09-28): no thumbs up.** The tester's log:
  with the controller's range of motion, the thumb at its most open still
  reads 0.43 0.00 0.25 from base to tip, so its base never leaves the grip.
  Ideas: SteamVR's range without the controller, a third pose (a thumb
  straight up), another reference skeleton. The details are in
  `docs/next-up.md`.
- **Looking into the hand from below (the tester, 2026-09-28: "man kann
  immer noch von unten in die hand schauen"; 2026-10-01, of the bow hand:
  "ich will hier wenn keine rüstung dran ist genau dieselbe hand wie ohne
  bogen") - sealed 2026-10-01.** The bare hand's lid was its own far wall,
  so what lies inside the hand showed through it: the harness's views into
  the wrist (probe "wrist", 15:37) showed the empty hand's one flat lid and,
  in the bow hand, the bow's grip with its dark open end. Now a bare,
  card-skinned hand (its vertex declaration has blend indices) seals its
  opening with the stencil (`render/BackfacePass.h`, "the sealed opening",
  backface_pass_test): the parity of all its faces finds the opening, its
  visible front faces keep their skin, and the flat lid is drawn there over
  what is inside, at the nearest depth, so what is drawn later inside the
  hand fails against it. Only with eight stencil bits (the harness's buffer:
  D24S8). The probe after (15:48) showed the bow hand's wrist sealed; what
  of the bow still shows lies outside the open scripted hand. Not seen in a
  headset. Trade-offs: something drawn before the hand in front of its
  opening (a wall the wrist is pushed into) is drawn over there; something
  drawn after it in front of the opening fails there (the arrow passing
  just in front of the bow hand's wrist). The first try took "a stream in a
  dynamic buffer" for skinned and sealed the bow (its string's morph is
  written into one) instead of the hands.

### 2. The touched point in the palm — built

- The target handed to the engine is now **the palm of the pinned hand
  bone**: the bone's origin (the wrist) moved 7 cm along its own x, which on
  a Bip01 hand runs along the fingers (`game::PalmPoint`,
  `kPalmAlongMetres`).
- `[Hands] HeldObjectMetres` (settings row "Held object distance", now
  meaning "along the fingers from the palm") moves it.
- The spring pulls the touched point there, so an apple lies in the hand and
  a sword hangs at the place that was taken.
- Without a pinned hand bone (PinHands off), the controller's origin moved
  along the laser is used as before.
- **Limits.**
  - The palm is a point on the bone's axis. The hollow of the hand is a
    little to the palm side, which is not modelled. HeldObjectMetres only
    moves it along the fingers.
  - The spring still lags and holds no rotation (part 3).

### 3. Rotation with the wrist — proposal

- The engine's spring cannot hold an orientation. Options:
  - **(a)** Per frame, set the rigid body's angular velocity towards the
    wanted orientation, a "rotation spring" of OBVR's own. This needs the
    hkRigidBody (spring cinfo +4, reachable from the spring at player+0x574)
    and Havok's setAngularVelocity. The entry point is not yet found.
  - **(b)** Keyframe the body while it is held: switch its motion to
    keyframed and drive position and rotation directly. Collisions then push
    others but not the held object. It needs the motion-type switch; the
    engine refuses to grab motion types 6 and 7 at the start, so those are
    the keyframed and fixed kinds.
  - **(c)** Visual only, for small objects: part 4 does this.
- I recommend (c) now, and (a) later for large objects, so a held plank
  follows the wrist and still collides.

### 4. Small objects fixed in the hand — built

- For small things, the object's scene node is placed every frame in the
  draw pass (after physics has placed it, before it is drawn), rigidly on
  the hand:
  - It turns with the wrist the way it was turned against the hand when
    the hold began.
  - The touched point stays in the palm.
- The physics body keeps following the spring to the same palm, so letting
  go leaves it roughly where it was seen, and a throw keeps the spring's
  speed.
- "Small" (`game::IsSmallHeldObject`) means both:
  - The form type is one of apparatus, book (scrolls are books),
    ingredient, misc item, ammunition, soul gem, key, potion or sigil stone
    (xOBSE GameForms.h: 0x13, 0x15, 0x19, 0x1B, 0x22, 0x26, 0x27, 0x28,
    0x2A).
  - The scene bound's radius is at most 21 units (0.3 m).
- Weapons, armour, lights and anything larger stay on the spring.
- The setting is `[Hands] AttachSmallObjects` (default on, settings row
  "Small objects in the hand"). The first holds are logged with the type,
  the radius and the decision.
- Code: `game::HeldObject` (`CaptureAttachment`, `AttachedPose`,
  `StepHeldObject`). Tested in FrameLogicTest.
- **Limits.**
  - Letting go shows the physics body's own orientation from the next
    frame, so there can be a small turn at the moment of release.
  - A held object does not collide visually: it can pass through a table
    while the physics body is stopped by it. If the spring breaks (too far,
    0xA73DE0), the engine drops the object.
  - The gesture "an item brought to the body goes into the inventory" is
    built (controls-spec 4.6). The 25 cm distance floor was removed for it on
    2026-09-26.

### 5. Grips by size — stage 1 built (2026-12-17), stages 2 and 3 proposals

- Choose the hand pose by the object's bound size and shape:
  - a pinch (thumb and index) under about 4 cm;
  - a round grip for potions and fruit;
  - a fist for handles;
  - two hands for anything over about 60 cm, where the second hand's grip
    near the object also counts as holding it.
- This needs per-finger curls (part 1 bends all links alike) and the
  object's bound, which part 4 already reads.
- Two-handed carrying would also want the target between the two palms, so
  a crate is carried in front of the chest.

#### Stage 1 built (2026-12-17): small things held by their shape — run in the harness, not yet in the headset

Nadi, 2026-12-17: "Jeder Gegenstand bekäme dann die optimale end Griffposition ... so wie
bei hl alyx". Alyx makes each item's hand pose by hand. Oblivion has thousands of items, so the
grip here is worked out from the item's own model when the hold begins. Stage 1 covers the small
things that already sit fixed in the hand (part 4: `IsSmallHeldObject`), in either hand. Weapons
and torches keep their own turn to the grip (`PullTurnLogic.h`).

- **The shape** (`game/ShapeGripLogic.h`, read by `game/ShapeGrip.cpp`): two walks over the
  model's vertices in its own space (`ForEachVertexUnder`). The first gives the main axes
  (covariance, Jacobi), the second the size along each, longest first.
- **The kind of grip** (`ClassifyGrip`, sizes in cm, derived from the vanilla items' sizes,
  not tuned in the headset):
  - pinch: longest side at most 4.5 cm, or at most 2 cm thin and 22 cm long (key, lockpick, ring,
    coin);
  - flat: the thinnest side at most 0.4 of the middle one, the middle at least 5 cm
    (book, plate);
  - wrapped: the longest side at least 1.5 times the middle one (bottle, scroll, bone);
  - cupped: anything else (apple, gem, round flask).
- **The turn**: only as far as the grip needs, the nearer of the two ways. Wrapped: the
  length onto the hand bone's z, across the palm. Flat: the thinnest side onto its y, the
  palm. Cupped and pinched keep the turn they had, the rule of 2026-09-26 ("as it lay").
  The turn is blended from the lay to the grip while the thing floats in.
- **Where it sits** (hand bone frame: +x along the fingers, +y the palm side, the curl about
  +z; vr/Yield.h, game/HandGrip.h):
  - wrapped, cupped, flat: the middle the palm's skin (1.5 cm) plus half its thickness out on
    the palm side;
  - wrapped: held where it was touched along its length, the hand kept half a hand (4 cm)
    inside its ends;
  - pinched: 4.5 cm past the palm along the fingers, 2.5 cm out.
- **The fingers** (`FingerPose::Fitted`): each finger blended from the game's open hand to its
  fist (the tracked fingers' tables). Wrapped and cupped close by the size across: 0.95 round
  1.5 cm, 0.1 at 15 cm, the thumb 0.8 of that. Flat: the fingers 0.2, the thumb 0.55 over it.
  Pinch: thumb 0.55, index 0.6, the others 0.7 to 0.8. They close from a loose hand (0.15) as
  the thing floats in.
- **The fingers close till they touch** (`game/FingerTouchLogic.h`, since 2026-12-17; Nadi: "ich
  sehe ein gap zwischen hand und zB Apfel"): the size rule left the hand nearly open round an
  apple (0.08 to 0.10), the fingers a few cm off its skin in the films. Now each finger is
  walked through its links (the skeleton's own link offsets, the same open/fist blend the
  fingers are drawn with) in 40 steps from open to fist and stops at the first step where its
  joints, bone middles or tip reach the thing's fitted shape (a ball when cupped, a rod when
  wrapped, a box when flat or pinched) within 0.3 units. Worked out once a hold, logged as
  "Hands: the right fingers close till they touch it". A finger that closes to the fist
  without touching keeps the size rule's curl. The apple: 0.40 0.35 0.30 0.22 0.17 against
  the rule's 0.08 to 0.10 (harness 2026-12-17).
- **At the palm in either hand** (2026-12-17): in the right hand a fitted thing was placed at
  the grip node ("Weapon", out in the fist; `PullHoldTarget`) and not at the palm the fit is
  worked out for, so it hung a few cm past the fingers. A fitted hold now always takes the palm
  (`HoldTarget`). Seen in films palm up and palm down: the apple in the palm, the fingers on it.
- **Sixteen things filmed** (2026-12-17, `--light --record 2`, palm up): apple, orange,
  bergamot seeds, bone marrow, greenmote, potion, carrot, human heart, skeleton key, lockpick,
  book, rice, gold, felldew, aster bloom core, repair hammer - all PASS. Seen: round and wrapped
  things sit in the palm with the fingers on them. Open: flat things the open fingers already
  reach (book, rice, felldew) keep the fingers straight, so a finger may cut into them; the
  repair hammer is "flat" and lies across the hand (tools by their handle are stage 2); the
  gold coin is hard to see palm up.
- **Setting**: `[Hands] FitGrip` (default on), the settings row "Hold things by their shape".
  Off, everything is as before.
- **Cost**: the model is read once per hold, never per frame; each frame adds one rotation
  blend and the five curls; the fingers' touch (40 steps x 5 fingers x 6 points) once per hold.
  **Measured 2026-12-17** (OBVR.dll of commit 63d7e576, `perf-shape-grip-off.txt` /
  `-on.txt`: an apple taken and let go six times, the profiler on, exclusive, no `--light`,
  the stand-in headset at 72 Hz, one run each): while grabbing, FitGrip=0 926 frames, mean
  13.89 ms, p95 14.04, p99 14.38, worst 16.13, frame-end callback 0.35 / 0.47 ms, scene pass
  0.76 / 0.97 ms; FitGrip=1 929 frames, 13.89, 14.01, 14.34, worst 16.20, 0.35 / 0.46 ms,
  0.76 / 0.88 ms (runs 20261217-115626-slot1 and -115751-slot1). No difference beyond the noise;
  the model read took 10 us a grab (317 vertices). The frame is paced by the stand-in's 72 Hz,
  so the CPU phases are the numbers that would show a cost.
- **Tests**: `shape_grip_test` (shape, kinds and their edges, curls, turn, placement through
  `AttachedPose`, the refusals), `finger_test` (the Fitted pose). Scenario
  `tools/hand-scripts/shape-grip.txt` (an apple), written, not run.
- **Limits, open:**
  - The physics body still follows the engine's spring with the touched point at the palm.
    Letting go shows the body where physics has it, up to a few centimetres and the grip's
    turn away from where it was seen.
  - The sizes, the skin and the pinch point are derived, not seen. Tune in
    `ShapeGripLogic.h`.
  - The fingers stop at the fitted shape (ball, rod, box), not at the model's own surface:
    on an odd shape a finger can still sink in or stop short. The fingertip's length is a
    guess (0.8 of the last link).
  - A model with a part far off its body (a key's ring) is sized by the whole model.

## Built on 2026-09-26, after the first test

### Through the player's body

A held object was stopped short of the body: the player's capsule collides
with it.

- The body's filter is at hkRigidBody+0x30. The layer is in the low 6 bits,
  0x4000 means "no collision", and the system group is in the high 16 bits.
- The engine's rule (0x008A7F70) lets two bodies of the same group pass
  through each other, unless both are linked or both are bipeds.
- While held, the body therefore takes the player's group through the
  engine's setter 0x0089F4D0, which also refreshes the world. The group is
  read from the controller's filter (0x0065ABE0); the fallback is 9.
- On release its own group goes back.
- It keeps colliding with the world.
- Always on, no setting: gestures will build on it (an object brought to the
  body goes into the inventory). Code: `game::GrabPhysics`.

### Throwing

Vanilla's release leaves the spring's damped speed, a soft drop.

- Once the engine has let go, OBVR does what the engine's Telekinesis
  throw (0x006A7830) does: it activates the body (0x008A6410), then sets
  its linear velocity (hkMotion vtable +0x54, in
  Havok units = game units × 0.142877).
- The velocity: the palm's speed first, SteamVR's since the fourth test;
  taken out in the fifth test and back since the sixth, with
  `[Hands] ThrowStrength` (0 leaves Havok's own release).
- A body that went away with its hold (picked into the inventory, say) is
  not touched: the check is the ref still having a scene node and the body
  its vtable and wrapper.

### Two modes: in the hand (default) and levitated

The tester's call after the second test: the levitating grab goes behind a
flag, and the default holds every object in the hand like a sword or a
torch.

- **In the hand** (`[Hands] LevitateObjects=0`, the default):
  - Every grabbed object's scene node is placed on the hand each frame, as
    part 4 does for small ones. It turns with the wrist, and the touched
    point stays in the palm.
  - The spring still pulls the physics body to the palm.
  - On release the body is first put where the object was seen, through
    bhkRigidBody vtable +0xA0 (SetTranslationAndRotation, 0x008A2FB0), inside
    the Havok critical section at 0x00BA7B00, as the engine's own
    node-to-Havok push does (0x0089EAE0).
  - Then it is activated and given the hand's speed.
  - The rotation goes over as a quaternion (x, y, z, w;
    `game::QuaternionFromRotation`, tested against the rotation it came from).
- **Levitated** (`LevitateObjects=1`): the behaviour of parts 1–4 above.
  Only small things are fixed (`AttachSmallObjects`); the rest floats on the
  spring.

### Third test (2026-09-26): the node's own update, the sword grip, items by distance

- **It did not turn with the wrist.** The object's scene node was written
  and then updated through its own update pass. For a Havok-driven object
  that pass sets the node back to its rigid body's pose, so what was seen
  was the spring-pulled body: in the palm, but hanging.
  - The node's world transform is now written directly.
  - Only its children are updated from it (`game::UpdateChildTransforms`).
- **"A": held like the sword.** In the in-hand mode, whatever way an object
  was picked up:
  - its own up (local z) runs along the blade, i.e. the grabbing
    controller's forward, the axis a swung weapon strikes along;
  - its x runs across the fingers;
  - its middle (the scene bound's centre) sits where the weapon's grip is,
    the right hand's `Weapon` node, or the palm for the left hand
    (`game::SwordGripRotation`, `CaptureSwordGrip`).
- **Items by distance, not by a ray.** A hand brought to an item without
  pointing at it found nothing, because the pick is one ray a frame.
  - The loaded items of the player's cell are measured against both hands,
    to the surface of each scene bound (`game::FindNearestItem`).
  - The pick is aimed from the nearer hand at the nearest item within
    reach, so the tooltip, the marker and the grab follow as before.
  - This replaces the "hand that has been moving" rule of the second test.
  - **Limit:** only the player's own cell is searched. In the open world an
    item just across a cell border is not found.
- **Throw strength** default 0.6 (1.0 was "zu stark"); see the fourth test.

### Fourth test (2026-09-26): the marked side in the grip, the throw's speed

- **The marked side in the grip.** The hand sat in the object's middle. The
  point the marker showed (the pick's hit when the grip closed) now goes
  into the grip, so the side that was reached for is the side held. The
  middle is used when there is no such point.
- **Objects shot away on short, quick moves.** The speed came from five
  frames of palm positions, and a short jerk made a spike. It now follows
  the SteamVR Interaction System's throwable (Throwable.cs, ReleaseStyle
  AdvancedEstimation and scaleReleaseVelocityCurve,
  github.com/ValveSoftware/steamvr_unity_plugin):
  - **SteamVR's own controller velocity.** TrackedDevicePose vVelocity and
    vAngularVelocity, filtered in the tracking, is carried to the held point
    as v + ω × r. The Normal VR studio found SteamVR's values more consistent
    than any velocity they measured themselves (normalvr.com/blog/throwing-
    throw-down).
  - **The fastest of the last 8 frames**, so a hand already slowing as the
    grip opens still throws.
  - **Eased in:** 10 % of the speed at rest, rising smoothly to all of it at
    3 m/s, so a drop, a toss and a throw stay apart. A short flick at 1 m/s
    gives about a third.
  - **Throw strength** back to 1.0 by default.
- How Half-Life: Alyx itself computes a throw: I could not verify this; no
  published source was found.

### Fifth test (2026-09-26): kept as it lay, the throw back to Havok

- **Held as it lay, not like the sword.** The marked side sat in the grip,
  but the sword turn ("A") set every object upright along the blade. The
  tester wants the object to keep the turn it had in the world. The in-hand
  mode now captures the object against the hand when the grip closes
  (`CaptureAttachment`), as the levitated mode's small things always did:
  closing the grip moves and turns nothing, and the wrist turns it from
  there. The marked side (or the middle) stays in the grip, the right hand's
  `Weapon` node or the left palm (`game::AttachesInHand`).
  `SwordGripRotation` and `CaptureSwordGrip` are gone.
- **The throw back to Havok.** Short flicks of the wrist still shot objects
  away with SteamVR's velocity (ω × r adds the most exactly on a flick). At
  the tester's call OBVR sets no speed of its own any more: the body is put
  where it was seen and woken, and keeps the speed the spring gave it.
  `[Hands] ThrowStrength` and the velocity plumbing are gone; a1ce300 has
  them if a throw of OBVR's own is wanted again. Vanilla's release was
  called a soft drop after the second test, so throws may be weak again.
  Not verified: that SetTranslationAndRotation (bhkRigidBody vtable +0xA0)
  leaves the body's velocity as it was.
- **No ring or tooltip on NPCs.** The ring and the tooltip showed on
  whatever the pick found near a hand, so an enemy close in a fight got the
  grab ring. They now show only on items a hand can take
  (`game::ReachMarkerWanted`, the same item types as the distance search).
  A dead body can still be grabbed with the grip, but shows no ring.

### Sixth test (2026-09-26): the flick is not the throw, the ring to the hand

- **Havok alone threw neither well.** With no speed of OBVR's own, a real
  throw was only a soft drop, and a short flick of the wrist still shot the
  object away. So the flick never came from OBVR's velocity: it happened
  with the palm's speed, with SteamVR's and with none.
- **The likeliest cause: letting go inside the player's capsule.** While
  held, the body is in the player's group and passes through the capsule.
  At the release the old group went back at once. A flick lets go near the
  chest, inside the capsule, and Havok pushes an overlapping body out. A
  throw with the arm lets go outside it. Not yet confirmed.
  - The old group now waits until the object's bound is clear of the
    capsule on the horizontal (`game::InsidePlayerCapsule`). The radius is
    the one the grab update uses: the controller (0x0065A2C0) asked for its
    shape's radius (0x008913C0), times 6.999, plus 5 units.
  - An object taken again while it waits keeps its first group.
  - The log says at each release whether it was inside, how far from the
    player's axis, when its group went back, and the object's speed over
    the 12 frames after the release ("flight of ...").
- **OBVR's throw is back** (a1ce300: SteamVR's velocity, the peak of 8
  frames, eased), with `[Hands] ThrowStrength` (0 leaves Havok's own
  release).
- **The ring moves to the hand.** The pick is aimed from the hand at a point
  between the item's middle and the vertex of its geometry nearest the
  hand: the middle at the marker's distance, the near side from 10 cm in
  (`game::NearSideWeight`, `NearSideAimPoint`, `kNearSideMetres`). The pick's
  hit is where the ring sits and what the grip takes.
  - The vertices are read from NiGeometry's data (+0xB4, xOBSE NiObjects.h).
    The data's own layout (count +0x08, bound +0x10, vertices +0x20) is not
    in xOBSE; it is checked, not trusted: every vertex must lie in the
    data's bound, else the middle is kept and the log says so once
    (`game::NearestVertexOf`, `VertexInBound`).
  - **Fixed 2026-09-29: the near side never worked.** Measured on a placed
    cup: the bound is at **+0x0C** (+0x1C holds a pointer), the vertices at
    **+0x1C**, and +0x20 holds the normals (vectors of length 1). And the
    array's end was checked at `vertices + count * 12 - 1`, never 4-aligned,
    which `LooksLikeObjectAddress` always refuses. So no geometry was ever
    read and the pick always aimed at the middle. Now the near side is used
    as described above - how the ring and the grab feel from 10 cm in has
    not been seen in the headset since.

### Seventh test (2026-09-26): confirmed, the ring from a metre, the float

- **Confirmed: the flick was the capsule.** The flight lines of the sixth
  test's log show every object let go inside the capsule leaving with the
  speed OBVR gave it (167 given, 163 to 152 over the next frames; 338 given,
  374 to 325) or, set down, falling under gravity (20, 25, 31 ... units/s),
  and no push-out. The one large first sample of each line is the placement
  at the release, not a speed. The tester: no more flicks.
- **Throw strength 1.6 by default**, the tester's value.
- **The ring from a metre.** `[Hands] ReachMarkerMetres` defaults to 1.0 (up
  to 2 in the menu). The ring starts in the item's middle and moves to the
  side nearest the hand as it comes closer, all the way from 10 cm in, and
  back to the middle as the hand leaves (sixth test's `NearSideWeight`, now
  over the longer distance). Beyond `GrabReachMetres` an item counts only
  while the hand's laser points at it within 35 degrees
  (`game::ReachingFor`), so an item on a table does not take the pick from
  a door being pointed at.
- **Floating to the hand** instead of appearing in it: the held point
  glides from where it lay to the grip, eased, at about 2 m/s, between 0.1
  and 0.35 s (`game::FloatSeconds`, `FloatWeight`, `FloatPoint`). The object
  keeps its turn and follows the wrist on the way.

### Eighth test (2026-09-26): the pull, the ring earlier

- **The pull.** `[Hands] PullReachMetres` (default 1.0, 0 is off, up to 2):
  a closed grip takes an item that far from the hand while the hand points
  at it (beyond the grab's reach, `game::ReachingFor`), and the item floats
  in. Only items a hand can take are pulled; a body or anything else the
  grab could move still needs `GrabReachMetres` (`game::GripTakes`). The
  float now lasts up to 0.6 s, half a second from a metre.
  Not verified: that the engine's grab takes an object that far; the log
  says "did NOT take" when it refuses.
- **The ring moves earlier.** `[Hands] ReachNearSideMetres` (default 0.5)
  is where the ring sits all the way on the near side, and the move from
  the middle is eased out, fastest at first: five centimetres in from a
  metre it has moved a fifth of the way.

### Ninth test (2026-09-26): the float's speed, the ring evenly

- **Faster float, adjustable.** `[Hands] PullSpeedMetres` (default 4, 0.5
  to 10 m/s; 2 before): a metre in a quarter second. The float lasts
  0.05 to 0.6 s (`game::FloatSeconds`).
- **The ring evenly with the hand.** The eased-out move jumped too soon, the
  smooth one moved too late: the weight is now linear from the marker's
  distance to `ReachNearSideMetres`, whose default is 5 cm - very near the
  hand, very near the edge; half way, half way (`game::NearSideWeight`).
- The headset settings menu built at most 96 rows; with the new setting
  there are more, so the last would have had no row. It builds up to
  `ui::SettingsMenu::kRowCapacity` (160), and SettingsMenuTest checks that
  every setting fits.

### Tenth test (2026-09-26): the open hand, not only the pointer

- Beyond the grab's reach an item counted only while the laser pointed at
  it, but the usual reach is the open hand brought to a thing. The palm now
  counts too, in a wider cone of 50 degrees (`game::ReachingForWithHand`,
  `kPalmConeCos`); the laser's 35 degrees stay.
- The palm's direction is the controller's sideways axis towards the other
  hand: -x for the right, +x for the left. That is read off how an Index
  controller is held, not measured; if the back of the hand finds items and
  the palm does not, the sign is wrong.
- The death log line "the body is drawn ... ahead" was written every frame:
  the restore after each render cleared its once-flag. The restore no longer
  does.

### Eleventh test (2026-10-06): the pick held steady

The tester: pointing at or reaching for a thing, with the name under it,
the ring and the outline, "ist ziemlich jittery. es sollte sich natürlich
anfühlen." Three things shook, all in `game/PickHold.h` now
(pick_hold_test, harness `pick-hold`):

- **The choice.** The item was chosen afresh every frame (`PickRank`), so two
  items ranking alike swapped with every tremor of the hand, and the hand
  the pick came from swapped too when both reached for one thing. Now the
  pick holds its item and its hand (`StepPickHold`): a challenger has to be
  clearly better - a better class, or within the class a key better by
  2 degrees (the laser's miss) or 7 cm (a distance) - and stay so for
  0.15 s; a touched item takes over at once. An item no hand reaches for any
  more is kept 0.15 s before it is let go, so a hand at the edge of the
  reach does not blink.
- **The distance.** Within the grab's reach the distance to an item is to
  its mesh (`NearestVertexOf`), not to its bound sphere: a sword's sphere is
  a metre across, and two swords lying together put a hand inside both at
  once (the first harness run could not tell them apart). So "touched" is
  the blade a hand is on, and a hand hovering 40 cm over a sword's middle
  is no longer in reach of it - it has to come to the blade, or point.
- **What is shown.** The ring, the info row and the mark follow the engine's
  pick target only once it has stayed the same for 0.12 s
  (`StepRefSettle`): the ray aimed at the held item can cross the other
  thing lying against it for a few frames (seen in the first run: the mark
  went to the other sword and back during one sweep). And their points ease
  towards the target with an 80 ms time constant (`StepAnchor`), snapping
  only when the thing changes - the ray's hit no longer walks the ring over
  the surface with every tremor, and the aim at the item's near side no
  longer jumps from vertex to vertex. The info row hangs under a small
  thing's own middle (a bound within 56 cm), under the hit only for a large
  one (`vr::TargetHangPoint`).

Harness `pick-hold` (two Iron Longswords dropped together, the right hand
lowered to them and swept 15 cm across and back in 1.5 cm steps, then a
tremor of a centimetre): 2 "Pick: on" lines, both while the hand came down,
none during the sweep or the tremor; the outline moved once. Not seen in
the headset. The log says "Pick: on <ref> (class, key, hand) - was <ref>"
at each change, forty lines at most.

**The tester's first headset round (2026-10-07):** steadier, with three
things left, built the same day:

- **The nearest to the hand wins.** On a laden plate the hand brought to
  one thing took another: the laser from that same hand, falling on the
  thing behind within 6 degrees, ranked above "within the grab's reach".
  The classes are reordered (`PickRank`): touched, then within the grab's
  reach by distance, then the laser on it, the cone, the palm. So a hand
  near things takes the nearest; the laser decides only beyond the reach,
  which keeps the earlier tester's case (three things at arm's length,
  pointing at the far one). The hold's distance margin is 2 cm now (7
  before), so on a plate the nearer thing can still take over; the 0.15 s
  do the steadying.
- **The old name on a change.** The ring and the row waited 0.12 s for
  the engine's target to settle even when the pick itself had changed on
  purpose, so for those frames the new name stood under the old thing. The
  item the pick holds now bypasses the settle (`StepRefSettle`'s `trusted`),
  and the settle for anything else is 0.08 s. Whether the flicker was only
  that: not verified - the HUDInfoMenu's own text is the engine's.
- **The outline with "the setting off".** The tester's INI has no
  `TargetOutline` line, so the default applied, and that was on (decided
  2026-10-05) while the "Target glow" row showed off. Both default off now
  (`[Hands] TargetOutline=0`, `TargetGlow=0`); the rows under Hands switch
  them on. Whether a mark ever stayed on with the row switched off: not
  seen (a mark switched off is stopped the same frame).
- **The name while holding (the tester, 2026-10-07: "muss sichtbar sein am
  objekt auch noch während des festhaltens").** While the grab holds
  something, the pick ran along the hand's laser, so the game's info text
  named whatever the laser crossed and the row hung there. Now the pick is
  aimed from the holding hand at the held thing's bound (the `heldRay`
  branch before `nearRay` in the camera pass), so the text stays its name,
  under it. Whether the engine's crosshair pick returns the grabbed
  reference at all is not verified: the harness `stow` run of the day could
  not hold anything (the headset was awake, the scripted hand 1.6 m off),
  and the "HandScript: items" line now prints "the crosshair on <ref>" next
  to "held" for the next run with the headset asleep.
- **The open palm near a thing beats the laser on a far one (the tester's
  second round, 2026-10-07).** A new class between "within the grab's
  reach" and "the laser on it": the palm turned to a thing within 60 cm
  (`kPickPalmNear`, `kPickPalmNearUnits`), by distance. Farther off the laser
  decides as before. The classes are named now (`game::PickClass`).
- **The name while holding, second try.** The pick aimed at the held thing
  did not bring its name (the tester: "objekte die ich vor mir halte zeigen
  keinen namen an"); why the engine's pick does not name a grabbed
  reference is not known (no read of the grabbed-reference field in the
  pick routine's range 0x580000-0x582800; the harness could not look while
  the headset was awake). So OBVR paints the name itself: the base form's
  TESFullName in the menu font on a dark strip (`ui/HeldNamePainter.h`,
  held_name_test), a canvas overlay 36 cm wide hung under the held thing's
  bound and eased like the info row (`UpdateHeldName`), hidden when nothing
  is held. **Removed the same day** (the tester: the vanilla font or
  nothing). The engine route is still open: the field at HUDInfoMenu+0x54
  is written at 0x005A9E3F (`mov [esi+54h], eax` after a float-to-int
  call, inside a long HUDInfoMenu update around 0x005A9D90), which does not
  look like a plain "set the crosshair reference" entry; the function that
  builds the text from a reference is not found yet. The pick aimed at the
  held thing (the `heldRay` branch) stays, since it costs nothing.
  **Third try, the engine route (2026-11-29):** the text is built by
  0x005A4980, called by the pick at 0x00580B60; OBVR gives that call the held
  thing (docs/hud-on-hands-spec.md section 14).
- **Owned things in the hand (not built, the tester's decision).** The idea
  of a toggle making the grab of an owned thing no crime until it is
  stowed, eaten, carried out of the cell or 15 m away is left to Put it in
  its Place (above), which changes exactly the grab's crime; OBVR's stow
  stays a crime like activate.

### Open wish (Nadi, Windows, 2026-10-24): the name with the ring

"Namenstexte sollen früher schon kommen, am besten gleich mit dem Aufhebekreis." The ring
shows from a metre (the seventh test); the name is the engine's HUDInfoMenu text for its own
target, which comes when the engine's pick has settled on the thing (StepRefSettle, 0.08 s)
and within the engine's activation reach [R for the settle; the reach part unmeasured]. Wanted:
the name at the moment the ring shows. First step: log the frames between the ring and the
name for a thing 1 m and 0.5 m away; if it is the engine's reach, the name would need
OBVR's own text on the ring (the hand HUD's overlay) rather than the HUDInfoMenu's.

### Up to the mouth and the body

Held objects stopped about 25 cm from the head (2026-09-26). Eating by
bringing food to the mouth is a planned gesture.

- The grab update keeps the spring's target out of a cylinder round the
  player: the controller's radius × 6.999 + 5 units (0x0066DF10..0x0066DF44).
- `game::AllowGrabNearBody` turns its branch (`jne` at 0x0066DF44) into a
  `jmp` while the hand mode runs, with the same x87 stack, and puts it back
  otherwise.
- **Not verified:** the near clip plane is 10 units (14 cm) from the eye, so
  an object right at the mouth may be cut away in the picture.

- **Built 2026-10-25: food and potions let go at the mouth are eaten and drunk** (Nadi,
  Windows, 2026-10-24: "Essen und Tränke an den Mund ist Essen"; 2026-10-25: "auch potions aus
  der spielwelt trinkt man wenn man sie zum mund führt"). In vr::StepStow beside the chest's
  stow (stow_test): an ingredient - Oblivion's food, the apple and the bread are ingredients -
  or a potion held with the drawn hand within `MouthReachMetres` (0.17 since 2026-10-26, Nadi: "Mundfläche zum essen etwas vergrößern"; 0.13 before) of the mouth, a point
  `MouthDownMetres` (0.09) below and `MouthForwardMetres` (0.05) ahead of the eyes in the
  head's own frame (it pitches with the head; vr::MouthInTracking), and let go there or within
  the stow's grace after leaving it, is taken as activating it takes it (its owner, the crime)
  and then used as the inventory uses it: game::EatItem, Actor::EquipItem on the base form,
  which eats an ingredient (0x005E44C0) and drinks a potion (0x005E08C0) with the game's sound
  [R in the binary, 0x005FAEA0]. A poison - a potion whose effects are all hostile, the game's
  own test 0x00414EB0 on its effect list at +0x30 - is not drunk: from the inventory the game
  would put it on the weapon; let go at the mouth it drops. The release decides, as at the
  chest and as HIGGS does it in Skyrim VR ("consume ... by dropping them at the mouth"), so
  nothing is eaten by passing the face; a short buzz says the hand is at the mouth. Where the
  mouth's sphere meets the chest's, the mouth wins for something edible. `[Hands] EatAtMouth`
  (default 1); it needs StowAtBody, being the stow's release. **The sound (Nadi, 2026-10-25:
  "beim essen muss der ess sound kommen der beim aktivieren auch kommt"):** the take is quiet
  (the pickup's "ITMIngredientUp" / "ITMPotionUp" silenced as a pulled weapon's take is), and
  the use plays the game's own eat sound, the one the inventory's use plays - EquipItem's
  0x005E99C0 with up 1 and use 1, whose picker 0x005E96E0 names "NPCHumanChew" for an
  ingredient and "NPCHumanSwallow" for a potion [read]; the log line names it. **The mouth
  follows the T-pose (Nadi, 2026-10-25: "mundposition kann ja wieder abhängig der t pose im
  onboarding berechnet werden"):** the measurement scales MouthDownMetres and
  MouthForwardMetres with the eye height as it scales the stow spot (vr/BodyMeasure.h,
  body_measure_test), 0.8 to 1.25 times. That moves the mouth by a centimetre or two; the
  bigger unknown is where the drawn hand sits with a bottle at the lips, which the headset's
  "Eat: ... the drawn hand X m from it" lines will say. Harness eat-at-mouth.txt: the
  apple eaten (no apple left for a second drop), the Restore Health potion drunk (health 40
  of 50 to 50 a second on), the Weak Poison of Illness refused and dropped, a loaf let go at
  the chest stowed, not eaten. The mouth's place and size are guessed from a face's build;
  the headset's to settle. Open: a stack of ingredients lying as one reference opens the
  game's quantity menu on the take, and the eat then finds none yet in the pack (not tried).
- **Found on the way and fixed: a taken reference was still followed by the grab physics.**
  A thing let go inside the player's capsule waits there for its old collision group
  (game/GrabPhysics.cpp, Wait); taken into the inventory the same frame, its reference and
  body were deleted under that wait, and the eat scenario went down with the game two frames
  after the potion was drunk (2026-10-25 13:18; the run before had survived the same lines).
  game::ForgetTakenRef now drops the reference from the wait, the flight report, the last
  pose and the hold before every take - the chest's stow, the mouth, a pulled weapon's take.
  The chest's stow had the same hole since the wait was built.

### Feature idea (Nadi, 2026-10-25): the helmet - an overlay, taken off and put on by hand

Nadi, 2026-10-25: "Helmet overlays and / or taking off helmet physically?" Nothing built.

What is there now [R in the code]: the first-person body collapses `Bip01 Head` for the draw
(`[Body] HideHead`, default 1; game/PlayerBody.cpp), and a helmet is a rigid shape that goes
with that bone (dismemberment-spec), so the player never sees their own helmet in the headset
(derived, not looked at in the headset). A helmet goes on and off only through the inventory.

- **(a) Taken off and put on by hand** - medium. The off or free hand gripped at the head
  takes the worn helmet off: the game unequips it, and it lies in the hand as a held world
  object, as a released weapon does. Let go at the head, it is equipped again, the way
  `EatAtMouth` decides at the mouth on the release (vr::StepStow, a sphere round a point in
  the head's own frame, scaled by the T-pose like the mouth). Let go elsewhere, it falls,
  and at the chest it is stowed. Reused: the stow's release zones, Actor::EquipItem as the
  eat path calls it, the drop path that puts a released weapon into the world, the
  hold. New: the grip at the head as a take, and the helmet's reference made at the hand
  and held in the same frame - the ForgetTakenRef lesson (above) applies. Risk: whether the
  dropped helmet's reference comes up in the frame it is asked for (not read), and the grip at
  the head against the grips already there (the yield gesture, the body's own holds). Test:
  harness (helmet worn, hand to the head, grip, pulled away: unequipped and held; back to the
  head and let go: worn again; let go at the chest: in the pack), then the headset for the
  head's sphere size.
- **(b) The overlay** - small for one generic rim, medium with a shape per helmet. A worn
  helmet shows as a dark rim or visor at the edges of both eyes' views, drawn on a quad in
  front of the eyes as OBVR's other overlays are. Its outline cannot be read from the helmet's
  record: the biped slots say "head", not open or closed (guess: a closed helm would need a
  list or a guess from its mesh). Risk: comfort - a frame narrows the view and some feel shut
  in - and only the headset can judge that. It would be a switch, default off. Test: harness
  pictures with and without a helmet, then the headset.

**Best pick: (a) first.** It fits the hands-on direction (eating at the mouth, stowing at
the chest, B&S) and is mostly the release zones and equip calls already built, and its
risks can be tested in the harness. (b) is cheap to try once (a) is in, and only the headset
can say whether it should stay. The evidence for the order is the reuse in the code. Nothing
measured says what players want more; the cheapest way to settle that is to ask the
testers in the next beta's notes.

### Feature wish (Nadi, 2026-10-28): from the inventory into the hand (nothing built)

Nadi, 2026-10-28: "im inventar ein item mit pointer highlighten und dann mit linker oder rechter
hand grab am controller nur greifen kein 100% griff -> das inventar schließt und ich halte das
objekt in der hand wo das greifen am controller war. wenn objekt dann halte ichs als objekt, wenn
waffe oder schild ist die dann ausgerüstet, wenn fackel dann fackel in der hand. ab da kann ich wie
in obvr interagieren wie ich will."

**Wanted:**
1. In the inventory, the laser pointer is on an item, so it is highlighted.
2. The left or the right hand closes its hold. This is the grip by its pull (vr/GripHold.h,
   `[Hands] GripCloseAt` 0.8), not the squeeze that makes the binding's click.
3. The inventory closes.
4. That hand holds the item:
   - a plain item (food, clutter, a potion, an ingredient, a book): held as a held object;
   - a weapon or a shield: equipped and in the hand;
   - a torch: equipped and burning in the hand.
5. From then on, everything OBVR does with held things applies: let go = fall or throw, the stow
   at the chest, the mouth, a holster place, the eat.

**The pieces that exist [R]:**
- The pointer and the item under it: the inventory follows the laser cursor (`[Hands]
  LaserCursorDirect`). The drop button already acts on "the item under the cursor" through
  vanilla's Shift and left click (vr/HandInput.h `DropPressState`). Which item form sits under the
  cursor is not read by OBVR anywhere: the drop leaves that to the game.
- The hold's edge: `vr::StepGripHold`, the same signal the holsters and the weapon grab use.
- A weapon into the hand at once: the grip take (game/WeaponGrab.h, `EquipWeaponForm`,
  `[Hands] TakeDrawsAtOnce`, drawn within 3 frames, free-weapons-spec 5.5).
- A shield and a torch equipped by hand: the holster takes (`game::EquipItemForm`,
  `[Hands] HolsterShieldTorch`, free-weapons-spec, 2026-10-24); a torch burns once equipped
  (TorchRelease).
- A plain item into the hand: vanilla's drop puts a reference at a place (RemoveItem with the drop
  flag and a position, as `game::DropEquippedWeapon` does for the weapon). The hand's grab then
  holds a reference (game::GrabPhysics, HeldObject, the pull to the hand).

**What is new:**
- Reading the form of the highlighted item from the inventory menu. The tile under the cursor is
  known (`ActiveMenuId`, the cursor's tile search 0x00581390); the step from the tile to its
  inventory entry is not read. This is the main engine unknown.
- The trigger in the menu: the hold closing while the inventory is up, for either hand, without
  the hold closing being taken as anything else there.
- Closing the inventory from OBVR, then the take in the world the next frame (the menu closed
  first, so the drop and the grab run in the world as they do today).
- For a plain item: drop it at the hand's place and hand the new reference to that hand's grab at
  once, without the pull's flight.

**Deviations, to decide [R/D]:**
- **The weapon in the left hand.** The engine shows a one-hander only in the weapon hand and a
  shield only in the other hand (free-weapons-spec section 1: the engine's single weapon slot).
  Today "the other hand only ever carries" (game/WeaponGrab.h). So a sword grabbed with the
  shield hand cannot be equipped there. Options:
  - (a) the sword goes to the weapon hand anyway: cheap, but it does not appear where the grab was;
  - (b) that hand holds it as a plain held object, unequipped, as a sword lying in the world held
    off its grip is held today: cheap, and the other hand can take it from there;
  - (c) a true off-hand weapon: large (free-weapons-spec 5.3, "later").
  Recommended: (b). It keeps "it is in the hand where I grabbed" and reuses what exists.
  **Decided by Nadi, 2026-10-28: (b).** An item the grabbing hand cannot be equipped with is held
  there as an object, unequipped. The same goes for a shield or a torch in the weapon hand. The
  weapon hand's grip on the held weapon's handle then equips it, as a weapon lying in the world is
  taken today.
- **A shield grabbed with the weapon hand:** the same choice. (b) holds it as an object.
- **A torch grabbed with the weapon hand:** the engine burns a torch only in the other hand. The
  same choice applies: (b) gives an unlit torch held as an object. Unverified whether a dropped
  torch reference can burn in the right hand.
- **A two-hander or a bow:** equipped as they are, both hands. Which hand counts as holding it
  follows the grip take's rules.
- Quest items cannot be dropped in vanilla. (b) has no reference for them. Proposed: equip one
  that can be equipped, refuse a plain one with the game's message.

**Cost: medium.** Most pieces exist (the take, the equips, the drop, the grab, the hold's edge).
New are the read of the highlighted entry (engine RE, the risk), the menu's closing with the take
after it, and the plain item's drop straight into the grab. Tests: the unit flows of the choice by
kind and hand, and a harness scenario per kind (sword, shield, torch, a potion, a two-hander; each
grabbed with each hand). The feel of the hold at 0.8 in the menu is for the headset.

**Step 1 built 2026-10-28 [R/M]: the highlighted entry is read.** game/InventoryGrab.h
(`InventoryItemUnderCursor`), pure part game/InventoryGrabLogic.h, inventory_grab_test. The
tile under the cursor itself (InterfaceManager +0x98) carries the item's index in its user11
trait (0x0FB9; xOBSE GameTiles.h and Commands_Menu.cpp GetActiveMenuElement). The index goes to
TESObjectREFR::GetInventoryItem 0x004D88F0 (thiscall index, bGetWares = 0), which returns an
EntryData with the form at +8. Only the tile itself counts: the list's frame one level up has a
user11 of its own (0 off the list), which named the first item while the pointer was elsewhere
(the harness's first run). A hand script's mark in the inventory logs "Inventory: under the
pointer index n - <name> (form, type)" or "no item". inventory-pointed-item.txt PASS 2026-10-28
08:47 (Linux, headless): "Iron Longsword" (00000C0C, type 33) on the first row at two angles, no
item off the list. Open: an index past the first row was not reached in the run (the angles
missed the second row). Whether the index stays right after the list is sorted or scrolled is
unchecked (xOBSE reads it the same way).

**Step 2 and 3 built 2026-10-28 [R/M]: the hold in the inventory takes the item.**
`[Hands] GrabFromInventory=1` (default on). In the inventory, a hand's hold closing (the pull,
vr/GripHold.h; a hold already closed when the inventory opened counts only after it opened) reads
the item under the pointer and chooses the take by kind and hand (`ChooseInventoryTake`,
inventory_grab_test):
- a weapon in the weapon hand, or a bow in the other hand: the inventory closes
  (game::CloseMenus 0x00579770), and in the first world frame the weapon goes to the take's
  steps of the world grab (`BeginWeaponTake`, equipped and in the hand);
- a shield or a torch in the other hand: closed the same way, then EquipItem with its sound;
- anything else, and decision (b) (a sword in the other hand, a shield or a torch in the weapon
  hand): held as an object, step 4 below.

The item kinds are read off the form [R from xOBSE, measured for the weapon only]:
- TESObjectWEAP's type at +0x90;
- TESObjectARMO's slot mask, a word at +0x68 (TESBipedModelForm at +0x64, the mask at +4, the
  shield bit 13);
- TESObjectLIGH's flags at +0x7C (0x02 carried).

The ARMO type 0x14 and the shield bit are not yet measured in the game.

Logged: "Inventory grab: the weapon|other hand closed on <name> (form, type, kind) - take n", then
"the inventory closed - the weapon to the take's steps" or "equipped in the other hand".

inventory-grab-weapon.txt PASS 2026-10-28 09:17 (Linux, headless, Nadi's Windows mod list):
- the left hand on the Iron Longsword: "would be held in the other hand as an object - not built
  yet", and the inventory stayed;
- the right hand on it: the inventory closed, "Weapon grab: equipped - drawing";
- the grip opened after: the sword dropped where the hand was (WeaponHold, as for a weapon taken
  in the world).

**Seen [M]:** straight into the hand did not hold in either run ("out, but not on the hand -
drawn by the click"). The draw's animation brought it, so about half a second later than a
weapon taken in the world (not timed). The cause is not looked into: the Iron Longsword may have
been the equipped one already.

**Cause found and fixed 2026-10-30 [M]:** the frame after the inventory closes is long - its
step 0.250 s (inventory-grab-weapon with the take's per-frame line, 10:21) - and counted whole it
used up the 0.25 s that a weapon shown out may stay off the hand, one frame after the equip. Now
a frame counts at most 0.05 s toward that wait (`kTakeAtOnceMaxStepSeconds`, game/WeaponGrab.h;
WeaponGrabTest: one long frame waits, five long frames still fall back). The rerun: on the hand
three frames after the equip, "equipped and drawn - straight into the hand", no draw.

**Step 4 built 2026-10-28 [R/M]: held as an object.** For the Hold take (anything that is not
equipped, and decision (b)), the inventory closes as for the others. In the first world frame the
item is dropped at the hand that closed (`game::DropItemForm`: one of the form, through the
player's RemoveItem with the drop flag and the hand's position; taken off first when worn; never a
quest item). While that hand's hold stays closed, its grab is wanted (`g_inventoryHold` sets
`grabWanted` and the hand for the grab), so the hand's own grab takes the dropped reference as the
grip's click takes a thing in the world. Opening the hold lets it go as any held thing.

Logged:
- "dropped at the weapon|other hand (x y z), held while the hand stays closed";
- "in the ... hand's grab after n s";
- "the ... hand opened after n s - let go as any held thing".

inventory-grab-hold.txt PASS 2026-10-28 09:27 (Linux, headless): the Iron Longsword with the
left hand was dropped at the left hand and was in its grab after 0.05 s. The hand moved, and the
sword was let go when the hold opened after 2.50 s. The picture at "moved" shows the sword at the
left hand.

**Kinds measured 2026-10-28 10:02** (inventory-grab-kinds.txt PASS, Linux headless; the rows from
inventory-row-sweep.txt):
- the Iron Shield (ARMO type 20 = 0x14, the shield bit read as expected) with the left hand:
  "equipped in the other hand";
- an Apple (INGR) with the right hand: dropped at the hand, in its grab after 0.05 s, let go
  when the hold opened;
- the Iron Shield, worn by then, with the right hand: taken off, dropped at the right hand and
  held (decision (b)).

**The torch, 2026-10-28 10:25** (inventory-grab-torch.txt PASS; its row from
inventory-row-sweep-torch.txt): the Torch (LIGH 0002CF9F, kind torch) with the left hand was
equipped in the other hand and hung under "Bip01 L Hand". The torch's own hold took it ("the
hold closed on the torch - letting go drops it, burning"), and the hold opening dropped it
burning, as for a torch taken in the world.

**The bow, 2026-10-28 12:12** (inventory-grab-bow.txt PASS; its row from
inventory-row-sweep-bow.txt): the Iron Bow (00025231) with the left hand closed the inventory and
went to the take's steps: "equipped - drawing". As for the sword, straight into the hand did not
hold, and the bow came by the draw's click.

**Open:** a grip held through the inventory's opening in the headset. Also why straight into the
hand does not hold for an item taken from the inventory (every weapon run: "out, but not on the
hand"). Also whether the dropped
reference's owner or a stack of several is handled (one is dropped; the engine picks the stack).

**Order:**
1. Read the highlighted entry (a log line at a mark in the inventory: name and form ID). Done.
2. The trigger and the closing.
3. The weapon, the shield and the torch in their own hands.
4. The plain item.
5. The deviations as decided.

## Hands, weapon and held objects that push the world — research (2026-09-27)

Asked for: the weapon swung through the room, the hands, and what they hold
should knock into the objects there. Nothing is built yet; this is what the
route rests on.

Read:
- Oblivion is built with Havok 3.1.1 (xOBSE `obse/obse/HavokBase.h`, line 4:
  "oblivion is built with havok 311"). Oblivion.exe carries the class names
  `hkKeyframedRigidMotion`, `hkFixedRigidMotion`, `hkBoxShape`,
  `hkCapsuleShape`, `hkSphereShape` and `bhkMouseSpringAction`.
- xOBSE's physics commands move actors only (their character proxy); none
  pushes a clutter body (`obse/obse/Commands_Physics.cpp`).
- HIGGS (Skyrim VR, github.com/adamhynek/higgs) gives each hand, and the
  weapon, its own keyframed rigid body: `Hand::CreateHandCollision`
  (src/hand.cpp 559-607) builds a box body with the keyframed motion type in
  a collision group of its own and adds it to the world; the weapon's body
  clones the weapon's own collision shape (hand.cpp 755-790). Every frame
  `applyHardKeyFrame` gives the bodies the velocity that reaches the
  controller's pose by the next step (hand.cpp 690-712, physics.cpp 865). A
  keyframed body has infinite mass: what it meets is pushed, it is not.
  A held object is switched to keyframed and driven the same way (hand.cpp
  1677), its motion type restored on release (hand.cpp 3069).
- OBVR already has the pieces for the held object: the body, its collision
  group, the Havok lock, `hkMotion::setLinearVelocity` (GrabPhysics.h).

Derived: the engine has what the HIGGS route needs - keyframed motion
exists in the build. The held object is the nearest step (a body that exists,
driven by velocity instead of the spring); the weapon and the hands need new
bodies made at run time.

Not found (I could not verify these): the addresses of `setMotionType`,
`hkWorld::addEntity`/`removeEntity`, the shape and rigid-body constructors of
3.1.1, whether `hkKeyFrameUtility` is linked in (without it the velocities
are computed by OBVR), a free collision layer, and whether the engine's own
node-to-Havok sync overwrites a keyframed body.
### Built 2026-09-28: the held object pushes

The first step of the route above, for the object in the hand (the body
exists; nothing has to be made). Each frame, with `[Hands] HeldObjectsPush=1`
(default), the held body is given the linear and angular velocity that
bring it to the pose shown in the hand by the next step (gain 0.8, at most
15 m/s and 40 rad/s) - `game::DriveLinearVelocity`, `DriveAngularVelocity`,
tested. The spring stays; the drive takes over once the body is within
35 units (about half a metre) of the hand, so an object pulled from afar
still comes on the spring, and one stopped by a wall is let go by the
engine as before. Keyframed and fixed bodies (motion types 6, 7) are not
driven; nor is an object being stowed.

Read: the body's pose in its motion (rotation columns at +0x10/+0x20/+0x30,
translation at +0x40, from the grab's pivot arithmetic at 0x0066D7DD);
setAngularVelocity at motion vtable +0x58, derived from the pair
0x004D6AF0/0x004D6B30 (+0x54 and +0x58, same shape) and the impulse at +0x5C
(Telekinesis, 0x006A7964). Not seen in the game yet: whether the motion's
pose is where these offsets say, and whether +0x58 turns the body - the log
lines "driving ... the body at most N units from it" and a held object that
turns with the wrist will say.

Not yet: the weapon and the hands. They need bodies of their own, made at
run time; the constructors and hkWorld::addEntity are still to be found.
## Other mods: Put it in its Place - Enhanced Grabbing (2026-09-29, open)

The tester: "wie interagieren wir mit [nexusmods.com/oblivion/mods/19847]
was das vr grabbing angeht? wäre ja ein match made in heaven".

- **What it is** (its Nexus page, read 2026-09-29): shadeMe's OBSE script
  mod, version 0.5 "FiNAL" (2010). It overhauls the Grab key: grabbing an
  owned object is no crime any more, and NPCs watch, judge and react
  instead; thrown things make noise NPCs investigate; owners put thrown
  things back; a toggled grab (tap to hold, tap to let go) with an
  "Auto-Flinger"; slapping, snatching from actors, locking objects in
  place, equip on activate while grabbed; it works with telekinesis. An
  INI switches the parts.
- **How OBVR grabs** (read in OBVR): with the vanilla grab. The grip holds
  the game's Grab key (Z, `game::HandControls`), the engine's own grab
  (player +0x574, the spring) holds the object, OBVR only moves where it is
  pulled and gives the throw its speed. **Derived:** whatever the mod reads
  of the vanilla grab - the Grab control held, the grabbed object moving -
  OBVR produces too, so most of it should see VR grabs as grabs.
- **Where it could clash (derived, not verified):**
  - its toggled grab - a tap of Z starts, a second tap ends - against a
    grip that holds Z for as long as the hand is closed; it would want to
    be switched off in its INI;
  - its Auto-Flinger and OBVR's throw both setting the object's speed;
  - which object it thinks is grabbed: if it asks the crosshair
    (`GetCrosshairRef`) when Z goes down, it gets OBVR's pick, which runs
    from the hand while a grip closes (`SetWorldPickHandRay`) - likely the
    same object, not checked;
  - crime: OBVR's stow takes an owned object as activate does (a crime);
    the mod changes only the grab's crime.
- **Not verified at all:** the mod is not installed here and its scripts
  have not been read (they are in its ESP; the download needs a Nexus
  login). To settle it: install it into a test profile, read the scripts
  (TES4Edit), then a hand-script scenario that grabs an owned object in
  front of its owner.

**Seen with the mod, beta 9 (a Quest 2 tester, 2026-11-19; docs/controls-spec.md, "Beta 9
reports").** Two clashes, both fixed in OBVR, not yet seen in the game:
- The grip put the grab key down on a living NPC (a hand at someone's chest, in a fight or a
  talk) - the mod's pickpocket, and the tester was accused of theft. The grip's grab key now
  never goes down on a living one (`game::GrabMayTakeTarget`).
- A grab outlived its key: the hand opened, the engine's grab kept the dagger, which hung before
  the hand. The cause is the mod's toggled grab (its INI's ToggleGrab, default 1): on the key's
  down its grab script holds the key itself (OBSE holdKey) until the next down. OBVR turns the
  toggle off whenever the grab key may go down (`game::PiiiPToggleGrabToTurnOff`) - a grip is a
  hold already. The clash this section foresaw above ("it would want to be switched off").

## Arrows that stick (2026-11-25)

A Quest 2 tester, 2026-11-25: "Arrows stuck in training targets / wood etc cannot be recovered as
they cannot be grabbed, please make these grabbable so i can recover them as training then
becomes a real big expense."

- **What a shot arrow is** (read in the EXE; `../OBNG/knowledge/arrow-projectiles.md` has the
  addresses). It stays an ArrowProjectile reference for its whole life, with the ammo as its
  base form, in its cell's object list, with a scene node - so `game::FindNearestItem` finds it
  like any item and the ring comes up on it. Its state is at +0x60 (0 flying, 1 hit this
  frame, 2 at rest, 3 fading), what it hit in a record at +0x5C whose first word is the kind:
  0 an actor, 1 another reference's body, 2 the land, 3 bounced off, 4 the flight ran out.
  Stuck (kinds 1 and 2) its Havok body stays keyframed; bounced or run out (3 and 4) it is
  dynamic clutter. On the land the Havok material decides (`0x0060BAC0`): the codes 0, 3, 5,
  10, 11, 13, their stair kinds 15, 18, 20, 25, 26, 28, and 30 bounce it - by NifSkope's
  nif.xml stone, glass, metal, heavy stone, heavy metal, chain and the elevator - every other
  keeps it (cloth, dirt, grass, organic, wood, snow). A hit on another reference's body is
  decided in `0x0060B120` (not read through).
- **Why nothing took a stuck one.** The engine's grab refuses a keyframed body (motion type 6
  at `0x0066D5EF`), so the grip's grab key went down for nothing; and the activate button was
  kept from loose items (TakeOnlyByHand, on by default until 2026-11-25,
  `vr::ActivateWithheld`). Vanilla takes it by
  activating it: the reference's activate to the ammo's to the player's pick-up (`0x004DD260`,
  `0x004B28E0`, `0x00660910`) - the pick-up sound, one arrow into the inventory, the reference
  gone, no owner asked. A loose arrow (kinds 3 and 4) was never the problem: the grab holds it
  and the chest stows it.
- **Built.** A grip closed with a stuck arrow at that hand - within the reach where it would
  grab an item, or pull one (GrabReachMetres, PullReachMetres with the laser on it) - takes the
  arrow the way the game's activate does (`game::TakeIntoInventory`), once per closing; the
  hand that took one grabs nothing else until it opens (`game::StepArrowTake`,
  game/StuckArrow.h; `TakeStuckArrow` in camera/hands/Grab.cpp). "Stuck" is: an
  ArrowProjectile, at rest or fading, with a hit record of kind 1 or 2 (`game::IsStuckArrow`).
  The log says "Arrow take: <ref> taken where it stuck (state, in the ground / a thing's
  body), <distance> from the weapon / other hand". stuck_arrow_test: every state and kind,
  one take per closing, a grip already closed, the take waiting while something is in the
  grab.
- **Measured** (Linux, headless, the stand-in runtime, `arrow-take.txt`: in the Chorrol
  Fighters Guild's basement an arrow shot from a metre into the chained doll, the weapon hand
  brought to it, the grip closed). The log lists every arrow of the cell at each mark ("Arrow
  take: at the mark arrow ...").
  - Before (main a9ff91a, OBVR.dll 32026f9e, 20261125-105735-slot3, FAIL): the ring's item is
    the arrow, the crosshair is on it; "grab - right grip took 22E6DFB8 ..., key 5A down",
    then "the engine did NOT take it"; after the hand opened the arrow is still the nearest
    item, 11 units from the hand.
  - After (20261125-112315-slot4, PASS): "state 2, hit record there, kind 1: stuck, the grip
    takes it - the item at the hand", then "Arrow take: 2241E9C4 taken where it stuck (state
    2, in a thing's body), 10.9 units from the weapon hand - taken"; at the next marks the
    cell has no arrow and the hands' search finds nothing.
  - The stuck arrow goes with the hanging part it is in: its position read 7 -462 -533,
    6 -460 -532 and 6 -457 -534 at three marks of one run.
  - Where it did not stick: shot level past the doll into the basement's stonework, steeply
    into the harness save's stone floor, and into the ground of the meadow at Tamriel -13 21
    it read state 2, kind 3 - bounced, lying loose - and the engine's grab held it ("Hands:
    holding ... (form type 22 ...)") with the old build and the new alike. Which material the
    meadow answered was not read.
  - Not measured: an arrow in the land (kind 2; none of the shots made one), a fading one
    (state 3), the other hand, the pull's reach beyond the hand, the headset.
- **Left alone:** an arrow in a body (kind 0) - the hit already puts every second one into
  that body's inventory (`iArrowInventoryChance`), a take of the reference would double it; a
  flying one; a magic projectile (another class).
- **An arrow in a body is no item for a hand (2026-12-10).** A tester on 0.3.0: "whenever I have
  arrow embedded in my body I am unable to interact with anything, prompts don't appear. I have
  to wait for the arrow to disappear." The hands' item search found the kind-0 arrow like any
  ammo; the one in the player's own body is within reach of a hand wherever the player goes, so
  it kept the pick, the engine's pick was aimed at it from the hand, and nothing else got its
  prompt (derived from the code; the arrow in the player itself was not reproduced - no archer
  of the harness shot the scripted player). `game::FindNearestItem` now leaves out an arrow
  whose hit record is of kind 0 (`game::IsArrowInActor`, stuck_arrow_test). Measured
  (`arrow-in-body-pick.txt`, an arrow shot into a frozen guild member, the hand brought to it):
  before (main 1f8e9b1e, 20261210-133550-slot2) "the hands' search found <the arrow> (valid 1,
  right hand, class 2, 14.2 units)"; after (20261210-133750-slot1, PASS) the arrow reads "kind
  0: in a body, left alone" and the search finds nothing. An arrow hitting an actor frozen in
  its block bounces off (kind 3) - the scenario freezes the cell on arrival for that reason.
- **Decided here, Nadi's to overrule:** the arrow goes straight into the inventory, as vanilla's
  activate does, and is not first held in the hand. Freeing it into the hand (its body set
  dynamic, as the engine's own bounce does) would be the Blade & Sorcery way: medium, an
  engine write this does without.

## Things with a fixed part (2026-11-25)

The same tester: "Training dummies and some signs have a weird bug where they seem to give a
connected beam of wood or iron that is a physics object, as if its part of the model and its
breaking it. It feels terrible and the dummy is useless when it happens ... common with dummys."

- **What they are** (read from Oblivion.esm and the meshes' Havok blocks): one reference of many
  rigid bodies joined by constraints, a few of them fixed. ChainDoll01 (00000E06, a static):
  23 bodies, 5 fixed (the root node's beam, two supports, two feet), 18 hanging on 20 ragdoll
  constraints and a hinge. The arena's doll, the heavy bag, the heavy target and some fifty
  hinged signs are built the same way, and so are the prison's chains and the hanging lamps.
  329 meshes of the game have two or more bodies and a constraint - but 205 of them are items
  whose bodies are all free (amulets, a cuirass on the ground), so "several bodies" is not the
  test.
- **Cause.** No fixed body turns loose. A fist is a closed grip, and a closed grip within the
  grab's reach of anything not alive put the engine's grab key down (`GrabMayTake`). The
  engine's grab takes one hanging part - vanilla then tugs it on its spring. OBVR's hold is
  written for a thing of one free body: `game::StepHeldObject` puts the reference's **root
  node** on the hand, the grab physics gives the grabbed body the player's group and, let go,
  sets it to the root node's pose. On such a reference the root node is the frame: the beam
  was drawn in the hand, and the part came back at the frame's place in the player's group,
  where it no longer met the hands. Nadi's own Windows log of 2026-11-22 has the same chain on
  statics ("holding 8A838A74 (form type 1C, bound radius 145.5) - in the hand as it lay").
- **Fix.** A reference with a fixed or keyframed rigid body under its node and free ones
  beside it - a frame with parts hanging from it - is anchored (`game::IsAnchoredThing`,
  `game::RefMayBeCarried`, game/AnchoredRef.h; the walk asks each node's rigid body for its
  motion type, an actor is exempt). The grip's grab key stays up on it: the hands' own
  bodies push its parts, a fist punches it. Asked once per thing under the grip and again
  every 15 frames (`game::MayCarryKept`), not every frame. A hold of such a thing begun another
  way - the grab key itself - is left on the engine's spring, its frame where it stands
  (`StepHeldObject`). anchored_ref_test: the census, what is carried, the answer kept.
  - Only a frame with free parts beside it counts. A thing whose bodies are all fixed or
    keyframed - the floor, a wall, a door - keeps the key as it was: the engine's grab refuses
    it by itself, and the key has to go down there, because the pick through a hand at an item
    on the floor often meets the floor first and the engine's own grab then takes the item.
    The first cut of this fix kept the key up on every fixed body, and `weapon-pull.txt`
    failed on it (2026-11-25, 20261125-105925-slot2: "the grab key stays up" on the floor, the
    sword not pulled); with the rule as it is now it passes (20261125-110244-slot3).
  - The walk tells a rigid body by the hands' own bodies' class (`game::HavokBodyOfNode`).
    Without the hands' bodies it reads nothing and the grip is as before.
- **Measured** (Linux, headless, the stand-in runtime, `dummy-fist.txt`: the Chorrol Fighters
  Guild's ChainDoll01, reference 0001DB3F; the weapon hand at its hanging parts, the grip, the
  trigger and the curled fingers closed together, the hand moved and opened, at three
  depths).
  - Before (main a9ff91a, OBVR.dll 32026f9e, 20261125-103843-slot2, FAIL): "grab - right grip
    took 192219F0 ..., key 5A down", "Hands: holding 192219F0 (form type 1C, bound radius 168.2
    units) - in the hand as it lay, the marked side in the grip, turning with the wrist", "its
    filter 0126810A, group 294 -> the player's 9", "the engine TOOK it", and at the release
    "placed where it was seen". Filmed (the grip alone, the hand moved 20 cm aside and back):
    the whole doll comes to the hand and goes with it.
  - After (20261125-112315-slot1, PASS): "grab - 192219F0 under the hand (form type 1C) hangs
    from a fixed part, 5 of its 23 bodies fixed - the grab key stays up", no "Hands: holding".
    The 5 of 23 are the mesh's numbers. Filmed: the doll stays hanging while the hand moves
    through its place.
  - Unchanged beside it, same build: weapon-grab, weapon-pull, pick-hold, holster-pull,
    reach-open, door-grip-push, fist, grab-mod-toggle, bow-by-hand PASS. stow, take-only-by-hand
    and fist-armed FAIL with the old build and the new alike (known since 2026-09-27 and
    2026-10-11, docs/hand-script-harness.md).
  - Not measured: a hinged sign, the arena's doll and bag, the prison's chains (the rule is
    the same; none was run), a hold begun by the grab key itself, the headset - whether a fist
    now punches the doll the way the tester liked it is theirs to say.
- **Decided here, Nadi's to overrule:** such things can no longer be pulled by the grip, only
  punched and pushed. Keeping vanilla's tug (the part on the engine's spring, nothing placed
  in the hand) is possible and medium: the hand's body and the spring would then work against
  each other at the palm, which wants a headset.

## Order

Built first: 1, 2 and 4 (the tester's choice). Next: tune 1 and 2 in the
headset (curl axis and sign, palm offset), then 3(a) for large objects, then
5.

## Test in the headset

1. **Pick up a potion.**
   - The fingers close around it.
   - It sits in the palm and turns with the wrist.
   - The log says "Hands: holding ... small: fixed in the palm".
2. **Pick up a larger object** (a plate, a basket). It is on the spring,
   with the touched point at the palm and the fingers closed.
3. **Fingers bend the wrong way?** Make Grip curl negative. If they bend
   sideways, the axis is wrong; report that.
4. **Object in the wrist or too far out?** Move Held object distance in
   2 cm steps.
5. **Let go and throw.** It flies with the hand's speed. Watch for a jolt
   at the release.

## State-change audit (2026-11-28)

Checked against `D:/Modding/claude-md-state-changes.md` ("State changes without glitches or side
effects", P1-P8 and its verification section). Code read on origin/main 5214464 (all file:line below are origin/main's; the working copy at
88dae75 is 108 commits behind it), nothing run. R = read, D = derived, G = guessed.
Findings 1-6 and 9 are about weapon places and holsters. They belong to free-weapons-spec.md,
which another session is editing, so they are recorded here.

Findings:

1. **The hip sheath is hidden by two separate decisions** (P3; free-weapons-spec). The hide for
   a one-hander kept at a shoulder is computed twice per frame with differently built inputs.
   In camera/CameraHook.cpp:7343-7350 it uses `c.fullVrMode && leftHanded`, with keptAt None
   outside Full VR. In camera/hands/KeptOnBodyStep.cpp:88-91 it uses `hands.leftHanded`, gated
   by `in.enabled`. Today they agree inside Full VR (D). Fix: build the `SheathMirror` once a
   frame and pass that one value to both.
2. **The hip sheath hide depends on the body IK running** (P1; free-weapons-spec).
   `StepBodySheaths` returns early when `!g_frame.valid` (game/BodyIk.cpp:1441-1443), and it is
   only called while the body is wanted (CameraHook.cpp:7307-7356). On a frame where the body
   is drawn but the IK frame is invalid, the game's sheathed one-hander shows at the left hip
   although it is kept at a shoulder. [R the gates; D the frame; whether such frames occur: not
   verified] Fix: write the hide even without a valid IK frame, or hide the body on that frame too.
3. **A kept copy can be hung at a hidden or mirrored scale** (P2, P4; free-weapons-spec).
   `Hang` takes the copy's pose, including the scale, from the live `SideWeapon` local
   (game/KeptOnBody.cpp:252-259; KeptOnBodyLogic.h `KeptHipLocalFor` keeps `left.scale`) and
   never poses it again. The kept step runs before the body step (CameraHook.cpp:7298 before
   7356), so it relies on the previous frame's give-back. That give-back runs only in
   AfterWorldRender (render/SceneRenderHook.cpp:339, 443, 583). After a frame with no world
   render, the node still holds the hidden write (scale x0.001, game/SheathHideLogic.h:15-19),
   and a copy hung then stays nearly invisible as long as it hangs. [R; D] Fix: pose the copy
   from the `BoneWrite`'s base (the game's own local), not from the node.
4. **A dropped or sold kept item stays at the hip for up to 90 frames** (P4; free-weapons-spec).
   Pack counts are re-read when the places, potions or equipped weapon change, otherwise every
   `kRecountFrames` = 90 (KeptOnBodyStep.cpp:15-17, 45-48). An item dropped or sold from the
   tablet with the world running can therefore show at the hip and on the ground at once for
   about a second. [R cadence; D what is seen] Fix: recount when the inventory changes or a
   menu closes.
5. **Taking from a hip place: there may be a frame with the item nowhere** (P4;
   free-weapons-spec). The copy goes the frame the equipped id matches (`KeptShown::Equipped`,
   KeptOnBodyLogic.h). The engine's model appears at SideWeapon one frame after the equip, and
   on the hand only through the take's hang (free-weapons-spec "The take's last three frames":
   +1 at the hip, +3 on the hand before the hang). Whether a frame has neither the copy nor the
   model was not measured. [G] Fix: keep the copy until the engine's model reads on the hand or
   the sheath. Add a per-frame "hip shows / hand shows" line to holster-pull.txt and read it frame by frame.
6. **Taking a torch or shield from a hip: the same risk** (P4). `worn` is read every frame
   (KeptOnBodyStep.cpp:82-86) and drops the copy the frame the game counts the item worn, while
   the torch's model in the hand comes with the equip's 3D update. [G] Same fix and test as 5.
7. **Spell orb** (P5, P2, P8; game/SpellOrb.cpp).
   - It is shown and hidden by flipping the cull bit, and lingers for `kLapseFrames` = 2
     (:17, :117). After the release it stays up to two frames and then vanishes with no fade.
     Whether the bolt appears in the frame the orb goes was not checked. [R; G the look]
   - On the first charge the model is loaded inside the frame (`Ensure` -> `LoadModelCopy`,
     :75-100). Visually prepare-then-show holds, but a disk load in a frame risks a stutter. [G]
   - Between charges the hidden copy stays as a child of the hand bone. That caused the finger
     bug above (2026-11-26). origin/main now also names the orb outright (`IsSpellOrbNode`,
     SpellOrb.cpp:104, used at game/HandGrip.cpp:312). Any other reader of the hand's children
     has to make the same exception. [R]
   - Fix: preload the model at the charge's start, and keep the idle copy off the hand bone.
8. **Place circles** (P1, P5; vr/PlaceNear.h, camera/hands/HolsterNear.cpp).
   - Complies: one target per place from both hands, a 0.2 s fade in and out
     (PlaceNear.h:19, `StepPlaceNearAlpha`), the log says each change.
   - Pops: hidden at once when the head is invalid (HolsterNear.cpp:79-81), then shown again at
     the old alpha. [R]
   - `EndHolsterNear` leaves each layer's alpha at 1.0 (:94) and relies on the next step's Hide.
     `Show` is called before `SetAlpha` (:84-87), so a newly shown layer could be composed once
     at a stale alpha. [G]
   - The held potion is last frame's reading (:22-23), one frame late at a take or a let go. [R]
   - Fix: call SetAlpha(0) before Show, and reset a layer's alpha to 0, not 1.
9. **Holstering, already recorded in free-weapons-spec** (P4, P5). The hilt swing at the hip is
   fixed (its "Fixed 2026-11-26"). The weapon stays in the hand two or three frames past the
   let go ("Changed 2026-11-22", D). One wrong frame at a switch of hands is open ("Step 1, the
   body filmed"). The scenarios against the moved sheath code are not run ("Not run yet",
   paused 2026-11-26). [R]
10. **Input across a switch of hands** (P7). Each grip's click and hold edges are being moved to
    stay with the hand across the switch. That is uncommitted in the working copy by another session
    (vr/GripHold.h `StepClickClosed`, vr/HandMode.h `rightGripClosed`), not in origin/main, the right direction
    against a double trigger. Not audited further. [R]

Complies (R): the sheath nodes are held through the draw and the sheathe and eased back over
0.15 s (game/SheathHoldLogic.h). The hip is hidden by scale, not by taking the node away, so it
comes back in place (SheathHideLogic.h). Every body or sheath write stays through both eyes'
renders and is given back once after them (SceneRenderHook.cpp:581-584; the mirror's render, which runs inside AfterWorldRender at CameraHook.cpp:7750-7753 before the give-back, sees the same writes).

Not verified:
- Nothing run. No frame-by-frame record of a take from a hip or shoulder place, or of a let go
  at one, shows the item in exactly one place on every frame. film-flicker exists only for the
  hilt swing.
- Not stressed: a low frame rate, quick repeated takes and let-gos, a let go cut short by a menu.
- The look of the spell orb's end, and whether IK-invalid frames with the body drawn occur.
- The torch and shield hold code (game/Torch*, ShieldShape) was not read for transitions beyond the kept copies.
