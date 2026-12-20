# Next up

Agreed with the tester on 2026-09-25 as the next things to build in Full VR.
Each entry says what is wanted, what is known, and what has to be found out
first. Nothing here is started.

## Windows headset run of 2026-12-19

### Changes for the 2026-12-20 headset retest

The archive on the Games drive confirms OBVR.log ends in the menu at 22:51. OBNG.log continues to 23:13.
The first three causes below remain hypotheses. Native tests cover the decisions.

1. During combat, incidental arm and torso contact leaves the arm bones under animation control.
   Intentional holds still use physics. Check both blocked and unblocked swings.
2. When the player's own blade stops the off hand, a fresh grip can also take the handle at
   the controller position before contact. Walls, other actors and shields get no retry.
3. Fitted hands use palm half-thickness plus clearance at walls. Bracing starts at 3 cm instead
   of 8 cm and rests closer. Object collision meshes and the configured grab range are unchanged.
4. If the primary log cannot open, the process tries OBVR.log0 through OBVR.log9 in order.
5. After the second adjustment (7faecb9d), the reins start braking past 2 cm and reach full braking
   at 6.5 cm. See [Riding by the reins](riding-reins-spec.md) for the short pull and feedback checks.

### Linux harness follow-up, 2026-12-20

The deployed DLL (7faecb9d) passed these checks in isolated light slots without SteamVR.

- `two-hand-grip` 20261220-161901-slot2 took, slid and released the grip. The script widens
  the grip range and does not reproduce the end of a long session.
- `hand-brace` 20261220-161901-slot3 missed the old floor and table endpoints. In
  20261220-162142-slot2 the hand stayed free there and braced after moving another 6 cm.
  The wall, back of hand, fingers-first and fist checks passed. Loose objects remain untested.
- `blade-parry` 20261220-161901-slot4 opened the grip and sheathed the sword before the sweep.
  Keeping it held in 20261220-162142-slot1 produced two fully blocked parries. This scenario
  does not measure the opponent's weapon rotation.

### Original report

Run 22:51-23:13, OBVR a0dbee9d (MSVC build, e3883e08), OBNG 0.1.3. **No OBVR.log of it exists** (bug 4);
OBNG.log, the INIs and the .log0 files are in `OBVR-run-logs/2026-12-19-play`. Nothing below is reproduced
yet; causes marked as guesses are starting points, not findings.

1. **Enemies' weapons spin through 360 degrees in a fight, like a helicopter's rotor** - when the blow is
   blocked, and also when it is not. Not known: which weapons, whether the arm turns along or only the weapon
   in the hand. Guesses, to be split by one switch at a time: `[Hands] LivingPhysics` (a blade in someone's arm
   hands that arm to Havok; on since 2026-12-10), the stagger's mirrored animations, OBNG's animation routes.
   First step: a harness fight with the enemy's `Weapon` node's turn against its hand bone logged a frame.
2. **At the end of the run the off hand could no longer take the two-hander's grip.** Worked before in the same
   run. Guess: a state left behind (an off hand still counted as holding, braced on a surface - new since
   2026-12-18 - or roles swapped). First step: log why a closed off-hand grip near the grip is refused, then
   the two-hand hold after a brace, a grab, a torch, a role swap and a load.
3. **Many objects have invisible borders: the hand stops or takes hold before it reaches the mesh, although there
   is still room to the mesh.** Not known: which objects, and whether it is the push, the grab or the brace.
   Guess: the hand meets the object's Havok collision shape (often a coarse box or hull, larger than the mesh),
   now also with every finger (2026-12-18) and with the brace. First step: log the collision shape's distance
   beside the mesh's nearest point (`NearestVertexOf`) for a handful of common objects.
