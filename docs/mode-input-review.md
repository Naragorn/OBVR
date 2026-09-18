# Mode and input review - 2026-09-10

The first review block is implemented as targeted changes, not a replacement of the
VR renderer. Keyboard/Gamepad + VR stays selected independently of camera perspective. Full motion
VR remains unfinished and disabled by default. No headset validation was performed for
these changes.

## Reproduced findings and corrections

| Finding | Cause read in the previous implementation | Correction |
| --- | --- | --- |
| Head motion can create a swing | HandSpeed compared positions transformed relative to the moving head | Compare raw controller positions in tracking space; reset samples on recenter |
| Overlay menus and interrupted tracking retain combat state | Swing ran before settingsMenuOpen handling; some branches reset the detector but retained the timed attack | CancelCombat clears detector, timer, prior sample and bow state; menus, missing right tracking, absent world and third person gate motion gameplay |
| Held input changes meaning across contexts | A menu trigger could immediately become attack/cast; mode/layout paths shared state without a release requirement | Per-hand resume gates require tracked neutral input after context changes, tracking loss and explicit reset |
| A bow reach remains armed after use | m_reachSpent was cleared before the condition that consumed m_reachArmed | Consume the arm before clearing the spent state |
| Partial Reset retained gamepad edges | Four gamepad edge fields were omitted | Reset now clears them as well |
| Camera forcing had distributed eligibility | The camera callback checked the mode/menus directly without world readiness | PlanHandSession centralizes selection and forcing; first-person forcing only in a loaded world outside both menu types |

Implementation evidence: src/vr/HandSession.h, src/vr/HandMode.cpp, and
src/camera/CameraHook.cpp (UpdateHandMode, strike dispatch, DoRecenter).
The original reproduction tests produced 15 failed checks before the initial fixes.
Tests then cover the new release requirement explicitly; older menu/gamepad tests now
provide a neutral sample before sending fresh input and a loaded-world fixture when
expecting gameplay controls.

## Behavior and limits

- Classic mouse/keyboard/gamepad play does not switch to Motion when changing perspective.
- The optional VR-controller gamepad path remains available. It now requires release of
  held controls after leaving menus; world controls require a loaded world.
- Motion controls are suspended outside first-person gameplay. Full VR now always forces first person in normal gameplay. The obsolete
  ForceFirstPerson INI key is ignored; game/menu views are exempt.
- Native menus use the engine menu flag; the legacy overlay has its separate flag.
  Both stop combat. Native menus still receive the normal game-menu pointer input.
- Recenter clears input/combat state and engine strike history. Held controller controls
  must return to neutral before becoming active again. Mouse/keyboard input is unaffected.
- Tracking-space speed removes the dependency on head orientation/translation. It is
  not body-motion compensation: physically moving the controller while walking can
  still contribute to a swing. Tracking-origin jumps other than our recenter path and
  noisy reacquisition require runtime assessment.

## Validation

Release DLL built successfully; all 53 CTest tests passed on 2026-09-10.
HandModeTest includes all 128 session-policy flag combinations, all 16 combat-eligibility
combinations, input contexts/neutral thresholds, both menu types, mode changes, right
controller loss, head tracking loss, world/perspective transitions, explicit reset,
invalid delta time, held attack cancellation, held-trigger rearming, a fresh bow reach,
and stationary-controller/head-movement regressions. Existing menu, pointer and gamepad
tests also pass. Logs: build-ci-tests/hand-review-tests.log and build-ci/hand-review-build.log.

The tests exercise pure decisions. They do not prove DirectInput release timing in the
running engine, correct hand/weapon bone placement, hit geometry, animation behavior,
SteamVR tracking-origin notifications, or comfort. Do not present this as a working full
VR port or as a complete architectural review of every subsystem.

## Next review block

