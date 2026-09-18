## Full capture-MVP candidate - 2026-09-17

The manual ScreenShot51.bmp through ScreenShot57.bmp set was measured against
the installed pre-HMD-position DLL and still fails: the strongest ordered cyan
band moves 107.0 of 320 sampled pixels (threshold 25.6; R2 0.950). No game was
started during this review.

The source-only candidate removes the remaining camera-relative reuse step. The
first eye stores one complete capture water MVP per water draw (up to the bounded
queue), and the second eye replays the matching draw entry without multiplying it
by the later WorldMat. If the two passes disagree or the queue is full, the path
falls back instead of applying a wrong matrix.
The stable and diagnostic pixel shaders receive the original local water vertex
in t0, while oT1 remains the vanilla lighting/fresnel input. The vertex patch
keeps oPos.w live and leaves the original oT0=v0 local-position source.

Evidence from the local suites: water_reprojection_test 371 checks / 0 failures,
the full native CTest suite 63/63, the Python visual-contract suite 6/6, and the
D3DX9 pixel-shader assembler 1246 bytes assembled. The local Release DLL candidate is SHA256 C64A635084A38FE2EF91A83551B1DFC2E10275EC7DC66B5D7DA4162F6DF31728. The installed DLL remains the older pre-HMD candidate (SHA256 0698322090869181F0A862288D41E88617F83C463264FEF5E6E5B90319CC323A). This is a source/test
candidate only; it has not been deployed while the user is in VR, and a fresh
in-headset screenshot sequence is still required.

## Pre-HMD capture-position candidate — 2026-09-17

The manual `ScreenShot47.bmp`–`ScreenShot50.bmp` set still failed with an ordered drift of **88.1/320 pixels** (threshold 25.6; R² 0.940) after the center-only shader. The remaining capture path still inherited the post-HMD camera position even though its rotation was head-independent. The new candidate uses the camera local position read before OBVR applies HMD and eye offsets, composes that position under the real parent transform, and keeps the center-only reflection sample.

The deployed DLL has SHA256 `0698322090869181F0A862288D41E88617F83C463264FEF5E6E5B90319CC323A`; the previous Center-only DLL is backed up at `build-ci/OBVR-before-pre-hmd-water-position-20260917-1306.dll`. The targeted native water tests and Release build pass. A fresh manual HMD sweep is required to confirm the pixel effect.
## Center-only water candidate — 2026-09-17

The newest manual set `ScreenShot40.bmp` through `ScreenShot46.bmp` still fails the visual oracle: the ordered reflection band drifts **129.7 of 320 sampled pixels** (threshold 25.6; R² 0.991). The center fallback therefore did not remove the normal covered-pixel seam. The next candidate removes the left/right reflection samples and their edge-weight blend entirely; the stable pixel shader samples only the head-independent center capture while keeping the vanilla wave, Fresnel, fog, and lighting code. This is a targeted test of the measured moving seam, not yet a confirmed in-headset result.

Center-only shader assembly is **1261 bytes**. The Release DLL is installed as SHA256 `F86862EE63165E7D1F4AFB30DD0DBA8A5D4FD1DD12F65DA1C377A38292863246`; the previous installed candidate is backed up at `build-ci/OBVR-before-center-only-20260917-1248.dll`. Native CTest remains **62/62**, the Python water harness **6/6**, and the standalone shader assembly succeeds. Manual HMD validation still needs a fresh screenshot sequence after this deployment.
## Wasserreflexion: QPosAdjust und HMD-Stabilität — 2026-09-17

Die neuesten Screenshots `ScreenShot34.bmp` bis `ScreenShot39.bmp` stammen aus dem manuellen Lauf vor dem Center-Fallback und bleiben pixelweise ein Fehlerbefund: Der stärkste blaue Reflexionsstreifen driftet um **156,0 von 320 Sample-Pixeln** (Grenzwert 25,6; R² 0,920). Die Auswertung liegt unter `[water-harness.json](../build-ci/water-screens/latest5/water-harness.json)`. Der vorherige Satz 26–33 driftete um 144,8 Pixel.