4. **The log of a second start is lost.** Read from the files: Oblivion was started twice at 22:51; the first
   process held `OBVR.log` (opened with FILE_SHARE_READ only), so `log::Open` of the second failed and the run
   that was played logged nothing (OBSE's own log went to `obse.log0` the same way). Fix: fall back to a second
   name (`OBVR.log0`) when the file cannot be opened. First of the four: without it the others stay blind.

## 1. Block only at 90 degrees to the attacker's blade

**Wanted.** A block with the weapon counts only when the player's blade meets
the attacker's roughly at a right angle. Default on, can be switched off.
Shields always block when raised (the left-hand gesture, unchanged).

**Known.**
- The weapon guard (`vr::IsWeaponGuard`) already decides when the raised
  weapon blocks: hand up and ahead, blade across the body, nearly level.
- The blade direction is the controller's forward axis, the one the strike by
  motion uses (`game::BladeInWorld`).

**To find out.**
- The attacker's blade direction during its swing: the NPC's `Weapon` bone
  world transform (the same node name the player's first-person skeleton has;
  the NPC's third-person skeleton not yet checked).
- Which NPC is attacking the player at that moment (its process's current
  action is an attack, `kActionAttack`, and its combat target is the player).
- Whether holding the block key only while the angle is right is enough, or
  whether the engine's "blocked" decision has to be hooked to veto a hit.
  Since 2026-09-26 the decision is known (docs/combat-comfort-spec.md, "How
  vanilla decides a block"):
  - A hit is blocked when the target is in the Block action and the attacker
    is within `fCombatHitConeAngle` of the target's body heading
    (0x006131D0).
  - That check is one call with a yes or no answer at 0x005FF83E, the place
    for a veto per blow.

**Built 2026-10-14 (the tester: "ja auch für schild aber dann wesentlich
großzügiger"; "gibt es hier angriffswinkel?").** The veto sits in the block
cone's reroute of that call (`game/BlockCone`, `AngleKeepsBlock`): with the
engine's own yes, the rule judges the guard the frame left
(`game::BlockAngleFor`, `game/BlockAngleLogic.h`, block_angle_test):
- *The weapon*: the player's blade (the blade's step's span, in the world)
  and the attacker's (their `Weapon` node read at the blow,
  `game::ReadBlockBlow`) have to cross within `BlockBladeDegrees` (30) of a
  right angle; without a blade on the attacker, the player's blade across the
  line to the attacker's centre (their skeleton's bound). The guard pose is
  then any raised blade not pointing along the view (`IsWeaponGuard`,
  `anyAcross`): upright against a sideways slash, level against a chop -
  before, only the level blade across the body was a guard, and a horizontal
  slash could never have crossed it.
- *The shield*: the disc's face (its normal, either side) within
  `BlockShieldDegrees` (70) of the line to the attacker's blade, or to their
  centre without one.
- The rule only takes blocks away; the engine's cone (35 degrees, along the
  view with BlockFacesView) stays underneath. The fists' and the bow's
  guards, a block the engine has on its own, a guard it cannot read (no
  span, no disc) and an attacker that is no character or creature (an
  arrow) are the engine's as before. `[Hands] BlockByAngle` (default on),
  settings "Block by angle", "Block: blade slack", "Block: shield slack".
- Harness `block-angle.txt` PASS (Linux, 2026-10-14): a bandit's blows at
  the level guard read 56 (through), 61, 88, 83 and 61 degrees between the
  blades; at the upright guard 64 to 67 (blocked) - the engine's cone said
  "3 to 10 degrees off the view, blocked" for each. The shield is unit-tested
  only (no shield in the harness save).
- **Headset (the tester, 2026-10-14 evening): "blocken auch [geht] aber die
  höhe der kreuzenden waffen scheinen egal zu sein. notiere dir das noch
  anpassen wie es erwartet wäre."** His two sessions: 9 blows at the weapon
  guard, 27 and 42 degrees through, 70 to 84 blocked. The rule read the
  angle between the two blade *lines* only - where the attacker's blade
  passed, above or below or beside the player's, did not enter, so a blade
  held high "crossed" a cut at the belly.
- **Built the same night (the tester: "die Höhe der kreuzenden Klingen ist
  nicht mehr egal. same für: Distanz der Klingen am Schlag"): the blades
  have to meet.** With the angle, the attacker's blade has to pass within
  `[Hands] BlockReachUnits` (40, 0.57 m) of the player's at the blow - the
  segment-to-segment distance, as the parry's `BladesMeet` reads it, here at
  the hit's moment (`BlockAngleVerdict::units` and `met`, block_angle_test);
  at the shield their blade's distance to the disc, its radius and thickness
  counted (`SegmentDiscDistance`); without a blade on the attacker their
  skeleton's bound, a ball, to the blade or the disc. 0 asks no distance.
  The "Block angle" line carries the distance ("37 units off (at most 40)")
  and names the part that failed ("THROUGH, the guard stands wrong" for the
  angle, "THROUGH, the blow passes the guard" for the distance); a settings
  row "Block: reach (units)". The 40: the harness run of 2026-10-14 20:11
  (`block-angle.txt`, the level guard at chest height, CombatReach 85)
  logged the attacker's blade 16 to 37 units from the player's at nine blows
  ("Parry: a blow at the player ... from ours"), so 40 keeps every one of
  those and refuses a guard a hand's height above the blow.
- **Measured the same night.** Harness `block-angle.txt` PASS (Windows,
  2026-10-14 21:52, the three phases; degrees between the blades / units
  apart): the level guard 83/27, 80/37, 58/14 (through by the angle), 89/5,
  64/15; the upright guard 63/10, 64/19, 67/30, all blocked; the guard 55 cm
  over the eyes 65/65, 88/84, 87/64, 79/86, 86/44, 62/66, 62/66 "THROUGH,
  the blow passes the guard" and 46/77 by the angle - every blow at the high
  guard through, as predicted. The tester's own session just before it
  (21:39 to 21:49, the same build): "wirkt gut soweit" - 15 blows at the
  weapon guard, 5 to 55 units apart, blocked at 66 to 90 degrees, through at
  33 to 59; every through by the angle, so the reach took none of his
  blocks away (the one blow 55 units off was through by its 49 degrees
  anyway). The shield is not tested ("schild nicht getestet").

## 2. Directional power attacks

**Wanted.** A heavy swing performs the power attack of its direction -
forward, backward, left, right, standing - chosen by the swing's direction
relative to the body, so the Blade, Blunt and Hand-to-Hand perks that hang on
them (knockdown, disarm, paralysis, ...) apply.

**Known.**
- In the game the direction comes from the movement key held while the power
  attack is made (UESP, Oblivion:Combat: "The attack you perform depends on
  which way you move as you attack").
- The strike by motion calls `AttackHandling` (0x005FEBF0) directly with the
  power-attack flag; no animation runs, so the direction the engine would
  read from the animation group does not exist. Whether the perks are applied
  on that path at all: not verified.

**Built 2026-09-29 (the tester: "die entsprechende richtung die man macht
können wir dann an oblivion übergeben").** Read: AttackHandling takes the
direction from the attacker's current attack group, the low byte of
AnimData+0x42 (GetAnimData at vtable +0x164; read at 0x005FF355 and
0x0060028E), and keys everything on it - the damage bonus by mastery
(0x00546BA0: standing Apprentice, sides Journeyman, back Expert, forward
Master; a group outside 0x16..0x1A is 1.0, so the strikes by motion so far
had no power bonus above Novice - derived), knockdown on backward and
paralysis on forward power attacks (0x006002C3..0x0060040B), disarm on the
sides (0x005FC090). OBVR now sets that byte for the strike and puts it back
after: 0x16 standing, 0x17 forward, 0x18 back, 0x19 left, 0x1A right for a
power swing, 0x14 (AttackLeft) for a light one. The direction is the
hand's way since the swing began, in the head's frame: mostly up or down is
standing, else the stronger of across and ahead (`ClassifyPowerSwing`,
hand_mode_test). The swing log names it ("a left power swing"). Not seen
in the headset: the perks' effects on a target.

**Headset (2026-09-29):**
- The tester saw a weapon fly away once, which is the sideways disarm.
- The log had power swings left, right and standing, never forward or back.
- The reason: `PowerSwingMetres` is 1.2 m of hand travel, and a thrust ahead
  or a pull back cannot reach that; an arm reaches 50–70 cm.
- The fix: forward and back now have their own length, `PowerThrustMetres`
  0.45 (`vr::PowerMetresFor`). The direction so far decides which length the
  running swing needs.
- **The blow's own direction (2026-09-29).** The tester asked for it:
  "powerattacks brauchen in full vr mode keine bewegungsrichtung mehr.
  stattdessen einfach die schlagrichtung". A pull back to the body was "dumm
  und nicht machbar in VR". The mapping (`vr::ClassifyPowerSwing`):
  - chop down: standing (the damage bonus);
  - strike up from below: the engine's backward one (knockdown, Expert);
  - slash across, left or right: sideways (disarm, Journeyman);
  - thrust ahead: forward (paralysis, Master), at the thrust's 0.45 m;
  - a pull back: standing.
  All five of the engine's power attack groups (0x16..0x1A) are reachable.

**To find out.** Where the engine keeps the current power attack's direction
(the process's animation group or a field beside the current action), and
where the perk effects are applied - so a motion strike can set the direction
before the hit, or apply the effect itself.

## 3. Fatigue for normal and power attacks

**Wanted.** Every strike by motion costs fatigue as a real attack does, a
power attack more.

**Known.** The strike by motion has no animation, so whatever the attack
animation charges is not charged. Not verified that nothing is charged.

**To find out.** The game settings behind the attack's fatigue cost (the
fFatigueAttack... family) and the call that applies it, so the same cost is
taken from the player's Fatigue actor value per strike.

**Built 2026-10-14 (the tester: "ausdauer, nehme an selbe formel wie
vanilla").** Read in the executable: the attack update 0x005FCAB0 charges an
attack right after its AttackHandling call through 0x005E4010 - the cost
0x00547560 = (fFatigueAttackWeaponMult x weight + fFatigueAttackWeaponBase)
x fPowerAttackFatiguePenalty on a power attack, the weapon's weight at
+0x7C, none for the fists, bows and staffs skipped - and 0x005E07D0 takes it
off the fatigue. The strike by motion calls AttackHandling directly and never
reached that update, so nothing was charged. Now every swing that may strike
by motion is charged once as it ends, hit or miss, through the same two
engine functions (`game::SwingFatigueFor`, melee_hit_test;
`game::ChargeSwingFatigue`): the weapon hand with its weapon's weight, the
other hand as a fist. Always on: the setting it had first was removed the
same day (the tester: "muss immer an sein"). Headset 2026-10-14 evening: "ausdauer
beim angriff geht wie erwartet" (38 swings charged over his two sessions, 9.4 a light swing with a
weight-24 weapon). Harness `swing-fatigue.txt` PASS: a longsword
(weight 20) costs 9 a light swing and 45 a power swing, so the game's live
base is 7 and the penalty 5 - the executable's own default base is 8, the
7 presumably comes from Oblivion.esm (not read). Moving the hand fast with
the weapon drawn is a swing and costs too, as its swish says. Headset open.

## 4. A held object collides with the world

**Wanted (2026-09-26).** An object in the hand collides with other objects
while it is held, as it already does once it is thrown.

**Known.**
- A held object that is attached in the hand is placed every frame with
  `SetTranslationAndRotation` (bhk vtable +0xA0, inside the Havok lock), as
  a teleport, not as a motion. Havok does not resolve a teleport against what
  it lands in, so the object passes through others. This is derived from
  how it is placed. I have not verified whether Havok pushes the others aside
  or ignores them entirely.
- While held, the body also carries the player's collision group
  (`GrabPhysics`) until it is clear of the capsule; that group does not
  collide with the player.

**To find out.** Whether driving the body by velocity towards the hand
(setLinearVelocity, hkMotion vtable +0x54, with the same target point) keeps
the feel of the hand hold while letting Havok stop it at other objects, as
Alyx-style hands do. The price is a lag behind the hand when something is in
the way, and the throw has to come from that motion.

## 5. Thrown objects deal hand-to-hand damage

**Wanted (2026-09-26).** An object thrown at an NPC deals the player's
hand-to-hand damage, scaled by how hard it was thrown:
- up to a throw speed that can be set, the damage of a normal hand-to-hand
  strike, rising with the speed;
- above it, the damage of a power hand-to-hand strike.

**Known.**
- Vanilla hand-to-hand damage (UESP, Oblivion:The Complete Damage Formula):
  Health = fHandHealthMin + (fHandHealthMax − fHandHealthMin) ×
  (Strength/100 × fHandDamageStrengthMult) × (skill/100 × fHandDamageSkillMult),
  by default 1 + 10.5 × Strength/100 × skill/100. The skill is luck-modified.
  A power attack multiplies it by 2.5, or by 3 for a standing one from the
  Apprentice perk. It also damages fatigue by 1 + 0.5 × Health.
- The strike by motion already calls `AttackHandling` (0x005FEBF0) with an
  NPC as the target and a power-attack flag. That path computes the damage
  from what the player has equipped, so with a weapon drawn it would deal
  weapon damage, not hand-to-hand damage.

**To find out.**
- How to notice that a thrown object has hit an NPC:
  - a Havok contact between the thrown body and the NPC's character proxy;
  - or a test along the flight, as the strike by motion does along the blade.
- Whether `AttackHandling` can be made to take hand to hand for this one
  call, or whether the damage should be computed from the formula above and
  applied directly, with the hit reaction, crime and aggression the engine's
  own hit brings.

## 6. Locomotion: room-scale body, teleport

**Scope: Full VR only** (the hand-tracked mode, `[Hands] Enabled`). The seated
mode stays exactly as it is:
- played with a gamepad or keyboard, VR on top, Luke Ross style;
- aiming follows the head;
- the character does not turn with the head;
- the head moves only the camera.

Every change below is switched by the mode.

**Wanted (2026-09-27).**
- Walking and turning in the playspace moves and turns the character the same
  way, in all six degrees of freedom.
- The stick walking and turning stay (snap or smooth).
- A teleport as in Half-Life: Alyx and Gunman Contracts - Stand Alone.
- The onboarding and the settings choose between instant and fast.

**Built.**
- Head tracking in 6DoF moves only the camera.
  - The offset is taken from the recentered reference.
  - It is clamped by `MaxLeanUnits` (120 units, about 1.7 m) about the game
    camera.
  - The character's capsule stays where it is, so a step through the room is
    a lean, and nothing stops the view at a wall.
- The character does not turn with the head. That was the tester's decision
  for the seated mode ("character bleibt", docs/vr-modding/
  camera-tracking-and-aiming.md), since kept by aiming in place
  (`AimAtSource`). It stays in force there. In Full VR the body follows the
  playspace instead.
- The left stick walks along the body's heading (rotZ). The right stick turns:
  smooth at `TurnSpeed`, or snap (`SnapTurning`, instant or eased,
  vignette).
- Nothing of room-scale or teleport:
  - A first attempt (September 23) replaced the head offset, used a
    tracking-space point as a world position for its teleport, and turned
    without booking the turn.
  - It was taken out in 3aaf4a0 and deleted in 0f88c21.

**Step 1 built 2026-10-31: `[Hands] RoomScaleBody` (default 1 since the harness walk).**
Nadi: "wenn ich mich in echt rumbewege sollte der körper mitgehen. nur wenn ich
mich mit dem linken stick bewege soll der körper bleiben" (read as: the stick
walks as before).
- Read in the EXE (a research agent, 2026-10-31): the walk is 0x0063C730
  (UpdateMovement) -> the actor's Move, PlayerCharacter vtable entry 0x00A73BC0
  = 0x005EFAE0 (`sub esp,28h ... ret 0Ch`: dt, the actor-local step, flags) ->
  MobileObject::Move 0x0065AF30 -> the controller's step 0x00896000 (wanted
  velocity = step / dt x 0.14287673, swept with collision). No velocity field
  can be added to from outside: 0x290 is rewritten from the step every call,
  0x2E0 at every substep.
- So `game/RoomFollow.cpp` wraps that entry and, on the call from 0x0063C730
  only, adds the room's step (world -> actor-local by rotZ) to the walk's,
  reads the position (+0x2C) before and after and reports the share achieved
  (`vr::RoomStepShare`). The camera hook asks each frame for the horizontal
  lead of the head over what is followed (`vr::RoomStepWanted`, in the world
  by the camera's base rotation, at most `RoomScaleMaxStep` 20 units a frame)
  and adds what the step achieved to `HeadTracker::SetFollowed`; the camera
  offset is the head minus what is followed (a wall leaves a lean).
- Gate: Full VR's hands active, a tracked head with PositionalTracking, first
  person, in the world, no menu, not riding, no fly camera, not knocked down.
- Covered by room_follow_test, head_tracker_test (`TestFollowedLeavesTheRest`),
  config_test. Harness room-follow PASS 2026-10-31 13:20 (20261031-132013):
  the head 0.5 m forward - the feet 35.0 units forward, the lean left 0; 0.5 m
  right as well - 35.0 to the right; back - the feet at the start again;
  the player turned to 90 degrees (setangle), the head forward - the feet 35.0
  east: the sign and the base rotation's axes are right, every move took 100 %.
  Not yet run: a step into a wall (the share and the lean left behind).
  **Bug fixed 2026-11-08 - the body ran along a wall.** A Quest 3 tester
  (beta 8, 2026-11-06): pressed against a wall or a table, a turn of the head
  or a step aside moved the character rapidly along the edge. Measured with
  `room-follow-wall-slide.txt` (the head 1.5 m into the hall's wall, then 10 cm
  and 30 cm aside, back, 10 cm left with a turn): the eyes 7 units aside moved
  the feet 26; back to the middle they went 45 the other way; at the end the
  feet stood 22 units left and 14 back of the start. The cause: only the share
  of the move along the asked step joined what is followed. Pressed into a
  wall the asked step is slanted (mostly into the wall), the character
  controller slides its slanted part along the wall, the feet moved, the view
  (feet plus lean) went with them, and the lead the slide left behind was
  asked again. Fix: `vr::RoomStepAchieved` - without a walk the whole move is
  the room's and joins what is followed (the eyes stay where the head is, the
  next step asks only what is still ahead); with a walk the share stays, for
  the room's part. CameraHook turns it back with the base rotation the step
  was asked in. room_follow_test `TestAchieved` (nine flows) and
  `TestPressedAgainstAWall` (a swept wall model: 7 aside gives 7, no slide in
  two seconds, back gives back). Harness on 810cd01d: room-follow-wall-slide
  PASS - the feet +7.0, +21.0, back to 255.4, -9.8 with the turn, at the end
  exactly the start (255.4 -610.0), still between every pair of marks;
  room-follow and room-follow-wall PASS, the wall's lean now the whole rest
  (24.2 and 61.4 of 105 and 140, before 15 and 50). Headset open.

**To build.**
1. **The capsule follows the head.**
   - The horizontal part of the head's motion becomes the character's motion,
     through the character controller, so walls and slopes stop it as they
     stop walking.
   - The head offset keeps only what the capsule could not follow (a lean
     over a table, a head through a wall shows the wall).
   - To find out: how to move the player's controller by a given distance in
     a frame. Options are the proxy's velocity, the engine's own move, or a
     position write followed by the controller's update.
2. **The body turns with the head.**
   - rotZ follows the head's yaw, with a dead zone or while walking, so a
     glance over the shoulder does not spin the body.
   - The turn has to be booked like the snap turn's, into the reference, or
     it feeds back.
   - Aiming already works from the gaze, so it is not affected.
3. **Walking direction** for the stick as a setting: the head, the left hand
   (Alyx's Continuous / Continuous Hand), or the body.
4. **Height.** Crouching in the room could sneak, as a setting. The head's
   height already moves the camera.
5. **Teleport: built 2026-09-27, not yet seen in a headset.** See the next
   section.

### The teleport as built

- **Controls.**
  - Right stick pushed up, past `TeleportStickStart` (0.8) and within
    `TeleportStickConeDegrees` (30) of straight up.
    - **Flicked and let go** before `TeleportHoldSeconds` (0.2): a jump.
    - **Held** that long: it aims - an arc from the right hand's laser and a
      ring where it lands. Let back under `TeleportStickRelease` (0.3), it
      goes.
    - The jump comes on the release, a fraction later than a key would.
    - With the teleport switched off, the push jumps at once.
  - A right grip while aiming cancels.
  - For a quarter second after the release the stick does not turn.
  - The history (2026-09-27): first jump on the left A, then on the right A;
    the tester found both awkward (the left thumb walks, the right A was
    activate). Skyrim VR puts the jump on the right stick up, in the standard
    Index layout and in VRIK's (reddit r/ValveIndex f1nqvd, r/skyrimvr
    clsav7), so a flick up jumps here too and a hold teleports. Skyrim VR's
    own teleport replaces walking (`bDirectMovementWithWands`, one or the
    other, UESP Skyrim:Skyrim VR); here both work together.
  - Right A activates again. The left A drops the item under the cursor in
    the inventory (vanilla's Shift + click, help.bethesda.net answer 9938)
    and does nothing in the world - it never takes an object, the grips do
    that.
  - Logic: `vr::StepTeleportStick`.
- **Arc and ring.**
  - The arc is a throw at `sqrt(g R)`, walked in 31 segments. Each segment is
    tested against the world with Havok's pick (`game::PickWorldSegment`,
    layer 31 `OL_DROPPING_PICK`, the player's group excluded).
  - Both are SteamVR overlays in the reach ring's light brown
    (`render::TeleportArcLayer`), grey and faint when the landing is refused.
- **What a landing may be** (`vr::JudgeLanding`):
  - ground no steeper than about 45 degrees;
  - within the range (4 m, 5 % slack);
  - without Blink: no higher than the player's jump apex (the controller's
    own), no further down than the range, and a clear straight line at waist
    height to it;
  - enough fatigue.
- **The price.**
  - The dodge roll's, which is the jump's: vanilla's formula read from the
    game, 30, or 15 from Acrobatics Expert.
  - Times `TeleportFatigueMult`, plus with Blink `TeleportBlinkFatiguePerMetreUp`
    per metre climbed.
  - Paid through the engine's own fatigue call before the move.
  - Too little fatigue locks the teleport until there is enough; nobody
    collapses.
  - Confirmed in the headset on 2026-09-27: 30 a teleport, locked when short.
  - **Why the dodge's price** (decided with the tester on 2026-09-27):
    - the default teleport is a dodge step, and the game already prices one;
    - nothing new to learn or tune;
    - mods that change the jump's or dodge's cost change the teleport's too;
    - Acrobatics Expert halves it, as it halves the jump.
  - Where vanilla ends: the jump formula (`fFatigueJumpBase` 30 +
    `fFatigueJumpMult` x load, x `fPerkJumpFatigueExpertMult` 0.5 from
    Expert) is read in the exe (0x00672AEF). That the dodge roll pays it is
    read there too: its action (0x005F5050) has no fatigue code of its own.
  - **The alternative, not built** (proposed first, set aside for the above;
    kept in case the vanilla price feels too cheap or too flat):

    ```
    cost = (Base + PerMetre x distance + PerMetreUp x rise)
           x (1 + Load x weight / max weight)
           x (0.5 from Acrobatics Expert, else 1)
    ```

    - Base 30, a jump.
    - PerMetre 7.5: a full 4 m costs 60, two jumps or a power attack
      ((7 + 0.1 x weapon weight) x 5, cs.uesp.net Fatigue Game Settings).
    - PerMetreUp 10, climbing only.
    - Load 0.5: fully loaded costs half as much again.
    - Against a starting maximum of 150 to 200 (Endurance + Strength +
      Agility + Willpower, UESP Oblivion:Fatigue) and 10 a second back, that is
      two or three full teleports in a row, one back in about 6 s. The vanilla
      price gives five or six.
    - The multiplier (`TeleportFatigueMult`) already covers "more expensive";
      the distance term is what the alternative would add.
- **The move.**
  - Glide (default): the player placed along the line every frame at
    `TeleportGlideSpeed` (15 m/s, 5 to 40), by the same sequence the SetPos
    command runs (`game::PlacePlayerAt`).
  - Instant: the compositor's FadeToColor to black, placed, and back
    (`TeleportFadeSeconds` each way); with `TeleportInstantFade=0` no black
    at all, there in one frame.
  - A menu opening mid-move ends the move at once at its target (see the
    stuck message box below).
  - No fall counted from the commit to the end: the character controller's
    time in the air and fall-damage timer held at 0 (`ClearPlayerFall`).
    Until 2026-10-30 the console's god mode flag made the player untouchable
    instead - it refilled the fatigue mid-glide (Nadi: "cheatet es mir meine
    ausdauer wieder voll"; measured 74.4 -> 110.0, tgm alone 80 -> 110 in
    0.3 s). Nadi chose "A": blows during the 0.2-0.3 s glide land as walking.
    Harness `teleport-fatigue.txt` PASS 14:22: 84.8 -> 74.4 for the price,
    74.8 at the arrival. Not run: a teleport down a ledge (no fall damage is
    derived from the timers held at 0, not measured).
  - The vignette while gliding (`TeleportVignette`).
- **When it is allowed.**
  - First person, in the world, no menu, alive, not riding.
  - In combat only with `TeleportInCombat`.
- **Settings.**
  - Settings menu, category Teleport; INI `[Locomotion]`.
  - The onboarding page "Teleport" sets on/off, the mode, the range, combat,
    the vignette and Blink.
- **Tests.** `teleport_test` (stick, arc, landing, price, glide and fade
  flows, overlay geometry), `hand_mode_test` (a flick jumps, a hold aims and
  goes, a grip cancels), `onboarding_test` (the page).
- **Not verified, to watch in the headset:**
  - whether layer 31 hits ground, statics and clutter as its name suggests;
  - whether the glide's per-frame placement feels smooth or stutters, and
    whether the capsule keeps any fall speed at the end;
  - whether god mode also covers spells and traps (weapons and falls go
    through the path it blocks);
  - the pick's normal (if the ring lies wrong, that is where to look).
- **`TeleportMakesNoise` (was `TeleportQuietWhenSneaking`, 2026-09-27).**
  - The engine hears a moving player through the movement flags, which
    HandleInput rebuilds every frame (0x00671620, written through HighProcess
    vtable +0x2C8, 0x00631B50). A placement sets none, so by default a
    teleport makes no movement noise at all, sneaking or not.
  - With the option on (the tester: "soll es Laerm machen wie laufen"), the
    setter slot goes through OBVR and adds walk-forward (0x0101) to the
    player's flags for the move, at least 0.5 s. Sneaking stays sneaking.
  - Harness: `teleport-noise.txt` PASS, "the movement flags read 0101".
    Whether an NPC then notices the player has not been tested.
  - **Fixed (the tester, 2026-09-28): the extra step after the landing.**
    "kommt der teleport aber dann noch ein zusätzlicher schritt des chars
    nach vorne ... das erzeugt nausea". The same flags move the player, so
    for the half second of noise after the landing it walked on by itself.
    Measured with the new drift line (`Teleport: a second after the landing
    the player stands ...`): 21.7 units across the ground with the setter
    hook, 0.0 now. Now only the detection's two reads (the getter at
    vtable +0x2C0, 0x006285A0, from 0x005F66DD and 0x005F66FD) answer
    walk-forward; the flags themselves stay as the controls set them
    (game/TeleportNoise.h, teleport_noise_test). Whether an NPC then hears
    it is still not tested: the harness cell has no one to hear.
  - **Headset (Nadi, 2026-09-29): no extra step any more.** Next wish:
    "fügen wir nun einen sound hinzu. whl den von der rolle". Oblivion.esm
    has `FSTDodge` (000CBA79, fx\fst\dodge\fst_dodge.wav) and
    `FSTDodgeBackward` (000CBA7A); other candidates are the landing sounds
    per ground (`FootSound*Land`, 00000219-0000021E).
  - **Built (2026-09-29): `[Locomotion] TeleportSound`**, the tester: "wir
    bieten in den settings alle 4 an. mit default auf fstdodge". With
    TeleportMakesNoise on, the landing plays `dodge` (default),
    `dodgeback`, `landing` (the engine's own landing after a jump,
    0x006B1900, picked by the ground under the player) or `swish`
    (`WPNSwishHand`, 00088834). Settings: Teleport, "Sound". The calls
    are the script command PlaySound's (game/GameSound.h,
    teleport_sound_test). Harness: `teleport-noise.txt` (dodge) and
    `teleport-sound-landing.txt` PASS, both "played". Not heard yet: the
    harness cannot listen, and `dodgeback`/`swish` ran only as the same
    call with another form.
  - **Headset (the tester, 2026-09-29):** "swish macht keinen sound,
    setzen wir als default: landing". Cause: the swish first played was
    `WPNSwishHandX` (0000C3D1), whose file lies under
    `fx\wpn\360lofi\` - the PC's `Oblivion - Sounds.bsa` has no
    `360lofi` folder (its names searched), so the game made the sound and
    played nothing, and OBVR logged "played". Now `WPNSwishHand`
    (00088834, `fx\wpn\swish\hand\`, whose `wpn_swishhand_01..03.wav` the
    BSA has). The default is `landing` now. "played" in the log says the
    engine made the sound, not that its file exists.
- **An in-game test** is feasible like the water test: a `[Debug]` switch
  that feeds a scripted right controller into the hand mode and logs `VRTEST`
  lines for position, fatigue and refusals. Not built.
- **The stuck message box (2026-09-27, first headset run).**
  - A game message (the Generic menu, 0x3F3) opened about five log lines
    after a glide began, and the trigger could not click it away. The game
    had to be ended.
  - Read in OBVR.log.prev: the laser hit the box and the trigger was pulled
    three times; whether a click was sent is not in the log.
  - Every other message box that session closed with a click.
  - The only thing that differed: a teleport was mid-move. Its move paused
    under the menu and the god mode flag stayed on.
  - The cause is not proven. Since then a menu that opens mid-move ends the
    move at once at its target and drops the god mode, and every click the
    laser sends into a game menu is logged ("Hands: click sent to the ...
    menu"), so the next occurrence shows whether the click left OBVR.
- **Floating corpse (2026-09-27).**
  - The body hovered for a few seconds after death before it lay on the
    ground.
  - The log shows the third-person head and spine visuals switching on at
    the death ("Bip01 Head follows the HMD after animation"), so the ragdoll's
    head and spine were turned towards the headset every frame.
  - They are now off while the player is dead.
  - That they held the ragdoll up is a hypothesis; vanilla slow ragdolls are
    the other candidate (combat-comfort-spec.md, Death).
  - Still floating after that change (tester, 2026-09-27). So the visuals were
    not the cause, and the vanilla ragdoll is what is left.
  - Modern Engine Fixes (nexusmods.com/oblivion/mods/56116) is installed here
    and its list of fixes has nothing on ragdolls; neither has EngineBugFixes
    (mods/47085; its SavedHavokDataFix is about saving ragdoll data).
  - What names the symptom: Ragdolls for Oblivion ("corpses no longer fall
    slowly", reshaped collisions, mass, friction and constraints on every
    skeleton; nexusmods.com/oblivion/mods/51844, described on
    ggmods.com/game/the-elder-scrolls-iv-oblivion/mod/50), and Duke Patrick's
    Melee Combat ("dead bodies ... instead of floating down thru the air like
    a feather"). Both treat it as vanilla behaviour, fixed in the skeletons'
    data, not in the engine. Not installed here.
  - Ragdolls for Oblivion 1.1 installed 2026-10-23 (Linux and Windows). In
    Nadi's Linux run that evening (OBVR.log 21:19-21:24, the new plugin set
    active: "Put it in its Place ... loaded at index 0E") the bodies still
    fell like floating. So the vanilla skeleton data is not the whole cause;
    still open: OBVR's own share, Havok at 90 Hz. Nadi also felt the blade
    hit NPCs better with it; OBVR's blade capsules have fixed radii
    (BladeContactLogic.h) and do not read the skeleton, so that is not
    explained yet - not measured.

**Buttons in the hand-tracked mode now** (`PlanHandControls`):
- Right hand:
  - trigger: attack;
  - A: activate;
  - menu button: escape;
  - stick: x turns, flicked up jumps, held up teleports, flicked down sneaks,
    the click readies the weapon.
- Left hand:
  - trigger: cast;
  - A: drop the item under the cursor in the inventory; nothing in the world;
  - menu button: OBVR's menu;
  - stick: walks; held in, it runs;
  - trackpad click: the quick menu.
- Either grip grabs.
- In Alyx the teleport is on the right stick pushed forward, and players
  report teleporting by accident when turning (reddit.com/r/ValveIndex/
  comments/ikzuca). That is why there is a cone and a threshold.

## Beta tester round (2026-10-03), built 2026-10-05

A beta tester's first notes; the tester decided what to build. Built and
checked by tests and the harness as far as said; **none seen in the headset**.

1. **Which item a grip takes, and showing it.** Before several items the
   nearest in reach was taken even when the laser pointed at another
   (`game::ConsiderNearItem` ranked by distance only). Now by class
   (`game::PickRank`, frame_logic_test): touched (5 cm), then the laser on
   it (6 degrees off its bound), then within the grab's reach, then in the
   laser's cone by how far off, then the palm. The game's info text (name,
   action, value, weight - HUDInfoMenu) is a hand-HUD element of its own,
   `[HandHud] InfoPlace=target` by default: hung just under what the
   crosshair is on, facing the eyes, its size kept as at the view distance
   (`vr::TargetRowPose`, `vr::TargetHangPoint`, hand_hud_test). The item
   itself is marked by the engine's effect shaders on the reference
   (`game/TargetMarker.h`, target_marker_test): an outline (`TargetOutline=1`,
   effectFortify 000562C8) and a glow (`TargetGlow=0`, effectTelekinesis
   00181C2E). Harness `stow`: "Target marker: ... marked (outline 1)",
   "Info target, lifted". How either looks: not seen.
   **Held steady (2026-10-06; the tester: "ziemlich jittery").** The choice
   was made afresh every frame and the ring, the text and the mark followed
   the ray's hit. Now (`game/PickHold.h`, pick_hold_test; the spec's
   eleventh test): the pick keeps its item and its hand until another is
   clearly better (a better class, or 2 degrees / 7 cm within one) for
   0.15 s, a touch at once; an item no longer reached for is kept 0.15 s;
   within the grab's reach the distance is to the mesh, not the bound sphere
   (two swords together put a hand inside both spheres); what is shown is
   the engine's target once it stayed 0.12 s; the ring, the aim and the
   text ease (80 ms) and the text hangs under a small thing's own middle.
   Harness `pick-hold`: a slow sweep across two swords and a tremor over
   one, 2 "Pick: on" lines, both before the sweep. The tester's first round
   (2026-10-07): steadier; then the nearest to the hand wins over the laser
   within the grab's reach, the pick's own item bypasses the display
   settle, and rows "Target outline"/"Target glow" in the menu (the spec's
   eleventh test). The crime toggle for owned things in the hand is left to
   Put it in its Place (the tester's decision).
   **Rudeness, the tester's rounds (2026-10-07,
   `docs/controls-spec.md` 4.12):** the middle finger "perfekt"; the slap
   with Put it in its Place loaded is the mod's own Tap-Slap now (a grab tap
   with the pick on them; its flow read from its scripts is in the spec),
   and in 8e12223 the tap never reached the game - the grab reach
   overwrote the key; fixed, not seen in the headset. The yield by gesture
   fired once (2026-10-07, the NPC fought on) and then not at all; the log
   now names what blocks the gesture and what the engine's action is when
   activate goes down. Open question there: whether the engine blocks at
   all with the weapons sheathed - if not, the yield needs its engine call
   found.
   **FIX, asked 2026-10-07: the character generation's view.** The
   tester: "beim char gen beim new game die kamera kurz wie in vanilla vor
   dem player char setzen damit man sich ansehen kann und den char ändern
   oder anlegen kann". Not built. The plan: while the RaceSexMenu (0x40C)
   is up, build the menu frames' camera from a base in front of the
   player's face looking back at it, head offset on top, with the player's
   body shown - the engine's own race-menu camera and whether it shows the
   third-person body in that menu are not read yet. The probe for it
   (`race-menu.txt`, showracemenu at a loaded save) crashes in the menu's
   own code reading the player's hair (`docs/controls-spec.md` 4.14); a
   new-game run, or a save whose race menu opens, is the evidence to get
   first.
   **Evidence from the tester's own new game (2026-10-07, 20:01, read
   from his log):** after the load the engine is in third person from
   frame 1 ("Camera: switched to third person (frame 1)"), the race menu
   comes up as RaceSex (0x40C) over it, and every menu frame of it is
   delivered as cinema ("Menu trace: cinema, camera pass=0, armed=1, world
   renders this frame=0"): the flat picture of what the engine drew - its
   own chargen view of the face - on the cinema screen, not a stereo view
   of the body. So the view to build is a stereo one of the player's head
   from in front (a menu-frame camera base before the face, the head
   offset on top), with the engine's third-person body as it stands.
   **A loading crash seen the same morning** (access violation at
   0x004BDDDB, a refcount release, after Load menu > save > confirm) came
   with a build that held the other agent's uncommitted dialogue work
   (DialogZoom, PlayerLookAt, DialogFocus.h) on top of the pick-hold
   commit; the pick-hold build alone loaded the same way without a crash.
   The harness could not reproduce it (it loads from the console).
2. **The inventory's figure hollow.** The interface pass drew it into
   OBVR's single-sample layer with the game's 8-sample depth-stencil, which
   DXVK leaves out of the framebuffer - no depth test, skin over armour. The
   pass now gets a single-sample depth-stencil of its own while redirected
   (`render/HudDepth.h`, hud_depth_test). Log: "Hud depth: own single-sample
   depth-stencil 4028x3380 made". The figure itself: not seen.
3. **Pulling from afar.** `PullReachMetres` and `ReachMarkerMetres` default
   2.0 (up to 3): pointing at an item shows the ring and the grip pulls it.
   A short pulse on that controller when the held thing reaches the hand
   (`game::TakeHeldObjectArrival`; the manifest's new vibration actions,
   IVRInput entry 23 TriggerHapticVibrationAction), none before. The harness
   has no real controller: "no pulse (SteamVR refused it ...)" there.
   **The tester's live INI still says 1.0 for both** - set them in the menu.
4. **"You cannot change weapons while attacking."** The inventory, the
   hotkeys (the quick ring), unequipping and dropping refuse while the
   player's action is anything but -1; in Full VR the animations are not
   seen, so those four `je` become `jmp` while Full VR is on
   (`game/EquipWhileActing.h`, equip_while_acting_test). Log: "Equip: 4 of 4
   action gates found". Why the action was not -1 when the tester equipped
   is not known; a log of the action at each refusal would say.
5. **A ray from the hand in the Arena raiment.** Best explanation found:
   the female Arena raiment's glove ("Hand:0") has elbow vertices weighted
   half to the upper arm, which in Full VR stays with the animation while the
   forearm follows the controller. Gloves' upper-arm bones now collapse into
   the pinned elbow (`game::StepGloveElbows`, arm_stump_test). Whether the
   tester's character was female is not known; not reproduced.
6. **Thrown through the air.** `[Look] NoPlayerKnockdown=1` (menu "No
   knockdown"): the knockdown (0x00654420, the process vtable +0x2F0, from a
   hit's knockdown roll, a magic explosion, PushActorAway) skips the player.
   Log: "the high process's knockdown rerouted". Seen 2026-10-12: rarely a
   blow still throws the player, and the view flickers between third and
   first person until they stand - docs/combat-comfort-spec.md section 2,
   Open.
7. **Stuck at doors.** No log, no tester to ask. Open: walk through a door
   in the harness with `BodyCollision` on and off; if only on, the hand and
   weapon bodies catch the frame.
8. **The laser in the world.** `[Hands] LaserInWorld=0` by default (menu
   "Laser in the world"): the weapon hand's beam, ending at what the pick
   hit, else `WorldLaserMetres` (2). hand_mode_test.

Also found on the way: harness `stow` fails at "held item at the body" - it
failed the same way on 2026-09-28, before this round.

## Also open

- **The dual pass was mono without the game's antialiasing (found and
  fixed 2026-10-06, `game/SceneFrame.h`).** With `iMultiSample=0` both eyes
  carried the same picture: the game renders the world into a frame-sized
  texture and copies it into the back buffer once a frame (the image-space
  copy shader, gated on the renderer's frame state), so the second pass's
  picture never reached the back buffer OBVR captures from. OBVR now closes
  the frame between the passes (group pop, EndFrame, state 0), so the second
  pass copies as the first did; a second pass whose picture still is not in
  the back buffer is not captured and the log says so. Measured with
  `tools/disparity.ps1` on `stereo-view`'s eye dumps: 0 samples before -56 px
  in every band (the crop offset), after -104 (ceiling) to -59 (floor); 8
  samples -104 to -59 as well, unchanged. Confirmed in the headset the same
  day (the log: `samples=1`, then "the frame closed between the passes"). The
  player's INI losing its 8 between two sessions on 2026-10-06 is still
  unexplained (the launcher's autodetect is the suspect).
- **Texture flicker (test more later).** The player saw a shimmer on
  textures in earlier sessions, before the `dxvk.conf` line and while
  `iMultiSample` and the specular distance were down (0 and 0/300). The
  defragmenter only moves OBVR's textures in memory and cannot change their
  pixels, so the likely cause is the missing antialiasing; the specular pass
  is the other candidate (more shimmer with a higher distance, not less).
  Back on 8 samples and 1000/1300 on 2026-10-06: no bad flicker in the first
  session, to be watched. If it returns on shiny surfaces (armour, bottles,
  wet floors), it is the specular pass: a step down in the launcher, or
  `bDoSpecularPass=0` for a counter-test. Also check after each start that
  the INI still says 8.
- **Shield bash** (built 2026-10-31, combat-comfort-spec "Built 2026-10-31: the shield bash"). Not a vanilla action (UESP, Oblivion:Block: the Expert
  and Master perks give a chance of a stagger or disarm on a block; a manual
  bash exists only in Oblivion Remastered). A VR bash would be OBVR's own:
  the shield hand driven into an NPC, the engine's knockback applied.
- **New games.** The walkthrough and the hands' guide around the intro and
  the character creation: not yet tested.
- **Block with the fists and the bow (test more later; the tester,
  2026-10-01: "bisher keinen block gehabt ... Bogen: Hat manchmal geblockt.
  aber auch hier unklar wie oft das gehen soll").** The tester's log of that
  evening (until 21:09): both guards reach the engine - 36 times each the
  player's action went to 6 (blocking), and the engine's own block test
  counted at least 8 blows on the fists and 4 on the bow as blocked
  ("Block: a blow at the player's block ... (blocked)"; that line stops
  after 12, so later blocks went unlogged). What to look at:
  - **Fists against weapons do nothing in vanilla** (UESP Oblivion:Block:
    "Hand to hand blocks 0.25% damage per skill level, but only against
    unarmed opponents"; Novice: "hand-to-hand blocking against weapons has no
    effect"), and with the arms hidden there is no feedback either - likely
    why no block was felt. A decision for the tester: vanilla plus feedback
    (a sound or a pulse on a blocked blow), or OBVR's own reduction against
    weapons (not vanilla).
  - **Both guards flicker.** About half the blocks end within one to five log
    lines (11471-11550: on, off, on, off); a blow counts only when it lands
    in an "on". Suspected, not measured: the thresholds sit where the hands
    are held - the guard's hand no lower than 20 cm below the eyes (a bow
    held at the chest is 30-40 cm below), the bow within about 37 degrees of
    upright, and any small move read as a swing ends the fists' guard.
  - **First measure:** each guard's on and off with its values (the hand's
    height and reach, the bow's lean, a swing seen), each blow at the player
    with blocking or not, the attacker's weapon and the damage taken, and no
    cap on the block line. **Then** an on-threshold and a looser
    off-threshold with a short least hold (about 0.3 s), and for the bow
    perhaps the chest's height and 45 degrees.
- **Stagger in combat (reminder to test).** `[Look] NoPlayerStagger` (on by
  default) skips the player's stagger (0x005F4FD0, both call sites) and a
  hit's knockback (the character-proxy fetch at 0x0060008A). To test in the
  headset: fights with power attacks, with the option on (no lurch) and off
  (vanilla stagger back); whether any lurch remains from another path (the
  recoil 0x005F4F00 when the player's own attack is blocked is not touched,
  nor a knockdown).
- **Holding objects: closed for now (2026-09-26).** In the hand as it lay,
  pulled from up to a metre, floating in, the ring moving to the near side,
  thrown with SteamVR's velocity, NPCs looking at the eyes - all confirmed in
  the headset (docs/holding-objects-spec.md, tests one to ten). Still open
  there: 3 (rotation for large objects), 5 (grips by size), the eat and stow
  gestures, and items just across a cell border.
- **A player-only death force.** The killing blow can fling the player's
  ragdoll (vanilla fDeathForceForceMax); where the force is applied is not
  yet found (docs/combat-comfort-spec.md).
- **Hands a few centimetres low.** The tester suspects the tracking; a
  comparison with the SteamVR system menu's controllers would settle it.
- **Controls.** docs/controls-spec.md holds the layout, why, and the target
  picture (weapons drawn by reaching for them, fists, the quick menu).
- **Block and stagger.** docs/combat-comfort-spec.md holds the problems and
  every proposal.
- **Death view.** Held at the living eyes with the body drawn
  `DeathBodyAheadMetres` (0.5) ahead and `DeathBodyUpMetres` up, the HUD
  hidden; the tester: done for now. Not built: a fade-in of the body, a fade
  to the load.
- **Thumbs up (bug, for later).** The thumb now follows the full skeleton
  joint by joint (docs/holding-objects-spec.md, part 1b), and the tester
  finds it OK (2026-09-28). A clear thumbs up is still missing. The game's
  hand blends only between its open hand and its fist, and a turn of the
  thumb that is on neither is dropped. The tester's log of 2026-09-28 shows
  why a thumbs up does not come: with the controller's range of motion the
  thumb at its most open (not touching anything, the summary curl 0.01 to
  0.13) still reads 0.43 0.00 0.25 base to tip. Its base never comes out of
  the grip, and it rises to about 0.40 0.40 0.48 at a curl of 0.9. To look
  at:
  - a third pose to blend towards (a thumb straight up), from another
    animation or made by hand;
  - SteamVR's range without the controller
    (`VRSkeletalMotionRange_WithoutController`) in place of the one with it;
  - another reference skeleton to measure against.
- **Looking into the hand from below (sealed 2026-10-01, see
  `docs/holding-objects-spec.md`).** The tester, on
  2026-09-28: "man kann immer noch von unten in die hand schauen". The bare
  hand's lid is the hand's own far wall, drawn flat. What lies between the
  opening and that wall shows through it: the bow's grip, and the inside of
  the fist seen from below.
  - A lid only in the opening, pulled nearer by a stencil pass, was tried on
    2026-09-28 and reverted at the tester's request.
  - Its measurement stands: the hands are drawn with a nearer near plane
    than the world camera's 10 units (a wrist at 9 to 13 units was fully
    drawn), so the world frustum's planes do not convert a hand's distance
    into the depth buffer.
  - The first-person pass's own projection would be needed first.

## Parallax textures in VR (assessment, 2026-10-09, nothing built)

The tester: "das game nutzt ja parallax texturen teilweise. in vr sehen die
ok aus nicht so großartig wie in flat. was kann man da machen für obvr".

What Oblivion's parallax is (sources read): single-step offset mapping -
the texture coordinate shifted by the height times the tangent-space view
vector, the height in the diffuse texture's alpha channel, switched on per
mesh in the NIF (UESP CS wiki "DDS Files"; katsbits "Oblivion's Parallax &
Normal Maps"). Bethesda in 2006 (Beyond3D interview): "Some amount of
texture warping is inherent to the system ... virtually a non-issue in
game unless you've got the camera mashed up against the textures. The
artists quickly learned the limits of range in the displacement". That is
the VR finding in one sentence: at real scale the camera IS close, and
the single-step offset warps and flattens at the angles and distances a
headset gives, which flat play never showed.

What OBVR does with it: the dual pass calls the engine's render twice with
the camera moved (docs/vr-modding/rendering-and-stereo.md), so the eye
vector the shader uses comes from each eye's camera - the parallax is
per eye, not one offset for both. Not measured; a harness capture of a
parallax wall in both eyes would show it (the shift differs between the
eye images).

Options, cheapest first:
1. **dxvk.conf, no code**: `d3d9.samplerAnisotropy = 16` - Oblivion.ini
   carries no anisotropy key, so the filtering is whatever the driver
   gives; DXVK forces 16x on every sampler (dxvk.conf in the repository:
   "Overrides anisotropic filtering for all samplers ... known to break
   passes that rely on bilinear filtering"). Floors and walls at grazing
   angles, where the parallax surfaces are, sharpen the most. Optionally
   `d3d9.samplerLodBias = -0.3` ("may increase sharpness at the cost of
   shimmer") - shimmer is worse in a headset, so only on trial.
2. **Not worth it**: the SM3 shader package swap (shaderpackage019.sdp,
   bAllow30Shaders=1): the guides agree on "typically no image quality
   difference", and 2006 reports of broken lighting with it.
3. **OBVR's own parallax shader** (large, the real answer): the engine
   creates its pixel shaders from the shader package through
   CreatePixelShader; OBVR already swaps and adds shaders on that device
   (the water reflection blend, the hands' lid, FoliageAA's draw hooks). A
   hook that recognises the parallax variants by their bytecode and hands
   DXVK an iterative or occlusion parallax shader with the same inputs
   (diffuse+alpha height, normal, the view vector, the lighting constants)
   would give the surfaces real depth at close range in both eyes. Work:
   find the parallax shader variants in the package (several, per light
   count and fog), disassemble one to learn its registers, write the
   replacement in HLSL and compile it at build time, hook the creation,
   a setting for the step count. Oblivion Reloaded does its own shader
   library this way, and OBVR cannot run beside it, so this is the only
   route for VR players. A week, with the headset as the judge.
4. **Texture packs**: the height lives in the diffuse alpha, DXT-compressed
   to a few bits; packs with proper heights (QTP3's stone, parallax packs)
   gain the most from 3 and are what the tester would test it with.

**Status 2026-10-09:** option 1 is switched on in the tester's live `dxvk.conf`
(`d3d9.samplerAnisotropy = 16`, the LOD bias left commented out for a second
trial), nothing in the repository changed for it. The installed DXVK is
v3.1.1-gplasync and its own template documents the key; by its
`D3D9DeviceEx::BindSampler` the override reaches only samplers that filter
linearly on a mipmapped texture, so point sampling and the single-mip render
targets of the post passes keep their filtering (deepwiki, doitsujin/dxvk).
Headset test open. If it holds, the line joins the README's step 2, the Nexus
description and docs/nexusmods-page.md as a second line of the file; if it
breaks shadows, water or the HDR passes, it goes and this note says so.

## Asked 2026-10-27: where OBVR still runs on guesses instead of measurements

Nadi (2026-10-27): "Wo in obvr existieren noch Schätzungen statt echten
Messungen". Not done yet: a list of every value the code and the specs call a
first guess, an estimate or not measured (e.g. the throw window 0.15 s, the
text follow 0.4 s, BodyLetGoDegrees 45), each with what would measure it. A
search of src/ and docs/ for "guess", "estimate", "not measured", "[G" is
the start; no game needed. Noted 2026-10-28.

**Done 2026-10-28:** docs/guesses-overview.md.

## The loading stage: OBVR's dome in place of SteamVR's grid (built 2026-10-29, headset open)

Nadi, 2026-10-29: "statt dem steamvr umgebung einfach eine schwarze ... während der
ladebildschirme", then "relativ schwarz aber mit oblivion colors", then "ein dunkles ... wenn es
ingame nacht ist oder im dungeon ... und ein helles ... wenn tags".

- **Why the grid shows.** A load blocks the game's thread and OBVR's submit with it; the
  compositor then shows its own environment. On the tester's machine (steamvr.vrsettings, read
  2026-10-29) SteamVR Home is off (`enableHomeApp: false`) and the background nearly black
  (`#0D0D0DFF`), so what is left is the grid - derived, not yet seen.
