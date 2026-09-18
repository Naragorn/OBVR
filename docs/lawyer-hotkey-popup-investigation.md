# Lawyer: wait and hotkey graphics in VR

Investigated 2026-09-13. Status: evidence reviewed; root cause unconfirmed.
No runtime fix, installation change, or claim that the current build fixes this report.

## Evidence

- Video: `C:/Users/Nadi/Downloads/hotkey popup.mp4`, 24.876 seconds,
  SHA256 `AE4C2A1765AF1990B4EE7874FE7310CA2E09D81E51E50C4EF1F8C3D1CBF022A6`.
  Decoded locally; inspected a nine-frame contact sheet and the full-resolution
  frame at approximately four seconds. Outputs: `build-ci/hotkey-popup-contact.jpg`
  and `build-ci/hotkey-popup-4.png` (additional frames at 15 and 21 seconds saved).
  The hotkey wheel and wait slider overlap; the HUD and gate interaction text
  remain visible. This establishes the displayed symptom, not which menu has
  input focus or whether either graphic is a stale/incorrect draw.
- Log: `C:/Users/Nadi/Downloads/OBVR(1).log`, SHA256
  `A31FD4C9C7A99BD1844112131886284EFCB369525B83BF4C27243F3D87E59023`.
  Line 1 identifies OBVR 0.1.3. Lines 11–19 record dual stereo, HUD overlay,
  between-pass HUD capture, and live menu backgrounds enabled. Line 20 records
  a successful OpenVR scene connection. Lines 3108–3109, 3195, 3213 and 3248
  record changes in controller tracking availability.
- Recorded game-menu transitions are all labelled `none (0x000)`, including
  lines 1169/1282 and 1491/1582. These labels cannot identify SleepWait or
  QuickKeys, and do not prove that no menu was active. There are no raw button
  samples or injected-key records establishing what caused the graphics.
- The reporter says holding a motion-controller menu button suppresses the
  symptom, releasing restores it, unplugging a gamepad does not help, and a
  cable/SteamVR test also reproduces it. These are reported observations, not
  locally reproduced tests. The supplied video and log have no established
  common timing reference.
- The reporter's INI, mod list, and exact DLL are unavailable. The version
  string alone cannot identify the source revision or local configuration.

## Code findings and limits

Inspected the committed source at
`8ea8d32b6ad49b2d8a9bdf9c1985be112d3888f5` as the older implementation available
locally, as well as the substantially modified working tree. Neither is proven
to be the exact source used to build the reporter's DLL.

In that committed `src/camera/CameraHook.cpp`, hand input remains active when
either `handTracking` or `hands.controllerMenus` is enabled and a headset is
connected. `src/vr/HandMode.cpp::UpdateMenusOnly` also runs
`PlanGamepadControls` when `gamepadLayout` is enabled. Thus choosing head/keyboard
play or disconnecting a separate gamepad does not by itself establish that OBVR
has stopped reading motion controllers.

The committed `src/vr/OpenVRBackend.cpp::ReadHand` copies legacy controller
button masks and axes. The working tree instead reads explicit actions in
`ReadHand`, with neutral-on-failure logic in `src/vr/ControllerActions.h`, and
has context/reconnect suppression in `src/vr/HandSession.h`. These are existing
changes, not a fix made for this report. The log cannot establish whether any
of them addresses Lawyer's fault.

There is also a credible rendering hypothesis: both menu graphics are visible
over the HUD, and this run uses the extra between-scene interface pass.
`src/render/InterfaceRenderHook.cpp::RunHudPassBetweenScenes` calls the interface
renderer early; `src/render/HudLayer.cpp::BeginCapture` accumulates multiple
captures within one frame. `docs/vr-modding/ui-and-hud.md` documents the original
between-pass capture as a workaround for an unexplained dual-render interaction.
This is a place to investigate, not proof that either mechanism caused the
reported graphics. The video alone cannot distinguish incorrect rendering from
real menu activation.

No supplied evidence identifies Oblivion Reloaded, NorthernUI, another input
mod, or a transport/runtime setting as the cause. Do not prescribe a clean
install or promise that removing a particular mod fixes this report.

## Smallest useful follow-up

Ask the reporter for one controlled test before replacing their build:

1. Fully exit the game and back up their active OBVR.ini. The supplied log names
   `C:/Program Files (x86)/Steam/steamapps/common/Oblivion/Data/OBSE/Plugins/OBVR.ini`.
2. In its existing `[Hands]` section, set `Enabled=0` and `ControllerMenus=0`.
   Restart, leave the VR controllers idle, and test with keyboard/mouse.
   These exact keys and the disabling gate were verified in the committed
   `src/core/Config.cpp` and `src/camera/CameraHook.cpp`.
3. Record whether the graphics persist and whether keyboard movement and normal
   Escape/Tab menu controls respond. Send that run's log and edited INI, then
   restore the backup.

If the symptom stops, the result implicates the OBVR controller path but does
not yet distinguish bindings, tracking edges, or menu-context handling. Obtain
raw action states and emitted keys around the transition before changing logic.

If it persists, test separately with `[Render] Stereo=none` and
`HudBetweenPasses=0`, retaining the input-disabled settings. These values are
accepted by the committed config parser. This is a temporary single-view VR
diagnostic, not a fix or a playable stereo replacement. Do not test only
`HudBetweenPasses=0` while retaining dual stereo: the repository documents that
this can remove the HUD, which would conceal the symptom rather than explain it.
Restore all settings afterwards. A difference narrows the fault to the render
path; it does not isolate early capture from the second world render.

If a diagnostic build is needed, capture actual top-menu/visibility state,
per-hand input and injected key edges together with the frame number. The
current report has none of those correlated measurements.

## Validation performed

Read the supplied log; decoded and visually inspected sampled video frames;
compared committed/current controller and HUD paths; verified diagnostic INI
keys against the config parser. No game reproduction, controller test, or
render-path A/B test was run. No production logic changed, so no new logic tests
were added or claimed. The reporter's outcome remains unverified.