Die verbleibende Ursache ist aus dem lokalen Originalshader enger abgeleitet. `oT1.xy` wird aus `WorldMat*v0` gebildet und danach mit `QPosAdjust.xy` addiert. Der vorhandene stabile Pixelshader nahm diese kameraabhängig korrigierten x/y-Werte als Weltposition. Der native und der Diagnose-Vertexpatch schreiben deshalb zusätzlich die unveränderten `WorldMat*v0`-x/y in das zuvor ungenutzte `oT0`; beide stabilen Pixelshaderpfade kombinieren `t0.xy` mit `t1.z`. `oPos.w` bleibt weiterhin aus der live `ModelViewProj`, damit die Perspektivinterpolation denselben Rasterraum benutzt. Die Änderung berührt die Vanilla-Beleuchtungskoordinaten in `oT1` nicht.

Der Bytecode-Test deckt beide Vertexshaderpfade, alle sechs Instruktionsmuster, den live `oPos.w`-Quellregisterpfad und den QPosAdjust-freien `oT0`-Interpolanten ab. Die native Suite läuft mit **62/62 CTest-Zielen grün** (inklusive Runner-Handoff-Test); der Wasser-Test meldet **339 Checks, 0 Fehler**, und der Python-Harness **6 Tests, OK**. Release-DLL und installierte DLL haben SHA256 `F156A47BF1C410FA5E36268B965CCA8345F60B3343C0821DFB9A79A0026EA18C`; die vorherige DLL liegt unter `build-ci/OBVR-before-center-fallback-20260917-1212.dll`.

Ein anschließender echter `obse_loader.exe`-Wasserlauf (`build-ci/vr-tests/20260917-111930-195`) erreichte heute nicht den ersten D3D-Draw: OBSE und OBVR wurden geladen, der Oblivion-Prozess beendete sich danach mit Exit-Code 0. Daher ist der Pixelbefund des neuen Builds noch nicht bestätigt; die HMD-Sweep- und Screenshot-Auswertung muss nach einem erfolgreichen Gerätestart erneut laufen.

Der nächste Kandidat ist als Build `F156A47BF1C410FA5E36268B965CCA8345F60B3343C0821DFB9A79A0026EA18C` installiert. Im stabilen Pixelshader ersetzt der neue Pfad den `c7`-Fallback bei fehlender Projektionsabdeckung durch den mittleren Capture-Sample `r3`; dadurch sollte die helle vanilla Reflexionsfarbe keinen wandernden Streifen mehr erzeugen. Das ist eine gezielte Hypothese aus dem gemessenen Coverage-Einbruch, noch kein bestätigter Gerätebefund. Der alte Build bleibt unter `build-ci/OBVR-before-center-fallback-20260917-1212.dll`. Native CTest läuft aktuell mit **62/62**, der Python-Harness mit **6/6**, und D3DX assembliert den Shader zu 1977 Bytes. Der Runner verfolgt jetzt auch den verzögerten Steam-Handoff (eigener Test grün); der Lauf `build-ci/vr-tests/20260917-122433-640` endete trotzdem vor dem ersten D3D-Draw. Deshalb gibt es noch keinen neuen Pixelnachweis für diesen Kandidaten.
# Real-engine VR replay suite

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


Schema 6 also measures startup laser/cursor convergence. `-MenuOnboarding` starts
with Full VR and ControllerMenus disabled, selects Full VR using both sticks and
a trigger, reopens onboarding for a separate laser-click check, then verifies real
main-menu selection pointers advance and return. Finally it selects Load and
checks that trigger confirmation opens the Load menu before loading the copied
fixture. These checks exercise production input delivery in the actual engine.
They use synthetic controller poses/buttons, not physical hardware actuation.

Status (2026-09-10): **startup menu checks and ten real-engine cases passed**,
with twenty eye captures (schema 6). Final run: `20260910-231751-526`.
Both INIs were restored byte-for-byte; the runner exited successfully.
The suite found and now rejects stretched wrists and stale hand-model bounds.
Both fixes were verified against failing real-engine runs and inspected eye images.
This is a developer harness, not a claim that Full VR is finished.

