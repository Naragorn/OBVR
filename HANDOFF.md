# OBVR — handover document

## Per-tree leaf batch fix — 2026-09-16

Leaf orientation was incorrectly updated only for the FIRST tree in the optimized
leaf renderer. Added signature-checked wrappers at 007F8B51/007F8C66, which supply
the current world transform, alongside the existing initial hook at 007F16CF.
Matched old/new Hawkhaven replays reproduce missing foliage with the old hook
and visible crowns with the fix (both eyes, especially views 4/5 and 14/15).
59/59 CTest targets pass; new leaf_batch target has 1,768 checks.
See docs/leaf-batch-fix.md for exact binary evidence, artifacts and limitations.
Full engine suite is not green: physical controller bindings unavailable.
Additional A/B runs are bounded diagnostics, not full-suite passes.
The next acceptance step is the user's physical HMD edge test.
## Index wrist placement, HUD controls and armed menus — 2026-09-12

Supersedes earlier statements that hands remain visible in menus, that the HUD
is always on the right, and that Index pitch defaults to -60 degrees.

- User confirms the native Index laser is correct at `IndexPointerPitch=0`.
  Default is now 0; laser attachment math is unchanged in this update.
- Index skeletal actions read model-space bone 1 (wrist), WithController range,
  and the pose of the same skeletal action. The wrist is composed once into
  tracking space, then converted into the existing game hand position. Raw
  controller and laser poses stay separate. Missing/inactive/invalid/distant
  skeletal data falls back to the old raw-controller position. Game wrist bone
  rotation still uses existing per-hand calibration; this is not finger retargeting
  or proof of exact anatomical/mesh alignment for every hand size.
- Real-input startup probe `20260912-170718-707` logged controller-local wrist
  offsets left (-0.0428,0.0374,0.1630) m and right (0.0487,0.0347,0.1565) m.
  Both native tip attachments and 0-degree calibration also remained active.
  The replay-disabled 25-second probe intentionally times out; it is not a full
  suite pass. Its log is separate from the replay integration report.
- `[Hands] WristHudWidth` default and installed value are now 0.50 m. Native
  settings expose width 0.10–1.00 m in 0.05 m steps and independent `HudOnRight`
  (1=right, 0=left). `HandMode` gates on tracking of the selected hand and the
  compositor uses that hand's device. Existing `MenuOnRight` is independent.
- Menu hide policy now includes the Hand/Hands/Arms meshes and both hand-bone
  subtrees alongside weapon attachments. Opening-input suppression also covers
  the frozen last gameplay image. Closing restores only OBVR-owned hide flags.
- Ready/sheath input previously coexisted with held attack, cast and block.
  `ReadyCombatGate` suppresses combat from right-stick press through release,
  until combat triggers/block gesture return to neutral. This prevents a held
  combat action from opposing or undoing a draw/sheath request. The right stick
  still fires on release to distinguish the two-stick OBVR chord. This corrects
  that concrete conflict; not every cause of the user's intermittent symptom is
  proven by a single successful roundtrip.
- Schema 15 independently requires hand and weapon hidden-state evidence in
  inventory/pause, and both restored after closing. Replay now holds the left
  hand in a blocking posture during sheath/draw. Pure tests cover HUD side and
  tracking/context combinations, combat gate states, wrist availability, invalid
  positions/matrices, rotation and fallback. Native setting save/failure/bounds
  tests automatically include the new setting. 58/58 CTest targets pass.