Trace one first-person weapon from controller pose through bone placement, aim and
motion-hit geometry. Check that the rendered blade and collision segment describe the
same weapon pose and that a target is damaged once per swing. Then validate a small
runtime sequence: load, hands/weapon aligned, one deliberate strike, one hit, open a
menu mid-swing, resume without attack, lose/recover tracking, recenter. Defer additional
Alyx-style interactions until this sequence is verified. No full renderer refactor is
justified by the findings in this block.

Deployment 2026-09-10: the built DLL was installed with matching source/destination
hashes. Previous DLL: `build-ci/mode-review-backup-20260910-153103.dll`. Existing INI
and mode selection were preserved; the release package was regenerated.

## Follow-up: naming and weapon-path review, 2026-09-10

The user chose the labels "Keyboard/Gamepad + VR" and "Full VR". Both native and legacy
onboarding use them, and the settings toggle is called Full VR. Full VR remains marked
unfinished and unavailable in onboarding. First-person forcing is now mandatory in a
loaded world outside menus. Removed its configurable flag and menu row: 58 settings,
nine pages. Tests cover all 64 remaining camera policy combinations; an old
ForceFirstPerson=0 entry has no effect.

The next source review traced HandMode -> CameraHook strike dispatch -> MeleeHits and
HandMode -> CameraHook render placement -> HandBones. Findings that remain open:

1. **No shared rendered weapon pose.** HandBoneWorld applies a calibration rotation;
   BladeInWorld uses controller forward and game reach. Neither uses the equipped
   weapon mesh's actual hilt/tip. This proves different inputs, not the exact amount of
   visible misalignment for a particular NIF. We need the actual weapon attachment
   transform and a measured/model-defined blade axis before changing collision axes.
2. **Bone placement failure does not gate damage.** PinHandBone returns false when a
   bone/root/parent is missing, but the render caller discards that result. The separate
   strike path only requires a tracked hand, swing, valid player/weapon/camera; PinHands
   can be off while motion-hit dispatch remains enabled. Thus controller-driven damage
   can be calculated without a successfully controller-placed visible hand.
3. **Discrete rather than swept blade collision.** BladeStrikes checks the current
   base-to-tip segment against a scaled actor-bound sphere. StrikeByMotion has no prior
   blade pose. A target crossed between two frames may be missed. The ledger correctly
   limits one accepted hit per actor per swing but does not address temporal coverage.

Evidence: src/game/BonePin.h::HandBoneWorld, src/game/HandBones.cpp::PinHandBone,
src/game/MeleeHit.h::BladeInWorld/BladeStrikes/LedgerAdmits,
src/game/MeleeHits.cpp::StrikeByMotion, and the pin/strike call sites in CameraHook.cpp.
These are source findings, not observed in-game failures. No speculative calibration
or hit-radius adjustment was applied. Next implementation should publish one validated
weapon pose for rendering and collision, invalidate it on placement failure and lifecycle
boundaries, then add swept collision tests. This is a targeted weapon-pose refactor.


## Follow-up: validated rendered hand pose, 2026-09-10

Implemented the placement dependency from finding 2 and the shared calibrated input
from finding 1. BeforeFirstScenePass clears any prior publication, places the arms,
pins the right hand, and reads the resulting world transform back. PlacedHandMatches
requires position within 0.1 game unit and each rotation component within 0.001 of the
requested pose; non-finite mismatches fail closed. Only a successful placement during
an active motion swing publishes a MotionStrike. No damage is applied in this callback.

UpdateHandMode consumes the publication once per Present, including discarding it on
early returns. Current mode, pinning, tracking, menus and gameplay context can veto it.
StrikeByMotion also checks player, equipped weapon, first-person root and cell identity;
fists intentionally permit a null weapon. Recenter clears the publication explicitly.
A missing render callback or failed placement cannot reuse an older publication.

The segment follows the read-back hand pose and its calibrated X axis. Its length is
still the engine's weapon reach, not measured mesh hilt/tip geometry. This is a shared
HAND-pose foundation, not proof of an accurately aligned weapon collider. The placement
callback is currently installed on the DualPass render path; no placement means no
motion hits on other paths. Finding 3 (swept collision) remains open.