- **Built, step 1.** `IVRCompositor::SetStageOverride_Async` (openvr.h master: "Override the
  stage model used in the compositor to replace the grid"; entries 48 and 49 of the
  IVRCompositor_029 table, counted from the header and asserted in OpenVRTypes.h) with OBVR's own
  dome: `assets/stage/loading_dome.obj/.mtl/.png`, 20 m around the playspace's origin, faced
  inwards, nearly black with a sepia glow on the horizon - written by
  `tools/make-loading-stage.ps1`, not the game's textures (Bethesda's, not shipped). Render
  settings: no backface culling, the vignette past the dome, untinted. Asked once from Present
  when OBVR holds the compositor (`UpdateLoadingStage`, `vr::PlanLoadingStage`); a refusal is
  logged and not asked again until the switch or the connection changes; `OpenVRBackend::Stop`
  gives the grid back. `[Render] LoadingStage` (default 1). Shipped as `OBSE/Plugins/OBVR_Stage/`
  (both package scripts, build-linux.sh). Unit flows: loading_stage_test, ConfigTest
  `TestLoadingStageSetting`.
- **Headset open - the risk of the whole thing.** Whether SteamVR draws the model as a dome seen
  from inside, reads its .mtl and PNG, and shows it in place of the grid during a load. The log
  says "Render: the loading stage asked for in place of SteamVR's grid (..., compositor answered
  0)" or the refusal's code. Not verified either: whether the override survives a crash of the
  game (it may hold until SteamVR restarts).
