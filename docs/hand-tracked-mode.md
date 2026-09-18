# The hand-tracked mode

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


OBVR today is a head-tracked mod: the headset moves the camera, the gaze aims, and
everything else stays with the mouse, keyboard or gamepad. The hand-tracked mode is the
other shape - motion controllers in both hands, the weapon in the right one, menus on the
wrists, the world driven from the sticks - behind one toggle, `[Hands] Enabled` in
`OBVR.ini` and "Full VR" in the headset settings menu.

**Under construction.** The mode is off by default, the first-start walkthrough shows the
"Full VR" as a selectable experimental mode. Start menus accept controller laser input
even with `ControllerMenus=0`; that setting still controls optional controller input
after loading a world in Keyboard/Gamepad + VR. Ten synthetic-input
replay cases now pass in the real engine/compositor, including visible floating
hands and regressions for wrist stretching and stale skin bounds. Physical controller
use and full gameplay are not validated. See [the suite evidence](vr-test-suite.md). Switching it on in
`OBVR.ini` or the settings menu is at your own risk; reports from doing so are welcome.

This document is the ladder, rung by rung: what is built, how it works, what it assumes,
and what the first headset session has to look at. Every rung was built from the engine
facts already established and from the OpenVR header, and every number is a starting
point.

## Mode and input review, 2026-09-10

`HandSession.h` separates explicit mode selection from perspective and centralizes
perspective routing and combat eligibility. Both menu types suspend combat. Mode/menu
transitions, controller/head tracking loss and recenter require held controller inputs
to return to neutral before they can fire again. Classic mouse/keyboard play is unchanged.
The review fixes also consume a bow reach after its draw and clear all gamepad edges on
reset. Pure regression tests pass; selected engine replay cases now also pass. Physical
controller/headset play validation remains open. Full findings
and the next weapon-placement/hit-geometry review are in [mode-input-review.md](mode-input-review.md).

Full VR now retains both perspectives: motion controls in first person, classic
controller/gaze behavior in third person; left B switches. ForceFirstPerson remains
obsolete and ignored. Keyboard/Gamepad + VR retains both perspectives. Motion hits now consume a single-use snapshot from a successfully
placed and read-back-validated hand. Missing placement, PinHands=0 and changed
player/weapon/root/cell veto it. Collision still uses a reach-based proxy along bone X,
not measured weapon-mesh geometry. A bounded linear sweep now checks adjacent poses. See
[mode-input-review.md](mode-input-review.md).

## How the mode is wired

- `vr::HandMode` (`src/vr/HandMode.h`) takes one frame of inputs - the head pose, both
  controllers, the frame time, whether a menu is up, the game's cursor - and decides
  everything: the aim, the arms, the controls, the wrists, the laser. It is pure apart
  from its few frames of state, and `hand_mode_test` covers every decision.
- `UpdateHandMode` in `CameraHook.cpp` runs it once per Present (so it runs on menu frames
  too, where the camera pass does not), presses the controls, moves the cursor, and hangs
  the overlay on a wrist. The camera pass reads its aim; the render pass places the arms.
- Controllers are read by role through `OpenVRBackend::ReadHand`
  (`GetTrackedDeviceIndexForControllerRole`, `GetControllerStateWithPose`, seated space).
  This is the **legacy input path**. Whether current SteamVR delivers button and axis
  state to an application with no action manifest is the first thing the log answers:
  "Hands: right controller tracked" with no reaction to the trigger means the pose comes
  and the buttons do not, and the next step is `IVRInput` with an `actions.json` next to
  `OBVR.dll`.
- The controls are the game's own: `game::ApplyHandControls` presses the keys and mouse
  buttons the player has bound (`[Hands] *Key`, vanilla defaults from Bethesda's control
  list) through `keybd_event` with scan codes and `mouse_event` - the route the input
  harness already proved reaches DirectInput. Only edges are sent, and everything is
  released when the mode stops or a controller is lost.

## Rung 1 - the hands are read, the weapon hand turns with the controller

Built. The arms' heading follows the right controller's heading relative to the head.

## Rung 2 - the hand in space: pitch and position

Built. `PlaceFirstPersonArms` applies the head-relative rotation of the right controller
and an offset in game units to the first-person arms node, on top of the animation, with
the same remember-and-restore base as the turn. The offset is the controller's distance
from a rest position (`RestHand*`, metres from the eyes) scaled by `UnitsPerMetre`.