`tools/vr-test-run.ps1 -Fixture <absolute-path-to-save.ess>` makes an isolated copy
of the save and its optional OBSE co-save. It changes `General.SLocalSavePath` to
a unique test directory, enables Full VR, hand placement, dual-pass rendering and
`Debug.VRTestSuite`, and disables onboarding and configuration reload. Both INIs
are backed up before mutation and restored byte-for-byte in `finally`.
Do not terminate the runner itself or shut down Windows during a run; if that
happens, restore the `.ini.original` files from the run directory manually.

`obse_loader.exe` is the default, matching the user's working installation. The
runner claims only a new Oblivion child of that exact loader PID with matching
executable path. `-SteamLaunch` uses `steam.exe -applaunch 22330` and requires
matching Steam process-log evidence; `-DirectLaunch` selects Oblivion.exe.
The Steam launcher route reproducibly crashes before the main loop here, even
with replay disabled; the xOBSE README recommends that route but measured local
behavior takes precedence. The internal cause of that startup difference is not
established. Never kill Steam or a pre-existing game.

The existing production input bridge sends OS keyboard/mouse events. The weapon
case therefore requires the game in the foreground. The agent focused the observed
Oblivion window through Computer Use for the successful runs; the script
alone does not yet manage focus. A background run correctly fails the weapon case.
`-DisableReplay` is a startup comparison diagnostic, not a passing suite run.

The opt-in hook replaces input poses only. Oblivion, xOBSE, skeleton evaluation,
DXVK, the renderer and OpenVR compositor remain real. The suite loads only the
fixed name `OBVR_TestFixture` when the main menu is observed. Execution of this
load command succeeded in the recorded loader runs (`accepted=1`, followed by
`world ready`). Original saves remained untouched.

Each case settles for 60 frames and checks 30 frames, except ready-weapon, which
settles for 150 frames (including a stick-click pulse) and checks 30 frames:

| Case | Measured assertion |
| --- | --- |
| Baseline | Loaded first-person world, both hands placed, both eyes captured and successfully submitted |
| Head translation | 20 cm head shift moves the camera by the corresponding game units; stationary controller's hand stays relative to the player |
| Hand yaw | Actual placed hand axis rotates 90 degrees |
| Tracking loss | No stale right-hand placement or attack/cast/grab/swing controls |
| Recovery | Valid hand placement resumes without controls firing |
| Ready weapon | Right stick press/release reaches Drawn; both wrist lengths and actual mesh bounds are checked |
| Drawn yaw | 90-degree rotation with the hands visible; joint lengths and skin bounds stay valid |
| Drawn head translation | Stationary hands stay fixed while the head moves 20 cm |
| Drawn tracking loss | Both placements stop; restored animation retains valid wrists/bounds and no combat controls |
| Drawn recovery | Placement returns with valid wrists and skin bounds |

Each case requires two BMP captures. `tools/vr_test_report.py` rejects missing,
duplicate, failed or incomplete results and absent/invalid image headers. It also
requires runner evidence of a finished owned process and byte-exact restoration of
both configs; missing, malformed, timeout and false-restoration reports fail. This
is not an automatic visual-quality oracle: a BMP header proves neither correct
pixels nor correct visible weapon meshes. The numeric measurements concern bones, camera
positions, wrist lengths, actual mesh bounds and submit return codes. Comfort, physical display reprojection,
room-scale collision, melee NPC fixtures and full gameplay are not covered.

Artifacts are kept under `build-ci/vr-tests/<timestamp>/`: original/test INIs,
fresh logs, available crash dump, eye images, `runner.json` and `report.json`.
The isolated saves are retained for reproduction; original saves are never used
as the active save directory. A runner timeout or engine crash is a failure.

Validation:

- 56 CTest targets passed, plus Python report and PowerShell runner tests.
- `tests/VRTestReportTest.py` exercises complete, missing, duplicate, failing and
  invalid-image evidence; `tests/VRTestRunnerTest.ps1` checks parser syntax and
  section-aware INI changes. Process lifetime/cleanup is also checked against
  actual failed runs, not comprehensively mocked.