Evidence: [Valve skeletal API](https://github.com/ValveSoftware/openvr/wiki/SteamVR-Skeletal-Input),
[Valve skeleton input spaces](https://valvesoftware.github.io/steamvr_unity_plugin/articles/Skeleton-Input.html),
local retrieved `build-ci/openvr_capi_review.h` (IVRInput_011 slots 9/19, model=0,
WithController=0), and installed Index input profile. DeepWiki's prose mistakenly
called model-space output parent-relative; the official API's model-space definition
is used, so no extra root transform is multiplied into the wrist.

Backups: `build-ci/OBVR-before-hand-hud.dll`, `build-ci/OBVR-before-hand-hud.ini`,
`build-ci/input-before-hand-wrist/`, `build-ci/user-hand-hud-ready-20260912.log`.


Delivered build validation: **58/58 CTest targets PASS**; native input/XML assets,
report-parser failure flows and runner syntax/INI flows PASS. Schema-15 real-engine
run `build-ci/vr-tests/20260912-170834-479/` **PASS**: all ten hand/stereo cases,
ten controller roundtrips, live bindings, reload recovery, twenty journal tabs
and 105 entry hovers. Inventory/pause/OBVR logs show `handHidden=1` and
`weaponHidden=1`, followed by both 0 when closed. Sheath and draw succeed with
left-hand block posture. The fixture has fists; equipped sword/gauntlet meshes
and subjective real-hand alignment remain visual acceptance work.

Installed + packaged DLL SHA256:
`786CBD3AE5F893C2DA60F05C3FDD5F90A689D1D2FC43FE22C55C73B3EDBF471D`.
Package: `build-ci/native-package/OBVR-0.1.3.zip`. Installed input bindings updated;
installed INI changes only HUD width to 0.50 and adds HudOnRight=1. The user's
IndexPointerPitch=0 stays intact. Both temporary test INIs were restored exactly;
no Oblivion process remains. The suite deliberately tests 0.35 m HUD restoration
as a non-default width; installed gameplay resumes at 0.50 m.

## Reload recovery, journal laser checks and Index tip — 2026-09-12

This status supersedes older startup-only perspective and ray-origin descriptions.

- Full VR re-arms its one-shot first-person selection after each successful xOBSE
  PostLoadGame notification. The previous gate stayed consumed after death/reload.
  Failed loads do not reset it; normal mod-driven camera changes remain untouched.
  `src/vr/HandSession.h` holds the decision, `NativeMenuPrototype.cpp` receives the
  notification. The engine regression reloads the isolated fixture, seeds third
  person, then checks that production code restores first person. It does not
  simulate the complete combat/death sequence.
- A right-wrist menu already displayed its laser from the left controller, but
  the click state still started on the right: the first left trigger was swallowed
  as a hand transfer. `HandMode.cpp` now selects the fixed wrist pointer before
  trigger arbitration. World-menu hand transfer retains its release guard.
- `HudLayer::Submit` synchronizes the compositor width on each capture. Runtime
  readback verifies 0.70 m menus and restoration to 0.35 m HUD in the suite.
  This hardens placement transitions; it does not prove every reported physical
  misalignment has been reproduced or eliminated.
- Index pointers now use IVRRenderModels' controller-local `tip` attachment, with
  the existing action-pose fallback. This avoids reconstructing a relative origin
  from separately sampled absolute poses. Calibration remains adjustable; raw
  controller/skeleton transforms do not change. A real-input startup probe
  (`build-ci/vr-tests/20260912-150420-624/OBVR.log`) read right
  (-0.006,-0.015,0.020) m and left (+0.006,-0.015,0.020) m; the user's current
  -20-degree calibration was preserved. Exact visual SteamVR Home parity remains
  unverified. That bounded, replay-disabled probe intentionally times out and is
  not a passing replay-suite run.
- Schema 14 checks all 20 journal tabs (Stats, Inventory, Magic, Map) for hover
  and trigger selection through the production laser/input path. It checks up to
  ten visible target entries per tab, before and after a scroll attempt; empty
  lists are counted explicitly and overflow fails. Text targets use rendered
  bounds, not the unused parts of their XML layout rectangle. Entry activation,
  actual scroll displacement and all context-specific menus are still not covered.
  The report records these limitations rather than claiming complete menu coverage.
- The new pure `menu_ray` matrix covers menu policy IDs, both pointer hands,
  wrist/world placement, modes, aspect ratios, yaw and trigger release. Engine
  probes separately inspect actual hovered Tile ancestry. Synthetic wrist overlays
  use the HMD as a device reference: these tests do not prove physical panel/hand
  alignment in the headset.
- Foliage edge loss remains unresolved. User now identifies the middle save,
  `Save 2 - Amy - Hawkhaven, Level 1, Playing Time 00.08.59.ess`, and the left
  image edge as the trigger. Leaf audit now counts calls as well as identities;
  equal setup counts do not establish correct pixels or per-tree culling. Do not
  ship a broad culling bypass or report the existing orientation fix as an edge fix.

Evidence: [xOBSE PluginAPI](https://github.com/llde/xOBSE/blob/5078a1dc/obse/obse/PluginAPI.h)
(PostLoadGame=8 passes success in the pointer value),
[xOBSE Tile layouts](https://github.com/llde/xOBSE/blob/master/obse/obse/GameTiles.h),
[Valve render-model attachments](https://valvesoftware.github.io/steamvr_unity_plugin/articles/Render-Models.html),
[OpenVR C ABI](https://github.com/ValveSoftware/openvr/blob/master/headers/openvr_capi.h).
Local retrieved references: `build-ci/GameTiles-review.h`, `build-ci/GameTiles-review.cpp`,
`build-ci/openvr_capi_review.h`. Production decisions and tests are in the source paths above.

Validation: 58/58 CTest targets, report-parser missing/duplicate/failed/empty-list
flows and runner syntax/INI flows pass. Engine run `20260912-145506-340` passes
with 20 tabs and 108 entry hovers; middle-save run `20260912-150150-955` passes
with 20 tabs and 106 entry hovers (Map has no eligible entries). Both restore
both INIs and stop only the owned OBSE child. Earlier runs exposed test defects
(wrong active-Tile field, reload wait continuing into menus, text target centers)
that were corrected; some runs lacked live controller bindings and correctly failed.
One earlier startup stopped during OpenVR initialization; its cause is unverified.
User gameplay evidence was preserved at `build-ci/user-edge-foliage-20260912.log`;
pre-change DLL backup: `build-ci/OBVR-before-reload-menu.dll`.


Final delivered DLL SHA256:
`7E10615E3BDECEF044F1B48E7530F3A9A78D6B8F4259015B925AEDD60C746538`.
Build and installed DLL hashes match; package: `build-ci/native-package/OBVR-0.1.3.zip`.
The final diagnostic run `20260912-150729-985` completed all synthetic engine,
reload and journal checks, but its overall result is FAIL because live controller
bindings were unavailable. The prior middle-save run `20260912-150510-563` was
PASS; the only later C++ change adds tighter foliage sweep headings and captures
at frames 0, 1, 5 and 20 after each step. Inspected left/right edge views retained
foliage; the user's disappearance was not reproduced. All 64 diagnostic images
were captured, but were not exhaustively visually adjudicated. Both INIs restored.
Do not describe this as an overall green final runtime run or a foliage fix.

## Menu weapon visibility and follow-up diagnostics — 2026-09-12

This entry supersedes the earlier -30-degree calibration and validation status below.

- User confirms NPC dialogue placement works. User still reports left-eye foliage
  loss when moving horizontally right, a main-menu sneak icon and an Index ray
  pointing too high. These are not all visually resolved by this build.
- Full VR hides first-person `Weapon`, `SideWeapon` and `BackWeapon` attachment
  subtrees during menus, including the controller opening intent before the last
  gameplay render. Closing restores OBVR-owned visibility flags. Hands remain visible.
  Decisions live in `src/vr/HandSession.h` and `src/game/NodeNameList.h`;
  `CameraHook.cpp` applies them. All 32 mode/world/POV/menu/opening combinations
  are tested. Engine tests read back the Weapon node hidden in inventory/pause
  and restored after closing. The fixture has fists: an equipped sword's final
  raster appearance, and menus opened by keyboard/mods, still need visual acceptance.
- `InterfaceRenderHook.cpp` disables the vanilla HUDReticle source immediately
  before out-of-world/main-menu UI rendering. This supplements overlay suppression.
  Schema 13 distinguishes absent (-2), unreadable (-1), hidden (0), visible (1)
  source state. Only absent/hidden pass. Fresh startup has no reticle node;
  returning to the main menu after gameplay is not yet covered, so this does not
  prove the user's remaining sneak icon is gone.
- Index calibration is now **-60 degrees**, adjustable live in **Hands → Index
  pointer pitch**, range -90..90 in 5-degree steps (59 settings total). The user's
  previous log proved /pose/tip was valid and -30 already applied. This adds another
  30 degrees downward in response to the report; physical SteamVR parity remains
  unmeasured. Grip/hand skeleton poses are unchanged. The installed SteamVR Index
  render-model JSON has tip rotate_xyz [-40,5,0] for right and [-40,-5,0] for left;
  these values alone do not establish dashboard-ray alignment. Evidence:
  `C:/Steam/steamapps/common/SteamVR/drivers/indexcontroller/resources/rendermodels/`.
- Foliage orientation is user-confirmed stable. No speculative new culling fix:
  bounded `LeafAudit` compares leaf-setup transform identities across the eye pair.
  The new runtime sweep requests tracking-X 0/+1m at four head headings, with paired
  captures. Head offset limits still apply. Both eyes submitted matching setup
  identities; inspected tree views 6/7 retained foliage in both eyes. This measures
  setup participation, not pixel correctness, and did not reproduce the user's loss.

Validation: **57/57 CTest targets pass**, report-parser failure paths and runner
syntax/INI flows pass. Schema-13 engine run `20260912-114241-404` **PASS** via
`obse_loader.exe`, using an isolated copy of the user's autosave. Ten hand/stereo
cases, ten button checks, startup navigation, reticle absence, weapon-node hide/restore
and compositor placement readback pass. Runner restored both INIs and closed its
owned process. Earlier run `20260912-113931-718` failed because the first readback
conflated absent and unreadable reticles; explicit absence handling fixed the test.

Built and installed DLL SHA256:
`33232E3310E01EFFAD08F145384A2EA2E0C4EDEB87355B6A35DED21DD4469A05`.
Artifacts: `build-ci/vr-tests/20260912-114241-404/` (report, log, stereo captures).
Backups: `build-ci/OBVR-before-menu-leaf-review.dll` and
`build-ci/OBVR-before-index-pitch-60.ini`. The installed INI changes only the old
-30 pitch to -60; other user preferences survive the suite.

Next: reproduce the left-eye loss with the user's actual head trajectory while
correlating leaf-setup audit and paired pixels; test return-to-main sneak icon;
physically calibrate the Index ray using the live setting. Do not treat synthetic
pose tests as verification of those three perceptual symptoms.


## Placement, Index ray and leaf stability — 2026-09-12

This section supersedes the placement/foliage status in the older entries below.

- `HudLayer::Submit` now invalidates the room anchor when leaving a wrist.
  Previously wrist submission set `m_anchorValid=true` without updating the room
  pose; `PlaceInRoom` then reused it and skipped the OpenVR absolute-transform call.
  The old pause test only checked the intention, so it missed this renderer bug.
- Menu context now comes from `TopVisibleMenuId`, not the cursor's active menu.
  Inventory may use the wrist; dialogue/pause/options use the classic world panel.
  Independent `HUD: wrist / classic` and `Menus: wrist / classic` switches persist
  `Hands.WristHud` and `Hands.WristMenu`. Off follows the classic render settings.
- Wrist HUD and lifted reticle now require loaded gameplay. Main-menu/menu state
  suppresses the reticle independently of `ShowMenus`; stale HUD overlays are hidden.
- `Hands.IndexPointerPitch=-30` adjusts Index (`knuckles`) aim orientation and the
  matching compositor-relative ray, leaving grip/hand bones alone. Range -90..90;
  invalid/out-of-range values skip correction. Zero restores the runtime pose.
  The default is a user-reported approximate correction, not measured SteamVR parity.
- `Render.StableLeafBillboards=1`: a signature-checked leaf-only call hook derives
  right/up from character-to-tree XY displacement and world up. Current camera must
  equal the world SceneGraph camera. Both eyes use the same character position;
  head orientation and leaning do not enter this calculation. No wind clock,
  camera matrices, particles or generic billboard nodes are modified. Disable
  this option for comparison. See `docs/render-artifacts-review.md` for evidence.

Validation: 57 CTest targets pass; parser failure cases and runner INI-flow tests
pass. The initial engine run `20260912-110129-287` passed ten hand/stereo cases,
ten button checks and startup navigation. It read back pause `overlayType=0`
(absolute), but did not establish an actual preceding device-relative attachment.
Schema 12 therefore adds strict inventory=1 / pause=0 compositor readback. Replay
uses HMD device 0 as an explicitly logged synthetic wrist reference, allowing this
transition to be exercised without a tracked Index. Live action-binding availability
is checked independently; synthetic poses never establish physical ray alignment.
Final validation and delivery: schema-12 run `20260912-110909-813` **PASS** on
DLL SHA256 `15B742082644331AAAAD24F8666EE6018A6C3F0976AB02E10EF71107629BE044`.
Ten hand/stereo cases, ten button roundtrip checks, onboarding/main-menu input and
live action-binding availability passed. Compositor readback: inventory=1,
pause=0, back to wrist HUD=1. Synthetic wrists use the logged HMD reference;
this is not a physical Index ray/pose test. The final corrected leaf hook executed
on the main camera. Both INIs were restored and the runner's game process closed.
Installed DLL matches the build; existing INI values preserved, only absent
`IndexPointerPitch=-30` and `StableLeafBillboards=1` added. Backups:
`build-ci/OBVR-before-placement-leaves.dll` and `.ini`. Release package:
`build-ci/native-package/OBVR-0.1.3.zip`. Physical visual checks listed above remain open.


Not yet visually verified: NPC dialogue placement, the main-menu sneak icon in the
HMD, physical Index ray alignment, and leaf appearance during head motion/LOD/wind.
HDR-off nearly eliminating shimmer is user evidence; the HDR pass responsible is
still unidentified. No HDR fix is claimed.

## Separate modes and menu roundtrips — 2026-09-12

Final installed/package DLL SHA256:
`DAF2E241D226F94FEF03594CB0A19562175C5274F9B6993BA8FC671A915C4700`.
57 CTest targets PASS. Schema 11 final engine run `20260912-103534-524`:
all ten hand/stereo cases and ten button assertions PASS, including OBVR open/close
and pause off-wrist. Initial POV was changed exactly once by production startup code.
Onboarding and main-menu laser/navigation checks also PASS in that final run.
The previous schema 11 run `20260912-103345-234` additionally failed main-menu
navigation/accept; window automation detected foreign input then. The clean repeat
passed those assertions; external interference is suspected, not proven.
Overall report remains FAIL: live controller bindings were unavailable. Do not
report a full hardware pass. Both INIs restored; game closed by its owned runner.
Package: `build-ci/native-package/OBVR-0.1.3.zip`. Earlier schema 10 run
`20260912-102852-190` also passed its ten cases/eight button assertions but had the
same missing-bindings failure. No foliage/HDR patch shipped; sword and NPC dialogue
visual checks remain outside the fists-only automated fixture.

Current behavior supersedes the perspective-switching sections below. Choose
Keyboard/Gamepad + VR or Full VR in the main-menu onboarding. Full VR selects
first person once at the first controllable world entry; returning to the main
menu re-arms that decision. Loads, cell transitions and mod-driven camera scenes
do not. Left B opens/closes inventory and never changes POV. Left stick click
also opens/closes inventory; right stick click draws/sheathes the weapon; right B
opens/closes pause; both stick clicks open/close OBVR. A/trigger/grip/stick movement
retain their existing actions. First-person motion is suspended during externally
selected third-person scenes, with the existing gaze/controller fallback.

Only inventory/stat/magic/map/quick-key pages may use the wrist. Dialogue, pause,
options and unknown/mod menus use the existing classic world quad and laser input.
First-person Scb subtrees are hidden independently of HideArms, reasserted after
animation, and restored on leaving motion mode. Node naming evidence:
https://cs.uesp.net/wiki/NifSkope_Comprehensive_Guide (Scabbards).
The current test save has fists, so sword-scabbard disappearance and NPC-dialogue
visual placement still require a matching fixture or physical headset check.

Suite schema 11 requires same-button B inventory, stick inventory, pause, weapon
and OBVR open/close pairs. Pause also asserts no wrist placement. Pure tests cover
both POVs, held/released inputs, chord suppression, all menu IDs, startup-policy
lifecycle and the scabbard filter. No live controller input is fabricated as proof
of connected hardware. See docs/render-artifacts-review.md for foliage/HDR.


## Unified Full VR controls — 2026-09-11

Everyday inputs now stay identical across first/third person. The third-person
planner is separate from the unchanged classic Keyboard/Gamepad + VR layout.
57 CTest targets passed, including 1,024 button/tracking cases, 1,280 common-action
cases and actual HandMode stick-release/vertical-axis checks in both perspectives.
Release DLL built, packaged and installed; installed SHA256 verified:
`F1C2DF6513A7EB7849AE34B93941BFC8678235B2D61AAC7AAF03C9D0DEE5F564`.
Previous DLL backed up under `build-ci/unified-controls-backup-*`; installed INI
values were preserved. No new in-engine replay or physical headset test
was run for this mapping change; the schema 9 run below belongs to the earlier build.


## Perspective-aware Full VR — earlier build, 2026-09-11

Final installed/package build: SHA256
`656149F0A85587B3EB99C575E4D5EA9FACE62C2081DEE75A8ACC51CEC7BC5192`.
Schema 9 run `20260911-095742-745` PASS: ten hand/stereo cases and all eight
controller roundtrips, including third/first perspective. 57 CTest targets PASS.
Runner restored both INIs. Package: `build-ci/native-package/OBVR-0.1.3.zip`.
Initial run `20260911-095425-193` lacked all three native menu XML assets in the
installed Data/Menus directory and was terminated; project XML assets were restored.
Run `20260911-095552-111` exposed that the fixture was saved in third person; its
perspective/menu roundtrips passed, but first-person-only baseline assumptions failed.
Test preparation now switches via B; no forced camera mutation was added to gameplay.
Actual free-play gaze aiming and physical buttons after this refactor have not been
manually headset-tested; runtime perspective/hand-state assertions and pure parity
checks are the evidence. The old mode alone no longer changes saved perspective.

This supersedes earlier mandatory-first-person statements. Full VR is the selected
experience; `MotionPerspective(selected, thirdPerson)` determines the active behavior.
Nothing forces the camera back to first person. Left B toggles POV during gameplay,
using the poll-consumed input mailbox. In an open game menu it still closes/backtracks.

| Behavior | Full VR first person | Full VR third person |
|---|---|---|
| Controls | Motion mapping | Shared everyday controls, button combat |
| Aim / reticle / activation | Index tip pose | Same gaze policy and head reticle as classic third person |
| Hand bones / gestures / motion hits | Active | Off; no hand-controlled grab override |
| Head translation | Motion profile | Classic profile; reference rebased when profile changes |
| Menu placement | Configured wrist/floating | Same floating/classic controller-menu path |
| Open inventory | Left stick click (F1) | Left stick click (F1) |

Full VR shares everyday controls across perspectives: either A activates, right
stick up jumps/down sneaks, right stick click readies/sheathes the weapon, left
stick click opens inventory (F1), left B switches POV, right B is Escape. Trackpad
clicks have no gameplay action in Full VR. Third-person combat retains right trigger
attack, left trigger block, right grip cast and left grip grab. First person retains
motion attacks/blocking, left trigger cast and either grip grab.
Full VR third-person controls work even with ControllerMenus=0 or GamepadLayout=0;
those optional switches retain their classic-mode meaning. Held inputs must return
to neutral across perspective boundaries before new gameplay actions can fire.

Centralized policy is applied to input selection, source aim, activation ray ownership,
reticle placement, head translation and skeletal/combat gates. Config.h handTracking
and hands.enabled remain selected-mode flags and must not be used alone as proof
that motion gameplay is currently active. No new INI mode setting is needed.

Tests: 1,024 third-person button/tracking combinations plus 1,280 common-action
combinations (deadzone boundaries and ignored trackpads), stick-release and
vertical-stick integration checks, all session flag combinations,
both held-trigger transition directions, POV edges and mailbox preservation. Schema 9
adds mandatory third-person/first-person roundtrip assertions (including absence/
presence of hand placement) alongside inventory, pause and weapon roundtrips. The
Hawkhaven fixture was saved in third person; its preparation now explicitly presses
left B before the existing first-person hand tests, instead of relying on the removed
runtime forcing. Initial third-person gameplay is retained before that test input.


## Menu buttons, weapon toggle and Full VR aiming — 2026-09-11

Final validation: `20260911-094535-946`, schema 8 **PASS**: 10 world/hand/stereo
cases plus all six input roundtrips. The first expanded run `20260911-094044-609`
also passed before the additional activation-ray correction. 57 CTest targets pass.
Final installed and packaged DLL SHA256:
`698D4F65CBF9D9328C933B152DAA9E9CA6ED7F8F6CE7CF9C39BA391FBE2ED172`.
Runner confirms both INIs restored. Final log shows the Full VR activation hook
executing. Crosshair tip transform and world-ray basis changes have pure tests;
real target/reticle intersection and physical grip pose have not been measured yet.
Package: `build-ci/native-package/OBVR-0.1.3.zip`.

Root causes read from production code:
- The one-packet native input mailbox rejected a new B/navigation edge while an
  older neutral packet was pending. Compatible packets now merge action edges;
  later neutral frames cannot erase them, and pending click coordinates are retained.
- Weapon-ready/quick-menu/B toggles used a single render-frame Windows key pulse.
  They now enter a main-loop mailbox and xOBSE TapKey, consumed at the game input poll.
- Tab/Escape were sent through MenuHoldKey's buffered text-key path. They now use
  TapKey's current-key-state path; buffered Return remains for menu confirmation.
  Source evidence: [xOBSE Commands_Input.cpp](https://github.com/llde/xOBSE/blob/5078a1dc/obse/obse/Commands_Input.cpp)
  and [Hooks_Input.cpp](https://github.com/llde/xOBSE/blob/5078a1dc/obse/obse/Hooks_Input.cpp).
  SetTap sets kStateTap; InputPollFakeHandle consumes/clears it after publishing
  CurrentKeyState. This avoids guessing a longer Windows key-hold duration.
- Gameplay aim, grabbing and CrosshairLayer still used raw controller -Z even though
  menu rays already used /pose/tip. All now use the calibrated tip direction; the
  reticle composes the same controller-relative tip transform, refreshed every frame.
  Bone rotations remain raw tracking plus skeletal calibration.
- WorldPickOverrideWanted was third-person-only. Full VR now supplies its pointer
  direction to the first-person activation/HUDInfo ray as well. Classic behavior
  stays unchanged. No hand means no stale motion pick and no head-fallback reticle.

The user's preserved log `build-ci/user-menu-weapon-20260911.log` records BOTH live
Index tip poses valid. This supersedes the earlier test-run uncertainty about right
pose availability. Physical weapon-model alignment and near-field parallax are still
unverified: the reticle is controller-relative but the engine activation/projectile
origin remains the existing player-safe origin. Direction agreement alone does not
prove exact close-range object alignment.

Schema 8 adds six mandatory real-engine roundtrips after the ten existing stereo/
hand cases: inventory open/close, pause open/close, weapon sheath/draw, driven by
synthetic B and physical-stick-click action values through the production reader.
The report rejects any missing/failed/duplicate check; no CloseAllMenus, forced
weapon state or direct menu callbacks are used as test substitutes.

Next priorities: (1) target fixture proving visible reticle, activation target and
projectile hit alignment, including close-range origin/parallax; (2) per-weapon hand
alignment and sword/bow tests; (3) physical object grabbing; (4) actual character
fingertip/menu contact and drag. TouchMenus is still a controller-tip prototype.
These are targeted input/aim/interaction boundaries; a full rewrite is not justified
by the bugs identified here.


## Full VR remapping — 2026-09-11

Runtime regression `20260911-092610-621`: schema 7 PASS, startup plus ten world
cases; both INIs restored by the runner. After this run only two header comments
were edited, requiring a rebuild for the package freshness guard. No logic changed.
Final installed/package DLL SHA256:
`81B090B938A1A373ED1699C318D4A6C49FC17FF8532653D6C745AF854410B23A`.
Installed INI mapping comments were updated afterward without changing settings.
Package: `build-ci/native-package/OBVR-0.1.3.zip`. This engine replay does not exercise
physical jump/sneak or a grabbed object; those new paths have pure logic tests only.

Right stick Y now supplies jump above StickDeadZone and sneak below its negative.
Horizontal turn is independent; menu navigation/scroll retains the vertical axis.
Both A buttons activate; both grips grab. Grab distance AND aim now come from the
selected grip hand, independently of the right-hand weapon aim. Simultaneous grips
select right; releasing right transfers to a still-held tracked left grip. This is
still one vanilla target/spring, not two independently held physical objects.

Index system click cannot be assigned as requested through the supported app input
API. Valve's [Reserved input sources](https://github.com/ValveSoftware/openvr/blob/master/docs/Driver_API_Documentation.md#reserved-input-sources)
states: "The value of this component will not be available to applications."
Older issue 838 workarounds concern legacy input/dashboard configuration; current
canonical documentation is the basis here. Esc remains right B; SteamVR configuration
was not modified. Other mappings remain unchanged, including the classic gamepad mode.

57 CTest targets pass, including 896 planner combinations across validity, both A/grips,
menu mode and deadzone boundaries, all 16 grab ownership combinations with actual
HandMode pose/distance selection, release, vertical input routing and transition gates.
Real physical object holding and the new jump/sneak bindings were not manually tested.


## Controller fixes and current mapping — 2026-09-11

Validation of the installed build: `20260911-091158-357`, schema 7 PASS,
all ten world cases and startup checks; 57 CTest targets PASS. DLL/package SHA256:
`37C2B432834B5D2702414871B4857A917E594667CBEE4D957A72476C840D937B`.
The earlier `20260911-090811-137` failed weapon-ready assertions without foreground
focus; `20260911-090920-542` passed with focus. Final run also focused explicitly.
Both runner INIs restored byte-for-byte; afterward only the new TouchMenus=0 entry
was intentionally added to the installed INI. Previous DLL/INI backed up at
`build-ci/controller-fixes-backup`. Package: `build-ci/native-package/OBVR-0.1.3.zip`.
Live action bindings were active for both hands. The new pose API logged a valid
left `/pose/tip`; a valid right tip was not observed in that run. Replay still uses
synthetic poses, so this is not proof of both physical laser directions. Visual
capture 5-L shows symmetric hand placement. New movement/menu-close/scroll/contact
behaviors have logic tests; the engine suite has no new dedicated movement, Tab-toggle
or scrolling assertions yet. Physical headset validation of those remains open.
Touchscreen UI using the actual animated fingertip remains unfinished.

Full VR movement now rotates the left stick from HMD heading into the engine body
frame, subtracting the yaw already transferred to the body (`g_aimBodyOffset`).
Previously raw WASD ignored that difference. This addresses head/body heading offsets;
the user's specific physical 90-degree symptom still needs headset confirmation.
The native menu mailbox now carries left-B Tab, so opening and closing use the same
button; right-B Escape still backs out. Only the pointing stick's vertical axis
scrolls a hovered world-menu list, with repeat. The other stick navigates entries;
startup menus retain navigation on both sticks. Wheel delivery uses the existing
OS wheel bridge: xOBSE SetTap ignores codes 264/265, so TapKey cannot inject a wheel.

Index and Touch bindings version 3 add left/right `/pose/tip` pose actions.
Both ray hit-testing and the visible beam use that pose, while hand bones keep raw
controller tracking. Inactive/error/lost aim poses fall back to raw pose. Evidence:
[Valve input profiles](https://github.com/ValveSoftware/openvr/wiki/Input-Profiles)
specifies `/pose/tip` for laser pointing; the installed SteamVR Index profile exposes
that component. ABI follows [Valve openvr_capi.h](https://github.com/ValveSoftware/openvr/blob/master/headers/openvr_capi.h),
IVRInput_011 GetPoseActionDataRelativeToNow, Windows PoseData size 96.
The left bone calibration now accounts for mirrored skeleton axes: actual captured
Finger0 offsets are R (2.626,1.341,2.091), L (2.626,1.341,-2.091).
It mirrors the calibration convention, not the mesh, and preserves a proper rotation.

| Full VR input | Action |
|---|---|
| Left stick | Move relative to gaze |
| Right stick | Left/right turn; up jump; down sneak |
| Right trigger | Attack / draw; motion melee remains enabled |
| Left trigger | Cast spell |
| Either grip | Hold/drag targeted object (vanilla grab); both held: right takes priority |
| Either A | Activate targeted object/NPC: take, open, talk |
| Left B / right B | Perspective toggle in gameplay (close in menus) / Escape-back |
| Right stick click, released alone | Ready/sheath weapon |
| Left stick click, released alone | Quick menu |
| Both stick clicks together | OBVR settings |
| Raised left hand | Block gesture |

Activation/grab use the game's targeted object. There is no proximity pickup or
physical attachment to a tracked hand yet. This mapping is Full VR; the optional
Keyboard/Gamepad + VR controller layout has different bindings (PlanGamepadControls).

`[Hands] TouchMenus=0` is the default laser mode. `TouchMenus=1` is experimental
controller-tip contact input for in-world menu quads: tap and withdraw to select,
or drag vertically to scroll. It uses `PokeTipForward` as a geometric proxy;
it does **not** yet align the visible animated character fingertip to the contact
point or guarantee a visible hand over every paused menu. Startup cinema menus
remain laser-operated. Lost contact outside the panel cancels instead of clicking.
This is a testable input foundation, not completed character-hand touchscreen UI.


## Controller regression correction — 2026-09-11

Final installed/package DLL SHA256: 4CB9A147F72B13DD0F999FBA700AC5A1A8D33B2BCF6E599D6389010A5FB02D24.
Final installed build run: 20260911-083343-288, schema 7 PASS; 57 CTest targets PASS.
Read this newest section before older installed hashes and schema-6 claims below.

The preceding partial SteamVR migration was wrong: it called SetActionManifestPath
but still read legacy GetControllerStateWithPose for trigger/stick/button data.
Valve confirms that the old API no longer functions once an app uses the action
manifest: [Valve issue 1102](https://github.com/ValveSoftware/openvr/issues/1102).
This supersedes earlier claims that these input paths could coexist. The previous
replay bypassed the input reader and therefore could not detect this regression.

All controls now use IVRInput_011: five digital actions and trigger/vector2-stick
analog actions per hand. Pose reads use GetDeviceToAbsoluteTrackingPose independently.
Inactive/failed actions are neutral without discarding a valid hand pose. Both Index
and Touch bindings include all required controls; Touch trackpad is optional/unbound.
Binding version 2 rejects stale click-only bindings. Defaults were built from the
installed SteamVR Index/Touch legacy profile component paths, not guessed layouts.
Analog ABI is taken from Valve's openvr_capi.h (48 bytes on Windows).

Laser hover uses the game's existing hit test with direct pixel deltas, without the
previous smoothing lag. The cursor render node is culled while laser pointing;
only OBVR's owned cull bit is restored when pointing ends, including disconnect.
The normal Oblivion hover background remains intact. Captured onboarding and Load
hover images were inspected: no cursor sprite. A separate laser-trigger test now
opens Load after stick navigation, rather than accepting a keyboard-only test as
proof of laser click delivery.

Schema 7 replays buttons through the production action reader using a fake action
table, AND separately requires all mandatory live bindings on both controllers.
The first runs correctly failed because controllers were disconnected. Once both
connected, `20260911-083343-288` passed: all mandatory bindings active, startup cursor,
onboarding choice and laser click, main selection advance/return, direct Load laser
click, and ten world hand/render cases. Both INIs restored byte-for-byte. Unit tests
exercise 32,768 combinations of active/pressed/error actions, plus unavailable API,
invalid axes, pose preservation and cursor ownership. Physical trigger actuation
and an equipped sword are not simulated by binding activation; world fixtures use
the existing fist/hand cases. Manual headset verification remains distinct.


**A note on what this file is.** It was written for the AI coding agents that develop
OBVR, as the handover between their sessions: the engine facts, the coordinate
conventions, the addresses and the dead ends, in enough detail that a fresh session can
continue the work without asking questions first. It is kept in the repository because
those facts are the evidence behind the code, but it is not a user manual and not a
tutorial. The README is the document for people; this one is the document for the next
agent.

## Latest update — 2026-09-10: menu laser, navigation and physical stick clicks

Current installed DLL SHA256: BFE0C60BB59A4135AB82730D0B324530799D8BF3B99DDE022AFAC0BCD4C93686.
Final real-engine run: `build-ci/vr-tests/20260910-231751-526`, schema 6 PASS.
Startup cursor convergence, onboarding stick choice + independent laser click,
main-menu selection advance/return, trigger opening Load, and all 10 world cases
passed. 57 CTest targets, Python XML/input-assets and report tests passed.
Runner closed its owned game and restored both INIs byte-for-byte.

Read docs/native-menus.md's newest section for addresses and causal evidence.
Index legacy Axis0 includes deflection; physical-click-only IVRInput_011 bindings
now normalize to the internal joystick-click bit. Both runtime bindings activated,
but actual physical presses and Touch hardware remain untested. New assets/input
files MUST ship as OBSE/Plugins/OBVR_Input alongside the DLL. Installer and package
script include them. Stop clears the runtime action pointer before shutdown.

Cursor pixels are IM+0x2C/+0x34, not scene X/depth at +0x20/+0x24. xOBSE mouse
commands run through a context-checked render-to-main-loop mailbox. XML navigation
uses 0x580BA0 (left1/right2/down3/up4); main-menu horizontal stick input maps to
vertical selection. Buffered keys failed navigation in this NorthernUI installation;
interception's exact internal cause is unverified. Confirmation via buffered Return
held for one main-loop tick is tested. No hardcoded NorthernUI tile paths.

Wrist menus (off: floating) exposes the existing Hands.WristMenu toggle; floating
world presentation also requires Render.Menus=world / HUD overlay. No redundant
setting. README, INI comments and docs updated. Do not alter the unrelated preexisting
`docs/crash-suite-feasibility.html` changes. Physical in-headset verification remains
valuable; successful synthetic replay does not establish complete Full VR gameplay.

## Latest update - 2026-09-10: selectable Full VR and start-menu controller gate

User explicitly requested Full VR in onboarding and laser navigation in onboarding/main menu.
Root causes: native onboarding rejected the motion button; legacy onboarding also refused it;
PlanHandSession disabled all hand input with the default Hands.Enabled=0/ControllerMenus=0.
Both onboarding paths now select Full VR. Native choice saves before applying config and retries
on save failure. Start menus (!inWorld && anyMenu) enable ControllerInput automatically when
an HMD is connected, without selecting Motion or enabling world gamepad controls.
Full VR still forces first person only during normal world gameplay.
Release DLL/XML installed with backup build-ci/onboarding-backup-20260910-222307.
Installed DLL SHA256: B3DAE2D4A8080CC5259286FD37BCE2235E23322311B2A7C24BC53BC8357A4589.
56 CTest targets and NativeMenuAssetsTest.py passed; release package rebuilt.
Tests cover 64 session combinations, both native save paths and menu/mode/tracking/held-input
transitions. Physical-controller cursor alignment and MenuQue click delivery need in-game
verification; pure laser tests do not prove those integrations. Previous schema-5 world run
below does NOT cover this new start-menu change.

## Latest handoff - 2026-09-10: real VR suite fixes wrist skin and disappearing hands

USER STEERING: autonomously iterate in the actual game, without requiring the user
for each run. Use obse_loader.exe on this installation. No Full VR release claim.
Full VR remains experimental/off by default; the newer update above enables onboarding selection.

Current implementation: src/test/VRTest{Plan,Runtime,Replay}, tools/vr-test-run.ps1,
tools/vr_test_report.py, docs/vr-test-suite.md. Schema 5 has TEN cases (baseline,
head lean, yaw, tracking loss/recovery, ready weapon, drawn yaw/lean/loss/recovery).
Synthetic HMD/controller input; actual Oblivion, skeleton, renderer and compositor.
Fixture is copied Amy Hawkhaven save with unarmed fists. 30 checks per case, 20 BMPs.
56 CTest targets + Python report tests + PowerShell runner tests passed.
Final Release build and package rebuilt at 22:10; installed DLL SHA256 matches
build-ci/Release/OBVR.dll: A3128DD648FDC90A831625E26230FECA8D338D19348E713C19D574695AFE59C9.
Archive: build-ci/native-package/OBVR-0.1.3.zip. Final byte comparison confirmed
both installed INIs still equal the originals from run220622-808. The final build
only extracts the same bound oracle into a unit-tested pure helper after that run.

Verified fixes:
1. Actual cyclopean camera is passed to PinHandBone. Skeleton-root parent is near
   origin, NOT the world camera. Old code failed head lean, fixed five-case run.
2. Hand NiTriShape weights include Forearm (34 influences per side), ForearmTwist
   (54), Hand and fingers. Moving Hand alone stretched wrists to 38.22 / 35.43
   instead of 14.776. PinHandBone now moves the verified forearm group, preserving
   animated child-local transforms; restores still-owned rotation/position before
   the next placement, with fresh root/member identity checks. No shoulder/elbow IK.
3. Geometry bounds were computed BEFORE hand placement; separate Hand mesh stayed
   near the animation and both hands vanished during 90-degree yaw. New
   RefreshFirstPersonGeometry calls the existing engine transform/bound update on
   NiTriShape/NiTriStrips after BOTH placements. No guessed radius/culling bypass.

Red/green evidence in build-ci/vr-tests:
- 215454-695 (full prefix 20260910-): old wrist pin fails schema3, lengths38/35.
- 215725-999: group placement passes6, wrists14.776, stretched strips gone.
- 220037-496: schema4 passes10 numerically, but drawn-yaw images have NO hands.
- 220244-334: live mesh bound diagnostics establish stale skin bounds.
- 220510-159: schema5 rejects those stale bounds in four drawn phases.
- 220622-808: bound refresh passes ALL TEN, 20 captures; inspected drawn-yaw
  left eye now shows both hands. Both INIs byte-exact restored. See suite doc.

SkinProbe.h / SkinProbeTest.cpp: bounded read-only diagnostic integrated into
FirstPersonTreeProbe. xOBSE header incorrectly declares Bone.numWeights UInt32.
Actual binary uses UInt16+padding (Hand read F56D005A). Verified RTTI NiSkinData
vtable A80424 ->72EFF0, word read72F06F, stride4C; serializer72F750 writes2bytes.
Geometry update707370 ->v18(707580) ->v1E(722AA0) ->skin bounds72BB30.
Evidence disassembly: build-ci/oblivion-disasm.txt; exact addresses in source/docs.
DeepWiki lacked definitions; Context7 has no xOBSE library; primary source/binary win.

Runner default obse_loader claims only its new matching-path game child. Steam
route crashes before main-loop tasks even with replay disabled; internal cause
unknown. Direct EXE route had Steam startup error. Loader load command accepted=1.
Original saves never active: copy fixture + co-save into unique test-save directory.
Both INIs backed up/restored in finally. Parser requires valid runner.json (owned
PID, finished reason, both restoration booleans true), current schema, all results
and captures. Process cleanup is verified by actual success/failure runs, not a
comprehensive mock suite. Do not kill a pre-existing game or Steam.

OS input bridge still needs foreground. Agent can autonomously focus it with
computer-use skill (@oai/sky via mcp__node_repl__js): start runner with exec early
yield, list windows until unique Oblivion.exe, get_window, activate, refresh. The
script alone does not focus; a background ready test correctly fails. No input
bridge replacement implemented. Primary Commands_Input.cpp does contain TapControl,
HoldKey/ReleaseKey and MoveMouseX/Y (DeepWiki's earlier denial was wrong).

NEXT: menu/mode transition + held-input regression cases, equipped weapons and NPC
collision fixtures. Still no always-visible sheathed hands, wrist-cap asset, full
arm IK, physical-controller verification or roomscale capsule collision. Current
wrist/bounds oracles are explicitly tied to the vanilla fixture. Unsupported parent
rigs refuse placement. Full VR is not finished; do not call passing bounds visual QA.
Unrelated docs/crash-suite-feasibility.html remains untouched.

## Earlier review history (pre-suite status statements below are superseded above)

Just implemented head/hand translation profile: HeadTracker::Update(frame,fullVR) forces
positional translation at UnitsPerMetre for Full VR, preserving saved classic settings.
Profile transitions rebase position on next valid sample; existing MaxLeanUnits remains.
TranslationLimited gates placement/source aim and HandModeFrame.motionSpaceValid gates
combat/context, while controller menus remain available. Pure head/hand world-coordinate
invariance and policy tests pass (54-suite), final menu-navigation test re-run pending.
Docs/INI comments updated; see latest mode-input-review section. Full roomscale/capsule
movement and collision-aware lean remain unimplemented. Current DLL build includes this
step but deployed DLL is still bone-tree step until the next install.

Newest completed block: bounded scene-tree traversal replaces the six-level search.
BoundedTree.h is shared by node lookup, membership, hiding and probe; max depth 32,
512 attempted nodes, tested with deep hierarchies/cycles/budgets/invalid children.
HandBones resolves the configured name fresh every placement instead of permanently
caching misses or descendants under a stable root. Probe adds parent/depth/transforms/
world axes/bounds (200 nodes) and re-arms when disabled or root lost/changed.
All 54 tests and Release build pass (bone-tree logs). No live skeleton depth or NIF-axis
measurement: synthetic deep-tree regression is not proof of the user's root cause.
Next review in progress: head/hand translation consistency, especially seated settings
(PositionalTracking=0 and HeadMovementScale=1.25 in the inspected installed log) carried
into Full VR. Do not change installed INI or selected mode without reason.

Latest implemented block: BladeSweep.h adds bounded conservative advancement for the
reach proxy with linearly interpolated endpoints and a stationary actor-bound sphere.
CameraHook consumes previous accepted pose history once per Present; gaps/context
loss/recenter clear it. CanSweepMotion requires same source and swing and dt <= 100 ms.
MotionBladeContact prefers current contact, then sweep; ledger still limits damage to
once per actor/swing. Outcomes distinguish Hit/Miss/Invalid/Unresolved; the latter two
never damage. 64 iterations max, 0.001 game-unit contact tolerance. No physics dependency.
All 53 tests and Release build pass (blade-sweep logs). Read the latest section of
docs/mode-input-review.md for derivation, source links, tests and explicit limits.
Next: actual equipped-mesh attachment/hilt/tip evidence and runtime hand/weapon alignment.
Do not claim rigid-arc CCD, moving-target CCD, full mesh collision or headset validation.

User authorized continuing successive Full VR review/implementation steps until the
five-hour usage limit. Keep changes tested and documented; no headset run is implied.
Do not redeem the account's reset credit without separate authorization.

Motion hits now consume a single-use publication from successful render-time hand
placement. PinHandBone reads world pose back after the engine update and checks it
against the requested pose. CaptureMotionStrike attaches game reach to that calibrated
bone X and records player/weapon/root/cell identities; StrikeByMotion rejects changes.
PinHands=0, failed placement, missing render, context/tracking loss or recenter discard
the sample. Damage still runs from Present, never the render callback.

Follow-up review found a retained grab override on the inactive-session early return.
UpdateHandMode now clears SetGrabAtHand before any return and republishes current intent;
recenter clears it immediately. This releases the override, not the held game object.
Engine grab lifecycle remains untested; evidence is the setter and BeforeGrab hook.

All 53 CTest tests and Release build pass; logs: build-ci-tests/weapon-pose-tests.log,
build-ci/weapon-pose-build.log. Pure tests cover publication lifecycle, source identity,
calibrated proxy validation and transform readback. No in-engine/headset validation.
The callback currently runs only under DualPass. This is a reach-based HAND proxy;
actual mesh hilt/tip alignment remains open. Swept proxy collision was added afterward (above). Read the latest
section of docs/mode-input-review.md before continuing. Preserve unrelated HTML work.

Rendered-pose/grab deployment: installed DLL hash matches Release build. Previous DLL:
`build-ci/rendered-pose-backup-20260910-155059.dll`. Package regenerated; INI/mode preserved.

Further completed step: explicit source aim selection (PlanSourceAim). Full VR's hand
aim no longer depends on classic AimFollowsGaze; an unavailable hand does not fall back
to gaze. Menus/world/view/headset gates and classic view preferences are explicit.
AimSourcePose tracks hand provenance; mode changes, suspended/lost hands and recenter
invalidate the cached source. All 512 policy and 16 cache combinations pass within the
53-test suite; Release build passed. Logs: build-ci-tests/source-aim-tests.log and
build-ci/source-aim-build.log. Hook failure/AimAtSource=0 has no hand-aware fallback;
actual projectile direction still requires engine/headset validation.

Source-aim deployment: installed DLL hash matched Release build. Previous DLL:
`build-ci/source-aim-backup-20260910-203236.dll`. INI and mode preserved.

Swept-collision deployment: DLL hash matched Release build; backup:
`build-ci/blade-sweep-backup-20260910-203932.dll`. INI/mode preserved.

Bone-tree deployment: DLL hash matched; backup `build-ci/bone-tree-backup-20260910-204645.dll`.

## Previous handoff - 2026-09-10: labels, mandatory first person, weapon review

User-facing modes are now "Keyboard/Gamepad + VR" and "Full VR", in both onboarding
presentations and the settings toggle. Full VR stays unfinished/unavailable in onboarding.
Removed ForceFirstPerson configuration and its UI row: Full VR always forces first person
in a loaded world outside menus; special game-menu views remain exempt. Old INI entries
are ignored. Native settings now expose 58 definitions over nine pages.

Continued source review of weapons: rendering applies hand calibration, collision uses
raw controller forward/game reach; pinning failure or PinHands=0 does not gate motion
hits; collision tests a single frame's blade with no swept history. No claim of actual
mesh alignment or in-game verification. Findings and evidence are in the follow-up of
[docs/mode-input-review.md](docs/mode-input-review.md). Next: one validated weapon pose
shared by presentation and collision, failure invalidation, then swept collision. Do not
paper over this with guessed calibration angles or bigger collision bounds.

Validation/deployment: all 53 tests and Release build passed; XML checks include exact
mode labels. Installed DLL/onboarding hashes match the workspace. Backup:
`build-ci/native-menu-backup-20260910-153814`. Release package regenerated. Existing
mode selection retained; no headset run was performed for this update.

## Previous handoff - 2026-09-10: mode/input review implemented

The user authorized proceeding with the gameplay architecture review and direct fixes.
First block complete: [docs/mode-input-review.md](docs/mode-input-review.md).
PlanHandSession centralizes mode/camera decisions; changing POV never selects Motion.
HandMode now cancels combat for menus, tracking loss, absent world and third person,
measures swing speed in tracking space, and requires neutral controls after input-context
changes. Fixed bow reach consumption and omitted gamepad Reset fields. Recenter resets
hand state, releases synthesized controls and forgets engine strike history.

Reproduction initially yielded 15 failed checks. Final DLL build and all 53 tests pass;
logs in build-ci/hand-review-build.log and build-ci-tests/hand-review-tests.log. Motion
stays unfinished/default off. No game/headset validation of these changes was performed.
Actual physical controller/body motion can still contribute to swings; there is no body
compensation or general tracking-origin-event handling yet.

Next: weapon pose -> bone placement -> aim -> collision segment consistency, then one
runtime strike/one hit/menu interruption/tracking-loss/recenter sequence. No wholesale
renderer refactor is justified by this review block. Preserve all prior menu work and
unrelated docs/crash-suite-feasibility.html changes.


Deployment 2026-09-10: the built DLL was installed with matching source/destination
hashes. Previous DLL: `build-ci/mode-review-backup-20260910-153103.dll`. Existing INI
and mode selection were preserved; the release package was regenerated.

## Previous handoff - 2026-09-09: native menus and hover clipping

The user confirmed the MenuQue onboarding and then the native Insert-menu update.
Their latest finding was a clipped lower hover background. The shared prefab reduced
64px native highlight images to 48px without zoom, cropping rather than scaling them.
Both pieces now scale to 42px at 65.625%; the cap width scales from 104 to 68.25px.
Their aligned y=3 fits the smallest 45px buttons. Text colors stay constant.
The final clipping correction still needs an in-game visual check from the user.

Current UI: Classic VR or unavailable Motion Controls, no Decide later, (OBVR) title.
Insert exposes all 59 existing settings on nine pages through MenuQue. Save-before-apply
preserves values on write failure. The full motion-controller port is still unfinished.
MenuQue v16b is a separate requirement for the native menus; arbitrary newer binaries
are not verified. Missing/unsupported dependencies retain the legacy overlays;
NativePrototype=0 explicitly selects that fallback on restart. Release archives must
include the three Menus XML assets. README, Nexus draft, INI comments and the UI
knowledge base now describe installation, controls, fallback and uninstalling.

Details: [docs/native-menus.md](docs/native-menus.md). The previous turn built the DLL
and passed all 53 tests, with affected tests rerun after final code refinements. This
turn only changes XML/docs: NativeMenuAssetsTest.py passes including full-height scaling,
cap alignment and bounds for every button; diff checks and release packaging pass.
No DLL rebuild was needed. Corrected prefab installed and its hash verified; backup:
`build-ci/highlight-backup-20260909-110520.xml`. Release ZIP regenerated and all three
XML payloads compared with workspace bytes. Reopen the menu/restart and check the bottom
edge in both onboarding and Insert settings.

Earlier agent launches did not reach the menu: direct launch showed Steam Application
load error 5:0000065434. The cause remains unestablished; do not label it a menu regression.
The user's confirmations are the runtime evidence. Preserve unrelated changes in
docs/crash-suite-feasibility.html.

**Since 2026-09-05 there is also `docs/vr-modding/`**, the consolidated knowledge base
for coding agents: the same findings classified by status and scope, the dead ends in one
list, the engine facts in one place, and the reusable porting knowledge. This file stays
what it is - the chronological handover, with its retractions in place - and is cited
from there. New durable findings go into both; new session-to-session state goes here.

As of 2026-08-25. This document collects everything that has been worked out, verified and
decided so far. It is written so that the work can be continued on another machine
(Windows in particular) without asking questions first.

---

## 1. What OBVR is

A VR mod for the **original The Elder Scrolls IV: Oblivion from 2006** — explicitly **not**
for the Remastered edition.

Guiding idea: *Oblivion stays Oblivion.* No gameplay rework, but real native VR on top of
the existing camera and render pipeline.

```
Vanilla Oblivion Camera
        ×
relative HMD rotation
        =
final VR camera
```

### First scope (deliberately narrow)

- switching between first and third person stays
- control remains gamepad or keyboard and mouse, **no** VR controllers, **no** hands
- **no** snap turn; horizontal turning stays on the right stick
- vertical look on the gamepad should be disabled if possible
- the HMD determines head rotation (yaw, pitch, optionally roll)
- initially **no** positional head movement, no roomscale → 3DoF
- a recenter function
- gameplay and animations unchanged

### Quality target for stereo rendering (in this order)

1. real dual-pass stereo ← the goal
2. single-pass / multiview ← a later optimisation
3. AER (alternate eye rendering) ← plan B
4. depth reprojection ← last resort

Both eyes belong to the same game frame:

```
UpdateGame()        // once
SetCamera(leftEye)  → RenderWorld()
SetCamera(rightEye) → RenderWorld()
SubmitOpenVR/OpenXR()
```

The big open research question remains: *can Gamebryo render the world twice within the
same game tick, without advancing simulation, physics, particles and animations twice?*
That is not the GPU question — vanilla Oblivion is trivial for a modern GPU — but a
question about the render pipeline.

### Explicitly not in the first scope

Hands, motion controllers, roomscale, 6DoF, IK, physical interaction, weapon aiming by
controller.

---

## 2. Current state

| Version | Content | Status |
| --- | --- | --- |
| 0.0.1 | plugin loads, logging, version check, camera hook, fixed test rotation | **verified in the game** |
| 0.0.2 | quaternion layer, recenter, interchangeable head source, config hot reload | **verified in the game** |
| 0.0.3 | OpenVR wired up, real HMD rotation on the camera | **verified in the game** |
| 0.0.4 | 6DoF for the head, vertical look taken off the stick | **verified in the game**, two settings retuned from what it showed |
| 0.0.5 | frame loop, left and right swapchain, test images in the headset | **verified in the headset**, every question the pattern was built to ask has been answered |
| 0.1.0 | Oblivion's world as real dual-pass stereo | **verified in the game**: the world drawn twice per frame, once per eye, no ghosting, clean cold start ← **continue with the HUD overlay** |

0.0.1 and 0.0.2 were tested against Oblivion GOTY (Steam, AppID 22330) under Proton with
xOBSE 22.13. 0.0.3 was tested on Windows 11 with SteamVR and a real headset, against a
4GB-patched `Oblivion.exe` of the same version. Evidence (screenshots and logs) is under
`docs/verification/`.

### What the 0.0.5 run showed, and what it did not

**OBVR put a picture in a headset.** `docs/verification/OBVR-openvr-first-frames.log` is the
record — 4320 frames of it. What the wearer saw is testimony; what follows is the log.

Confirmed: the scene registration held, a Direct3D 11 device and two textures were created,
`Submit` accepted them, and the frame loop ran without `SubmitPolicy` shutting it down. The
red square appeared to the left eye and the green one to the right — **the eyes are not
swapped**, and since each marker sits on its own side, **the picture is not mirrored**. The
ramp ran dark at the top to bright at the bottom, so **it is the right way up**.

That settles the question the milestone was built to ask, and it settles it independently of
Direct3D 9: whatever comes next, the way OBVR talks to the compositor is right.

**The border at the extreme edge is hard to see, and I overstated that.** The first report
was that the top corners were visible and the bottom was uncertain - the frame sits so far
out that a face gasket and the lens edge make it awkward to look at. I turned that
uncertainty into a finding and wrote here that the optics do not reach the edges of a
render target. A later run with the wearer looking deliberately found all four sides, so
that claim was wrong: the outer border works, it just needs looking for.

The inset cyan frame added in response is still worth having, but for a weaker reason than
the one recorded: it is *easier* to see, not the only one visible, and being further in it
also says something about rescaling that the outer one does not. Both earn their place. The
lesson that does survive is about evidence rather than optics - "I could not see it" and
"it is not visible" are different claims, and only one of them was made.

What the log settles on its own:

- **the compositor version was guessed right.** `OpenVR: connected as a scene application
  through FnTable:IVRSystem_026 and FnTable:IVRCompositor_029`. `IVRCompositor_029` was
  derived from the header declaring `IVRSystem_026` twelve lines earlier, and the runtime
  accepts it.
- **the headset asks for 3560 × 3560 per eye.** That is 48.3 MB a texture, 96.6 MB for the
  pair — comfortably inside the 256 MB per-eye refusal in `PatternBufferBytes`, which is
  therefore neither too tight nor decorative.
- **a hardware device, not WARP.** No fallback line. Worth knowing before 0.1.0, because a
  software rasteriser would have changed what is worth attempting there.
- **`SubmitPolicy` never fired.** No `stopped rendering` line in 4320 frames; the compositor
  took every one.
- **the lean limit has never once cut anything.** In every line `raw=` equals the magnitude
  of `lean=`, and the largest across the session is 12.1 units — 10 cm of head movement
  against a limit of 80. This is what the `raw=` figure was added for, and it earned itself
  on first use: it removes one of the three candidates under "leaning forward does not feel
  like leaning sideways" by measurement rather than by argument.

**Frame times are 17.8 to 18.5 ms across the whole run**, with no outlier — about 55 fps and
no stutter, and nowhere near the 100 ms that a 10 Hz throttle would show.

**And they are Oblivion's own, not the compositor's.** `docs/verification/OBVR-framerate-baseline.log`
is the same session with `Render.Enabled=0`, and it runs at 17.8 to 18.4 ms — the same
distribution. So submitting costs nothing measurable, and `WaitGetPoses` never gated the
game: at 55 fps Oblivion is already slower than the headset wants, so the call returns
immediately and the compositor reprojects. Worth recording that the earlier guess went the
other way — the consistency of the figures looked like pacing, and it was not.

Also visible: the tester's zero sits about 5 cm forward of where they actually sit. The Y
component of `lean=` is persistently positive while X straddles zero, which is a reference
captured while leaning back rather than a fault. A recenter fixes it and returns the lean
range symmetrically.

**The eye geometry is confirmed, by the eyes.** With the centring cross moved from the
middle of the image to the measured optical axis — `u` 0.583 for the left eye, 0.424 for the
right — the two crosses **fuse into one** when the wearer looks straight ahead. That is the
check the cross was put there for, and it is a stronger answer than the numbers alone: it
says the frustum is being read correctly, the eyes are the right way round, and the offsets
are usable, all from one look.

So every question the pattern was built to ask now has an answer: the whole texture arrives
(all four edges of the outer border, plus the inset frame), it is the right way up, the eyes
are not swapped, it is not mirrored, and the optical axes are where the headset says. 0.0.5
is done.

What remains unknown is deliberately so: the sign convention of `GetProjectionRaw`'s top and
bottom cannot be settled from the numbers, and does not need to be — 0.1.0 takes a ready made
matrix from `GetProjectionMatrix` at index 1 instead, and `GetProjectionRaw` is documented as
being for "something fancy like infinite Z", which OBVR is not doing.

### What the 0.0.4 run showed, and what it did not

Weaker evidence than 0.0.3, and it should be read that way: **no log was kept**. What
exists is the tester's report, so what follows is testimony rather than a record. It is
recorded here because it drove two changes to the defaults, and a reader deserves to know
on what basis.

Confirmed by that report: leaning moves the camera the right way; the vertical look does
move the third person camera up and down rather than tilting it, in the direction intended;
in first person the vertical look does nothing; the camera no longer tilts; and easing the
turn works but is unwelcome, so `SmoothTurning` stays off.

Two things it found wrong, both now changed:

- **the lean was far too small** at one to one. Hence `HeadMovementScale`, which went
  1.0 → 2.0 → 1.7 → **2.0** across three sessions in the headset. That path is the useful
  part: a number that wanders and comes back is a preference, not a measurement, and
  preferences do not survive a change to the thing they were formed against. The honest
  reading is that it compensates for a missing depth cue rather than fixing a bug — OBVR
  still renders one image, so parallax is doing work stereo will take over, and 1.0 is worth
  trying again once there are two eyes.
- **one vertical range could not fit both directions.** At 60 units the camera reached
  roughly the character's backside going down, while the same 60 was right going up. The
  camera starts at head height rather than halfway along its travel, so the two directions
  are asymmetric by geometry. Split into `VerticalLookUpRange` and `VerticalLookDownRange`.

Still not established: whether the vanity and dialogue cameras interfere.

**The lean limit is settled, and it was not the culprit.** The 0.0.5 log has `raw=` equal to
the magnitude of `lean=` on every line, with a session maximum of 12.1 units against a limit
of 80 — so `MaxLeanUnits` has never cut anything at all. That was the reason the unclamped
figure was added to the log, and it answered on first use.

#### Open: leaning forward does not feel like leaning sideways

Reported from the headset, deliberately not acted on yet. Recorded here rather than fixed
because the cause is not known and three candidates would each call for a different fix.

**Not the arithmetic.** `head_offset_test`'s `TestOffsetAxes` puts one metre along each of
the four directions through `OffsetFromPose` with the same conversion and checks the result
per axis, so a metre forward and a metre sideways demonstrably come out the same size.
Whatever this is, it is not the change of basis.

**The best explanation so far, and it came out of the log rather than out of reasoning.**
`docs/verification/OBVR-firstperson-lean.log` is a first person session with deliberate
leaning in both directions, and the vertical component tells a clear story. Leaning forward:

```
lean=(5.5, 33.5, -14.4)   lean=(8.0, 26.7, -8.1)
lean=(0.4, 22.7,  -8.2)   lean=(1.0, 18.6, -7.1)      Z/Y ~ -0.35
```

Leaning sideways:

```
lean=(30.6, -8.9, -3.0)   lean=(-29.2, -0.9,  0.7)
lean=(29.1, -1.0, -2.4)   lean=( 30.7, -1.8, -3.3)    Z/X ~ -0.06
```

**Leaning forward lowers the camera about six times as much as leaning sideways does.** That
is not a fault, it is a body: leaning forward pivots at the hips and the head travels an arc
that is forward *and* down, while leaning sideways is closer to a shift than a tilt.

So a forward lean is, to something like a third, a downward movement — and since motion along
the view axis produces almost no parallax anyway, what is left to perceive is mostly a change
in height where a change in distance was expected. That would account for the two feeling
unlike each other without anything being wrong.

**Resolved at a scale of 3.0**, and how it resolved is the confirmation. Raising the gain
from 2 to 3 amplifies both directions equally - the coupling ratio above is unchanged - and
the tester reports the two now feel alike. So the asymmetry was never unequal treatment in
the code: forward motion sat below the threshold of perception while sideways sat above it,
and more gain lifted both above it.

Which sharpens the prediction rather than ending it. Stereo supplies the depth cue that is
missing, so after 0.1.0 markedly less gain should be needed - and if leaning still feels
symmetric at a scale of 1, the explanation is confirmed end to end. If it does not, the
vertical coupling deserves a damping setting of its own after all.

The candidates it was weighed against, in the order they are worth checking:

1. **Geometry, and expected.** Motion along the view axis produces almost no parallax:
   distant things barely shift, they only scale. Sideways motion shifts everything
   laterally at rates that differ with distance, which is the strong cue. Forward and back
   therefore genuinely carry less information than left and right, and with one eye there
   is nothing else to carry it. If this is the cause it should soften on its own in 0.0.5.
2. **Third person specifically.** The offset is carried into world space by the camera's
   own rotation, and in third person the camera faces the character's back. Leaning forward
   therefore moves the camera *towards* the character, so the dominant change on screen is
   the character growing rather than the world shifting - while leaning sideways slides
   around them. Worth checking whether the effect is weaker or absent in first person; that
   single observation separates this candidate from the one above.
3. **The levelled rotation.** With `BlockVerticalLook` on, the rotation carrying the offset
   has had its pitch removed, so "forward" for a lean is horizontal while the camera's
   actual view axis in third person is not. Deliberate, but it does mean the lean and the
   view no longer share an axis.

How to tell them apart without guessing: with `LogEveryFrames` on, lean the same distance
forward and then sideways and compare the `lean=` triples. Equal magnitudes point at 1 or
3; unequal ones would mean something upstream of the arithmetic, which would be a genuine
finding since the arithmetic itself is covered.

### What the 0.0.3 run proved

`docs/verification/OBVR-openvr-headtracking.log` is the record of it. The camera followed
head movement in first and third person, the character did not turn along with it, and
`Del` recentered. Four things the log settles on its own:

- **the SteamVR connection**: `OpenVR: connected through FnTable:IVRSystem_026`. The
  interface version and the calling conventions replicated in `src/vr/OpenVRTypes.h` are
  the right ones.
- **the Mod Organizer 2 anchor**: `Config: ...\Data\OBSE\Plugins\OBVR.ini`. OBVR found its
  own INI next to the plugin DLL rather than in the game root, which is the whole point of
  `platform/PluginPath`.
- **the recenter edge**: four presses, four log lines, none of them repeating. A held key
  fires exactly once, which is what `KeyEdge` is for.
- **the point-of-view transition**: six switches, every one of them reported once and in
  the right direction.

Two things it does **not** prove, and neither should be claimed:

- **the 4GB path.** The exe carries the LargeAddressAware flag, but the trampoline landed
  at `0x03B60000`, well below 2 GB. `VirtualAlloc` hands out low addresses first, so a
  patched exe alone does not force the case. Only `TestLargeAddressAware` covers it.
- **the vanity and dialogue cameras.** Both run through branches of their own and were not
  deliberately exercised.

---

## 3. The camera hook — the technical heart

### Hook point: `0x0066BE6E` in Oblivion.exe 1.2.0.416

Oblivion computes the player camera and writes the result into the `CameraNode` of the
scene graph. The hook sits immediately after. The disassembled evidence:

```
0066BE1B  mov  ebx, [esp+0x14]              ; camera object
0066BE1F  cmp  word ptr [ebx+0xB6], 0       ; node list empty?
0066BE27  ja   0066BE2D
0066BE29  xor  eax, eax
0066BE2B  jmp  0066BE35
0066BE2D  mov  edx, [ebx+0xB0]              ; node list
0066BE33  mov  eax, [edx]                   ; eax = CameraNode (NiAVObject*)
0066BE35  mov  ecx, [esp+0x38]
0066BE39  mov  edx, [esp+0x3C]
0066BE3D  mov  [eax+0x54], ecx              ; localTransform.pos.x
0066BE40  mov  ecx, [esp+0x40]
0066BE44  mov  [eax+0x58], edx              ; localTransform.pos.y
0066BE47  mov  [eax+0x5C], ecx              ; localTransform.pos.z
0066BE4A  cmp  word ptr [ebx+0xB6], 0
0066BE52  ja   0066BE58
0066BE54  xor  eax, eax
0066BE56  jmp  0066BE60
0066BE58  mov  edx, [ebx+0xB0]
0066BE5E  mov  eax, [edx]                   ; eax = CameraNode
0066BE60  lea  edi, [eax+0x30]              ; localTransform.rot
0066BE63  mov  ecx, 9
0066BE68  lea  esi, [esp+0x60]
0066BE6C  rep  movsd                        ; 9 DWORDs = NiMatrix33
0066BE6E  <-- OBVR hooks in here
```

From this point on, position and rotation are settled and `eax` still holds the
`CameraNode`.

**Important — `localTransform`, not `worldTransform`:** shortly after the hook the game
calls `NiAVObject::UpdateSelectedDownwardPass` on the same node (`0x00707370`, dispatched
through vtable slot `0x64` = index 25). So the world transform gets recomputed from
`parent * local` regardless. A change to `worldTransform` would be overwritten in the same
frame.

### Verifying the addresses

The Steam `Oblivion.exe` has a `.bind` section and its entry point inside it (SteamStub
DRM), **but the `.text` is not encrypted**. `objdump -d --start-address=... -M intel`
returns correct code directly. Every address in `src/game/GameAddresses.h` was checked
against the binary this way, not adopted from someone else's code.

md5 of the tested exe: `cdd2f0c5eff198d4f26b7b5b54ce4930`

Note that a 4GB-patched exe has a different md5 — the patch flips two bytes in the PE
header (Characteristics `0x0103` → `0x0123`). The code is identical, and OBVR works either
way; see section 5.

### NiAVObject layout (Oblivion, 32 bit)

```
0x00  vtable
0x04  refCount
0x08  name
0x0C  controller
0x10  extraDataList
0x14  extraDataListLen (UInt16)
0x16  extraDataListCapacity (UInt16)
0x18  flags (UInt16)
0x1C  parent
0x20  worldBound (NiBound, 0x10)
0x30  localTransform (NiTransform, 0x34)   ← rot at 0x30, pos at 0x54
0x64  worldTransform (NiTransform, 0x34)
```

Established by the write targets `[eax+0x30]` and `[eax+0x54]` in the code above.

### Other verified addresses

- `0x00B333C4` — pointer to the PlayerCharacter
- `+0x588` — `isThirdPerson` in PlayerCharacter (established by `0x0066C580` ToggleCamera)
- `0x010201A0` — expected Oblivion version 1.2.0.416

### Why no inline assembly

Comparable mods (TES Reloaded) solve mid-function hooks like this with `__declspec(naked)`
and `__asm`. That ties them to MSVC. OBVR generates the trampoline bytes at runtime through
a tiny `CodeWriter` instead. Benefits: it builds with MSVC, clang-cl and clang-cross alike
— and the byte generation is **testable without a running Oblivion**.

The generated trampoline (37 bytes):

```
pushad
pushfd
push dword ptr [esp+0x20]       ; the EAX saved by pushad = CameraNode
call OBVR_OnCameraUpdated
add  esp, 4
popfd
popad
cmp  word ptr [ebx+0xB6], 0     ; original, faithfully reproduced
ja   0x0066BE7C                 ; original
xor  ecx, ecx                   ; original
jmp  0x0066BE84                 ; original
```

`pushad` puts EAX on top, `pushfd` shifts it by four bytes — hence `[esp+0x20]`.

TES Reloaded takes a shortcut here and forces one branch. OBVR rebuilds the original
control flow completely.

The patch at the target address: `E9 <rel32>` plus three `nop`, because the overwritten
original instruction is eight bytes long and no remnant may be left standing.

**Safeguard:** before patching, `mem::Verify` checks that the expected eight bytes
`66 83 BB B6 00 00 00 00` are there. Otherwise the patch is skipped and Oblivion starts
unchanged — a wrong game version must not end in a shredded code segment.

---

## 4. Axes and coordinate systems

### Oblivion / Gamebryo

X = right, Y = forward (view direction), Z = up.

For `EulerToMatrix(x, y, z)` (order Z·Y·X):

| Axis | INI key | Effect | Status |
| --- | --- | --- | --- |
| X | `FixedPitch` | pitch — looking up and down | **confirmed in the game** |
| Y | `FixedRoll` | roll — tilting the head sideways | **confirmed in the game** |
| Z | `FixedYaw` | yaw — looking left and right | follows necessarily, not checked on its own |

Evidence: with roll the horizon sits at an angle; with pitch it stays level and the view
direction tips. The HUD is untouched in both cases — the change really only affects the
camera.

### OpenXR → Oblivion

OpenXR: X = right, Y = up, −Z = forward.

Change of basis:

```
x_obl =  x_xr
y_obl = -z_xr
z_obl =  y_xr
```

Determinant +1, handedness is preserved (a mirroring would be immediately visible in the
headset). For quaternions that means: `(x, y, z, w) → (x, -z, y, w)`.

Cross-check: OpenXR yaw (about Y) becomes Oblivion yaw (about Z) ✓, OpenXR pitch (about X)
stays pitch ✓, OpenXR roll (about Z) becomes roll about −Y ✓.

**OpenVR delivers poses as a 3x4 matrix in the same convention as OpenXR** (Y up, −Z
forward). So the OpenVR backend only has to convert matrix to quaternion and then send it
through the same `FromOpenXR` function.

---

## 5. Works with and without the 4GB patch

Verified on 2026-08-25, and no code change was needed for it.

The 4GB patch (LargeAddressAware) changes exactly **two bytes in the PE header** — the
Characteristics field from `0x0103` to `0x0123`, at file offsets `0x11E` and `0x160`. The
code is untouched: the eight bytes at `0x0066BE6E` are identical in the patched and
unpatched exe, so `mem::Verify` succeeds in both. The version check reads the version
resource, which the patch does not touch either.

The one real risk lies elsewhere. With LargeAddressAware, `VirtualAlloc` may place the
trampoline above 2 GB, and the jump from the hook then spans more than 2 GB. On x86-64 that
would be impossible, because `rel32` is a signed ±2 GB displacement in a 64-bit address
space. On **x86-32 it is not**: the address space is exactly 2³² and the CPU computes
`EIP = EIP_next + rel32` modulo 2³². Every target is reachable from every source; the
distance simply wraps. `CodeWriter` computes the displacements in `UInt32` throughout, so
the overflow is well defined and matches the CPU exactly.

**Warning for later:** switching the rel32 arithmetic in `CodeWriter.cpp` to `int32_t`, or
adding a range check, breaks this — and only on machines with the 4GB patch, meaning for
some users and never for the rest. `TestLargeAddressAware` in `tests/TrampolineTest.cpp`
exists to catch exactly that.

---

## 6. Project structure

```
OBVR/
├── CMakeLists.txt                      DLL build
├── OBVR.ini                            template, belongs next to Oblivion.exe
├── README.md
├── HANDOFF.md                          this document
├── cmake/
│   ├── toolchain-linux-nosdk.cmake     cross build without the Windows SDK
│   └── imports/                        .def files + import library generation
├── docs/verification/                  screenshots and logs from the game tests
├── src/
│   ├── Plugin.cpp                      OBSEPlugin_Query / _Load
│   ├── camera/
│   │   ├── CameraHook.{h,cpp}          callback + hook installation
│   │   ├── CameraTrampoline.{h,cpp}    byte generation, platform free, tested
│   │   ├── FrameLogic.{h,cpp}          per-frame decisions + frame clock, tested
│   │   └── LookControl.{h,cpp}         what the stick may still do, tested
│   ├── core/
│   │   ├── CodeWriter.{h,cpp}          mini assembler
│   │   ├── Config.{h,cpp}              INI + hot reload
│   │   ├── Log.{h,cpp}                 logging without a CRT dependency
│   │   ├── MathFns.h                   sin/cos/sqrt, freestanding capable
│   │   ├── Memory.{h,cpp}              SafeWrite / Verify / AllocExecutable
│   │   ├── Rotation.{h,cpp}            EulerToMatrix (verified in the game)
│   │   ├── Smoothing.{h,cpp}           easing, for the camera OBVR moves itself
│   │   └── Types.h
│   ├── game/
│   │   ├── GameAddresses.h             every address with its disassembled evidence
│   │   ├── GameTypes.h                 NiAVObject (32-bit layout)
│   │   └── NiMath.h                    NiPoint3/NiMatrix33/NiTransform
│   ├── obse/PluginInterface.h          binary-compatible xOBSE replica
│   ├── platform/
│   │   ├── Freestanding.cpp            SDK-free build only
│   │   ├── PluginPath.{h,cpp}          plugin and game anchor, for Mod Organizer 2
│   │   └── Win32Min.h                  narrow Win32 layer
│   └── vr/
│       ├── HeadOffset.{h,cpp}          head position to camera offset, tested
│       ├── HeadTracker.{h,cpp}         interchangeable head source
│       ├── OpenVRBackend.{h,cpp}       SteamVR connection, loaded at runtime
│       ├── OpenVRTypes.h               binary-compatible OpenVR replica
│       └── Quaternion.{h,cpp}          quaternion + change of basis
└── tests/
    ├── TrampolineTest.cpp
    ├── QuaternionTest.cpp
    ├── RotationTest.cpp
    ├── FrameLogicTest.cpp
    ├── HeadOffsetTest.cpp
    ├── LookControlTest.cpp
    ├── OpenVRPoseTest.cpp
    ├── OpenVRBackendTest.cpp
    ├── ConfigTest.cpp
    ├── HeadTrackerTest.cpp
    └── PluginPathTest.cpp
```

### Deliberate design decisions

- **No xOBSE headers.** They drag in the entire game object tree and tie the project to
  MSVC. `src/obse/PluginInterface.h` replicates only the two needed structs in a binary
  compatible way. Oblivion Reloaded does the same.
- **No OpenVR headers either**, for the same reason. `src/vr/OpenVRTypes.h` replicates one
  function, three structs and four constants out of a 3200-line header, each cited with its
  source line.
- **No `windows.h` in the freestanding path.** `Win32Min.h` declares the handful of needed
  imports itself. The DLL only needs `kernel32`, `msvcrt` and a single function out of
  `user32` (`GetAsyncKeyState`, for the recenter key).
- **Maths kept apart from memory layout.** `NiMath.h` contains only float structs and is
  valid on any architecture; `GameTypes.h` with its pointer-bearing structs only checks its
  offsets under `OBVR_TARGET_32BIT`.
- **Everything in the repository is English** — comments, log messages, commit messages and
  documentation. The conversation with the maintainer is not.

---

## 7. Building

### Windows / MSVC — the regular route

Oblivion.exe is 32 bit, so the DLL has to be too.

```
cmake -B build -A Win32
cmake --build build --config Release
```

Result: `build/Release/OBVR.dll`.

The static runtime is preset (`MultiThreaded`) so that no redistributable has to sit next
to Oblivion.

### Linux without the Windows SDK — verification build

Confirms that everything compiles and links cleanly into a 32-bit Windows DLL, without a
Windows machine and without an SDK download. Possible because only `kernel32` and `msvcrt`
are needed and the import libraries are generated from `.def` files with `llvm-dlltool`.

Requires `clang`, `lld`, `llvm`, `cmake`, `ninja`.

```
cmake -B build --toolchain cmake/toolchain-linux-nosdk.cmake -G Ninja
cmake --build build
```

Builds without the C++ standard library and without exceptions. A verification
environment, not a comfortable one.

### Tests (native, on any platform)

```
cmake -B build-tests tests -G Ninja
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

- `trampoline_test` — the generated hook bytes against values worked out by hand,
  including the 4GB-patched case with a trampoline above 2 GB.
- `quaternion_test` — quaternion maths and the change of basis. **The important trick:**
  the cross-check runs against `EulerToMatrix`, which is visually verified in the game. The
  two implementations are deliberately independent (elementary axis matrices against the
  quaternion formula), otherwise the comparison would be worthless.
- `openvr_pose_test` — conversion of an OpenVR pose into a quaternion, all four branches of
  the trace case distinction, and the full chain to the Oblivion camera matrix.
- `openvr_backend_test` — the fallback without SteamVR. Windows only, since it calls
  `LoadLibrary`.
- `config_test` — INI parsing, above all the virtual-key code parser: decimal and hex, and
  the rejection paths that have to keep the previous setting rather than silently disabling
  the key. Windows only, since Config reads through `GetPrivateProfileString`. Each case
  writes its own file name, because Windows caches the contents of the most recently used
  INI.
- `rotation_test` — `EulerToMatrix` against its own definition rather than against another
  implementation. It is the reference the rest of the suite compares to, so a silent sign
  flip there would leave every other test green while agreeing with a wrong answer.
- `head_tracker_test` — each source, recenter semantics, and the regression guard that a
  hot reload with unchanged settings must not reset the recenter reference. Windows only.
- `plugin_path_test` — the two anchors and the buffer-too-small contract. Windows only.
- `look_control_test` - what happens to the look controls once a headset takes over: that
  the camera stops tilting, that turning still works, that the vertical look becomes height
  in third person and nothing at all in first, and the easing of both. It caught a real
  fault while being written, recorded below. Pure arithmetic, so it runs on Linux too.
- `head_offset_test` - the arithmetic of positional tracking: which way a lean moves the
  camera, that only the difference against the reference counts, that the lean is read in
  the frame the user recentered in, the lean limit, and the smoothing. Pure arithmetic, so
  it runs on Linux too.
- `frame_logic_test` — the per-frame decisions of the camera hook, lifted out of the
  callback into `camera/FrameLogic`: the recenter key edge, the point-of-view transition,
  and whether a periodic action is due. The edge is the one that matters. Without it a held
  key would recenter on every frame, taking the current pose as the new zero sixty times a
  second — and the symptom would be a camera that appears frozen, which points nowhere near
  the cause. Pure logic, so this one runs on Linux too.

**Deliberately not covered**, so nobody goes looking for it:

- `core/Memory` — `Verify` and `SafeWrite` take an address as a `UInt32` and cast it
  straight to a pointer. That is right for the 32-bit process OBVR is loaded into and
  truncates in a native 64-bit test build, so these are only exercisable from a 32-bit
  build. The bytes they transport are covered by `trampoline_test`.
- `camera/CameraHook`'s callback — it needs a live `CameraNode` and Oblivion's player
  pointer. What is left in it is the reading of game memory, the logging and the one line
  that multiplies the rotation onto the camera; every decision it used to make has moved to
  `camera/FrameLogic` and is covered by `frame_logic_test`.
- `core/Log` — writing to a file and to the debugger. Nothing to get wrong that a test
  would catch before a reader would.

### One the tests caught

Worth recording, because the reasoning was wrong rather than the typing. Easing between two
headings held as a cosine and a sine handles the seam at 360 degrees for free, and the
degenerate case is two headings pointing opposite ways. The first implementation looked for
it *after* the easing, on the grounds that the midpoint of the straight line between them is
the origin.

That is only true for a step of exactly half. At a step of 0.2, easing `(1, 0)` towards
`(-1, 0)` gives `(0.6, 0)`, which renormalises straight back to `(1, 0)`: the camera would
have sat still while the game turned, then flipped once the step grew past half. Opposite
headings are now recognised before the easing, from the dot product. A camera that turns
right round in one frame was cut rather than panned, so the target is taken as it stands.

---

## 8. Installing

1. Unpack [xOBSE](https://github.com/llde/xOBSE/releases/latest) (tested: 22.13) and copy
   `obse_1_2_416.dll`, `obse_editor_1_2.dll`, `obse_steam_loader.dll`, `obse_loader.exe`
   and the `Data` folder into the Oblivion directory.
2. `OBVR.dll` into `Data/OBSE/Plugins/`.
3. `OBVR.ini` next to `Oblivion.exe`.
4. For `Source=openvr`, the **x86** build of `openvr_api.dll` next to `Oblivion.exe`.
   SteamVR ships it under `bin/win32/`.
5. Start through the OBSE loader.

`OBVR.log` appears next to `Oblivion.exe`.

### Mod Organizer 2

MO2 virtualises the game's `Data` folder and nothing else. Its own issue tracker is blunt
about why the root cannot be virtualised: USVFS is installed after the load-time DLLs, so
from the game's point of view those files would not exist yet when it needs them. That is
why the separate [Root Builder](https://kezyma.github.io/?p=rootbuilder) plugin exists — it
copies or links root files into place for real, and names script extenders (SKSE, OBSE,
FOSE) as its main use case.

**xOBSE needs Root Builder.** `obse_loader.exe`, `obse_1_2_416.dll` and
`obse_steam_loader.dll` sit in the game root and cannot be delivered any other way. That is
xOBSE's constraint rather than OBVR's, and an MO2 user will already have it set up.

**OBVR itself does not.** It anchors its own files on `OBVR.dll` instead of `Oblivion.exe`:

| File | Where OBVR looks | Under MO2 |
| --- | --- | --- |
| `OBVR.ini` | next to `OBVR.dll` first, then the game root | virtualised, ships with the mod |
| `openvr_api.dll` | next to `OBVR.dll` first, then the default search | virtualised, ships with the mod |
| `OBVR.log` | game root, always | not virtualised, written for real |

Which makes the mod folder an ordinary MO2 mod, with no `Root` folder at all:

```
OBVR/
└── OBSE/
    └── Plugins/
        ├── OBVR.dll
        ├── OBVR.ini
        └── openvr_api.dll        (x86, from SteamVR's bin/win32)
```

Two reasons for preferring the plugin directory, beyond dropping the Root Builder
dependency:

- The INI follows the MO2 profile, so different profiles can carry different settings.
- Root Builder's own documentation lists `.ini files` among the usual exclusions. An
  `OBVR.ini` placed in a `Root` folder might quietly never be deployed, and OBVR would run
  on defaults without anyone noticing.

The log stays in the game root deliberately. Written into a virtualised path it would land
in MO2's Overwrite folder — correct behaviour, but awkward for the one file users get asked
to attach to a bug report.

Shipping everything through Root Builder instead still works: the layout is a `Root` folder
alongside the Data contents. Note that Root Builder ignores a mod **entirely** if it finds a
folder named `Data` inside `Root`.

### Steam Proton on Linux

xOBSE requires the loader to replace the launcher:

```
cd ~/.local/share/Steam/steamapps/common/Oblivion
cp OblivionLauncher.exe OblivionLauncher.exe.vanilla
cp obse_loader.exe OblivionLauncher.exe
```

Proton-CachyOS additionally ships a protonfix that points `OblivionLauncher.exe` at
`obse_loader.exe` anyway.

Starting without the Steam interface — a plain `proton run` aborts silently, the route has
to go through the Steam Linux Runtime:

```
STEAM_COMPAT_DATA_PATH=~/.local/share/Steam/steamapps/compatdata/22330 \
STEAM_COMPAT_CLIENT_INSTALL_PATH=~/.local/share/Steam \
~/.local/share/Steam/steamapps/common/SteamLinuxRuntime_4/_v2-entry-point \
  --verb=waitforexitandrun -- \
  /usr/share/steam/compatibilitytools.d/proton-cachyos-slr/proton waitforexitandrun \
  ~/.local/share/Steam/steamapps/common/Oblivion/OblivionLauncher.exe
```

---

## 9. Configuration (OBVR.ini)

```ini
[Camera]
HookEnabled=1          ; only read at startup

[Head]
Source=fixed           ; none | fixed | simulated | openvr | openxr
RecenterKey=46         ; virtual-key code, decimal or 0x hex; 46 = Del, 0 = off
FixedPitch=0.0
FixedRoll=20.0
FixedYaw=0.0
SimulatedYawDegrees=25.0
SimulatedPitchDegrees=12.0
SimulatedPeriodFrames=600

[Debug]
LogEveryFrames=0       ; 0 = off
ReloadEveryFrames=120  ; hot reload of the [Head]/[Debug] values, 0 = off
```

**The hot reload is essential while developing.** Without it every change to an angle costs
a full restart plus loading a save. With it the camera can be tuned while the game runs —
including switching sources.

`Source=simulated` drives a slow head movement and is the only way to check the whole chain
up to the camera matrix **without a headset**.

Note on the hot reload: `HeadTracker::Configure` only resets the recenter reference when the
source actually changed. It used to reset unconditionally, which would have undone every
recenter within `ReloadEveryFrames` once a real headset was attached.

Recentering sits on `RecenterKey`, default **Del** (`VK_DELETE`, `0x2E`), which vanilla
Oblivion leaves unbound so it cannot collide with a game action. `0` disables it. The value
takes decimal or hex with an `0x` prefix — Microsoft's virtual-key table lists the codes in
hex, so that is the form people copy, and silently ignoring it would look like the key
simply not working.

Polled once per frame with `GetAsyncKeyState`, and the reason is robustness rather than
speed. A `WH_KEYBOARD_LL` hook must be called on a thread that has a message loop, which a
plugin does not own; it sits in the system-wide input path, so every keystroke in every
application waits for it; and Microsoft documents that on Windows 7 and later a hook that
exceeds `LowLevelHooksTimeout` is *silently removed without being called, with no way for
the application to know*. A stuttering game is exactly where that happens. Microsoft steers
towards raw input instead, which would need a window to register against and a message
queue to drain.

This is the only reason OBVR imports anything from `user32`.

---

## 10. VR backend: why OpenVR and not OpenXR

The original roadmap had OpenXR. For a 32-bit game that is the wrong first choice.

### OpenXR and 32 bit

The official Win32 loader exists (in the NuGet package `OpenXR.Loader`, **not** in the ZIP
release). A 32-bit process ends up, through WOW64, at
`HKLM\SOFTWARE\WOW6432Node\Khronos\OpenXR\1\ActiveRuntime`. The sticking point is not the
loader but whether the runtime registered a 32-bit DLL there:

| Runtime | 32-bit OpenXR |
| --- | --- |
| SteamVR | only from **beta** 2.17.2 (June 2026); stable stood at 2.16 |
| Meta / Oculus | yes |
| VDXR (Virtual Desktop) | yes |
| Pimax | yes |
| Varjo | no |
| WMR | yes, but discontinued by Microsoft |

**For a Bigscreen Beyond that means: OpenXR goes through SteamVR — and 32-bit support there
is still beta.**

### OpenVR

`openvr_api.dll` has always existed for x86 (`bin/win32/` in Valve's repository). Valve
confirms it explicitly (ValveSoftware/openvr issue #1687):

> *"OpenVR supports 32-bit applications. On the other hand, the OpenXR implementation in
> SteamVR does not support them, as opposed to most other vendors OpenXR runtimes."*

Architecturally OpenVR is out-of-process anyway (`vrclient` ↔ `vrserver.exe`) — Valve
already built the 64/32-bit bridge.

### Three details that are easy to get wrong

All three were checked against Valve's header, not taken second-hand, and each one crashes:

- The global `VR_*` exports use `VR_CALLTYPE`, which is **`__cdecl`** (openvr.h line 2299).
  The FnTable function pointers use `OPENVR_FNTABLE_CALLTYPE`, which is **`__stdcall`**
  (openvr_capi.h line 21). Two calling conventions in one interface.
- The interface version is **`IVRSystem_026`**.
- `GetDeviceToAbsoluteTrackingPose` sits at **index 12**. `ComputeDistortionSet` at
  position 4 is missing from older listings, leaving anyone working from one an entry short.

### Precedent

[openRBRVR](https://github.com/Detegr/openRBRVR) — Richard Burns Rally from 2004, also 32
bit and D3D9, essentially the same starting position. It runs **entirely in-process** and
supports OpenVR *and* OpenXR through a backend switch. For rendering it uses a DXVK fork
with VR support (D3D9 → Vulkan), which solves the texture handover problem along the way.

A 64-bit helper process with shared memory (the way
[fear-vr](https://github.com/DR-89/fear-vr) does it for F.E.A.R.) would be heavily oversized
for reading a quaternion and stays the last resort.

### Under Proton

According to Proton's `Makefile.in`, `wineopenxr` is **not built for i386** (the reason
given there: not supported by SteamVR). Under Proton, OpenXR drops out completely.

---

## 11. VR hardware situation on the Linux test system

Tested on 2026-08-25 on CachyOS (kernel 7.2.0), GNOME/Wayland, NVIDIA.

### What works

The **Bigscreen Beyond is fully detected**:

```
USB:  35bd:0101 Bigscreen Beyond
      35bd:0105 Bigscreen Beyond Audio Strap
      28de:2102 Valve VR Radio  (2x)
      28de:2300 Valve Tundra Tracker
HID:  hidraw11 = Bigscreen Beyond   (writable, group wheel)
DRM:  card1-DP-2  status=connected  enabled=disabled
EDID: Display Product Name 'Beyond'
      Primary Use Case: Head-mounted Virtual Reality (VR) display
      Modes: 5088x2544, 3840x1920
```

And **SteamVR detects the HMD**:

```
lighthouse: HMD Model: Bigscreen Beyond
Active HMD set to lighthouse.LHR-58B456BE
Using existing HMD lighthouse.LHR-58B456BE
```

The run on 12 August still said `VRInitError_Init_HmdNotFound` — so lighthouse tracking has
since started working.

### What does not work

- `lighthouse: Unable to query MC Image size` — the Beyond's mura correction data is not
  read (on Windows the Bigscreen driver supplies it). Cosmetic, but a sign of incomplete
  driver support.
- `lighthouse: Enumerating displays... SDL says there are 2 video displays` — SteamVR only
  sees the two monitors, not the Beyond panel.
- **Starting SteamVR crashed the GNOME desktop.** A new login was required.
  GNOME/Wayland + NVIDIA + SteamVR direct mode is a known fragile combination.
- Steam keeps reporting: `Refusing to init SteamVR build 23791826 because it crashed.`

### Assessment

For **0.0.3 (reading head rotation only)** strictly speaking only the tracking is needed,
not the display output — and the tracking works. But as long as merely starting SteamVR
takes the desktop with it, this is not a viable development environment.

**Recommendation: Windows dual boot for everything from 0.0.3 onwards.**

Reasons:
1. SteamVR on Linux crashes the desktop here.
2. The Beyond needs its official driver on Windows anyway (display activation, mura
   correction) — on Linux there are only community workarounds for that.
3. OpenVR 32 bit is proven and well established on Windows.
4. Debugging a hook plugin with MSVC/Visual Studio is considerably more pleasant.

Linux remains useful for everything that does **not** need a headset: writing code, unit
tests, the cross build for verification, and camera tests with `Source=simulated`.

---

## 12. Pitfalls of the test environment (Linux/Proton)

Each of these cost one failed attempt:

- **Oblivion pauses when it loses focus.** The frame counter stands still as soon as the
  window is not active. It looks as though a hot reload did not take.
- **Synthetic input:** `xdotool` (XTEST) is ignored completely by the game. `ydotool`
  (uinput) works — but key presses only arrive when the Oblivion window is **really**
  focused (`xdotool windowactivate --sync`, then verify with `getactivewindow`). Mouse
  movement works without focus, which easily leads to the false conclusion that input is
  arriving.
- **Synthetic clicks do not arrive in the main menu at all**, while they work fine in a
  loaded game. The jump into the game has to be made by hand.
- **`proton run` on its own aborts silently** — the route has to go through
  `SteamLinuxRuntime_4/_v2-entry-point` (see section 8).
- **Steam's launch pipeline** occasionally hangs at `ProcessingShaderCache` waiting for a
  GUI answer.

---

## 13. Next step: 0.0.5, pictures in the headset

0.0.1 to 0.0.4 are verified in the game. What remains is the half OBVR has not touched at
all: it reads from VR but has never written to it. 0.0.5 closes that loop — a frame loop, a
texture per eye, and a test image visible in the headset. Not Oblivion's world yet; that is
0.1.0. The point of the intermediate step is that it separates two things which would
otherwise fail together, and indistinguishably: talking to the compositor correctly, and
getting Oblivion's pixels out of Direct3D 9.

### What the compositor requires, and where it bites

Four findings, each read from a source rather than recalled. They are set down here because
three of them contradict decisions OBVR has already made.

**OBVR has to stop being a background application.** `src/vr/OpenVRTypes.h` picks
`VRApplication_Background` and says why: as a scene application it would claim the
compositor and take the scene away from whatever SteamVR is showing. That reasoning was
right for reading poses and is exactly what has to change now, because claiming the scene
*is* the feature. This is not a matter of taste. `Submit` checks the application type and
returns `VRCompositorError_IsNotSceneApplication` to anything that is not
`VRApplication_Scene`; `WaitGetPoses` does the same, and additionally returns
`VRCompositorError_DoNotHaveFocus` and throttles itself to 10 Hz when another application
holds focus. So the fallback path matters more than before, not less: a machine without a
headset must still get the game it had.

**`IVRCompositor` is a second FnTable, with its own indices.** From `openvr_capi.h`, in
order from the top of `VR_IVRCompositor_FnTable`:

| Index | Function |
| --- | --- |
| 0 | `SetTrackingSpace` |
| 1 | `GetTrackingSpace` |
| 2 | `WaitGetPoses` |
| 3 | `GetLastPoses` |
| 4 | `GetLastPoseForTrackedDeviceIndex` |
| 5 | `GetSubmitTexture` |
| 6 | `Submit` |

The same calling-convention trap applies as for `IVRSystem`: the global `VR_*` functions
are `__cdecl`, the pointers inside the table `__stdcall`. See the warning at the top of
`OpenVRTypes.h`, which is not repeated per interface.

**The compositor owns the frame loop, not OBVR.** `WaitGetPoses` blocks until the right
moment to start rendering and hands back the poses to render with; it is the clock. That
sits awkwardly beside the camera hook, which runs on Oblivion's clock. Which of the two
drives the other is the open design question of 0.0.5, and it should be answered before any
code is written rather than discovered afterwards.

**`Submit` takes no Direct3D 9 texture, and there is no flag that makes it.** `ETextureType`
has no D3D9 entry at all: `TextureType_DirectX` is an `ID3D11Texture`, then OpenGL, Vulkan,
IOSurface, DirectX12, DXGISharedHandle, Metal, Reserved, SharedTextureHandle.
`TextureType_DXGISharedHandle` is documented as overlay-only. `GetOutputDevice` lists D3D9
as "Not Supported". The one D3D9-shaped thing in the API, `GetD3D9AdapterIndex`, is for
taking the headset over as a fullscreen exclusive display — the old extended mode, not
compositor submission.

### The D3D9 problem, sharpened

0.0.5 sidesteps this by rendering its test image with a D3D11 device of OBVR's own. 0.1.0
cannot, and the constraint is tighter than "a bridge is needed":

**Plain Direct3D 9 cannot share surfaces at all.** Microsoft's *Surface sharing between
Windows graphics APIs* is unambiguous: "Direct3D 10.0, Direct3D 9c, and older Direct3D
runtimes do not support shared surfaces. System memory copies will continue to be used for
interoperability." `IDirect3DDevice9::CreateTexture` documents `pSharedHandle` as
"Reserved. Set this parameter to NULL", shareable only on the Vista-era (9Ex) runtime. An
attempt on a plain device fails with `Device is not capable of sharing resource`.

D3D9**Ex** can share, unsynchronised, and `ID3D11Device::OpenSharedResource` documents the
D3D9→D3D11 route with its restrictions: 2D only, one mip level, default usage, write only,
no MSAA, bind flags `SHADER_RESOURCE | RENDER_TARGET`, and only `R8G8B8A8_UNORM`,
`R10G10B10A2_UNORM` or `R16G16B16A16_FLOAT`.

Oblivion is from 2006 and creates a plain D3D9 device. So the two candidate routes are:

- **Force the game onto D3D9Ex**, through a `d3d9.dll` wrapper that hands back an
  `IDirect3D9Ex`, then share into D3D11 and submit. Keeps OBVR dependency-free, which has
  been a deliberate property so far. Unverified: whether Oblivion tolerates a 9Ex device —
  the runtimes differ in `D3DPOOL_MANAGED` handling and in device-lost behaviour, and that
  has to be tried rather than argued.
- **Let DXVK render in Vulkan** and submit Vulkan textures. Two independent precedents do
  this for D3D9 games: [openRBRVR](https://github.com/Detegr/openRBRVR) and
  [l4d2vr](https://github.com/sd805/l4d2vr).

**DXVK is the chosen route.** Two things decided it, and one of them corrects an earlier
assumption in this document.

**No fork is needed.** l4d2vr ships a modified DXVK, which made the route look like it cost
a large maintained fork. It does not: stock upstream DXVK already exposes public D3D9
interop, in `src/d3d9/d3d9_interfaces.h`.

| Interface | Queried from | Yields |
| --- | --- | --- |
| `ID3D9VkInteropInterface` / `…1` | `IDirect3D9` | `VkInstance`, `VkPhysicalDevice`, enabled instance extensions |
| `ID3D9VkInteropDevice` | `IDirect3DDevice9` | `VkInstance`, `VkPhysicalDevice`, `VkDevice`, the render queue, image layout transitions |
| `ID3D9VkInteropTexture` | `IDirect3DTexture9` / `IDirect3DSurface9` | `VkImage` plus its `VkImageCreateInfo` and `VkImageLayout` |

So OBVR stays a plugin that asks a `QueryInterface` question, rather than a project that
maintains a graphics driver. That is a different order of cost entirely.

**Under Proton it is already there.** Oblivion's D3D9 goes through DXVK to Vulkan whether
OBVR wants it or not, so a route that fights that is one that works on Windows and not on
Linux.

**But Windows comes first.** The stated order, as of 2026-08-25, is: get VR working on
Windows, then Linux. That does not change the destination, and it does weaken the argument
just made — under Proton DXVK costs nothing, on Windows it is an extra file from a project
that does not support Windows. The remaining case for DXVK still stands on its own: two
precedents, no fork needed, and it is advice this game gets anyway for reasons that have
nothing to do with VR. But the risk has moved from the second platform to the first, and
that is precisely what the D3D9Ex alternative below is being kept for.

#### What "depends on DXVK" actually means

Not an installation. DXVK on Windows is a single `d3d9.dll` beside `Oblivion.exe`, taken
from the **x32** directory of a release because Oblivion is a 32-bit process. Under Proton
it ships with Proton and needs nothing. Independently of VR it is already common advice for
this game — it lifts the 32-bit video memory ceiling and moves work off the single core
Oblivion is stuck on — and DXVK's own maintainers test against Oblivion 2006 directly
(issue #4862, 2025).

Three real costs, none of them fatal but all of them the user's problem rather than OBVR's:

- **DXVK does not officially support Windows.** Its own wiki: "While using DXVK on Windows
  may generally work […] we do not support it officially. Many issues with running DXVK on
  Windows are outside of our control." Linux is the supported platform, which for this
  project is the right way round, but it has to be said plainly to anyone on Windows.
- **`d3d9.dll` is contested ground.** ENB and several other Oblivion mods want to be that
  same file. Whatever OBVR does here has to coexist with a chain that already exists, or
  say clearly that it cannot.
- **The game root is not virtualised by Mod Organizer 2.** OBVR's own files avoid this by
  anchoring on the plugin DLL under `Data`, but `d3d9.dll` cannot: it has to sit next to the
  executable, so MO2 users need Root Builder or a manual copy for that one file. The
  property "OBVR needs no Root Builder" survives only for OBVR's own files.

**Both things that were unverified here are now settled, and both in favour of the route.**

**Every field OpenVR needs is exposed.** `VRVulkanTextureData_t` wants an instance, a
physical device, a device, a queue, a queue family index, and the image with its format and
size. `ID3D9VkInteropDevice::GetVulkanHandles` gives the first three;
`GetSubmissionQueue(VkQueue*, uint32_t* pQueueIndex, uint32_t* pQueueFamilyIndex)` gives the
next two - the family index was the specific doubt, and it is right there in the signature;
`ID3D9VkInteropTexture::GetVulkanImageInfo` gives the rest. The same interface also carries
`TransitionTextureLayout`, `FlushRenderingCommands` and
`LockSubmissionQueue`/`ReleaseSubmissionQueue`, which is precisely the set needed to hand an
image over safely. DXVK built this for this.

**DXVK asks OpenVR for its extensions by itself.** `VrInstance` in `src/dxvk/dxvk_openvr.cpp`
calls `GetVulkanInstanceExtensionsRequired` and `GetVulkanDeviceExtensionsRequired` while
building the Vulkan instance and enabling adapter extensions. On by default on Windows.
**Do not set `DXVK_NO_VR=1`** - that is the one switch that turns this off, and it would fail
late and confusingly.

The choice of route does not block 0.0.5 in any case: proving the compositor connection,
the frame timing and the projection maths is worth the same either way.

#### Kept open: D3D9Ex, and why both could stand side by side

DXVK is the route to build first, not the route to build only. The D3D9Ex alternative is
recorded here in full because it may yet be needed, and because the reason to keep it is
not sentimental.

**The route.** A `d3d9.dll` wrapper hands the game an `IDirect3D9Ex` instead of an
`IDirect3D9`, which buys the shared surfaces plain D3D9 does not have. From there
`ID3D11Device::OpenSharedResource` opens the surface on a D3D11 device and `Submit` takes
it as `TextureType_DirectX`. Restrictions as documented above: 2D, one mip level, default
usage, write only, no MSAA, `SHADER_RESOURCE | RENDER_TARGET`, and one of `R8G8B8A8_UNORM`,
`R10G10B10A2_UNORM`, `R16G16B16A16_FLOAT`.

**What it buys.** OBVR stays dependency-free, which has been a deliberate property from the
start and is why the mod loads on a machine with nothing installed but the game. It also
needs no file the user has to fetch, and nothing in the game root beyond what a wrapper
would put there anyway.

**What is unverified, and cannot be argued either way.** Whether Oblivion tolerates a 9Ex
device at all. The two runtimes differ in `D3DPOOL_MANAGED` handling — 9Ex removes the
managed pool — and in device-lost behaviour, where 9Ex mostly does not lose devices and a
game written to expect that it does may take a path that never runs. A 2006 engine has no
reason to be careful about either. This has to be tried on the actual binary; no amount of
reading settles it.

**Why both is a real option rather than a hedge.** They fail in different places. DXVK is
unsupported on Windows by its own maintainers and contests `d3d9.dll` with ENB; D3D9Ex
depends on a 2006 engine tolerating a runtime it was never written for. Neither risk covers
the other. And the seam between them is narrow: both end at `Submit` with a texture and
bounds, differing only in what kind of texture and where it came from. If the eye textures
are produced behind one interface with two implementations, choosing between them is a
setting rather than a rewrite — the same shape `TrackerSource` already has for head poses,
which is why that pattern is worth reusing rather than reinventing.

**Tried on the binary, 2026-09-03: Oblivion does not tolerate a 9Ex device.** The
question above was settled the only way it could be. `Debug.D3D9ExProbe=1` makes OBVR hand
the game an `IDirect3D9Ex` factory (from `Direct3DCreate9Ex`, which both Microsoft's
runtime and DXVK export) and a device made by `CreateDeviceEx` — the device with the 9Ex
semantics, no managed pool and no device loss. Three runs through the headless harness,
each with the crash dump moved aside first:

| Run | `d3d9.dll` | Probe | Result |
| --- | --- | --- | --- |
| native control | Microsoft's (DXVK moved aside) | off | main menu reached, 96 log lines, no dump |
| native 9Ex | Microsoft's | on | `CreateDeviceEx` returned 0, then a crash dump, 52 log lines |
| DXVK 9Ex | DXVK | on | `CreateDeviceEx` returned 0, then a crash dump, 52 log lines |

Both 9Ex runs die at the same place: the log ends right after the HUD's first dynamic
vertex buffer is created and before the first 2D pass, on both runtimes alike. The logs are
in `docs/verification/OBVR-d3d9ex-*.log`. What exactly the engine trips over was not
taken from the dump; the managed pool is the obvious suspect, since it is the first thing a
2006 engine does with a device and the one thing 9Ex refuses, but that is a reading, not a
measurement. Either way the route is closed: the dependency-free alternative to DXVK would
need a runtime the game cannot run on. The probe stays in the code as the experiment
anyone can repeat.

### Alternate eye rendering was tried, and the compositor said no

Built, switched on, and it does not work - `docs/verification/OBVR-aer-refused.log` is the
record. SteamVR fell back to its Home scene and OBVR showed nothing.

**The log is decisive by what it does not contain.** No `stopped rendering`, no failed
`Submit`, no error of any kind: every call reported success. The only thing different from
the working run was that one eye was submitted per frame instead of two.

So the question this document flagged as unestablished has an answer, and it is the
unfavourable one: **the compositor counts a frame as delivered only when both eyes have been
submitted.** A single eye returns success and is not a frame, and after ten such non-frames
the scene fades out exactly as the documentation says it does for an application that has
stopped submitting.

Worth noting how that failure presented. Nothing failed. Had it not been written down in
advance as the thing that would decide whether AER works at all, the search would have
started from "why is Submit silently broken" rather than from "Submit is fine, the frame is
incomplete".

Confirmed in passing: `Head: eye separation 62.0 mm, half of it 2.17 Oblivion units`. The
conversion works, and the camera offset it feeds is correct - it simply had nowhere to go.

**What AER needs instead.** Both eyes every frame, with the eye waiting its turn showing a
kept copy of its own last picture. That means OBVR owning two images rather than borrowing
one, and copying into them once a frame.

### Alternate eye rendering, second attempt

Built. `src/render/EyeMirror.{h,cpp}` owns two pictures, one per eye; `render::HeadsetRenderer`
copies the back buffer into whichever eye that frame was drawn for and submits **both** every
frame. Seen in a headset - see the two faults that first run exposed, below.

**The plan recorded above was wrong in one place, and the correction is the interesting
part.** It said `CreateRenderTarget` at index 28. That would have produced an image that is
perfectly good to draw into and impossible to submit. In DXVK, `D3D9CommonTexture::CreatePrimaryImage`
adds the sampled bit under

```cpp
if (!m_desc.IsAttachmentOnly || (!isRT && !isDS))
  imageInfo.usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
```

and `CreateRenderTargetEx` sets `IsAttachmentOnly = TRUE` while `CreateTexture` sets it
`FALSE`. So a standalone render target surface carries `TRANSFER_SRC` but not `SAMPLED`,
SteamVR requires both, and usage is settled when an image is created - there is no
transition that repairs it afterwards.

Hence `IDirect3DDevice9::CreateTexture` at index **23**, with `D3DUSAGE_RENDERTARGET`, and
`GetSurfaceLevel(0)` for the surface `StretchRect` writes into.

That is second hand: read through DeepWiki against `doitsujin/dxvk` rather than out of a
checked-out tree, and it is flagged as such rather than presented as read. It does not have
to be trusted. `EyeMirror::Create` reads the usage flags back off the image it actually
made and writes them to the log whether they pass or fail, and `IsSubmittableImage` refuses
the frame if the bit is absent. The first line of the next in-game log settles it on the
machine where it matters, which is better evidence than any source would have been.

**What was read first hand** is every vtable index, out of this machine's own Windows SDK
header at `C:/Program Files (x86)/Windows Kits/10/Include/10.0.26100.0/shared/d3d9.h`,
counted from `DECLARE_INTERFACE_` order: `Present` 17, `GetBackBuffer` 18, `CreateTexture`
23, `CreateRenderTarget` 28, `StretchRect` 34, `IDirect3DTexture9::GetSurfaceLevel` 18,
`IDirect3DSurface9::GetDesc` 12. All of them live in `src/render/D3D9Types.h` and are pinned
by `d3d9_types_test`, which also runs the lookup against a fake vtable rather than only
comparing numbers to themselves.

Those indices are worth a test for how they fail. A wrong slot does not report an error - it
calls a different method with this method's arguments, and under `__stdcall` the callee pops
what it thinks it was given, so the stack unbalances and the crash lands somewhere with no
connection to Direct3D at all.

**The order within a frame matters and is not obvious.** `StretchRect` puts work on the very
queue the bracket locks, so the copy has to happen *before* the queue is taken:

1. `StretchRect` back buffer into this eye's texture - plain D3D9, nothing held
2. read both images' layouts, because a layout is where the image *will* be after the flush,
   and something has drawn into them since they were made
3. flush, lock the queue, transition both into `TRANSFER_SRC_OPTIMAL`
4. submit left and right
5. transition both back, still under the lock, then unlock

Steps 3 and 5 are `render::InteropBracket`, which `GameFrame` was rebuilt on top of at the
same time. One owner for that sequence rather than two nearly-identical copies: getting the
undo half wrong does not produce a wrong picture, it produces a frozen game with an empty
log, and a second copy is exactly how one of the two ends up missing a step.

**The format is asked for, not assumed.** `EyeMirror::Create` reads the back buffer's
`D3DSURFACE_DESC` and matches it. `StretchRect` between differing formats is a conversion the
runtime may refuse, and a refusal arrives as one failed call per frame with nothing saying
which of the two formats was wrong.

**The first frame fills both eyes** rather than one. Otherwise the eye that is not drawn
first gets submitted once holding whatever an uninitialised render target happens to contain
- a flash of something in one eye at precisely the moment the wearer is looking for whether
this works at all.

**What it costs:** one full-screen GPU copy per frame, and two eyes holding pictures drawn one
frame apart. The second is the real artefact - a disparity that is time rather than distance
on anything moving quickly. Both were known before this was built and neither is a surprise.

**Still not established:** whether the usage bits come out right (the log answers it), and
whether the picture is one frame stale, which it still is - the submit happens from the camera
hook, before the frame is drawn, and moving it to `Present` at index 17 is a separate change.

### Alternate eyes reached a headset, and showed two faults

`docs/verification/OBVR-aer-first-light.log` is the record. Both eyes were delivered, the
compositor kept the scene, and Oblivion was visible in stereo. Reported from the headset:
the picture was unstable and flickered when the head moved sideways, and the world looked
too large - the middle of the frame was visible but the HUD had left the view entirely.

Neither symptom needed guessing at. Both follow from what the log says.

**Confirmed first, because it was the open question.** `Mirror: 2560x1440 D3DFORMAT 22,
Vulkan format 44, usage 0x00000017 - submittable`. `0x17` is `TRANSFER_SRC | TRANSFER_DST |
SAMPLED | COLOR_ATTACHMENT`, so `CreateTexture` with `D3DUSAGE_RENDERTARGET` does carry the
sampled bit that a surface from `CreateRenderTarget` would not. The DeepWiki reading was
right, and it is now read back off the image itself rather than taken on trust.

#### Fault one: each eye was shown the other eye's viewpoint

The submit runs from the camera hook, which fires while the camera is being computed -
before the frame is drawn, not after. So the back buffer still holds the *previous* frame,
drawn from the previous frame's camera position, and under alternate eyes that is the other
eye.

Copying it into `request.isLeftEye` therefore handed the left eye the right eye's view and
the right eye the left's, every frame. That is not a lost depth cue. It is stereo with the
disparity inverted, which the eyes cannot fuse, and it presents exactly as reported: an
unstable picture that gets worse the more the head moves sideways.

`frame_logic_test` warns about precisely this failure - "the wearer would see each eye
showing the other's viewpoint, which is worse than no depth at all" - and could not catch
it, because the swap does not happen in the alternation. It happens in the one-frame gap
between deciding which eye a frame is for and reading the picture that was drawn for the
previous one.

The fix is `!request.isLeftEye`, with the reasoning written out where it is used. It is
correct only while the submit stays ahead of the drawing; moving the submit to `Present` at
vtable index 17 would invert it again, and the comment says so.

#### Fault two: the world was magnified, and stretched

Measured, from the numbers in the log rather than by eye. Oblivion renders 2560x1440 at
`fDefaultFOV 75`, which is a frustum 1.5347 wide in tangents and 0.8632 tall. The left eye
asks for 1.9766 by 1.9918.

The old code gave each eye a fixed 80% of the frame's width and all of its height:

| | frame tangents shown | eye tangents filled | magnification |
|---|---|---|---|
| across | 0.8 x 1.5347 = 1.2277 | 1.9766 | **1.61x** |
| down | 1.0 x 0.8632 = 0.8632 | 1.9918 | **2.31x** |

So the world was 1.61 times too large across, 2.31 times too large down, and therefore
stretched by 1.43 - taller than wide. A HUD that lives at the edges of a 16:9 frame is
pushed out of sight by either figure on its own.

`render::PlacePicture` replaces the fixed fraction. It takes the eye's frustum and the
game's field of view and works out where the frame belongs at a scale of one to one:

- the game's frustum in tangents, from its horizontal field of view and the frame's aspect
  ratio - both are needed, since an angle alone says nothing about how tall a picture is
- the share of the eye's view that covers: 0.776 across, 0.433 down, on this hardware
- centred on the eye's view axis rather than on the texture
- anything reaching past the texture cut out of the destination *and* out of the source in
  the same proportion, because trimming only one slides the picture instead of cropping it

The eye textures are now the size the headset asked for rather than the size of the back
buffer, blacked out once with `ColorFill` (vtable index 35), and Oblivion's frame is
`StretchRect`ed into a destination rectangle inside them. `Submit` is then given no bounds
at all: the texture already covers exactly that eye's frustum, so cropping it again would
magnify what was just made life-sized.

**The margin is black by design.** A 16:9 frame at 75 degrees does not fill a headset's
field of view, and it cannot be made to without either magnifying the world or asking
Oblivion to render at something like 120 degrees across - and the second pushes the HUD off
the edge just as surely. `Render.GameFovDegrees` in the INI is what the sum is done against;
raising Oblivion's own `fDefaultFOV` and matching it here fills more of the view.

**The vertical convention is now settled, and it was the other way round.** The reading
above - "top" at v = 0 - put the picture's centre at 0.602 of the texture's height, and the
next run reported it sitting too low by about that much. `bottom / height` puts it at 0.398,
which is where it belongs. So the texture's v grows opposite to the frustum's own vertical
axis, which is precisely what Valve's wiki means when it says the two edges are named
backwards.

A consistency check agrees. Both eyes report a larger `|top|` than `|bottom|`, so under this
reading the eye sees further down than up - the usual shape of a headset frustum, the brow
sitting closer to the lens than the cheek.

Measured rather than deduced, and it took one run because the assumption had been written
down beforehand as the thing to look at. `eye_geometry_test` now pins the direction as well
as the number, so it cannot quietly drift back.

**Unchanged and still true:** the picture is one frame stale, and the two eyes hold pictures
drawn one frame apart. The first is fixable by submitting from `Present`; the second is what
alternate eye rendering is.

**Also unchanged:** the mono path still uses the old fixed bounds, so `Stereo=none` shows
the same magnified, stretched picture it always did. Left alone deliberately - it is the
fallback, it is known to work as it is, and changing the thing being fallen back to in the
same breath as the thing being fixed would leave two candidates for any new fault.

### Alternate eyes works

`docs/verification/OBVR-aer-working.log` records the run that came out right. Reported from
the headset: picture centred, black bars at the edges. Nothing in the log failed - fifty-
seven lines, and the only one that is not a plain statement of fact is a single
`OpenVR: no valid HMD pose yet` during startup.

That is the whole of 0.1.0's stereo half working: Oblivion drawn once per frame from
alternating eye positions, both eyes submitted every frame out of pictures OBVR owns, laid
into each eye's frustum at the angle the frame actually covers.

Three faults were found and fixed across three runs, and each one was found from the log
rather than by guessing:

| run | symptom | cause |
|---|---|---|
| 1 | nothing, SteamVR Home | one eye per frame is not a frame |
| 2 | unstable, flickering when the head turned | each eye shown the other eye's viewpoint |
| 2 | world too large, HUD out of view | fixed 80%/100% bounds, unrelated to either frustum |
| 3 | picture a fifth of the view too low | frustum's vertical axis runs opposite to the texture's |

The pattern worth keeping: every one of those was written down as a risk *before* it
happened - the both-eyes question in the first commit, the stale-frame gap in the second,
the vertical convention in the third. Each symptom therefore arrived already attributed, and
each cost one line of code rather than a search.

### The black bars, and the one question left open

The bars are not a fault. A 16:9 frame does not fill a headset's field of view, and the
margin is what honesty about the angular scale looks like. The alternative is magnifying the
world, which is exactly the fault that was just removed.

What is *not* settled is how to read Oblivion's `fDefaultFOV` when the game is not rendering
at 4:3, and it changes the size of the world by a third:

- **as a horizontal field of view at the current resolution** - 75 across, 46.7 down at
  2560x1440. This is what OBVR does today, `Render.GameFovIsFor4x3=0`.
- **as a 4:3 figure, with the horizontal widening** - 91.3 across, 60 down at the same
  resolution. `Render.GameFovIsFor4x3=1`.

At 4:3 the two are identical, which is why nobody had to choose and why the documentation
does not answer it. The Construction Set wiki says `SetCameraFOV` "sets the camera's
horizontal field of view", vertical following at 5:4 in degrees - and 5:4 in degrees is
exactly what a 4:3 image gives at 75 degrees, so that sentence describes a 4:3 screen and
settles nothing about a wide one.

Pointing the other way: the Widescreen Gaming Forum calls Oblivion's widescreen support a
"perfect implementation ... whose example should be studied by all developers", and by their
own vocabulary a picture that loses vertical field of view on a wide screen is a fault, not
a perfect implementation. That argues for the second reading. The page never says it
outright, so both are built and the setting chooses.

**Why this is hard to see and easy to miss.** Getting it wrong does not stretch anything -
both readings preserve the shape and change only the size, evenly in both axes. There is no
distortion to notice, only a scale, and a scale has nothing to be compared against from
inside. The way to tell is to look at how big things are: doorways, hands, how far away a
person standing next to you feels.

It also happens to be the answer to the bars. The second reading fills 93% of the view
across instead of 78%. That is not a way of stretching the picture to fit - if it looks
right, it is right, and the fuller view is what being right looks like.

`eye_geometry_test` pins both readings, their agreement at 4:3, and the exact third between
them at 16:9.

### The pose the compositor assumes

Reported from the headset: looking straight ahead was good, moving the head made the world
morph, and it caused motion sickness. That is not alternate eyes and not latency. It is
drawing with a pose the compositor does not know about.

From Valve, on [ValveSoftware/openvr issue #518](https://github.com/ValveSoftware/openvr/issues/518):

> Reprojection corrections are applied based on the poses returned by WaitGetPoses. **We
> assume you render the frames passed to Submit using the poses returned by the previous
> WaitGetPoses. Rendering using other poses will result in incorrect behavior.** [...] We
> don't have any interface to allow the application to specify which poses were used to
> render the scene textures passed to Submit, and instead always assume the values returned
> by WaitGetPoses were used.

OBVR called `WaitGetPoses`, discarded the poses, and asked `GetDeviceToAbsoluteTrackingPose`
separately with a prediction time of zero. Two faults in one:

1. The compositor reprojected each frame to correct for the difference between the pose it
   assumed and a pose that was never used. Warping against a wrong reference *is* a world
   that morphs, and it worsens with how fast the head turns.
2. The pose asked for described where the head was at the moment of asking, not where it
   would be when the image lit. Valve's own figure for that gap is around 25 ms - a frame to
   render, a frame to scan out, plus running start.

The order was half the fault. It was read the head, move the camera, submit, *then* wait -
so the poses arrived a frame after they were wanted, which is presumably why they looked
worth discarding. It is now the order the OpenVR overview gives: wait, render, submit.

Fixed. Not yet confirmed in a headset - that is the next run.

### Filling the headset's field of view, and how other mods do it

The black margin is not a bug and it cannot be cropped away. Oblivion renders 75 degrees
across a 16:9 frame - measured, not assumed: `Mirror: measured Oblivion's own frustum - 75.0
degrees across, 46.7 down`. Each eye wants about 88.6 degrees in *both* directions. A frame
that shape does not cover a view that shape, and stretching it to fit is the magnification
fault that was already removed once.

There are three ways out, and the third is what mods that actually fill the view do.

**Raise `fDefaultFOV`.** At 120 degrees the vertical would finally reach the eye's, at the
cost of throwing away well over half the width and pushing Oblivion's HUD - which lives at
the frame edges - entirely out of the cropped region. Cheap, and it trades one complaint for
another.

**Render square.** `iSize W` and `iSize H` equal makes the frame's shape match the eye's. At
2560x2560 and 75 degrees the fill goes from 77% x 43% to about 78% x 77%; at 89 degrees it is
close to complete. Costs 1.78x the pixels and still pushes the HUD outward.

**Replace the projection matrix per eye.** The game is made to render *with the eye's own
frustum* - asymmetry included - so the frame is the eye's view rather than a rectangle laid
inside it. No margin, no crop, no magnification, and the asymmetry stops being something
`PlacePicture` has to compensate for geometrically.

Two mods with architecture close enough to be worth reading:

- **[daniel-lynch/bo1-vr](https://github.com/daniel-lynch/bo1-vr)** — the nearest relative
  found. A 32-bit D3D9 game, injected in-process, handing frames to the compositor through
  DXVK's `ID3D9VkInterop*` interfaces, with DXVK's 32-bit `d3d9.dll` required rather than
  optional. Exactly OBVR's route. Its description states plainly: "**Stereo rendering** —
  two scene renders per frame, per-eye projection with the headset's own FOV", and head
  tracking "hooked into the engine's `R_SetViewParms`".
- **[praydog/FEAR2VR](https://github.com/praydog/FEAR2VR)** — hooks
  `CLTRenderer_SetupPassPerspective`, described in its own source as "the one call that
  decides what the next DrawScene sees", taking camera transform, field of view in radians,
  and a normalised viewport.

The pattern in both: **hook the engine's own view setup, not Direct3D's matrix state.** That
gets the projection *and* the second render pass from the same place, because the function
that sets up a view is the function you call twice.

For Oblivion that means finding Gamebryo's equivalent - where `NiCamera`'s frustum is
established for a render pass. Not found yet, and it is the next thing worth looking for. It
would replace three things at once: the black margin, the geometric compensation in
`PlacePicture`, and alternate eyes itself.

**And it is the answer to the flicker too.** Under alternate eyes each eye gets a new picture
only every second frame - at 55 fps that is roughly 27 Hz per eye, with one eye holding a
stale image while the other changes. No amount of latency work touches that; it is what
drawing once per frame means. Two passes per frame is the fix, and per-eye projection is how
the second pass knows what to draw.


### The window was step three, and there is no step four worth writing

The window resize worked - `fullscreen cleared, and the window resized from
320x240 to 2560x1440`, the swapchain came up at 2560x1440, and the game ran
stably at a 3200x3200 frame. What the run showed instead is that the frame was
never the whole story. The intro films arrived as a smaller picture in the
upper part of the view: the 2D layer is laid out at the resolution Oblivion
believes in, 2560x1440, into the top-left corner of the 3200x3200 frame it was
actually given. And the menus stopped being clickable, because the mouse is
mapped against yet another reading of the resolution.

So the resolution is decided in at least three places - the device, the 2D
layout, the mouse mapping - and CreateDevice only reaches the first. Patching
the places one at a time is the wrong shape of fix: each patch surfaces the
next disagreement as a new symptom. The choice is between teaching every place
the same lie (the internal iSize settings exist, xOBSE reaches them through
IniSettingCollection) and not needing the lie at all.

Dual pass does not need the lie. The scene renders into OBVR's own eye-sized
targets at whatever resolution is wanted, the game's frame keeps the size the
game chose, mouse and 2D layout stay true, and the 2D layer goes to its own
target and its own overlay - which also fixes menu placement and click
alignment properly instead of through a flat copy of the back buffer.
`SetGameResolution=0` until then, and the switch's comment says why.

### The window was the missing third step

`SetGameResolution` is on again, and now sizes the window as well as the frame.

Three things have to happen together, and the first attempt did two of them:

1. the back buffer is created at the wanted size, in `CreateDevice`
2. the fullscreen flag is cleared, because a square frame is not a display
   mode and no driver can switch a monitor into one
3. **the window is sized to the resolution the game asked for**

Step 3 is not housekeeping. In exclusive fullscreen Direct3D sizes the game's
window itself, so Oblivion never does - and windowed, that stops happening.
The window kept the 320x240 it was created with, DXVK built the swapchain at
that size behind a 3200x3200 back buffer, the mouse was mapped against those
320x240 pixels, and the device was lost outright.

The size asked for is the game's own, not the screen's. Oblivion lays out its
interface and maps its mouse against the resolution it believes in, which is
what stood in `D3DPRESENT_PARAMETERS` before OBVR changed it. Giving the window
exactly that keeps all of those calculations true and leaves the enlarged back
buffer doing the one thing it is for: more pixels behind the same picture,
scaled down on the way to the screen. The client area is what is set, and the
border is measured rather than assumed to be zero.

### The anchor keeps the heading and nothing else

`LevelPose` is back to yaw alone, by decision rather than by accident.

It briefly kept pitch, to put the picture where the wearer was looking. That
worked, and was rejected for a better reason than it was written: in the world
the recenter key turns the wearer to face a direction and does not change how
high they are looking, because vertical aim belongs to the game. An anchor
that kept pitch would make one key mean two different things depending on
whether a menu was open.

What it costs is stated in the code rather than left to be rediscovered: the
picture hangs at eye level, not where the wearer happens to be looking, so
pressing the key while looking down leaves it above the line of sight. That is
what a screen on a wall does.

### The frame is the game's size again, and the reason is a window nobody sized

`SetGameResolution` is off. It worked - the frame really was created at
3200x3200, and the picture was visibly better for it, both from the extra
pixels and from the end of the vertical stretch that a 16:9 frame on a square
eye had always been. It was turned off because of what came with it:

```
- Windowed:           true
Presenter: Actual swapchain properties:
  Buffer size:  320x240
err: DxvkSubmissionQueue: Command submission failed: VK_ERROR_DEVICE_LOST
```

Clearing the fullscreen flag was necessary - a square frame is not a display
mode and the driver cannot switch a monitor into one. But it was only half the
change. In exclusive fullscreen Direct3D sizes the game's window itself, so
Oblivion never had to; windowed, that stops happening and the window stayed at
the 320x240 it was created with. A 3200x3200 back buffer presenting into a
320x240 window is what the mouse was mapped against, and the GPU eventually
lost the device.

So the next attempt at this owes a third step: size the window as well. It is
the game's own HWND, arriving as `focusWindow` and `hDeviceWindow`, and it
wants the screen's size with no border. Until that is written, `SetGameResolution=0`
and the frame is 2560x1440 fullscreen, which is where it was.

What was measured and is worth keeping: the viewport is the whole frame,
`x=0..3200 y=0..3200`, on menu frames and world frames alike. Oblivion draws
into all of a frame it did not choose the size of. The theory that it kept
laying its 2D layer out at 2560x1440 inside a larger frame is wrong.

### Levelling an anchor took the pitch out with the roll

A flat picture is anchored to a pose, and that pose was levelled before use.
Levelled meant flattened to yaw alone - no pitch, no roll - so the picture
hung at eye level however the wearer had been looking when it appeared. A head
at rest tilts slightly down, so every menu and every intro film sat above the
line of sight with black beneath it. The recenter key could not bring it down,
because it went through the same function: it turned the picture to face the
wearer and then levelled away the very thing that would have lowered it.

What had been asked for was that the picture never be tilted, and that is roll
alone: a horizon at an angle in a headset is nausea within seconds. Pitch is
not tilt, it is aim. `LevelPose` now rebuilds right as world-up crossed with
backward and up as backward crossed with right, leaving the third column - the
view direction, which carries both heading and pitch - exactly as it was.

Straight up and straight down are left alone: backward is then parallel to
world up, there is no direction left for right to point in, and every answer
is as good as any other.

### Oblivion does not import d3d9, and menus flicker because "is a menu open" was guessed

Two faults found the same way - by asking the binary rather than reasoning about it.

**The resolution hook could never have worked.** `SetGameResolution` replaced Oblivion's
import of `Direct3DCreate9`. There is no such import. The import table lists fourteen DLLs
and d3d9 is not among them - `d3dx9_27.dll` is, which is what made the assumption look
plausible. Oblivion loads d3d9 by hand, at `0x00761DF0`:

```
00761DFB  mov  eax,[00B42158]          already resolved? then done
00761E04  push "D3D9.DLL"
00761E09  call [00A28118]              LoadLibraryA, from the IAT
00761E11  mov  [00B42150],eax          the module handle
00761E18  push "Direct3DCreate9"
00761E1E  call [00A2811C]              GetProcAddress, from the IAT
00761E26  mov  [00B42158],eax          the function, cached here
```

The two IAT slots agree with the import table read separately, so this is two readings, not
one. `GetProcAddress` is hooked instead, and the cached pointer at `0x00B42158` is the
second way in for when the lookup has already happened - written only after resolving
`Direct3DCreate9` independently and finding the same value there, so a wrong address cannot
pass the test.

The log said `Direct3DCreate9 could not be intercepted` and that was accurate. What was
missing was the reason, and the reason was not timing.

**Menus flickered because the mode was inferred from the camera hook.** A frame went to the
headset as a live eye if the camera hook had run that frame, and as a flat rectangle if it
had not. With a menu open Oblivion still draws the world behind it - but not every frame.
So the answer alternated, and the presentation alternated with it: the world filling the
view one frame, a small rectangle in black the next. In a headset that is the menu snapping
open and shut. On a monitor it is invisible, which is why it only showed up in VR.

The question is now asked of the game. `IsMenuMode` at `0x00578F60`, named by xOBSE's
`GameAPI.cpp` for 1.2.0.416 and confirmed against the bytes:

```
00578F60  push 1; push 0; call 00582160     the InterfaceManager singleton,
00578F6C  add esp,8; test eax,eax; jz +2A   the address xOBSE also names
00578F70  push 1; push 0; call 00582160
00578F7C  add esp,8; cmp dword [eax+1C],0; jz +18
00578F82  push 1; push 0; call 00582160
00578F8B  xor ecx,ecx; add esp,8
00578F90  cmp byte [eax+8],1; setne cl; mov al,cl; ret
00578F9A  xor al,al; ret
```

Nullary, returns a byte, reaches the interface manager three times. The decision is a pure
function of plain booleans in `FrameLogic`, and therefore testable without an Oblivion to
call into.

The flat-frame counter that diagnosed this is kept. It showed bursts of up to seven, which
is Oblivion presenting several times per step - harmless on its own, because a frozen pose
means each picture simply stands still until the next replaces it. It was the mode changing
between them that was felt.

### Menus in the world, as a choice - `Render.Menus`

Once the HUD had its own target and its own overlay, showing a menu the same way stopped
being a separate piece of work: the route was already there and was simply shut for menu
frames, because a menu frame showed the back buffer and the layer had to stay in it.

`Menus=cinema` is that behaviour and remains the default. `Menus=world` keeps the world in
stereo, redirects the 2D layer, and lets the menu arrive as the overlay quad in front of it.
Both are one INI word, hot reloaded, so the two can be compared without leaving the spot
being looked at - the same trick that settled the water question.

`FrameIsFlat` became `DeliverFrame`, returning one of three:

| | `hadCameraPass` | delivery |
|---|---|---|
| no menu | yes | `Stereo` |
| no menu | no | `Cinema` |
| menu, `cinema` | either | `Cinema` |
| menu, `world` | yes | `Stereo` |
| menu, `world` | no | `HeldStereo`, or `Cinema` with nothing held |

Two things in that table are load-bearing rather than tidy.

**`HeldStereo` is the old flicker, met a second time.** The last captured pair goes out
again - with the pose it was *drawn* from, held in `m_heldPose`, not this frame's. Handing
over this frame's pose is what made the flat picture ride the head: the compositor is told
there is nothing to correct, so it corrects nothing. Nothing about the held pair is stale,
because the world is paused behind the menu; what moved is the head, and reprojection is
exactly the thing that answers that.

**Correction, measured: Oblivion does not redraw the world behind an open menu at all.**
This section first said "but not on every frame", carried over from the flicker
investigation, and building on it put the menu on the monitor instead of in the headset.
The menu trace settles it - the scene counter stands still for the entire time an inventory
or an ESC menu is up:

```
Menu trace: a menu just opened
Menu trace: stereo, camera pass=1, world renders this frame=1 (scene call 548), layer captured=1
Menu trace: held,   camera pass=0, world renders this frame=1 (scene call 549), layer captured=0
Menu trace: held,   camera pass=0, world renders this frame=0 (scene call 549), layer captured=0
Menu trace: held,   camera pass=0, world renders this frame=0 (scene call 549), layer captured=0
        ... unchanged for as long as the menu is open ...
Hud invocation 1040 at scene call 549 (not redirected): draws=149
```

So **no menu frame ever carries a camera pass**, and `WantsHudRedirect` requiring an open
frame meant it declined on every one of them. The 2D pass then drew its 149 primitives
straight into the back buffer - and 149 is the menu, where the HUD alone measures 20 to 22.
That is the whole fault: the menu was being drawn, correctly, into the picture nobody in the
headset was going to see.

`WantsHudRedirect` now asks `frameOpen` only when no menu is up. What `frameOpen` was
standing in for is "somebody will deliver this frame", and on a menu frame somebody does:
the held path submits every one of them.

Two smaller things fell out of the same measurement. `BeginCapture` was keyed on
`State::frameCount`, which the camera hook increments - so it too stood still for the whole
menu, the once-per-frame clear never came round, and every frame's menu would have been
drawn over the last one, smearing the cursor. It is keyed on a presented-frame counter now.
And the held path submits the overlay only when that frame captured something, because
submitting an empty capture hides the overlay and would blink the menu in and out.

**The closing seam, and where the black bars came from.** Closing a menu leaves one frame
with the menu already gone and the world not drawn yet - no camera pass, no menu - which by
every other rule is the cinema screen. Two faults came out of that single frame.

It was visible directly, as a picture flashing up in the middle of every close. And it was
visible indirectly, a menu later: the cinema path fills the same two eye copies a held
submit sends, and it fills them letterboxed, so the pair the *next* menu held was the flat
picture with black bars rather than the world. The bars were not left over from anything -
they were made fresh on every close.

So a frame that follows a *held menu* keeps holding, for exactly one frame:
`g_heldForMenu` is set only for a held frame that had a menu up, and the seam frame has no
menu of its own, so it clears the flag on its way through. A loading screen reached without
a menu before it is untouched; one reached through a menu loses a single frame to the world
behind it, which is not visible and is the cheaper of the two mistakes.

`m_heldPoseValid` is also cleared where the cinema path overwrites the copies, rather than
left for the held path to discover. Belt and braces on purpose: the seam is closed by the
delivery rule above, but any future cinema frame between two menus would poison the pair
the same way, and the fix for that belongs at the overwrite.

Still open from the same log, deliberately not chased here: the frame line reported one
world render per frame while the dual pass was live and reporting 20 draws between its two
renders. One of those two readings is wrong and it is not the menu question, so it is
written down rather than folded in.

**Videos and loading screens are excluded by measurement, not by a list.** They are the
`!hadCameraPass && !menuIsUp` row: no world render happened, so there is no world for a menu
to hang in front of and a quad would float in an empty room. Because the test is "did a
camera pass run", it needs no maintenance when a mod adds a menu.

`haveHeldEyes` is the fourth argument and it exists for the main menu, which is a menu with
no world ever having been captured. Without it that frame would route to `HeldStereo`, find
nothing, and fall through to the test pattern - a bug the pure function can be asked about
in a test rather than one found by wearing the headset.

### Decided, not started: the 2D pass gets its own target

The HUD, the menus and the dialogues are one problem and will be solved as one, because in
Oblivion they are one thing: a 2D layer drawn into the same back buffer as the world, after
it, with an orthographic projection. By the time OBVR sees the back buffer the pixels are
already mixed, and there is nothing left to separate.

**The route chosen is B: intercept the pass that draws that layer and point it at a texture
of OBVR's own.** Not A, which was to snapshot the back buffer before and after the layer and
take the difference - that fails because alpha blending is not reversible, so the difference
is not the layer.

With the layer on its own texture, complete with alpha, it becomes an `IVROverlay` and hangs
wherever it is put: a fixed distance in front of the wearer, or attached to the world. The
scene keeps rendering in stereo behind it and is not otherwise touched, which is exactly the
shape the request had - VR stays 3D, only the menus leave the picture and enter the room.

What it needs, in order:

1. ~~**Locate the pass.**~~ **Located** - see "The 2D pass is located" below. One function
   draws the whole layer, everywhere it is drawn.
2. **Redirect it.** `IDirect3DDevice9::SetRenderTarget` is vtable entry 37, and only for the
   duration of that pass - the world's target has to come back afterwards or the world stops
   being drawn. The located pass adds a twist recorded below: it begins a target group of
   its own, so a naive wrap would be overridden from inside.
3. **Submit it as an overlay.** `IVROverlay` is a compositor interface OBVR does not touch
   yet; it is well documented and the smallest of the three pieces.

Deliberately not started. Recorded here so the decision survives the length of the session
that made it.

### The 2D pass is located, and every road leads through it

Found by walking the binary from Oblivion Reloaded's `kRenderInterface` call site, the way
the world render was found, and it closes the one open question route B had. Nothing here
is built yet - this is the map, drawn while the dual pass build waits for its in-game run.

**The function is `0x0057F170`.** `__thiscall`, one stack argument (a rendered texture,
null on the ordinary path), `ret 4` - the same shape as the world render, and the same
seven relocatable entry bytes for a detour: `6A FF 68 E6 EA 9B 00` (`push -1; push
0x9BEAE6`).

**Its `this` is the InterfaceManager singleton** - fetched by its callers through
`0x00582160`, the same getter `IsMenuMode` at `0x00578F60` uses three times, which this
project has already verified against xOBSE and the bytes. The wrapper at `0x00579260` even
checks the same `[manager+0x1C]` field IsMenuMode checks before deciding there is an
interface to draw. Two already-verified addresses vouching for a third.

**What it does, in order** (full disassembly read, `0x0057F170..0x0057F482`):

1. begins the *default* render target group - through `0x007D71C0`/`0x007D7280` or the
   renderer virtual at `+0x13C` - with clear flags **6**: depth and stencil, not colour.
   That is why menus sit on the world instead of on black, and it is the twist for the
   redirect: the pass sets its own target from inside, so wrapping it and setting a target
   first would be undone immediately.
2. if the fade at `[MenuRoot+0x2C]` is nonzero, draws the menu scene graph:
   `RenderObject(0x0070C0B0)` - the same function the world passes use - with the camera at
   `[MenuRoot+0xDC]`. The camera offset matches `kSceneGraphCameraOffset = 0xDC`, verified
   in the game long before this read; `MenuRoot` itself is `[InterfaceManager+4]`.
3. draws the menus through one of two version-dependent paths (`0x0058FBA0` /
   `0x005903E0`).
4. sets the renderer's camera through `0x00701970` - `NiDX9Renderer::SetCameraViewProj`,
   the address OBGEv2 names - for the scene graph at `[InterfaceManager+0]`, and processes
   it through `0x0070E0A0` with a culling process on the stack. This is the layer Oblivion
   Reloaded's kRenderInterface hook appends its own drawing after.
5. ends the target group and returns.

**Every route to the 2D layer funnels through this one function.** Four call sites in the
whole binary: `0x0057929E` (inside the wrapper `0x00579260`, which the master frame
function calls at `0x0040D6F7`, after the world render and the image space shaders),
`0x00579F39` (inside `0x00579CF0`, reached from the loading paths at `0x0045Cxxx` and from
`0x0066FF42`), and two inside functions reached only indirectly (`0x005B59B0`,
`0x005BDDE0` - no static callers, so virtual dispatch, menu-owned). One detour therefore
covers HUD, menus, dialogues and loading screens alike; the callers only decide when.

**The redirect design that follows from point 1:** detour the entry (the machinery from
the dual pass - `core/EntryDetour`, a `__fastcall` replacement - is reusable as is), and
while inside the call, substitute at the *device* level: hook `SetRenderTarget` (vtable
entry 37) and, whenever render target 0 is being set while the flag is up, hand the device
OBVR's own A8R8G8B8 target instead. Every Gamebryo wrapper ends at that one device method -
that is an API fact, not a game fact - so it catches the pass's own target group too. The
depth stencil surface stays the game's: the flags-6 clear then clears a depth buffer the
finished world no longer needs, exactly as vanilla does.

Two things the texture needs that the back buffer never did: a once-per-frame clear to
transparent black (`ColorFill`, vtable 35), and destination alpha that means coverage.
The second is the subtle one: UI blends `SRCALPHA/INVSRCALPHA`, and without separate alpha
blending the destination alpha comes out as alpha squared - close, monotone, and slightly
too transparent. `D3DRS_SEPARATEALPHABLENDENABLE` with `ONE/INVSRCALPHA` on the alpha side
gives the correct over-operator coverage. A 2006 engine has no reason to touch the
separate-alpha states itself, so setting them once at pass entry should hold - measured,
not assumed, when this is built.

**Verified for the submission end:** `IVROverlay::SetOverlayTexture` takes the same
`Texture_t` as the compositor, including `TextureType_Vulkan` with
`VRVulkanTextureData_t` - read through DeepWiki against ValveSoftware/openvr, so the DXVK
route OBVR already walks for the eyes carries the overlay too.

**The overlay table is now replicated and pinned, first hand.** `IVROverlay_028`, from the
same `openvr_capi.h` revision that declares the two interfaces the runtime already
accepted; counted entry by entry from line 3148, thirteen entries typed, the rest named
void* padding. The counting mattered: DeepWiki's summary of the same table listed
`SetOverlayTexture` right after `ShowOverlay`, when fifteen input and cursor entries lie
between them - it is index 60, not 44. `openvr_pose_test`'s `TestOverlayLayout` pins every
typed index, that gap in particular.

### Route B is built, behind a switch that is off

The whole redirect is implemented, end to end, and none of it runs: `HudOverlay=0` in the
INI, and with the flag off neither hook is installed. That is deliberate. The dual pass
build is still waiting for its in-game run, and two untested features in one binary are
two candidates for any new fault - gated off, the binary behaves byte for byte like the
build under test, and turning the HUD on later is one INI edit instead of a session.

The pieces, and where each lives:

- **`render/InterfaceRenderHook`** - the entry detour on `0x0057F170` (same seven-byte
  shape as the scene render, `mem::Verify` first) plus the device-level substitution: the
  pass begins its own target group from inside, so `SetRenderTarget` (table entry 37, now
  in `D3D9Types` with `SetRenderState` 57 and friends, all counted from the SDK header) is
  replaced lazily on the first redirecting pass, and while the flag is up any colour
  target the pass sets is swapped for OBVR's surface. The last target the pass asked for
  is put back before the call returns, so the device ends in the state the game believes.
- **`render/HudLayer`** - the texture (back buffer size, A8R8G8B8, `CreateTexture` for the
  sampled bit), cleared to transparent black per capture; the four separate-alpha blend
  states set around the pass and restored from saved values, so destination alpha means
  coverage; and the overlay itself - created on first submit as "obvr.hud", hung
  head-relative at `HudDistanceMetres` straight ahead, `HudWidthMetres` wide, fed through
  the same `InteropBracket` dance as the eyes and shown or hidden per frame.
- **`OpenVRBackend`** - `IVROverlay_028` fetched on first use through the same
  `VR_GetGenericInterface` as the other two tables, with thin typed wrappers.
- **`camera/FrameLogic::WantsHudRedirect`** (tested, with the agreement property) - the
  redirect happens on world frames only. Menu frames keep the layer in the back buffer,
  which is exactly the picture the flat path shows; the redirect, the flat decision and
  the dual pass all ask `IsMenuMode` the same way and cannot disagree.

What is stated as assumption rather than fact, for the first run with the flag on: that
`SetOverlayTexture` wants the same flush-lock-transition treatment as `Submit` (both take
the same `Texture_t`; the bracket gives it the same guarantees), and that the game never
touches the separate-alpha render states itself (a 2006 engine has no reason to; the
save-and-restore means even a surprise there costs correctness for one pass, not state
corruption). Known and accepted: with the redirect on, the monitor shows the world
without its HUD - the layer has left that picture, which is the feature.

### Dual pass is built: the function that sets up a view is the function you call twice

`Stereo=dual` now does what its name says: the world is drawn twice per frame, once per
eye, both from the same pose. The one-frame disparity that defines alternate eyes does not
exist on this path, and neither does its ghosting. Built, tests green.

**The first run lost the GPU, and the cause is being measured rather than argued.** The
run itself was almost a success: intro videos and main menu were reported perfect (the
flat path, hundreds of frames, submissions clean), the hook installed, the first world
frame ran both passes, captured both eyes and reached the first dual submit - the log's
last line is `dual pass is live`. Then the game hung on the loading screen for good.
`Oblivion_d3d9.log` says why nothing moved: `DxvkSubmissionQueue: Command submission
failed: VK_ERROR_DEVICE_LOST`, repeated forever, with no warning of any kind before the
first one. A lost device is reported by the next submission rather than by its cause, so
the log alone cannot name the trigger. Three candidates, none of which reasoning can
separate: the second engine render itself (no precedent calls 0x0040C830 twice),
the camera move between the passes, and the mid-frame captures.

**The instrument is `Debug.DualPassProbe`**, a ladder that cuts the mechanism down rung
by rung - 1 renders twice and does nothing else, 2 adds the camera move, 0 is the whole
thing - plus a stage-by-stage trace of the first three dual frames on both sides of
Present. The probe is hot reloaded, so one session can climb the whole ladder by editing
the INI while the game runs; the rung that kills the run names the culprit. If rung 1
already kills it, the second render is the problem and the answer is a narrower second
pass - RenderObject per eye rather than Render per eye - which is more work and was
always the shape bo1-vr's engine hook implies.

**The ladder was climbed clean, and no rung is guilty.**
`docs/verification/OBVR-dual-ladder-pass.log` is the record: eleven thousand frames on
rung 1, then rung 2, then the whole thing - traces show both passes returning, the
bracket held, and every submit answered 0, with **not one device error in the DXVK log**
of the entire session. So the full dual pass works in the game, engine question answered:
Gamebryo renders twice per tick without complaint, camera move and captures included.

What the clean climb does to the crash question: the one difference between the run that
died and the run that worked is that the dead run's *first world frame* was a full dual
frame, cold - shader compilation storm, mirror rebuild and first bracket all in the same
breath - while the working run reached rung 0 warm, minutes into play. The remaining
candidates are therefore a cold-start race, or the same spurious VK_ERROR_DEVICE_LOST
the a61f4e0 run produced once with no dual pass anywhere near it. One cold start with
DualPassProbe=0 separates them: reproducible means a warm-up is owed (the first dual
frames after a mode change submitting mono while everything settles); a clean run means
it was the known flake, and watching is the right response.

**The cold start ran clean, and dual pass is verified in the game.**
`docs/verification/OBVR-dual-cold-start-verified.log` is the record: full dual from the
first world frame, submits answering 0, point-of-view switches exercised, four thousand
frames and not one error in the DXVK log. So the first run's death was the spurious
device loss this machine had already produced once without any dual pass - watched, not
chased. Reported from the headset, same session: **no ghosting, everything clean**,
performance fine. That is the artefact alternate eyes existed to tolerate, gone the way
the plan said it would go.

One perceptual note, recorded as perception rather than as a fault: the wearer reports
AER *felt* deeper, and adds that AER-style modes have felt that way in other titles too.
The geometry says dual is the honest one - both eyes one interpupillary distance apart,
same instant, same pose - while AER's extra "depth" is time: each eye holds a picture
from a different moment, which during head motion reads as exaggerated parallax. Nothing
to fix; worth remembering when tuning, because turning any knob until dual "feels like
aer" would be tuning toward the artefact.

Still untested on the dual path: water reflections. Worth a look on the next play.

### The first HUD run: the layer leaves the frame and arrives nowhere

Three findings from one run, each with its cause or its instrument.

**The redirect works and the overlay shows nothing.** The monitor lost its HUD - which is
the redirect doing exactly what it says - and the headset gained none. Every line in the
log reports success: pass hooked, targets hooked, texture ready, `IVROverlay_028`
connected, `Hud: live`, SetOverlayTexture answering 0. A silent failure with two
candidates, and a probe that separates them in one run:

- *the texture is transparent.* The game's back buffer is X8R8G8B8 - no alpha channel -
  so the engine is entitled to run with alpha writes off (`D3DRS_COLORWRITEENABLE`
  without the 0x8 bit), and then everything it draws into OBVR's A8R8G8B8 texture lands
  at alpha zero, which an overlay renders as nothing. Defended twice now: the write mask
  is part of the saved-and-set states at capture, and the SetRenderState hook keeps the
  alpha bit in whatever mask the pass sets mid-way. The mask the game was running with is
  logged once (`Hud: states before the pass`), which is the evidence line.
- *the display path itself.* `Debug.HudProbe` paints an opaque red square into the middle
  of the texture after everything the game drew. Square visible in the headset: the
  overlay path works and alpha was the whole story. Square absent: the fault is in how
  the texture reaches the compositor - the leading suspect then is the layout dance,
  because an overlay, unlike a scene submit, may read its texture again later, after the
  bracket has transitioned the image back and the game has drawn the next frame into it.

**ESC and inventory menus were squeezed, and the main menu was not - which named the
bug.** The flat picture's height was derived from the world's angular rectangle, and
MatchHeadsetFov made those angles nearly square, so every flat picture after the camera
frustum arrived was a 16:9 frame squeezed into a square. The main menu escaped because it
is placed before the frustum arrives, from the 16:9-ish fallback - same settings,
different moment, and that difference is what the report pointed at. Fixed at the cause:
a flat picture is 2D content in the frame's own pixels, so its displayed shape now comes
from the frame's pixel aspect (or MenuAspect when set), never from the world's angles.

**Water reflections resetting as the head moves is Oblivion, not the dual pass. Closed.**
It was recorded during the dual pass work as a suspected regression and left alone. On
2026-08-27 it was measured instead of guessed: `DualPassProbe=3` cuts the second render
and leaves everything else standing, and because the config is hot reloaded, 0 and 3 can
be swapped while standing at the water. The reflection resets identically either way - in
mono and in stereo. So the dual pass is cleared of it, there is no regression to fix, and
the "share pass one's reflection with pass two" idea is moot: pass one's reflection has
the same behaviour. Engine behaviour, lived with.

That rung is worth remembering as a tool. It exists to attribute any
camera-dependent effect to the second render or clear it, in one session, without leaving
the spot being looked at - which is what it did here in about a minute.

**Foliage billboards turning with the view is still open**, and still not chased. SpeedTree
cards are built for *a* camera and there are two per frame; it is engine behaviour every VR
mod of this era fights, and it gets no blind fix either.

Also from that run, noted rather than diagnosed: the recenter key during videos was
reported not working, but the log shows the flat re-anchor firing twice and the code on
that path is unchanged from the run where it demonstrably worked. Watch, do not chase.

**The find that unlocked it: Oblivion's own render function, with the map read off
Oblivion Reloaded and verified against the bytes.** `llde/TES-Reloaded-Source-NEW`'s
RenderHook.cpp names, for this exact build, `kRender = 0x0040C830` - the function that
draws one frame of the world - and `RenderObject = 0x0070C0B0`, cdecl,
`(NiCamera*, NiNode*, NiCullingProcess*, NiVisibleArray*)`. The binary agrees three ways
(the full disassembly evidence is in `GameAddresses.h` at `kRenderScene`):

- Render calls RenderObject exactly twice on the world path - the scene graph and the
  first person node, with Oblivion Reloaded's own depth-clear patch site between them
- Render makes the single call in the whole binary to `0x007B48E0`, the image space
  shaders - so tone mapping is done when it returns, **and the 2D layer is not yet drawn**:
  the interface renders later, through `0x0057F170`, on a different path
- Render re-reads the camera node's position itself, each call, through the same
  scene-graph walk the camera hook site uses, to place the sky and LOD roots - so a second
  call with the camera moved keeps those consistent for free

That last point, plus the call the game makes right after the camera hook -
`0x00707370`, UpdateSelectedDownwardPass on the CameraNode, with `(0.0f, 0)` - answers the
question this milestone was named for. Rendering does not advance the simulation; the
update step already ran. Moving the camera between passes is the same two steps the game
itself uses: edit `localTransform`, call `0x00707370`. Whether any per-frame render state
objects to being read twice is what the in-game run will say.

**The mechanism, in frame order:**

1. The camera hook puts the camera on the **left** eye (under `dual` the offset stops
   alternating) and arms the pass: node pointer, and the shift to the right eye -
   `finalRotation * (IPD, 0, 0)`, the same head-carried axis the offset itself uses.
2. `render::SceneRenderHook` has detoured the entry of `0x0040C830` - seven relocatable
   bytes (`push -1; push 0x9AA163`), an entry trampoline as the way back in, and a
   replacement with the same calling convention (`__fastcall` with a dead edx is
   `__thiscall` with one argument, byte for byte). Only the ordinary world pass is
   doubled: a non-null argument is a menu texture or the save game screenshot, and
   `camera::WantsSecondScenePass` (tested) also refuses menu frames, which are delivered
   flat anyway.
3. After pass one: `HeadsetRenderer::CaptureEye(left)` copies the finished back buffer -
   tone mapped, no HUD - into the left eye's picture. Camera to the right eye, update.
4. After pass two: capture right, camera back, update again.
5. Present: `SubmitDualEyes` hands both pictures over with **no explicit pose** - both
   were drawn with this frame's WaitGetPoses pose, which is exactly what the compositor
   assumes, so for the first time there is nothing to correct for. The kept per-eye poses
   are an aer artefact and are cleared.

If any piece is missing - hook refused, mirror unavailable, a copy failed - the submit
falls back to the mono picture rather than pairing a fresh eye with a stale one, and
`request.dualEyes` is only claimed when the hook is actually installed.

**What it costs:** the whole render pipeline twice per frame - culling, water, HDR - which
is the honest price of two viewpoints and is what a 2006 game on a modern GPU has headroom
for. The frame time lines in the next log are the measurement.

**The known limit, stated before the run rather than discovered in it:** the HUD is not in
the world picture. It draws after both passes, into the frame the monitor gets. Menus,
videos and loading screens still arrive through the flat path exactly as before. The HUD
comes back with the piece already decided above - the 2D pass redirected to its own
target, then an overlay - and dual pass is the prerequisite that makes that work worth
doing, not a detour around it.

**New pieces, all with their own tests:** `core/EntryDetour` (entry trampoline and patch
bytes, `entry_detour_test` - including the above-2GB wrap case that guards the 4GB patch,
and every refusal path), `render/SceneRenderHook` (the detour and the pass sequence),
`game::UpdateNodeTransforms`, `camera::WantsSecondScenePass` in FrameLogic
(`frame_logic_test`, all eight flows plus the agreement property with `FrameIsFlat`).

Also checked against a live question: the Cyberpunk 2077 VR route. It is Luke Ross's
R.E.A.L. framework - closed source, and by his own Patreon description it uses alternate
eye rendering in every mod, because modern titles cannot render 180 fps. It is what OBVR
is stepping past, not a source to learn dual pass from; the open precedents remain bo1-vr
and FEAR2VR, cited above.

### What is still true and unfixed

- **The visible body (2026-09-07) moves the view, cause open, off by default.** `[Body]
  Visible=1` shows the third-person skeleton in first person under the headset with the
  head and clavicles collapsed, after Enhanced Camera's mechanism (its 1.4b source is
  summarised in `docs/vr-modding/ecosystem-and-prior-art.md`). Two headset runs the same
  day had the view lurch with every look while it was on - with the player root moved and
  with `Bip01` alone moved. The remaining suspect is the camera node hanging under a bone
  that is moved or collapsed; the first camera pass now logs the camera's ancestry.
- ~~The picture is one frame stale~~ - fixed by Render.SubmitAtFrameEnd, which hooks Present
  at method table entry 17. The old text follows for the reasoning:
- **The picture was one frame stale.** The submit ran from the camera hook, before the frame
  is drawn. Moving it to `Present` at vtable index 17 is the fix, and it would invert the
  eye correction in `SubmitAlternateEyes` - the comment there says so.
- ~~The two eyes hold pictures drawn one frame apart~~ - that is what alternate eye
  rendering is, and `Stereo=dual` now exists to remove it: both eyes drawn in the same
  tick, from the same pose. It applies only under `dual`; `aer` keeps the disparity,
  because the disparity is what aer is.
- **The mono path still uses the old fixed bounds**, so `Stereo=none` shows the magnified,
  stretched picture it always did. Left alone deliberately: it is the fallback, it works as
  it is, and changing the thing being fallen back to would leave two candidates for any new
  fault.
- ~~The flat picture could reach past the eye texture~~ - fixed after 0.1.1, from the first
  outside report (Nexus, 2026-09-06, a Quest 3 through Air Link). The flat picture is centred
  on each eye's view axis, and on that headset the axes sit at 62% and 38% of a 2064-wide
  texture; `MenuScale=0.9` asked for 1857 pixels, so the left eye's rectangle ended at 2211
  and the right eye's began at -147. DXVK's `StretchRect` refuses such a rectangle, the
  flat copy failed silently, the frame fell to the D3D11 test pattern, and the compositor
  answered that pattern with 105 (`TextureUsesUnsupportedFormat`) for the right eye - which
  the policy rightly treats as permanent, so the headset showed SteamVR's loading view for
  the rest of the session while the monitor kept playing. Three logs (`dual`, `aer`, `none`)
  were identical. Now `FitFlatPicture` shrinks the flat picture for both eyes alike until it
  fits both (the tester's numbers come out at 1562x878), the mirror logs the shrink, and a
  flat copy that still fails falls back to mono with a log line instead of the pattern. Why
  the pattern drew a 105 on one eye only is not known; it is no longer reached that way.
- ~~The game's antialiasing stopped the headset at the first world frame~~ - fixed after
  0.1.2, same tester (2026-09-07): with the launcher's 8x antialiasing the back buffer is a
  multisampled image ("back buffer ... samples=8 ... NOT submittable as it stands"), the
  mono submit of the first world frame refused it and fell to the test pattern, and the
  compositor answered "105 (left 0, right 105)" once more - which now reads as the
  compositor's general "this frame's textures are refused" pair, surfacing on the eye that
  completes the frame, rather than anything about the right eye. `FrameResolve`
  (`render/GameFrame`) resolves the back buffer into a single-sample texture of its size and
  format with a whole-surface `StretchRect` - the shape DXVK resolves directly - and the
  mono path submits that copy. The eye copies never had the problem: their `StretchRect`
  into single-sample textures was already a resolve.

### The INI switch

`[Render] Stereo` now takes three values rather than two: `none`, `aer`, `dual`. One key
rather than three flags, so the modes cannot contradict each other.

`dual` is the honest route - drawing the world twice per tick, once per eye, with no time
disparity between them - and it is **built**; see "Dual pass is built" above. It requires
`SubmitAtFrameEnd=1`, because the captures happen mid-frame and the submit pays them at
Present; with it off, the log says so and the world stays single-pass. The question this
section used to hold open - whether Gamebryo renders twice without advancing the simulation
twice - is answered in that section: rendering does not advance the simulation, and the
engine's own render function re-reads the camera each call.

### Where 0.1.0 stands, and the two things left

Oblivion's frame reaches both eyes, aligned, at no measurable cost in frame time.
`docs/verification/OBVR-gameframe-aligned.log` records it, with the computed split
`game frame bounds left u=0.034..0.834 right u=0.161..0.961` - both inside the texture,
both the same width, each eye given the side that puts the picture on its own axis.

Two things remain, and they are independent of each other.

**The frame is one frame old.** The camera hook runs while the camera is being computed,
which is before the frame is drawn - so the back buffer holds the previous frame. With a
static test pattern that made no difference and it was recorded as harmless; with the game's
own picture it is a real latency, on top of everything else in the chain. The fix needs no
new address: `IDirect3DDevice9::Present` is at vtable index 17, an interface fact rather
than a game one.

**There is no depth between the eyes.** One image shown twice has none, whatever the bounds
do. Two routes:

- **Dual-pass**, the stated goal: render the world twice per game tick, once per eye. This
  is where the old open question bites - can Gamebryo be made to draw twice without
  advancing simulation, physics, particles and animations twice? Unanswered, and it is the
  question the whole milestone was named for.
- **Alternate eye rendering**, listed here as plan B and worth more than that label
  suggests. Offset the camera to one eye per frame and alternate, which is what Luke Ross's
  mods do - "stereoized the world rendering by shifting the in-game camera into the eye
  positions on alternate frames". It needs no double rendering at all, and OBVR already
  moves the camera every frame in exactly the place such an offset would go. What it does
  need is somewhere to keep the other eye's previous image, and whether OpenVR tolerates one
  eye being submitted per frame is **not established** - the documentation says only that
  ten frames without any Submit fades the scene out.

The cheap route is worth trying first for the same reason the mono step came before stereo:
it gives depth now, and it proves the eye offsets are usable before anything is rebuilt
around them.

### 0.1.0, step one: reaching Oblivion's device

Done, and logged rather than acted on. `addr::kRendererPointer` is `0x00B3F928`, a pointer
to `NiDX9Renderer`, and the device sits at `+0x280` inside it. Two independent sources and a
check against the binary, which is the standard `GameAddresses.h` holds addresses to:

- the address from OBGEv2's `Nodes/NiDX9Renderer.cpp`, in a namespace named `v1_2_416` -
  the same build OBVR targets
- the offset from xOBSE's `obse/obse/NiRenderer.h`, which lays out `NiDX9Renderer` with
  `IDirect3DDevice9 * device; // 280` and compile-time asserts its size and two offsets
- the encoding of `mov eax, [0x00B3F928]` - `A1 28 F9 B3 00` - appears **41 times** in
  `Oblivion.exe`. A five byte sequence does not occur that often by chance.

**Confirmed in the game, twice over.** `docs/verification/OBVR-d3d9-device.log` has
`Render: Oblivion's D3D9 device 07F86CE0 is native Direct3D 9` - the predicted answer, since
there was no `d3d9.dll` in that game root. Two runs reported *different* pointer values,
both non-null and both answering QueryInterface, which is how a heap-allocated COM object
behaves; a wrong address would have given garbage or a constant.

Then the x32 `d3d9.dll` from a DXVK release went next to `Oblivion.exe`, and
`docs/verification/OBVR-dxvk-confirmed.log` has
`Render: Oblivion's D3D9 device 0BB34CC0 is DXVK`. **That is the whole route confirmed before
a line of code was written for it**: the address is right, the IID was transcribed right -
now proven in the game rather than only against its own text - and stock upstream DXVK
answers `ID3D9VkInteropDevice` with no fork involved. The run is clean, with no warning of
any kind, and Oblivion, DXVK and OBVR coexist.

Frame times were 18.4 to 18.7 ms against 18.0 to 18.5 without DXVK. Five samples is too few
to claim anything, and nothing is claimed.

`render::GameDevice` reads it and asks it one question: does it answer to
`ID3D9VkInteropDevice` (`2eaa4b89-0107-4bdb-87f7-0f541c493ce0`, from DXVK's
`d3d9_interfaces.h`)? That single QueryInterface decides which of the two routes in this
section is actually open on a given machine, and it is written to the log on the first hook
pass as `Render: Oblivion's D3D9 device XXXXXXXX is ...`.

The identifiers have a test to themselves, because of how they fail. A mistyped IID does not
crash: QueryInterface answers "no such interface", OBVR concludes DXVK is absent, and the
project commits to the harder route for no reason and with nothing anywhere saying why. The
test renders the bytes back into the canonical text form and compares against the string in
DXVK's header, which is the one thing a transcription error cannot survive.

### The end of the frame, without another address

The camera hook runs while the camera is being computed, which is before the frame is
drawn. 0.1.0 needs the other end - the moment the game has finished drawing - and that does
not need a new address in `Oblivion.exe`.

`IDirect3DDevice9::Present` sits at **vtable index 17**, counted from Wine's `include/d3d9.h`:
three `IUnknown` entries, then `TestCooperativeLevel`, `GetAvailableTextureMem`,
`EvictManagedResources`, `GetDirect3D`, `GetDeviceCaps`, `GetDisplayMode`,
`GetCreationParameters`, the three cursor methods, `CreateAdditionalSwapChain`,
`GetSwapChain`, `GetNumberOfSwapChains`, `Reset`, and then `Present`.

That is an API fact rather than a game fact, and it is worth more than an address for
exactly that reason: it holds for every game version, every patch, and every D3D9
implementation including DXVK. With the device already in hand, the end of the frame is one
vtable patch away and needs nothing found in the binary.

Not written yet, deliberately. There is nothing to do at the end of a frame until there is a
texture from the game to submit, and code written before it has a purpose is code written
against a guess.

### The order of work for 0.0.5

1. ~~`IVRCompositor` in `OpenVRTypes.h`~~ — **done.** Table, indices, `Texture_t`,
   `VRTextureBounds_t`, the submit flags, all read out of the header and pinned by
   `openvr_pose_test`.
2. ~~Scene rather than background, and a fallback at least as safe as today's~~ — **done.**
   `Render.Enabled` in the INI, off by default, read at startup only. `OpenVRBackend::Start`
   now takes the application type; if the scene registration succeeds but the compositor
   cannot be reached, it gives the registration back and reconnects as background, so the
   picture is lost and head tracking is not.
3. ~~A D3D11 device of OBVR's own, one texture per eye, a generated test image~~ — **built,
   not yet reachable.** `src/render/` holds `D3D11Types.h` (hand-rolled, from Wine's
   `d3d11.idl` and the `D3D11CreateDevice` reference page), `TestPattern` and `EyeTextures`.
   `d3d11.dll` is loaded at runtime like `openvr_api.dll`, so the import list is still
   kernel32, msvcrt and user32 and the SDK-free build is untouched. Nothing calls it yet —
   the linker discards it, and the DLL is the same size as before. Step 4 is what makes it
   run. ← **next**
4. ~~`WaitGetPoses` in a frame loop, and the decision about which clock leads~~ — **built,
   not yet run with a headset.** The compositor's clock leads: `WaitGetPoses` is called from
   the camera hook, on Oblivion's thread, so the game runs at the headset's rate. That is
   the arrangement 0.1.0 needs, since the texture submitted then has to be the frame the
   game has just drawn. `render::HeadsetRenderer` does the per-frame work and
   `render::SubmitPolicy` decides when to give up — see below, because that decision is not
   optional.
5. ~~`GetProjectionRaw` and `GetEyeToHeadTransform`~~ - **read and logged, not yet used.**
   `render::EyeGeometry` turns them into field of view, frustum asymmetry, optical centre
   and interpupillary distance, and `HeadsetRenderer` writes all of it out once when
   rendering starts. Deliberately stopping short of acting on them: the sign convention of
   the frustum is undocumented, and the next in-game log is what settles it. ← **next: use
   what that log says**
6. The in-game run: `Render.Enabled=1`, SteamVR running, and a look at whether the pattern
   arrives whole, upright, unmirrored and on the right eyes.

#### Two things about step 4 that are known to be imperfect

**The hook point is early.** The camera hook runs while the camera is being computed, which
is before the frame is drawn rather than after. A generated test pattern is identical every
frame, so this makes no difference now. Oblivion's own pixels will differ, and submitting
them from here would show the previous frame — which looks exactly like a correct picture,
only wrong. 0.1.0 needs a second hook point at the end of the frame.

**Blocking on `WaitGetPoses` is a loaded gun.** It is what puts the game in step with the
headset, and it is also how the game ends up at ten frames a second: without focus the call
throttles itself to 10 Hz, and a thread blocking on that inherits the rate. Nothing on
screen points at VR, so it reads as a driver fault and the person debugging it is not
looking anywhere near here. `SubmitPolicy` therefore reads the answers and gives up
rendering rather than the frame rate — immediately for failures that cannot pass
(`IsNotSceneApplication`, and both texture faults, which are properties of how the texture
was made), and after ninety consecutive frames for ones that can. The count is consecutive
rather than total on purpose: over a long session an occasional lost frame would otherwise
add up to a shutdown.

**The predicted poses are being discarded.** `WaitGetPoses` hands back the poses to render
this frame with, and they are predicted forward to when it will be shown — strictly better
than the unpredicted ones `ReadHeadPose` asks for separately. Feeding the head tracker from
there is a real improvement, deliberately not made in the same change that introduced the
frame loop.

Steps 1 to 3 are testable without a headset in the same way everything else here is: the
FnTable indices against the header, the texture arithmetic against known values, the
fallback against a machine with no SteamVR.

---

## 14. References

- [llde/xOBSE](https://github.com/llde/xOBSE) — the plugin loader. `src/obse/PluginInterface.h`
  is a minimal binary-compatible replica of `obse/obse/PluginAPI.h`.
- [mcstfuerson/TES-Reloaded](https://github.com/mcstfuerson/TES-Reloaded) — reverse
  engineering reference. The hook point came from there but was checked against the binary
  before adoption. Particularly relevant: `TESReloaded/Core/CameraMode.cpp` and
  `TESReloaded/Framework/GameNi.h`.
- [openRBRVR](https://github.com/Detegr/openRBRVR) — the closest relative: a 32-bit D3D9
  game with a VR mod, in-process, OpenVR + OpenXR.
- [ValveSoftware/openvr](https://github.com/ValveSoftware/openvr) — `bin/win32/openvr_api.dll`,
  `headers/openvr_capi.h`. The source for `src/vr/OpenVRTypes.h`.
- [sd805/l4d2vr](https://github.com/sd805/l4d2vr) — a second D3D9 precedent, and the more
  explicit one: it ships a modified DXVK fork as the game's `d3d9.dll` and submits Vulkan
  textures per eye. Useful mainly as evidence that the DXVK route is walked rather than
  merely proposed.
- [DR-89/fear-vr](https://github.com/DR-89/fear-vr) — two-process architecture with shared
  memory, should it ever be needed.

## 15. Plan B for stereo: hijack the engine's own second camera

The dual pass as built detours kRenderScene and runs the world render twice
per frame. That works, but everything time-driven inside the render walk is
built on the assumption of one walk per frame, and OBVR has had to teach the
second walk not to advance anything: the bone lock replays the first render's
skinning palettes over the second (three Bones constant classes at c42/c31/
c14, one residue of three each), and the frame clock (TimeInfo at 0x00B33E90,
float at +0x0C) is zeroed across the second render so animation controllers
and the NPC head-aim do not tick twice.

If that whack-a-mole ever grows another head, the structural alternative is
the way the CyberpunkVR port does stereo on REDengine: do not call the main
render twice - make the engine render a second *view* of the same frame.
Gamebryo has exactly this machinery and Oblivion uses it every frame a pond
is on screen: the water reflection renders the world from a mirrored camera
into a texture, inside the same frame, without advancing game state. A
second-eye camera built on that path (an NiCamera + render-to-texture pass
the way the water reflection does it) would get "draw again, move nothing"
from the engine itself, with no clock games and no palette locks. The cost is
real reverse engineering of the reflection render path, which is why it is
the fallback and not the road taken.
