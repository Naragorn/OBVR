# Dismemberment: the killing blow cuts (design 2026-10-25; the corpse cut built 2026-10-30)

The tester (2026-10-25): "decapitations und andere limbs wie ist das möglich
für obvr in 2026, durch mods oder durch eigene changes?" - and, after the
options: "B erstmal nur spec". B is the rule of section 1: health decides
whether someone dies, the blade only decides how.

Markers as in the other specs: **Read** (seen in the code, a file or a
source), **Derived** (concluded from what was read), **Unverified** (still
to be shown), **Proposed** (a design).

The engine background, the measured skins and how other engines do it are
in `../OBNG/knowledge/dismemberment.md`; this spec is what OBVR would build.

## Built 2026-10-30 (Nadi: "go"): the rule and the cut on corpses

- **The rule** (`game/DismemberLogic.h`, dismember_test): `WeaponHasEdge`
  (a blade type, or "axe" in a blunt weapon's model path), `NeckTouched`
  (the blade now and the paths of nine points along it from the frame
  before, against Spine2 to the head, `neckRadiusUnits` 6), `DecideCut`
  (off, already cut, alive - the living keep their parts unless
  `DismemberCutKills`, never the essential - no edge, not the neck, too
  slow; else cut). `[Hands] Dismemberment=0` (off until the headset),
  `DismemberMinSpeed=2.5` m/s of the tip, `DismemberCutKills=0`.
- **The cut** (`game/Dismember.cpp`, section 6's reading): the head's joints
  to Spine2 taken out of the world (bhkConstraint vt+0x60) and out of its
  list (0x0067A850) inside the Havok lock, one reference kept; the skins'
  bone pointers redirected - body-side shapes' head bone to an OBVR node at
  the cut following Neck1 (scale 0.001), head-side shapes' other bones to
  one at the head; a shape is head-side when its bound's middle is nearer
  the head than Spine2 (the head mesh is not under the head node - the first
  run classed it by the tree and swapped nothing on the head side); the
  head's body woken and sent off (`ThrowBodyOfNode`) - a corpse's bodies
  sleep, the first run's head stayed at the cut, 0.0 units off.
- **In the game:** each frame with a blade drawn, the necks within 160
  units of the tip (`CollectNecks`, the loaded actors, dead or alive) are
  tested; a cut pulses the weapon hand. A cut actor whose 3D changes is
  forgotten (the co-save redo of section 3 is not built).
- **Harness** `dismember-corpse.txt` PASS 2026-10-30 15:01 (20261030-150109),
  [Debug] TestCut at the mark "cut" (no blade): "1 neck joint(s) released,
  4 skinned shape(s) redirected (1 body-side bone pointers to the neck, 20
  head-side to the head: Plane.004(head), Cuirass.003(body), Plane.00(head),
  FaceGenFace(head)), the head woken and sent off"; at the marks after, the
  head 32.0 units from the cut and resting. **Seen 15:27** (20261030-152704,
  the bandit placed 200 units ahead, the scenario's `MonitorMenusOnly=0` -
  the live INI's 1 had made every world picture black): before the cut the
  corpse lies with its head on; after it the head with its hair rolls
  58.5 units away, the body's collar closed, no stretched neck (accepted by
  Nadi from the pictures: "zeig mir die bilder vom harness reicht mir als
  test").
- **The killing blow** (built later the same day, Nadi: "passt. weiter"):
  the engine's hit kills inside the call (74 -> -401 health) and flings the
  body before the blade's sweep reaches the neck, and the capsules do not
  tell the neck well (a slash at neck height met the right arm first, a
  thrust at it the torso's top), so: `StrikeByMotion` records each blow that
  killed (`StrikeKilled`, the touched part by `NearestTouchedPart`), and the
  next frame cuts it when the part is the neck (`PartTakesHead`) or the
  blade's sweep - the frame before to now, and on its way for
  `kKillingSweepSeconds` 0.08 s more - passes through the neck as it stood
  the frame before (`KillingSweepMeetsNeck`), with an edge and fast enough
  as before. A living neck the blade went through also waits
  `kKillingBlowSeconds` 0.4 s for a death that comes later
  (`ArmsKillingBlow`, `StepPendingCut`). **Deviation from section 1:** the
  "sweep on" is a prediction - the blade had not yet reached the neck when
  the blow killed; without it a side slash at neck height would almost never
  cut.
- **Head-side by bones**, not by the bound (2026-10-30): a standing beggar's
  shirt had its bound's middle a hair nearer the head than Spine2; a shape
  is the head's when a third or more of its bones are the head, under it,
  Neck or Neck1 (`ShapeIsHeadSide`; measured FaceGenFace 2/5, shirts 2/10
  and 2/19, the bandit's cuirass 2/16 and its Plane.* 2/10, 2/8). The bound
  stays the fallback when the bones are not read. The head's push is capped
  at 350 units/s (`CutPush`).
- **Harness** `dismember-killing-blow.txt` PASS 2026-10-30 17:51
  (20261030-175107): a frozen beggar, blade and strength 100, a thrust at
  the neck: "the killing strike on ...'s torso at 20.6 m/s (an edge, its
  sweep on through the neck) - the killing blow cut", FaceGenFace head-side,
  the shirts and feet body-side. The pictures do not show it (the body is
  flung out of view). `dismember-corpse.txt` again PASS 17:52 with the bone
  rule, its pictures as at 15:27 (the collar closed, the head rolled off).
- **Telling Walkers** (section 2.5; the format agreed with the Walkers
  session 2026-10-30): `'WGDM'` one word, 1 when `Dismemberment` is on -
  said at the world frames until Walkers takes it (three frames at most per
  setting) and again when the setting changes; `'WGHD'` {form id, kind}, kind
  1 a cut, at every cut (`CutHead`); kind 2 (a crushed head) is defined, not
  sent. Pure parts in `DismemberLogic.h` (dismember_test), the sending in
  `game/WalkersLink.cpp`. Harness: both dismember scenarios PASS 18:47/18:49
  with "'WGDM' 1 taken" and "'WGHD' FF000F81 1 taken". Walkers' side (its
  spec 4.17) built there the same evening (544d840, fix e25888a): the
  end-to-end runs dismember-walker (a beheaded bandit does not rise) and
  dismember-walker-real (a beheaded walker does not get up again) PASS
  19:18 and 19:19.
- **'WGPS', the power strike told** (Nadi: "Go", 2026-10-30 evening): xOBSE's
  `IsPowerAttacking` looks for a running AttackPower sequence and OBVR's
  strike plays none (it sets the attack group's byte for the hit's call
  only), so Walkers could never see a power kill in VR. Now `ApplyStrike`
  sends `'WGPS'` {form id} right before the engine's hit on every power
  strike (the weapon's, the fist's, the running kick's);
  Walkers keeps it to the next frame tick and ends a walker that dies in
  it. `TellsPowerStrike` (dismember_test). Harness
  `walkers-power-kill.txt` written, not run yet (SteamVR down, 20:12).
- **Not built:** blood, wound caps, save and load, hands. The blade's
  sweep through a real corpse's neck is not run in the harness (aiming a
  hand-script blade at a ragdoll's neck); its geometry is dismember_test's.

## Built 2026-10-31: on by default, blood, the crushed head

Nadi, 2026-10-31: "1 hat geklappt ingame ... 3. ja das fehlt 5. go".

- **On by default** (`Dismemberment=1`): tried in the game by Nadi.
- **Blood** (`game/Blood.h`, `[Hands] DismemberBlood=1`; the engine's own,
  read in `../OBNG/knowledge/blood-on-hits.md`): at the cut the actor's blood
  spray (`Effects\BloodSpray.nif` for every NPC, the creature's own or none)
  as a BSTempEffectParticle (0x005713F0) under the cell's effect node, handed
  to the temp-effect manager (0x00B3BD00, 0x00678D30) - three spurts 0.35 s
  apart from the body's neck outward (`BloodPulseDue`, `SprayDirection`),
  the first with one from the head the other way and the actor's decal
  (`Effects\blooddecal.dds`) laid down from the neck (cell 0x004D3B10, the
  engine's own decal gates). Every function checked by its first bytes.
  Harness dismember-corpse PASS 2026-10-31 19:39 (20261031-193950): the four
  sprays and the decal logged, the eye pictures show the spray and the stain
  at the neck.
- **The crushed head** (`TellsHeadCrushed`): a killing blow without an edge on
  the head's capsule tells Walkers 'WGHD' kind 2 - nothing cut, the walker
  ends as by a cut. Unit-tested; not run in the harness yet.
- Corrected: Walkers' 'WGHD' for the cut was built and passed end to end on
  2026-10-30 (dismember-walker, dismember-walker-real).
- **Save and load** (section 3; Nadi: "2 keine ahnung" - checked: the head
  came back): the cut actors' form ids are kept (`CutMemory`, the newest 64,
  `RememberCut`) and written to OBVR's co-save (record `OBCH`, version 1,
  beside the quick-key pages and the holster places; read back through
  xOBSE's ResolveRefID, `CutsOfRecord`). When such an actor's 3D is there and
  not cut, it is cut again once the 3D has stood a second (`RedoDue`, the
  ragdoll built), with no push, no blood and no message. A cut whose skins
  the engine rebuilt is noticed by one bone pointer OBVR wrote no longer
  holding its value (a load may reuse the root's address) and forgotten
  first. Harness dismember-save-load PASS 2026-10-31 19:51
  (20261031-195120): cut, saved, `coc AnvilBenirusManor`, the save loaded -
  "3D changed - its cut forgotten", "1 head(s) cut read from the co-save",
  "cut again after its 3D came back - off again"; the picture after shows the
  body and the head apart. A load in the same cell kept the 3D and the cut
  as they were (19:47).
- **A real blade through a corpse** (item 6): harness dismember-blade-corpse
  PASS 2026-10-31 20:00 - a low sideways sweep at 3.4 m/s through a lying
  beggar's neck cut it, with no TestCut.
- **Wound caps** (item 4, `[Hands] DismemberCaps=1`): vanilla's zombie neck
  plug (`meshes\creatures\zombie\neckplug.nif`, flesh and bone, skinned to one
  bone "Bip01 Head") loaded by the engine's model loader (0x00439EB0),
  cloned (0x00700900), its bone pointed at a node of OBVR's - on the stump a
  node at the cut with the head's turn in the neck's frame (`capSide`), under
  the head the head itself - hung under the actor's root (vt+0x84) and
  updated (0x00707610, 0x00707370); `../OBNG/knowledge/skinned-part-attach.md`.
  A cut forgotten while its root still stands has its caps culled. Harness
  dismember-corpse PASS 2026-10-31 20:16 (20261031-201627): "the stump capped
  (2 shape(s)), the head capped (2 shape(s))"; the eye picture shows the
  stump closed with flesh and bone, the blood under it.
- **The crushed head in the harness** (dismember-head-crushed.txt, an iron
  mace thrust at the head): not passed yet - the beggar's health ran down
  over five or six strikes, the killing one met the torso at the first height
  (20:06), and at the head's height the strikes counted stopped short of the
  kill (20:09-20:13). Unit-tested only.
- **Hands** (item 7, "wenn rest steht dann go"): `CutPartOff(actor, CutPart)`
  cuts a hand at its wrist the way the head is cut - the hand's joint to the
  forearm released, the body's shapes give up the hand and its fingers
  (collapsed at the wrist), the hand's shape keeps its own and the cut arm's
  forearm goes to the hand. NPCs' hands are one shape holding both hands'
  bones (`handRM`, 16 of 36 the cut hand's), so on a hand cut only the bones
  that hold the cut hand and not the other go to the part
  (`SwapBoneOnPartSide`; the first run collapsed the right hand too, 20:21).
  The rule is the head's (`DecideCut`: dead, an edge, fast enough) on the
  wrist - the forearm's last 30 % to a tenth past the hand
  (`WristSegment`, radius 4 units). Blood as at the neck; no cap (no vanilla
  wrist plug), no message to Walkers. Kept in the co-save with its part
  (record `OBCH` version 2; version 1 read as heads). Harness dismember-hand
  PASS 2026-10-31 20:24 (20261031-202452, [Debug] TestCut at "cut_hand"):
  "left hand cut - 1 wrist joint(s) released ... Foot:upperMusc.002(body,
  1/14), Foot:handRM(head, 16/36)", the hand 7 units off the wrist, blood;
  dismember-corpse and dismember-save-load PASS again after (20:26, 20:27).
- **Wrist caps** (Nadi, 2026-10-31: "go 5"): no vanilla wrist plug, so the
  zombie's neck plug serves, scaled to a wrist (`kWristCapScale` 0.45,
  `CapScaleFor`) on nodes of OBVR's: the stump's at the hand's place and turn
  in the forearm's frame, the hand's following the hand (`partCapSide`) - the
  biped's bones all point along their own x, so it sits on the wrist as on
  the neck (derived). Harness dismember-hand PASS 2026-10-31 20:51
  (20261031-205124): "the stump capped (2 shape(s)), the left hand capped (2
  shape(s))"; the eye picture, the body 90 units ahead, does not show the
  caps clearly enough to say they sit right - for the headset.
  A blade through a corpse's wrist: dismember-blade-corpse 2026-10-31 20:35
  (20261031-203510) cut the left hand too - on the scripted hand's jump back
  between two sweeps (100 m/s), not on a sweep of its own.

## Built 2026-11-05: the limbs (Nadi: "go 4")

- **The parts** (`game/DismemberLogic.h`, dismember_test `TestLimbs`): the
  forearm at the elbow, the whole arm at the shoulder, the lower leg at the
  knee, each side (`CutPart` 3 to 8; the head and hands keep 0 to 2). One
  table, `BonesOfCut`, gives each cut its bones: the part's own, the
  ragdoll body its joint holds it to, the stump's bone and the other side's
  match. The joints were read from the vanilla skeleton.nif's constraints
  (pyffi): UpperArm-Spine2, Forearm-UpperArm, Hand-Forearm, Calf-Thigh,
  Head-Spine2 - so the arm's joint is released against Spine2 and its stump
  collapses on the collarbone. `CutPartOff` takes the table instead of the
  head/hand branches.
- **One cut per limb** (`CutPartsClash`): a hand, its forearm and its arm
  are one chain; once one is off, the others are refused ("a part of that
  limb is cut already").
- **The blade** (`camera/hands/Dismember.cpp`): the hands' rule on each
  joint's stretch (`JointSegment`: the elbow from 15 % up the upper arm to
  20 % down the forearm, ending before the wrist's stretch; the shoulder the
  upper arm's top 30 %; the knee around the calf's top), within
  `LimbRadiusUnits` (elbow 4.5, shoulder 6, knee 5.5 - estimated, not
  measured). A killing strike on an arm's or a leg's capsule cuts the limb
  whose joint the blade's sweep on passes through as it stood the frame
  before (the neck's rule). The living keep their limbs, as their heads
  (`DecideCut`). The cut trains the hand's bonus (`DismemberBonus::HandOff`).
- **Caps**: the zombie's neck plug at `kElbowCapScale` 0.55,
  `kShoulderCapScale` 0.8, `kKneeCapScale` 0.7 (estimated from the body's
  girth; for the pictures and the headset).
- **Co-save**: 'OBCH' version 3, the layout of version 2 with the limbs'
  part values. Version 2 and 1 records are read as before; a part a version
  does not know is skipped, never read as a head. A DLL of version 2
  refuses a version 3 record whole.
- **Harness** `dismember-limbs.txt` PASS 2026-11-05 14:54
  (20261105-145432), [Debug] TestCut at "cut_forearm", "cut_arm", "cut_leg"
  on one dead bandit: "left forearm cut - 1 elbow joint(s) released ...
  Cuirass(body, 3/18)", "right arm cut - 1 shoulder joint(s) released ...
  Cuirass(body, 5/18)", "left lower leg cut - 1 knee joint(s) released ...
  Foot:upperMusc.003 1(head, 2/6), Pants.001(body, 1/8), Foot(head, 3/8)",
  the stumps and parts capped, blood; the left hand after was refused. At
  the end each part lay 8 to 11 units from its cut. The eye pictures do not
  show the limbs clearly: a light wedge covers most of the left eye at that
  pitch - not the player's hair (the head cull was on in the run, and the
  wedge is the same with it off, the OBVR session's runs); derived by that
  session, not verified: the holstered Elven Longsword's blade at the left
  hip seen from above. Cheapest check: the same run with Holsters=0. The blade's sweep through a
  corpse's elbow, shoulder or knee and the killing strike's limb are not run
  in the harness (unit-tested geometry only).
- **Open**: the headset (do the parts and caps look right), a limb cut on
  a creature (human skeletons only), the thigh at the hip (not asked for).
- **Explained, not a bug**: "3D changed - its cut forgotten" after the
  script ended was the actor's 3D gone at the game's shutdown (root ->
  00000000); the line now names the part and why.

### 2026-11-05 evening: the hand stretched to the horizon, harder cuts, the cut's sound

- **Bug (Nadi, Windows headset run 19:07): a hand cut off stretched to the horizon.** Derived from
  the code and the log, then measured: the hand's mesh weighs the wrist on `Bip01 L ForearmTwist`
  as well, a child of the forearm beside the hand. The part's side moved only the bones that hold
  the hand (`SwapBoneOnPartSide`), so the twist bone stayed on the body and drew the wrist after
  the flying hand; the forearm cut had the same hole at `Bip01 L UpperArmTwist`. Fixed: the bones
  under the stump's own bone that are not the part's go to the part too. The cut's log line now
  names them ("to the part: Bip01 L Forearm, Bip01 L ForearmTwist, Bip01 L UpperArm").
  Harness dismember-hand-far (the right arm first, then the left hand thrown 375 units) PASS;
  the right eye shows no strip from the wrist. Open: the headset on Windows (another mod list).
- **The light wedge in the Linux eye pictures is not dismemberment's.** Measured 2026-11-05: it is
  the harness player's own upper body, stretched to infinity from the first mark on - with the
  single pass off, with OBNG's route off (shadow-run, obng-measure-original.ini), with beta 8's
  OBVR.dll, with a shirt (MiddleShirt07) or an iron cuirass on (both stretch with it). Read: the
  Linux `femaleupperbody.nif` (2014, a BBB body) is weighted to `Bip01 R Op1` / `Bip01 L Op1`,
  which the Linux `skeleton.nif` (Ragdolls, 2026-10-23) does not have; OBVR's soft push logs "0 of
  2 BBB breast bones on this skeleton". Derived, not verified: vertices on a bone the skeleton
  lacks are this stretch. The run of 2026-11-03 without it was on Windows. A fix is the mod
  setup's (a BBB ragdoll skeleton, or a body without the Op1 bones), Nadi's call.
- **Harder cuts (Nadi: "cuts dürfen nicht so einfach sein").** The neck 5 m/s
  (`DismemberMinSpeed`, was 2.5), a hand, an arm or a leg 6 m/s (`DismemberLimbMinSpeed`), a
  two-handed blade 0.8 of either (`DismemberTwoHandedShare`); `CutSpeedNeeded`, every flow in
  dismember_test. Felt only in the headset.
- **The cut's sound.** WPNHitBladeFlesh (0x0018B9F1) and PHYDamageBone (0x00025417), read from
  Oblivion.esm's SOUN records, at the part on the actor; none for a cut done again after a load.
  `[Hands] DismemberSound`. Harness: "the cut's sound ... 2 of 2 played".
- **Open bug: dismember-blade-corpse fails since the limbs (993c3e6).** Its low sweep meets the
  lying beggar's knee before the neck: the lower leg comes off, the neck is never touched. The
  scenario is pinned at its own speed (2.5 m/s); its sweep wants to aim at the neck again.

## Verdict

**Proposed: a head (later a hand) comes off when a blade's hit that kills
lands on it fast enough, or when a blade cuts a corpse there. The living
never lose a part.** Size: M-L. Nothing is built; three engine unknowns
(section 6) gate the build, and the cheapest steps to clear them come
first (section 8).

- Oblivion's balance stays: health, armour and level still decide how long
  a fight lasts. A fast neck hit in VR is easy; a cut that kills by itself
  would end every fight at the first good swing (rule A, section 1).
- The cut is computed, not authored: it works on every body, armour and
  clothing a mod brings, without new meshes per item.
- No mod needed. Deadly Reflex, the only Oblivion mod that cuts, does not
  fit OBVR (section 7).

## 1. The rule (Proposed)

A cut happens when all of these hold:

1. **The hit kills.** The actor dies (`IsDead`, TESObjectREFR index 0x66,
   GameAddresses.h) within a few frames of a blade contact OBVR recorded on
   it. The contact is kept per actor: the part, the blade's speed at the
   contact, its direction, the frame. A hit that leaves health above zero
   cuts nothing, wherever it lands.
2. **On a part that can be cut.** The contact's `BodyPart`
   (BladeContactLogic.h) is `Neck` or `Head` - the head comes off. Later:
   `LeftArm` / `RightArm` at the wrist end of the forearm capsule - the hand
   comes off. Nothing else at first.
3. **With an edge.** Blades (`WeaponTypeCode` BladeOneHand, BladeTwoHand)
   and axes. Axes are Blunt weapons in Oblivion's data (Deadly Reflex had to
   test the name for "axe" - Read in its readme); how OBVR tells an axe from
   a mace is open (section 6). Daggers: open (Deadly Reflex made a dagger's
   decapitation a throat cut).
4. **Fast enough.** The blade's speed at the contact above a threshold, the
   counterpart of Blade & Sorcery's `dismembermentMinVelocity`
   (weapon-collision-spec 17.1). The value is to be tuned in the headset.
5. **Not refused.** Essential actors do not die, so they are never cut.
   Creatures wait (section 5).

**Corpses:** a blade contact on a dead actor's neck that meets rules 2-4
cuts as well. The ragdoll is already on, there is no timing with the death,
and it is the first harness case (section 8).

**Rule A, later and only as a setting** (`CutKills`, default 0): a cut that
kills by itself, whatever the health, as in Blade & Sorcery. The same code
with rule 1 dropped.

**Why the living keep their parts (Derived; B&S does the same):** on a
living actor the skeleton is driven by animation, not by the ragdoll - the
ragdoll comes on with the death (the Walkers' corpse-to-zombie work,
`../OBNG/knowledge/corpse-becomes-zombie.md`). A severed hand would need its
own bones and body, and the actor its weapon, its casting, its AI and its
animations without the hand. Blade & Sorcery's base game kills on every cut
limb; surviving one is a mod there.

## 2. The cut (Proposed)

### 2.1 What the skins are (Read, pyffi 2026-10-25, tools/nif-skin-bones.py)

- `headhuman.nif`: 1275 vertices; 1205 on `Bip01 Head`, 70 on `Bip01
  Neck1`, about 180 shared with Neck1, both Clavicles and Spine2 - the neck
  is part of the head mesh.
- `upperbody.nif` `UpperBody`: the neck ring is weighted to Neck1 and Head
  (82 vertices Head + Neck1 + a Clavicle + Spine2).
- `hand.nif`: both hands in one shape, each side on its hand and finger
  bones only; `upperbody.nif` `Arms`: both arms in one shape.
- `mouthhuman.nif`: not skinned - the mouth, and with it Derived the eyes
  and teeth, ride the head node.

So hiding a shape is not a cut, and freeing the head alone would stretch
the neck between the body and the head (the artefact Blade & Sorcery
players report, OBNG file).

### 2.2 The cut by bone pointers (Proposed; the technique is built)

OBVR already reshapes skins without touching their vertices or triangles:
the arm stump (game/ArmStump.h) swaps bone pointers in a shape's own
`NiSkinInstance` (+0x14, one pointer per NiSkinData bone) for OBVR's own
nodes with almost no scale, so every vertex hanging from those bones
collapses into one point and the skin tapers into it. The GPU skins from
those pointers each frame; nothing is re-uploaded. A cut is the same
operation on two sides:

- **The body side.** In every skinned shape still on the body (the
  UpperBody, a cuirass, a collar, a hood's lower part), the bones beyond the
  cut (`Bip01 Head`) point to a node at the cut that follows the body's side
  (`Bip01 Neck1`) with almost no scale: the neck ring's Head-weighted
  vertices close in on the cut.
- **The head side.** In the head's shapes (head, hair, helmet, beard), the
  bones before the cut (Neck1, the Clavicles, Spine2) point to a node at
  the cut that follows `Bip01 Head`: the head mesh's own neck tapers under
  the head and goes with it.
- **Shared vertices** (Head + Neck1 and the rest) move by their weights
  between the two, the same blend the arm stump's spine node handles.
- **Rigid children of the head node** (the mouth, the eyes, the teeth;
  maybe hair and helmets - Unverified) go with `Bip01 Head` by themselves
  if the head bone itself leaves (2.3, way 1).
- **Caps:** the taper closes the surface into a point. A wound cap (a disc
  with a flesh texture, sized from the bone's capsule radius - the fitted
  radius of mesh-fitted-capsules-spec, or today's guess) over each side is
  optional and its own asset.

Every swap is kept as the skin-swap records are (SwapRecordHolds, ebd89f3:
the record is used only while the skin still holds the bones it was made
from), so a load or an equip change cannot write into a skin that changed
under it.

### 2.3 The free part (Proposed; the engine call is Unverified)

1. **Way 1, the direct one:** release the ragdoll's neck constraint (the
   `bhkRagdollConstraint` between the head's and the neck's rigid bodies)
   from the Havok world. The head's body falls and rolls as its own; `Bip01
   Head` follows it, and so does everything under it. The call is not found
   yet (section 6).
2. **Way 2, if way 1 is closed:** an OBVR node takes `Bip01 Head`'s place in
   the head's shapes, the rigid children are moved under it, and OBVR moves
   it - a body of its own through the engine's Havok (GrabPhysics' calls), or
   a plain fall with a ground ray. More code and a worse roll; named here so
   it is not mistaken for the fix if way 1 is found.

### 2.4 Blood (Proposed, Unverified)

A spray from the neck at the cut and a decal under it. Whether the engine's
own blood (its impact data, `bDecalsOnSkinnedGeometry`) can be started at a
point and a heading from OBVR is open; an own particle mesh is the
fallback.

### 2.5 Telling other plugins (Proposed)

OblivionWalkers ends a walker only when its head is off (its spec 4.17,
`DieOnlyBeheaded`, default on), so OBVR tells other plugins through OBSE's
plugin messaging: at its start and after an INI reload whether it cuts
(`Dismemberment`), and each cut (the actor's reference and the part). A
second kind (Nadi, 2026-10-25): a killing blow to the head with a blunt
weapon ("head crushed", nothing cut, the contact's `BodyPart` Head), which
ends a walker as a cut does. Without OBVR's cut, Walkers ends a walker on a
power attack's kill instead; whether OBVR's power strike by a fast swing
counts there is for the Walkers harness. Cheap; no reply is awaited.

## 3. Save and load (Proposed)

The engine rebuilds the 3D and the ragdoll on a load, and the head would be
back on. OBVR keeps the cut actors in its co-save (the reference, the parts
cut) and redoes the cut once the actor's 3D is there again, the pointers
found anew by name (the fingerprint rule above). Where the free head lay is
not kept at first: it is laid at the neck and falls again.

## 4. Settings (Proposed)

- `[Combat] Dismemberment=0` until it passes the headset, then 1.
- `[Combat] DismemberMinSpeed` - rule 4's threshold.
- `[Combat] CutKills=0` - rule A.
- `Debug.CutTrace` (off): one line per cut (actor, part, speed, the shapes
  swapped, the way of 2.3) and per refusal (which rule).

## 5. Later

- **Open bug (Nadi, 2026-11-03, Windows headset):** the head comes off well
  ("decaps: auch gut"), but the wound caps do not sit quite right - "die
  kappen sitzen nicht ganz richtig aber das fixen wir später". Which cap
  (the stump's, the head's or both) and in which way (offset, turned, too
  big or small) was not said and is not measured. Since a51eaf9 the head's
  cap is turned to face out of the head; its place is still the neck
  plug's own. First step when picked up: eye dumps of a cut corpse from
  the side (dismember-corpse.txt) and Nadi's word on which cap is off.
- **Open bug (harness 2026-11-05 09:55, Linux, DLL f8d79e51):** a light
  killing slash on the beggar crashed the game in the skins' swap -
  "access violation reading 3F80001C at OBVR.dll+103899", `SwapSkins` +0x229
  (ecx 3F800000, a float 1.0 read as a pointer), right after "Dismember: the
  engine's joint and list functions as read"
  (artifacts/hand-script/stagger-sides/20261105-095542, the first
  stagger-sides.txt run; the beggar unarmed, 74 health, the fourth slash
  killed). Not reproduced, cause not looked at; the run had [Hands]
  StaggerSides' mirrors on the beggar's animation list, which touch no skin.
  First step: rerun strike-at-touch.txt to the kill.
- **Open bug (Nadi, 2026-11-07 23:18, Windows, DLL bc71568): a load after
  a beheading crashes the game.**
  - *What happened (read, OBVR.log and CrashLogger.log):*
    - Nadi beheaded a walker, `490B6108` ("Dismember: 490B6108's head
      cut", caps, blood).
    - Then they loaded a save from the Message menu ("Refs: a load runs ...
      (world 131)").
    - In the load's first frames OBVR crashed: "access violation reading
      490B6144 at OBVR.dll+F92EA". The map resolves that to `StepCuts`
      +0x7A, called from `StepDismember` <- `UpdateHandMode` <-
      `OnPresent`.
  - *The instruction (read, dumpbin):* `mov edi,[ecx+3Ch]` with ecx =
    `c.actor` = 490B6108. That is the cut's own reference read at
    `kRefNiNodeOffset` (0x3C) for its 3D root. `LooksLikeObject` let it
    through: it checks only the range and the alignment, not whether the
    memory is still there.
  - *Cause (derived):*
    - `g_cuts` keeps raw actor pointers across a load. The load freed
      the walker, a reference created at runtime, and its page was no
      longer readable.
    - `StepCuts` is meant to notice a changed 3D (root, skins) and forget
      the cut, but it has to read the dead actor to find that out.
    - `CutStands` (from `RedoCuts`) and `LogCuts` read `c.actor` the same
      way.
    - Earlier loads with cuts did not crash, probably because the old
      actor's memory was still mapped. Guessed, not measured.
  - *Fix (proposed, small):* the cut stores `CurrentWorld()` (NearbyItems,
    the world count each load advances) when it is made. `StepCuts` drops
    every cut from an older world without reading it.
    - No `CullCaps` either: the caps hung in the old 3D, which the load
      took with it.
    - The co-save memory (`g_memory`, by form id) and `RedoCuts` redo the
      cut once the actor's 3D is back, as before.
    - A readability check (`RefBytesReadable` on `c.actor`) would only be
      a workaround. A freed page that is used again reads as some other
      object: in this crash eax already held a Better Cities creature 64
      KB below.
  - *Tests:* a unit flow (cut from world N, world N+1: dropped, never
    read) and a harness scenario that cuts, saves, loads and cuts again
    (dismember-corpse.txt plus a load step). Not built yet.
  - *Files:* artifacts/crash/20261107-231839 (OBVR.log, CrashLogger.log;
    not in Git).
  - *Built (2026-11-08), deviating from the proposal:* dropping every cut
    of an older world would have broken the case this spec measured on
    2026-10-31 19:47: a load in the same cell kept the actor, its 3D and
    the cut, and the skins still point at the cut's own nodes. Zeroing that
    slot would leave them pointing at emptied nodes. So after a load each
    cut asks the engine's form table for its form id (`CutWorldFor`,
    `RecheckCutsAfterLoad`):
    - the same pointer comes back: the cut is taken into the new world and
      read from the next frame, where the root and skin checks decide as
      before;
    - another pointer or none: dropped unread, the waits reset, and the
      co-save memory cuts the part again.
    `Find`, `CutStands` and `LogCuts` read only cuts of the current world.
    - Unit flows in dismember_test (all five branches). 225/225 tests pass.
    - Harness 2026-11-08, both PASS on Linux:
      - `dismember-load-same-cell.txt` (run 20261108-095742): load in the
        same cell. The form table answered with the same bandit, so the cut
        stayed on it, still 28.5 units apart at the marks after the load.
        That is the Recheck branch.
      - `dismember-save-load.txt` (run 20261108-095937): load from another
        cell. The bandit came back at a new address (2278CE7C, then
        225AA25C), the old cut was dropped unread, and the co-save memory
        cut the new one again ("off again"). That is the Drop branch, the
        crash's own case.
    - After the runs, the log line was cut to once per load for kept cuts
      plus one per drop, with its own budget: the first version said it on
      every loading frame and used up the redo lines' budget. Each scenario
      now expects its branch's line. Both reran PASS with it (runs
      20261108-101457 and 20261108-101638): one "still on their actor" line
      per load and one "dropped unread" for the load from another cell.
    - The crash itself needs a freed page, so a harness run can prove the
      path and that no crash follows, not the original crash.
- **Open bug (Walkers' gate-guards run 20261109-111307, Linux): heads stay
  on once sixteen parts are cut.**
  - *Measured (its OBVR.log):* Walkers sent 90 'WGCT' (walkers killed by
    guards, OthersEndPercent); OBVR said 24 of them (the line's budget):
    17 "its head cut", 7 "NOT cut: sixteen parts cut already - no room".
    Walkers counted 21 'WGHD' back. Not the roster's 64: the cut slots,
    `kCutsMost = 16` (game/Dismember.cpp).
  - *Fix asked (A, Nadi 2026-11-09): when all sixteen are taken, free the
    oldest cut of a dead body that is far or out of view.* **Not built as
    asked - a deviation, stopped for a decision:**
    - *Read:* a cut is not only a record. `SwapShape` points the body's
      skins' bone pointers at the `FakeNode`s inside the `Cut` slot itself
      (`bodySide`, `headSide`; the caps' bone at `capSide`, `partCapSide`),
      and only one of the written pointers is kept (`checkSlot`, as a
      rebuild check). The engine reads those nodes every draw for as long
      as the body's 3D stands.
    - *Derived:* freeing a slot under a standing body hands its nodes to
      the next cut: the old body's stump and head would be drawn at the new
      cut's place. Freeing safely needs one of:
      1. *Park:* keep the slot's storage, stop placing it: the body stays
         as cut, frozen at its last pose (a dead body at rest looks the
         same; moved later, the stump stays behind). Small-medium: a second
         tier of slots, a pure choice of which to park and which to wake
         (nearest first), the 3D-change and load checks kept for parked
         ones.
      2. *Restore:* record every pointer `SwapShape` writes and put them
         back, cull the caps: the body gets its head back, its neck
         stretched to the head lying where it was thrown; the co-save's
         memory would cut it again as soon as the 3D stands, so the redo
         must be held for that root. Small-medium, and visible when the
         player walks back.
      3. *More slots:* 128 instead of 16, each placed every frame as now.
         Cheap: about 0.9 KB a slot (four 0xC0 nodes plus the record), so
         about 115 KB; `Place` is a few matrix products a cut (derived, not
         timed). The limit moves, the refusal stays and now always shows.
    - *Recommendation:* 3 - nothing visible changes on any body and it is
      the cheapest; the frame cost of 128 placed cuts can be read from a
      harness run with a timer around `StepCuts` before it is called done.
  - *Built (C):* the 'WGCT' line has no budget any more
    (game/CampKill.cpp), so every refusal shows in the next run.
  - *Built (3, Nadi 2026-11-09 "go 3"):* `kCutsMost = 128` (moved to
    DismemberLogic.h; dismember_test TestCutSlots holds it at least the
    co-save's `kCutMemoryMost` 64 and at least 128). What hangs on it, read:
    only `g_cuts` and its loops (StepCuts, Find, FreeSlot, CutStands - the
    last inside RedoCuts' 64 memories, so at most 64 x 128 reads of a form
    id a frame). The co-save ('OBCH') hangs on `kCutMemoryMost`, not on
    the slots, and is unchanged: after a load the newest 64 cuts are cut
    again, older ones stay whole (open, would need a new record version).
    The refusal now reads "all cut slots taken - no room". The cost:
    game/CutCost.cpp times StepCuts and says "Dismember: the cuts' cost"
    every 600 frames while a cut stands (mean and longest microseconds, the
    most cuts standing).
  - *Measured (gate-guards 20261109-115135, Linux, DLL 33557bf8):* 91
    'WGCT', all 91 "its head cut", none refused; Walkers counted 91 "felled
    by someone else" and 91 heads cut off back. The cuts' cost a frame
    (mean / longest of 600 frames): 31 / 498 us at most 17 cuts standing,
    69 / 682 us at 42, 138 / 819 us at 82, 43 / 474 us at 86, then
    24-28 / 45-61 us at 11-13 (81 cuts forgotten as their bodies' 3D
    changed - the cell's actors unloaded or rebuilt). The longest frames
    hold cuts made in them (joints, skins, caps, sounds); the mean grows
    about 1.6 us a standing cut (derived from the 17 -> 82 windows).
    Regressions dismember-save-load 20261109-115514 and
    dismember-load-same-cell 20261109-115710 PASS.
  - *Built 2026-11-09 (Nadi: the number of cuts settable):* `[Hands]
    DismemberMostCuts` (default 128) and the settings row "Combat: tuning /
    Most cuts at once" (16 to 128, steps of 8; ui/SettingsRowsDismember.h).
    `CutLimitFor` keeps it within `kCutsLeast` 16 and `kCutsMost` 128 (the
    array stays 128; a value outside is clamped and StepCuts logs "at most N
    cuts at once ... kept within 16 and the slots there are"); `CutRoom`
    refuses a new cut while as many stand as the limit ("DismemberMostCuts
    cuts standing - no room"). Lowering it frees none already cut - a
    standing body's skins point into its slot - so new cuts wait until
    bodies go. It counts every slot held, and also limits the redo of
    remembered cuts after a load (which ones come back first is RedoCuts'
    order, not checked for this). An OBVR setting only: OBVR has no ESP, so no LINK menu.
    Scenario tools/hand-scripts/dismember-most-cuts.txt: Walkers'
    gate-guards with the limit 16.
  - *Measured (dismember-most-cuts 20261109-120538, Linux, DLL 82d495eb):*
    PASS. "at most 16 cuts at once ([Hands] DismemberMostCuts=16)"; 121
    'WGCT': 22 "its head cut", 99 "DismemberMostCuts cuts standing - no
    room". More than 16 were cut because slots came free as bodies' 3D was
    rebuilt or unloaded; the cost lines never showed more than 16 standing
    (mean 23-29 us a frame at 16). Regression dismember-save-load
    20261109-120908 PASS (default 128).
- **Hands** (rule 2's arm contact at the wrist): the same swap at `Bip01 L/R
  Hand` in the Arms, the hand and the gauntlet shapes. Small-medium once the
  head works.
- **Limbs at a joint** (forearm, upper arm, lower leg): built 2026-11-05,
  see "Built 2026-11-05: the limbs" above.
- **Creatures:** every skeleton names its head bone its own way; by bone
  names per creature skeleton, after humans pass. Since 2026-11-26 the
  joint and the stump are taken from the skeleton itself, not by name: see
  "2026-11-26: creatures" below.
- **Not planned:** cuts at any point along a limb (needs real triangle
  slicing), cutting in half, the living losing parts.
- **A plugin of its own for flat players, without OBVR** (Nadi, 2026-10-30
  evening: "können wir das beheaden aus obvr extrahieren oder replizieren
  in eigen dll für flat gamers"; the Walkers session's note the same
  evening, walkers-spec 4.17 "Open - flat with dismemberment"). The way
  Oblivion Frame Fixes was made: a xOBSE plugin hull after the FoliageAA
  pattern, the logic copied verbatim (no subtree; changes mirrored by hand).
  - *VR-free as it stands (read 2026-10-30):* `DismemberLogic.h` (the rule,
    the Walkers words), `Dismember.cpp` (the joint's release, the skins'
    swap, the head's throw, 'WGDM'/'WGHD'), `ActorRoster.cpp`, and from
    `FirstPersonHide` and `GrabPhysics` only `Named`/`NiClassNameOf`/
    `NodeChildren` and `HavokBodyOfNode`/`SetBodyVelocity` - about 900
    lines plus the hull's ~250 (Memory, Log, INI, Plugin.cpp exist there).
  - *VR-bound, to be replaced:* the trigger. OBVR cuts by the tracked
    blade's sweep and the touched capsule; the flat game has no blade path
    and no hit location. Rule agreed with Walkers: `Dismemberment=1` and a
    POWER-ATTACK kill with an edge (blade or axe) cuts - a detour on the
    player's melee hit 0x005FEBF0 (its third argument is the power flag;
    the health before and after says whether it killed), the head sent off
    along the player's facing; `Dismemberment=0` is a plain kill. The
    plugin sends 'WGDM' and 'WGHD' to "OblivionWalkers" as OBVR does;
    Walkers then listens to its name too.
  - *Coexistence:* with OBVR's hands on, the flat plugin stands down (else
    two cuts) - by OBVR's module or a message, as Frame Fixes yields at
    patched bytes.
  - *Shared gaps:* save and load, blood, creatures - whatever OBVR gets,
    the copy needs too.
  - *Cost:* medium - hull and copy small, the hit detour small to medium
    (the function is read), the risk in the test: OBVR's harness drives
    VR hands, a flat power attack needs the mouse held (the hand-script has
    keys, no mouse yet) or `player.playgroup AttackPower` plus the hit.
    Best after the headset passes OBVR's cut, so the visuals are settled
    before they are copied. Nothing built.

### 2026-11-10: open stumps and stretched limbs on Windows

- **No caps on Windows at all (read, Nadi's logs).** Every Windows session
  of 2026-11-10 (four in OBVR-logs) said "Dismember: the model loader, clone
  and update NOT as read - no caps"; every Linux harness run says "as read".
  Oblivion.exe's bytes at the four functions are the same in both installs
  (read from the files), so a plugin changes one at run time; the
  Windows-only plugins are Elys_USV, OBME, OBME_CS, OBSE_Elys_Pluggy and
  Trifle (which one, not known). That is the "look into the body" after a
  hand or a leg: no stump got a cap there. Fixed as far as it can be from
  here: each function whose bytes differ is named with the module its jump
  goes to (`mem::ReportForeignCode`, "Dismember: at 00xxxxxx another
  plugin's jump ..."), and another plugin's jump at the entry is called
  through, as the engine calls it (`CapEntryOf`, dismember_test). If the
  change is not a jump the caps stay off and the line names the bytes.
  The caps' engine side moved to `game/DismemberCaps.cpp` (the file's
  size ratchet). Open: Nadi's next Windows log - which plugin, and whether
  the caps come back.
  **Measured 2026-11-11 (Linux harness, dismember-limbs and
  dismember-hand-far on DLL 3f973d98):** "at 00707370 another plugin's jump
  to 7950E890 already sits there, inside OBNG.dll" - OBNG's build of that
  day detours NiAVObject::Update; called through it, every cut was capped
  ("the stump capped (2 shape(s))"). Derived, not verified on Windows: the
  same OBNG detour there (its route on in the Windows OBNG.ini) is what
  turned the caps off; the next Windows log names it.
- **Stretches: the shared middle left on the body.** In those logs an arm
  cut at the shoulder sent the arm's own shape ("Body02:0(head, 5/7)") to
  the part with only the clavicle; its other bone, the spine both arms hang
  from, stayed on the body - the rule was made for handRM, which holds
  both hands. Now that middle goes with the part when the shape holds no
  bone of the other limb (`SwapBoneOnPartSide`'s `inOther`,
  `shapeHasOther`), and stays when it does. The cut line counts what a
  part's shapes still leave on the body ("N of the part's left on the
  body"; `PartSideBoneLeftBehind`); dismember-limbs.txt wants 0 for each of
  its three cuts. Derived, not measured: that this was the stretch Nadi
  saw - the log does not say which cut stretched. The first harness run
  (2026-11-11) still left 1 on a hand cut: handRM holds Bip01 L
  UpperArmTwist, beside the chain, neither holding the hand nor under the
  stump; now every bone under the nearest bone holding the part that does
  not hold the other limb goes with the part (`OnCutLimb`).
- **Shapes drawn after the cut.** A blood decal of a later hit or clothes
  changed on the body bring their own bone pointers, the part's real bones
  among them, which follow the flying part. Every 0.5 s a standing cut's
  skins are swapped again (`CutRescanDue`); shapes already swapped are left
  alone and the cuts' own nodes are skipped (`IsCutNode`). A line says when
  a shape drawn since the cut was redirected. Not run in the harness: no
  scenario hits a corpse after its cut yet.

### 2026-11-15: heads of hair and teeth, the stretch at the neck, feet

Nadi, Windows headset: "viele köpfe nach der enthauptung keine texturen mehr sodass man nur ne
frisur und zähne am boden liegen sieht ... hier und da war auch wieder ein infinity stretch am
nacken".

- **The face collapsed by the rescan (read in the log and the code; fixed).** The rescan above
  did not leave a swapped shape alone: it took each shape's side anew by its bones. FaceGenFace
  is the head's at the cut ("FaceGenFace(head, 2/5)": Bip01 Head and Neck1 of five bones); the
  swap sends its other bones to the cut's part node, so half a second later it counts 1 of 5,
  is taken for the body's, and its head bone goes to the stump: "1 skinned shape(s) drawn since
  the cut redirected (1 to the stump, 0 to the part: FaceGenFace(body, 1/5)" - at all five
  FaceGen heads of the 22:17 session (lines 10074, 10200, 10342, 10533, 11259). The face is a
  point at the body's neck; hair, teeth and eyes are rigid under the head bone and lie alone.
  No texture is touched anywhere in the cut. Walkers' heads ("Body01:1(head, 1/3)") keep their
  ratio, hence "many, not all". Now a shape that holds the cut's own part or stump node keeps
  that side (`game/CutSideLogic.h` `ShapeSideFor`, dismember_test `TestSides`); only a shape
  holding neither is taken by its bones or its bound.
- **A cut forgotten under a standing body (read in the 22:06 log; fixed).** "83CD4A90's 3D
  changed - its cut forgotten (head neck: root 8EC03B80 -> 8EC03B80, skins rebuilt)" (lines
  26143-26146): the root unchanged, a new shape "Foot:upperAverage" - a cut corpse's clothes
  taken off (derived). The shape holding the cut's check pointer was gone, the cut was cleared,
  and its nodes were zeroed while the face and the other shapes still pointed at them: their
  vertices at the world's origin, the stretch to the horizon, until the cut was made again a
  second later in the first free slot - with three cuts on that body not the slot the old
  pointers named. Now `CutFateFor` (same header): the check gone with the root and the part's
  bone the same and a shape still on the cut's nodes (`ShapesOnCutNodes`, asked only then)
  keeps the cut, reads its skins again in that frame and takes a new check ("a shape of its
  body gone (clothes changed), the cut kept and its skins read again"); no shape on its nodes
  any more is the load that reused the root's address, forgotten as before.
- **Harness dismember-corpse-kept.txt, 2026-11-16 08:36 (Windows, -Direct, 20261116-083645):**
  "FaceGenFace(head, 2/5)" at the cut and no "FaceGenFace(body" through 2.2 s of rescans - the
  face stays the head's. The corpse stripped (removeallitems): the naked body's new shape swapped
  at the next rescan ("Foot:upperMusc(body, 2/18)"), the cut not forgotten, the head 16.8 units
  from the cut at every mark. The check was not seen gone in this run (the freed bone list
  still held its value), so the Reswap branch itself did not run in the game - its decision
  is dismember_test's, its glue unrun; whether the freed list is used again in time is the
  heap's. (The run was scored FAIL on the two expectations since corrected in the scenario: the
  "kept" line, and 3 mark lines, not 2.)
- **A limb's own skin (open on 2026-11-15; built and run 2026-11-16, below).** No mesh is cut: a shape is on one side whole.
  On a one-piece body the limb's bones sit in a body-side shape and are collapsed into the
  stump ("Foot:lowerHGEC_Original(body, 2/8)", "upperHGEC_D.005(body, 5/21)"), so only shapes a
  third or more the part's fly (a hand's mesh, a boot at the knee). A severed forearm or calf
  with its skin needs the shape twice - a second skin instance with the complement collapsed
  (the engine's clone, as the caps use). Medium, unverified.
- **Built 2026-11-15 late, not yet run in the game: the shape drawn twice (Nadi: "go" to the
  second skin first, feet after it).** `[Hands] DismemberLimbSkin` (default 0 until it has been
  seen). At a limb cut - not a head's - every body-side shape that still holds a real bone of
  the part (`CutSideLogic.h` `PartCopyWanted`, dismember_test) is cloned before its swap
  (`DismemberCaps.cpp` `AddPartCopy`: the engine's clone 0x00700900; refused when the clone's
  bone list is not its own), every bone of the clone that is not the part's or under it pointed
  at the cut's part node (`CopyBoneToPartNode`), and after the walk the clone is hung beside its
  original (vt+0x84) and updated as a cap is (`HangPartCopies`). The original loses the part as
  before; the copy shows the part alone, the rest of it a point at the part's joint. A copy
  holds the cut's part node, so every rescan takes it for the part's (`ShapeSideFor`) and it is
  not copied again; a shape drawn after the cut (a decal, clothes put on) gets its copy at the
  rescan. Each cut says "N of the body's shape(s) drawn again for the part ...: names", a
  refusal "NOT copied (why)". Harness `dismember-limb-skin.txt` (dismember-limbs.txt with the
  setting on, three cuts, the eye pictures at forearm_07, arm_07, leg_07). **Not run:** the
  attempt of 2026-11-15 22:50 did not start the game (the desktop was in use), and the one of
  2026-11-16 08:37 ended a second after the script started, before its first mark - no crash
  log, no exception line; Nadi called the harness runs off in that minute (derived: the game
  was closed). **Unverified until it runs:** that a clone of a
  live actor's skinned shape draws at all and draws lit and textured (the caps are clones of a
  freshly loaded model, not of a bound shape); the taper where the body's side of the copy
  meets the part; the cost of the second draw. **Known and left:** a copy of a piece of armour
  stays on the part when the armour is taken off the corpse (the engine removes its own shape,
  not the copy).
- **Feet (asked 2026-11-15; built 2026-11-16, see "the feet" below).** Measured on the Windows
  install's skeleton.nif (loose file, 18 rigid bodies, 17 constraints): Bip01 L Foot and R Foot
  each carry a ragdoll body, the toes none; which body the foot's constraint names is not read
  (derived: the calf). The parts are table work (`CutPart`, `BonesOfCut`, `CutChainOf`, names,
  cap scale, radius, joint stretch, `LimbsOfBodyPart`; the co-save's reader skips parts it does
  not know). But a foot is 2 of a foot mesh's 8 bones: body-side, so the foot collapses into
  the stump at the ankle and no foot lies on the ground; taken as the part's instead, the same
  mesh's calf would collapse into the flying foot and the leg be bare from the knee. A foot
  that is seen needs the second skin instance above.
- **After feet, what can be cut:** the head, hands, forearms, whole arms, lower legs, feet -
  one cut a chain. Not: the thigh at the hip (likely like the arm, joint unread), the torso,
  fingers and toes, creatures without Bip01 bones, the living.

- **Harness dismember-corpse-kept.txt on Linux, 2026-11-16 09:41 (headless,
  dismember-corpse-kept/20261116-094110, DLL 838868bc):** PASS - "Cuirass(body, 2/18),
  FaceGenFace(head, 2/5)" at the cut, no "FaceGenFace(body" through the rescans, the corpse
  stripped and its new shape swapped at the next rescan, no cut forgotten.

### 2026-11-16: the limb's own skin run in the game (Linux, headless)

- **First run: every copy refused (measured).** dismember-limb-skin with the stage off,
  artifacts/hand-script/dismember-limb-skin-nostage/20261116-091701, DLL f8573b4a: "0 of the body's
  shape(s) drawn again for the part ...: Plane.00 NOT copied (the clone has no bone list of its own),
  Foot:upperMusc.002 NOT copied ..." at all three cuts.
- **Cause (read in the EXE's bytes).** The engine's clone of a skinned shape alone does not clone its
  skin. NiSkinInstance's clone 0x0072BFA0 first calls 0x0072BCA0, which asks the cloning's map
  (0x0055E000) for the root parent and for every bone; when none of them is being cloned too it
  returns `this` (0x0072BFD3 `jne`, 0x0072BFD5 `mov eax,ebp`). So the shape's clone holds the
  original's instance and bone list - writing its bones would have written the body's. The wound caps
  never met this: the neck plug is cloned whole, its bone nodes with it.
- **Fix: the copy gets an instance of its own, built as the engine builds one** (0x0072BFDC to
  0x0072C0B4): 0x2C bytes from the game's allocator (0x00401F00), NiObject's constructor
  (0x007005D0), NiSkinInstance's vtable 0x00A684CC, the skin data and the partition shared and counted
  once more, the root parent, a bone list of its own from the same allocator, 0xFFFFFFFF at +0x18; the
  copy's slot (+0xB8) lets go of the shared instance and takes the new one through the engine's smart
  pointer assign (0x0075FA90). Only a plain NiSkinInstance (by its vtable) is rebuilt, and only with
  the three engine functions as read. The decisions are `game/SkinCopyLogic.h` (`CopySkinFor`,
  `SkinIsPlainInstance`, `FillSkinInstance`; dismember_test), the engine side `DismemberCaps.cpp`
  `BuildOwnSkin`. The refusal now names its reason ("skin not read", "not a plain skin", "the engine
  not as read", "no memory").
- **Second run: copied (measured).** 20261116-092247 (same scenario, DLL aa6b7d40): "a shape's copy
  given a skin instance of its own (11196BDC, 8 bones, ...)" seven times, "2 of the body's shape(s)
  drawn again for the part ...: Plane.00, Foot:upperMusc.002" (left forearm), "3 ...: Plane.004,
  Cuirass.003, Plane.001" (right arm), "2 ...: Cuirass.003, Pants.001" (left lower leg); PASS, no
  crash, the game closed cleanly.
- **Seen (the eye pictures, half size).** The parts lay 1 to 12 units from their cuts, on the body, so
  the test cuts got "_far" marks ([Debug] TestCut `cut_forearm_far`, `cut_arm_far`, `cut_leg_far`:
  thrown 150 units/s to the body's side) and the scenario a second one on a stripped corpse
  (`dismember-limb-skin-bare.txt`). Both PASS, DLL 23808430:
  - dismember-limb-skin/20261116-092527 (the bandit in fur): at leg_07 the left lower leg lies alone
    with its trouser leg and boot, the right arm and the left forearm with their skin and hands to
    either side, each lit and textured as the body.
  - dismember-limb-skin-bare/20261116-092651 (stripped; "1 ...: Foot:upperMusc" for the forearm and
    the arm, "1 ...: Foot:lowerMusc" for the leg): forearm, arm and lower leg lie 36 to 61 units from
    their cuts with their skin, lit and textured; the body's elbow, shoulder and knee end closed.
  Not judged from the pictures: the caps on the parts (too small at that distance), the taper where
  a copy's collapsed body side meets the part - the headset's.
- **Cost (the "cuts' cost" line, 600 frames each, three cuts standing).** Without copies
  (20261116-091701, the refusing DLL): 8.8 us a frame on the mean and 387.3 the longest in the
  window holding the three cuts, then 6.3 to 6.4 us and 61 to 82. With copies (20261116-092247):
  9.6 and 520.4 in the cuts' window, then 6.6 to 6.9 us and 72 to 75. So a cut's own frame costs
  about 0.13 ms more with the clones, and standing copies cost StepCuts nothing measurable. The
  line does not see the copies' draws (one more skinned shape per copy and eye pass); SteamVR's
  frame count was the same within the runs' noise (3.3 % reprojected without, 3.1 to 3.5 % with).
- **On by default** (`[Hands] DismemberLimbSkin=1`, `CutSettings::limbSkin`; dismember_test) and in
  the settings: "Combat: features / Limbs keep their skin - A cut-off arm or leg lies there whole.
  Off, only the hand or boot is left" (tests/settings-rows.txt). The same scenario with the stage
  on, as a player has it: dismember-limb-skin/20261116-093043 PASS.
- **Not the cause of a lost run:** the very first attempt (dismember-limb-skin/20261116-091350)
  ended at "SteamVR quit: acknowledged" a few seconds into the script - SteamVR's own server went
  away at 09:14:25 (every client "Lost connection to VR Server" in that second, no shutdown line in
  vrserver.txt), 78 s after Steam and 61 s after SteamVR had been started on a freshly booted
  machine, while Steam was still running its start probes. The same scenario, stage on, passed at
  09:30 with SteamVR up for a quarter of an hour. What took the server down is not read; it was
  not the game (it left on SteamVR's quit event, as built).

### 2026-11-16: crash at a hand cut off a marked body (Linux, the headset; fixed, not run in the game)

- **What happened (measured).** Nadi cut the left hand off a corpse he had slashed before; the game
  crashed in the same frame (14:06:10, DLL md5 3d318c10). `OBVR.log`: "access violation reading
  00000044 at Oblivion.exe+405FE4"; just before it "4 of the body's shape(s) drawn again for the part
  ...: Foot:upperMusc.001 0, Decal:Foot:upperMusc.001 0, Decal:Foot:upperMusc.001 0,
  Decal:Foot:upperMusc.001 0" - three of the four copies were the engine's decal shapes (the cut marks
  and the blood stain laid on the skin). `CrashLogger.log`: esi a GeometryDecalShader, ebx a
  GeometryDecalShaderProperty, edi 0, and on the stack the NiSkinInstance 111CE604 - the one OBVR had
  built for the second copy, a decal shape.
- **Cause (read in the EXE's bytes).** The decal shader's draw 0x00805F20 asks the shape's decal
  property for its first decal (0x007EE1D0: the list's head at +0x84, 0 when the list is empty) and
  reads +0x44 of the answer without asking whether there is one (0x00805FE4). The copy's decal
  property held no decal. Derived, not read: that the engine's clone of the property leaves the list
  empty; the crash's registers show the empty list, not how it came to be empty.
- **Fix.** A decal shape is never copied for the part (`CutSideLogic.h` `PartCopyWanted` with
  `decal`, `IsDecalShapeName`: the engine's own name rule of 0x004CF1A0, "Decal..."); log "the decal
  shape ... is not drawn again for the part". dismember_test covers the rule and the name.
  **What deviates:** the marks that lay on the limb's skin do not go with the limb - the severed part
  lies clean where it was marked. The other way, carrying the decals over (a decal list of the
  copy's own, counted with the engine's decal lifetime), is medium with an engine unknown (who frees a
  decal and when) and was not built.
- **Why the harness did not see it.** dismember-limb-skin, -bare and dismember-foot cut by TestCut on
  a body with no mark on it; the real-blade scenarios cut the head only, which is never copied.
- **The scenario (run 2026-11-16 on Linux, headless).** `tools/hand-scripts/dismember-marked-body.txt`
  (written by `tools/gen-dismember-marked-body.py`): a beggar marked by the real blade as in a fight
  (blade-entry.txt's fast stab and two slashes; MotionHits=0), killed, then cut by TestCut - every
  part once, over three bodies (one cut a limb): body 1 stripped: the left hand, the right arm, the
  left lower leg, the right foot; body 2 in its clothes: the left forearm, the right hand, the left
  foot, the right lower leg; body 3 stripped: the left arm, the right forearm, the head. New TestCut
  marks for the sides that had none: `cut_hand_right`, `cut_forearm_right`, `cut_arm_left`,
  `cut_leg_right`.
  - **First run blind (20261116-144150, FAIL on the decal line only):** the marks were gone before the
    cuts - the game's decals fade after `fDecalLifetime` (10 s in the game's INI), and the script
    takes longer from the slash to the cut. The script now sets it to 600 for the run
    (`SetNumericINISetting "fDecalLifetime:Display"`) and back to 10 at the end mark; the game's INI
    read 10.0000 after every run.
  - **Red, the DLL without the fix (20261116-144957, Linux only, a temporary build):** "left hand - 4
    of the body's shape(s) drawn again for the part ...: Foot:upperHGEC_C, Decal:Foot:upperHGEC_C,
    Decal:Foot:upperHGEC_C, Decal:Foot:upperHGEC_C", then "CRASH: access violation reading 00000044
    at Oblivion.exe+405FE4" - the headset's crash, at the first cut.
  - **Green (20261116-145159, DLL md5 021d4e0c, both installs): PASS.** All eleven cuts made, no
    crash. A decal shape with bones of the part was left out at nine of the ten limb cuts (2 or 3
    each: "the decal shape "Decal:..." is not drawn again for the part"); the left foot's shape
    (body 2, "Foot:upperHGEC_C.001 2") had no mark on it; the head copies nothing. Eye picture
    after_1_cut_foot: the marked body, its hand, arm, lower leg and foot on the ground with their
    skin, no mark on them.
  - **Owed:** the headset; a foot cut off a marked foot shape.

### 2026-11-16: the feet (built; Nadi's "an samt Füßen" once the limbs' skin had run)

- **Read (pyffi, both installs' `characters/_male/skeleton.nif`, 18 rigid bodies):** each foot's
  joint is a bhkMalleableConstraint (Foot, Calf), held in the foot's list - as the calf's to the
  thigh. Bones `Bip01 L Foot` / `Bip01 R Foot`, their toes `Bip01 L Toe0` / `Bip01 R Toe0`.
- **The parts** (`DismemberLogic.h`, dismember_test `TestFeet`): `CutPart::LeftFoot` 9 and
  `RightFoot` 10, `kCutPartCount` 11; `BonesOfCut` {Foot, Calf, Calf, the other foot, Toe0};
  the joint's name "ankle"; on the leg's chain (`CutChainOf` 3 and 4), so a foot and its lower leg
  are one cut a leg; the cap `kAnkleCapScale` 0.5, the blade's reach `kAnkleRadiusUnits` 4.5 round
  a stretch along the foot, a quarter of its length either side of the joint (`JointSharesOf`) -
  all three estimated, the headset's. A killing strike on a leg's capsule tries the lower leg,
  then the foot (`CutLimbsLogic.h` `LimbsOfBodyPart`, moved out of camera/hands/Dismember.cpp and
  now tested). The cap-facing functions moved to `game/CapFacingLogic.h` (DismemberLogic.h's
  size).
- **A foot is cut only with the limbs' own skin on** (`CutLimbsLogic.h` `CutNeedsLimbSkin`,
  `CutShows`; `CutPartOff` refuses "nothing of it would be seen without the limbs' own skin"): a
  foot is 2 of its shape's 8 bones, the shape is the body's, and without the copy the foot would
  collapse into the stump and nothing lie there. Every other part has a shape of its own.
- **Co-save:** still 'OBCH' version 3. A DLL from before the feet reads part 9 or 10 as "a part
  this version does not know" and skips it (its `kCutPartCount` 9); nothing is read as a head.
- **Harness, Linux, headless, DLL 838868bc:**
  - `dismember-foot.txt` PASS, artifacts/hand-script/dismember-foot/20261116-093745: "left foot -
    2 of the body's shape(s) drawn again for the part ...: Pants.001, Foot.06", "left foot cut - 1
    ankle joint(s) released ... Pants.001(body, 1/9), Foot.06(body, 2/8) ... 0 of the part's left
    on the body", "the stump capped (2 shape(s)), the left foot capped (2 shape(s))"; the same for
    the right foot; then "test leg cut at the mark - a part of that limb is cut already". The eye
    pictures: at foot_07 the left boot lies alone 65 units from its cut, lit and textured; at
    feet_07 the right boot lies 8 units past the shin's end, the trouser leg closed.
  - `dismember-foot-no-skin.txt` PASS, dismember-foot-no-skin/20261116-093903
    (`DismemberLimbSkin=0`): "test foot cut at the mark - nothing of it would be seen without the
    limbs' own skin ([Hands] DismemberLimbSkin is off)", then the lower leg cut as ever.
  - The cuts' cost with two feet off: 7.4 us a frame on the mean and 548.0 the longest in the
    cuts' window, then 5.2 to 5.3 us and 69 to 80.
- **All of the day's scenarios once more on one build (Linux, headless, DLL d9c1b16a, 10:15 to
  10:35), every one PASS:** dismember-limb-skin/20261116-101810, dismember-limb-skin-bare/
  20261116-101940, dismember-foot/20261116-102111, dismember-foot-no-skin/20261116-102233,
  dismember-corpse-kept/20261116-102342, dismember-limbs/20261116-101631 (the older scenario,
  the limbs' skin on by default now: "of the body's shape(s) drawn again" in it too), and
  beside them holster-near, sheath-grab and its two-hander and bow, stow-ring-near,
  two-hander-from-fists, letterbox-no-fade, holster, main-menu-vr-button, screen-fade-load and
  guide-stage-default (their folders in their own specs).
- **The setting taken out again the same day (Nadi, 2026-11-16: it is always on, the setting can
  go).** `[Hands] DismemberLimbSkin`, its settings row "Limbs keep their skin" and
  `CutSettings::limbSkin` are gone: a limb's shapes are always drawn again for the part
  (`PartCopyWanted(headCut, side, partBones)`). With no way to switch the skin off, the foot's
  refusal went too (`CutNeedsLimbSkin`, `CutShows`, the "nothing of it would be seen" line) and
  with it `dismember-foot-no-skin.txt`; where this section names them above, it tells how the day
  went. A key left in a player's INI is not read. dismember_test and settings_list_test hold the
  rest (271/271 with the row gone); **no harness run was made after this change** (Nadi: none for
  it) - the scenarios dismember-limb-skin, -bare and dismember-foot lost only their `ini` line for
  the setting, which was its default.
- **Cost not measured:** `CollectNecks` asks the engine for two more pairs of bones (foot and toe)
  for each neck in reach each frame with a blade drawn - 8 limb joints instead of 6.
- **Open:** the headset (the ankle's reach and cap, whether a boot's shaft closes well on every
  boot), a bare foot (the stripped corpse's foot mesh was not run), the blade's sweep through a
  corpse's ankle and the killing strike's foot (unit-tested geometry only, as for the other
  limbs).

### 2026-11-26: creatures - the goblin's head, the stretched arm, one part a swing

The tester's Windows run of 2026-11-26 14:09-14:44 (DLL of main 8095bfd; OBVR.log in
artifacts/win-run-2026-11-26, not in Git): "beheadden für ratten goblins (sollte das gehen?) kam
nix. bei goblins blieb der kopf dran", "teilweise auch noch infinity arme bei creatures also
goblins", and on the checklist "teilweise fliegt auch kopf UND arm ab obwohl nur kopf sollte". The
run went through the Imperial Prison's tutorial (rats CGRat01/CGRatAmbushA, the zombie CGZombie,
the goblins CGGoblin*).

**Were creatures meant to lose their heads?** (Read) Not designed for: section 1 rule 5 ("Creatures
wait"), section 5 ("by bone names per creature skeleton, after humans pass"). The code asked every
actor for the human bones by name - "Bip01 Head", "Bip01 Spine2", "Bip01 Neck1" - so a creature
with those names was cut as if human, any other never.

**Rats: no neck found.** (Read) The rat's skeleton.nif has no "Bip01 Head"; its head bone is "Bip01
Skull" (the enemy bars said "no head bone" for all three rat bases of the run). CollectNecks never
found a neck, so every rat kill said "its sweep on misses the neck" (lines 9163, 9202, 10180,
21580-23727). Not built (below).

**Goblins: the cut ran, nothing came off.** (Read, pyffi on the vanilla goblin skeleton.nif the
Windows install uses and the Linux install's ragdoll one)
- The head's ragdoll joint is bhkRagdollConstraint(Head, Neck): the goblin's Neck has a body of its
  own, hinged to Spine2, and there is no Neck1. The release looked only for a joint to Spine2's
  body: "0 neck joint(s) released" at all six goblin heads of the run (lines 24995, 25100, 25244,
  25316, 25402, 25541).
- The head mesh (goblinhead.nif, 2964 vertices) is rigid, hung under Bip01 Head by its "Prn" extra
  data: it stayed with the head bone, the bone with its neck. The chest's 14 head vertices
  collapsed into a stump that followed Spine2 (no Neck1), and the head's still-jointed body was
  "woken and sent off".

**Every vanilla and Shivering Isles creature skeleton read** (pyffi, 45 skeleton.nif files): the head's
joint goes to Spine2 (the human skeletons, zombie, xivilai, troll, spriggan, spider daedra, scamp,
lich, imp, flame and frost atronach, minotaur, murk dweller), to Neck (goblin, bear, elytra, gnarl,
grummite, slaughterfish, storm atronach; the rat's Skull), to Neck1 (sheep, hunger; the clannfear's
Skull), to Neck2 (boar, deer, dog, mountain lion; the daedroth's Skull), to Spine1 with no Spine2 at
all (ogre, baliwog, flesh atronach, gatekeeper, Jyggalag), to Spine03 (land dreugh); a horse's bones
are Bip02; the undead skeleton, Dagon and the shambles have no head joint. In every one the part's own
body holds its joint. The head hangs from Neck1 in the vanilla, the Windows and the Linux human
skeleton.nif; the installed ones put scale nodes between the limbs ("Scale L Hand" is the hand's
parent).

**Fixed (built 2026-11-26), `game/CutSkeletonLogic.h` (cut_skeleton_test):**
- The joints released are those the part's own body holds to a body outside the part
  (`ReleasesPartJoint`; `game/CutJoints.cpp`, moved out of Dismember.cpp), whatever that body is
  called. The head's stump follows the bone the head hangs from (`StumpBoneFrom`: Neck1 in a human
  as before, the goblin's Neck); a limb keeps its named bone. The body a part is joined to falls
  back on the stump's parent (`JointBoneFrom`: an ogre's Spine1), and the blade's neck on the bone
  two up from the head where there is no Spine2 (`NeckLowFrom`; CollectNecks moved to
  `game/Necks.cpp`).
- Harness, Linux, headless, `--no-steamvr --parallel`, the old DLL the tester's (ce28813b,
  deployed 13:26), the new built here:
  - `dismember-goblin.txt` (CGGoblinPATROL01, the tester's goblin's base): old FAIL
    (20261126-160118-slot1: "0 neck joint(s) released", the head 1.5 / 1.8 / 1.8 units from the cut
    at cut_02 / cut_07 / end, the picture shows it on), new PASS (20261126-160259-slot1: "1 neck
    joint(s) released", 12.3 / 34.8 / 40.8 units; the picture shows the head beside the capped
    stump).
  - `dismember-ogre.txt` (SQ01Ogre, no Spine2): old FAIL (20261126-162902-slot2: "no dead actor
    within 400 units (0 actors near)" - no neck found), new PASS (-163022-slot2: "1 neck joint(s)
    released", Ogre:0 the body's, the head 12.6 / 31.5 / 36.7 units off; the picture shows the
    headless body and the head beside it).
  - The same final build on the goblin again: PASS (-162545-slot3).

**What a creature's head is made of** (Read, pyffi on the vanilla meshes):
- A rigid head mesh of its own under the head bone: goblin, ogre, scamp, bear, dog and wolf, boar,
  mountain lion, land dreugh, and under the Skull the rat and the clannfear. These come off whole
  with the fix above (the body's few head vertices collapse at the stump).
- The head inside the body's one skinned mesh: troll (1088 of 5476 vertices mostly on the head bone
  or under it), xivilai 683, lich 955, imp 530, spriggan 718, flame atronach 580, frost atronach 996,
  spider daedra 793, daedroth 1606, deer 652, sheep 802. That shape is the body's (a small share of
  its bones), so the head's vertices collapse into the stump and only rigid parts fly (hair, horns,
  eyes). For the ones jointed to Spine2 (troll, xivilai, lich, imp, spriggan, atronachs) this was so
  before 2026-11-26 too; not reported. Probe `dismember-troll-probe.txt` (CreatureTroll, the final
  build, 20261126-165112-slot2): "1 neck joint(s) released, ... (12 body-side bone pointers to the
  stump, 0 part-side to the part: Troll01:0(body, 13/61), Troll01:1(body, 3/21) ...)", the head
  bone 62.7 units from the cut at the end - nothing of the head's skin goes with it (the picture is
  too far to show more). Needs the head drawn again for the part, as a limb is (`PartCopyWanted`,
  today never for a head) - open, below.

**The stretched arm (fixed).** (Read) The goblin witch 2B009420 (CGGoblinShamanNOWANDER) at its right
arm cut: "Shamanchest(head, 15/38)" (line 25547). The robe holds both arms with all their fingers:
15 of its 38 bones are the right arm's (12 of them fingers), so the third-of-its-bones rule gave it
to the part. Its clavicle went with the arm, Spine2 and the neck stayed (the other arm is in the
shape, so the middle stays), and 56 of its vertices (pyffi: on the right clavicle or upper arm and
on Spine2 or the neck) hung on both - stretched from the body to the arm. "0 of the part's left on
the body" did not see it: the shared middle is not counted.
- (Derived, pyffi on the vanilla human meshes, not run) The same rule gives the vanilla "Arms"
  shape (13 bones, 5 the right arm's) to the part at an arm cut (28 vertices span) and
  "LowerBody:0" (6 bones, 2 the lower leg's) at a lower-leg cut (27 span): the same stretch on NPCs
  with the vanilla body. The Linux harness's NPCs wear a mod body whose shapes were the body's.
- **Fix:** a limb cut's shape the bones give the part goes there whole only when none of its
  vertices hangs, by a hundredth of its weight or more, on both a bone going with the part and one
  staying (`LimbShapeSideFor`, `VerticesSpanningCut`, `SpanWanted`, `SpanPossible`; the skin read
  in place by `game/CutSkinSpan.cpp`). Otherwise it is the body's - its part collapses into the
  stump - and drawn again for the part (the copy, whose other bones collapse at the part's joint:
  it never stretches). A skin that does not read is the body's too. A rigid shape is not read (the
  first build read the witch's head and helmet, which the bound gives the arm's side, and logged
  their skin unread at every rescan). The log: "... "Shamanchest" (15 of its 38 bones the part's)
  stays the body's and is drawn again for the part: taken whole, 56 of its vertices would hang on
  both the part and the body and stretch".
- Harness `dismember-goblin-witch.txt` (the witch, its head and then its right arm thrown aside by
  TestCut): old FAIL (20261126-160426-slot1: "Shamanchest(head, 15/38)", the arm 63.6 units from
  its cut; the eye picture at arm_07 shows a smeared band from the shoulder to the arm), new PASS
  (-162737-slot2: "Shamanchest(body, 15/38)", "2 of the body's shape(s) drawn again for the part
  ...: ShamanCape, Shamanchest", the arm 66.3 units off; at arm_07 the shoulder closed and the
  sleeve on the arm, no band). The first run of the fix (-160627-slot1) logged the rigid shapes'
  skin unread (fixed above) and was scored FAIL by the runner, "the game ended during the script"
  with no marks seen, while its log holds every mark and "HandScript: finished" - the runner's
  side, not looked into.
- (Measured, an NPC) dismember-hand-far's bandit on the Linux mod body, the final build: "Foot:
  upperMusc.002 (5 of its 14 bones the part's) stays the body's and is drawn again for the part:
  taken whole, 128 of its vertices would hang on both the part and the body and stretch" at the
  right arm's cut - the same stretch on a human body, stopped. The old DLL's run of the scenario
  (-164748-slot2) drew the bandit in another outfit ("Cuirass(body, 5/18)" alone), so there is no
  before for that shape: that it stretched before is derived from the rule (5 of 14 is a third),
  not seen. The scenarios that passed with this build: dismember-limbs (-163316-slot2),
  dismember-hand-far (-163510-slot2), dismember-limb-skin (-163640-slot2), dismember-marked-body
  (-163835-slot2, eleven cuts, no shape turned).

**One part a swing (built).** (Read) The zombie 2B001A50 (lines 21491-21526): one slash killed it; the
killing strike took the head (its sweep on through the neck), the same frame's corpse rule took the
right arm through its shoulder, a frame later the left arm (36 m/s). The goblins the same way:
2B009630 the head, the right forearm (the killing strike's own limb) and the left hand; 2B009528
the head and both arms. (Derived) A slash at the neck's base sweeps a plane through the neck and
both shoulders, each within its reach (6 units round), and the corpse's rules apply from the frame
the body is dead.
- `game/CutStrokeLogic.h` (cut_stroke_test) and `CutVerdict::SwingTookAnother`: a swing - the hand
  mode's swing serial, the one a body is struck once by - takes one part of each body it cuts; in a
  frame the head is decided first (the killing strike, then the necks). A part kept says "swing N
  through ...'s shoulder at ... - kept, this swing took another part of theirs already" from its
  own budget. A new swing takes the next part.
- **A design choice, made on the tester's words** ("obwohl nur kopf sollte"): a slash through two
  limbs of a corpse also takes only one now, and across frames the part the blade reaches first
  wins (a side slash that meets a corpse's shoulder a frame before its neck takes the arm). The
  swing serial follows the hand mode's weapon-hand swing; with the roles swapped (left-handed)
  that it is the weapon hand's is not verified.
- Harness `dismember-one-a-swing.txt` (dismember-killing-blow's frozen beggar, a slash across the
  shoulders, no knockback as the tester plays): old FAIL twice (20261126-162359-slot3,
  -162546-slot4: swing 5 killed it, took the head and in the same frame "left arm cut - 1 shoulder
  joint(s) released"), new PASS (-162200-slot3: swing 5 - "the killing strike on ...'s torso ...
  its sweep on through the neck - the killing blow cut", "1 neck joint(s) released" - and both
  shoulders "kept, this swing took another part of theirs already"). The later slashes meet
  nothing: the body dropped.

**Regressions with the final build** (md5 ee26b424, the runner's checksum 062d216a; the old DLL
md5 ce28813b, the runner's fe4eaf76): dismember-limbs, -hand-far, -limb-skin and -marked-body PASS
(above). dismember-corpse (-163153-slot2) and dismember-killing-blow (-164526-slot2) FAIL only on
"Walkers: 'WGDM' 1 taken" and "1 taken": the Linux game has no OblivionWalkers.dll since
2026-11-25 ("no Oblivion Walkers listening"), and the old DLL fails dismember-corpse the same way
(-164943-slot2). Their cuts are as before ("1 neck joint(s) released", FaceGenFace the head's, the
head 25.5 units off). The killing blow's thrust at the neck kept a shoulder too ("swing 7 through
...'s shoulder at 35.4 m/s - kept"): one part a swing at work in an older scenario.

**The size ratchet:** game/Dismember.cpp was at 990 of its 1000 lines; the joint's release went to
CutJoints.cpp, the necks and two actor reads to Necks.cpp. StepDismember lost the test cut's block
to TestCutHeadAtMark (201 -> 184 lines, the table lowered).

**Open:**
- The headset: the goblin's head off as seen, the witch's sleeve on the arm, one part a swing as
  felt. The caps on creatures: the zombie neck plug at the head's own scale - on a goblin's neck
  likely too big, not measured.
- **Rats and other beasts (not built).** Feasible:
  1. *The skull* (rat, clannfear, daedroth): the head part's bone by a short list of names ("Bip01
     Head", then "Bip01 Skull") in BonesOfCut and CollectNecks; the joint and the stump need
     nothing more. Small. The rat's head.nif, eyes and whiskers hang under the Skull and fly; the
     body mesh's 193 head vertices (the skull's back, the ears on Ponytail1/2) collapse into the
     stump unless 2 is built too.
  2. *The head drawn again* for creatures whose head lies in the body's mesh (troll, xivilai, lich,
     imp, spriggan, atronachs, deer, sheep, the rat's ears): `PartCopyWanted` for a head when a
     shape's head share is a real part of the head - by vertices, not bones (the vanilla NPC
     UpperBody has no vertex mostly on Bip01 Head, 112 partly - its collar; a troll's body 1088
     mostly), read in place as the span is. Medium: the copy and its skin exist; the risk is the
     threshold (NPC collars flying with the head) and the copy's taper at the neck, seen only in
     pictures and the headset.
  3. *The cap's size* by the creature's neck (the Neck body's capsule radius, or the head's bound),
     not the human plug at the head's scale. Small-medium, the pictures decide.
  The horse (Bip02 bones) and the skeleton (no head joint: its bones fall apart anyway) stay out.

### 2026-11-26: beasts - the head drawn again from the body's mesh, the skull

The tester said "go" to 1 and 2 of the list above; 3 (the caps' size per creature) waits for the
tester's look. One part a swing stays as built, for corpses too (confirmed by the tester).

**Cause 1: a head inside the body's one mesh collapsed into the stump.** (Read, the code) A head
cut swaps the head bone of every body-side shape to the stump node; a troll's, an imp's, a deer's
head is part of the body's one skinned shape (the body's by the bone rule: Troll01:0 13 of 61), so
its head vertices collapsed into the stump and only rigid parts (hair, horns, antlers, eyes) flew.
`PartCopyWanted` never copied a shape for a head.

**The threshold, measured** (pyffi, `tools/nif-head-share.py`, new): for every skinned shape the
vertices whose weights on the head bone and the nodes under it (by the skeleton.nif) sum to 0.5 or
more, as a share of its vertices. Run on every creature folder of the vanilla and the Shivering
Isles BSA against its own skeleton, the Linux install's loose creature folders (mods among them),
every vanilla `meshes/armor`, `clothes`, `characters` file (1143 shapes) and the Linux install's
loose Clothes, Armor and Characters/_male, _female (1035 files, 4921 shapes). The tables are in
the OBNG knowledge file (`dismemberment.md`, "How much of a body's mesh is the head") and the raw
TSVs in artifacts/beasts-1126/ (not in Git). Only shapes that are the body's by the bone rule count:
- (read) a creature's head in its body: from 0.050 (the elytra) and 0.102 (the frost atronach) up
  to 0.42 (grummite); troll 0.194, imp 0.156, deer 0.262, sheep 0.397, daedroth 0.268;
- (read) a creature's body around a rigid head of its own: 0.004 (land dreugh) to 0.029 (boar),
  and up to 0.133 where the head's back, neck fur or ears hang on the head (minotaur, rat, bear,
  wolf);
- (read) human clothing and armour: up to 0.151 (the vanilla middleclass/02 shirt's collar) and
  0.123 (chainmail cuirass) - above the frost atronach's head. Mostly-head shapes the bone rule
  gives the body: the Chorrol guard's helmet 0.873, the installed robe hoods (9 bones) 0.416, a
  Dark Brotherhood helmet 0.492, the emperor's dress collar 0.580.
- (derived) No share separates a creature's head from an NPC's collar. The actor's kind does: an
  NPC's head is always its own mesh (FaceGenFace, the head's side already). So the copy is for
  creatures only (the base form's type 0x24, `ActorIsCreature`), at a share of 1/40 or more - half
  the lowest head in a body (the elytra). On NPCs nothing changes: collars and hoods are not
  copied.

**Fix 1 (built):** `game/CutSkeletonLogic.h` `HeadShareWanted`, `HeadShareCopies`,
`VerticesMostlyOnPart`; the skin read in place by `game/CutSkinSpan.cpp` `ShapeHeadShare` (the
span's reading shared, `ReadWeights`); `Dismember.cpp` `CopyWantedFor` copies such a shape before
the swap with the limbs' copy (`AddPartCopy`: the head's bones kept, every other to the head's own
node). A rescan reads nothing again: the original holds the stump node, the copy the part node.
Logged per shape: `"Troll01:0": 1064 of its 5476 vertices mostly on the head (1/40 or more wanted)
- drawn again for the head`. The counts in the game equal pyffi's (troll 1064/5476, sheep
802/2021, the fleeces 2/50 and 2/56).

**Cause 2: the skull.** (Read) The rat's, the clannfear's and the daedroth's head bone is `Bip01
Skull` (under Neck, Neck1, Neck2); CollectNecks and the cut asked for `Bip01 Head` only - no neck
was found. **Fix 2:** `HeadBoneName` lists both, `PartBoneOf` (Necks.cpp) asks them in order, used
by CollectNecks, CutBonesOf and the cut's check in StepCuts.

**Runs** (Linux, headless, `--no-steamvr --parallel`; old DLL dll-int3-7bc5f795 = main with the
goblin and ogre fix, new md5 32dfc0a6; the run folders under artifacts/hand-script/<scenario>/,
not in Git; picture crops old | new in artifacts/beasts-1126/<creature>-head-old-new.png):

| Scenario | Old | New |
|---|---|---|
| dismember-troll (was -troll-probe) | FAIL 20261126-221908-slot1: no copy, Troll01:0 collapsed | PASS -220935-slot1: Troll01:0 and :1 drawn again, head 44 units off; the picture shows the head's skin |
| dismember-imp | FAIL -222030-slot1 | PASS -221109-slot1: "Imp" drawn again |
| dismember-deer | FAIL -222157-slot1: only antlers and eyes fly | PASS -221227-slot1: "Buck" drawn again (the head half behind the body in the picture) |
| dismember-sheep | FAIL -222316-slot1: no head seen | PASS -222855-slot2: "sheep" and both fleeces drawn again; the picture (cut_07) shows the head with its face beside the body |
| dismember-rat | FAIL -222435-slot1: "no dead actor within 400 units" | PASS -221513-slot1: 1 neck joint released, "Rat" drawn again, the head with its ears beside the body |
| dismember-daedroth | FAIL -222558-slot1: no neck found | PASS -221631-slot1: skull and "Daedroth" drawn again |
| dismember-clannfear | FAIL -222717-slot1: no neck found | PASS -221749-slot1: its rigid head off; its body (31 of 2688, 1/87) left to the stump |

The first new sheep run (-221350-slot1) failed only on its own expect line naming the copies
("sheep" alone - the two fleeces are copied too); the cut was as wanted. Fixed in the scenario.

**Regressions, the new DLL:** dismember-goblin PASS (-223017-slot2; "GoblinChest01": 10 of 615,
left to the stump), dismember-ogre PASS (-223137-slot2; "Ogre:0" 35 of 4530, left), dismember-limbs
PASS (-223302-slot2), dismember-one-a-swing PASS (-223444-slot2: the beggar's head cut, the human
beheading - no shape read for its share, an NPC). dismember-blade-corpse FAIL (-223621-slot2): the
low sweep meets the corpse's left arm first, the arm comes off and the swing takes nothing more -
the old DLL fails it the same way (-223830-slot2), one part a swing at work in an older scenario
(its expectations predate it), not this change. ctest: 304 of 304 passed, plain and under
ASan/UBSan (cut_skeleton_test: TestHeadBoneNames, TestMostlyOnPart, TestHeadCopy).

**Not covered:** xivilai, lich, spriggan, atronachs, spider daedra and the SI creatures were not
run (same path, read by pyffi only). The copy's taper at the neck (vertices partly on the neck
pulled to the head's origin) is seen only at harness distance; the headset decides. Head-slot
items the bone rule gives the body (the Chorrol helmet, the installed 9-bone hoods) still collapse
into the stump at an NPC's head cut (derived from the rule and pyffi, not run) - a rule by the item's slot would send them with the head; not
built, a decision for Nadi. The enemy bars still say "no head bone" for skull creatures
(EnemyHealth, not touched).

## 6. Unknowns that gated the build (answered 2026-10-30, below)

1. The Havok call that removes one constraint from the world, and how to
   find the neck's constraint on an actor's ragdoll (REA; the ragdoll
   grab's findings, GrabPhysics.h, are the nearest reading).
2. Whether an NPC's skinned shapes have their own `NiSkinInstance` per
   actor (Derived: the bone pointers point into that actor's skeleton, so
   they must; their vertex data is shared - a bandit's and Jauffre's `Hand`
   at one address, `worn-shapes.txt` 2026-10-25). Which head attachments
   are rigid is **measured** there: hair, ears, eyes, mouth, teeth, tongue
   and a Legion helmet are rigid shapes, so they go with `Bip01 Head` if it
   leaves (2.3 way 1); the face (`FaceGenFace`) is skinned to Head and
   Neck1. Beards and hoods not seen.
3. How to tell an axe from a mace (the model's name, the weapon's name, a
   list - none read).

**Read 2026-10-30 (all three answered; the full notes with file and line
citations in OBNG's decompile export are summarised here):**

1. **No neck body; one joint Head-Spine2 (Read, `_male/skeleton.nif` and
   `skeletonbeast.nif` via pyffi):** the `Bip01 Head` rigid body holds one
   `bhkRagdollConstraint(Head, Spine2)`. Found by: Head node -> collision
   object (0x0047FAC0) -> +0x10 the bhkRigidBody wrapper -> +0x10 its
   constraint list (inline first node: item +0x10, next +0x14; filled by
   LinkObject 0x008A50E0 through 0x008A46C0). On a bhkConstraint +0x08 is
   the hkConstraintInstance; on that +0x08 the owner (in a world), +0x10
   entity A, +0x14 entity B; an entity's +0x0C its bhk wrapper. **The
   removal (Read):** bhkConstraint vtable +0x60 = 0x008A0760, thiscall, no
   arguments, bool - GetWorld (vt+0x58), then bhkWorld::RemoveConstraint
   0x0088B600 (queued while the world is locked; hkWorld::removeConstraint
   0x008988F0 defers too). The engine removes single ragdoll joints this way
   itself (0x008A4BA0, 0x008A4D44-0x008A4D68) while the rest simulates.
   **Trap (Read + Derived):** the walker 0x008A5580(root, bool) swaps joints
   for fixed or malleable ones and later re-adds any joint not in the world
   (0x008A53E0; callers the knock state 0x006545E0, 0x006A3820, 0x004E0AB0,
   0x004E31E0) - so the cut must also unlink the joint from Head's list, or
   the head can snap back. Whether the Havok lock 0x00BA7B00 is needed:
   Unverified (both layers defer while locked; main thread derived safe).
   The vanilla grab is a mouse-spring action, no constraint call to reuse.
2. **Own NiSkinInstance per NPC: yes (Read).** The biped update 0x0047BC40
   clones each part's model per use (NiObject::Clone 0x00700610);
   NiSkinInstance::CreateClone 0x0072BFA0 makes a new instance and bone
   array (+0x14), sharing NiSkinData (+0x08) and NiSkinPartition (+0x0C);
   0x0047B090 rebinds the bones by name to the actor's skeleton. The FaceGen
   head's instance being a per-actor clone: Unverified.
3. **Axe or mace: the engine does not tell (Read)** - type +0x90 has only
   Blade/Blunt/Staff/Bow, no axe in the hit or equip sound names, editor ids
   not kept at runtime. Reachable: the model path (`[weap+0x34]`, GetModelPath
   0x00412AB0), the name (+0x28). Measured in Oblivion.esm: "axe" in the
   model path catches every vanilla axe; the name misses four (Shadowrend,
   Destarine's Cleaver, Perdition's Wrath, Defiler); seven enchanted vanilla
   axes are typed Blade. **Proposed:** an edge = Blade type, or "axe" in the
   model path (any type), plus INI lists of form ids to add or remove.

Not a gate any more: the vertex data. The cut by pointers reads no vertices,
so the open question of mesh-fitted-capsules-spec (whether NPCs' vertices
stay on the CPU) matters here only for fitted cap sizes.

## 7. Why not Deadly Reflex (Read, its readmes)

Version 6 (beta, 2010) cuts only through its own power attacks in slow
motion, which OBVR's swings by motion never play; it replaces the
first-person skeleton and animations OBVR's arms rely on; it needs NifSE,
whose state on xOBSE 22.13 I could not verify; it does not work with custom
bodies or robes. Sources in the OBNG file.

## 8. Cost and order

| Part | Size | Why |
|---|---|---|
| Reuse | - | the arm stump's pointer swap and its records, the capsules with their parts, the contact, `IsDead`, the co-save, GrabPhysics' Havok calls |
| Rule of section 1 | S | pure, a decision over plain values (the FrameLogic pattern) |
| The cut by pointers | M | the stump's technique on other shapes and on NPCs; the shared vertices; the rigid children |
| The free part | S-M with way 1, M without | way 1 needs one engine call; way 2 is more code |
| Blood, caps | S-M | assets or the engine's blood; open |
| Save and load | S | the co-save and the redo on 3D |
| Risk | - | the constraint call; NPCs' skins; head attachments; feel in the headset |
| Tests | M | pure flows of every rule and refusal; harness (below); the headset |

Order:

1. Read the three unknowns of section 6 with REA (small-medium, no game).
2. The rule's pure unit and its tests (small).
3. A corpse first: harness - kill a bandit, swing a blade through the
   corpse's neck, the head comes off, the body's neck closed; a slow swing
   or a mace cuts nothing; save and load keeps it.
4. The killing blow: harness - a neck hit that leaves health cuts nothing,
   the hit that kills cuts; an essential actor never.
5. The headset, then hands.

## 9. Tests (the FrameLogic pattern)

Pure, without the game: a lethal neck contact with a blade above the speed
cuts; the same below the speed, with a mace, on the torso, or not lethal
does not; an axe cuts; a contact older than the window does not count; an
essential actor never; a corpse cuts without a death; `CutKills` cuts
without a death; `Dismemberment=0` never. The swap: which bones go to which
node for a shape skinned to Head only, to Neck1 only, and to both; a shape
whose skin changed since its record is left alone.

Harness: the scenarios of section 8, with `Debug.CutTrace` lines and
pictures of the neck from both sides.

**Fixed 2026-11-03: the head's underside seen through.** In the headset the
cut head's underside stayed see-through. Measured [M] (dismember-corpse,
the new log line from the caps' vertex normals, NiGeometryData +0x20, under
their skin-to-bone): the zombie neck plug faces up the neck (the stump's cap
0.82 to 0.92 along the head bone's way up the neck - right for the stump),
so the same plug on the head faced into the head (-0.82 to -0.92 down the
neck) and showed its back from below. The head's cap now follows a node of
its own (`partCapSide`, as the hand's) and, when read facing into the head,
is turned half round about its centre (`FlippedCap`, DismemberLogic.h;
`CapFacing`, `CapFacingAlong`): placed, it reads 0.90 to 0.92 down the neck.
Log: "the caps' facing read - the stump's X up the neck ..., the head's Y down
it ... - turned over; placed, the head's Z down the neck". dismember_test
TestCapFacing, TestCapFlip; harness dismember-corpse, dismember-killing-blow,
dismember-hand PASS. Open: the hand's own cap is not read for its facing
(same plug, scaled); the headset.

**The cuts' bones have parents (2026-11-19).** The cuts' stand-in nodes (`bodySide`,
`headSide`, the caps' sides) were made with no parent, as the forearm stump's. The engine's
0x007E4960 reads a random skin bone's parent's world position unchecked, and crashed on the
stump's (docs/controls-spec.md, "Beta 9 reports", C). Both now come from game/FakeBone.h: a
stand-in parent beside each, at the bone's place (synced after `Place`). fake_bone_test.

## State-change audit (2026-11-28)

Checked against `D:/Modding/claude-md-state-changes.md` ("State changes without glitches or side
effects", P1-P8 and its verification section). Code read on origin/main 5214464; game/Dismember.cpp,
game/DismemberLogic.h and this spec are the same there as in the working copy, so the file:line
below hold for both. Nothing run. R = read, D = derived, G = guessed.

Findings:

1. **After a load the cut part shows on the body for a second, then pops off** (P1, P6). A
   remembered cut is made again only once the actor's 3D has stood for `kRedoAfterSeconds` =
   1.0 s (DismemberLogic.h:499, 815, 854-862; Dismember.cpp:782-840). Until then the corpse is
   drawn whole. Then the head or limb vanishes in one frame, with no push and no blood
   (`redo`). After a load or on walking back into the cell, a corpse in view shows its head and
   loses it a second later. [R the wait; D what is seen] Fix: from the first frame the 3D
   stands, hide the part's shapes (or collapse its bones) until the redo runs, or redo at the
   earliest frame the ragdoll is known to be built (measure that frame first).
2. **Shapes added after the cut wait up to half a second** (P4, P6). New shapes on a cut body
   (clothes changed, gear put on a corpse) are only re-pointed by the rescan every
   `kCutRescanSeconds` = 0.5 s (DismemberLogic.h:473-484; Dismember.cpp:929-941). Until then
   they are drawn on the uncut skeleton: the part's piece on the body, or stretched to where
   the part lies. [R the cadence; D the look] Fix: catch the new shape the frame it appears
   (a hash of the tree, as the first-person hide walk does, or the engine's equip on the actor)
   and re-point it in that frame.
3. **Complies: the cut itself happens in one frame** (P2). In `CutPartOff`
   (Dismember.cpp:665-757), the stand-in nodes are placed before the skins are re-pointed, the
   part is thrown, and the caps are attached and turned in the same call. The body loses the
   part and shows the stump in the same frame. [R; D that no frame lies between] Whether
   `AttachCap` loads a model from disk inside that frame was not read (stutter risk, G).
4. **Complies: when the 3D changes, a cut is forgotten cleanly** (P8). Its caps are culled in
   the same frame the cut is cleared (Dismember.cpp:914-926, `CullCaps`). If clothes are taken
   off, the cut is kept and its skins are read again that same frame (`CutFate::Reswap`). That
   fixes the recorded "stretch to the horizon" (line 719). [R]
5. **Complies: both eyes see the same cut** (VR note). `Place` runs once a frame before the
   render (Dismember.cpp:488-512, from `StepCuts`), and the dual pass's second render runs with
   the clock zeroed. [R; D]
6. **Complies: no slot is freed under a standing body.** Slots are never handed to another
   body while the first still uses them (lines 540-560 above, 128 slots). [R]

Not verified:
- Nothing run. No film-flicker or per-frame log over a cut, over a load with cut corpses in
  view, or over gear put on a cut corpse, so findings 1 and 2 are not measured.
- Not stressed: many cuts in one frame (several limbs off in one swing), and a load during a cut's first frames.

### 2026-11-30: the redo as soon as the part's joint is there (DIS-1), gear after a cut (DIS-2)

docs/flicker-inventory.md DIS-1 and DIS-2, branch flicker-render-1130. R = read, M = measured, D =
derived, G = guessed.

- **DIS-1, seen in play** [R]: Nadi's Windows log of 2026-11-29 (the game folder's OBVR.log) has
  two redos in play - FF00C1EE's and FF00C1FB's heads "cut again after its 3D came back" at
  log:17011 and log:17019, 2274 lines after the last load's end (log:14737), amid a fight. The
  other 35 redos of the three logs of 2026-11-28/29 (37 in all) ran during a loading screen. So a 3D built in
  play does show the wait; whether those two corpses were in view is not in the log.
- **Cause** [R]: `RedoFor` waited `kRedoAfterSeconds` (1.0 s) of the new 3D whatever came first -
  a stand-in for "the ragdoll built".
- **Fix**: the redo comes the first frame the part's ragdoll holds a joint the cut releases in the
  Havok world (`PartJointsInWorld`, game/CutJoints.h; the constraint instance's owner set), the
  second staying the latest wait for a part without such a joint (a goblin's head has none,
  2026-11-26). The redo's line says after how many frames and which rule fired.
- **Measured, Linux harness, 2026-11-30** [M]:
  - dismember-rebuild-in-view.txt (new: the cut corpse given new 3D in view with xOBSE's
    `{actor}.update3d`; disable/enable after a `prid` on its own line moved nothing - a prid does
    not carry to the next console line): "3D changed - its cut forgotten", then "cut again ...
    (its 3D stood 1 frame(s), 0.01 s: the part's joint in the Havok world)", PASS
    20261130-121701-slot2.
  - dismember-save-load: made again on its 3D's first frame during the load (0.20 s, the load's
    long frame), the caps' facing 0.90 as the second's redos read 0.90-0.98 in Nadi's log, PASS
    20261130-122232-slot3; dismember-load-same-cell PASS 20261130-121556-slot4.
  - The caps after an Update3D read their facing 0.27-0.28 whether the cut is made on the first
    frame (121701-slot2) or after the second (a build that waited for the head bone to stand
    where its parent's world transform and its local one put it, -122307-slot4: the head 0.00
    units but 0.497 of a matrix element turned off that place on every one of the 72 frames - the
    ragdoll turns the bone in the world, not through its local transform). So the facing is the
    rebuilt ragdoll's pose, not the moment of the cut; that check is not in the code.
- **DIS-2, not seen** [R]: none of the three logs of 2026-11-28/29 has a "skinned shape(s) drawn
  since the cut redirected" line - the rescan never found a shape drawn after a cut. Catching one
  the frame it appears needs a per-frame look at each standing cut's tree (the rescan's walk
  without its skin reads, every frame; not timed) or the engine's equip, an unknown address.
  Left open: S3, never seen; first step, time the walk.
