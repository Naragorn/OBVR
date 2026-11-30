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
| DIS-1 | After a load a cut corpse shows whole for 1 s, then the part pops off. | P1, P6 | R: `game/DismemberLogic.h:499` kRedoAfterSeconds 1.0 | **Not seen at loads**: all 15 redos of the session are logged during the loading screen, before "Load: the load is done" (log:1545-1567 < log:1606; log:7509-7537 < the second load's end at log:7616). A cell entered without a load screen is not in the log. | S3 | Hide the part's shapes until the redo. Medium. | Open |
| DIS-2 | Gear put on a cut corpse waits up to 0.5 s for its re-point. | P4, P6 | R: `game/DismemberLogic.h:473` | rare | S3 | Catch the shape the frame it appears. Medium. | Open |
| DR-1 / SP-1 | With dynamic resolution under 1, a dual-pass or menu frame shows the world shrunk into a corner. | P4, eyes | R: `render/DynamicResolution.cpp:103-111` port without `IsSinglePassFrame`, crop `:113-119` with it | `DynamicResolution` defaults to 0 | S3 (S1 if on) | One scale decision a frame read by port, eyes and crop. Medium. | Open |
| DR-2 | The scale steps by up to an eighth in a frame. | P5 | R | only when on | S3 | Smaller steps down. Small. | Open |
| SP-2 | Path switch differences A6 (near objects culled on the single pass only), A3 (blur across the seam; a texture of another size). | P4 | R (spec) | at menus | S3 | See single-pass-stereo-spec A3/A6. | Open |
| SP-5 | Path switches logged on change and every 3000 frames only. | verif. | R | - | S0 | Per-frame line at a mark. | Open |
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

### Found in the second scan (2026-11-30)

Branch flicker-scan-1130, the code at db418f6 (test3-1128-win, the DLL in Nadi's game: 138cd776):
the merges after the audit's base (3fca204..db418f6), the two features of 2026-11-29 no spec
audit read (the name under a held thing, a held book read by A), and the areas outside the
sixteen audited specs. Marks and severities as above. Logs, all copies of Nadi's Windows runs:
"s29:N" is a line of the session of 2026-11-29 21:39 (the game folder's OBVR.log, 17236 lines,
DLL dafed7ec); "c29:N" of 2026-11-29-crash/OBVR.log; "log:N" and "prev:N" as above.

| ID | What the player would see (element, frames, transition) | P | Cause (R/D/G) | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| SCAN-1 | The name under a held thing (held-name-1129) when the thing was made in the memory of one taken before - an item dropped from the inventory after a held one was taken or eaten - or is a persistent one held again after a load: for the whole hold the row is placed as the pointing row (at the pick's hit, the kept radius lost) instead of under it, and at the let-go the name fades out and back in (the grace skipped); "Held name: the thing given its name ... is gone" said every frame, spending the hold's 60 lines. | P3, P4 | R: `game/HeldNameHook.cpp:114` (at db418f6) took the held thing's fingerprint only when its address differed from the kept print's; `RefStillThere` then fails on the form id or the world (`game/NearbyItems.cpp:542-552`), so `HeldNameGiven` hands out 0 (`:157-173`) and `lastHeldThere` reads false (`:120`). R: a taken reference's memory is handed to the next one (the crashes of 2026-10-10 and 2026-11-29, `game/RefFingerprint.h:10-19`). D: the row's frames. | Not seen: s29 took 7 held things (s29:12926, 13012, 13228, 13248, 13910, 16166, 16240), none of their addresses held again in the session. G: how often the allocator hands the next reference the freed block. | S3 | Take the print at each hold's start and keep it through the hold, so a thing deleted mid-hold is still caught (`game::HeldPrintTakenNow`). Small. | **Fixed** (flicker-scan-1130, see below) |
| SCAN-2 | Rows HO-1 to HO-6, PB-1, PB-3, PB-4 and CON-6 are marked "handled on body-3-1129" in the out-of-scope table, but that branch's one commit (8fb14c7, merged in 07d9845) changed the controller's loss, the legs in a jump and the lean's carry; `git diff 3fca204 db418f6` is empty for game/BodySheaths.*, game/KeptOnBody*, game/SheathHideLogic.h, camera/hands/KeptOnBodyStep.cpp, game/HeadCull*, game/ArmRests.cpp, game/BodyView*, game/FirstPersonHide.cpp. PB-2 lost its seen cause (the arms collapsing at a controller's loss), not its per-frame boolean. So those rows are open and were in no agent's brief of this round. | - | R (git) | - | S0 | Re-checked in this scan where it reached them (rows below); the rest open for the next round. | Open |
| SCAN-3 | KEY-1's memory forgotten at a frame whose raw top menu reads none while the text edit menu stays up: SteamVR's keyboard, closed by Done, opens again by itself (the flash-back KEY-1 removed); an open keyboard closes and opens again with its typed text and queued keys gone. | P4, P7 | R: the keyboard site reads the raw top (`camera/CameraHook.cpp:1736`, `game::TopVisibleMenu`, the same getter as `TopVisibleMenuId`, `game/MenuPause.cpp:456`); `vr/VrKeyboard.h:248` forgets `shutFor` when the top differs, `:233` closes when it differs. R: the getter (0x0057CF60, rea-all) answers the last entry of the menu stack at InterfaceManager+0xE0, none only when the stack is empty - known between the F1-F4 pages (the comment on `StablePauseMenuId`, TAB-4) and in a closing menu's fade (s29:5442 "read none for 22 frame(s) under Book"). D: with the text edit menu on the stack for its whole life, the trigger needs a pop and push in between; G: none known. | 0 keyboard lines in the logs | S3 | The keyboard site on the remembered top, as the controls site since fc9b437 (`game::ControlsSiteTop`). Small. The keyboard is the menus agent's area this round. | Open |
| SCAN-4 | The shield one frame too high at a draw at the hip (3.2 % of the picture flashed) and its edge wobbling for 12 frames after the head turned 30 degrees down (up to 1.7 %): Nadi's open point (free-weapons-spec 5.16, measured in harness films of 2026-11-24/25, before the shield was held to the hand on 2026-11-28). The "Arm draw trace" lines asked to read cannot answer it: all 16 in the four logs (log:1984, 2058, 2117, 2135; prev:1748, 1999, 2077, 2082; c29:2133, 2220, 2253, 2731; s29:4404, 4480, 4542, 4598) read "a shield worn 0" - every session starts "Hands: no shield worn", none has a "Shield hold:" line. | P5 | See "The shield at the draw" below. | - | S0 | - | Answered below: held still through hip draws and sheathes in the harness; SCAN-32 remains |
| SCAN-5 | A weapon equipped from a place by a reach (the hip or a shoulder): for one frame the game's sheath hangs at the other hip and the hips' copies are a frame behind - the drawn sword shown twice (its copy still at its place, its scabbard at the other hip), or the one put back shown nowhere. | P2, P3 | R: the hands' step reads the slot at Present (`camera/CameraHook.cpp:4801`, `camera/hands/WeaponFrame.cpp:122-126`) before the reach equips (`:4964`, `camera/hands/Holster.cpp:78-84`); the next frame's render takes that read for the copies (`:7305`) and the sheath's side (`:7351-7359`), while the engine already hangs the new model (the trace's "a child changed" on that very frame). | **Seen:** s29:4383-4402 (f4680, the Silver Longsword at the left hip and its copy at the right), s29:4628-4637 (f5024, the mace twice, the longsword nowhere), log:6758-6766 (f21251); "equipping the one kept there" 4 times in s29, 9 in log, 1 in c29 | S2 | The slot taken again as the render begins (`hands::RefreshEquippedForBody`, `camera/hands/EquippedForBody.h`), for both the copies and the sheath. Small. | **Fixed** (flicker-scan-1130, see below) |
| SCAN-6 | The reach ring blinks on and off frame by frame while a hand trembles at its reach (ReachMarkerMetres: 1.0 m in Nadi's INI); the action icon jumps between the ring's middle and its hover place with it, and the outline or glow toggles too. | no hysteresis | R: `vr/LaserGeometry.h:136-139` `WithinReach`, asked fresh each frame by `camera/hands/ReachRing.cpp:45-53`. | **Seen:** prev of s29 (OBVR.log.prev of 2026-11-29): 23 of its 40 ring lines at 68-76 units from the hand, the same thing on and off on consecutive lines (5607/5608, 5620-5622); s29:10068-10071 four flips on one thing; log: 5 of 29 | S1 | A thing the ring is on keeps it 10 cm past the reach (`vr::RingReachUnits`); it still comes at the reach itself. Small. The 10 cm cover every logged flip; Nadi may want another. | **Fixed** (flicker-scan-1130, see below) |
| SCAN-7 | The spell crosshair on the casting hand blinks on and off while the hand rests at the raise's line (45 cm under the eyes, 15 cm ahead) with a target spell ready. | no hysteresis | R: `vr/SpellAim.h:57` `CastingHandRaised`, asked fresh each frame (`camera/CameraHook.cpp:10942`). | **Seen:** s29:4624-4625; log:2120-2144 (the crosshair overlay in and out with each Spell line) | S2 | A raised hand stays raised until 5 cm past either line (`vr::kSpellRaiseLetGoMetres`); it is raised at the lines themselves as before. Small. | **Fixed** (flicker-scan-1130, see below) |
| SCAN-8 | The action icon (the crosshair quad, CrosshairPlace=target, the default) follows the raw pick while the name row and the ring follow the settled one: pointing from one thing to the next, the icon is gone for the 0.08 s settle and a frame, then comes back over the OLD thing with the new thing's picture and slides over; where the pick wavers between two things or drops for a frame at an edge, it flashes for single frames under a steady name. The same gate hides the arrow's and the spell's crosshair and the icon in the ring. | P3, P4, P1 | R: `g_crosshairHasTarget` from this frame's raw pick (`camera/CameraHook.cpp:9431`) against the row's anchor of the frame before (`:8899-8904`), `!g_crosshairSettling` in the submit (`:8996-8998`); the row and the ring step through the settle (`:9055-9057`, `camera/hands/ReachRing.cpp:37`, `game/PickHold.h:152-185`). D: the new picture over the old thing (the quad holds the live HUD centre). | **Seen:** prev (2026-11-28-2307/OBVR.log.prev):1669-1713, 12 on/off changes of obvr.crosshair, each "on" a line after the row's "frame 2"; s29:3461-3466 six alternating overlay sets with the Info element in all six (the overlay line's 60 a session spent early) | S1 | One step fed with the row's settled thing; during a settle the quad stays over the old thing with its old picture (CrosshairLayer: erase the HUD centre every frame, copy it only when not holding), glides with the row; the anchor decided before the crosshair; the arrow and spell crosshairs out of the tooltip's gate. Medium (CameraHook.cpp at its size limit, CrosshairLayer); Sonnet 5.5 high. **Decision for Nadi:** stay and glide (recommended: as the row and the ring) or hide and come up at the new thing. | Decision |
| SCAN-9 | First-person parts hidden a frame late: the first frame after any switch to first person the engine makes (a chair's get-up, the end of a mount, dismount or fall, a conversation begun in third person, the view key, a mod) shows the first-person model with nothing hidden - the sheathed weapon and scabbard beside the right hand, the cuirass's torso shapes before the eyes; an armour put on with the world running (the tablet) draws its first-person shapes once; closing a menu that takes the hands (Esc and kin) shows a frame of the body's arms with no hands, weapon or shield. | P1, P2, P4 | R: the list is applied at Present only (`camera/hands/HandsInMenus.cpp:66`, from UpdateHandMode `camera/CameraHook.cpp:4747`); the render's own call only hides, and only with the hands away (`:7260-7266`); log:10205-10223 (f20942): first person in the camera pass, the body shown at the render, the four nodes hidden at Present after it. | **Seen:** log:10216-10219 and 10586-10602 (2 of the session's 7 engine switches to first person with a world render; the hide lines' 60 spent by log:12614); 15 inventory clicks in s29 (s29:3985-3991) | S2 | The hide list decided once per world render at the start of BeforeFirstScenePass from this frame's view, hands and sheathe (a pure `FirstPersonHideFor` over `ComposeHandsHideList`), applied in both directions; Present no longer walks it (two lists in a frame toggle nodes, the comment at `:7261-7263`). OBVR's own switches are clean (they toggle inside Present before the list). Small-medium; Sonnet 5.5 high (frame order). | Open |
| SCAN-10 | A conversation begun in third person (after a knockdown, or a player playing in third person) is drawn from the chase camera's place for its whole length: about 64 units (0.9 m) above the eyes and 35-60 to the side; at its close the body is lifted 68 units to stand under that camera. | P2, P4 | R: the base held for the conversation is the history's pass from two passes before (`camera/CameraHook.cpp:10358-10361`), which keeps the chase camera's passes and is not cleared at a view switch (`:9805-9848`); log:15275 "the camera's base held at 187.4 272.3 184.8 ... (this pass's 158.6 293.0 121.1)", log:15601 "let down -68.0 units". | **Seen:** 3 of 3 conversations begun in third person in log (15275, 16450, 17658); none in s29 | S2 (S1 for a third-person player: every conversation) | The base from the newest pass in this pass's view, else this pass's own (a pure `DialogBaseFor`), or the history cleared at a view switch. Small; Sonnet 5.5 medium. | **Fixed** (flicker-scan-1130, see below) |
| SCAN-11 | A knockdown that ends in a conversation: as the Dialog menu closes, one frame from the chase camera with the third-person body before pov-2's switch back to first person. | P4 | R: the switch runs at Present (`camera/hands/ViewAfterLoad.cpp:85` from `camera/CameraHook.cpp:4739`), after that frame's render. D from log:15605-15615 (the build before pov-2, the same engine order): "switched to third person" in the camera pass, then "world renders this frame=1", "eyes submitted". | log: 3 closes (15605, 16763, 17970) | S2 | Write first person into the open Dialog menu's saved view (+0x7C, read by its destructor 0x0059E580) while the knockdown step is UpUnderMenu, and clear the dialogue shim's flip. Medium; Opus 5.5 high (G: other readers of +0x7C). | Open |
| SCAN-12 | An item dropped "into" the hand (an inventory grab, the potion belt) appears about 6 units beside the hand, free in the world for 3-4 frames (it falls a little and keeps its turn; the reach ring shows on it), then floats into the palm over 5-6 frames. | P1, P2 | R: the drop lands at the controller's origin, not the palm (`camera/hands/Grab.cpp:642-658`, `camera/hands/PotionBelt.cpp:29-45`); the node is placed only once the engine's grab holds it (`camera/CameraHook.cpp:7476`, `game/HeldObject.cpp:115-122`) and then floats in as it lay (`:146-155`, `:173-188`). | **Seen:** s29:6063-6143 (renders 10241-10243 not held), s29:8865-8936 (18220-18223) | S2 | Drop at the palm's grip with the hand's turn, and a pending hold that places the new reference from its first frame with a 3D. Medium; Sonnet 5.5 high. | Open |
| SCAN-13 | The bow's loose: the arrow leaves the string the frame the hand opens and nothing flies until the engine's projectile appears (about 7 frames measured on vanilla shots, 0.09-0.14 s in the harness); the drawing fist, held on the bow's line at full draw, jumps back to the controller in that frame. | P4, P5 | R: the loose sets the state to None (`vr/Archery.h:500-503`), the hand's arrow hidden (`game/BowVisual.cpp:392-394`, `:512-533`), the engine's ArrowBone culled while drawn (`:414-418`); `MoveHandTo` only while an arrow is on the string (`:461-496`). G: the fist's jump (the overdraw and the across-line offset; 5.7 units measured once, `vr/Archery.h:880-882`). | Every hand shot; 0 bow lines in these logs | S2 | (a) The hand's arrow kept at the string's rest until the engine's projectile reads (cap 0.3 s) - **decision for Nadi**: it trades the vanishing arrow for a shot that looks 0.1 s late. (b) The fist eased back to the controller over about 0.06 s. Small each; Sonnet 5.5 medium. | Decision (a), Open (b) |
| SCAN-14 | The laser after the finger lets go of the tablet: faded out while the finger led, it comes back at 40-54 % in one frame at the 7 cm let-go, and at full when the tip leaves the page's face or is pushed through it. | P5 | R: the let-go at 0.07 m (`vr/TouchHandover.h:69`), the fade measured from 0.05 m (`:75-76`); off the face the alpha defaults to 1 (`vr/TabletTouch.h:199`, `vr/HandMode.cpp:1103-1121`); the dot shown before its alpha (`render/LaserLayer.cpp:109`, `:112`). | **Seen:** s29: 27 "the laser takes the pointer back" lines, 25 at 7.0-7.7 cm (D: 0.40-0.54), 2 at -5.7 and -6.2 cm (1.0) | S2 | Fade in from the let-go (alpha (depth - 0.07)/0.05), carry the last alpha through skipped frames, the dot's alpha before ShowOverlay. Small; Haiku 5.5 medium. The tablet's finger: the tablet agent's area this round. | Open |
| SCAN-15 | The laser beam and dot up over the loading screen (eyes black) and over the first frames after a load while the game is still in menu mode with nothing on top. | P4, P8 | R: the hand mode's menu test is the raw `IsMenuMode` (`camera/CameraHook.cpp:4763`), any menu mode puts the beam on (`vr/HandMode.cpp:1034-1038`, `vr/MenuPlace.h:278-281`); no Loading case. | **Seen:** every load in the four logs (s29:1223/1231/1285, 3255/3257/3265; log:1629/1637/1683; prev:1384-1472) | S2 | A pure `LaserMenuWanted(menuMode, stableTop, loading)` on the remembered top. Small-medium; Sonnet 5.5 medium. **Decision for Nadi:** any beam on a loading screen? | Decision |
| SCAN-16 | A cut head: its neck-side vertices and caps placed where the head was at the last Present while the thrown head and the falling body already moved - the neck end stretched back by a frame's travel (up to about 4 units at 90 Hz), the caps trailing; on the cut's first frame the head's cap still on the stump. | P2, P5 | R: `Place` (`game/Dismember.cpp:488-517`) only from StepDismember at Present (`camera/hands/Dismember.cpp:284`, `camera/CameraHook.cpp:4886`); the stand-ins are OBVR's own nodes outside the scene graph. D: the frame's lag; G: how much shows. | 36 cut lines in s29, 31 in log | S3 | Place every live cut at the start of BeforeFirstScenePass (the rescans, blood and redo stay at Present). Small; Sonnet 5.5 medium; first a per-frame line of the head bone against its stand-in for 10 frames after a harness cut. | Open |
| SCAN-17 | Engine animation moments with the eyes in the head (FirstPersonAnimations=1, the default): the head's collapse is undone before the draw - a helmet, hood or hat drawn round the eyes (the face itself stays culled). | P8 | R: the collapse in the camera pass (`camera/EngineAnimView.cpp:99`); the third-person head visual rewrites the head and updates it before the render (`camera/CameraHook.cpp:7704-7711`, `ThirdPersonAimVisual.cpp:181`); `ThirdPersonHeadVisualWanted` has no input for this view (`camera/FrameLogic.cpp:950-955`). G: whether a helmet's inside shows from there. | Nadi's INI has FirstPersonAnimations=0; 7 moments in log for a default user | S3 | No head visual while the anim view holds the eyes (one input to the pure `ThirdPersonHeadVisualWanted`). Small; Sonnet 5.5 medium. | Open |
| SCAN-18 | `ShowPlayerBody` clears the body's hidden bit before its own checks: a head not found returns false with the body shown, unplaced, round the camera, every frame (the caller's release runs only when the body is not wanted). | P1 | R: `game/PlayerBody.cpp:402-410`; `camera/CameraHook.cpp:7310-7315`, `:7377`. | No "was not found under node" line in the six logs; trigger unseen (G: creature forms, a skeleton mid-rebuild) | S3 | Clear the bit only after the head and skeleton reads pass. Small; Haiku 5.5 medium. | Open: small, but no decision to test apart from the call's order (the unhide after the head's and the skeleton's reads) |
| SCAN-19 | A dropped or thrown torch: the scene loses its light for at least one frame (the held torch unequipped, the dropped one lit only at a later Present). | P4 | R: the unequip at the drop's Present (`camera/hands/WeaponRelease.cpp:636-637`), the light at the first Present that sees its 3D (`:705-719`, `game/TorchFire.cpp:222-234`). D: a frame with neither; G: that the held light goes at once. | 0 torch drops in the logs | S3 | Light the dropped torch in BeforeFirstScenePass in the first frame its 3D exists; torch-drop-lit with `--record`. Small-medium; Sonnet 5.5 high. | Open |
| SCAN-20 | A weapon dropped or thrown: missing from the hand and the world, or still, for its first frame there (free-weapons-spec 2448-2450 has it as "Left"). | P4 | R log: s29:12961 "off the hand at 0, the dropped one's model loaded at 1, its body at 1"; the send-off at the second step (s29:12960, 13045). | 1 throw in s29 | S3 | Carry the dropped 3D along the release's velocity until its body takes the send-off. Medium; Sonnet 5.5 high. | Open |
| SCAN-21 | Two hands on a handle: when the weapon goes (sheathed, unequipped), the off hand snaps from the handle to its controller in one frame (the grip's own release blends). | P5 | R: `twoHanded` per frame (`camera/hands/TwoHands.cpp:280-292`); turning false ends the hold (`:389-393`) and sets the blend to 0 at once (`:458-460`). D: the snap is the hand's offset from the handle (4-10 units in s29:16694). | Not seen: all 4 hold ends in the logs were "the grip opened" | S3 | Step the blend down from where it is in that case too. Small; Haiku 5.5 medium. | Open: the snap is deliberate - the handle goes with the weapon (to the sheath), so a blend needs the handle's last place kept; medium |
| SCAN-22 | An enemy health bar starting on an already-hurt fighter can show its slot's previous fighter's fraction until the new one's health moves. | P2 | R: every new bar starts at revision 1 (`game/EnemyHealthLogic.h:478-488`); the canvas repaints only on a new revision (`ui/CanvasOverlay.cpp:180`); a slot's change of fighter resets only its log state (`camera/CameraHook.cpp:2015-2021`). | Not seen | S3 | A revision serial in the bars' state, or the canvas reset when the fighter changes. Small; Haiku 5.5 low. | **Fixed** (flicker-scan-1130, see below) |
| SCAN-23 | An enemy bar at a cover's edge goes off and on in 4-frame steps (one sight ray a bar every 4 frames, no hold); a frame whose health read fails hides it and restarts its 4 s. | no hysteresis, P5 | R: `game/EnemyHealthLogic.h:295`, `:337-342`, `:348`; `game/EnemyHealth.cpp:176`, `:426-428`. | s29:17167-17171 (out of sight, back four lines later); failed reads not logged | S3 | A sight change held for two rays and faded over about 0.15 s; the last fraction kept on a failed read. Small; Haiku 5.5 medium. | Failed read **fixed** (flicker-scan-1130, see below); the sight change's hold open - it delays the bar's going behind cover, a choice for Nadi |
| SCAN-24 | The teleport arc's tint flips bright and faint and its ring on and off per frame near the range's edge or on uneven ground. | no hysteresis | R: `JudgeLanding` per frame (`vr/Teleport.h:240-271`), its tint (`render/TeleportArcLayer.cpp:110-125`) and ring (`camera/hands/Teleport.cpp:157-160`). | 1 teleport a session in the logs | S3 | The verdict changed only after the other held about 0.1 s (G). Small; Haiku 5.5 medium. | Open |
| SCAN-25 | The reach ring (and the outline or glow) left standing in the room when Full VR stops while it is up. | P8 | R: `!active && !menusOnly` resets the hand features and returns (`camera/CameraHook.cpp:4713-4715`) before StepReachRing (`:5037`); ResetHandFeatures (`:4518-4576`) hides the other signs, not `g_reachRing.marker`, and does not clear the target marker. | Not seen (a live INI edit or a lost headset with the ring up) | S3 | Two lines in ResetHandFeatures (CameraHook.cpp at its size limit). Small; Haiku 5.5 low. | Open |
| SCAN-26 | A hint sign ends on a one-frame dip of its moment (or a frame without the head) and cannot come back for 90 s. | P7, P3 | R: `!f.wants[a]` and `quiet` (with `!frame.headValid`) end it (`vr/HintLogic.h:86-99`), `sinceLast` reset at the start (`:111-114`). | No hint shown in the four logs (10 of 11 learned) | S3 | End only after the moment is gone about 0.3 s, and fade. Small; Haiku 5.5 medium. | Decision: an end only after 0.3 s gone also keeps the sign 0.3 s past a real end (hint_test's "the fight over, the sign down") |
| SCAN-27 | With LaserInWorld=1 (off by default and in Nadi's INI) the world beam's end and dot pop to another thing's hit for a frame or more. | P1, P4 | R: the raw `ReadPickHit` (`camera/CameraHook.cpp:9339-9348`) where the row guards the same hit (`:9037-9045`, `vr/HandHud.h:621-632`). | 12 "OUTSIDE its slack" row lines (s29:5535-5540; log:4349-4750); the world beam off in Nadi's game | S3 | The trusted or eased hit, the last length held. Small; Haiku 5.5 medium. | Open |
| SCAN-28 | HO-1 to HO-6 and PC-1 re-checked at db418f6 (SCAN-2). HO-1: two decision sites still (`camera/CameraHook.cpp:7351-7359`, `camera/hands/KeptOnBodyStep.cpp:88-91`), in agreement in Full VR; both read the stale slot of SCAN-5, now the refreshed one. HO-2: does not hold - a frame without "Bip01" has no placed body at all (`game/PlayerBody.cpp:415-424`, `game/BodyIk.cpp:801-805`). HO-3: the x0.001 scale cannot reach a copy (every world render gives the writes back, `render/SceneRenderHook.cpp:338-339`, `442-444`, `582-583`), but a copy is posed once (`game/KeptOnBody.cpp:322-345`) and copies are hung on a draw's frames, when the draw and sheathe turn SideWeapon 11.5-38.9 degrees a frame (G: a copy keeps that turn). HO-4: holds - the last potion drawn from the belt shows in the hand and at the hip for up to 1 s (`KeptOnBodyStep.cpp:15-17`, `39-48`). HO-5: superseded by SCAN-5 (the frame after a take shows the weapon doubled or at the other hip, not missing). HO-6: still G. PC-1: holds in code (`vr/WeaponWeight.h:314-316`); after a drop or throw the empty hand jumps by the lag's gap, up to its cap (0.10 m, 14 degrees). | - | R, D, G as marked | as marked | S3 (HO-3, HO-4, PC-1) | HO-3: the copy posed each frame from the held or base local. HO-4: recount on the belt's draw, the stow and the hand-back. PC-1: ease the lag out after the weapon leaves. Small each; Haiku or Sonnet 5.5 medium. | Open (HO-2 closed, HO-5 in SCAN-5) |
| SCAN-29 | PB-1 to PB-4 and CON-6 re-checked at db418f6 (SCAN-2). PB-1: the body's head cull is released on every world-render path (`render/SceneRenderHook.cpp:339`, `443`, `583`); the engine-anim view's cull (`camera/EngineAnimView.cpp:99`) set in a camera pass with no world render after it (log:7376-7389; s29:3335-3355) lives until the next one, so a texture render between could draw the player without a face (D, trigger unseen). PB-2: still a per-frame AND (`camera/CameraHook.cpp:7310-7315`), but its example cannot happen (`BodyAwayForMenus` false with no menu, `camera/FrameLogic.h:855-858`); the skeleton verdict's one-frame hide logged 0 times. PB-3: holds - the arms' roll reference switches from the animation's to the idle's rests with no blend, once a session (s29:1543). PB-4: the arms at a draw before the rests are taken still the old source (D); "the body gone under a menu with the world running" fixed and seen working (s29:2721, 7620, 7897, 8199, 8465; log:3066-3341). CON-6: the hands stay under the container's menu (s29:7623, 8177); a hand behind the panel is covered by it - layering, not a flicker. | - | R, D, G as marked | as marked | S3 (PB-1, PB-3) | PB-1: the head's hide at the render's start, released after it. PB-3: blend the reference over about 0.2 s. PB-2: an explicit Shown/Away state with a line per change (a verification aid). Small each; Sonnet 5.5 medium. | Open (PB-4 b and CON-6 closed) |
| SCAN-30 | Not a flicker: the held book read by A (book-grab-1129, "schriftrollen auch!!") is off in Nadi's game. At its first held book: "Held book: the book menu's click (its vtable +0x0C at 00A6B340) is 53410620, not 00595FC0 - another mod's; a held book is not read by A" (s29:5227), then three refusals (s29:5228, 10134, 13281). The A then did what it did before: the vanilla read, the page in the off hand, OBVR's grab let go as the menu opened ("Hands: grab - grip open, the object let go") and the book dropped at the close (s29:5450); a magic scroll's own activation takes it. G: 53410620 lies in MenuQue v16b (s29:300), which OBVR's own native menus require - then the feature is off wherever OBVR's menus work. | - | R (log); G the module | every held book in s29 | - | Chain the slot instead of refusing (keep the function found there as the one to call; MenuQue's own hooks are chained the same way), then the feature runs beside it. Small; Sonnet 5.5 medium. **Nadi's decision** (it changes what A does on a held book in his game). | Decision |
| SCAN-31 | A weapon equipped from the inventory or the console that no place keeps yet: for its first frame it hangs at the game's own hip (the left), the copy at that hip hidden for it, and the next frame the sheath moves to the place Present gives it (the right hip here). One frame at the wrong hip, nothing doubled. | P2 | R: the unkept weapon gets its place at Present only (`camera/hands/WeaponFrame.cpp:144-165` at the branch, `vr::PlaceForUnkept`); the render before it decides the sheath with no place for it. R log, harness arm-flicker-equip.txt (console equips): before (138cd776, 20261130-120753-slot4) "a child changed at frame 262", the kept lines and "mirrored ... now 14.6 to its right" a frame later; after SCAN-5 (273b711f, -120918-slot2) the slot is new on frame 263 ("the left hip - 000229B3 the game's sheath hangs there"), the place and the mirror a frame later - the same one frame as before. | Every equip of an unkept weapon with the world running (the tablet's inventory, the console) | S3 | An unkept weapon given its place in the render's own step (`hands::BodyFrameSlot`, `PlaceUnkept` shared with the hands' step). Small. | **Fixed** (flicker-scan-1130, see below) |
| SCAN-32 | The shield swings on the still hand for the first half second it is worn (equipped, or after a load) when an animation of the arm runs then: its rest is not taken yet; and it is taken only after 36 pins with no action and the feet standing, so a player who blocks or walks from the equip on keeps the swing at every draw until he stands still once. | P5 | R: game/ShieldHoldLogic.h:105-110 (Waiting: the animation's locals until kShieldRestPins at rest), game/ShieldHold.cpp:122 (at rest: action none and FeetStand). M: harness shield-draw-film.txt with the DLL in Nadi's game (138cd776, artifacts/hand-script/shield-draw-film/20261130-121501-slot2): at the equip "Arm draw trace: through the block (a shield worn 1), 15 pins, 0 with the shield held to the hand ... at most 0.99 units and 4.12 degrees a frame ... 12.89 from where it began - SWUNG on the hand", then "Shield hold: ... taken after 36 pins at rest". | Once per equip or load; G: how often a draw falls in it | S3 | Take the rest from the first pin with the shield worn at the idle's locals of either idle (or hold the twist at the hand from the first pin, the rest corrected once taken). Small-medium; Opus 5.5 medium (which idle's pose is the right rest is open in free-weapons-spec). | Open |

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

## What flicker-scan-1130 fixed

Each fix as flicker-1129's: a pure decision with a frame-by-frame test written first and run red
on the old rule, a bounded log line at the transition, one commit. Nothing below was seen in a
headset. The scan's own findings are the SCAN rows above; this section is the eight it fixed and
the shield's open point.

### SCAN-1: the held thing's print taken at each hold's start

- **The wrong frames.** The name under a held thing (held-name-1129) reads the held reference only
  while its fingerprint - vtable, form id and world, taken when the hold began - still matches
  (fd8f274). The print was taken only when the held address differed from the kept print's. A
  thing taken into the inventory or eaten is deleted and its memory goes to the next reference
  made; an item dropped from the inventory then and grabbed sat at the old address under the old
  print. For that whole hold the row got nothing from `HeldNameGiven` and was placed as the
  pointing row (at the pick's hit, the kept radius lost) instead of under the thing, "is gone" was
  said every frame (spending the hold's 60 lines), and at the let-go the grace that keeps the name
  (`kPickHoldGraceSeconds`) was skipped, so the engine faded the name out and back in. The same for
  a persistent reference held again after a load (the print's world older).
- **Cause (R).** `game/HeldNameHook.cpp:114` at db418f6 (`verdict == Shown && s.heldPrint.ref !=
  in.heldRef`); address reuse is the engine's (the crashes of 2026-10-10 and 2026-11-29,
  game/RefFingerprint.h).
- **The gate.** `game::HeldPrintTakenNow` (game/HeldNameLogic.h): the print is taken on each hold's
  first call - the call before showed no hold of this reference - and whenever it is another
  reference's or from before a load; through one hold it is kept, so a thing deleted mid-hold is
  still caught (fd8f274's case unchanged).
- **Test.** held_name_test, three new flows through the hook's whole frame over a simulated heap
  (the print, `StepInfoCall`, `HeldNameGivenNow`, `StepHeldRow`): a dagger held and taken, an apple
  made at its address held 40 frames, a frame the pick does not run, let go at an uneven rate (1/30
  s and 1/144 s frames); a persistent item held before and after a load; deleted mid-hold with the
  memory reused at once, and grab and let go every two frames. Red on the old rule: 6 of the 10
  new checks failed - the apple's row not under it on all 40 frames (70-109), the gap frame and
  frames 111-115, "is gone" said each frame, the grace 0.000 s instead of 0.15; after the load all
  20 frames (60-79). Green after: 81 of 81 in the test (10 of 10 new).
- **Log line.** "Held name: <ref> held - its print taken anew; the one kept from an earlier hold
  there was another thing's (form ..., now ...) and would have left its row unread" (or "from
  before a load"), only where the old rule would have failed, 12 a session.
- **Films: none.** The row is a SteamVR overlay, which a harness run without SteamVR does not
  composite, and whether the engine hands an address back cannot be forced.
  tools/hand-scripts/held-name-reuse.txt (new) takes a held lockpick by A, drops another and grabs
  it: run before (138cd776, artifacts/hand-script/held-name-reuse/20261130-121028-slot2) and after
  (273b711f, -121137-slot2), FAIL both the same way - the first hold and the take ran as designed
  ("the thing given its name (...) is gone", the row kept while the old text faded), but no lockpick
  lay by the hand after the second `player.drop`, so the reuse was not reached. The fix rests on the
  unit test alone.
- **Changed for the player** only in that case: the row stays under the thing and the name stays
  through the let-go, as for any other hold.

### SCAN-5: the hips and the sheath decided from the slot as the frame is drawn

- **The wrong frames.** A reach at a place equips that place's weapon at Present, after the hands'
  step has read the slot; the engine hangs the new model by the next render, which decided the
  game's sheath's side and the hips' copies from the read before it. That frame showed the sheath
  at the other hip and the copies a frame behind: Nadi's s29 f4680, the Silver Longsword drawn from
  the right hip - its scabbard at the left hip and its copy still at the right; f5024, the mace
  drawn at the left hip - its model at the right hip beside its own copy at the left, the Silver
  Longsword nowhere; log f21251 the same.
- **Cause (R).** camera/CameraHook.cpp:4801 (the read at Present) before :4964 (the reach's equip);
  :7305 and :7351-7359 (the next render's decisions from that read).
- **The gate.** `hands::EquippedForBodyFrame` (camera/hands/EquippedForBody.h, pure): the body's
  frame takes the engine's slot as the render begins; `hands::RefreshEquippedForBody`
  (WeaponFrame.cpp) reads it at the start of BeforeFirstScenePass for both the copies and the sheath.
  The hands' step and the refresh share `EquippedViewOf` (the hands' own rule, moved, unchanged).
  CameraHook.cpp keeps its 12358 lines and BeforeFirstScenePass its 505 (one comment folded).
- **Test.** equipped_for_body_test (new), CameraHook.cpp's order frame by frame - the render's
  decisions (`vr::SheathMirrorFor`, `game::KeptShownAt`), then Present's read and a reach's equip -
  against the engine's slot as each frame is drawn: one reach, the mace's draw of f5024, a reach
  every frame for eight frames, a reach before two frames with no render, a two-hander from a
  shoulder, a one-hander kept at a shoulder, left-handed, a load. Red on the old rule (the
  Present's read): 6 of 15 failed - frame 11 in each single reach, frames 5-12 under the spam.
  Green after: 15 of 15.
- **Log line.** "Kept on body: the weapon slot changed since the hands' read at the last Present -
  <old> to <new>; the hips' copies and the game's sheath take the new one in the frame its model
  hangs", 12 a session.
- **Harness** (log only, `--headless --no-steamvr --parallel`; tools/hand-scripts/kept-on-body-draw-film.txt,
  new: the Iron Longsword equipped and hung at the right hip, the Elven one drawn from the left).
  Before (bafb602, DLL 138cd776; artifacts/hand-script/kept-on-body-draw-film/20261130-114717-slot1,
  PASS by its expects): the reach's first traced frame "f1784 mirror 10 | SideWeapon 15.1 0.2 75.9,
  1E43F430" - the Elven sword's model hung at the right hip while its copy still stood at the
  left; the copies changed for f1785 ("the left hip's 000229B3 taken off", "the right hip shows
  00000C0C"), "mirror 00" from f1785 on. After (273b711f; -114732-slot2, PASS): "the weapon slot
  changed since the hands' read at the last Present - 00000C0C to 000229B3", the copies changed in
  the frame the model came (f1796), and its first traced frame reads "f1796 mirror 00 |
  SideWeapon -13.8 4.5 76.1".
- **Changed for the player** only in that frame: the sheath and the copies as the engine has the
  weapons.

### SCAN-6: the reach ring holds through a hand's tremor at its edge

- **The wrong frames.** The ring came and went with every frame the nearer hand stood a hair inside
  or outside ReachMarkerMetres, the icon jumping with it (prev of s29: 23 of 40 ring lines at the
  edge, the same thing on and off on consecutive lines).
- **Cause (R).** `vr/LaserGeometry.h:136-139` `WithinReach` at one reach, every frame
  (camera/hands/ReachRing.cpp:45-53).
- **The gate.** `vr::RingReachUnits`: a thing comes into the ring at the reach itself; a thing the
  ring is on keeps it `kRingLetGoMetres` (10 cm) further. 10 cm covers every logged flip (in at 63
  to 70 units, out at 70 to 76 with a reach of 70); whether it feels right is the headset's (G).
- **Test.** laser_geometry_test, new "The reach ring at its reach's edge, frame by frame": the
  logged tremor (20 frames between 69 and 76 units), moved out and back, just short of and just past
  the let-go, an approach, the margin only on the ring's own thing. Red on the old rule: 3 of 7
  failed - 10 changes in the 20 tremor frames. Green after: 1 change; 86 of 86 in the test.
- **Log line.** "Reach: the ring kept on <ref> past its reach of N units - the nearer hand within M,
  the ring's own reach for the thing it is on", on the first frame the margin keeps it, 12 a
  session. StepReachRing 84 -> 87 lines.
- **Films: none.** The ring is a SteamVR overlay (obvr.reach), not composited without SteamVR; a
  scripted hand trembling at 1 m with the laser held on an item was not written.
- **Changed for the player:** with a hand at the reach's edge the ring stays; moving away it goes
  10 cm later than it comes.

### SCAN-7: the spell's crosshair holds through a hand resting at the raise's line

- **The wrong frames.** With a target spell ready, the crosshair on the casting hand came and went
  with every frame the hand stood a hair over or under 45 cm below the eyes or 15 cm ahead
  (s29:4624-4625; log:2120-2144).
- **Cause (R).** `vr/SpellAim.h:57` `CastingHandRaised`, asked fresh each frame
  (camera/CameraHook.cpp:10942).
- **The gate.** `CastingHandRaised(..., wasRaised)`: raised at the lines as before; a raised hand
  stays raised until 5 cm past either (`kSpellRaiseLetGoMetres`); the memory is last frame's
  verdict (`SpellAimVerdict::raised`), gone with a menu, a lost hand, third person or the setting.
  CameraHook.cpp: one argument more, no line more.
- **Test.** spell_aim_test, new "The casting hand at the raise's edge, frame by frame": a hand
  trembling a centimetre round the height's line, round the line ahead, lowered 4 and 6 cm, raised
  from low, a menu frame between. Red on the old rule: 3 of 6 failed - 14 changes in 20 frames at
  the height's line. Green after: 1 change; 66 of 66 in the test.
- **Log line.** The existing "Spell: ... the crosshair on that hand on/off" line at each change (12 a
  session): no new kind.
- **Films: none.** The crosshair is a SteamVR overlay (obvr.crosshair).
- **Changed for the player:** the crosshair stays up while the hand rests at the lines; lowered, it
  goes 5 cm later than it comes.

### SCAN-31: a weapon no place keeps gets its place in the frame its model hangs

- **The wrong frame.** A weapon equipped from the inventory or the console, kept at no place, got
  its place (its kind's on its side, or another free one) at Present, a frame after the engine
  hung its model: that frame its sheath stood at the game's own hip, the copy there hidden for it,
  then moved to the place's hip. Found in this scan's own harness run after SCAN-5's fix (the
  same one frame before and after it).
- **Cause (R).** The place given only in StepWeaponFrame (`camera/hands/WeaponFrame.cpp:144-165` at
  the branch's SCAN-5 commit); the render decided the sheath and the copies with no place for it.
- **The gate.** `hands::BodyFrameSlot` (camera/hands/EquippedForBody.h): the render's step takes
  the slot (SCAN-5) and gives a weapon no place keeps its place there and then; `PlaceUnkept` is
  the one rule for both it and the hands' step (StepWeaponFrame 112 -> 103 lines, table lowered).
  Full VR only, as the hands' step.
- **Test.** equipped_for_body_test, new flows with the equip in the engine's update (the inventory,
  the console) before the render: the Iron sword with the Elven one at the left hip, then back to
  the Elven one, left-handed, every hip taken (the sword to the free shoulder, its hip sheath
  hidden). Red on the old step (no place at the render): 4 of 6 new checks failed, frame 10 of
  each. Green after: 21 of 21.
- **Log line.** SCAN-5's line says it: "... - 000229B3 to 00000C0C, kept at no place, now kept at
  the right hip; ...", 12 a session.
- **Harness** (log only, `--headless --no-steamvr --parallel`; arm-flicker-equip.txt, the console's
  `player.equipitem 00000C0C` with the Elven sword at the left hip). The first traced frame of the
  sheath's new model: "f262 mirror 00 | SideWeapon -13.9" with the DLL in Nadi's game (138cd776,
  20261130-120753-slot4) and "f263 mirror 00" with SCAN-5 alone (273b711f, -120918-slot2) - the
  Iron sword at the left hip; with this fix (8447794f, -134937-slot4) "kept at no place, now kept
  at the right hip", the copies and the mirror before the frame's trace, and "f261 mirror 10 |
  SideWeapon 15.1". kept-on-body-draw-film.txt PASS with it too (-135109-slot1). All PASS by
  their expects.
- **Changed for the player** only in that frame: the new weapon at its place's hip from its first
  frame.

### SCAN-10: a conversation begun in third person holds a first-person base

- **The wrong frames.** The camera base held through a conversation came from the pass two
  before it, whatever its view; after a knockdown, or for a player in third person, those were
  the chase camera's, and the dialogue's flipped first-person view was drawn about 0.9 m over the
  eyes for the whole conversation, the body lifted 68 units at its close (log:15275, 15601; 3 of 3
  such conversations in that session).
- **Cause (R).** camera/CameraHook.cpp:10358-10361 at db418f6, the history (:9805-9848 at the
  time) kept every non-talking pass.
- **The gate.** `camera::DialogBaseFor` (camera/DialogBase.h): the older pass in this pass's view,
  else the newer, else this pass's own; the history keeps each pass's view. A conversation begun in
  first person takes the pass two before it, as always. G: whether the engine has already lowered
  this pass's own base when no pass in its view exists; it is the nearest known.
- **Test.** dialog_base_test (new): the logged knockdown's numbers, first person as before (two
  before, one, none), a view switched between the passes, third person all through. Red on the old
  rule: 3 of 6 failed (the chase camera's 187.4 272.3 184.8 taken). Green: 6 of 6.
- **Log line.** The existing "Dialogue view: the camera's base held at ..." line (8 a session).
- **Not run** in a harness or headset; CameraHook.cpp 12358 -> 12352 lines.

### SCAN-22 and SCAN-23: an enemy bar painted anew on a reused slot, and kept through a failed read

- **The wrong frames.** A new bar began at revision 1, and a slot's canvas repaints only on a new
  revision: a bar that ended at revision 1 left its picture for the next fighter on that slot until
  his health moved. A frame whose health read failed was handed over as full: the bar painted full
  for that frame and its return counted as a second move, its 4 s starting again.
- **The gate.** A slot keeps its last revision when its bar ends and the next bar's first follows
  it (`StartEnemyHealthBar`, split out to keep StepEnemyHealthBars under 100 lines);
  `EnemyHealthSeen::fractionRead` - without a reading the bar keeps its fraction.
- **Test.** enemy_health_test: the slot reused after the linger (red: the same revision); a hurt
  fighter through one failed read (red: 2 of 2, a full bar and the time restarted). All green.
- **Not run** in a harness; no log line (nothing in the logs shows either; the bars' own lines are
  unchanged).

### The shield at the draw (SCAN-4)

- **The open point.** Right-handed, without a switch of hands: the shield one frame higher while
  the sword is drawn at the hip (3.2 % of the picture flashed in that frame), and its edge wobbling
  for 12 frames after the head turned 30 degrees down (up to 1.7 %) - harness films of
  right-handed-shield-near.txt of 2026-11-24/25 (free-weapons-spec 5.16), their causes not read.
- **What the "Arm draw trace" lines in Nadi's logs say [R].** All 16 (log:1984, 2058, 2117, 2135;
  prev:1748, 1999, 2077, 2082; c29:2133, 2220, 2253, 2731; s29:4404, 4480, 4542, 4598) read "a
  shield worn 0": no shield was worn in any of those sessions (each starts "Hands: no shield worn",
  none has a "Shield hold:" line). They show the arm without one - 12 block windows, an attack, a
  draw, 2 sheathes: the animation turning the hand's local up to 56 degrees a frame and the twist's
  up to 47.5 with the controller still, the twist bone swinging round the pinned hand up to 9.9
  units a frame (log:2117), which the shield hold of 2026-11-28 (a0bdc8c) keeps off a shield and,
  by design, not off a bare arm. So the logs show neither the open point nor the hold at work.
- **The harness, this scan [M].** tools/hand-scripts/shield-draw-film.txt (new): the Iron Shield
  worn, right-handed, the left hand still and low, the save's Elven Longsword drawn and sheathed at
  the left hip twice by the right hand, then the head 30 degrees further down and back; the DLL in
  Nadi's game (bafb602, 138cd776), log only (artifacts/hand-script/shield-draw-film/
  20261130-121501-slot2). "Shield hold: the shield held to the left hand from now on - its place
  taken after 36 pins at rest", then all four windows "held still on the hand": the draws "7 pins,
  7 with the shield held to the hand (0 frames without one) ... at most 0.00 units and 0.00 degrees
  a frame", the animation turning the hand's local up to 35.9 and 36.0 degrees a frame; the
  sheathes 9 pins each, 38.3 degrees, 0.00 units. FAIL by its first expects (the equip's swing,
  below; the scenario now counts the four held windows instead of rejecting any swing).
- **Cause and state [D].** The draw's animation swings the forearm and the twist round the pinned
  hand, and the twist carries the shield. Held to the hand since 2026-11-28, the shield does not
  move on a still hand through a draw or a sheathe; "one frame higher" at the draw fits that swing
  in a 72 Hz film (the draw's animation runs ten times faster). Nadi confirmed the held shield in
  the headset on 2026-11-28. Nothing built for the draw.
- **What remains.** The first half second a shield is worn its rest is not taken, and an arm's
  animation then swings it (SCAN-32: at the equip, "through the block (a shield worn 1), 15 pins,
  0 with the shield held ... 0.99 units and 4.12 degrees a frame ... SWUNG"). The edge's wobble
  after the head turned down has no trace line (no action runs then): it needs the film of
  shield-draw-film.txt's head_down and head_up windows (`--record 4`), not taken in this scan
  (the films wait for the coordinator's FILMS-GO, one at a time across the five agents).
