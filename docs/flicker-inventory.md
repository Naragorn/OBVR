# Flicker inventory (2026-11-29)

Nadi, 2026-11-29: "Kein Flackern, siehe meine neue globale Regel! Generell schau dir mal an was
noch alles flackert in OBVR und fix wenn möglich." The rule is
`D:\Modding\claude-md-state-changes.md` ("State changes without glitches or side effects", eight
principles P1-P8 and a mandatory verification section).

This file collects every finding of the sixteen "State-change audit (2026-11-28)" sections (each
spec keeps its own text; this is the one list across them), re-checked against the code at
3fca204 (test3-1128-win, branch flicker-1129), with the transitions counted in a real session's
log and what this branch fixed. Nothing here was seen in a headset or run in a harness.

Marks: **R** read (code at 3fca204, file:line; or a log line), **D** derived from what was read,
**G** guessed. Logs: `D:\Modding\OBVR-run-logs\2026-11-28-2307\OBVR.log` (18711 lines, one
session: the guide from Options, two loads, eleven tablet opens) and `OBVR.log.prev` (2791
lines, a short session) - copies of Nadi's Windows run of 2026-11-28; "log:N" is a line of
OBVR.log, "prev:N" of OBVR.log.prev.

Severity = how visible x how often in play:

- **S1** - a whole element wrong (gone, doubled, in one eye only) in a common action; seen in the
  log or certain from the code on a path every player takes.
- **S2** - visible but smaller (a pop, a snap, a one-frame gap) or on a less common path.
- **S3** - rare, subtle, or its trigger was not seen in the logs.
- **S0** - no picture is wrong: documentation drift or a verification gap.

Cost: small (a pure function and a thin call, under a day of work with tests), medium (several
call sites or render code), large (engine unknowns, new state, or the headset needed to judge).

## Summary

| Severity | Findings | Fixed on flicker-1129 |
|---|---|---|
| S1 | 3 (TAB-5, OB-1, DEATH-1) | TAB-5 (its near-plane cause), OB-1 |
| S2 | 20 | KEY-1, MM-1, NEW-2 |
| S3 | 30 | TAB-4, CON-3 |
| S0 | 9 | NEW-3 |
| Out of scope (body, mirror, view back, weapon physics) | 15 (CON-6 and the 14 rows of that table) | handled elsewhere |
| Not a state change | 1 (NEW-4) | - |

The top rows, by what a player meets most:

1. **TAB-5 / NEW-1 - the tablet gone from an eye.** Seen in play: log:3393 "Tablet: not drawn into
   the left eye (no viewport, or a corner behind the eye) - the overlay shows it", and four
   overlay stand-in episodes in the first eight of eleven tablet opens (log:3394-3403, log:5862;
   the log's 12 lines for it ran out at log:5919). Fixed on this branch for its near-plane cause.
2. **OB-1 - the guide's window gone between pages.** Seen in play: every page turn of the start
   guide went Generic -> Main -> Generic (log:703-712, 730-738, 1137-1147, 1167-1177, 1187-1196,
   1199-1208), the window closed and a new one opened. Fixed on this branch.
3. **HUD-3 - the HUD pops at the load fade's halfway point.** Seen at both loads with a fade
   (log:1689 hidden at 1.00, log:1899 back at 0.48; log:9650 at 0.81, log:9757 at 0.48). Not
   fixed: medium, several overlays.
4. **MM-1 - a held trigger clicks into the next menu.** Seen in harness runs (controls-spec
   2026-10-21, hand-script-harness load-menu-click row). Fixed on this branch.

## The table

"At 3fca204" says whether the cause is still in today's code and where. "How often" is from the
logs where they show the transition, else what the code implies.

### Tablet (inventory-tablet-spec.md, "State-change audit")

| ID | What the player would see (element, frames, transition) | P | At 3fca204 | How often (logs) | Sev | Fix, cost, risk | Status |
|---|---|---|---|---|---|---|---|
| TAB-1 | A page switch (F1-F4) with no page read that frame: the tablet gone from both eyes for a frame, a second such frame the pages on the room panel. | P4 | R: `game/TabletMenu.cpp` ReadShownPage; `vr/MenuPlace.h:225` places only with a page | Not seen: 11 opens, every "put down" is followed by its "closed" (log:3412/3418 ... 12729/12734), none mid-session, across 54 Inventory and 19 Magic page reads | S3 | Hold the last page a few frames while the F1-F4 entry is in the stack. Small, low risk. | Open |
| TAB-2 | After any frame without the tablet, the page unrolls again from nothing over 0.35 s. | P5 | R: `camera/hands/ControlsOut.cpp:377` resets `tabletSeconds` on every such frame | Only after a gap (TAB-1, TAB-13, TAB-14); none seen | S3 | Reset the clock only on a real close (TabletClose's end, menu mode off). Small. | Open |
| TAB-3 | A close in a frame with the off hand untracked: one close machine says closing, the other not - the fading menus on the room panel with shade. | P3 | R: `camera/hands/LaserTargets.cpp:36` and `ControlsOut.cpp:436` step `StepTabletClose` on different inputs | Left controller never untracked in the log (0 lines; the right 92) | S3 | Step it once a frame, hand the result to both. Small. | Open |
| TAB-4 | A frame the raw top menu reads none with the pages up: the walk stops that frame, and a fade starting next frame pauses the world. | P8 | R: `game/MenuPause.cpp:135` raw `TopVisibleMenuId`, world sites `:86-88` the stable top | Not seen: the controls' 18 run/gated lines all name F1-F4 (0x001), none "none" | S3 | The stable top at the controls site too (one gate with CON-3). Small. | **Fixed** (flicker-1129, see below) |
| TAB-5 | The tablet gone from an eye for the frames one of its corners is nearer than the eye's near plane (4 units, 5.7 cm; the tablet held close and turned, an edge beside the face): from both eyes at once when the eyes look in parallel, from one when they are turned (canted); the overlay stand-in (no depth, no paper, another pose) a frame or two later, doubled over the in-eye tablet for a frame as it comes back (NEW-1). The once-a-session line names the left eye because it is captured first. | eyes, P4 | R: `render/TabletQuad.cpp:59-76` (at 3fca204) refused a piece with any corner nearer than the near plane, `:444-451` the eye then drew nothing; pre-transformed vertices are not clipped by the device | **Seen:** log:3393, stand-in episodes log:3394-3403 (3) and log:5862 (1), the first after a mirror tab was chosen (log:3223) - a hand mirror is held close | **S1** | Clip each piece at the near plane instead of refusing, as the device clips the game's own geometry. Medium, render code; the unclipped case stays bit-identical. | **Fixed** (flicker-1129, see below); the stand-in path itself is NEW-1 |
| TAB-6 | A message, quantity box or book shown a frame at the game's place (screen middle, over the page's right half) before it joins the face. | P1 | R: `game/TabletMenu.cpp` JoinFaceMenus moves after the frame's read | G: order of 2D pass vs move | S2 | Layer dump of the box's first two frames; if late, hide its popup the first frame. Small. | Open, unverified |
| TAB-7 | A book read alone: its first frame on the room panel ahead of the head. | P2 | R: ReadBookAlone returns no tablet until the book's pictures read | G; 5 Book menus in the log (log "a menu just changed - Book") | S2 | Hide the room panel while the Book menu is in the stack and no page read. Small. | Open, unverified |
| TAB-8 | B closes a book after the frame's read: one frame of the book's crop while the menu closes. | P4 | R: `ControlsOut.cpp:571-583` CloseBookByB clicks at once | G | S3 | Click at the next frame's start. Small. | Open |
| TAB-9 | Unrolling between the hands: one untracked frame of either controller or the head closes the menus. | P7 | R: `vr/TabletScroll.h:278`, `vr/MenuPlace.h:166` | Gesture not used in the log ("unrolling between the hands" 0); the right controller dropped 92 times in the session | S2 | Hold the share through a few untracked frames, as Held does. Small. | Open |
| TAB-10 | Let go short of open or rolled up: the tablet vanishes at once, no roll-back. | P5 | R: `vr/TabletOverlayGate.h:26-31` share 0 | Every gesture close | S3 | Design: animate the share down, or say in 4.5 that it vanishes. Decision for Nadi. | Decision |
| TAB-11 | Spec 4.5 says the unroll takes about 0.2 s; the code 0.35 s. | - | R: `vr/TabletScroll.h:397` | - | S0 | Update 4.5. | Open |
| TAB-12 | With the figure beside, the figure's page vanishes and returns with every item info, the face changes width. | P6 | R: by design (26.1) | Every hover on an item with info | S2 | Keep its place reserved while the info shows. Decision for Nadi. | Decision |
| TAB-13 | Esc over the pages: the tablet leaves the hand, the pages on the room panel under the Esc menu; back, it unrolls again. | P4 | R: specified (24.2) | Pause menu 2x in the log, not over the tablet | S2 | Keep the tablet in the hand with Esc on it. Decision. | Decision |
| TAB-14 | Off hand lost while open: the menus to the room panel, back with a new unroll. | VR | R: `vr/MenuPlace.h:225` needs `f.left.valid` | Left never lost in the log | S3 | Hold the last place for a short loss. Small. | Open |
| TAB-15 | No per-frame trace ties tablet, overlay, room panel and share together. | verif. | R | - | S0 | A `[Debug]` per-frame trace around open/close/turn/book close. Small. | Open |

### Containers by reaching (container-touch-spec.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| CON-1 | A hand passing a chest opens and at once closes it (panel for a few frames, the open hitch). | P7 | R: `vr/ReachOpen.h` Idle opens on the first frame in range | 0 reach opens in the log | S3 | A speed gate or 2-3 frames in range. Decision (the tester asked for no dwell). | Decision |
| CON-2 | Switching chests: first panel fades, nothing, then the second opens. | P4 | R: engine has one container menu | 0 in log | S3 | Keep the first panel's last picture until the second's first frame. Medium. | Decision |
| CON-3 | Walked away: the world runs on through the close's fade but the player stands still (about 22 frames). | P8 | R: `game/MenuPause.cpp:135` raw top; `game/MenuPausePolicy.h:101-107` needs Container on top | 0 in log | S3 | Same gate as TAB-4. Small. | **Fixed** with TAB-4 |
| CON-4 | The panel's first frame where menus open, then a jump onto the chest. | P1 | R: anchor only with camera and head known that frame | G | S2 | Hide the panel while its placement is pending. Small. | Open, unverified |
| CON-5 | Lock picked with the hand there: the minigame fades, then the chest opens. | P4 | R: engine | rare | S3 | Engine's one-menu design. | Decision |
| CON-6 | The reaching hand vanishes under the panel. | - | body code | - | - | Handled on body-3-1129 (the body under menus). | Out of scope |
| CON-7 | Pickpocket alarm while the menu is up. | P8 | not run | rare | S3 | Run reach scenarios. | Open |
| CON-8 | Per-event logs only. | verif. | R | - | S0 | Per-frame trace. Small. | Open |

### Keyboard, death (controls-spec.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| KEY-1 | SteamVR's keyboard closed (Done or its own close) over the text edit menu opens again the next frame: a keyboard that flashes back, or cannot be dismissed while the menu is up. | P3, P7 | R: `vr/VrKeyboard.h:229-240` StepKeyboardSession reopens for `TextMenuTakesKeyboard(top)` | 0 keyboard lines in the logs (no naming in that session) | S2 | Remember the runtime's close for that menu; open again only on a new menu or a new click. Small. | **Fixed** (flicker-1129, see below) |
| KEY-2 | Done in the naming menus types no Enter; the next click re-opens while the game still edits. | P3 | R (spec 4.38) | rare | S3 | Enter on Done there too. Small. | Open |
| KEY-3 | A covering menu closes the keyboard and drops queued keys. | P4 | R: `vr/VrKeyboard.h:76` | rare | S3 | - | Open |
| DEATH-1 | After a death the reload never starts; one eye the held world, the other DeathGrey. | eyes | cause not read (tester's report 2026-11-25) | rare | **S1** | First the tester's OBVR.log of such a death. Large/unknown. | Open |

### HUD (hud-on-hands-spec.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| HUD-1 | The layer's per-frame clear is a ColorFill DXVK defers: a frame whose 2D pass draws nothing hands the overlay last frame's HUD. | P4 | R: `render/HudLayer.cpp:150` (ColorFill), the eyes use `EyeMirror::BlackOut` `render/EyeMirror.cpp:782` | D, same class as the measured double main menu; only a compositor capture shows it | S2 | Clear with the blit. Small, risk in DXVK. | Open |
| HUD-2 | A menu opened during the game's fade cuts the fade to full light and back. | P5 | R: `vr/ScreenFade.h:103` sends 0 on a menu frame | 2 fades in the log, no menu opened mid-fade seen | S3 | Keep the compositor's fade over a menu that opens mid-fade. Medium; risk: a message box under black. | Open |
| HUD-3 | The HUD, hand HUD and crosshair go and come in one frame when the fade crosses 0.5. | P5, P6 | R: `vr/ScreenFade.h:87-90`, `camera/CameraHook.cpp:8520-8533` | **Seen** at both loads with a fade: log:1689/1899, log:9650/9757 | S2 | Scale the overlays' alpha with the fade. Medium (HUD layer, hand HUD quads, crosshair, enemy bars). | Open |
| HUD-4 | A hand HUD frame that cannot submit leaves the last quads up. | P4 | R: `render/HandHudLayer.cpp:166-183` | failure path only | S3 | Hide the quads on such a frame. Small. | Open |

### Main menu and the laser (main-menu-laser-analysis.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| MM-1 | A trigger pulled on the main menu (a button menu) and still held as Options or Load opens: the touch press arms on the held trigger and the release clicks into the new menu. | P7 | R: `vr/HandMode.cpp:1193` resets the touch press to Idle, `vr/HandInput.h:1520-1534` Idle arms on `triggerDown && hit` | Seen in every main-menu click run (controls-spec 2026-10-21; load-menu-click) | S2 | A reset that remembers a held trigger: arm only on a fresh pull. Small. | **Fixed** (flicker-1129, see below) |
| MM-2 | The main menu's flat picture and quad jump to the new anchor in one frame after a 30 degree turn. | P5, VR | R: `vr/FlatFollow.h:35-53` | Each turn away on the main menu | S2 | Glide as `StepViewAnchor` does. Small-medium; touches the main menu Nadi signed off - decision. | Decision |
| MM-3 | The game's cursor sprite pops back at the last cursor place when the beam leaves a menu. | P6 | R: `camera/hands/ControlsOut.cpp:682-687` | Menus on the controllers only | S3 | Keep it hidden while the menu is up once a laser was on it. Small. | Open |

### OBVR's windows and the lifecycle (native-menus.md, native-menu-lifecycle.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| NM-1 | Settings row -> controls card / weapon places / stow / adjust hands: at least one frame of no menu between (world unpauses, HUD and crosshair back, then all flips again). | P4, P8 | R: `game/NativeMenuPrototype.cpp:172-191` the requests, `:489` waits for `top==0` | Each such row | S2 | Hand over inside one window, or keep menu mode and the HUD hold across. Medium. | Open |
| NM-2 | A window shown, then filled by 5-20 console lines; a failed line leaves it half-filled. | P1, P2 | R: `:370`, `:406` log the failure, the window stays | G: task tick vs interface pass order | S2 | Close on a failed fill; measure the order once. Small. | Open, unverified |
| NM-3 | Escape over an OBVR window opens the pause menu on top. | P7 | R (onboarding-spec 3.2) | when Esc is pressed there | S2 | Consume Esc, close through the window's own tile. Small. | Open |
| NM-4 | Ownership by root pointer alone. | P3 | R: `:597` | - | S3 | Carry the lifecycle's generation. | Open |
| NM-5 | The stick-navigation paragraph describes code that is not in `src/`. | - | R | - | S0 | Mark superseded. | Open |
| NML-1 | The lifecycle machine is only installed by `[Debug] NativeMenuLifecycleProbe`. | P3 | R: `src/Plugin.cpp:106` | - | S0 | Wire it or record it as a diagnostic. | Open |
| NML-2 | native-menu-lifecycle.md says the bridge is never installed. | - | R | - | S0 | One paragraph on the probe. | Open |

### The start guide, Options (onboarding-spec.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| OB-1 | Page to page in the guide: "Done" closes the window, a later tick opens the next one - frames with no window in the dome, the generic menu's close and open, the top menu Main in between (re-arming the trigger's press on the new page). | P4 | R: `game/NativeMenuPrototype.cpp:787-791` closes, `:682` waits for the root to go, `:697` opens | **Seen**: every page turn of the guide run (log:703-712 and five more, see the summary) | **S1** | Refill the open window when the next page uses the same XML (all but the controls card), as Seated and Back already do (`:753-757`). Small-medium. | **Fixed** (flicker-1129, see below) |
| OB-2 | The comfort page's end is decided inside a getter with a side effect. | P3 | R: `:994-997`, called from `render/StageHost.cpp:222` and `game/OptionsMenuVr.cpp:184` | every guide run | S3 | Clear the flag where the page closes. Small. | Open |
| OB-3 | Guide up/down vs the main menu: whether a frame shows the window over the visible main menu. | P1, P4 | R: window in the task tick, the stage in OnFrameEnd | G | S2 | Hide the main menu in the tick that opens the first window. Small. | Open, unverified |
| OB-4 | The dome not reliably reached: grid alpha 0.64 a second after the fade out (log "Guide stage: a second after the dome faded out ... 0.64"); 1.00 after the fade in (log:717). | P2 | R: HoldScene off since its crash | each guide | S2 | Find the HoldScene crash, then the hold on again. Large. | Open |
| OB-5 | The title music after the six-second timeout comes back mid-phrase at full level. | P8 | R: `render/StageHost.cpp:252` GiveBack without a restart (`:148` restarts at the guide's end) | when no guide comes | S3 | Restart or fade in on GiveBack. Small. | Open |
| OB-6 | Another menu over the guide ends the whole guide. | P7 | R: `game/NativeMenuPrototype.cpp:712-716` | rare | S2 | Pause the chain under a covering menu. Medium. | Open |
| OB-7 | VR Options and VR Guide arrive after the Options menu is first drawn: a vanilla frame, a taller frame with a gap, the rows. | P1, P2, P6 | R: `game/OptionsMenuVr.cpp:93` ("MenuQue's insert is still to come"), `:111` places later; log:524 asked, log:529 placed a tick later | 3 Options opens in the logs (log:524, prev:2263, prev:2672) | S2 | Insert before the first drawn frame, or hold the menu hidden until the rows stand. Medium; how many frames are drawn in between is not in the log (a per-frame layer dump settles it). | Open |
| OB-8 | A B press carried across the new game's load skipped the intro film. | P7 | R (spec) | once | S3 | Drop B/Escape edges from before the film. Small. | Open |

### Others

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| SCR-1/2 | The immersive scroll design: the surface before the ack, the HUD override's reset. Not in the game. | P2, P8 | R: `vr/ScrollSession.h` only in tests | - | S0 | Design text. | Open |
| TUT-1 | A tutorial card read on a frame the hand mode is not yet active shows vanilla words. | P2 | R: `game/TutorialCards.cpp:28`, `:91` | G: first frames after a load | S3 | Decide from `fullVrMode`. Small. | Open |
| TUT-2 | Words follow a setting changed while a card is up. | P4 | D | rare | S3 | None unless seen. | Open |
| DIS-1 | After a load a cut corpse shows whole for 1 s, then the part pops off. | P1, P6 | R: `game/DismemberLogic.h:499` kRedoAfterSeconds 1.0 | **Not seen at loads**: all 15 redos of the session are logged during the loading screen, before "Load: the load is done" (log:1545-1567 < log:1606; log:7509-7537 < the second load's end at log:7616). A cell entered without a load screen is not in the log. | S3 | Hide the part's shapes until the redo. Medium. | **Fixed** (flicker-render-1130, see below): made again the first frame the part's joint is in the Havok world; two in-play redos found in Nadi's log of 2026-11-29 |
| DIS-2 | Gear put on a cut corpse waits up to 0.5 s for its re-point. | P4, P6 | R: `game/DismemberLogic.h:473` | rare | S3 | Catch the shape the frame it appears. Medium. | Open: never seen - no rescan found a shape drawn after a cut in the three logs of 2026-11-28/29 (see below) |
| DR-1 / SP-1 | With dynamic resolution under 1, a dual-pass or menu frame shows the world shrunk into a corner. | P4, eyes | R: `render/DynamicResolution.cpp:103-111` port without `IsSinglePassFrame`, crop `:113-119` with it | `DynamicResolution` defaults to 0 | S3 (S1 if on) | One scale decision a frame read by port, eyes and crop. Medium. | **Fixed** (flicker-render-1130, see below), with the single-pass crops' own error found on the way; the sharpness step at a path switch is a decision |
| DR-2 | The scale steps by up to an eighth in a frame. | P5 | R | only when on | S3 | Smaller steps down. Small. | **Fixed** (flicker-render-1130, see below): a 32nd a frame while on time |
| SP-2 | Path switch differences A6 (near objects culled on the single pass only), A3 (blur across the seam; a texture of another size). | P4 | R (spec) | at menus | S3 | See single-pass-stereo-spec A3/A6. | No switch difference (flicker-render-1130, see below): A6 culls the same on both paths, A3's blur falls outside both crops; a texture of another size now said, its fallback open |
| SP-5 | Path switches logged on change and every 3000 frames only. | verif. | R | - | S0 | Per-frame line at a mark. | **Fixed** (flicker-render-1130, see below): `[Debug] StereoPathTrace` |
| HO-7 | The spell orb lingers 2 frames after the release and vanishes with no fade; its model loaded inside a frame on the first charge. | P5, P2 | R: `game/SpellOrb.cpp:17`, `:117` | every charged spell | S3 | Preload at the charge's start; keep the idle copy off the hand bone. Small. | Open |
| HO-8 | Place circles: hidden at once when the head is invalid; `Show` before `SetAlpha`, and `EndHolsterNear` leaves alpha 1, so a circle could be composed once at a stale alpha. The same Show-then-SetAlpha order in every `ui::CanvasOverlay` user (stow spot `camera/hands/Held.cpp:112-114`, holster sign `Holster.cpp:290-293`, enemy bars `camera/CameraHook.cpp:2054-2058`). | P1 | R: `camera/hands/HolsterNear.cpp:84-87`, `:94`; `ui/CanvasOverlay.cpp:204-207` shows before the caller's alpha | G: whether the compositor ever composes between the two calls | S3 | Give `CanvasOverlay::Show` the alpha and set it before `ShowOverlay`. Small. | Open |

### Out of scope here (other agents)

These stay listed; nothing was changed in their code.

| ID | What | Where | Status |
|---|---|---|---|
| HO-1 | The hip sheath hidden by two separate decisions. | `camera/CameraHook.cpp`, `camera/hands/KeptOnBodyStep.cpp` | handled on body-3-1129 (body, sheaths) |
| HO-2 | The sheath hide skipped on an IK-invalid frame. | `game/BodyIk.cpp` StepBodySheaths | handled on body-3-1129 |
| HO-3 | A kept copy hung at the hidden x0.001 scale. | `game/KeptOnBody.cpp` | handled on body-3-1129 |
| HO-4 | A dropped kept item stays at the hip up to 90 frames. | `camera/hands/KeptOnBodyStep.cpp:17` | handled on body-3-1129 |
| HO-5/6 | Taking from a place: a frame with the item nowhere (G). | KeptOnBody | handled on body-3-1129 |
| HO-9 | Holstering: weapon in the hand 2-3 frames past the let go; a wrong frame at a hand switch. | free-weapons-spec | weapon physics / free weapons |
| HO-10 | Click edges across a switch of hands. | `vr/GripHold.h`, `vr/HandMode.h` | another session's uncommitted work |
| PC-1 | The weapon's weight lag ends in one frame while the weapon may still be on the hand. | `vr/WeaponWeight.h:314` | weapon physics |
| PB-1 | Head cull bit left on until the next world render (a texture render between). | `game/PlayerBody.cpp` | handled on body-3-1129 |
| PB-2 | The body shown or hidden from a per-frame boolean (no hysteresis). | `camera/CameraHook.cpp` body step | handled on body-3-1129 (Nadi's "Körper flackert") |
| PB-3 | The arms' rest takes over after half a second: a forearm twist jump. | body IK | handled on body-3-1129 |
| PB-4 | Arms shake at a draw; the body gone under a menu with the world running. | body IK | handled on body-3-1129 |
| PB-6/7 | The mirror's head bracket; the mirror's eyes taking turns over budget. | `game/MirrorHead*`, `render/MirrorGlassPass.cpp` | mirror agent |
| - | Legs flickering in a jump; a body jump looking down sideways; the view back to first person. | BodyLean*, BodyUpright*, `camera/hands/ViewAfterLoad.cpp` | handled on body-3-1129 / the view-back work |

### Found beyond the audits

| ID | What | At 3fca204 | Sev | Status |
|---|---|---|---|---|
| NEW-1 | The tablet's overlay stand-in is eaten by the room panel's return prime: when the eyes miss the tablet (TAB-5), the next frame's `TabletOnOverlay` asks the overlay to stand in, but `StepOverlayReturn` sees "no longer held" and primes it - handed, hidden (`camera/hands/ControlsOut.cpp:459-465`, `vr/TabletOverlayGate.h:70-73`; each is a "Hud: back after the tablet" line, log:3395, 3402, 3403, 5863). So a one-frame miss never gets its stand-in, a longer one gets it a frame late, and the frame both eyes have the tablet again the overlay still shows over it (`TakeDrawnBoth` is last frame's, `render/TabletQuad.h:172`). R; D the frames. | S2 | Open: with TAB-5's near-plane cause gone the stand-in is needed only for frames with no eye capture; a same-frame decision needs the overlay fed while hidden. Medium. |
| NEW-2 | The reverse of MM-1: a trigger still held as a touch menu gives way to a button menu (a list closing into the main menu, a message box) counts as a pull on the button menu's first frame, because the button press is reset with `triggerWas` false (`vr/HandMode.cpp:1205-1208`). R; D. | S2 | **Fixed** with MM-1; a trigger held in the world as a menu opens too |
| NEW-3 | The tablet's refusal line is said once a session and cannot tell its two reasons apart ("no viewport, or a corner behind the eye", `render/TabletQuad.cpp:445-450`), so a run cannot say which happened. R. | S0 | **Fixed** with TAB-5: each refusal is said with its reason and frame (12 lines), the near-plane cut as it begins and ends per eye (24 lines) |
| NEW-4 | SteamVR's interleaved reprojection: 54 "Compositor: SteamVR shows every frame twice" lines in the session. A doubled-frame judder, not a state change; performance, not this list. R. | - | Not a state change |

## What flicker-1129 fixed

Each fix: a pure decision with a frame-by-frame test written first (red on the old rule), a log
line at the transition, one commit. Nothing below ran in the game or a harness; nothing was seen in
a headset.

### TAB-5: the tablet cut at the near plane, never refused for it

- **The wrong frames.** Each frame a corner of any of the tablet's pieces (page, paper, rolls,
  glass, dust) was nearer than the eye's near plane, that eye drew no tablet at all. The eyes'
  depth axes are the same when they look in parallel, so both eyes lost it at once; with turned
  (canted) eyes one eye lost it first. From the next frame the overlay was asked to stand in, and
  its first frame was primed hidden (NEW-1), so the player saw: the tablet gone, then a flat
  overlay of the menus' cut, then the in-eye tablet and the overlay together for a frame.
- **Cause (R).** The pieces go into the eyes as pre-transformed vertices (XYZRHW,
  `render/TabletQuad.cpp`), which the device does not clip; `ProjectCorners` refused any corner
  with z/w under the near plane and `DrawIntoWorld` then returned false for the whole eye. At the
  log's near plane of 4 units (OBVR.log "Camera: the near plane is 4.0 units") a 34 cm tablet held
  close and turned has an edge there easily (D).
- **The gate.** `render/NearClip.h` `ClipQuadNear`: a piece in Direct3D's clip space cut against
  z = 0 (Sutherland-Hodgman, one plane): Whole (the four corners as they came, bit for bit, drawn
  as the strip as before), Cut (3 to 5 corners around, drawn as a fan; u, v and q taken at the
  same share as the place, which is exact because clip space is linear in the eye's space), Behind
  (nothing in front: not drawn in this eye, and the eye still counts as having the tablet, so the
  overlay does not stand in for a tablet that is behind the eye). `ProjectThroughD3D` is split into
  `ClipThroughD3D` and `PixelOfClip` with the same arithmetic (controller_projection_test green).
  The laid glass's u, v and q are now worked out before the projection (they never read the
  corners' pixels).
- **Test.** `tests/NearClipTest.cpp` (near_clip_test): one quad per case, and frame by frame the
  tablet's near edge brought from 20 units out to 0.5 over 40 frames, eyes in parallel and turned
  10 degrees outwards (an illustrative angle, not a headset's). Red on the old rule (written as the
  first version of `ClipQuadNear`: any corner near, nothing in this eye): 9 of 15 checks failed -
  frames 32-39 with neither eye drawing it in parallel, frame 31 with the right eye alone without
  it when turned. Green after: 15 of 15.
- **Log lines** (bounded): "Tablet: the left eye's near plane cuts it from the tablet's frame N -
  k piece(s) cut, j wholly nearer, the rest drawn as it stands" and "... no longer cuts it at the
  tablet's frame M (cut for X frame(s))", 24 lines a session; "Tablet: not drawn into the left eye
  at the tablet's frame N (<reason>) - the overlay shows it", the reasons apart (no world
  projection / no viewport / a corner past the near plane would not project / no piece), 12 lines.
- **What is not proven.** The log's one refusal line could not tell "no viewport" from "a corner
  behind the eye". The near plane is derived as the cause (a viewport fails only when
  `GetViewport` fails or the single pass's eye rectangle is empty, neither seen anywhere in the
  log); the new lines tell it in the next run. A refusal for another reason still lets the
  overlay stand in as before (NEW-1).
- **What a headset run shows.** Hold the tablet (the mirror tab helps) close to the face and turn
  it: the page is cut where it passes the face instead of blinking out, no flat overlay appears, the
  log has the "cuts it" pairs and no "not drawn into" line. Not run.
- **Changed for the player** only on those frames: the tablet stays in both eyes, cut by the near
  plane as the world is. The tablet's open, close, gesture and texts are untouched.

### OB-1: the start guide's pages turn in one window

- **The wrong frames.** "Done" on a guide page clicked the window's close tile; the next page's
  window opened on the first later tick with no generic root. Between them: the window's close,
  at least one tick with no guide window in the dome, the main menu on top (OBVR.log of
  2026-11-28: "Hands: menu Main (0x414)" between every "page done" and "page open executed",
  log:703-712, 730-738, 1137-1147, 1167-1177, 1187-1196, 1199-1208), then the new window's open.
  Every turn re-armed the menus' trigger press under a new top menu too (MM-1).
- **Cause (R).** `game/NativeMenuPrototype.cpp` (at 3fca204 :787-791) closed the window for
  every next page, though all pages but the controls card use the same XML
  (`ui::FirstStartWindow`: OBVR_AdjustHands.xml) and Seated and Back already wrote their page
  into the open window (`:753-757`).
- **The gate.** `ui::FirstStartTurnTo(done, next)` (ui/FirstStart.h): InPlace when both pages
  use the same window file, Reopen for another window (running -> the controls card), Close at
  the chain's end or its comfort page. In place, the host sets the page, the T-pose wish and
  calls `FillFirstStart` (which also starts a placing page's circles or ring), exactly the
  Seated/Back path. The which-hand and running choices' saving moved unchanged to
  `game/FirstStartSettings.cpp` to keep Tick and the file inside their limits (Tick's row
  lowered 404 -> 402).
- **Test.** `tests/FirstStartTurnTest.cpp` (first_start_turn_test): each turn of the chain, and
  the host tick by tick from welcome to the comfort page (a closed window's root lingering its
  close's tick, as the host waits for it). Red on the old rule (always close and reopen): 8 of 14
  checks failed, 7 ticks without a guide window in the chain. Green after: 14 of 14, one tick
  without a window, at the controls card, whose window is another file (listed as remaining).
- **Log line.** "Native menus: first start - the next page written into the open window
  <root> (no close, no frame without it)" at each in-place turn, after the page's own "first
  start - <title>" line; at most one per page, about six a guide run.
- **What a headset run shows.** Run VR Guide from Options: between "page done" and the next
  page's title no "Hands: menu Main (0x414)" and no "page open executed" line, except before the
  controls card. Not run.
- **Changed for the player:** the guide's window stays up from welcome to the running page and
  only its words change; the generic menu's close and open fade at each page are gone. Seated,
  Back, the controls card and the comfort page are untouched.

### MM-1 and NEW-2: a trigger held from before a menu never presses in it

- **The wrong frames.** The laser's two presses take turns by the menu on top: a button menu
  (main menu, message box: the click on the pull) and a touch menu (lists: the click on the
  release). The one not stepped was reset to nothing each frame, so a trigger still down from
  before counted as new: pulled on the main menu and held as Options or Load opened, the touch
  press armed on the held trigger and its release clicked into the new menu (the harness's "click
  sent to the none menu ..." lines); held on a list, or in the world mid-swing, as a message box
  came up, the box's button went down on its first frame.
- **Cause (R).** `vr/HandMode.cpp` (at 3fca204 :1190-1209) reset `m_press` and `m_buttonPress`
  to their defaults on every frame they were not stepped and outside menus (`:1019`);
  `vr/HandInput.h:1520-1534` arms the touch press on `triggerDown && hit` in Idle, and
  `StepButtonPress` takes `triggerDown && !triggerWas` as a pull.
- **The gate.** `vr/MenuPress.h` (new; the three-way dispatch moved out of `PointAtMenu`
  unchanged otherwise): `StepMenuPresses` keeps which press stepped last frame and the trigger's
  level; when another press (or none) takes over with the trigger already down the frame before,
  that trigger reads up to the new press until it has come up (`CarriedTrigger`). A pull made on
  the menu's first frame, up the frame before, is a pull as always. Outside menus the pointing
  hand's trigger (`TriggerEdge`, the same hysteresis the menus' click uses) is fed as "no press",
  so a trigger held in the world presses nothing in the menu that opens. `PointAtMenu` shrank
  224 -> 219 lines, the file 1317 -> 1311 (table lowered); `vr/HandMode.h` keeps its size (the two
  press members are one `MenuPresses`, and it reaches `vr/HandInput.h` through `vr/MenuPress.h`).
- **Test.** `tests/MenuPressCarryTest.cpp` (menu_press_carry_test), frame by frame through
  `StepMenuPresses`: main menu -> Options with the trigger held then let go; a list -> a message
  box with the trigger held, let go, pulled again; world -> message box held; plain clicks on both
  kinds; the held-back flag for the log. Red on the old dispatch (written first, resets to
  nothing): 5 of 12 checks failed - the release clicked into Options (frame 10), the box's button
  down from frame 4, the box pressed from the world from frame 3. Green after: 12 of 12. Not
  covered by it: the world frames' wiring in `PointAtMenu` (the trigger read from `TriggerEdge`
  there) - read, not run.
- **Log line** (camera/hands/DragLog.cpp, 12 lines a session): "Hands: the trigger still down
  from before the <menu> menu - no press in it until it comes up" and "Hands: the trigger held
  over came up after N frame(s) - the <menu> menu takes presses again".
- **What a run shows.** main-menu-click.txt / load-menu-click: after the main menu's pull, the
  held-back pair of lines and no "click sent to the none menu" line. Not run.
- **Changed for the player:** a click needs a pull made on the menu that takes it. Holding the
  trigger through a menu change, then letting go, does nothing.

### KEY-1: SteamVR's keyboard stays closed after SteamVR closed it

- **The wrong frames.** Over the text edit menu (the one menu that opens the keyboard by
  itself), Done or the keyboard's own close closed it, and the next frame - the menu still on
  top, Done's Enter still in the tap queue - opened it again: a keyboard flashing back for a frame
  or two before the menu closed, or one that could not be put away while the menu was up.
- **Cause (R).** `vr/VrKeyboard.h` (at 3fca204 :229-240): after the runtime's close the session
  was simply closed, and the next frame `TextMenuTakesKeyboard(top)` opened it again.
- **The gate.** `StepKeyboardSession` remembers the menu SteamVR closed it over (`shutFor`): that
  menu does not open it by itself while it stays on top; a new click in it, or another menu, does.
  Closing by OBVR (its menu gone, switched off) is unchanged.
- **Test.** vr_keyboard_test, new "Closed by SteamVR over the text edit menu", frame by frame:
  Done, five frames with the menu still up, a new click, the menu gone and back, another menu in
  between. Red on the old step: 3 of its 7 checks failed (opened again on the first frame after
  Done); green after: 52 of 52 in the test.
- **Log line.** "Keyboard: SteamVR closed it over the <menu> menu - not opened again by itself
  there, only by a click in it or another menu" on the frame it closed, 12 lines a session
  (camera/KeyboardShutLog.cpp; CameraHook.cpp kept its size: one comment folded to one line, the
  include of vr/VrKeyboard.h now through the new header).
- **What a run shows.** The text edit menu with Done: that line and no "Keyboard: SteamVR's
  keyboard opened" line until a click. Not run; no scenario reaches the text edit menu today.

### TAB-4 and CON-3: the player's controls read the same top menu as the world

- **The wrong frames (derived; not seen in the 2026-11-28 log).** The world's update sites
  answer by the last menu seen on top (`StablePauseMenuId`, made 2026-09-04 because the top
  "can briefly return none while the F1-F4 stack remains open"); the player's controls site
  asked the raw top. On a frame that read none, the controls stood the player still under a
  reached container or the tablet while the world ran, cleared the tablet's run so a fade
  starting next frame paused the world, and through a reached container's close fade the player
  stood while the world ran on (about 22 frames at 90 Hz, inventory spec 26.3).
- **Cause (R).** `game/MenuPause.cpp:135` (at 3fca204): `TopVisibleMenuId()` raw, against
  `:86-88` the remembered top.
- **The gate.** `game::ControlsSiteTop` (game/MenuPausePolicy.h): the controls site takes and
  keeps the same remembered top as the world's sites; one top for every site in a frame.
  `TabletRunsWorld` is then asked with the same inputs by both, and its step is idempotent for
  equal inputs (R: `vr/TabletClose.h:64-68`).
- **Test.** menu_pause_policy_test, new "The world's sites and the player's controls, frame by
  frame": a reached container with a transient none and its close fade. Red on the raw top: 1 of
  123 checks failed, 4 frames with the world running and the player standing (frames 2, 4, 5, 6).
  Green after: 123 of 123.
- **Log line.** "Menu pause: the top menu read none for N frame(s) under <menu> - the player's
  controls kept it, as the world's sites do" as each such stretch ends, 8 lines a session.
- **What a run shows.** reach-walk.txt (red on main since 2026-11-11 for the chest's placement)
  or a tablet close while walking: that line, and no "controls are gated again as vanilla under
  menu none" line. Not run.
- **Changed for the player:** the left stick keeps walking through a reached container's close
  fade, as it already does through the tablet's.

## What remains, for the next round

Cost as above; the model and effort are the cheapest that would do each reliably.

| ID | What to do | Cost | Model, effort | Why that model |
|---|---|---|---|---|
| HUD-3 | Fade the HUD layer, hand HUD, crosshair and enemy bars with the view's fade instead of hiding them at 0.5 (an alpha a frame from `viewFade`; HudLayer and the crosshair need an overlay alpha). | medium | Sonnet 5.5, medium | Ordinary code across four overlay classes; CameraHook.cpp is at its size limit, so the thin call needs care. |
| NEW-1 | Let the overlay stand in the same frame the eyes miss the tablet (feed it while hidden, decide at submit from this frame's eyes), not primed a frame late. | medium | Opus 5.5, high | Frame order between the hand step, the eyes' captures and the overlay submit; easy to trade one wrong frame for another. |
| OB-7 | VR Options and VR Guide in the Options menu before its first drawn frame, or the menu held hidden until they stand. | medium | Opus 5.5, high | MenuQue's insert timing is an engine/mod unknown; first a per-frame layer dump of the menu's first five frames. |
| NM-1 | Settings -> controls card / places: keep menu mode and the HUD hold across the hand-over (or refill one window). | medium | Sonnet 5.5, high | The native window chain; the OB-1 fix is the pattern. |
| TAB-1, TAB-2, TAB-14 | Hold the tablet's last place and page through a short gap; reset the unroll clock only on a real close. | small | Sonnet 5.5, medium | Pure gates in vr/; none of the gaps was seen in the log, so add the per-frame trace (TAB-15) first. |
| TAB-9 | Hold the gesture's share through a few untracked frames. | small | Sonnet 5.5, medium | Pure step in vr/TabletScroll.h, a frame count to read from Held's. |
| TAB-3 | Step the tablet's close once a frame. | small | Haiku 5.5, medium | Mechanical: one call site hands its result to the other. |
| HUD-1 | Clear the HUD layer with the blit the eyes use. | small | Sonnet 5.5, high | DXVK's deferred ColorFill; only a compositor capture proves it. |
| HO-8 | `CanvasOverlay::Show` takes the alpha and sets it before ShowOverlay. | small | Haiku 5.5, medium | Five call sites, mechanical; the compositor race itself cannot be shown. |
| MM-2 | Glide the main menu's quad (StepViewAnchor) - Nadi's decision first, the main menu is signed off. | small-medium | Sonnet 5.5, medium | Pure step exists for the HUD rows. |
| DEATH-1 | Read the tester's log of a death that never reloads; one delivery decision per frame for both eyes. | large | Opus 5.5, xhigh | Cause unknown; engine state across death and load. |
| OB-4 | The dome: the HoldScene crash's cause, then the hold on again. | large | Opus 5.5, xhigh | Engine crash, unknown cause. |
| DR-1 | One dynamic-resolution scale a frame for port, eyes and crop on every path. | medium | Opus 5.5, high | Render paths; off by default, so low urgency. |
| The rest (S3/S0) | As in the table. | small each | Haiku or Sonnet 5.5, medium | Doc drift and small gates. |

Nothing in this file was seen in a headset or a harness run; the "Seen" marks are log lines of
Nadi's Windows session of 2026-11-28.

## What flicker-render-1130 fixed

The second round (2026-11-30) on the render paths: dynamic resolution, the single pass against the
dual pass, the dismemberment's redo, and one crash-log finding outside the list. Code read at
db418f6 (test3-1128-win: the code of the DLL in Nadi's game, bafb602 plus docs); file:line below
are db418f6's. Each fix: a pure decision with a frame-by-frame test that runs the old rule beside
the new one (the old rule red), a bounded log line at the transition, one commit. Unit tests: 356
of 356 plain and under ASan/UBSan. Harness runs on Linux without SteamVR (the stand-in) and
`--parallel`, with OBNG.dll as installed at 11:20 (SHA-256 00216d9f..., OcclusionCullBeforeBlend,
DeferredSleep and WanderSearch at 2). Nothing below was seen in a headset.

### DR-1 / SP-1: one scale decision a frame for port, eyes, crops and the eye rectangle

- **The wrong frames.** With `[Render] DynamicResolution=1` and the scale under one: (1) every
  world render that is not a single-pass frame - the dual pass (OBNG refusing the eyes, its plan
  not 2), a plain render under a menu (the console counts: the harness's first console line after a
  mark gave one, scene call 841 of 20261130-120527-slot3) - drew the world into the half's
  top-left corner at the scale while the eye copies read the whole half: the world shrunk into
  the eye's top left, old pixels around it. (2) Every single-pass frame's crops were cut from
  their own corner to extents taken from half the half's width: each eye showed the left part of
  its view stretched sideways, the eye's crop (cut at the seam side, EyeMirror::Create) not moved
  into the drawn part. (3) The controllers and the tablet were drawn into the whole half while
  the world filled a corner of it, so after the stretch they stood too big and off.
- **Cause (R).** `render/DynamicResolution.cpp:103-111` gave the scaled port whenever the scale
  was under one, `:113-119` cut the crop only on `IsSinglePassFrame()`; the crop's layout came
  from `m_frameWidth`, already the half (`render/EyeMirror.cpp:144`, `:547`), which
  `LayoutFor` halved again (`render/DynamicResolutionLogic.h:194`), and `CroppedTo` (`:217`) cut
  from the crop's own corner; `camera/CameraHook.cpp:7841` gave the eye rectangle the whole half.
  The scale also learned from every frame's GPU time, the dual frames' too.
- **The gate.** `FrameLayoutFor` (render/DynamicResolutionLogic.h): the scale on a single-pass
  frame, the whole half on any other world render, one call a frame. The port takes it and notes
  the layout drawn; the eyes for OBNG, the crops (`ScaledCrop`: each edge of the eye's crop moved
  into the drawn part by the drawn extents' share of the half) and the eye rectangle
  (`DynamicResolutionEyeRect`) read that note. `UpdateFromFrame` feeds the controller only the
  GPU time of a frame drawn at the scale. With the setting off (the default) every reader gets
  what it got before.
- **Test.** dynamic_resolution_logic_test, "DR-1 frame by frame": 16 frames of single pass, dual
  pass and plain renders, the scale moving 1 -> 0.5 and the path switching under it, checks per
  frame and eye that the crop lies inside what was drawn, shows the same view, and the eye
  rectangle lies on it. Old rule: 66 of 112 checks failed, frames 2-14 wrong; new: 0. "A dual
  frame's GPU time does not move the scale": the old feeding carried the scale 0.97 -> 0.50 over
  20 dual frames, the new holds it. obng_stereo_test: the eye rectangle at a scale.
- **Log line.** "Dynamic resolution: the world drawn whole into the eye's half from scene call N
  (not a single-pass frame ...)" and "... drawn at S from scene call N (a single-pass frame: WxH of
  the WxH half ...)", 12 lines a session.
- **Harness** (tools/hand-scripts/dynres-path-switch.txt, the stand-in's GPU time 8 ms through
  `--env OBVR_MOCK_GPU_MS`, a 4.2 ms budget): PASS 20261130-121245-slot4 - the scale 1 -> 0.5 in
  16 moves of a 32nd, 2018x1688 of the 4036x3376 half on the single pass, the dual pass drawn
  whole from scene call 2488 ("not a single-pass frame"), the single pass at 0.5 again from 3668.
  No film: the agent stopped before filming, and the setting is off by default (review of
  2026-12-02).
- **Changed for the player:** nothing with the setting off. With it on, the dual pass and the
  menus' plain renders show the world whole and sharp, the single pass shows the whole view
  softer, the controllers and the tablet sit on it.
- **Decision for Nadi.** The dual pass gets no scale (the spec's "the dual pass gets nothing"), so
  where the path switches with the scale under one the sharpness changes in one frame, and a path
  flapping frame by frame would flicker in sharpness. Nadi's session of 2026-11-29 refused the eyes
  0 times in 57 000 frames, and the setting is off. Drawing the dual pass at the scale too would
  keep the sharpness: medium (the dual pass's two renders into the scaled part, both crops cut, the
  controller fed by dual frames), Opus 5.5 high.

### DR-2: the scale steps down a 32nd a frame while the frames are on time

- **The wrong frames.** Over the budget the scale fell by up to an eighth in one frame (2568 ->
  2247 pixels across an eye): a step in sharpness whenever the GPU ran over, even while every frame
  still made the period.
- **Cause (R).** `render/DynamicResolutionLogic.h:43` and `:140`: the floor an eighth below.
- **The gate.** `MostDownPerFrame`: one step of a 32nd a frame while the GPU's median makes the
  headset's period, up to an eighth once it does not (frames already missed: fewer pixels fast).
- **Test.** dynamic_resolution_logic_test, "DR-2 frame by frame", 20 frames (on time over the
  budget, late, on time): old rule 6 of 20 frames stepped further than a 32nd (frames 0-5, 0.0625
  each); new 0. The harness run above moved in 16 steps of a 32nd.
- **Not seen:** whether a 32nd a frame is below what the eye catches in the headset.

### SP-2 and SP-5: what can differ at a path switch, and a trace that shows it

- **A6 is no difference between the paths (R, D).** The dual pass's second render culls from the
  first eye's position (`render/CullingHook.cpp:57`, the camera position of the first pass's cull
  `Reused`; "both eyes now cull from the first eye's position", Nadi's OBVR.log of 2026-11-29,
  log:91), and the single pass culls once, from eye 0: eye 1's visible set is eye 0's on both
  paths, so nothing appears or vanishes at a switch for this reason. What both share - an object
  wholly inside the strip one IPD wide past eye 0's right frustum plane is missing from eye 1, at
  0.7 m about the right eye's outer 3 % - is no state change.
- **A3's blur falls outside both crops (D).** Each eye's crop leaves out 6.7 % of its half next
  to the seam (the Dream Air; 14 % the Beyond), where a blur across the seam would smear. Not run:
  HDR and the blur shader are off on both test machines.
- **A3's texture of another size is now said.** The port is read back after each world render OBVR
  set it for (`EnginePortAfter`): as written, put back whole after image space, or the engine's own
  (`0x0040CBEF`) - the last on a single-pass frame logged, 12 lines ("... that eye is a frame old or
  empty"). Never seen in any run; falling back to the dual pass then is open.
- **SP-5 (R: `render/SceneRenderHook.cpp:286`, a line on change and every 3000 frames).**
  `[Debug] StereoPathTrace=N`: a "Stereo path at the mark" line for each of N world renders from
  each mark - the path, OBNG's plan and answer, how the world was drawn into the eye's half, what
  the render left of the port. obng_stereo_test (the count from a mark, the port's verdicts). In
  20261130-121245-slot4: 144 single-pass renders from "single", 209 single then 31 dual from
  "dual_on", 103 dual then 137 single from "back_on", the port "put back whole after image space"
  on every one.

### DIS-1: a remembered cut is made again the first frame its part's joint is in the Havok world

- **The wrong frames.** A cut corpse whose 3D the engine builds again shows its head (or limb)
  until the 3D has stood a second, then loses it in one frame. **Seen in play** (R): Nadi's log of
  2026-11-29 has two redos in play, FF00C1EE and FF00C1FB at log:17011 and :17019, 2274 lines after
  the last load's end (log:14737); the other 35 redos of the three logs ran during a loading screen.
- **Cause (R).** `game/DismemberLogic.h:499`, `:815`, `:854`: the redo waited `kRedoAfterSeconds`
  whatever, a stand-in for the ragdoll's build.
- **The gate.** `RedoDue(seconds, partReady)`: at once when the part's ragdoll holds a joint the cut
  releases in the Havok world (`PartJointsInWorld`, game/CutJoints.h), the second the latest wait.
- **Test.** dismember_test "DIS-1 frame by frame" (72 Hz, 15 fps, uneven frames with a 1.5 s
  hitch): the old rule left the part on 71, 68, 13 and 44 frames after its joint was there, the
  new 0 in each.
- **Log line.** The redo's line gains "(its 3D stood N frame(s), S s: the part's joint in the
  Havok world | ... the second's wait)", 16 lines as before.
- **Harness** (the committed DLL, SHA-256 2e87fa1a...). dismember-rebuild-in-view.txt (new; the
  corpse given new 3D in view with xOBSE's `{actor}.update3d`): PASS 20261130-122903-slot1, made
  again on its 3D's first frame (0.01 s; also -121701-slot2). dismember-save-load PASS
  20261130-122623-slot2, on the first frame during the load (0.20 s, the load's long frame), the
  caps' facing 0.90 (the second's redos: 0.90-0.98 in Nadi's log); dismember-load-same-cell PASS
  20261130-122643-slot4. After an Update3D the caps read their facing 0.18-0.28 whether the cut
  comes on the first frame or after the second (a test build that waited for the bone to stand
  where its parent puts it: 0.00 units but 0.497 of a matrix element turned off it on all 72
  frames, the redo at the second, 0.27 - run -122307-slot4): the rebuilt ragdoll's pose, not the
  moment. Films (review of 2026-12-02, `--record 3`, the mark "rebuilt"): before (bafb602)
  20261202-125442-slot1, after 20261202-125442-slot2, both PASS by their expects (after: "its 3D
  stood 1 frame(s), 0.01 s: the part's joint in the Havok world"). The corpse lies about 6 m off
  and is a few pixels high in the film, so the strips do not show whether the head is on; the
  redo's line is the evidence, not the picture. A film that settles it needs the corpse placed
  nearer (`placeatme ... 60`) - not run.
- **Not seen:** the in-play redos of Nadi's log in a headset; a cell coming in at the grid's edge.

### DIS-2: open, never seen

None of the three logs of 2026-11-28/29 has a "drawn since the cut redirected" line: the rescan
never met a shape drawn after a cut. Catching one in its first frame needs a per-frame walk of each
standing cut's tree (the rescan's walk without its skin reads, not timed) or a hook on the engine's
equip (address unknown). S3; first step, time the walk.

### Outside the flicker list: X-1, the render sampler's probe

- **What the crash log showed (R).** `Crash Logs/CrashLogger.2026-11-29-20-30-15.log` (Nadi's
  Windows run): EXCEPTION_ACCESS_VIOLATION in KERNEL32 IsBadReadPtr+0x2E from OBVR+0x1C4C20 <-
  OBVR+0xE1333 (render::IsOutsideReturn through watchdog::CollectCodeWords, on the sampler's
  thread), edi 0x13FE55AB; its module list holds nothing between 0x10047000 and 0x18000000. The game
  ran on: IsBadReadPtr's own handler caught it, CobbCrashLogger's vectored handler saw it first.
- **Cause (R, D).** `render/RenderSampler.cpp:139` asked IsBadReadPtr of the seven bytes before a
  stack word in a module whose code ranges the sampler had learned earlier (kept until the next
  dump), then read them straight (`:142`); a module gone since faulted the probe (D: nothing was
  at 0x13FE0000 when the log was written). A module gone between the check and the read would have
  faulted the read itself, with no handler. The module's headers were read straight too (`:110`).
- **The fix.** The seven bytes and the headers are copied once by the system's read of this process
  (ReadOwnMemory; `ReturnInRanges` in core/StackScan.h), which fails and raises nothing - on Wine
  an in-process copy under the Unix side's own guard, no PE exception (DeepWiki wine-mirror/wine,
  not read in the file itself). `game/GrassSettings.cpp:24`, `:28`, `:52` (once a session; on
  1.2.0.416 never a fault) take the same read; OBVR imports no IsBadReadPtr.
- **Test.** stack_scan_test: the old check-then-read (`STACK_SCAN_OLD_RULE=1`) fails 2 of 10
  checks (the fault raised before the probe, the fault between check and read); the copy 10 of 10.
- **Instrument.** "Sampler: its own time - N samples, X us a sample on the mean (the render thread
  held Y us of it), Z us the longest; P memory probes a sample", at each dump (commit 3ad3970, the
  before).
- **Measured.** Nothing yet (the agent stopped before the run; review of 2026-12-02).
  tools/hand-scripts/sampler-probe-cost.txt is written for it: one `--exclusive` run with a DLL of
  3ad3970 (the instrument, the old probe) and one with 162f37c (the copy). Derived, not measured:
  the probe runs on the sampler's thread after the render thread is resumed (TakeSample), so the
  render thread's held time cannot grow from it; the sampler's own time per sample can (one
  ReadProcessMemory, a system call, a probed word, against IsBadReadPtr's guarded read and a
  straight read).

### Review of 2026-12-02 (the code in test5-1201-win)

Read: every change from db418f6 to 162f37c (in test5) and the WIP 74fd6e1 (this file only).

- **Status.** DR-1 done (R, D; harness by log only). DR-2 done. SP-2 closed as no switch
  difference (A6 R/D, A3 D, not run). SP-5 done. DIS-1 done (R; harness PASS, in-play redos of
  Nadi's log not seen). DIS-2 not started (open, never seen). X-1 done in code and unit test; its
  timing not measured.
- **Behaviour in Nadi's game (setting off).** Dynamic resolution: `Layout{}` is `full`, the scale
  1 with the setting off, so the port, the crops and the eye rectangle are what they were (R). The
  path trace costs a mark check a world render with `StereoPathTrace=0` (R). DIS-1 changes play: a
  remembered cut is redone on the first frame its joint is in the Havok world instead of after a
  second; `PartReadyToCut` takes the Havok lock and walks the part's tree once a frame per waiting
  cut, for at most a second (R). X-1: the sampler and the grass check read through
  ReadProcessMemory; OBVR imports no IsBadReadPtr (R). No bug found.
- **Fixed in the review.** The stand-in's comments and its test named a runner option `--gpu-ms`
  that does not exist; the GPU time is set with `--env OBVR_MOCK_GPU_MS=<ms>` only.
- **Found on the way, not this branch's.** finger_skin_test's "under a millisecond a reading" is
  a wall-clock check: 15 of 60 runs failed while harness games ran beside it, 0 when the machine
  was quiet. The harness runner copies saves with `cp -p` (tools/hand-script-run.py copy_files):
  a save copied from the read-only Games drive keeps its read-only mode in the slot, and the next
  run's copy into that slot fails ("Permission denied", 20261202-125416-slot1/-slot2; the slots'
  OBVRHarness.obse made writable by hand to go on).
- **Suite.** 356 of 356, plain and under ASan/UBSan (the review's build).