- `20260910-211346-979`: direct EXE startup produced Steam error
  `5:0000065434`; no fresh plugin log. Timeout correctly failed; both INIs restored.
- `20260910-211733-902`: Steam launcher successfully loaded xOBSE and OBVR.
  Engine then crashed before main-loop test/load markers. Windows recorded
  `obse_1_2_416.dll+0x86cc6`, initially `0xc0000005`, then `0xc000041d`.
  Cause not established. Both INIs restored. No case or eye capture completed.
- `20260910-212248-287` reproduced the same pre-task crash;
  `20260910-212457-989` reproduced it with replay disabled.
- `20260910-212709-621`: loader route ran all five original cases. Head translation
  failed all 30 checks. The skeleton parent was at the origin and was incorrectly
  used as the world camera.
- `20260910-213118-910`: after passing the actual cyclopean render-camera pose to
  hand placement, all five cases passed with ten BMPs.
- `20260910-213505-617`: schema 2 adds ready-weapon and an absolute hand/camera
  proximity check. First five passed; background OS-input delivery failed ready.
- `20260910-213814-177`: same build, game explicitly focused by agent; all six
  cases passed. The diagnostic recorded stick release -> ready intent -> F down
  -> engine Drawn. Twelve images captured; both original configs restored.
  Visual inspection of case 5 shows hands, but stretched/deformed wrist geometry.
  Bone positions passing does not validate skinning or hand appearance.

