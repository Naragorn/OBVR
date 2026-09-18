# Foliage and HDR investigation — 2026-09-12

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


## Current change

`Render.StableLeafBillboards=1` changes main-view SpeedTree leaf-card orientation.
Cards face the character's horizontal position, with world up. Walking around the
tree changes its basis; HMD yaw/pitch/roll and leaning do not. Both stereo eyes use
the same player and tree positions. `0` restores the engine's original orientation.
This is a leaf-shader change, not a generic NiBillboardNode override. It does not
advance or freeze wind, change camera matrices, or alter particles. Secondary
camera pointers are excluded. Visual LOD/wind/shadow/reflection consistency remains
unverified; pointer exclusion alone does not prove that every mod's offscreen pass
uses a different camera. The fixture proves hook execution, not visual quality.

## Binary and source evidence

- Local `Oblivion.exe` 1.2.0.416, disassembly retained in
  `build-ci/oblivion-disasm.txt`: the leaf setup method at `007F15E0` reads ESI
  from its NiTransform argument. The original call at `007F16CF` is
  `E8 9C FA FF FF` → `007F1170`. Installation verifies these bytes and refuses
  mismatches. `src/render/LeafFacingHook.cpp` replaces only this call.
- `007F1170` reads the active NiCamera pointer at `00B43124`. It copies world
  rotation column 1 (`+68/+74/+80`) to `00B46768`, and column 2
  (`+6C/+78/+84`) to `00B46758`, with zero fourth components.
- **Column 1 is UP, column 2 is RIGHT.** Verified by the same binary's
  `00701970` SetCameraViewProj: it passes column 0/1/2 as at/up/right to the
  renderer virtual call at `vtable+140`. The retrieved TESReloaded declaration
  agrees: `SetupCamera(NiPoint3* pos, NiPoint3* at, NiPoint3* up, NiPoint3* right, ...)`.
  This differs from the parent CameraNode axes used by OBVR's Rotation helpers.
  Final hook writes RIGHT at `00B46758`, UP at `00B46768`.
- Source: [TESReloaded GameNi.h](https://github.com/llde/TESReloaded10/blob/master/TESReloaded/Framework/Oblivion/GameNi.h),
  retrieved copy `build-ci/research-tes/TESReloaded/Framework/Oblivion/GameNi.h`.
  It also defines `SpeedTreeLeafShader`, `SpeedTreeLeafShaderProperty` and leaf data.
- [TESReloaded ShadowManager.cpp](https://github.com/llde/TESReloaded10/blob/master/TESReloaded/Core/ShadowManager.cpp)
  explicitly supplies BillboardRight/Up separately from rock, rustle, wind and leaf
  data for leaf shadows. This supports the axis/animation separation; its custom
  shadow implementation is not proof of vanilla shadow behavior.
- [Construction Set Tree documentation](https://cs.uesp.net/wiki/Tree) describes
  leaf billboards and their camera-axis rock/rustle behavior.

Pure tests exercise enable/world/main-camera gates, all cardinal directions,
orthonormality, position/elevation invariance, zero/near-zero separation and
nonfinite/overflow input. Refused inputs preserve the original constants.
The engine logs `Leaves: character-position billboard basis applied to main camera`.
The first implementation's up/right destinations were swapped; the final binary
review caught and corrected this before the final package. Earlier schema-12
run `20260912-110434-364` validates menus/buttons but not that final axis correction.
Final run `20260912-110909-813` passed on the corrected DLL and logged successful
main-camera leaf-hook execution. This is still not visual acceptance of foliage.

## HDR: user measurement and unresolved cause

The user reports HDR-off removes almost all shimmering, with a small residual.
This isolates HDR as a strong contributor on their setup, but does not identify
which pass or history state is responsible. No HDR fix is claimed or installed.

`src/render/SceneRenderHook.cpp` calls the whole engine render twice, including
image-space effects. Second-pass frame time is zeroed; no inspected code snapshots
HDR adaptation history or verifies eye ownership of its targets. Shared exposure
history is therefore a hypothesis. Stale reflection/shadow view state and ordinary
aliasing remain distinct possibilities. Previous mono water-reflection observations
do not establish the cause of this user's HDR-ground flicker.

Next controlled capture: same outdoor save/time/weather, fixed pose, head rotation,
translation; compare mono/dual with HDR off/on. Inspect scene color before HDR,
luminance/adaptation history, final output and reflection targets, with actual target
identity and per-eye camera matrices. If adaptation/history is confirmed, update
exposure once per simulation frame and share it between the eyes. If a screen-space
pass reads the other eye's data, correct its inputs/history. HDR-off is a diagnostic
control, not a root-cause fix.

## Research limits

Exa was used first. DeepWiki had no indexed TESReloaded10 internals; its xOBSE
answers described billboard types/weather parameters, not runtime HDR history.
Context7's legacy SpeedTree lookup produced unrelated libraries. I could not verify
HDR history ownership through those services. The leaf hook above instead rests on
retrieved source and the actual local binary. No guessed SpeedTree library API is
called. Physical Index ray parity, NPC dialogue placement and outdoor leaf behavior
still require visual verification in the headset.