Evidence: CameraHook.cpp::BeforeFirstScenePass/UpdateHandMode/DoRecenter,
HandBones.cpp::PinHandBone, BonePin.h::PlacedHandMatches,
MeleeHit.h::BladeFromPlacedHand/RenderPoseSlot/SameMotionSource,
MeleeHits.cpp::CaptureMotionStrike/StrikeByMotion.

Validation: all 53 CTest tests and the Release DLL build passed. MeleeHitTest covers
calibrated direction, invalid reach/origin/axis, empty/consumed/cleared/vetoed/replaced
publications, all 16 source-identity combinations, fists and absent required identities.
BonePinTest covers readback match/tolerance, each position and rotation component
mismatch, and non-finite values. Logs: build-ci-tests/weapon-pose-tests.log and
build-ci/weapon-pose-build.log. These tests do not run the engine's transform update,
render callbacks or damage handler. Headset/engine validation remains outstanding.


## Follow-up: stale grab override, 2026-09-10

Source review found that UpdateHandMode's inactive-session early return skipped
SetGrabAtHand. AimAtSource retained g_grabWanted and g_grabDistanceUnits, so the later
vanilla grab hook could reuse a Full VR grab-distance override in Keyboard/Gamepad + VR
when gaze aim was active. UpdateHandMode now clears the override unconditionally before
any early return and republishes only the current result; recenter clears it immediately.
This clears OBVR's override, not the game's held object. No engine grab test was run;
this is a source-traced lifecycle correction, not an observed in-game reproduction.
Evidence: CameraHook.cpp::UpdateHandMode/DoRecenter and
AimAtSource.cpp::SetGrabAtHand/OBVR_AimSourceBeforeGrab.


## Follow-up: explicit aim source by mode, 2026-09-10

Previously CameraHook changed the aim angles to the hand while pose.wanted still
required AimFollowsGaze. Full VR therefore lost source hand aim when the classic gaze
toggle was disabled, and an invalid hand silently left gaze angles in the source pose.
PlanSourceAim now chooses None/Gaze/Hand explicitly: Full VR requires a valid hand and
first-person gameplay, independently of AimFollowsGaze. Classic retains its gaze and
third-person settings. Both require a headset, loaded world, source aiming enabled and
no native or legacy menu. AimAtSource=0 remains an explicit disable; this change does
not implement a hand-aware fallback when engine source hooks cannot be installed.

AimSourcePose records whether the cached pose came from a hand. RetainAimSource and
InvalidateObsoleteAimSource discard poses from the previous mode and suspended/lost
hands during Present; recenter clears cached source aim. Valid poses are still authored
by the camera pass. No engine timing or projectile direction was tested in a headset.

Evidence: FrameLogic.cpp::PlanSourceAim, CameraHook.cpp source aim block/UpdateHandMode/
DoRecenter, AimAtSource.h::RetainAimSource and AimAtSource.cpp setter/invalidation.
FrameLogicTest covers all 512 source-selection flag combinations and all 16 cached-pose
retention combinations, including classic gaze off with Full VR on, lost-hand refusal,
and switching back to classic. All 53 CTest tests and Release build pass; logs:
build-ci-tests/source-aim-tests.log and build-ci/source-aim-build.log.


## Follow-up: bounded swept reach-proxy collision, 2026-09-10

Finding 3 now has a continuous query for the existing reach proxy. SweepBlade moves
both endpoints linearly between adjacent accepted poses and tests their distance from
a stationary current actor-bound sphere. Current-frame contact is checked first. The
previous pose is single-use per Present too: no accepted render/contact eligibility
means no history for the next frame. CanSweepMotion also requires equal swing serial
and player/weapon/root/cell identities, plus 0 < dt <= 0.1 seconds. Recenter clears history.
A changed source or a long gap starts with discrete contact only, never a bridging sweep.
The existing once-per-target-per-swing ledger still gates the engine damage call.