Assumption to check: the node's parent space is the camera's. The log says
"First person arms: placed in the space of parent ..." once - if the parent is not the
camera or the arms fly off, `ArmsFollowPosition=0` keeps the rotation alone, and
`ArmsFollowPitch=0` falls back to the heading. Also to check: how far the skinned arm mesh
tolerates the offset before it tears at the shoulder.

## Rung 3 - the shot goes where the hand points

Built. `SetAimSourcePose` gets the right hand's heading (the head's plus the hand's turn
from it) and the hand's own pitch instead of the gaze, so bows, spells and swings are
resolved along the controller inside the engine calls that read the aim - no new sites.

The source is now selected explicitly by mode (PlanSourceAim): Full VR requires a
tracked hand and first-person gameplay and is independent of the classic AimFollowsGaze
setting. Losing the hand suspends the override instead of selecting gaze. Menus, absent
world and recenter invalidate the relevant source. AimAtSource=0 still disables source
swaps; a hand-aware fallback for unavailable hooks is not implemented. Pure source and
cache-lifecycle tests pass; actual spell/arrow direction remains a runtime check.

Sign to check: aim a drawn bow at something with the controller and see whether the arrow
goes left or right of it. The heading conversion is the head's own
(`FromOpenXR`, `HeadingOf`); the pitch is `PlayerPitchForGaze(SinPitchOf(...))`, the same
function the gaze uses.

## Rung 4 - the bow: draw and loose

Built. The right trigger past 55 % holds the attack control; releasing it below 35 % lets
go, and vanilla looses on release. The reach-back gate is built behind
`BowNeedsReachBack` (off by default): with it on, the trigger draws only after the right
hand has been behind the head since the last release - one reach per arrow. Switch it on
once the log shows "Hands: the right hand is reaching back" firing where it should.

## Rung 5 - melee: swings that register by speed

Built. The right hand's tracking-space speed crossing `SwingLight` starts a swing;
when the hand slows to half of that the swing ends, light or heavy by its peak against
`SwingHeavy`. With `MotionHits=0`, a light swing taps the attack control, a heavy one holds
it for `HeavyHoldSeconds` - the engine's own power attack - and hit detection stays the
engine's animation, which starts when the control goes down, so the blade lands a little
after the hand. The log says "Hands: a light/heavy swing" for the first twenty.

To tune: the two speeds. Pure head movement no longer changes swing speed. Physical
controller translation still counts; body-motion compensation is not implemented.
Menu/tracking/mode interruptions discard swing samples and timed attacks; recenter
also resets them. See [mode/input review](mode-input-review.md) for tests and limits.

### Strikes by motion (`MotionHits=1`, the default)

With a blade, a blunt weapon or bare fists drawn, the swing is the attack and nothing is
pressed: no attack control, no animation, and the trigger does not attack (it still draws a
bow). After successful render-time hand placement, `CaptureMotionStrike` constructs a
collision proxy along the calibrated hand bone's X axis for the weapon's reach, using the
engine's own arithmetic (the weapon's reach through `fCombatDistance`, or the hand's reach,
times the actor's scale). The next Present consumes it once, checks current gameplay
eligibility and source identity, then `StrikeByMotion` tests it against the high-process
list, the same list the engine's own target search walks. Each living one whose bound sphere
the blade passes within `HitBoundFactor` of the radius plus `HitPadUnits` is handed to
`Actor::AttackHandling` (0x005FEBF0) with that actor as the target and the power-attack flag
set when the swing's peak has crossed `SwingHeavy`; the engine does the rest - damage, block,
sneak attack, enchantment, crime, script events. One strike per body per swing
(`MeleeHit.h`, tested). The evidence for the function and its arguments is in
`GameAddresses.h` at `kAttackHandling`.

What to look at first: "Hands: strikes by motion armed" names the weapon type, the reach in
units and the reach setting's name - which should read `fCombatDistance`; anything else
means the setting address is not what it was read as, and the reach is still the engine's
helper's answer. Then "Hands: the blade struck ..." per strike, with the distance from the
body's centre and the bound radius the decision used. Check actual hand placement and
weapon alignment before adjusting bounds. Bone X and game reach are an explicit proxy;
the actual mesh hilt/tip have not been measured. Increasing collision bounds cannot fix
a wrong blade pose or a target crossed between two sampled frames.