- **Step 2, after the headset's word: bright by day, dark by night or indoors.** A second dome
  (warm parchment and dusk, not white - a bright flash after a dark world dazzles); a pure
  decision over the game hour and the cell (interior or not, read in PlayerTeleport.h), with
  hysteresis at dawn and dusk; swapped ahead of a load, since the model loads asynchronously -
  so a load shows the state it starts from (out of a dungeon by day: still dark). The target's
  state (the door's teleport) would be new reverse engineering and miss fast travel and loading
  a save. Cost: medium.
- **Built 2026-10-29, step 1b: bright at the start.** Nadi: "beim start auch hell da das menü
  auch hell is". Two domes now, `loading_dome_bright` (muted parchment, gold horizon) and
  `loading_dome_dark`; `vr::LoadingStageLookFor`: bright until the first world frame, dark from
  then on, bright again while the main menu is up. A change of look asks for the other model
  (`PlanLoadingStage`'s look; a refused look keeps the one in place). This also tries out the
  swap mid-session that step 2 needs: the log line "the loading stage, dark, asked for ..." after
  the first load. Unit flows in loading_stage_test `TestLooks`, `TestLookChange`.
- **Changed 2026-10-30: the bright dome removed, the dark one is the only one.** Nadi: "light
  dome entfernen, dark dome ist der einzige den wir verwenden". `LoadingStageLookFor` and the
  look in `PlanLoadingStage` are gone, `assets/stage/loading_dome_bright.*` deleted; step 2
  (bright by day) is off the table with it. Harness kick 2026-10-30 21:32 logged "the loading
  stage asked for ... loading_dome_dark.obj, compositor answered 0".
- **Built 2026-11-15: two domes at 8192, the sky from the game's own textures.** Nadi: "B bauen
  aber mit A höher aufgelöst (8192) als fallback. und im obvr menü die möglichkeit zwischen
  beiden zu wechseln". `[Render] LoadingStageLook` = `sky` (default) or `dark`, the row "Loading
  sky" under Screen & menus.
  - **One painter, `src/stage`.** `DomePaint.h` is the dark dome's painting moved out of
    `tools/make-loading-stage.ps1` (deleted; its values pinned in dome_stage_test against the
    preview's), `DomeGameLayers.h` lays the game's star fields, nebula, Masser, Secunda and
    Cyrodiil's map over it. `tools/make-loading-stage.cpp` (target `make_loading_stage` of the
    tests' build) writes the shipped dark dome with it, and the sky dome outside the game.
  - **The atlas is 8192 x 4096** (was 4096 x 4096): the sky from the zenith to 22.5 degrees
    below the horizon in the top 5/8 at 22.8 pixels a degree (was 11.4), the mesh keeping the
    lowest row below that; the floor's square 1536 (was 2048). 128 MB unpacked in the
    compositor against 64 MB before.
  - **The sky is made in the player's game**, nothing of Bethesda's shipped
    (`render/GameDomeJob.cpp`): six textures, each from its own file under Data (a texture
    mod's) or from "Oblivion - Textures - Compressed.bsa" (`BsaArchive.h`, `DdsImage.h`: DXT1,
    3, 5 and plain 24/32 bits), painted row by row into a PNG (`PngStream.h`, miniz in
    `third_party/miniz`, MIT) on a worker thread of low priority, kept in `OBVR_Stage\sky`
    beside OBVR.dll with a key (`GameDomeKey.h`: each texture's home, time and size, the
    painter's version). The same key at the next start: the kept dome is used. Until it is made,
    and when it cannot be, the dark dome shows; when it is made the sky is asked for over it
    (`PlanLoadingStage`'s model).
  - **Measured (clang -m32 -O2, outside the game):** the sky dome 2.5 s at packing level 3
    (14.8 MB), 5.2 s at level 6 (14.0 MB); the first build took 46 s - the nebula's noise a
    pixel (11.2 ms a row of 8192) is now a lattice row worked out once (0.12 ms), the tiles'
    rows found once a row, the C library's floor out of the pixel. The dark dome 3.2 MB at
    level 9.
  - **Measured in the game (Linux, Proton, guide-stage headless, 2026-11-15 20:39 and 20:40,
    artifacts/hand-script/guide-stage/20261115-203920 and -204034):** the first start logs
    "the sky dome is made from the game's textures ..." and 2.6 s later "the sky dome is made",
    the atlas byte for byte the size of the tool's (14 822 454); the compositor answered 0 to
    the dark dome and to the sky asked for over it, and SteamVR's own log says "Loaded render
    model" for both 8192 models and "Freeing displaced stage override model ... dark" - the swap
    needs no Clear. The second start logs "the sky dome kept in ... fits the game's textures -
    used as it is".
  - **Open, the headset:** how both domes look at 8192 (SteamVR loads them; the picture is
    Nadi's to see), on Windows too. Should a headset's SteamVR refuse the size,
    `make_loading_stage dark assets/stage 4096` writes the dark one smaller. A texture mod's
    archive of its own is not searched (only loose files and the game's archive).
  - **Changed 2026-11-15 evening: the dark dome is the default.** Nadi: "stell den schwarzen als
    default statt dem". `stage::kDomeLookDefault` = Dark, the shipped `LoadingStageLook=dark`; the
    sky stays the choice in the row "Loading sky". With the dark look the sky is never made
    (`UpdateLoadingStage` asks `GameDomeReady` only while the sky is wanted), so a first start no
    longer spends its 2.6 to 3.1 s worker job on it.
  - **Changed 2026-11-15 late: the dark dome 12288 x 6144.** Nadi: "der schwarze dome gefällt mir,
    lass den nun zu noch höherer auflösung machen statt 8000". `stage::kDarkAtlasWidth` = 12288
    (34.1 pixels a degree; `make_loading_stage dark assets/stage` writes it in 20 s, 5.8 MB at
    level 9, was 3.2 MB). Why not 16384: the eye's picture has 26.9 pixels a degree at its middle
    with the Dream Air (read in OBVR.log: 4036 pixels across tangents 1.402 + 1.213), so 8192
    (22.8) was magnified 1.18 times and 12288 is already finer than the eye's picture; 16384 is
    512 MB unpacked in the compositor against 288 MB (8192: 128 MB) and D3D11's largest texture
    side. The sky made in the game stays 8192 (`kAtlasWidth`). **Read in SteamVR's log 2026-11-16 08:27 to
    08:29 (vrclient_vrcompositor.txt, three starts):** "Loaded render model: ...
    loading_dome_dark.obj", "Loaded image ... loading_dome_dark.png (12288x6144) dur=774.6 ms"
    (616 and 649 ms the next two); guide-stage-default PASS with it (grid alpha 1.00). Open: how
    it looks in the headset.

- **Built 2026-11-28 (branch dome-menu-1128, not run in the game): the dome around the main menu.**
  Nadi: "das hauptmenue screen soll bleiben wie es war. nur den dome noch dazu."
  - **What was read of the main menu's delivery.** OBVR.log of the owner's last session (Windows,
    `C:\Steam\...\OBVR.log`): "Menu trace: cinema+overlay, camera pass=0 ... layer captured=1" from
    "a menu just opened - ... top of the stack 0x414" (Main) on, and "Menu trace: redirect declined -
    delivery=cinema" only at the first Loading frames before it. So the main menu is
    `FrameDelivery::CinemaOverlay` (camera/FrameLogic.h, DeliverFrame; CameraHook.cpp OnFrameEnd:
    `menu.flatBlack`, `MaybeSubmitOverlays(true)`): the eyes get the flat copy blacked out
    (HeadsetRenderer.cpp `m_mirror.BlackOut`), and the whole menu - its film (the map loop, drawn into
    the layer by the interface pass), its buttons - is the captured 2D layer on the overlay quad
    (docs hand-script row main-menu-layer: "the layer holds the whole main menu"). Nothing of the
    main menu lives only in the eye textures.
  - **The route.** Since nothing but black lives in the eyes, the scene is simply held off the headset
    (`OpenVRBackend::HoldScene`, the guide stage's way), so the compositor shows its stage - OBVR's
    dome - round the unchanged quad. The overlay quad, its place, size, distance, the laser and the
    clicks are not touched: no line of that path changed, so "same" is by construction, not by a
    measurement. Pure decision `ui/MainMenuDome.h` (`StepDomeShare`), carried out in
    `render/StageHost.cpp` (`ShareDome`), called from CameraHook's OnFrameEnd with the frame's
    camera pass, the loading state and the delivery's name.
  - **Wanted when** `[Render] MainMenuDome=1` and `LoadingStage=1`, OBVR holds the compositor, the
    main menu is in the menu stack (what it opens - options, load, save - stands on it, so the dome
    stays there), no load runs or loading menu is up, no film owns the screen, the engine drew no
    world this frame. Setting row "Dome in the main menu" (Screen & menus).
  - **One dome with the guide.** The scene is held while either the main menu's dome or the guide's
    stage (`GuideHoldsScene`) wants it; the grid is faded in by the first and out by the last, so the
    guide handing over to the main menu (or back) takes nothing out and in. The guide keeps hiding the
    main menu, the title music and its film. Its own log lines stay (with a note when the main menu's
    dome stood already / stays).
  - **Into a load.** The dome goes out when the load starts, the hold is released and the grid is NOT
    faded out: the loading stage's dome (override kept in place all session, `PlanLoadingStage`) is what
    the compositor shows once the load stops the frames, and the load's own frames (the loading art on
    the cinema screen) show as before. Not kept held through the load: that would hide the loading art,
    which nobody asked for. Out of a game to the main menu: the loading menu ends, the main menu enters
    the stack, the dome comes in again. First world frame: nothing held, as the loading stage did.
  - **Log.** "Main menu dome: in - the scene is held off the headset ... (delivery cinema+overlay)" and
    "Main menu dome: out - <why> (delivery ...)", once each edge; "Stage: the eyes held off the
    headset ..." / "the eyes submitted again" on the hold's edges ("Guide stage:" when the main menu's
    dome is not involved, as before).
  - **Tests.** main_menu_dome_test (unit, every flow: the setting, six refusals, in, steady, into a
    load, out the other ways, the guide's four hand-overs); red 33 of 33 checks against a stub, then
    green. Scenarios main-menu-dome.txt (Load page keeps the dome) and main-menu-dome-continue.txt
    (Continue: one "out - a game loads"): written, NOT run. guide-stage.txt and guide-stage-default.txt
    set `MainMenuDome=0` so they still test the guide's own stage.
  - **Not verified (headset / compositor).** (1) That the overlay's own transparent pixels, if the
    layer has any, now show the dome and not black: the layer's alpha on the main menu was not
    measured (the main-menu-layer capture shows the menu whole, not its alpha). (2) That the dome
    shows round the menu on SteamVR (the guide's stage proves the mechanism with an overlay on
    Windows and Linux, 2026-11-15; this uses the same calls). (3) Whether leaving the main menu for a
    load shows no flash between the dome and the first loading frame. (4) Whether a frame of the
    hand-over loading -> world shows the dome for an instant. The 2026-11-26 headset run is the test.

## For later: OpenXR through a 64-bit helper process (noted 2026-11-05, nothing built)

**Wanted (Nadi, 2026-11-05).** OpenXR in place of OpenVR, through a 64-bit helper process, so that
x64-only tools can work on OBVR's frames: the OpenXR layers OFXR Bridge and VectorXR (frame
generation), maybe DLSS, maybe DLSS 5.

**Known (2026-11-03, sources in docs/vr-modding/architecture.md and ecosystem-and-prior-art.md).**
- SteamVR 2.17 stable runs 32-bit OpenXR apps. A 32-bit OpenXR OBVR would still never load OFXR
  Bridge 0.3.2 or VectorXR 0.20.0: both are x64 only (PE 0x8664), and the OpenXR loader does not
  cross the 32/64-bit registry silos.
- So the only way to those layers is a 64-bit host process that is the OpenXR app (as FEAR2VR's
  xr64.exe), with Oblivion handing it each eye's picture.
- DLSS: NGX exists only as x64 and takes no D3D9 (only D3D11, D3D12, Vulkan, CUDA). DLSS also
  needs motion vectors and depth, which Oblivion does not make; DLSS 5 is announced for RTX 50.
  A 64-bit host would remove the 32-bit blocker only, not the motion vectors.

**To find out first (the cheapest step).** Whether DXVK's 32-bit Vulkan images can be exported as
external memory handles and imported into a 64-bit process, with a semaphore for the timing:
unverified. Without that, every frame would be copied through the CPU, which VR cannot afford.

**Cost.** Large to huge: a second process with its own OpenXR session, the shared images and
their sync, poses back to Oblivion within the frame, OpenXR input in place of OpenVR's
actions, and testing on Windows and on Linux (Proton). DLSS on top of that is huge again
(motion vectors from a 2006 engine).

## For later: a mirror tab on the tablet (asked 2026-11-28, spec only)

Nadi: a last tab "Mirror" on the tablet, a real mirror with the room behind and light dust.
Feasibility, options, stages and open decisions: docs/mirror-spec.md (recommended: a true
per-eye mirror, large, about 2-4.4 ms a frame while shown - a guess until its stage 2 measures).

## For later: the shield against its real mesh, and blows by real contact (noted 2026-11-27, nothing built)

Nadi, 2026-11-27, after the shield's block by contact (`[Hands] ShieldBlockByContact`,
docs/free-weapons-spec.md "The tester's Windows run of 2026-11-27", docs/combat-comfort-spec.md):
two refinements weighed and put off. Kept here so they are not lost.

### 1. A flight against the shield's triangles instead of its outline

- **Now:** an arrow is judged against the shield's outline in its own plane - row spans read
  from the model's vertices with the disc (game/ShieldShape) - and the disc's thickness.
- **What triangles would add:** holes and cut-outs inside a shield (the outline fills them),
  a strongly curved shield (the outline is a flat plate with a thickness), and the exact
  point on the surface.
- **What the player would notice [G]:** next to nothing on vanilla's shields (round, kite,
  heater, tower: one to two units at the rim). Only a mod's shield with cut-outs or a deep
  curve, and there only at its edge.
- **What it would be good for beyond arrows:** a general "ray against a real mesh" - blades
  against foes' shields and weapons, cut marks placed on the surface.
- **Cost:** medium. OBVR reads vertices (`ForEachWorldVertex`, game/NearbyItems.h) and no
  triangle lists anywhere: NiTriShapeData's indices and NiTriStripsData's strips are to be
  read first (engine unknowns). At an event only, so the per-frame cost is none.
- **Model and effort:** Opus 5.5 high.
- **When:** when the mesh ray is wanted as a tool for more than arrows. Not for arrows alone.

### 2. The outline, and real contact, for blows

- **Built 2026-11-27 (Nadi: blocking felt "oddly too generous and partly a few frames
  delayed"):** with `ShieldBlockByContact` on, a blow at the shield is judged against its
  outline as a plate, not a circle (game/BlockAngleLogic.h `ShieldByContactVerdict`,
  game/ShieldPlateLogic.h); the shield has its own reach, `BlockShieldReachUnits` 25 (the
  weapon keeps `BlockReachUnits` 40); a creature or fists are blocked only with the shield
  between them and the chest (`BlockShieldInterposeUnits` 6 past the outline), and a blade
  still short of the shield at the blow is blocked by the same "between". The face's angle
  (70) stays. Details and the tally: docs/free-weapons-spec.md, "The blows by the outline".
- **Stays for later - real contact:** the engine resolves a hit at one moment of the attack's
  animation, and the foe's blade is 10 to 37 units from a guard in the way then (the tally).
  Blocking only what the foe's blade actually meets needs that blade followed over the whole
  blow (a sweep, as the player's own blade has in game/MeleeSweep), then judged against the
  outline - and the blow's result held until the blade arrives. Cost: medium to large; the feel
  is unknown until the headset. Model and effort: Opus 5.5 high.
- **Also for later - the parry by the plate:** a foe's blade crossing the shield during its
  attack is a parry already (game/ParryLogic.h WhatMeetsTheirBlade: the pulse and the shield's
  sound at that moment, the next blow blocked whole), but against the shield's bound as a ball,
  and only with a weapon drawn and WeaponParries on. Judging it against the plate is small
  (ParryGuards takes the plate, a swept segment-to-plate test, the parry's frame fills it),
  Sonnet 5.5 medium; not built here because the parry frame is filled in CameraHook's
  StepWeaponContact, which sits at its size limit and would need a piece moved out first.
  `BlockReachUnits` in the INI. Only if real contact is wanted is the sweep worth building.

## Picture quality: three things seen in the headset (noted 2026-11-28, nothing built)

Nadi, after the Windows run of 2026-11-28 (08:18-08:27, the DLL main 937e431 plus the
swimming and books branches; `[Render] SinglePassStereo=1`, 90 Hz). Noted as asked,
nothing looked into: no picture and no measurement of any of the three exists yet, and
the run's log says nothing about them. Each needs its picture first (a hand-script
scenario with eye dumps or a film, docs/hand-script-harness.md) before a fix is chosen.

### 1. Water: the corners and edges of the reflections are jagged

- **Seen:** the reflections on the water have hard, stepped corners and edges; they
  should be smoothed - "durch ein Drittplugin oder WaterAA".
- **What there is** [R]: WaterAA (github.com/Naragorn/WaterAA, a plugin of its own; spec
  docs/water-shimmer-plugin-spec.md) calms the far water's sparkle through the water
  pixel shaders' normal sampling. It does not touch the reflection map's own edges. The
  reflection is the engine's planar capture into a small map
  (../OBNG/knowledge/water-reflections.md).
- **Not known** [G]: whether the steps are the reflection map's size (few texels a
  degree in the headset), its unfiltered sampling, no anti-aliasing in the capture pass,
  or the alpha-tested things (leaves, grass) drawn into it.
- **Ways, to be costed once the picture exists:** a larger or supersampled reflection
  map; a filtered lookup in the water shader (WaterAA's place); anti-aliasing the capture
  pass; a third-party plugin that already does one of these (none checked).

### 2. Far grass and trees flicker in and out over the ground, without end

- **Seen:** distant grass and trees fade their textures in over the ground and out
  again - visible, hidden, visible - endlessly, with the player standing still.
- **What there is** [R]: grass that flickers near the player with a still head was
  measured on 2026-11-02 as wind on alpha-tested grass with no edge anti-aliasing (17
  grey values a frame in tall grass, 0.6 on a lawn); FoliageAA
  (github.com/Naragorn/FoliageAA) supersamples the leaves' alpha test, the grass shaders
  are not in it; OBVR builds the grass all around the eyes (`[Render] GrassAllAround`,
  game/GrassCone.h). The trees' far fade is the engine's own (the tree LOD and its
  billboards).
- **Not known** [G]: whether this is the grass's fade distance being crossed back and
  forth by something that moves (the head's offset, the room follow, the two eyes'
  places under single-pass stereo), the tree LOD's switch doing the same, or the alpha
  fade itself dithering. That it never settles with the player still points at a
  distance or an eye that alternates, not at wind.
- **Ways, to be costed once the picture exists:** a hysteresis on the fade distances;
  one fade place for both eyes; the grass shaders into FoliageAA; a third-party plugin
  (none checked).

### 3. A constant shimmer on all textures

- **Seen:** "specular maps / bloom / HDR / something" shimmers all the time on every
  texture; to be looked into and fixed.
- **What there is** [R]: the earlier note "Texture flicker (test more later)" under
  "Also open" in this file; the parallax assessment's warning that shimmer is worse in a
  headset; `[Render]` settings that change the picture's sampling (the eye's render
  size and dynamic resolution, docs/dynamic-resolution.md; anisotropy and mip bias are
  the game's and the driver's).
- **Not known** [G]: which of these it is - specular aliasing (bright highlights on
  normal-mapped surfaces with no specular anti-aliasing), the HDR/bloom pass working on a
  frame that is rendered at another size than it expects, texture minification without
  enough anisotropy or with a negative mip bias, the eye's render size against the
  panel's, or dynamic resolution changing the size from frame to frame. Whether it is
  there with HDR and bloom off and with dynamic resolution off are the two cheapest
  splits.
- **First step:** one scenario, the head still, a wall and a floor in view, eye dumps
  in a row, run with HDR on/off, bloom on/off, dynamic resolution on/off, anisotropy
  16/off: the second difference between frames says which switch carries it.
- **Found and fixed 2026-12-01 (Windows harness, branch shimmer-1201): the bloom's first
  pass.** Nadi: the brightness shimmers only while the head turns, mostly outdoors by
  day, since OBVR's beginning. [R] The bloom (Oblivion.ini `bUseBlurShader=1`, his
  Windows game; HDR off) shrinks the frame to a 256 x 256 buffer (`iBlurTexSize`) in one
  draw with ONE bilinear tap a buffer texel (tes4decomp BlurShader_P20::Render
  0x007E9DB0, ISBLUR2000.pso). On the side-by-side frame (8072 x 3376) a tap stands for
  31.5 x 13.2 pixels and reads 4 of them: the glow is made from about 1 % of the picture,
  a different 1 % every frame the view moves. [M] Films of the right eye (1024 wide) under
  a steady 0.4-degree-a-frame yaw sweep, the second temporal difference of 64 x 64 block
  means (`d2_64`, grey levels; `tools` of D:\Modding\OBVR-run-logs\2026-12-01-shimmer,
  shimmer.py and mc.py): head still 0.01 to 0.05 everywhere (the floor); turning, the
  harbour by day 1.39, the meadow at noon 0.81, an interior 0.36; with the bloom off
  0.56 / 0.40 / 0.24. The fine detail (4 x 4 blocks, `d2_4`) did not change with the
  bloom (harbour 16.4 with, 15.2 without; meadow 12.3 / 12.2) - that part is plain
  aliasing; the bloom carries the brightness.
- **The fix** (render/BloomFilterLogic.h, render/BloomFilter.cpp, `[Render] BloomFilter=1`,
  default on): the same draw with the engine's own shader into a target half the frame's
  size, its taps on the corners of 2 x 2 blocks, then halved by linear copies to the
  buffer - every pixel reaches the glow. Measured in one game with the setting switched at
  marks (ab-toggle.txt, run 20261201-182343): harbour sweep `d2_64` 1.29 -> 0.73, the
  whole picture's brightness jitter 0.140 -> 0.062; meadow 0.71 -> 0.43, 0.066 -> 0.032;
  the head still unchanged at the floor; the harbour's still picture as bright as before
  (mean 131.4 against 131.8). Of the shimmer the bloom adds, 75 to 80 % is gone (harbour
  and meadow, against the bloom-off runs); the rest is the 256 buffer's coarse grid.
  Frame cost: not separable from run-to-run noise at the harbour (median frame GPU 11.99 ms
  without, 11.88 with; render thread 5.66 / 5.45 ms) [M], derived well under 0.1 ms (about
  9 Mpx of plain fill). Not covered: HDR on (the HDR route has its own blur, not touched),
  Linux (bloom off there), the headset itself.

**Cost of the first step for all three:** small each (a scenario and a measuring script in
the mould of `tools/water-far-flicker.py`), Linux harness. The fixes cannot be costed
before that. **Model and effort:** Sonnet 5.5 medium for the scenarios and the measuring;
the fix by what the measurement shows (a shader twin like WaterAA's: Opus 5.5 high).

## Swimming with the arms: parked, needs more work (Nadi, 2026-11-28)

Built on 2026-11-27 on the branch `swim-1127-win` (arm strokes carry the swimmer; its spec
is `docs/swimming-spec.md` on that branch) and in the owner's Windows test builds since
then. His verdict after two days of runs: "ja schwimmen ging noch nicht gut. das braucht
mehr arbeit, aber nicht jetzt."

- **State:** not merged into main, and not to be merged as it is. From 2026-11-28 the
  Windows test build is main alone, so swimming is the stick's again.
- **Not known:** what exactly was not good - he gave no detail, and no run was read for
  it. The log of 2026-11-27 23:34 has five strokes; how far each carried and whether a
  stroke downward dives was never evaluated.
- **When it is taken up again:** his words on what felt wrong first; then the strokes'
  lines of a run against what he did; then the harness scenario of the branch on Linux.
- **Taken up 2026-11-30 on `swim-1130`** (Nadi: "bau nun das schwimmen weiter. aktuell geht es
  eig nicht wie erwartet"): the two runs' logs show strokes setting off other gestures - the
  shield handed over (5 times in one swim, the body mirrored), the tablet's unroll tried, the
  arm-swing sprint, the game's grab, punches. Those are gated while swimming now, and the log
  says each stroke, a grip that holds no water and a summary (docs/swimming-spec.md, "What the
  two runs with the strokes showed", "The log"). Not in his game, not run in the harness or
  the headset yet. Next: a headset run on that build, read by its "Swim: stroke" lines, and his
  words on what felt wrong.

## Headset verdicts: Nadi's Windows run of 2026-11-28, 20:17-20:35

DLL built from test3-1128-win 13577ab (main 4806b0b plus the four cloud branches: body
upright, hand HUD fringes, menus facing the body, the map in the figure's place). His words,
and what `OBVR.log` of that run says [R = read in the log].

- **Body straight under the headset** (player-body-spec, 2026-11-28): "ja aber teste ich
  noch" - better, not signed off. [R] "the trunk's pose stood upright - it leaned 3.9 degrees
  aside, the hips 0.7 units across from the root, moved back over it"; one lean line, 7.0
  units back, 10.2 degrees.
- **Fringes of the texts** (hud-on-hands-spec 13): "ja sind weg". The 4-unit margin, a first
  guess there, held in the headset; the harness measurement is still not run.
- **Menus in front of the body** (menu-facing-spec): "passt". [R] 35 "Menu facing:" lines,
  placements and glides that settle.
- **The map in the figure's place** (inventory-tablet-spec 33): "passt".
- **The dome round the main menu** (the loading stage, above): "passt". [R] "Main menu dome:
  in - ... (delivery cinema+overlay)", "out - the main menu is gone".
- **The holding hand's fingers behind the page** (inventory-tablet-spec 32.2): "passt nun".
  [R] 62 lines; the index a few times "allowed 0.00 (none behind: the least deep) ... 1.0 cm
  through" - no curl of it stood behind the page then; he did not see it.
- **The mirror** (mirror-spec 15): hair and face sit - "haare und gesicht sitzt nun". Water
  reflections still off, and new: the sky much too near against the landscape. Both in work
  on mirror-6-1128.
- **Shield bash** (combat-comfort-spec): "passt jetzt". [R] 11 attempts.
- **Weight of shield, bow, staff, torch** (physical-combat-spec): "passt jetzt" - shield, bow
  and staff heavy, the torch light. The torch's weight 12 was a guess; it stands.
- **Asked new**: the top-centre texts (notices, Basic Primary Needs' lines) cannot be read
  while looking down - they shall come at the top of where the headset looks and glide as
  the rows do (in work on hud-view-1128); the tablet's place set again and made the default
  (inventory-tablet-spec 32.1.1); the guide's option rows without the section in front
  (onboarding-spec).

## Headset verdicts: Nadi's Windows run of 2026-11-28, about 21:30-22:05

DLL built from test3-1128-win 1e6554d. His words, and what `OBVR.log` of that run says
[R = read in the log].

- **Mirror, water and sky** (mirror-spec 16): "geht nun wie erwartet". [R] four "Mirror sky:
  ... the Sky root stood 0.00 units from the mirror's camera ... (both placed) ... the camera
  node not moved ... put back in 0.003 ms"; four "handed the frustum with top and bottom
  mirrored", the water camera's frustum read back mirrored (e.g. -0.667 -0.050 0.701 0.042).
- **Mirror, new 1**: the character's head in the mirror does not move when he moves his head.
- **Mirror, new 2**: running with the mirror open, the picture wobbles in the tablet's frame
  with black bars. [R] "a corner past the picture in 12 / 102 / 121 / 145" of 180 eye draws in
  several cost lines (0 in the runs standing still). Both in work on mirror-7-1128.
- **Texts follow the view** (hud-on-hands-spec 3): "passt". [R] eight "starts to glide after
  the view (a nod, pitch followed)" lines, each at 20.2-20.7 degrees apart.
- **Option rows without the section in front** (onboarding-spec): "passt".
- **Body straight under the headset**: not yet - "als wäre mein kopf immer eher über dem
  linken bein als mittig". [R] "the trunk's pose stood upright - it leaned 4.2 degrees aside,
  the hips 0.8 units across"; "the head 4.1 6.9 108.8 from the root".
- **New**: after mods or a chair put the view into third person, back in first person the
  body stood far behind him. [R] 16 third-person episodes, 5 "put into first person"; from
  line 16319 "Body: let down 105.9 units now - the camera 9.2 units above the body's root"
  alternating with "let down 0.6". Both body points in work on body-2-1128.
- **Asked new**: a row in the settings' help that puts the view back into first person when
  a mod leaves it in third (in work on pov-1128).

## Headset verdicts: Nadi's Windows run of 2026-11-28 late (after 22:44) - noted only, to fix next

DLL built from test3-1128-win 9ef7f22. His words; the log of that run is NOT read yet (he
asked for notes only: "das fixen wir alles morgen").

Signed off:

- The mirror while running: no wobble, no black bars.
- The body after a chair, and after a knockdown or a mod's third person: under him.
- Standing: the head between the feet.
- "Back to first person" in Start & help: works.

Open, nothing analysed, nothing built:

- **Mirror head looks at the hand, not the mirror.** The head in the mirror turns with the
  headset now, but the player's head looks at the hand that holds the tablet, not at the
  mirror ("nur dass der player kopf die tablet haltende hand anschaut und nicht den spiegel").
- **A mod stands him up and the view stays in third person.** LoversDeathDenied let his
  character get up, and the view stayed in third person (the row put him back by hand).
  To look at: why OBVR's own switch back after a knockdown did not take it.
- **The body flickered a lot** in this run - "vll auch tracking verloren", he is not sure.
  New with this DLL (body-2-1128, mirror-7-1128 or pov-1128), or tracking: not known.
- **The legs flicker frame by frame when he jumps on the spot.**
- **Looking down at himself to the left, the body is suddenly one step further left** - "ein
  IPD sprung weiter links", the same to the right.

## Tester report: an invisible 60-unit "blade" on bare fists (noted 2026-11-28; analysed and fixed 2026-11-29, branch fists-1129; the unintended fists open for Nadi)

A tester's report, passed on by Nadi on 2026-11-28 for the next day. OBVR 0.3.0 beta 9,
Quest 2, Full VR. Their words, shortened; nothing of it is verified against the code or a
log of ours yet.

- **What they see**: with an empty hand, things are knocked all over the place - items on a
  table cleared from a few feet away; wiggling the wrist knocks cups and plates off a table
  from 1-2 ft.
- **Their reading of their log**: with `Fists=1`, `BodyCollision=1` and `PushWorld=1`, when
  the fists come up with an empty weapon slot ("Fist: the slot is empty - fists up") there
  is no weapon shape ("Contact: the weapon 00000000's shape not read yet ... 0 shapes"), so
  the weapon body falls back to the default capsule: "capsule 1.5 units round, 60.0 long,
  from 0.0 0.0 0.0 to 0.0 60.0 0.0" - about 86 cm of invisible physics past the grip.
- **How it comes up in normal play**: the fists also come up without meaning to, from a firm
  grip (all four fingers curled past `FistCloseCurl` for `FistHoldSeconds`), e.g. while
  reaching to grab something.
- **Expected**: bare fists use a hand-sized body (or just the hand bodies), not the 60-unit
  default weapon capsule.
- **Their counts**: one session on 28 Nov - fists up 7 times, the 60-unit default body built
  17 times, "shape not read yet" 9 times. They offer to send their OBVR.log.

**Analysed 2026-11-29 - the tester read it right.** Nadi's log of 2026-11-28 23:07 shows it
too: the 60-unit body built 8 times - after the load with the fists drawn (line 1674), at
"fists up" (18550), and 6 times in the frames after a weapon's draw before its model was under
the hand. The cause: the weapon hand took the blade's body whenever `game::MeleeInHand` said
yes, and it says yes for the fists (an empty slot is weapon type None, which counts as swung);
the empty weapon node has no bound, so the blade's length fell back to 60 units. **Fixed:**
`game/WeaponHandBodyLogic.h` - the blade's body only for a weapon in the slot whose model is
drawn; bare fists, a sheathed weapon and a weapon not drawn yet get the hand's body (from the
hand's bones, 2.5 units round, 15.2 long in that log). No length stands in any more. Fist blows
land by OBVR's own hit test as before, never by the body. Details, the table of the 8 builds
and what is not verified: `docs/hand-weapon-collision-spec.md`, "Bare fists had a 60-unit blade
body". Headset: at "fists up" the log should say "Hands: the weapon hand's body is the hand's -
the fists up" and never "60.0 long".

**The fists coming up unintentionally - not changed, Nadi's call.** The thresholds
(`vr/Fist.h`): the four fingers past `FistCloseCurl` 0.90 for `FistHoldSeconds` 0.25 s, open
again below `FistOpenCurl` 0.35. Beta 9 was packed on 2026-11-16, before 7aef018 (2026-11-25):
on a Quest the middle, ring and little finger read the grip's value and the index the trigger,
so a full grip with the trigger pressed for a quarter second raised the fists. Since 7aef018 a
Quest's fist is the trigger alone and the grip plays no part, so "a firm grip while reaching"
no longer raises them; holding the trigger past 0.90 for 0.25 s does. Nadi's log: 3 fist
closes, 2 of them "fists up", 1 "fists down" (whether meant, the log cannot say). Options:

| Option | Cost | What it changes |
|---|---|---|
| A. Keep it; ask the tester to retest on the next beta (has 7aef018) | none | nothing; the report may already be gone on a Quest |
| B. A longer `FistHoldSeconds` default (e.g. 0.5 s) | cheap: one default, fist_test | a meant raise takes longer too |
| C. No fist while the hand reaches for something grabbable (in the grab's range) | small-medium: a "busy" input to `StepFist`, tests | no fists near clutter, even in a fight there |
| D. Fists up only by a fist raised to guard height | medium: new rule, tests, onboarding text | a different gesture to learn |

A first: free, and the fix above already removes the harm when the fists do come up.

## Blue patches behind the prison's bars (noted 2026-11-29, to fix later)

Nadi, 2026-11-29 evening, the beta 10 build (OBVR.dll dafed7ec, OBNG.dll 9168b201 with his own
OBNG.ini): "im prison gabs allerdings wieder ein paar wenige blue cullings hinter dem gitter.
später fixen." A few blue patches behind the grating in the prison - "wieder": seen before.
Nothing looked into. Where to start: blue is what is left where something was culled that
should have been drawn, so OBNG's occlusion culler first (on in his OBNG.ini, and that INI
ships in beta 10) - the bars are thin geometry in front of the cell. One run in the prison
with the culler off (OBNG.ini) tells OBNG's culling from OBVR's; `OBVR.log` and `OBNG.log` of
his run were not read. Also from that run, signed off: the crash at a held weapon's take
(hud-on-hands-spec 14.x) no longer happens.