Algorithm: for endpoints a(t), b(t), every point (1-u)a(t)+u b(t) has speed at most
V=max(|a1-a0|,|b1-b0|). Distance from a fixed centre to the segment cannot decrease
faster than V. Thus (distance-radius)/V is a conservative advance toward contact.
Calculations use doubles relative to the centre; input coordinates remain game floats.
A Hit has a sampled distance within radius + 0.001 game unit. It is a contact witness,
not necessarily the earliest impact time. Static separation returns Miss. Invalid data
returns Invalid; at most 64 advances are allowed, then Unresolved. Only Hit permits
swept damage. Invalid/unresolved queries log at most ten lines per session. The small
numerical tolerance is distinct from the configurable gameplay bound/pad.

Research: [Tang/Kim/Manocha, C2A, section III](http://gamma-web.iacs.umd.edu/papers/documents/articles/2009/tang09.pdf)
describes advancement using separation distance and a motion bound.
[Catto, Continuous Collision](https://box2d.org/files/ErinCatto_ContinuousCollision_GDC2013.pdf)
explains near-contact convergence limitations. The bounded failure behavior was checked
against [Bullet's implementation](https://github.com/bulletphysics/bullet3/blob/master/src/BulletCollision/NarrowPhaseCollision/btContinuousConvexCollision.cpp)
through Exa, DeepWiki and Context7 (/bulletphysics/bullet3). This implementation uses
our segment-distance query and the endpoint bound derived above; no Bullet code or
runtime dependency was added. DeepWiki's prose suggested special initial-overlap
handling; the retrieved actual code's velocity checks are more specific. OBVR explicitly
accepts initial overlap because this is a melee-contact query, not a physics TOI solver.

Tests: translated crossing missed by both discrete endpoints, reversed crossing,
stationary separation, initial/final overlap, zero-length segment/zero-radius target,
tangency, changing direction, invalid coordinates/radii, empty iteration budget and
hard-cap Unresolved, large world translation, an analytic translation grid, all contact
history gate combinations, source/serial/time discontinuities and once-per-swing ledger.
All 53 tests and Release build pass. Logs: build-ci-tests/blade-sweep-tests.log and
build-ci/blade-sweep-build.log.

Limits: linear endpoint interpolation can shorten a rotating segment; this does not
model a rigid angular arc, motion of the target during the interval, real mesh geometry,
or unobserved tracking movement. Near-tangent cases may remain Unresolved. The 100 ms
continuity threshold is an explicit engineering limit, not a measured comfort setting.
No engine/headset/performance validation was run. Actual weapon hilt/tip alignment is
still the next evidence needed before claiming visually accurate weapon collision.


## Follow-up: bone lookup depth and stale cache, 2026-09-10

FirstPersonHide's FindNamed, hiding and membership walks stopped after six levels.
A synthetic ten-level hand hierarchy reproduces the lookup refusal; no live Oblivion
hierarchy depth was measured. They now share WalkBoundedTree with 32 levels and 512
attempted nodes, including invalid children. The total budget bounds cycles and wide
graphs as well as depth. Lookup, safe membership checks, hiding and diagnostic traversal
use the same limits. Bounds are explicit resource limits, not a claim about every modded
skeleton; missing results still refuse placement.

HandBones additionally cached both a missing result and a found pointer until the root
changed. A model finishing construction or replacing descendants under the same root
would therefore not be searched again. PinHandBone now resolves the configured name
fresh before each placement. The remembered root/bone are for logging only; a detached
cached bone is not written through. This also honors a changed configured bone name.

The existing Debug.FirstPersonTreeProbe now logs parent identity, depth, local/world
position and scale, all three world axes and world bounds beside node names/classes.
It emits at most 200 nodes per snapshot, and can be re-armed by disabling then enabling
the probe (or changing/losing the root). The probe remains opt-in and Full-VR-only;
these are engine-tree snapshots taken from Present, not proof of final rendered mesh
vertices. Enable after drawing one known weapon, collect OBVR.log, then disable it.
Do not infer an actual blade hilt/tip from a whole-object bound sphere alone.

Evidence: BoundedTree.h, FirstPersonHide.cpp and HandBones.cpp. BoundedTreeTest covers
old-depth refusal/new-depth success, maximum depth/budget, null and invalid roots,
holes/siblings, absent targets, cycles, early matches, missing arrays, attachment changes
under a stable root, and probe re-arming. All 54 tests and Release build pass. Logs:
build-ci-tests/bone-tree-tests.log and build-ci/bone-tree-build.log. No engine/headset
validation, no measured traversal cost in the game, and no actual NIF-axis evidence yet.


## Follow-up: Full VR head/hand translation scale, 2026-09-10

Hand offsets use UnitsPerMetre while the camera formerly used optional positional
tracking and UnitsPerMetre * HeadMovementScale. Thus a 20 cm head movement at scale 1.25
adds 3.5 game units to a stationary hand at 70 units/metre; disabling camera translation
also breaks cancellation. HeadOffsetTest reproduces the amplified case mathematically.
PlanHeadTranslation now enables head translation at exactly UnitsPerMetre for Full VR.
Keyboard/Gamepad + VR keeps the configured enable/scale. Mode changes rebase positional
reference on the next valid sample, including a change during tracking loss; heading
reference is unchanged. No INI value is rewritten by this policy.

MaxLeanUnits remains respected. When capped, the camera no longer shares physical hand
translation, so MotionGameplayAllowed refuses gameplay and placement/source aim are
also gated. Motion input context changes require release before resuming. Controller
menu navigation stays available for recentering; the HMD is not marked untracked simply
because it reached the limit. Recenter clears the limit state. This does not implement
player-capsule roomscale movement or collision-aware leaning.

Tests cover mode/setting combinations, deferred/one-shot rebasing, clamp boundaries,
stationary hand invariance across translated/rotated head and reference/game frames,
all 32 gameplay eligibility combinations, combat interruption at the limit and menu
navigation while limited. All 54 tests and Release build passed before the final menu
regression was added; final re-run is recorded in head-hand-scale logs. No headset run.
Evidence: HeadOffset.h, HeadTracker.cpp, HandSession.h, HandMode.cpp and CameraHook.cpp.


## Real-engine follow-up: camera space, wrist skin and culling, 2026-09-10

The autonomous suite has now exercised actual engine/render code with synthetic
tracked input; earlier "no engine run" notes above describe the earlier review.
It found three concrete defects that pure pose tests had not established:

- Hand placement used the skeleton-root parent at the origin as its world camera.
  PinHandBone now receives the actual cyclopean render camera; 20 cm head translation
  keeps a stationary controller hand fixed in player-relative world space.
- The visible Hand mesh also uses Forearm and ForearmTwist weights. Moving only
  Hand stretched the wrist. Moving the verified forearm group preserves skinning
  and animated local transforms while solving the child's exact controller pose.
  Overrides restore only unchanged owned components and revalidate tree membership.
- Updating the bone subtree left the separate skinned geometry's world bound stale.
  At 90-degree yaw both hands disappeared. RefreshFirstPersonGeometry updates the
  actual engine skin bounds after both hands are placed; parent bounds propagate.

The suite includes red/green runs for both wrist length and bound containment.
Latest schema5 run 20260910-220622-808 passed ten cases with twenty eye captures;
56 CTest targets and Python/PowerShell harness tests pass. Source/binary evidence,
exact artifact directories, fixture-specific limits and untested flows are in
[vr-test-suite.md](vr-test-suite.md). This validates floating vanilla hands for
these replay cases, not full arm IK, equipped weapon geometry or physical controls.
