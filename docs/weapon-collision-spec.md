# Weapon collisions with everything (feasibility and design 2026-10-09; walls and bodies built 2026-10-09)

The tester (2026-10-09): "waffen kollisionen mit allem. machbarkeits
analyses. wie würdest du es umsetzen oder designen".

Read here as: the drawn weapon meets whatever is in its way - walls,
furniture, the ground, clutter, the living, the dead, an opponent's weapon,
a shield - and each answers the way it would: a wall stops the blade, a cup
is knocked over, a body is hit, a blade is parried.

Markers as in the other specs: **Read** (seen in the code, the
disassembly or a source), **Derived** (concluded from what was read),
**Unverified** (still to be shown in the game), **Proposed** (a design).
Addresses are Oblivion.exe 1.2.0.416.

## Verdict

| What the blade meets | Today | Proposed | Feasible | Size |
|---|---|---|---|---|
| Walls, floors, furniture, trees, doors (fixed bodies) | passes through | stops at the surface and slides along it; the controller goes on, the drawn weapon stays | yes, every engine piece is in use already | M |
| Clutter (dynamic bodies) | pushed by the keyframed body; fast swings pass thin things | pushed as now; a fast swing that crosses one kicks it | yes | S |
| The living | passes through; a hit when the blade passes the bound sphere | a slow touch stops the blade at the body; a swing hits and then passes through, as in PLANCK | yes, with OBVR's own bone capsules | M-L |
| The dead, ragdolls | pushed (biped layer) | pushed as now | built | - |
| An opponent's weapon | nothing | the blades meet: our blade stops; met during their attack, the blow is parried | likely; the blow's timing is unmeasured | L |
| Shields (theirs and ours) | ours blocks by the raised-hand gesture | a shield stops a blade; ours blocks the blows it meets | likely | M |
| Arrows and spells | nothing | parried by the blade | unknown | L |

The recommendation: **one contact step of OBVR's own for the drawn weapon,
kinematic, between the weight spring and everything that uses the drawn
pose.** Havok keeps pushing what can move (the keyframed body, built);
OBVR decides where the drawn weapon may be. Not a dynamic weapon on a
Havok joint (section 3.1 says why not).

## 1. What OBVR has already (read in the repo)

- **The drawn pose is apart from the controller.** `vr/WeaponWeight.h`
  lags the drawn weapon hand behind the controller by the weapon's weight,
  in the tracking space (`StepWeaponLag`, called in `vr/HandMode.cpp`).
  Everything downstream uses the drawn pose (`weaponHandRotation`,
  `weaponHandOffsetUnits`): the bone pin, the Havok body, the strike. A
  collision only has to decide this pose; nothing else needs to know.
- **The weapon is a keyframed Havok body** (`game/HandBodies`,
  hand-weapon-collision-spec.md): a capsule along the drawn blade
  (`BladeSpanFromNode`). It pushes clutter and ragdolls. Nothing pushes it
  back: a keyframed body has infinite mass, and against a fixed body nothing
  is resolved (Read, hkpMotion.h; the HIGGS author says the same of his
  hands).
- **The world's ray pick** (`game::PickWorldSegment`, bhkWorld vtable
  +0x88) answers the hit point, the surface normal, the fraction along the
  ray and the collidable hit. The collidable leads to its body and its
  filter (`game/WorldPush`), and the filter's low bits are the layer
  (STATIC 1, CLUTTER 4, BIPED 8, TERRAIN 13, CHARCONTROLLER 20 ...).
- **Layer 23** is OBVR's own quiet layer: its matrix row is kept without
  the character controllers (layer 20), checked every step
  (`game/HandBodyLogic.h`). A ray cast as layer 23 with the player's group
  does not stop at a controller's coarse capsule (Derived from the filter
  rule 0x008A7F70: different non-zero groups go through the matrix).
- **The strike by motion** (`game/MeleeHits`) tests the drawn blade against
  each living actor's bound sphere (0.7 of its radius plus 8 units) and
  hands a hit to the engine's hit function 0x005FEBF0.
- **Bones of other actors** are read already: by name through GetNiNode
  (vtable +0x154) and GetObject (+0x58) for leading by the hand
  (`game/Lead`) and for reaching to open (`game/ReachTargets`).
- **The block** is the engine's own, held by a gesture (`IsBlockGesture`,
  `IsWeaponGuard`), and the engine's cone check is rerouted to the gaze
  (`game/BlockCone.h`). How vanilla resolves a blocked hit is read in
  combat-comfort-spec.md, section 1: the target's process action has to be
  Block (6, 0x005E5670); the blocked share comes from 0x005474A0; a blocked
  melee blow without a counterattack makes **the attacker recoil**
  (0x005F4F00 at 0x00600565, action 7).
- **Process actions** are known (`game/GameAddresses.h`): Attack 2,
  AttackFollowThrough 3, Block 6, Recoil 7.
- **Controller vibration** goes through `TriggerHapticVibrationAction`
  (`vr/ControllerActions.h`, used by `vr/MenuHaptics.h`).
- **Engine sounds** play through 0x006AF880 (`PlaySwingSwish`). Oblivion.esm
  carries the sounds a contact needs (Read 2026-10-09, its SOUN records):
  `WPNHitBladeX` 0000C3C4, `WPNHitBluntX` 0000C3C7, `WPNHitHandX` 0000C3CA,
  `WPNBlockBladeX` 0000C3CB, `WPNBlockBluntX` 0000C3CC,
  `WPNBlockShieldLightX` 0000C3D0, `WPNBlockShieldHeavyX` 0000C3CF, and
  material collision sounds such as `CSpecialHeavyStone` 00097C14,
  `CSpecialHeavyWood` 00097C16 and `CSpecialHeavyMetal` 00097C15. Which one
  vanilla plays for what is not read; the names are the evidence.

## 2. How others do it (sources)

- **Blade & Sorcery:** "an invisible object track[s] the position of your
  controllers exactly ... a joint - think like a really strong rubber band -
  that connects this invisible object to the player's in-game hands. This
  allows you to put your controllers through a wall in-game, but your
  in-game hands get stuck on the wall"
  (reddit.com/r/BladeAndSorcery/comments/17jpdkv, quoted in
  physical-combat-spec.md).
- **HIGGS** (Skyrim VR): keyframed hand and weapon bodies; "there is no
  interaction between 'fixed' objects like walls and your hands"
  (reddit.com/r/skyrimvr/comments/100k7jp).
- **PLANCK** (Skyrim VR, nexusmods.com/skyrimspecialedition/mods/66025,
  read 2026-10-09): the weapon collides with the enemy's ragdoll "at any
  speed and will influence their ragdoll". Above a swing speed it counts as
  a hit, and "collision will be disabled between your weapon and that npc
  until the weapon stops colliding with the npc for a very short time
  (hitCooldownTimeStoppedColliding, default 0.22 seconds)", or after 1.2 s
  (`hitCooldownTimeFallback`). So **a hit passes through; a touch does
  not.**