Sources: [xOBSE README](https://github.com/llde/xOBSE#installation),
[Console/Tasks ABI](https://github.com/llde/xOBSE/blob/master/obse/obse/PluginAPI.h),
[archived Valve command-line documentation](https://web.archive.org/web/20250624183300/https:/developer.valvesoftware.com/wiki/Command_line_options).
The live Valve wiki returned its anti-bot page; the archive explicitly documents
`-applaunch`. Local Steam logs independently confirmed AppID 22330 launches.

Measured regressions and fixes:

- `20260910-215246-427`: the actual `Hand` NiTriShape has 1,708 vertices and 36
  skin bones. Each side includes Forearm (34 vertex influences), ForearmTwist
  (54), Hand and finger bones. Pinning only Hand stretches those mixed influences.
- `20260910-215454-695`: schema 3 rejects the old placement, with wrist lengths
  38.2234 / 35.4264 instead of the fixture's 14.776 model units.
- `20260910-215725-999`: moving the forearm group while preserving animated
  child-local transforms passes; lengths 14.7762 / 14.7764, stretched strips gone
  in the captured image. This is floating-hand placement, not full arm IK.
- `20260910-220037-496`: schema 4 adds the four drawn-hand phases. Numeric checks
  pass, but both eyes show missing hands during drawn yaw. Passing pose and joint
  checks still did not prove visible geometry.
- `20260910-220244-334`: diagnostics show the separate Hand mesh kept its bound
  from before bone placement; it did not cover either controller hand.
- `20260910-220510-159`: schema 5's bound-containment check rejects ready, drawn
  yaw, drawn lean and recovery while the old bounds remain. Tracking loss passes
  because the restored animation agrees with the original bound.
- `20260910-220622-808`: geometry refresh after both placements passes all ten
  cases, 30 checks each, 20 BMPs. Drawn-yaw left-eye image now shows both hands.
  The engine computes the real skin bounds; culling is not bypassed or padded with
  a huge radius. Both original configs restored.

The fixture is the local Hawkhaven Amy save (unarmed fists, not a sword fixture).
Wrist oracle 14.5 < length < 15.0, divided by forearm world scale, is specific to
that skeleton. The Hand bound must contain both wrists within one unit and have
0 < radius < 100. A different skeleton/fixture needs its own verified contract.
Neither condition proves pixel quality, all weighted vertices, weapons or armor.
Hands are still absent in sheathed baseline captures; physical controller poses
and buttons are replaced by replay input. Forearm placement requires the verified
Bip01 parent group; unsupported rigs refuse placement. Open wrist ends remain
visible with hidden arms; no wrist-cap asset or shoulder/elbow IK is implemented.

Layout evidence: [xOBSE NiGeometry.h](https://raw.githubusercontent.com/llde/xOBSE/master/obse/obse/NiGeometry.h)
and [NiObjects.h](https://raw.githubusercontent.com/llde/xOBSE/master/obse/obse/NiObjects.h).
One primary-header error was found: Bone.numWeights is declared UInt32, but the
local Oblivion 1.2.0416 binary reads a UInt16 at +48, stride 4C. NiSkinData RTTI
resolves vtable A80424; method 72EFF0 reads the word at 72F06F, and serializer
72F750 writes two bytes at 72F7FA..72F80C. High padding F56D was observed in Hand.
SkinProbe uses the verified 16-bit count, readable-region bounds and bounded work.
DeepWiki could not verify the structure; Context7 has no xOBSE library. The binary
and directly fetched source take precedence over incomplete generated summaries.

The geometry refresh is the existing engine update at 707370 with controllers
false. NiTriShape virtual 18 -> 707580 invokes virtual 1E -> 722AA0; it calls
72BB30 to union bone-space skin spheres using current world transforms. Updating
only a forearm subtree cannot reach the separate sibling Hand mesh. The bounded
refresh covers NiTriShape/NiTriStrips under the current first-person root.

Next: add menu/mode-transition and held-input tests, actual equipped-weapon/NPC
fixtures, and a visual oracle for missing hands. The input bridge's focus
requirement remains; an agent-focused run is not a standalone background harness.

Input API research: the primary xOBSE `Commands_Input.cpp` contains `TapControl`,
`HoldKey`, `ReleaseKey`, and `MoveMouseX/Y`. DeepWiki incorrectly claimed there
was no `TapControl`; direct source wins. No input-bridge replacement has shipped.

## Controller follow-up validation — 2026-09-11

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


## Mapping update validation — 2026-09-11

Runtime regression `20260911-092610-621`: schema 7 PASS, startup plus ten world
cases; both INIs restored by the runner. After this run only two header comments
were edited, requiring a rebuild for the package freshness guard. No logic changed.
Final installed/package DLL SHA256:
`81B090B938A1A373ED1699C318D4A6C49FC17FF8532653D6C745AF854410B23A`.
Installed INI mapping comments were updated afterward without changing settings.
Package: `build-ci/native-package/OBVR-0.1.3.zip`. This engine replay does not exercise
physical jump/sneak or a grabbed object; those new paths have pure logic tests only.


## Automatic water reflection oracle — 2026-09-17

`tools/water_visual_harness.py` is a standalone check for the HMD-dependent
reflection symptom. With no game process it verifies the stable shader contract:
world-space `t1` is consumed by the pixel shader, capture matrices are uploaded
as camera-only constants `c13`–`c24`, and the old projective reflection
interpolants are absent. Given a screenshot folder, it decodes ordered
`ScreenShot*.bmp` files without Pillow, measures the blue/cyan reflection-band
centroid in three lower-water windows, and fails when a band drifts by at least
8% of the sampled width with a linear-fit R² of at least 0.45. Missing or
unusable pixel evidence is reported as `unavailable`; it is never a pass.

The runtime side parses `VRTEST water-image` and `VRTEST water-matrix` lines,
checking capture-position and capture-rotation ranges and refusing any
fallback frame. The normal runner preserves screenshots written during its
controlled interval so `vr_test_report.py` can include the visual result in
`report.json` automatically.

Run it against the user's captures with:

```
<bundled-python> tools/water_visual_harness.py --artifact-dir build-ci/water-screens/latest3
```

The current `ScreenShot18–25.bmp` sequence is a measured FAIL: the strongest
window moves 146.7 sampled pixels against a 25.6-pixel threshold (R² 0.995).
The source contract is PASS. This is a pixel regression signal, not a claim
that every scene-wide camera motion is water motion; the ordered sequence must
contain the same water view while the head is swept.