The reach proxy now also checks between adjacent accepted poses of the same swing and
source, with at most 100 ms between frames. Linear endpoint interpolation catches
crossings missed by both discrete samples. Missing placement, context gaps, source
changes and recenter discard history. Only confirmed contacts damage; unresolved
queries stop after 64 iterations and log a bounded diagnostic. This is not rigid angular
interpolation or moving-target collision, and actual mesh geometry is still unmeasured.
See the derivation, research, tests and limits in [mode-input-review.md](mode-input-review.md).

Not built: the swing's sound and the fatigue an attack costs (both tied to the animation),
and NPCs block less, since they read the player's attack animation to decide when.

## Rung 6 - the shield: raised is blocking

Built. The left hand no lower than `BlockMinUp` below the eyes and at least
`BlockMinForward` in front holds the block control. "Hands: the left hand is up - blocking"
in the log.

## Rung 7 - spells from the hand

Built. The left trigger holds the cast control; the cast leaves along the right hand
(rung 3). A left-handed caster who wants the cast along the left hand is a later option.

## Rung 8 - menus on the wrists, unpaused, with a laser

Built. `HudLayer::SetWristPlacement` hangs the layer's overlay on a controller with
`SetOverlayTransformTrackedDeviceRelative`: on the right wrist on a world frame (the HUD,
`WristHudWidth`), on the left wrist on a menu frame (the Tab menus, `WristMenuWidth`),
placed `WristUp`/`WristBack` from the controller and tilted `WristTiltDegrees` towards the
eyes. Leaving the wrist hands the quad back to the head or room anchoring.