- **Pseudo Physical Weapon Collision and Parry**
  (nexusmods.com/skyrimspecialedition/mods/100781,
  github.com/ijwzac/WeaponCollisionVR, read 2026-10-09):
  - geometric, not Havok: "it detects collision every frame instead of only
    the hit frame";
  - when the weapons meet while the enemy attacks (VR players need not
    attack), the "enemy's current attack will always be nullified" (with the
    player's stamina above 10 %);
  - the enemy recoils when the controller swings gently, recoils and
    staggers when it swings fast; both lose stamina;
  - "This mod delays melee hit events on the player for 9 frames ...
    because in Skyrim enemies have some cheating attack animations, where
    they hit you a few frames before their weapons reach you."

## 3. The design

### 3.1 One contact step, kinematic

Each frame, for the drawn melee weapon:

1. The controller gives the wanted pose.
2. The weight spring gives the drawn pose it would take (built).
3. **The contact step** sweeps the blade from last frame's drawn pose to
   that pose and stops it at the first contact that stops a blade (3.3).
4. That pose is the drawn pose for everything: the bones, the Havok body,
   the strike, the two-hand grip.
5. The spring is told where the blade stopped (3.4), so the weight goes on
   from there.

Why not a dynamic weapon on a Havok joint (B&S's way, physical-combat-spec
F2 way 2):

- A living person in Oblivion is only a character controller in the
  Havok world; their bones are not in it while they are animated (Read,
  0x008A493C..0x008A4962). The controller's proxy is a phantom, so a dynamic
  blade would likely not be stopped by them (Derived, not verified in 3.1).
- Fast swings already pass thin things between 60 Hz steps (tips measured
  at 5 to 40 units a step, a few at 81 to 155). A dynamic blade would pass
  walls the same way. A sweep of OBVR's own sees the whole path.
- The picture and the physics drift apart for a dynamic body (the held
  object's open issue).
- Opponents' weapons and shields are not in the Havok world either
  (Derived from the same rule: they hang on bones).

### 3.2 The sweep

- **What is swept:** five points on the drawn blade (the guard, a quarter,
  the middle, three quarters, the tip), each from where it was last frame
  to where it would be now, plus one ray along the blade at the new pose
  (guard to tip), which finds a blade that would end up inside something.
  The blade is `BladeSpanFromNode`'s span, the one the Havok body uses.
- **What is asked:**
  1. the Havok world: one ray pick per point (`PickWorldSegment`, cast as
     layer 23, so not stopped by controllers). The hit's layer says what it
     is;
  2. OBVR's own shapes, by arithmetic: capsules on the bones of the actors
     near the player (4 C), their drawn weapons as capsules (4 E), their
     shields as boxes (4 F).
- **The result:** the earliest contact - its fraction of the frame, the
  point, the normal, its kind (fixed, movable, living, dead, weapon,
  shield), the reference, the bone, and the blade's speed there.
- The pose at the contact: position blended, rotation slerped by that
  fraction (`SlerpTowards`). Over one frame at 90 Hz a turning point's path
  is close to its straight line (Derived; the error grows with the turn per
  frame).

### 3.3 What each kind does

| Kind | Found by | The blade | The engine | Feel |
|---|---|---|---|---|
| Fixed: layers STATIC, ANIMSTATIC, TERRAIN, TREES, PROPS, GROUND, STAIRS | the ray pick | stops, slides along | nothing | vibration and a sound by speed |
| Movable: CLUTTER, WEAPON on the ground | the ray pick | goes on | the body gets the blade's velocity at the point (WorldPush's kick), so a fast pass knocks it away | a light vibration |
| Living, slow (no swing) | bone capsules | stops on the body, slides | nothing | a light vibration |
| Living, a swing | bone capsules | goes through; that actor is passed for the rest of the swing (PLANCK's rule: until the blade has left them for 0.22 s, at most 1.2 s) | the hit, as now (0x005FEBF0), from the contact | hit vibration, the engine's hit sound |
| Dead, ragdoll: BIPED | the ray pick | goes on | the Havok body pushes it (built) | a light vibration |
| Their weapon | their blade's capsule | stops | during their attack: parried (4 E) | the block sound, a strong vibration |
| A shield | the shield's box | stops | theirs: our blow lands on the shield, not the body; ours: blocks (4 F) | the shield block sound |
| Triggers, water, NONCOLLIDABLE, CHARCONTROLLER, the player's own group | - | ignored | - | - |

### 3.4 Stop, slide, let go

- **Stop:** the blade is held at the contact, a blade's radius out along
  the normal.
- **Slide:** what is left of the frame's motion, without its part into the
  surface, is swept once more. A blade pressed against a wall and moved
  sideways scrapes along it.
- **Started inside:** when the along-blade ray hits at the drawn pose
  already (a teleport next to a wall, a door swung into the blade), nothing
  is clamped until the blade is free. A blade is never trapped.
- **Let go:** when the controller is further than a cap from the drawn
  hand (proposed 0.30 m or 45 degrees), the weapon goes back to the hand and
  passes through, B&S's "too far" case. Decision 1 below.
- **Back to the spring:** the stopped pose becomes the spring's state, with
  the velocity into the surface taken out (an inelastic contact). The weight
  pulls the blade on from where it stands; let go, it swings back to the
  hand with its weight. For a weapon with no lag (a dagger, or the slider
  at its lowest) the step keeps last frame's drawn pose itself.
- **Two hands on the handle:** the left hand already holds the handle where
  the drawn weapon is (`CameraHook.cpp`, the weight's grip), so it stops
  with it.
- **The view is never moved.** Only the drawn hand and weapon stop.

### 3.5 The feel

- Vibration on every contact, its strength from the blade's speed into the
  surface; a scrape repeats it softly while sliding.
- A sound from the list in section 1 by kind and weapon type, only above a
  speed, at most a few a second. Sound by surface material (stone, wood,
  metal): the shapes carry a Havok material in the NIF, but where it is at
  runtime is not read.
- A hit-stop: on a landed hit the drawn blade is held back for 2-3 frames,
  never the view. Optional (decision 4).

## 4. Each target in detail

### A. Walls, floors, furniture (M)

- Everything needed is in use: the ray pick with the normal, the drawn
  pose, the weight spring's state. New: the sweep, the stop and slide, the
  kind from the hit's layer, the handover to the spring.
- **Unknown:** how far architecture's collision stands out of its mesh.
  Clutter's stands 1 to 5 units out (measured, hand-weapon-collision-spec);
  if walls are similar, the blade stops a few cm short. To measure in the
  harness: the tip's distance to the drawn wall at a stop.
- **Unknown:** whether a ray pick stops at trigger volumes. If it does, the
  wall behind one is not seen; then cast again from just past it.
- **Unknown:** the cost of a ray pick. Today the hand rays cast 4 a pusher
  a frame without a measured cost; this adds about 6. The profiler measures
  it before the step goes on by default.

### B. Clutter (S)

- Pushing is built. The open bug "the sword's tip sometimes passes
  through" (measured: most real swings travel far enough between physics
  steps to pass a cup) is fixed by the sweep: a CLUTTER hit on the swept
  path gets the blade's velocity at that point - WorldPush's kick, already
  written for the rays.
- Clutter never stops the blade. A heavy thing slowing it is not proposed.

### C. The living (M-L)

- **Bone capsules** (physical-combat-spec F2 way 1): head, the three spine
  bones, pelvis, upper and lower arms, thighs and calves, each a capsule
  from one bone to the next with a radius per part.
  - The radii are proposed constants for a human (a head 10 units, the
    torso 14, limbs 5 to 7), times the actor's scale. Not measured on the
    meshes; the harness can compare them with the bound. To be replaced by
    capsules fitted to each actor's mesh: mesh-fitted-capsules-spec.md
    (2026-10-24, open).
  - Creatures: the "Bip01" names are not known for every creature
    skeleton; without them, the bound's upright column the shove uses
    (`HandAtBody`).
  - Node pointers are cached per actor with a fingerprint and read anew
    after a load (the skin-swap lesson).
- **Touch and hit:** a slow touch stops the blade on the body; a swing (the
  strike's own swing state) hits at the contact and then passes, PLANCK's
  rule. The contact replaces the bound-sphere test in `MeleeHits`, so a hit
  lands where the blade is seen, and the bone hit is known (for a later
  damage by body part - not proposed now).
- Shove and lead are untouched; they use the hands, not the weapon.

### D. The dead (built)

Their bones are in the world on BIPED (layer 8). The keyframed body pushes
them; the sweep lets the blade go on.

### E. An opponent's weapon: parry (L)

- **Their blade:** the "Weapon" node of their skeleton, along its own
  axis, to its bound's far end - `BladeSpanFromNode` on their node.
  Unverified: that the third-person skeleton carries the node and that it
  is up to date when OBVR reads it (actors in high process animate each
  frame; whether the transform is this frame's or last frame's is not
  known - a frame late would still fall inside a parry window).
- **The test:** our blade's sweep against their blade's sweep (two segments
  that both move), a few sub-steps per frame.
- **Physically:** our blade stops at theirs, as at a wall. Theirs is played
  by an animation and is not moved.
- **The parry:** they are in the Attack action (2) with the player as their
  target, and their blow has not landed yet. The blow is then resolved as
  blocked by the engine's own path:
  - The hit function asks whether the target is blocking (0x005E5670) and
    whether the attacker is in front (0x006131D0, already rerouted). For a
    parried blow, both answer yes. The call site of 0x005E5670 in
    0x005FEBF0 is not read yet; it is the same kind of hook as BlockCone.
  - Then vanilla runs: the block reaction, Block's experience, the fatigue
    and wear, and **the attacker recoils** (0x005F4F00, read). UESP's
    Oblivion:Block lists recoil only for hand-to-hand blocks; the
    disassembly shows it after every blocked melee blow without a
    counterattack, and the CS wiki agrees ("An actor is recoiling when their
    strike is blocked"). The code was read, so it is trusted over UESP.
  - **How much it stops:** vanilla's blocked share is at most 75 %, and with
    a weapon half the skill's (combat-comfort-spec: a Block 50 player stops
    25 %). For a parry that feels poor. Proposed: a parry stops the whole
    blow (the share answered as 1 for that blow, at 0x005474A0's call) and
    costs fatigue - as the Skyrim parry mod does. Decision 3.
  - **A fast parry:** a stagger of the attacker as well (0x005F4FD0, read,
    used by the shove), as the Skyrim mod does by controller speed.
- **Unmeasured, and the largest risk:** when Oblivion resolves an NPC's
  blow against where its blade is. The Skyrim mod delays the player's hits
  by 9 frames because Skyrim's blows land before the blade arrives. If
  Oblivion's do too, a parry would come too late; then the blow has to be
  held back a few frames (a hook on the hit against the player), which is
  more risk. First step: log, at each blow on the player, how far the
  attacker's blade tip is from the player's body.
- The gesture block stays as it is. A parry is the blades meeting, without
  holding the gesture.

### F. Shields (M)

- **Theirs:** the shield hangs on "Bip01 L ForearmTwist" (Read,
  `camera/FrameLogic.h`); its box from its node's bound. Our blade stops at
  it. When they are blocking, the engine decides as now; when they are not,
  a blow that meets the shield never reaches the body, so it is no hit -
  physically right, and a change from today, where the bound sphere is hit.
- **Ours:** the raised shield blocks the blows it meets: the same parry
  path as E, with the shield's factor. This is proposal A of
  combat-comfort-spec ("a block counts only when the blades meet") built
  on contacts instead of an angle.
- Our shield against walls: the same contact step can run for the left
  hand's shield, later. **Built 2026-10-11 (section 14), and the free hand
  with it.**

### G. Arrows and spells (L, unknown)

A projectile's position and velocity per frame, and a way to deflect or
end it, are not read. Not proposed now.

### H. Not proposed

- The hands at walls (B&S's hands). The same step can serve them later;
  the weapon first.
- Wear on wall hits, breaking things, sparks (Oblivion has no destructibles;
  a spark effect was not looked for), water splashes.
- Whether a wall hit's sound alerts sneaking targets is not known.

## 5. Settings (proposed)

Each part behind its own switch, as the tester asked for ReachOpens ("alles
hinter einem feature flag"):

- `[Hands] WeaponStopsAtWalls` (A, and B's kick with it), default 1.
- `WeaponStopsAtBodies` (C), default 1.
- `WeaponParries` (E, F), default 1 once measured.
- `ParryStopsAll` (decision 3: on), `WeaponLetGoMetres` (0.30; 0.60 since 2026-10-10, the tester: "bei 0,3 ist generell zu früh"),
  `WeaponLetGoDegrees` (45), `ContactHaptics` (strength, 0 off).

## 6. Phases and acceptance

1. **Measure (S).** The sweep runs and only logs: per swing what it met
   (kind, layer, reference, speed), the pick's cost, and at each blow on the
   player the attacker's blade tip against the body. Harness: a sword drawn
   into the harness cell's wall; a placed NPC in combat (the lead and throw
   scenarios place people already).
   - PASS: "Contact:" lines for the wall; the cost per frame in the profile.
2. **Walls (M).** Stop, slide, let go, the spring handover.
   - Harness: the scripted hand pushed into the wall - the drawn tip stays
     outside it while the controller is 20 cm inside; past the cap it lets
     go; pulled back, it follows.
3. **Clutter kick (S).** Harness: a scripted fast sweep over a cup knocks it
   down every time (today it sometimes passes).
4. **Bodies (M-L).** Harness: a placed beggar; the blade lowered slowly onto
   the shoulder stops there, no hit; a swing hits once and passes.
5. **Parry (L).** Only after the blow timing of phase 1 is known. Harness:
   the blade held across in front of the body against an attacking NPC; the
   blow logged as blocked and the attacker recoiling.
6. **Shields (M).**
7. **The headset** judges each.

## 7. Tests (pure, the FrameLogic pattern)

- The earliest contact of several rays; none; a hit at the first point.
- Stop and slide: the slide's direction, a second contact in the slide, a
  corner.
- Started inside: no clamp until free.
- Let go: by distance, by angle, back again.
- The spring handover: the velocity into the surface removed, the rest
  kept.
- The kind table: every layer to its kind, the ignored ones.
- Capsule against a swept segment; two moving segments; a parallel and a
  crossing pair.
- The hit pass-through ledger: touch, hit, left for 0.22 s, the 1.2 s
  fallback.
- The parry window: their action, their target, the blow landed or not.
- Each switch off.

## 8. Decisions (the tester, 2026-10-09)

"1) Variante A 2) Langsam an einen NPC gehalten liegt die Klinge auf 3) Gar
keiner (dein Vorschlag) 4) ja . fang an"

1. **Past the cap:** the weapon lets go and passes through, and a blade
   that went through strikes nothing until it is free again (added to A
   when it was explained).
2. **The living, slowly:** the blade rests on them; a swing hits and passes.
3. **A parry:** stops the whole blow ("gar keiner": no damage comes
   through) and costs fatigue - `ParryStopsAll` on.
4. **A hit-stop** on a landed hit: yes.

## 9. Built: phases 1 to 3, walls (2026-10-09)

- `game/BladeContactLogic.h` (pure, `blade_contact_test`), the Havok side
  in `game/BladeContact.cpp` (layer 23 picks, `ReadPickBody`,
  `KickBodyByBlade` in WorldPush), wired as `StepWeaponContact` in
  CameraHook before the strike; settings `[Hands] WeaponStopsAtWalls`,
  `WeaponLetGoMetres`, `WeaponLetGoDegrees`. controls-spec 4.32 has the
  details.
- Differences from the design above:
  - Each point's ray reaches the margin (1.5 units) past its end, so a
    point never ends nearer a surface than that - a ray that began on a
    face did not see it, and the next frame's ray went into the wall (unit
    test, a wrist turned into a wall in 5-degree frames).
  - A pose across something along its length is never taken: the slide's
    end, then the stop, then where the blade was; across something even
    there, it lets go (a door swung over the blade).
  - Nothing is fed back into the weight spring: it runs on behind the
    wall, and the blade follows it again as soon as the way is free. The
    spring's momentum into the wall is therefore not taken out - a heavy
    weapon let go of swings on as it would have. Not judged in the headset.
  - A camera jump (over 40 units or 15 degrees in a frame) sweeps nothing;
    the blade is taken up where it is wanted, through if inside something.
- **Harness** (`blade-wall.txt`, PASS 2026-10-09): the floor met at -256,
  a fixed static (layer 1, motion 7); the tip held at -254 with the hand's
  at -261 and -272; let go at 24.2 units; free again raised. 2.0 rays and
  0.004 ms a frame over 600 frames, no ray met anything but rigid bodies.
- **Answered from section 4 A:** a ray pick met only rigid bodies in the
  harness cell (no trigger seen); the cost is small. How far walls'
  collision stands out of their meshes is still not measured (the floor was
  met 2.5 units above the player's reference point, which says nothing of
  the drawn floor).
- **Not exercised yet:** a wall and the slide along it, the kick of a cup
  by a fast swing, the knock and the pulse, a two-hander. Headset open.

## 10. Built: the living and the hit-stop (2026-10-09)

- `game/BladeBodies.cpp` (the capsules on the bones), the living in
  `SweepBlade` and `StepBladeContact` (`BladeLiving`, `BladePassLedger`,
  `HitStopShare`); settings `WeaponStopsAtBodies`, `WeaponHitStop`.
  controls-spec 4.32 has the details.
- Differences from section 4 C:
  - The contact does **not** replace the bound-sphere test of the strike
    yet: a swing passes the capsules and the strike by motion hits as
    before. The blade only rests on people when it is not swinging. Taking
    the hit from the capsules is the next step, once the capsules' fit is
    seen in the headset.
  - Pressed into someone past the cap, the blade lets go into them (they are
    passed) rather than "through": it still strikes.
  - The hit-stop starts when a swing goes into a capsule, not when the
    engine takes the hit (a light swing's hit is held to the swing's end).
- **Not measured:** the capsules' radii against the meshes; creatures'
  skeletons (only a beggar's was read: 18 of 18 bones); the cost with many
  people near (the walk runs every frame a blade is drawn).
- **Harness:** `blade-body.txt` PASS 2026-10-09 (a lying, frozen beggar: the
  blade rests on them, pressed on goes into them at 21.2 units, a fast
  swing goes in with the strike's hit and the hit-stop). The runs before it
  found a limb crossed between two swept points passing the whole person;
  a pose across someone not passed is now refused (`PersonAcross`).
  `blade-wall.txt` PASS again on that build.

## 11. Built: the parry (2026-10-09)

- `game/ParryLogic.h` (pure, `parry_test`), `game/Parry.cpp` (the two
  reroutes), the cone's answer in `game/BlockCone.cpp`, their blades from
  `game/BladeBodies.cpp`; settings `WeaponParries`, `ParryStopsAll`
  (decision 3: on), `ParryFatigue` (10). controls-spec 4.32 has the details.
- **Read 2026-10-09 (dumpbin on the hit handler 0x005FEBF0):** the target
  is `esi`, the attacker `edi` (`mov edi,ecx` at 0x005FEC3B: the handler is
  a thiscall on the attacker); the block check `call 005E5670` at
  0x005FF7DF is thiscall(target) and answers in `al`; the cone's second
  argument is `[esp+20h]`, the arrow (`ebp`) or else the attacker; the
  share `call 005474A0` at 0x005FF8C7 takes five dwords - the target's
  Block (actor value 0x0F, read through vtable +0x284), its Luck (7), the
  float from 0x005F4880, and two flags - and answers in st0. A
  hand-to-hand block against an armed attacker skips the share (0x005FF885).
- Differences from section 4 E:
  - The blades meeting do not stop the player's blade yet; the engine's
    recoil throws the attacker's back.
  - Their blades are looked at four steps a frame, both moving
    (`BladesMeet`), within 4 units; the window is 0.8 s from the meeting,
    taken by their first blow in it.
  - A block forced for one attacker's parry is answered "not in front" for
    any other attacker's blow in it, so theirs lands.
- **Unmeasured until the harness or the headset says:** when a blow is
  resolved against where the attacker's blade is - every blow at the player
  logs the attackers' blades' distance to the eyes and to the player's
  blade ("Parry: a blow at the player ...").
- **Shields** (section 4 F, ours): the worn shield's ball parries as the
  blade does (`ShieldBall`, `BladeMeetsBall`). Their shields stopping the
  player's blade is not built.

**Open bug (the tester's run, 2026-10-09): the strike hits where the blade
never touched.** A power swing struck an NPC by the strike by motion's
sphere (the blade 52 units from the bound's centre; 0.7 of the radius 90
plus 8 = 71 allowed) and no capsule was entered - no "a swing went into
someone", no hit-stop. The sphere is far wider than the body the capsules
draw. Taking the hit from the capsules (section 4 C) would make the hit,
the hit-stop and the blade's rest agree; not built yet.

**Measured 2026-10-09 (`blade-parry.txt`, PASS - the hooks ran on 24 blows
at the player): Oblivion's blows land with the attacker's blade far from
the player.** A melee bandit attacking a player held still: at every blow
its blade's tip was 131 to 191 units (1.9 to 2.7 m) from the player's eyes,
its torso 140 to 165 units away - the reach fCombatDistance 128 (logged)
times the weapon's 1.0, from body to body. The player's blade circling 30 cm
out came no nearer than 110 units to theirs; no parry happened. A player's
blade reaches about 110 to 120 units from the eyes (a hand 0.6-0.7 m out and
a 67-unit sword), so a parry by touch needs the arm stretched out to meet
their swing at its far end, before their hit key - rarely, if at all. This
is the same thing the Skyrim parry mod works around ("enemies have some
cheating attack animations"), and worse: here the blade never comes near.
Ways on (not decided, see the tester):
- **A. Bring the attackers in:** their blows land from within
  fCombatDistance x reach; a smaller runtime value (never written to an INI)
  would bring their swings within the player's reach. It is the player's
  vanilla reach too, and other combat settings may decide how close they
  stand - unread.
- **B. A wider parry:** their blade within 40-60 units of the player's,
  not 4: a parry that asks for the blade put towards their swing rather
  than on it.
- **C. The guard on the line:** their attack parried when the player's
  blade lies across the line from their weapon hand to the player's chest
  during their swing - the blade held in the way.

**Built: option A (the tester, 2026-10-09: "A, mach erst den Harness-Test").**
- Tried first by the console (`setgs fCombatDistance 85`, a hand script of
  its own): the bandit struck from about 1.3 m (its torso 80-110 units off),
  its blade's tip 24-55 units from the eyes at each blow, and the circling
  blade parried ten blows - "blocked 1.00 of it (the engine's own share
  0.03, Block 10)", Block rising to 11.
- Then built (`game/CombatReach.h`, `combat_reach_test`): `[Hands]
  CombatReach` (85; 0 the game's own) holds fCombatDistance (0x00B36F20,
  checked by the name kept after it) while Full VR runs and gives the game's
  own back when it stops; a value set by anyone else meanwhile is taken as
  the game's own. A game setting changed at runtime is not kept in the
  savegame (cs.uesp.net/wiki/Con_SetGameSetting) and is no INI setting.
  `blade-parry.txt` with it: PASS, parries with "blocked 1.00".
- It is the player's reach as well: the strike by motion's test takes
  reach x fCombatDistance as its blade's length, so the player's blows now
  reach 85 units rather than 128 - nearer the 67 the sword is drawn.
- Not measured: creatures (their bites reach by the same setting), and how
  NPCs fighting each other look at 85.

## 12. The slow approach (built 2026-10-09)

Fighters run up as in vanilla and walk once within `[Hands]
SlowApproachMetres` (5; 10 at first) of the player - the movement-flag setters of the
high process rerouted (game/SlowApproach.h; controls-spec 4.33), harness
PASS. With `CombatReach` 85 (section 11) they then walk the last metres
and stand 1.2 m off to strike, which the tester felt as "die wollen einen
wrestlen" - the reach is the knob, 85 being what lets a parry meet their
blade.

The same setters hold a fighter still while the off hand holds them
(physical-combat-spec section 8), and the parry's forced block stops the
blows of one held by the head, the neck or the weapon arm.

## 13. Open (the tester, 2026-10-10, for later): the blade against shields and the other blades

The tester: "notiere für später waffen kollisionen auch mit schild. also
eigene waffe kollidiert mit eigenem schwert und gegnerischen
schwert/schild." Nothing built; what each part means and what exists:

- **The player's blade against the player's own shield.** Read as the own
  *shield* ("eigenem schwert" in the note - Oblivion gives the player one
  weapon, so there is no second sword of one's own to meet; to confirm
  with the tester). Today the drawn blade passes through the shield on the
  left arm: the contact step (section 9) casts against the Havok world, and
  the player's own shield is in no layer the blade's rays meet (section 4,
  "Opponents' weapons and shields are not in the Havok world either" - nor
  is the player's). The shield's ball exists already (`ShieldBall` on
  "Bip01 L ForearmTwist", the parry's); a blade capsule against that ball,
  as a stopper in `SweepBlade` with the left arm's pose, is the way.
- **The player's blade against an opponent's blade.** Today blades meeting
  during their attack are a parry (section 11): the blow is blocked, but
  the player's blade passes through theirs. Physically stopping on it
  means their blade (`BladeFoe`: `a`..`b`, the frame before's too) as a
  stopper in the same sweep - a segment-segment cast (`SegmentSegmentDistance`
  exists), with the slide and the let-go of section 9. Their blade moves,
  so a rest on it is a rest on a moving thing; the parry's 4-unit reach
  would stay the trigger for the block.
- **The player's blade against an opponent's shield.** Section 4 F: their
  shield's ball or box from their "Bip01 L ForearmTwist" node's bound
  (`CollectBladeBodies` reads their bones already), our blade stopping at
  it, and a blow that meets it no hit. Still open since the spec was
  written.
- Order proposed: their shield first (it also fixes a strike landing
  through a shield, a real fairness bug), then their blade, then the own
  shield. (Still open after section 14: that section is the hands and the
  own shield against the WORLD, not the blade against the own shield.)

## 14. Built: the free hand and the worn shield at walls and on people (2026-10-11)

The tester, 2026-10-11: "Gib nun einhand Waffe und Schild oder freier Hand
Kollisionen. Same für alle anderen Waffen mit der freien Hand." Read as:
with a one-hander, the shield on the other arm - or that hand, bare - meets
the world as the weapon does; with every other weapon, the free hand does.
Sections 4 F ("our shield against walls") and 4 H ("the hands at walls")
of the design, built on the same step. controls-spec 4.32 has the details;
here what differs from the design and what was measured.

- **One step, three shapes** (`game/HandContactLogic.h`, `StepHandContacts`
  in CameraHook.cpp): `StepBladeContact` is run for each hand the weapon is
  not drawn in, with the hand's span (the wrist to the fingertips, as its
  Havok body has it) or - with a shield on the off hand's arm - the shield's
  disc as two spokes (`BladeContactFrame::span2`, a second span the whole
  step sweeps alongside the first) and the shape's own margin
  (`marginUnits`: a hand 2.5, the disc half its thickness, 1.5 to 4). The
  settings `[Hands] HandsStopAtWalls` and `HandsStopAtBodies`; the let-go
  caps are the weapon's.
- **Who is free** (`FreeHandShape`): the off hand with a one-hander, a
  two-hander off its handle, a staff; both hands with nothing drawn or the
  fists up. Not: the weapon hand with a swung weapon drawn (the blade's),
  either hand with a bow drawn, a hand on a handle, round a held object,
  leading someone, holding a fighter. The staff and the torch themselves
  are not swept (only the hand is) - open, like their blades and shields.
- **Through people** at the shove's speed (1.3 m/s) or in a fist's swing;
  below it the hand rests on them (decision 2 carried over). The shove, the
  slap and the grab are untouched: they run on the same hand pose after
  the step - a hand resting on someone is within the grab's 6 units.
- **The shield's disc from its vertices**, not the bound's ball: the ball
  (the parry's `ShieldBall`) would hold a shield facing a wall a hand's
  length short of it. The vertices under "Bip01 L ForearmTwist" are read
  into the hand's frame; the principal axes of their scatter give the plane
  (the normal is the least spread) and a second pass the reach along each
  spoke. Measured on the Arena Iron Shield: 695 vertices, spokes 20.9 units
  (the bound 21.0 round), 13.1 units thick over boss and handle - so the
  margin is capped at 4 units rather than 7.5. A model that cannot be read
  falls back to the ball, swept as one point, and says so.
- **Not written back into anything but the hand's pose**: the shove, the
  grab, the fist's strike, the push, the Havok hand body and the pin take
  the hand where it stopped; the pick, the laser and the reach, which run
  earlier in the frame, take the controller's own pose (as for the weapon).
  A fist that went through a wall strikes nothing until it is free.
- **Harness** (docs/hand-script-harness.md): `hand-wall.txt` PASS
  2026-10-11 (both hands met the floor, held 3 units above it, let go at
  31.8 and 33.2 units past the 21-unit cap, free again; 2-3 rays and 0.011
  ms a frame), `shield-wall.txt` PASS 2026-10-11 (sword and shield: the
  blade's step had the right hand, the shield's rim met the floor, pressed
  on 12 units, let go at 22.7, free again).
- **Open**: the torch and the staff as shapes; the headset's judgement of
  the feel.

## 15. Built: the stoppers - the shield at the blade, the blade at the hand, the foes' blades and shields (2026-10-11)

The tester, after playing 287bcd1: "schild kollidieren nicht mit schwert.
hand nicht mit waffe." Section 13's three parts and section 4 F's "theirs",
built on one mechanism: `BladeLiving::stoppers` (capsules) and `::discs`
(game/BladeContactLogic.h) are shapes of OBVR's own the sweep holds the
blade or a hand at whatever its speed - the living are passed by a swing,
these never - and that are passed only once pressed past the cap, through
the same ledger by an id of their own, so the blade keeps striking (a shield
arm swung across the blade does not disarm a swing). controls-spec 4.32 has
the details. What was measured and what differs from the design:

- **A disc, not a ball**, for the own shield and the foes' (the ball of the
  parry would hold a blade a hand's length short of a shield it faces): the
  read disc (section 14) carried by the left hand's pose - for a foe by
  their twist bone's own transform, their model read the same way
  (`ReadShieldDisc` on "Bip01 L ForearmTwist", once per bound change or 90
  frames). Round at the longer spoke: a kite shield's short sides stop a
  blade a little early rather than let it through.
- **The foes' blades** are the parry's own list (`BladeFoes`), 2.5 units
  round, so a parry and a stop happen on the same contact: the parry's
  4-unit reach is met while the blade is held 2.5 + 1.5 units off theirs.
  Their blade moves; the blade rests on a moving thing and is carried a
  little - not judged in the headset.
- **The foes' shields** stop the blade whether or not they are blocking; a
  blow that meets the shield never reaches the body (4 F's "physically
  right, and a change from today"). The strike by motion's sphere test is
  still the hit test: a swing held at a shield has its hand go on, and the
  sphere test is on the DRAWN blade, which is held - so the blow does not
  land through the shield unless the hand goes past the cap.
- **The sweep's order** (found by the unit test, 2026-10-11): each swept
  point meets the stoppers and the discs first, then the living - a person
  behind a stopper the point is held at (their blade, your shield) is not
  reached, so a swing stopped at a foe's blade does not pass (hit) the body
  behind it. Before, the living were taken in the same pass whatever held
  the point short of them.
- **Open**: the torch and the staff as shapes (they pass through); the
  headset's judgement.

## 16. Open (the tester, 2026-10-14 evening): collisions he misses

After the evening's play, noted for later ("nichts coden!"), each against
what the code claims:

- **"kollisionen mit gegnern fehlen beim schlagen."** Section 10 built the
  living as capsules the blade meets, with the hit-stop (`WeaponStopsAtBodies`,
  default on; a swing passes through, a slow blade rests on them). What the
  tester misses when he strikes is not read yet: whether the hit-stop is too
  short to feel (`kHitStopFrames`), whether a fast swing passing through is
  what he means by "no collision", or whether the capsules miss the body
  parts he hits. His sessions' logs carry "Hands: struck" lines for every
  blow that landed and no contact lines to compare against; to be looked at
  with him in the headset, with the blade's step's trace on.
  **Built 2026-10-15 (section 17):** the living hold a swing, as Blade &
  Sorcery's bodies stop a blade.
- **"kollisionen mit linker hand fehlt."** Section 14 built the free hand
  against walls and people (`HandsStopAtWalls`, `HandsStopAtBodies`, a hand
  held there slowly rests on a person, a fast hand goes through). The left
  hand striking goes through by design; what he expects of it - the
  punch's stop, the slap's - is the same question as the left fist that does
  not hit (physical-combat-spec section 8, open bug).
  **Built 2026-10-15 (section 17):** the living hold a fast hand too, the
  blow still landing.
- **"kollision mit eigenem körper fehlt."** Nothing of OBVR's own stops the
  hands or the blade at the player's own body: the IK body's capsules
  (BodyIk's bones, player-body-spec) are not among the stoppers of section
  15, and the Havok world has the player's character controller only as a
  capsule the hands' layer no longer collides with (section 9, layer 23).
  A proposal: the own body's trunk and legs as capsules on its bones, as the
  foes' are, as stoppers for the free hand and the blade - held, never
  passed - so a hand cannot be put into one's own chest. Unmeasured.

## 17. Built: the living hold a swing and a punch, as Blade & Sorcery's bodies do (2026-10-15)

The tester, 2026-10-15: "ok wir bauen: Linke Hand + Gegner beim Schlagen.
mach es wie in blade and sorcery. analysier erstmal wie die es da machen be4
du startest." Section 16's first two items.

### 17.1 How Blade & Sorcery does it (read 2026-10-15)

Read on the official SDK wiki (kospy.github.io/BasSDK: the pages Damager,
Damagers (JSON), Collider Groups, Items - Best Practices, Item, Ragdoll,
Ragdoll Part, Ragdoll Hand) and in the developer's replies on the Steam forum
(The Baron, 2019). DeepWiki has no index of KospY/BasSDK; Context7
(/kospy/bassdk) carries the JSON overview only; the game's code (ThunderRoad)
is closed.

- **Everything is a rigid body in PhysX.** An item is a Rigidbody with the
  JSON's mass and drag and primitive colliders - "Even vanilla weapons in
  Blade and Sorcery use capsule colliders for all bladed weapons" (Items -
  Best Practices). A creature is a Ragdoll of Ragdoll Parts: each "requires
  a Rigidbody and CollisionHandler on the same gameObject" with a Collider
  Group of simple shapes, a mass (`ragdolledMass`, `handledMass`) and a
  CharacterJoint to its parent part; the hands are parts too (Ragdoll Hand:
  a touch collider, a palm collider, a simplified collider, finger
  colliders).
- **The hand follows the controller through spring-damper drives with a
  force cap.** The Ragdoll's `playerArmPositionSpring`,
  `playerArmPositionDamper`, `playerArmMaxPositionForce` and the rotation
  triple ("the spring strength applied to the ragdoll's arms when they are
  controlled by a player", "the maximum position force for player-controlled
  arms"); the options book exposes them - a player: "There is for positional
  and rotation, each a damper and a spring. The spring is a spring between
  your physical hand and your VR hand"; the developer: "people can change
  the physics spring and damper settings to make the 'weight'", and "the
  weapons are not 1:1 with real life in order to solve the impact issue". So
  a hand or a held weapon that meets a body is stopped by the collision
  while the controller goes on: the capped force cannot push it through,
  and the visible hand stays with the weapon.
- **The blow is the collision itself.** A Damager (blunt, slash or pierce,
  one per collider group) reads the impact: `velocityDamageCurve` turns the
  impact velocity into damage, impacts under `minSelfVelocity` are ignored,
  the effect scales between `intensityMinVelocity` and
  `intensityMaxVelocity`, `addForce` pushes the part hit (with ragdoll
  multipliers), `hitDelayByCollider` keeps one collider from counting twice.
  A slash sinks its edge in to `penetrationDepth` ("from center to the edge
  of the blade") along `penetrationLength` (the blade's) and may slide out
  (`penetrationAllowSlide`); a pierce goes in to its depth; blunt has
  neither. A body is passed only by dismemberment
  (`dismembermentMinVelocity`, parts with `sliceAllowed`) - or entered by
  penetration, the stab of physical-combat-spec section 9.
- **When the controller runs away from a blocked weapon** the player
  chooses: the "stuck object behavior" `block` or `drop` (the developer,
  2019: "set the stuck object behavior to 'block' and not 'drop'") - the
  hand stays with the weapon, or lets go of it.
- **Not read, so not claimed:** the drives' default values; whether the
  hands collide with the player's own ragdoll (the Ragdoll has
  `allowSelfDamage` for its own parts; the pages say nothing of the player's
  hands against the player's body); the code of the collision handling. I
  could not verify these.

### 17.2 What is the same here, and what is not

- **The capsules on the bones are the ragdoll parts' colliders, the sweep
  is the collision, the hold is the body stopping the rigid body.** The
  living become what the stoppers (section 15) already were: held at any
  speed. The hand is not physical here, so the force cap and the
  `block`/`drop` choice have one stand-in, decision 1 of section 8: pressed
  on past `WeaponLetGoMetres` (0.6 m) the blade or the hand goes INTO the
  person - they are passed, the blade still strikes (not "through" as at a
  wall), and the stab's path stays open.
- **The blow stays the engine's.** The strike by motion (the bound's sphere,
  0.7 of its radius plus 8 units) for the weapon; the shove, the slap and
  the punch by the controller's speed for the hand (read from SteamVR's
  velocity, so a hand held at a body still reads its speed). B&S's velocity
  curves and `addForce` have no counterpart; the engine's own damage and
  stagger apply.
- **No sinking of the edge** (B&S's slash depth): the blade is held its
  half-width (1.5 units) short of the capsule's surface, the hand 2.5. **No
  dismemberment, no penetration** (physical-combat-spec section 9, open).
- **Off** (`SwingsStopAtBodies=0`, `PunchesStopAtBodies=0`) everything is
  as before: a swing or a fast hand goes into them and passes them, the
  hit-stop slowing the swing.

### 17.3 Built

- `BladeLiving::hold`, `BladeContactFrame::bodiesHold`
  (game/BladeContactLogic.h): with the flag the living are taken like the
  stoppers - `SweepBlade` does not pass them for a swing, `PersonAcross`
  refuses a pose across them while swinging too. Everything else of the
  step is unchanged: the margin, the slide, the let-go past the cap INTO
  them, the ledger (passed until out of them for 0.22 s), someone who walks
  into the blade or whom the blade starts inside is passed.
- `[Hands] SwingsStopAtBodies=1` ("Swings stop at people") for the weapon's
  step, `PunchesStopAtBodies=1` ("Punches stop at people") for the hands';
  `WeaponStopsAtBodies` and `HandsStopAtBodies` stay the switches for
  meeting people at all.
- CameraHook: a swing held by someone is felt by its speed
  (`BladeTouchAmplitude`, as a stopper is; a blade laid on someone slowly
  stays the light pulse) and logged "Contact: a swing is held by <actor> at
  N m/s (n near) - pressed on N units past them the blade goes in"; a fast
  hand "Contact: a fast <hand> is held by <actor> ..."; the "rests on" line
  follows with the point.
- `[Debug] ContactTrace=N` (default 0): N lines of "Contact: trace - ..."
  for the weapon's and the hands' step, frame by frame while people are
  near and the shape swings, is held or goes in - the tip from and to,
  where it was drawn, held by whom (or which body), entered, event, gap,
  through, passed. Written for the harness runs below; it found both
  scenarios' faults.
- Tests: `blade_contact_test`, "The step: the living hold a swing" - 16
  flows: the default off; a swing held, not passed, no hit-stop, the tip the
  margin short; swung on within the cap; pressed past the cap into them,
  staying in unheld, cleared after a third of a second, held again; the slow
  rest unchanged; someone walked into it passed; a thin arm between two
  points held (without the hold the swing goes on); their blade before their
  body; the cross-piece (span2); a wall behind them not reached.
- **Harness** (docs/hand-script-harness.md): `blade-held.txt` PASS
  2026-10-15 - a beggar 70 units ahead, frozen, a longsword drawn and
  brought slowly level to 45 cm out; four slashes across them at 4.5 m/s:
  the first two held by them (at the guard's end at the slash's start, then
  at the tip at 4.1 m/s), each strike landed ("the blade met", "struck"),
  the hand going on took the blade into them at 42.4 and 43.3 units
  ("pressed on into"); the strikes' stagger moved the beggar 19 units back
  each time, so the last two slashes reached him no more (the strike needs
  the bound only, the hold the capsule). `fist-held.txt` PASS 2026-10-15 - a
  beggar 75 units ahead, a longsword drawn, the left fist with the grip
  squeezed punched 85 cm at 4.5 m/s: held by them 0.2 units from the
  controller at 4.3 m/s while the punch landed hard (3.5 m/s, "the off
  hand's punch, a weapon drawn") and knocked them down; the fingertips
  trail the controller by 4 units, so a punch 72 cm long fell 1 unit short
  of their chest in the run before. `left-punch.txt` PASS again (5.7 m/s,
  hard; the moving bandit's capsules not touched).
- **Found on the way:** a hand's jump to the holster and back is a swing of
  its own (28 m/s) - with the beggar in reach it was held by him before the
  scenario began; a jump of 0.37 m to a slash's start is one too and knocked
  him back before the first slash. The scenarios now move there slowly.
- **The cap at people, of its own (the tester, 2026-10-15: "bau die eigene
  grenze für personen, default 0 wie B&S block"):** `[Hands] BodyLetGoMetres`
  ("Lets go at people (m)"), default 0 - a person holds the weapon or the
  hand for good, however far or how turned the controller goes, until it
  comes back and the shape comes free; set, the shape goes into them past
  that distance (passed, still striking), as walls let go at
  `WeaponLetGoMetres`. `BladeContactSettings::bodyLetGoUnits`; the let-go
  check asks who holds: a wall or a stopper keeps the weapon's cap (and its
  angle cap), a person theirs. Unit flows: held 86 units on, turned 69
  degrees, free when the hand comes back, resting slowly for good, the wall
  and the stopper still letting go; a four-aligned test id, since an odd id
  reads as a foe's stopper.
- **The knockback of the player's hits (the tester, 2026-10-15:
  "problematisch wird auch ob wir dann gegner wegschieben mit schlägen. das
  wäre ein fehler", then "bau mal alle vier optionen mit toggle"):** what
  moved the beggar 19 units a blow was the engine's own hit knockback
  through the Havok character proxy (PlayerStagger.h), not the hold. `[Hands]
  EnemyKnockback` ("Hits push enemies (%)", default 0: none, as a B&S body
  stays where it stands; 100 the game's own; between, the push's vector
  scaled) and `EnemyKnockbackPowerOnly` ("Only power attacks push", default
  0). game/HitKnockbackLogic.h (`HitKnockbackShare`, hit_knockback_test: 17
  flows), PlayerStagger.cpp: the proxy call 0x0060008A now runs through a
  stub that hands the attacker (the handler's `this`, edi) and the power flag
  (the handler's first argument, [esp+0x1E4] of a frame esp never leaves)
  along; a hit to push nobody answers no proxy, one to push less leaves its
  share for the push call 0x006000AF, rerouted to scale the distance. A
  strike by motion hands its own power flag over (`SetMotionHit`) and the
  handler's reading is checked against it once ("Comfort: the hit handler's
  power flag read ... agrees"). Hits on the player stay NoPlayerStagger's,
  other fighters' hits the game's own. **Run 2026-10-15 afternoon:** the
  first motion hit's line read "the hit handler's power flag read 0 for a
  light strike by motion - the stack reading agrees" in every scenario; at
  0 % the knockback was skipped at every hit (the beggar stood at the same
  spot through four strikes, 26.0 to 22.2 health), at 100 % kept (19 units
  back a hit, as before).
- **Open:** the headset's judgement of the feel; the edge's sinking; a push
  on the person held (B&S's `addForce`, now that the engine's is off by
  default - a stumble of their own); the harness runs below.
- **Harness** (docs/hand-script-harness.md), all PASS 2026-10-15 afternoon:
  `blade-held.txt` with the defaults (held for good, the knockback off) -
  the beggar stood at the same spot through four slashes, every strike
  landed, "held until the hand comes back", nothing pressed into them; at
  slash 3 no new hold was logged because the blade was still held from
  slash 2, stuck on their far side while the hand came back round - the
  hold for good as designed. `blade-held-cap.txt` (BodyLetGoMetres 0.30,
  EnemyKnockback 100) - the old way: pressed on 21.0, 21.4 and 24.0 units
  the blade went into them, each hit moved them 19 units (a first run
  failed on the script's own contradictory expectations, inherited from
  blade-held). `fist-held.txt` - the punch held 2.8 units from the
  controller at 4.3 m/s for good, landed hard at 6.7 m/s (the knockdown is
  the shove's own, untouched by EnemyKnockback).

## 18. The target: Blade & Sorcery's combat, rebuilt (the tester, 2026-10-15)

"neues zielbild: nachbau vom B&S combat in OBVR." Section 17.1 has what B&S
does; this is where OBVR stands against it, element by element, to steer
what comes next. physical-combat-spec section 10 carries the same list for
the body and the hands.

| B&S element | OBVR | Status |
|---|---|---|
| A body stops the blade and the fist, the controller goes on | the living hold swings and fast hands (17), held for good by default (`BodyLetGoMetres` 0), the shallow band (19); the blade's grip goes on with the hand and the blade slides off them (24) | built, headset open |
| The hand follows the controller through a capped spring; a stuck weapon: block or drop | the held pose written back, the hand drawn where it stopped; no spring, no drop | built, as a hold |
| The collision is the blow, damage by impact velocity | the strike by motion by touch of the capsules (19), light or power by the swing's speed; the shove by the hand's speed | built; no velocity curve |
| Impulse on the part hit, the body stays | the engine's knockback off by default (`EnemyKnockback` 0), scalable; a hand or blade lying in an arm, the torso or a leg softens it and pushes it (`LivingPhysics`); no impulse from a blow | touch built 2026-12-10, the blow open (18.1 step 3) |
| A slash sinks its edge in and slides out | the blade slides along them and comes off at its tip (24); through skin, cloth and, hard enough, light armour it goes in and leaves a cut (`BladeEntry`, blade-penetration-spec 8) | built |
| Penetration: a thrust goes in and sticks | `BladeSticks`: the blade stays in until pulled or torn out, standing or in the ragdoll; skewer, blood (blade-penetration-spec 10 to 13) | built 2026-11-08 |
| Dismemberment | head, hands, forearm, arm, lower leg (`Dismemberment`, dismemberment-spec) | built 2026-10-30 to 11-05 |
| Hit locations, damage by part | nothing; the part is known (`BodyPart`) | open (physical-combat-spec 9; 18.1 step 2) |
| Blades and shields meet: a parry stops the blow | the parry (11), the torch's too (22), the stoppers (15), the block by angle and reach | built |
| The hands and the weapon against the own body | nothing (16) | open (18.1 step 5) |
| Weapon weight and inertia | `WeaponWeight`, the swing-through spring | built |
| Grabbing a fighter, throwing, the ragdoll hold | the grapple, the ragdoll grab (physical-combat-spec 8); one limb of someone standing held as Havok's while the rest fights on, the choke (`LivingPhysics`) | built, headset open |
| Hands and weapon as physics bodies that move things | keyframed Havok bodies for both hands and the blade (`BodyCollision`, hand-weapon-collision-spec); walls by the contact steps (9, 14) | built 2026-09-28 |
| The kick: a foot ahead, the fighters it meets stagger | `Kick`; on the right B, the foot by the leg IK, several at once, the shove's stagger told as a blow, hand-to-hand damage, a knockdown running or jumping (physical-combat-spec 11) | built 2026-10-30, headset open |
| One blow through several fighters (cleave) | a swing strikes up to eight bodies (the ledger, MeleeHit.h), but the living hold it at the first (`SwingsStopAtBodies`), so it reaches one | designed, section 23 (18.1 step 4) |

Table brought up to date 2026-12-15 against the code, the INI and the specs named.

### 18.1 What is left, in order (Nadi, 2026-12-15: "gieß das in die specs erstmal"; nothing built)

**Proposed: 0.3.0 goes out first; this starts after it** (Nadi's call, open).
Most of it stands on `LivingPhysics`, which no headset has seen.

| Step | What | Reused | New, and the risk | Cost |
|---|---|---|---|---|
| 1 | Headset check of `LivingPhysics`: hold an arm, push with the hand and the blade, choke, yank down | all of it | nothing to build; the gains and thresholds are starting values | a play session |
| 2 | Damage by the part struck: head and neck more, limbs less | the part the blade met (`BodyPart`) | where the factor enters the engine's hit (before `AttackHandling` 0x005FEBF0 or on its damage) is not designed; balance | small to medium |
| 3 | A blow pushes the part it hits, the body springs back | `LivingBodies`: bodies counted in, gains eased out and back | an impulse at the strike, scaled by speed and weapon weight; vanilla's own hit blend (`DoHit` 0x008AB040) writes the same gains, who wins is not read; not tried in a swing | medium |
| 4 | Cleave: a fast blow goes on to the next fighter | the swing's ledger (eight bodies), the pass | the speed at contact in the hold's rule; section 23 has the design | small to medium |
| 5 | The own body stops hands and blade | the stoppers (15), the body's bones (BodyIk) | capsules on the own bones; must not catch at the holsters, the belt or the mouth | small to medium |
| 6 | Fighters near keep their bodies in the Havok world during a fight | as step 3 | cost a person unmeasured; needs a cap on how many. Only if 3 feels late or thin | medium |
| 7 | Joint motors in place of the blend's spring | the class names are in the EXE (OBNG knowledge/ragdoll-blend.md) | whether the solver code is linked is not checked. Only if the spring feels wrong | medium to large |

Not planned: a new combat AI. Corrected 2026-12-15: Blade & Sorcery has none
that fights "by physics" either - its fighters play animations too, and springs
pull their ragdoll parts towards the animated pose (18.2). What is missing here
is that drive for everyone near (steps 3, 6, 7), not another AI.

Where it lives: OBVR. The hands, the contacts and `LivingBodies` are here;
OBNG gets the engine findings only. tes4decomp-public has no licence: read it,
never copy from it.

Each step: a switch, on by default after one clean harness run, measured with
several people near (performance-spec, "Deferred: a tighter filter").

### 18.2 Bonelab beside Blade & Sorcery (read 2026-12-15)

- **B&S's fighters** (SDK, Creatures/Ragdoll, RagdollPart, Creature): an animator
  plays the moves; `springPositionForce` is "the strength of the spring used to pull
  ragdoll parts toward their animated positions", each with a damper and a force cap,
  multipliers per part, weaker springs when `Destabilized`. Physics can be on only near
  the player (`physicToggle`, `physicTogglePlayerRadius`) - the cap step 6 needs.
- **Boneworks/Bonelab's player** is a physical body as a whole: "treats your entire
  avatar as a physical object which properly collides with everything else"
  (roadtovr.com, 2019-03-01); 82 kg, the legs push off to jump, no "infinite force"
  (Laatsch, gamedeveloper.com, 2020-03-06). Bonelab's strength and mass come from the
  avatar's proportions (roadtovr.com, 2022-09-26).
- **Bonelab's enemies** are an active ragdoll as well: the code mods patch
  `Il2CppSLZ.Marrow.PuppetMasta`, `PuppetMaster`, and `SubBehaviourHealth.TakeDamage(int m,
  Attack)` (github.com/Lakatrazz/BONELAB-Fusion). That `m` is the muscle struck: derived.
- **Bonelab's blades**: a `StabSlash` component works on the collision; surfaces carry a
  penetration resistance (MarrowSDK wiki, SurfaceDataCards). Players find its melee
  worse than B&S's: the edge scrapes instead of cutting, weapons wobble in the hand
  (steamcommunity.com/app/1592190/discussions/0/3395175706746883887). Several report
  motion sickness from Boneworks' physical body.
- **So** B&S stays the target. A physical player body is not taken over: the comfort
  cost, and the engine's character controller moves the player here.
- Not read: either game's own code, the springs' values, whether B&S's player has a
  physical trunk and legs.

## 19. Built: the tester's headset notes of 2026-10-15 - through the body, the fist, the grab

The tester, after a session on the morning's build (his OBVR.log of 11:31):
"1. ja geht aber manchmal auch direkt durch den körper... 2, same 3. nein
linker pinky trackt nicht daher kam keine faust. griff: gegner sackt in sich
zusammen 4. 100 oder 0 nix passiert, ist whl ok so" - then "Ja 1 + 2 + 3 + 4
knockback sollte schon gehen wenn das an ist."

### 19.1 Read in his log

- 20 "the blade met" lines, 12 with a hold within eight lines, 8 without -
  the blade 29 to 79 units from the fighter's bound centre at those. No
  "went into someone", no "pressed on into": the hold never passed anyone
  by its own rules. The fighter's bound radius read 87 to 116, so the
  strike's ball (0.7 of it plus 8) landed hits with the blade up to 1.1 m
  from his centre - swings through the air beside him took health.
- The left hand's only finger line: index 0.50, middle 0.00, ring 0.01,
  little 0.00, SteamVR's own animation 0.13 to 0.18 for the three. Three of
  four fingers never read, and the fist's rule leaves fingers out only
  when at least three have read - so all four counted and no fist came;
  all seven of his left blows were the open hand's.
- The grab: the known picture of section 8 of physical-combat-spec - the
  take knocked the fighter into his ragdoll, the pull's budget cut every
  change, the body 25 to 27 units behind the hand, lost after 0.3 s.
- The knockback: at 100 % he had "Only power attacks push" on, so his
  light hits were skipped there too ("skipped (Hands.EnemyKnockback 100 %,
  power only 1)"); his one power attack pushed, unlogged. The comparison
  was confounded, not the mechanism.

### 19.2 Built

- **The fist by the grip's force** (`[Hands] FistGripForce=0.6`, "Fist by
  grip (force)"; `game::HandBodyFist` with the grip force and the setting,
  `kFistGripRelease` 0.15 of hysteresis; HandMode carries each grip's
  force, an Index's rAxis[2].x). A grip squeezed to the force is a fist
  whatever the fingers say, and stays one until the force drops 0.15 below;
  the fingers' rule is unchanged beside it. Logged a few times per hand
  when the grip alone made the fist ("Hands: the left hand's fist by the
  grip's force ..."). hand_body_test: ten flows. Not provable in the
  harness (the synthetic controller has no grip force): the tester's next
  session.
- **The hit by touch** (`[Hands] MotionHitsByTouch=1`, "Hits need the
  touch"): a swing or a punch hits only where the blade or the fist comes
  within `touchUnits` (4; a fist 6.5) of one of the actor's capsules - the
  list the contact steps collected this frame (`MotionStrike::capsules`,
  the weapon's or the hands'), `game::CapsulesTouched` on the drawn blade's
  OWN span (the weapon's geometry at the drawn hand, as the contact step
  held it - a longsword's axis is 25 degrees off the hand's pointing axis,
  so the strike's blade along that axis missed a capsule the held weapon
  touched) or, for a fist, `kFistTouchUnits` (12) of itself. An actor with
  no capsule in the list is not hit (logged a few times); no list at all
  (the contact settings off) or the setting off: the bound's ball as
  before. Log "Hands: the blade touched <actor> - the hit by touch, within
  N units of a capsule (the drawn blade's own span)".
- **The shallow band** (`kBladeShallowUnits` 3, at most half a capsule's
  radius; `ShallowBand`, `CapsuleDepthAt`): a shape only just inside a
  person is held at them, not passed - in the sweep (a point starting in a
  capsule within the band is held where it is, the normal out of the
  capsule), in `PersonAcross` (across only past the band) and in the
  lying-in pass (passed only past the band). Found by the walked-into log
  on the harness's frozen beggar: his idle moved the torso's capsule over
  the blade held 1.5 units short of it, and the blade passed him. The
  thin-limb protection stays: a blade through a 2-unit arm's axis is 2
  deep, past the arm's band of 1. blade_contact_test "the shallow band".
- **The walked-into log**: "Contact: <actor> walked into the blade where it
  was (n near) - passed until ..." whenever the ledger grows without a swing
  going in, a let-go, a start inside or a blade through a wall; the hands
  the same. The stoppers' ids are left out.
- **The grab** (physical-combat-spec 8, ways B, C and D): the loss as a
  throw - a hand that outruns the body at the shove's speed throws it (the
  ragdoll: with the hand's velocity times GrabThrowStrength; standing: as
  the grip opening would, thrown or knocked down), a slow one loses it as
  before; `kGrabLiftMassAtHundred` 300 to 1200 (a Strength-25 hand's budget
  5518 to 22073, lifting 75 to 300 of a 530-mass ragdoll); `kGrappleReachUnits`
  6 to 14 (his misses were at 7.4 to 13.7). grapple_test: the flows and
  the constants.
- **The knockback kept whole** logged ("Comfort: the knockback of <actor>
  by the player's light hit kept whole (Hands.EnemyKnockback 100 %)") so a
  100 % run reads in the log.
- **Diagnosis**: the live INI carries `[Debug] ContactTrace=4000` for his
  next session.

### 19.3 Harness (2026-10-15 afternoon, Linux)

- `left-fist.txt` PASS - the beggar 55 units ahead now (the fist has to
  touch): three laps, three hits by touch ("the fist touched ... within 4.0
  units of a capsule"), light 26.0 to 25.1 and two power strikes to 20.4,
  the beggar standing where he was (the knockback off).
- `blade-held.txt` PASS - four slashes, four hits by touch on the drawn
  span (the blade 28 units from the centre at each, against 35 to 56 by the
  ball before), four holds, the knockback skipped at each, the beggar
  standing where he was; a first run with the touch on the hand's axis hit
  nothing - the weapon's 25-degree offset.
- `fist-held.txt` PASS - the punch held 2.8 units from the controller at 4.6
  m/s, landed hard.
- `grapple-ragdoll.txt` PASS - two takes, the torso at -2.5 units and the
  right arm at 10.1 (past the old reach of 6); the pull's budget 22073
  lifting 300; the torso 25 to 38 units from the hand over 0.8 s (the loss
  at 40 - close), the arm 3.5 to 18; both let go by the jump back as throws
  at 22.7 m/s; no loss.
- `left-punch.txt` PASS - four punches at the moving bandit, 3.4 to 6.7 m/s,
  all hard. `blade-held-cap.txt` from the morning not run again on this
  build.

### 19.4 Open

- The headset's judgement of all of it; the first "fist by the grip's
  force" lines with his force values (the 0.6 is a guess, the row tunes it).
- The torso's lag in the ragdoll hold (25 to 38 units of the 40 that lose
  it): way A of physical-combat-spec 8 - no loss while held, the body
  dragged - or a lower GrabWeight.
- The capsules' radii against the meshes (10 units of torso), still
  unmeasured.
- **Open bug (artemis, beta 6, 2026-10-22): the hold at people for good keeps a
  hand the player walks or turns away from - the body IK's arm stretches to it
  ("sticky hands ... like a piece of spaghetti").** The release asks only
  whether the sweep from the held hand to the controller still crosses the
  person, never where the controller is, so a controller carried round them by
  the stick keeps the hold. The cause, the relief (`BodyLetGoMetres=0.3`), the
  options and the harness plan are in controls-spec.md, the beta report of
  2026-10-22; the pick is option A: the hand's hold ends when the controller is
  outside the person, the blade's hold for good kept. **Built 2026-10-23,
  section 20.**

## 20. Built: a person holds a hand only while the controller is inside them (2026-10-23)

The Quest 3 tester's beta 6 report (2026-10-22): "'Sticky' hands. If you
approach a character and touch their body, your hand sometimes (actually,
quite often) gets 'stuck' to them. When you try to move away, your arm
stretches out like a piece of spaghetti!" - his picture a guard standing idle
and the sleeve drawn across the picture to the hand at his belt.

- **The cause, read:** section 17's hold at people for good (`BodyLetGoMetres`
  0) let go only when the sweep from the held hand back to the controller no
  longer met the person. The release never asked where the controller was.
  Walking or turning away on the stick carries the controller past them or
  round them, the line from the held hand still crosses them, the hand slides
  along their surface and stays, and the body IK draws the arm out to it. The
  harness showed it (`hand-held-walk.txt`, 2026-10-23 10:53, the build before):
  the hand rested on a frozen beggar, pressed 10 cm in; the player walked
  forward-right past him and the hand stayed held with the gap to the
  controller at 9.7, 41.3, 42.8 and 44.3 units, the drawn tip fixed on his
  chest, until the pass ledger took him ("walked into the left hand where it
  was") and the hand went on passed.
- **Built:** `BladeContactFrame::holdWhileInside` (BladeContactLogic.h): a
  person holds the shape only while the wanted shape - the controller's - is
  inside them, one of its swept points within the margin of one of their
  capsules (`ShapeInsidePerson`). Outside, the hold ends where the controller
  is: a new event, `BladeContactEvent::CarriedOff`, nothing passed, so the hand
  meets them again the moment it comes back; pushed clear through them it comes
  out on their far side, as Blade & Sorcery's hand does when forced. The hands'
  step sets the flag (CameraHook, the hand and the worn shield alike); the
  weapon's step does not, so the blade keeps section 17's hold for good. A cap
  at people set (`BodyLetGoMetres` above 0) works as before inside them. Logged
  "Contact: the <hand> came free of <actor> - the controller outside them, N
  units from where it was held".
- **Tests:** blade_contact_test, "a person holds the hand only while the
  controller is inside them" - 16 flows: the default off; nobody near; inside
  within the margin, outside past it; pressed in and held; pressed on with the
  controller inside; carried round them (the controller outside, the line still
  across them): free at the controller, not passed, not through; following the
  controller on; brought back: held again; pushed clear through: free on the far
  side; without the flag the same carry keeps the hold (the blade); the slow
  rest carried off; a set cap inside them unchanged. Written with the fix, green
  on the first run.
- **Harness:** `hand-held-walk.txt` PASS 2026-10-23 10:55 (headless, the build
  14761da3cf90500e): the rest on his chest at 0.65 m/s, pressed in at 1.50 m/s,
  then on the walk "came free of ... - the controller outside them, 16.5 units
  from where it was held" at the first frame the hand's span (15 units, pressed
  10 in) cleared his torso's capsule, the drawn tip at the controller from
  there; no "pressed on into". Headset: open (the feel of the release while a
  hand rests on someone and the player steps aside).
- **Relief for the testers on beta 6**, which has none of this:
  `[Hands] BodyLetGoMetres=0.3` ("Lets go at people (m)") frees a walk away past
  30 cm, by going into them.

## 21. Open wishes (Nadi, Windows, 2026-10-24)

- **A strike to the groin, with its animation** ("Crotch Schlag, Anim"). Hit locations are
  open (physical-combat-spec 9; section 18's table): the part the blade or the fist met is
  known (the capsules on their bones), the engine takes no location (0x005FEBF0) [R]. What
  animation a struck foe could play for it is unread [G: the stagger, or a knockdown; vanilla
  has no groin reaction]. First step: the capsule part named "Pelvis" on a hit logged, and the
  idle and stagger animations a foe can be given.
- **Foes recoil from a pommel strike** (built 2026-11-01, free-weapons-spec "Built 2026-11-01: the pommel strike") **and a half-sword thrust** (open) (free-weapons-spec 5.6): the
  recoil is the stagger the shove and the knockback already give (`EnemyKnockback`, off by
  default; ShoveActor) [R]; to decide is when a hit without the power flag recoils.

## 22. Built: the torch parries (2026-10-25)

Nadi, 2026-10-25: "mach das man mit torch auch blocken kann". Read as: the torch in the off hand
blocks a blow it is held into, as the blade and the shield do - the parry of section 11, by touch.

- **Not the raised hand.** The left hand raised blocks only with a shield (vr/HandInput.h,
  LeftHandBlocks; a tester, 2026-09-29: "linke hand heben wenn kein schild equiped, darf nicht als
  block zählen"), and a torch is held up to light the way. A raised torch as the Block action would
  hold the player in a block in every dark cave. The parry needs no pose: their blade meets the
  torch while they swing. The pose block for the torch is an option, not built: LeftHandBlocks with
  the torch and a `BlockWith::Torch` in the angle rule (game/BlockAngleLogic.h), the shaft as the
  blade's segment. Cost small.
- **The shaft** (game/TorchShaftLogic.h, `torch_shaft_test`; game/ShieldShape.cpp, ReadTorchShaft):
  read from the model under the left hand's "Torch" node, in the hand's frame, the way the shield's
  disc is - the line of the largest spread, its reach along that line from the vertices within 5
  units of it. The engine hangs the fire on the torch's FlameNode1 (Fire\FireTorchLarge.nif, read
  2026-10-25: a billboard quad 32 by 64 units), and its corners would have stretched the shaft half
  a metre past the head. Lights\Torch02.NIF (four LIGH records of Oblivion.esm) runs 48 units along
  its y axis, from 14 below the grip to 34 above, 5 thick. A shaft 16 to 120 units long, its spread
  across under a quarter of the spread along. Read again for another node or torch and every 90
  frames; carried into the world by the left hand's pose each frame (CameraHook StepTorchShaft).
- **The parry** (game/ParryLogic.h, WhatMeetsTheirBlade, `parry_test`): the blade first, then the
  shield's ball, then the torch's shaft, each from where it was to where it is, within the parry's 4
  units. A shield and a torch are never worn together. The torch parries with a weapon drawn or
  without (`[Hands] WeaponParries`; the foes are gathered round the torch when no blade is drawn).
  It is felt in the off hand, heard as WPNBlockBluntX (wood), and logged "Parry: their blade met the
  torch".
- **Bare fists** (read 2026-10-25, the hit handler's hand-to-hand branch, OBNG knowledge
  blocking.md): with neither a weapon nor a shield equipped the block is hand to hand, and against
  an armed attacker the handler loads 0 as the share at 0x005FF890 without asking 0x005474A0. A
  torch is neither. A parried blow at a torch-and-fists player would have landed whole, as would a
  blow from someone the off hand holds while the weapon slot is empty (derived; section 11 and
  physical-combat-spec 8 were measured with a sword). The compare at 0x005FF87E now goes through an
  18-byte stub (BuildHandToHandStub): a stopped blow goes on to the share, where it is stopped
  whole; any other blow is compared as before.
- **Harness 2026-10-25, Linux, PASS both** (a melee bandit, tgm, CombatReach 85, the torch circled
  round the player at chest height as blade-parry.txt circles the blade):
  - `torch-parry.txt`, bare fists (the state lines read "slot 0", nothing equipped): the shaft read
    at once, 368 vertices, 47.9 units along the hand's y axis (-20.6 to 26.8); "the hand-to-hand
    compare (005FF87E) goes through a stub"; 24 blows, one met the torch, "blocked 1.00 of it (the
    engine's own share 0.01, Block 10)". That line comes only through the stub: without it the
    handler skips the share for a hand-to-hand block against a weapon.
  - `torch-parry-sword.txt`, the Steel Longsword drawn and held back out of the swings: 24 blows,
    four met the torch, each "blocked 1.00 of it". The blows log their distance to the torch since
    this run ("N from the torch"): 0 to 60 units at the blow, a quarter of them within 12.
  - The parries per blow are the scripted circle's, not a player's: a hand that puts the torch
    into the swing meets it far more often. Headset open: the feel, and whether 4 units of reach
    are enough for a torch held into a cut.
  - Nadi's Windows game of 2026-10-25 evening (the log of 21:17): 24 blows logged with their
    distance to the torch, three met it, each "blocked 1.00 of it" [M]. Nadi's word that night
    ("torch fix auch") is read here as the fireball fix (controls-spec); whether it covers the
    parry's feel too is not said.

## 23. Open wish: one blow through several fighters - cleave (the tester, 2026-10-25)

"mehrere gegner gleichzeitig treffen (cleave) soll möglich sein beim
nahkampf in obvr" - asked first for the kick (physical-combat-spec 11,
decision 5), then for the melee as a whole. Nothing built for it yet.

### Read in the repo (2026-10-25)

- **The strike can already take several.** The strike by motion hands
  each body the blade touches to the engine's own hit (`AttackHandling`
  0x005FEBF0, the target named; game/MeleeHits.h): the damage, the power
  factor, the block, the crime are the engine's, per body. The ledger
  (`SwingLedger`, game/MeleeHit.h) admits each body once per swing, up to
  eight: "a swing does not hit a ninth body".
- **But the blade never reaches the second.** Since 2026-10-15 the living
  hold a swing (`[Hands] SwingsStopAtBodies=1`, section 17; held for good,
  `BodyLetGoMetres` 0): the blade stops at the first person's capsules and
  stays there until the hand comes back, so a swing strikes one fighter -
  two only if both are touched where it stops (not tested). With
  `SwingsStopAtBodies=0` a swing goes into a person and passes them for
  the rest of the swing (PLANCK's rule, section 3.3) and strikes everyone
  along the arc - cleave, but no body ever stops a blade.
- **Power is known too late to decide it.** A swing becomes a power attack
  by its length (`[Hands] PowerSwingMetres`, 1.5 m since 2026-10-25); a body met
  before that is held until the swing is over. A held swing never grows
  to the power length, so "a power swing cleaves" cannot be told at the
  moment of contact by length.

### How Blade & Sorcery does it (read 2026-10-25)

Read on the official SDK wiki (kospy.github.io/BasSDK, the pages
Components/ThunderRoad/JSON/Damager, Creatures/RagdollPart, JSON/Item,
Guides/Items/CreatingItems); the game's code (ThunderRoad) is closed, so
what follows from the settings is derived, not read.

- **No cleave rule in the settings.** A weapon's damagers (blunt, slash,
  pierce, one per collider group) read each impact of the rigid weapon on
  a rigid body part; damage by the impact's velocity
  (`velocityDamageCurve`). What limits repeats is time, per collider:
  `hitDelayByCollider`, "Time in seconds before this damager can collide
  with the same object again" - a second person is a new object and is hit
  whenever the blade reaches them. `collisionMaxOverride` caps the item's
  collisions ("0 = disabled"). **Derived:** in B&S a blow strikes several
  people when the physics carries the blade to them - there is no
  "cleave" switch to copy.
- **What lets the blade carry on through the first one** (each a setting of
  the slash or pierce damager):
  - the slash sinks in and may slide out - `penetrationAllowSlide`: "If
    true, the object can still slide while penetrating. Used for
    penetrating slashes, allowing the blade to slice out";
  - a limb is cut off at enough force - `dismembermentMinVelocity`, "The
    minimum amount of force required to dismember limbs", on parts with
    `sliceAllowed`; and after a cut `dismembermentNoPenetrationDuration`
    keeps the blade from sinking into anything for a while, so it goes on;
  - a thrust can come out the other side - `penetrationSkewerDetection`
    and `penetrationSkewerDamage` (extra damage for skewering);
  - a blunt weapon pushes the part hit - `addForce` with ragdoll
    multipliers - and goes on as far as the push moved the body out of
    its way (derived).
- **And what stops it:** the body's collider stops the weapon's rigid body,
  and the hand behind it is held by its capped spring (17.1) - so a slow
  or a light blow stays in the first body, a fast one slices out, cuts
  through a limb or shoves the part away.
- **Not read:** the default values (how fast is "fast enough" for a
  slide-out or a cut); whether a torso can be passed at all without a cut
  (the RagdollPart page lists slicing for parts with `sliceAllowed`, necks
  through `sliceChildAndDisableSelf`). I could not verify these.

**What that means for the proposal below:** B&S's speed decides it too -
the slide-out and the cut are gated by velocity, not by a rule about how
many. OBVR has no rigid hand and no slicing, so one speed at the moment
of contact stands in for all of them; the time-per-target of
`hitDelayByCollider` is OBVR's once-per-swing ledger.

### Proposed

1. **A blow fast enough cuts through.** At the moment the blade meets a
   living person's capsule, the weapon hand's speed decides: at or above
   `[Hands] CleaveSpeedMetres` (proposed 4 m/s, to tune in the headset)
   the person does not hold the blade - it is struck and passed for the
   rest of the swing (the existing pass ledger) and the swing carries on
   to the next; below it, the person holds the blade as today. The B&S
   feel stays for a slow or a light blow; a full swing cleaves. Pure:
   one more input to `BladeLiving::hold` (the speed at contact) and its
   rule, covered in blade_contact_test.
2. **Each one struck is the engine's full blow** - the engine reckons each
   hit (weapon, skill, armour, power factor by the swing's length when it
   ends). No falloff for the second and third (not asked; a setting later
   if the headset says it is too strong).
3. **The haptics and the hit-stop** take the first body met; the next
   ones in the same swing add a pulse each.
4. **What else?** The kick cleaves by its own rule (physical-combat-spec
   11); a punch stays held (a fist does not go through a body); a thrust
   stays as it is (a stab stops in the first body - section 9 of
   physical-combat-spec, "stabs that stick", open).
5. **Open, not asked:** two-handers cleave at a lower speed; a blunt
   weapon passing by pushing the first one aside (B&S's `addForce`) rather
   than by cutting; a cut-through only where a limb would be cut (the
   dismemberment-spec's bone cut, B&S's `sliceAllowed`); a shield in the
   way stops the cleave (the shield's disc already stops the blade -
   section 15, unchanged).

### Cost: small to medium

The ledger, the pass, the engine's hit per body and the hand's speed
exist; new is the speed at contact in the hold's rule, the setting
(settings row "Cleave from (m/s)"), the flows in blade_contact_test (slow
held, fast passed, the next body struck in the same swing, at most eight)
and a harness scenario: two bandits side by side, a scripted fast sweep
through both - "Hands: struck A ... swing N" and "struck B ... swing N"
with the same N - and a slow one held at the first. The threshold's feel
is the headset's.

## 24. Built: the blade slides off people (Nadi, 2026-10-26)

Nadi, after his Windows sessions: "Schwert bleibt oft zu sehr an npcs
hängen fast schon kleben. Soll eher wie b&s sein. Hilft da unser neues mesh
measuring. soll in der ini das feature aus sein? wir habe ja nun besseres
mesh size berechnung für nps und rüstungen".

### 24.1 Measured in his log (OBVR.log of 2026-10-25 evening, Windows)

- The fitted capsules were on (`FittedBodyCapsules=1`, his live INI; "Capsules:
  ... fitted" lines for every fighter, the torso 8.5 to 14.6 units round against
  the guessed 10). The sticking was felt with them.
- `[Debug] ContactTrace` (4000 lines) recorded 110 holds of the blade by
  people, 813 frames: in 396 of them (49 %) the drawn tip did not move at all
  (under 0.6 units) while the controller's moved; 32 holds lasted 10 frames or
  more, half of their frames standing still. The gap between the drawn blade
  and the controller: median 10 units, 90th percentile 33, at most 63 (0.9 m);
  13 holds past 30 units. One hold, for example: the drawn tip at the same
  point for 21 frames while the controller's tip went 82 units on, ended only
  when the fighter walked into the blade.

### 24.2 The cause (read in game/BladeContactLogic.h, derived for the log)

`StepBladeContact` held the whole pose where the blade met someone, the grip
too. Its slide (`SlideTarget`) took out only the grip's way into the surface
and kept the hand's full turn; a swing's turn presses the blade into them, so
the slid pose lay across them, `ShapeAcross` refused it, the stop was the held
pose itself (`safeFraction` 0 when it rests on them), and the pose of the frame
before was kept - frame after frame, until the sweep back to the controller no
longer crossed them (the hold for good of section 17, `BodyLetGoMetres` 0). A
tip unchanged to the unit for 21 frames is that pose kept whole (derived: a
slide moving the grip would move the tip).

The fitted capsules decide **where** the blade stops (at the armour, not a
guessed column); they do not decide **how long** it stays. They are no cure
and stay on.

### 24.3 What Blade & Sorcery does (read 2026-10-26)

- The SDK's Damager JSON (kospy.github.io/BasSDK/Components/ThunderRoad/JSON/Damager.html):
  `penetrationAllowSlide` "If true, the object can still slide while
  penetrating. Used for penetrating slashes, allowing the blade to slice out";
  `addForce` "On impact, this much force will be applied to the hit object",
  with `addForceRagdollPartMultiplier`.
- A player on the B&S subreddit (2019, r/BladeAndSorcery "Just wondering"): a
  lodged blade "can only be pulled 'upwards' ... For that reason, most weapons
  are configured not to lodge deep into target surface during a slashing
  attack".
- A B&S player (2022, r/BladeAndSorcery "Am I gripping wrong?"): "sometimes
  the blade will get stuck on the limb and stop following my hand" - B&S
  bodies stop blades too; the difference is that its blade is a rigid body
  that turns and slides, and the part it hits is pushed.
- Not built here, so not claimed: B&S's ragdoll yielding (the body part
  pushed away); the edge sinking in.

### 24.4 Built

- `BladeContactFrame::slidesOffPeople`, `SlideOffPeople`, `TurnOffPeople`,
  `ShareOffPeople`, `DeepestInPeople` (game/BladeContactLogic.h). When a person
  (not a stopper) holds the blade, a candidate goes first: the grip where the
  hand is, the blade turned about the grip out of every capsule it lies in
  (up to 8 passes, at most 0.35 rad a pass, the margin short), the way there
  checked pose by pose (12 steps, 6 halvings) not to cross anyone deeper than
  the shallow band, then the blade turned on toward the hand's own turn as
  far as they let it; the way checked against walls, stoppers and shields by
  the sweep. Clear all the way, it came off them at its tip: the new event
  `SlidOff`, free where the hand is. It cannot slide - the step is as before
  - when the push is along the blade (a thrust straight at them), the grip is
  in them, the blade's line runs through their axis, the way crosses a thin
  limb, the blade is wedged (their forearm where it would turn), or a wall
  is where it would turn. Walls and the stoppers are unchanged.
- `ClosestOnSegments` (Ericson 5.1.9's closest points; `SegmentSegmentDistance`
  now wraps it); `CrossOf3` and `Normalised` moved here from HandContactLogic.h.
- `[Hands] BladeSlidesOffPeople=1` ("Blade slides off people", HandMode.h,
  Config.cpp, SettingsList.cpp, OBVR.ini); 0 the old hold. CameraHook sets the
  flag on the weapon's step only (the hands keep section 20's rule).
- The instrument: `BladeHoldWatch`, `StepBladeHoldWatch` - one line when a
  person's hold ends, "Contact: <actor> held the blade N frames - the grip with
  the hand (at most N units off) / held back up to N units from the hand, the
  blade at most N degrees off the hand's turn, N frames standing still while
  the hand moved; then it slid off them at its tip / came free / was passed -
  they walked into it / went into them past the cap / ..." (200 lines). The
  swing-held line says "the grip goes on with the hand, the blade slides off
  them" with the slide on.
- Tests (blade_contact_test, written first): "the blade slides off people" -
  the old hold frozen (the grip 41 units behind); the slash with the slide:
  the grip with the hand every frame, never across them, the blade turned off
  them on the side it met them, free past them, not passed; a slash turning
  as it goes slides off, `SlidOff` said; the grip's way across a thin arm:
  not slid; the hand across their middle in one frame: pivoted off; the
  blade's line onto their axis: held; wedged between body and forearm: held,
  never across either; laid on them slowly: the grip with the hand; a thrust
  straight at them: held; a thrust beside their middle: glances off; a turn
  alone: as before; a wall where it would turn: never into it; a wall and a
  foe's blade: the same with the setting as without; a set cap at people: the
  angle cap lets it into them. "The watch on a person's hold": seven flows.
- **The turn cap at people** (`[Hands] BodyLetGoDegrees=45`, "Slices out of
  people at (degrees)"; `BladeContactSettings::bodyLetGoRadians`, the step's
  `slicedOut`): sliding off them, a blade they have turned further off the
  hand's turn than this slices out of them - into them, passed (the strike
  already landed), drawn where the hand is; 0 never. Only with the slide (the
  old hold keeps the blade however the hand turns). Logged "Contact: the blade
  sliced out of <actor> - turned N degrees off the hand's turn". Added after
  the first harness run below: without it the blade lay along the beggar up to
  63 degrees off the hand for the whole 1.5 s the hand rested past him. 45 is a
  guess (the weapon's own cap at walls, `WeaponLetGoDegrees`); the headset
  tunes it. Flows: the settings (none unasked, 45, not a number, under 0, past
  180); "turned past the cap at people: it slices out of them, passed, drawn
  where the hand is"; "the turn cap at people is the slide's".
- Harness: `blade-slides-off.txt` (blade-held.txt with the slide and the
  fitted capsules); `blade-held.txt`, `blade-held-fitted.txt` and
  `blade-held-cap.txt` pin `BladeSlidesOffPeople=0` as the old hold's
  controls, blade-held.txt expecting "the grip held back".

### 24.5 Harness (2026-10-26 afternoon, Linux, `--direct`)

| Run | Build | The four slashes' holds | Strikes |
|---|---|---|---|
| `blade-held.txt` 15:44 (the old hold, control) | the slide built, pinned off | the grip held back up to 59.3 units (0.85 m) from the hand, 27 and 29 frames standing still while the hand moved | 4, health 74.0 to 42.9 |
| `blade-slides-off.txt` 15:42 (slide, no turn cap) | 8ab31e07ab0130a3 | the grip with the hand (0.0 units off), 0 frames standing still; the blade up to 63 degrees off the hand's turn, each hold 135 to 140 frames - lying along him until the hand came back | 4, the same |
| `blade-slides-off.txt` 15:48 (slide, turn cap 45) | 52a058c1797c61ef | the grip with the hand (0.0 units off), 0 frames standing still, held 6 to 8 frames, then "sliced out of them past the turn cap" at 45 and 46 degrees | 4, the same |

All three PASS; `blade-held.txt` PASS again at 15:51 on the turn-cap build.
The first hold of every run (186 to 188 frames) is the slow approach resting
on the beggar while the blade is brought level, not a slash. Regressions on
the turn-cap build: `blade-wall.txt` PASS 15:53 (the floor met, let go at 31.6
units, free again) and `fist-held.txt` PASS 15:54 (held at 4.7 m/s, the punch
hard at 6.8 m/s) - both FAILED first at 15:49 and 15:50 because their scripts
opened the right grip after the draw (`right grip 0`), which since WeaponHold
(2026-10-24) drops the sword; they keep the grip closed now, as blade-held.txt
since 2026-10-25. 28 more scripts still open the right grip after a draw; not
checked here which of them need the sword.

### 24.6 Open

- **Changed 2026-11-10 (Nadi, Windows headset): the slice out is off by
  default.** In the headset the blade "jumps" after a few cm of the slide:
  the turn cap (`[Hands] BodyLetGoDegrees`, 45 since 2026-10-26) let a blade
  turned that far off the hand slice out of them, into them, drawn where the
  hand is. Measured in Nadi's Windows logs of that evening (OBVR-logs
  2026-11-10 21:40 to 22:17): of 95 holds that ended, 20 by "sliced out of
  them past the turn cap", 68 "came free", 6 "slid off them at its tip".
  Now `BodyLetGoDegrees` is 0 by default (Config and the shipped INI; the
  live INIs set to 0 as one value): the blade lies along them until it comes
  off at its tip or the hand comes back. The step's slide (ff27ce7) keeps the
  grip with the hand, so this is not the old sticky hold. Harness:
  strike-at-touch.txt and blade-slides-off.txt pin 45 to keep the slice
  covered; blade-slides-no-slice.txt runs the default and rejects any slice.
  Open: the headset - whether the blade turned along them up to 60-odd
  degrees off the hand reads well, or a larger cap (90) is wanted.

- The headset: the feel of the blade turned along someone while the hand goes
  on (the visible hand turns with the weapon), and the turn cap's 45 degrees.
- B&S's body yielding (a stumble of the part hit, `addForce`) and the edge
  sinking in: not built.
- A thrust straight at someone is held as before (the stab that sticks is
  physical-combat-spec section 9, open); so is a blade wedged between two of
  their capsules.
- ~~Open bug (Linux harness, 2026-11-09): a slash whose way crosses them in
  one frame is held for good~~ - **fixed 2026-11-10.** `strike-at-touch.txt`
  (the slide's four slashes at the frozen beggar) failed on Linux: slash 1
  touched him flat ("touch stays out: the flat first", 83 degrees off square
  on his torso) and every frame of the hold said `slide the way crosses
  them`, the grip up to 57.9 units behind the hand for 137 frames
  (20261109-220401; again on origin/main 2026-11-10, 57.9 units, 138
  frames). The cause, measured in blade_contact_test's flows: the slide
  checked one straight way from the held pose to the hand's pose turned off
  them. Both ends lie clear of their round side, the straight way between
  them cuts into it, and the deeper the longer the frame's way - on Linux the
  first refused frame was 6.4 units (the script's 0.01 s steps against 13.4
  ms frames, two steps in one frame), in the unit flows of the column 12
  units. Once refused the held pose stays, the way only grows while the hand
  goes on, so the hold never slid again. Not low fps: both Linux runs held
  13.3-13.5 ms a frame (74 fps; Detroit ran on the same PC, so not
  representative). Option A (the way from the frame before rather than
  from where it first stuck) was measured not to help: the first refused
  frame's way already starts at the frame before. Fixed (D): the grip goes
  to the hand's pose in steps of at most `kSlideStepUnits` (2.5 units, at
  most `kSlideMostSteps` 16 a frame), each turned off them from the step
  before and its own way checked - the way follows their side. 5 units a
  step was tried first: slash 1 slid, but slash 2 was held back 15.9 units
  for 5 frames after a 9.5-unit frame on his right arm (way crosses, then
  along the blade, then still in them); at 2.5 the run passes. Flows: 10,
  12, 14 and 50 units a frame slide off, the grip with the hand, never
  across; a thin post the grip's way crosses is gone round on the side the
  blade came from; a step's way across a thin one with both ends clear is
  still refused (`the way crosses them`); a thrust is held (`along the
  blade`); the line through their axis has `no way out` (TurnOffPeople).
  Harness on Linux, headless, DLL 24e2334f (2026-11-10 14:10-14:40, Detroit
  running on the same PC): PASS strike-at-touch, blade-slides-off (red on
  origin/main the same day: held back 6.4 units for 7 frames),
  strike-skills-hands, reach-open, blade-held-fitted, blade-sweep-low-fps,
  blade-skewer, blade-parry. Not measured: the cost of up to 16 turns a held
  frame; the headset.
- **Fixed 2026-11-11 (Linux harness, three scenarios red on origin/main):**
  - `strike-at-touch.txt`, 1 of 2 to 0 of 1 since 2026-11-10: a frame whose
    blade ended across the beggar with none of its points meeting them on
    the way (a frame of two script steps) took no slide and stood where it
    was - the grip 6.4 units back for that frame. Such a frame now slides as
    off a hit (`SlideOffAcross`, BladeContactLogic.h; a stopper still holds
    it, a refused slide still holds it where it was; blade_contact_test).
    2 of 2 PASS after.
  - `strike-skills-hands.txt` (script, not code): the hard blow began inside
    the beggar's column after a 20 cm jump sideways; the first frame of
    motion carried one 3 cm step (2.3 m/s, a light shove, no "taken as a
    hit") or two or three, by how the 4 ms steps fell into the 13 ms frames.
    It starts at rest outside their column now: 2 of 2 PASS (6.8 and 7.0 m/s).
  - `offhand-punch.txt` (script, not code): its one-frame jump of 60 cm ended
    past the beggar's bound centre, about 0.5 m ahead on Linux, so the
    shove trace read the hand moving away from them (-44 m/s towards) and
    no punch came. It drives the fist in 3 cm steps from outside their
    column now: 3 of 3 PASS (8.6 and 4.1 m/s by the frame alignment, one
    without the trace).
- **Open (Linux harness, 2026-11-10, red on origin/main as well, not the
  slide):** `blade-body.txt` never rests the blade on them (no "the blade
  rests on", "pressed on into", "a swing went into someone");
  `blade-sticks.txt` misses "let go - a load"; `blade-hold-both.txt` misses
  "still held - by the blade". `blade-held.txt` (the slide off) passed on
  origin/main and in 1 of 3 runs with the fix: in the two others its one hold
  (a swing met at 29-30 m/s) lasted to the script's end, so the line naming
  "the grip held back" was never written; every frame said `slide none`, the
  slide never ran. Guessed for all four: laid out on the Windows bodies and
  places, as strike-at-touch's slashes and reach-open's chest were.

## 25. Built: the weapon's and the hand's shape from their models (Nadi, 2026-10-27)

Nadi, after the Windows headset of 2026-10-26: the blade and the hands do
not lie on armour 1:1. `[Debug] MeshGapTrace` (mesh-fitted-capsules-spec
7) measured the blade's line resting exactly the contact margin (1.5
units) off every person's capsule - the margin `kBladeContactMarginUnits`
of 878b9a9 (2026-10-09), meant for walls ("about its own half-width, and
the frame the bones are pinned a frame later") and taken over by people
when they got capsules. Nadi: "dann müssen wir eig auch alle waffen nach
mesh berechnen wie wirs für rüstungen tun", then "go for 2 + 3".

Built:

- **Bug fixed 2026-11-15: a two-hander with no blade (Nadi, Windows headset: "auf einmal ging
  mein 2händer nicht mehr, keine kollisionen und konnte nicht mehr kämpfen").** Read in the
  session's log (artifacts/reports/20261115-2217-twohander/OBVR.log): the Iron Claymore taken
  from the shoulder with the fists up (the weapon state already Drawn, so the shape is read in
  the frame of the equip) read "780 vertices, its tip 1016.0 units out (the bound's ball said
  0.0), its line -171.6 21.3 off the node" (line 11694; the good read of the same sword, line
  9924: 78.6). From there to the next weapon: 13 swings charged their fatigue and none landed,
  no "strikes by motion armed" line, "Block angle: ... our blade not read"; sheathing and
  drawing it twice changed nothing, the Silver Longsword hit at its first swing. Cause, read in
  the code: `ReadWeaponShape` took every vertex through its geometry's world transform and
  back through the node's inverse; a model attached this frame has no world data yet (derived:
  its geometries at the world's origin - the cloud sat about as far from the node as the
  camera from the origin), the read was accepted (the fit had no upper bound, the bound's line
  refuses past 200 units) and kept until another weapon or node. Fixed at both places: the
  vertices are read in the node's own space through the local transforms under it
  (`game::ForEachVertexUnder`), which a model has from the moment it is attached, and
  `FitWeaponShape` refuses a length past `kBladeMostUnits` (200, the bound's rule) - a refused
  read is tried again every 30 frames. weapon_shape_test `TestRefused` (the logged shape, the
  longest length, one past it). **Harness two-hander-from-fists.txt PASS 2026-11-16 08:34
  (Windows, -Direct, 20261116-083401):** the fist "the sheathed weapon taken off for the fists",
  then the grip at the shoulder "equipping the one kept there, then drawing", and in the frame
  of the equip "780 vertices, its tip 78.6 units out (the bound's ball said 0.0)" - the bound
  still unread, the very state that gave 1016 units, and the shape right - then "strikes by
  motion armed - weapon type 1". The pose recordings of the bug's last minute lie in the
  report's folder. **The same on Linux, 2026-11-16 10:30 (headless, DLL d9c1b16a,
  two-hander-from-fists/20261116-103028): PASS.** Open: the torch's shaft and
  the shield's disc (game/ShieldShape.cpp) still read through world data; the Havok blade
  body is made twice at every draw ("the weapon's blade is 60 units now ... 91 ..."), wasteful,
  not the cause.
- `[Hands] FittedWeaponShapes` (default 1): the drawn weapon's model read
  once per weapon (game/WeaponShape.cpp, ForEachVertexUnder since 2026-11-15;
  retried every 30 frames - right after the draw nothing is under
  the node yet), fitted in the node's space (game/WeaponShapeLogic.h,
  weapon_shape_test): the line from the node to the furthest vertex along
  its y, through the section's middle; the section's edge direction, half
  width and half thickness (medians over 16 slices from a fifth of the
  way). A person is held the steel's reach toward them plus 0.1 short
  (`BladeSection`, `SectionReach`, `PersonMargin` in BladeContactLogic.h),
  kept off their surface when the shape grazes them (backed off along its
  way by 1/cos, at most x4); walls and stoppers keep the margin. Blades
  only (weapon types 0 and 1).
- `[Hands] FittedHands` (default 1): each empty hand's line and its palm's
  section from the first-person hand's vertices as drawn
  (ReadHandVerticesNow, every 15 frames), fitted the same way along the
  bones' wrist-to-knuckle line.
- Logs: "Contact: the weapon X's shape - ..." with the bound's old tip
  beside it and the reach of each slice; "Contact: the right hand's shape
  - ..."; MeshGapTrace now names the steel's gap besides the line's.

Measured (headless, mesh-gap-*.txt, 2026-10-27 10:00-10:17, all PASS):

- Iron longsword: 722 vertices, the tip 67.2 (the bound's ball said the
  same), the blade 1.59 wide and 0.18 thick either way. On the Legion
  soldier its steel rests 0.0-0.1 units off the capsule on the arms and the
  head (the margin's 1.5 before), up to 1.5 on the torso where the slide
  turned it; the steel over the mesh -1.7 to +4.0, all of it now the
  capsule's fit (-1.8 to +2.5).
- Iron dagger: 21.6 long, 1.31 wide, 0.15 thick; its steel -1.1 to +1.5
  over the soldier's arms.
- Hands: 839 vertices, 13.5 units wrist to finger ends (the bones' guess
  15.2), the palm 3.40 wide and 2.33 thick either way.

Open:

- ~~The hands' stop at people does not follow their reach~~ - found and
  fixed the same day: the sweep stopped only a way that entered a person's
  bare capsule and backed off along it afterwards, so a hand sliding round
  a torso, whose way never entered it, came within 0.2 units of a capsule
  its palm reached 3.4 into. A person's capsule is now met grown by the
  shape's reach toward them (takeCapsule in SweepBlade; the earlier
  back-off by 1/cos removed). mesh-gap-hand-soldier.txt 12:49: the hand's
  steel 0.0-0.3 off the capsule on the torso (before -3.3 to +0.2), 0.0-2.1
  on the leg; what is left is the capsules' fit (+2.9 on the torso, +1.2 to
  +7.0 on the plated thigh). Not pushed out: a shape resting on someone
  that turns broader toward them in place is held where it is, not moved
  off.
- In the same run of the longsword (mesh-gap-soldier.txt 12:52) two of
  eight lines on the arms had the blade's line 2.7 and 2.9 units inside
  the arm's capsule (none in the run before the change, 09:57, nine
  lines): not explained - the slide (SlideOffPeople) clears by
  DeepestInPeople and the shallow band holds a point only just inside
  where it is; a ContactTrace run on the arm would tell which candidate
  pose it was.
- **Heads (maces, axes, hammers)**: a head is fitted and logged but not
  used. As a second span the iron mace's head (7.2 round) went 7.6-9.9
  units into the soldier's arm - SlideOffPeople and the turn check the
  first span only, and a point starting inside a capsule is passed; the
  iron war axe's blade, 70 % of its length (slices 7.4-14.7 units round
  against a 1.3 grip), was read as no head. Both keep the old line and
  the margin.
- hand-body.txt fails at "a fast left hand went into someone" with and
  without FittedHands (10:08, 10:13) - and on every run since 2026-10-11:
  the living hold a fast hand since section 19, the scenario's expectation
  is older.

### 25.1 Built: the heads of maces and axes (2026-10-27 evening)

- The head found against the thinnest slice of the grip's half (the
  quantile took the iron war axe's blade, 70 % of its length, for the
  shaft), its own line along the axis through its section's middle and its
  own section - flat (an axe's blade) or round under flatness 1.3 (a
  mace's flanges); the second span, held its reach short of people (the
  grown capsule) and of walls (SweepBlade sectionAtWalls), kept clear of
  people by the slide with the line (ShapeParts in TurnOffPeople and
  ShareOffPeople; the slide is no longer off for a shape with a second
  span), and the span that must stop soonest holds the shape (SweepShape).
  A haft with no vertex between grip and head (the iron war axe's model)
  is read from the node on, or round with the grip's reach.
- Measured (headless, the soldier): the iron mace's head 6.5 round from
  11.6 to 31.0 along, held 0.1 off his arm capsules, its steel -0.1 to +2.7
  over his plate (mesh-gap-soldier-mace.txt 21:22 PASS); the iron war axe
  read and PASS (21:31).
- The scenarios drew the harness save's Elven Long Sword since the holster
  places (fd85e42 keeps it at the left hip): mine now take it away and draw
  at the right hip, where the weapon equipped is kept.
- **The mace at the floor (mace-wall.txt FAIL 2026-10-27; read again
  2026-10-28, harness run open).** Its drawn tip held 2 units off the floor
  and it never let go. Read from that run's log:
  - **The 2 units are right, the 6.6 expected were not.** The head's slices
    (the "reach round its axis" line: 8.5 at its flanges, 1.6 in the last
    slice) say the mace's tip is its narrow end. Pointed down (rot -80) the
    tip is its lowest steel, and the line's margin is the hold it needs.
  - **What was wrong: a round section was a ball.** `SectionReach` gave a
    round head its radius toward every direction, along its own axis too, so
    a mace met tip first was held 6.6 units short of a wall or a person. A
    section is a slice across the blade: now a round one is a disc, its
    radius times the sine to the axis, nothing along it
    (weapon_shape_test "along its axis: nothing"). The haft read round when
    it has no vertices (the iron war axe) gets its axes across the line as
    `SectionAcross`'s.
  - **Not explained:** with the ball, the head's tip point should have held
    6.6 off, and the run shows 2. The log could not say which span held it.
    `Contact: held by the line|head at its point ..., n units off what it
    met (its section reaches r toward it)` now says so at every mark, and
    the contact carries `second` (the scrape takes its point from the span
    that met it, not always the line).
  - **No let go: the scenario's.** It was written for the longsword (67
    units). The mace (31) pointed at the floor stops about 18 units under
    the grip; the hand at its lowest is 7 units over the floor, so never
    0.30 m from where the mace is held (9.5 units at "deep"). mace-wall.txt
    lets go at 0.10 m now.
- **Run 2026-10-28 06:49, the head a disc:** the mace's tip met the floor
  (point 1.00), held 2.3 units, let go at 0.10 m and was free again; the
  scenario failed only on "held by", which no mark showed (it let go before
  "deep") - a "resting" mark now holds it on the floor first.
- **mace-wall.txt PASS 2026-10-28 07:3x** with the resting mark at -1.42:
  "held by the head at its point 1.00 along, 3.8 units off what it met (its
  section reaches 3.7 toward it)". The head's section is its median over its
  length (6.5), so at the tip, where the mesh's last slice is 1.6, it keeps
  about 2 units more than the steel needs; a section per slice is the next
  step if that shows in the headset. warhammer-wall.txt and
  mesh-gap-soldier-warhammer.txt PASS (07:0x); blade-wall, blade-held,
  mesh-gap-hand-soldier, fist-held PASS after the reach fix.
- **A touch felt 13 units over the floor (fixed 2026-10-28).** The warhammer
  pointed down "met" the floor with its tip 13 units over it, held 0.0
  units, a knock played (warhammer-wall.txt 06:50). Cause: a swept point's
  ray looks the section's most reach past its way (a flat head's: 13.9 +
  4.3), and anything it met was a hit, even further off than the reach
  toward it - a contact with nothing to hold, its event and its sound.
  `SweepBlade` now takes a hit only when the surface lies within the way
  plus the reach toward it (weapon_shape_test: a flat head flat on, the wall
  in the ray but out of its reach, no contact; closer, held its reach
  short). A sword's look past its way is its margin, so nothing changes for
  it.
- **The war hammer (two-handed, from the right shoulder):**
  `warhammer-wall.txt` and `mesh-gap-soldier-warhammer.txt` (Iron Warhammer
  00019172, WeapIronWarhammer in Oblivion.esm), written 2026-10-28. Read
  from its model: 46.1 units, a head 13.9 wide and 4.3 thick (flat) from
  31.7 to 46.1 along. On the soldier (06:52) the head rests on his arms 2.0
  to 3.5 units over the mesh; the scenario failed only on its expectation
  ("mesh gap - the blade on"; the line says "the head on").
- [Hands] FitLengthSplitRatio (default 1.25): at 1.1 the beggar got 28
  capsules instead of 20 and the blade went up to 14.5 units into his mesh,
  the hand up to 10.2 into the soldier's (mesh-gap-*-r11, 21:12-21:17) -
  1.25 kept.
- Every skin read asks VirtualQuery once a memory region before it reads a
  bone or its name (ReadableRegions): the bone on a page given back, left
  open by d457248, is closed.

## 26. Fixed (A + C, 2026-11-09): at a low frame rate the blade's strike missed people (Nadi, Windows, 2026-11-08)

Reported after a Windows headset run (OBVR.log 21:51, DLL 7d8b9397): with the
frame rate low, swinging the sword at people no longer lands hits.

**Measured (that log).**
- SteamVR ran the game at half rate (interleaved reprojection, 45 fps) in 149
  episodes, 21,820 frames in all; some frames stepped physics 0.0333 s (30 fps).
- The tip's travel per frame while swinging, from the `Contact: trace` lines'
  "the tip A -> B": at full rate 60 frames, 10.6 units on average, 7 % over 28
  units; at half rate 486 frames, 42.7 units on average, 58 % over 17 units
  and 35 % over 28 units. 28 units is a torso capsule's width plus the touch
  margin (2 x 10 + 2 x 4), 17 a neck's or an upper arm's (2 x 4.5 + 2 x 4).
  The two samples are different swings and the full-rate one is small.
- 26 swings logged a strike, 25 of them at half rate, so half rate alone does
  not stop every hit. 18 logged "struck nothing"; two of those at half rate
  came within the bound's reach and still touched no capsule (swing 50:
  nearest 39 units, 55 needed; swing 95: 30 units, 76 needed).
- The strike lines are spent early: "Hands: struck" keeps 30 lines, "struck
  nothing" 20, "the blade met" 20. After about line 15,200 of 37,010 no swing
  can be told hit or missed - the late low-frame-rate part of the run says
  nothing about strikes.

**Read (code).**
- The strike tests only this frame's drawn blade: `MeleeHits.cpp`
  `CapsulesTouched(..., touch.base, touch.tip, touchMargin)` and the bound's
  `BladeStrikes(blade, ...)` take one segment, not the way it came. The
  contact step sweeps the blade from last frame's drawn pose (`SweepBlade`,
  five points) and holds it at a person; only a held blade is left at the
  surface for the strike (`CameraHook.cpp` writes the held pose back to
  `weaponHandOffsetUnits`).
- Swing speed and length use the real frame time (`FrameClock`, capped at
  0.25 s), so the swing detector is not the frame-rate dependency.

**Derived cause (not proven).** When the contact step does not hold the blade
(it slides off, slices out past the turn cap, or comes free - Hands.
BladeSlidesOffPeople - or the sweep misses between its five points), the
strike sees only where the blade ended. At 45 fps a third of the swinging
frames jump farther than a torso is wide, so the blade is in front of the body
one frame and behind it the next and nothing is struck. At 90 fps that is 7 %.

**Settle it, cheapest first.** A per-swing summary line with no budget (the
largest tip step of the swing, whether the sweep met a living capsule, whether
a strike landed), then one headset or harness run at a capped frame rate
(guessed: a DXVK `d3d9.maxFrameRate` cap would do it on Linux).

**Fix options.**
- A: test the swept blade - the segment from last frame's drawn pose to this
  one's, in steps no longer than a few units, or a segment-swept quad against
  each capsule - in `CapsulesTouched` and `BladeStrikes`. Small: pure logic in
  `BladeContactLogic.h` with unit flows, one remembered span per hand in
  `MeleeHits`, a harness swing that crosses a body inside one frame.
- B: strike whom the contact step's sweep met this frame, held or not. Small,
  but the sweep only knows capsules it collected and its five points.
- C: the per-swing log only. Cheap, settles the cause, fixes nothing.
- Recommended: C and A together.

**Built (A + C, 2026-11-09).**
- A, `game/BladeSweepLogic.h` (pure, `tests/BladeSweepTest.cpp`) and
  `game/MeleeSweep.cpp`: the hit by touch also tests the blade at poses between
  last frame's and this frame's (each end on a straight line, the chord of the
  arc), in steps of at most 6 units, at most 32 a frame. Swept only from the
  frame just before (a frame stamp the swings' step counts up), in the same
  world (no sweep across a load), and not when the tip jumped over 300 units
  (carried, not swung). The blade is remembered every frame the hand could
  strike, swinging or not: a swing is only seen once it is long enough, and
  the first harness run (11:00) showed its first frame is often the one that
  crossed the body. The hit's rules - speed, power, the ledger, refusals - are
  unchanged; the killing blow's part is read where the blade touched. Only the
  hit by touch (the capsules) sweeps; the bound's ball (no capsule list) and
  the arrow's stab still test one segment.
- C, every swing, no budget, once the next swing of that hand starts:
  `Hands: swing N (weapon hand) - F frames, S swept from the frame before, the
  tip's largest step J units, R fps (longest frame L ms); bodies touched at a
  frame A, only between two frames B, struck K`, and for one that struck
  nothing the old "struck nothing" detail (now per hand, no budget). A touch
  found by the sweep says "between two frames (swept)".
- Harness `blade-sweep-low-fps.txt` (a frozen beggar, the hand jumping 0.9 m
  across him in one frame, the swing's own stop and slide off): before (DLL
  7d8b9397, run 20261109-105845) the slash struck nothing - "swing 8 struck
  nothing ... the nearest 26 units from the blade, 61 needed"; after (run
  20261109-110414) both slashes struck, "the tip's largest step 59 units ...
  only between two frames 1, struck 1" and 63 units the second. Measured.
- Not proven: the headset at a real low rate. The next Windows run's summary
  lines say per swing whether its touches came between frames.