The laser: on a menu frame the right controller's ray is intersected with the left wrist's
quad, the hit mapped into the pixels the quad shows (the 2D's believed size), and the
game's cursor - read from the InterfaceManager's position fields - is walked towards it
with relative mouse motion (`LaserGain`, `LaserMaxStep`). The right trigger clicks. The
left menu button closes the menu, the right one is Escape.

`Render.UnpausedMenus=1` keeps the world running behind the player's own menus.

### The controllers on every menu, from the main menu on (`ControllerMenus=1`)

The target: SteamVR up, Oblivion started from its menu with the controllers in hand, and
nothing needs a keyboard or mouse from there to the game - the main menu, the walkthrough,
loading, character creation, the Tab menus, OBVR's own menu.

- **With the mode off** (`Hands.Enabled=0`, which is what the walkthrough starts with) the
  controllers still reach the menus: `UpdateMenusOnly` in `HandMode.cpp` runs instead of
  the mode, and presses nothing in the world - no aim, no arms, no gestures, no keys.
- **The laser points at whichever quad shows the game's menus.** On a wrist as before, and
  otherwise at the big quad on the head or in the room: `HudLayer::QuadInTracking` hands
  the quad's pose back in tracking space (the head's pose composed with the head-relative
  offset, or the room anchor's), `QuadFromPose` makes the quad, and the same `LaserOnQuad`
  and `PokeOnQuad` as on the wrist walk the game's cursor to the hit and click. Before a
  game is loaded (`game::PlayerInWorld`, the reference's parent cell) there is no wrist, so
  the main menu stays on its big picture whatever `WristMenu` says.
- **The laser meets the cinema picture when there is no quad** (2026-09-07). The main menu,
  character creation, loading screens and films are flat frames: the back buffer in both
  eye textures, centred on each eye's optical axis, submitted with a frozen levelled pose -
  a picture at infinity, not a quad in the room, which is why the beam used to end in the
  air there. `HeadsetRenderer::FlatPictureInTracking` now hands the anchor pose's axes, the
  picture's angular half-extents (its eye-texture pixels times tangents per pixel, from
  `EyeMirror::FlatPlacement` and the left eye's projection) and the frame window it shows
  (the flat source crop, in the cursor's pixel space) to `HandModeFrame::flat`;
  `LaserOnFlatPicture` meets the hand's ray with a stand-in plane two metres ahead of the
  anchor, where the beam ends, and takes the pixel from the HEAD's view of that point -
  tangents against the half-extents - so the cursor lands where the wearer sees the beam
  end. No finger press there: nothing is at arm's length.
- **The hand that pulls its trigger holds the pointer** (`HandMode::StepPointerHand`): a
  pull on the left takes the laser to the left hand, and that pull is also a click; a pull
  on the right takes it back. Both pulled on one frame changes nothing; a hand that is not
  tracked cannot hold it. `PlanHandControls` clicks from the pointing hand
  (`HandFrameInput::pointRight`). The wrist menu is the exception: there the hand without
  the menu points.
- **The beam** is drawn: `render::LaserLayer`, an overlay of raw pixels (`SetOverlayRaw`,
  index 62 of `IVROverlay_028`) hung on the pointing controller along its pointing axis for
  as long as the way to the quad - `LaserBeamTransform` - with its width re-derived from the
  length so it stays the same thickness to the eye. `LaserBeam=0` switches it off.
- **Menu navigation:** either stick selects entries; the trigger confirms after
  navigation. Laser movement resumes pointing. Stick movement does not open OBVR.
  The two-stick shortcut reads dedicated physical click actions from OBVR_Input,
  not legacy Axis0 (Index's legacy binding also sets Axis0 at 80% deflection).
- **OBVR's own menu and the walkthrough:** the sticks are the arrows, a trigger or A is
  Right - the next value, the next page - a grip is Left, a menu button closes the menu.
  Both sticks clicked open it, mode or no mode.
- **The controllers as a gamepad in the world** (`GamepadLayout=1`, 2026-09-07): with the
  mode off and `ControllerMenus` on, `UpdateMenusOnly` runs `PlanGamepadControls` outside
  the menus - the 360 layout Oblivion has (NorthernUI's "Dutiful" scheme) laid onto an
  Index: triggers attack and block, grips cast and grab, A jumps / activates, B is Escape /
  Tab, the stick clicks switch the view (`TogglePovKey`, R) and sneak, the trackpad clicks
  ready the weapon and open the quick menu, the sticks move and turn, both stick clicks
  stay OBVR's menu. The button bits are openvr.h's for the Index (A on the grip bit, B on
  the menu bit, the stick's click on Axis3, the grip on Axis2 - `OpenVRTypes.h`), and the
  stick is read from whichever of rAxis[0] and rAxis[3] is deflected; the first two dozen
  mask changes are logged ("Hands: right buttons=...") so a controller that differs shows
  itself.
- **The laser on OBVR's own panel** (2026-09-07): `SettingsMenuLayer::QuadInTracking` hands
  the panel's quad back (the room anchor, or the head composed with the distance),
  `HandMode::SteerSettingsMenu` meets the pointing hand's ray with it and answers the canvas
  pixel; `ui::RowAtPixel` (the painter's own layout, pinned to the highlight bar by
  `menu_painter_test`) names the row, `SettingsMenu::Hover` / `OnboardingMenu::Hover` put the
  highlight there, and the pointing hand's pull is `ui::ClickActionFor` on that row - a
  toggle flips, a number steps by the half it was clicked on, a button fires, text is
  nothing (`PointAtPanel` in CameraHook). While the beam is on the panel the pull is that
  click and not the stick's Right; off the panel it is Right as before. The pull that moves
  the pointer to the other hand is spent on the move, here and on the game's menus.

What to look at first: at the main menu, a beam from the right controller onto the menu
and the game's cursor following it (the log says "Hands: the laser has the flat picture to
point at" when the picture is known); a pull on the left trigger moving the beam to the
left hand; the trigger pressing "New"; the walkthrough answering
the trigger with its next page; and in an inventory, stick selection and laser pointing. A
beam that misses the quad by a constant offset means the quad pose is not where the layer
hung it - `QuadInTracking` composes the render pose with the same head-relative transform
the layer submits, so the offset says which of the two moved.

To check: the wrist transform's orientation (the quad should lie on the forearm like a
watch face, tilted up towards the eyes); the laser's convergence (oscillation wants a
lower gain); and whether the cursor fields are in the believed pixel space, which the
cursor probe's numbers already suggested.

## Rung 9 - picking things up and throwing them

Built. Either grip holds vanilla's grab control (Z), and the per-frame grab update is
wrapped the way the attack update is: `PlayerCharacter::HandleInput` calls the grab
handler `0x00671170` every frame, which with a grab in progress calls the update
`0x0066D930` at `0x0067125E`. That update takes the grab distance at `player+0x584`, adds a
constant, and hands it to `0x005F11F0`, which builds the eye vector from the player's own
rotation fields through the same rotation makers the aim work read; the result is the
spring's target. So around that one call the rotation is swapped to the hand's direction
(the aim pose the camera pass already hands over) and `+0x584` to the hand's distance from
the eyes in game units, both put back on the way out. The held object hovers where the
hand is; swing the hand and open the grip, and it keeps the spring's velocity - vanilla's
own fling is the throw. The spring pointer at `+0x574` and its construction site are
NorthernUI's reading (`telekinesisSpring`, "assigned at 0x0066D879"); the distance field's
role is this binary's disassembly (written from the grab handler's argument at
`0x0066D8EF`, zeroed with the spring at `0x0066AD72`, read at `0x0066D9F9`).

To check: pick something up with the grip and move the hand - the object should follow
the hand, not the gaze. If it follows the gaze but not the distance, the constant added
to `+0x584` (the qword at `0x00A2FC68`) is larger than assumed; if it snaps to the face,
the distance floor (a quarter metre) is too small. The log says "Aim: the grab update
runs with the hand's direction and a distance of ..." once.

## Rung 10 - the body

Full arm IK and roomscale player-capsule movement are not built. Full VR and
Keyboard/Gamepad + VR both support first and third person; Full VR routes third
person through the classic controller/gaze path.

## Locomotion and the rest

Built: the left stick walks (WASD with `StickDeadZone`), the right stick turns
(`TurnSpeed` mouse pixels per frame), right stick up jumps and down sneaks, either A
activates and either grip grabs. The right stick click
readies the weapon, the left stick click opens the quick menu (F1).

Nothing in this mode touches the render pipeline: stereo, the bone lock, the menus in the
world, the crosshair all carry over unchanged.

## The first headset session, in order

1. `Enabled=1`. The log must say "Hands: right controller tracked, left controller
   tracked". If not, the roles are not assigned in SteamVR or the legacy path is dead.
2. Pull the right trigger with a bow drawn: the bow must draw. If nothing happens while
   the pose tracks, the legacy button path is dead - rung 0 becomes `IVRInput`.
3. Move the right controller: the arms should follow. Wrong direction: the sign at the
   "hand-tracked mode's first rung" comment. Torn or flying: `ArmsFollowPosition=0`.
4. Shoot at a wall: the arrow should land where the controller points, left/right and
   up/down.
5. Raise the left hand: "blocking" in the log and the shield up in the picture.
6. Swing: "a light swing" / "a heavy swing" in the log and the animation playing.
7. Open the Tab menu: it should hang on the left wrist; point the right hand at it and
   the cursor should walk to the laser; the trigger clicks.
8. Look at the right wrist: the HUD.


## Bone lookup and measurement follow-up, 2026-09-10

Bone lookup now allows 32 hierarchy levels with a total 512-node-attempt limit, replacing
the former six-level cutoff. It rechecks the current configured bone before every write
so a missing/changed descendant under the same root does not leave a stale cache.
Synthetic traversal tests pass. The Hawkhaven fixture run confirmed hand nodes at
depth 13 and measured the vanilla Hand mesh's 36 skin bones.
For actual attachment evidence, turn Debug.FirstPersonTreeProbe on after drawing a known
weapon in Full VR. OBVR.log includes names, parent identities, depth, transforms, axes
and bounds. Disable/re-enable to take another snapshot of the same root. These snapshots
are diagnostic engine-tree data, not measured mesh hilt/tip coordinates.


## Shared head/hand scale

Full VR enables positional head tracking at 1:1 UnitsPerMetre, independently of the
saved Keyboard/Gamepad + VR PositionalTracking/HeadMovementScale settings. Changing
mode takes a fresh positional reference when valid tracking returns, without changing
heading. The MaxLeanUnits boundary remains: motion gameplay and hand placement suspend
when the head exceeds it. Controller menus remain available to recenter. This is not
yet physical roomscale player-capsule movement or collision-aware leaning.


## Floating-hand skin and bound correction

Hand placement now moves the verified Bip01 Forearm group so its Hand child reaches
the controller pose. ForearmTwist and fingers retain their animated local transforms:
the Hand mesh is weighted to all of them, so pinning Hand alone stretched its wrist.
Geometry bounds are refreshed after both placements; otherwise a separate Hand mesh
could be culled using its old animation bound despite correct bone positions.
The engine tests preserve wrist length at 14.776 fixture model units and check that
the real mesh bound contains both wrists. This is not complete arm IK. Hidden arms
leave open wrist ends, and sheathed baseline captures still have no visible hands.
