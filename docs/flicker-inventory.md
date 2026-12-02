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
| CON-1 | A hand passing a chest opens and at once closes it (panel for a few frames, the open hitch). | P7 | R: `vr/ReachOpen.h` Idle opens on the first frame in range | 0 reach opens in the log | S3 | A speed gate or 2-3 frames in range. Decision (the tester asked for no dwell). | Decision: options below (see "What flicker-menus-1130 fixed") |
| CON-2 | Switching chests: first panel fades, nothing, then the second opens. | P4 | R: engine has one container menu | 0 in log | S3 | Keep the first panel's last picture until the second's first frame. Medium. | Decision: options below (see "What flicker-menus-1130 fixed") |
| CON-3 | Walked away: the world runs on through the close's fade but the player stands still (about 22 frames). | P8 | R: `game/MenuPause.cpp:135` raw top; `game/MenuPausePolicy.h:101-107` needs Container on top | 0 in log | S3 | Same gate as TAB-4. Small. | **Fixed** with TAB-4 |
| CON-4 | The panel's first frame where menus open, then a jump onto the chest. | P1 | R: anchor only with camera and head known that frame | G | S2 | Hide the panel while its placement is pending. Small. | Not found in the code: the panel is anchored on its first frame (R, see "What flicker-menus-1130 fixed"); not run |
| CON-5 | Lock picked with the hand there: the minigame fades, then the chest opens. | P4 | R: engine | rare | S3 | Engine's one-menu design. | Decision: options below (see "What flicker-menus-1130 fixed") |
| CON-6 | The reaching hand vanishes under the panel. | - | body code | - | - | Handled on body-3-1129 (the body under menus). | Out of scope |
| CON-7 | Pickpocket alarm while the menu is up. | P8 | not run | rare | S3 | Run reach scenarios. | Open: not run - the reach scenarios fail before any menu opens (since 2026-11-11) |
| CON-8 | Per-event logs only. | verif. | R | - | S0 | Per-frame trace. Small. | Open: not done (the reach step and the panel live in CameraHook.cpp, the HUD round's file) |

### Keyboard, death (controls-spec.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| KEY-1 | SteamVR's keyboard closed (Done or its own close) over the text edit menu opens again the next frame: a keyboard that flashes back, or cannot be dismissed while the menu is up. | P3, P7 | R: `vr/VrKeyboard.h:229-240` StepKeyboardSession reopens for `TextMenuTakesKeyboard(top)` | 0 keyboard lines in the logs (no naming in that session) | S2 | Remember the runtime's close for that menu; open again only on a new menu or a new click. Small. | **Fixed** (flicker-1129, see below) |
| KEY-2 | Done in the naming menus types no Enter; the next click re-opens while the game still edits. | P3 | R (spec 4.38) | rare | S3 | Enter on Done there too. Small. | Open: Enter's effect in the naming menus is unread (see "What flicker-menus-1130 fixed") |
| KEY-3 | A covering menu closes the keyboard and drops queued keys. | P4 | R: `vr/VrKeyboard.h:76` | rare | S3 | - | **Fixed** (flicker-menus-1130); and a key held after a close mid-tap (see "What flicker-menus-1130 fixed") |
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
| MM-2 | The main menu's flat picture and quad jump to the new anchor in one frame after a 30 degree turn. | P5, VR | R: `vr/FlatFollow.h:35-53` | Each turn away on the main menu | S2 | Glide as `StepViewAnchor` does. Small-medium; touches the main menu Nadi signed off - decision. | Decision: options below (see "What flicker-menus-1130 fixed") |
| MM-3 | The game's cursor sprite pops back at the last cursor place when the beam leaves a menu. | P6 | R: `camera/hands/ControlsOut.cpp:682-687` | Menus on the controllers only | S3 | Keep it hidden while the menu is up once a laser was on it. Small. | Open |

### OBVR's windows and the lifecycle (native-menus.md, native-menu-lifecycle.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| NM-1 | Settings row -> controls card / weapon places / stow / adjust hands: at least one frame of no menu between (world unpauses, HUD and crosshair back, then all flips again). | P4, P8 | R: `game/NativeMenuPrototype.cpp:172-191` the requests, `:489` waits for `top==0` | Each such row | S2 | Hand over inside one window, or keep menu mode and the HUD hold across. Medium. | **Fixed** (flicker-menus-1130, see "What flicker-menus-1130 fixed"); the guide's hand-overs to another window too |
| NM-2 | A window shown, then filled by 5-20 console lines; a failed line leaves it half-filled. | P1, P2 | R: `:370`, `:406` log the failure, the window stays | G: task tick vs interface pass order | S2 | Close on a failed fill; measure the order once. Small. | Closed: no frame shows a window before its fill (R, measured); a failed line keeps the window, by choice (see "What flicker-menus-1130 fixed") |
| NM-3 | Escape over an OBVR window opens the pause menu on top. | P7 | R (onboarding-spec 3.2) | when Esc is pressed there | S2 | Consume Esc, close through the window's own tile. Small. | **Fixed** for the controllers' B (flicker-menus-1130); the keyboard's Esc still opens the pause menu (see "What flicker-menus-1130 fixed") |
| NM-4 | Ownership by root pointer alone. | P3 | R: `:597` | - | S3 | Carry the lifecycle's generation. | **Fixed** (flicker-menus-1130, see "What flicker-menus-1130 fixed") |
| NM-5 | The stick-navigation paragraph describes code that is not in `src/`. | - | R | - | S0 | Mark superseded. | **Fixed**: the paragraph marked superseded (native-menus.md) |
| NML-1 | The lifecycle machine is only installed by `[Debug] NativeMenuLifecycleProbe`. | P3 | R: `src/Plugin.cpp:106` | - | S0 | Wire it or record it as a diagnostic. | **Fixed**: recorded as a diagnostic (native-menu-lifecycle.md) |
| NML-2 | native-menu-lifecycle.md says the bridge is never installed. | - | R | - | S0 | One paragraph on the probe. | **Fixed**: a paragraph on the probe (native-menu-lifecycle.md) |

### The start guide, Options (onboarding-spec.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| OB-1 | Page to page in the guide: "Done" closes the window, a later tick opens the next one - frames with no window in the dome, the generic menu's close and open, the top menu Main in between (re-arming the trigger's press on the new page). | P4 | R: `game/NativeMenuPrototype.cpp:787-791` closes, `:682` waits for the root to go, `:697` opens | **Seen**: every page turn of the guide run (log:703-712 and five more, see the summary) | **S1** | Refill the open window when the next page uses the same XML (all but the controls card), as Seated and Back already do (`:753-757`). Small-medium. | **Fixed** (flicker-1129, see below) |
| OB-2 | The comfort page's end is decided inside a getter with a side effect. | P3 | R: `:994-997`, called from `render/StageHost.cpp:222` and `game/OptionsMenuVr.cpp:184` | every guide run | S3 | Clear the flag where the page closes. Small. | **Fixed** (flicker-menus-1130, see "What flicker-menus-1130 fixed") |
| OB-3 | Guide up/down vs the main menu: whether a frame shows the window over the visible main menu. | P1, P4 | R: window in the task tick, the stage in OnFrameEnd | G | S2 | Hide the main menu in the tick that opens the first window. Small. | **Fixed** at the guide's start (flicker-menus-1130, see "What flicker-menus-1130 fixed"); its end left as it is |
| OB-4 | The dome not reliably reached: grid alpha 0.64 a second after the fade out (log "Guide stage: a second after the dome faded out ... 0.64"); 1.00 after the fade in (log:717). | P2 | R: HoldScene off since its crash | each guide | S2 | Find the HoldScene crash, then the hold on again. Large. | Open |
| OB-5 | The title music after the six-second timeout comes back mid-phrase at full level. | P8 | R: `render/StageHost.cpp:252` GiveBack without a restart (`:148` restarts at the guide's end) | when no guide comes | S3 | Restart or fade in on GiveBack. Small. | **Fixed** (flicker-menus-1130, see "What flicker-menus-1130 fixed") |
| OB-6 | Another menu over the guide ends the whole guide. | P7 | R: `game/NativeMenuPrototype.cpp:712-716` | rare | S2 | Pause the chain under a covering menu. Medium. | Not what the code does: a covering menu pauses the guide (measured); only a close from outside ends it (see "What flicker-menus-1130 fixed") |
| OB-7 | VR Options and VR Guide arrive after the Options menu is first drawn: a vanilla frame, a taller frame with a gap, the rows. | P1, P2, P6 | R: `game/OptionsMenuVr.cpp:93` ("MenuQue's insert is still to come"), `:111` places later; log:524 asked, log:529 placed a tick later | 3 Options opens in the logs (log:524, prev:2263, prev:2672) | S2 | Insert before the first drawn frame, or hold the menu hidden until the rows stand. Medium; how many frames are drawn in between is not in the log (a per-frame layer dump settles it). | **Fixed** (flicker-menus-1130, see "What flicker-menus-1130 fixed"): the menu changes once, from its third frame |
| OB-8 | A B press carried across the new game's load skipped the intro film. | P7 | R (spec) | once | S3 | Drop B/Escape edges from before the film. Small. | Closed, no change (see "What flicker-menus-1130 fixed") |

### Others

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| SCR-1/2 | The immersive scroll design: the surface before the ack, the HUD override's reset. Not in the game. | P2, P8 | R: `vr/ScrollSession.h` only in tests | - | S0 | Design text. | Open |
| TUT-1 | A tutorial card read on a frame the hand mode is not yet active shows vanilla words. | P2 | R: `game/TutorialCards.cpp:28`, `:91` | G: first frames after a load | S3 | Decide from `fullVrMode`. Small. | Not what the code does (see "What flicker-menus-1130 fixed"); no change |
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

## What flicker-menus-1130 fixed

The second round's part on OBVR's own windows, the guide and Options, SteamVR's keyboard, the
tutorial cards and containers opened by reaching (Nadi, 2026-11-30: "scan den code und schau ob
noch wo flackern auftreten könnte und fix das"). Each fix: a pure decision with a frame-by-frame
test, red on the old rule first, a log line at the transition, one commit. The engine reads are new
this round (R: Oblivion.exe 1.2.0.416 through OBNG's decompiled functions, MenuQue v16b's
Submodule.Game.dll disassembled with objdump). Harness runs: Linux, headless, no SteamVR
(`--no-steamvr --parallel`), the stand-in Dream Air at 72 Hz; nothing was seen in a headset. Code
at db418f6 (the DLL in Nadi's game is bafb602 of that line).

### How a generic window opens and closes (read)

- MenuQue's ShowGenericMenu is the game's own generic show: its execute (Submodule.Game.dll
  0x10007A30) calls 0x005A44E0 through its table (0x100405F0), which calls 0x005A3FF0.
- 0x005A3FF0: with a generic menu in the slot open (its state 1) or fading in (8), the new one is
  queued (0x0067B1E0) and shown by 0x005A4510 once the old one has faded out; in any other state -
  fading out (2) - the old TileMenu is deleted at once and the new one made.
- A menu's fade state is its Menu's +0x24, the Menu at TileMenu+0x44 (0x005898F0). The fade walk
  0x00583F40 deletes a menu that has faded out and then, with the interface's mode byte at 4
  (leaving) and no menu fading, sets it to 1 (the game) and shows the HUD and the cursor again
  (0x0057D940(1)) - in the same call.
- Measured (the new `[Debug] NativeMenuTrace`): a generic window of OBVR's is gone by the end of
  the frame its close tile is clicked - no fade - and the next window often gets the same address.

### NM-1: a window's next window opens over its close, in the same tick

- **The wrong frames.** A settings row that brings another window (Show the controls, Place your
  weapons, Place the inventory ring, Adjust hands) closed the settings and opened the next window
  only once the old one's root was gone - after the call that gives the frame back to the game.
  Trace, settings-to-card.txt with the old rule (a DLL built from this branch with the old rules
  swapped in): frame 1591's tick the settings window fading (state 2), the interface "leaving"
  (4); frame 1591 drawn with the window deleted and the interface in the game (mode 1: the HUD, the
  crosshair and the cursor back, the world running a frame, the hands drawn as in the world); the
  card opened in frame 1592 at the same address (15037BD0). One frame of the world and no window
  between the two; the DLL in the game (bafb602) released the settings a tick later still: two
  frames with no window in its 2D layer (below). The guide's hand-overs to another window (the
  running page to the controls card, the card to the comfort page, comfort to combat, combat to the
  last page) waited the same way, a frame of the dome with no window.
- **Cause (R).** game/NativeMenuPrototype.cpp opened a window only with `GenericRoot()` null and
  released the settings only once their root was gone.
- **The gate.** ui/NativeHandOver.h: `GenericWindowStands` (a window OBVR has let go of that fades
  out stands in no one's way - the game's show deletes it and makes the new one), `OwnCloseTaken`
  (OBVR's own close is done with once the game has it, gone or fading out: the settings end at the
  click and a row's next window opens in the same tick), `ShownWindow` (a show that left a window
  fading out in the slot was only queued: never taken for OBVR's). The host keeps the root it let go
  of (`g_releasedRoot`) apart from the one it holds.
- **Test.** tests/NativeHandOverTest.cpp (native_hand_over_test), frame by frame against a model
  of the slot (the queue, the delete-and-make, the fade walk, the mode byte): the row clicked, the
  close taken in the click's tick or a frame later, a short fade, a skipped tick, in front of the
  main menu. Red on the old rule: 10 of its 21 checks failed (the model: one frame of the game and
  one without a window, the card 17 frames after the click instead of in its tick). Green: 21 of
  21.
- **Harness.** settings-to-card.txt (new), the trace: after - frame 1582, "the settings window
  closed" and "the controls card opened" in one tick, the interface 3 at the tick, then 5 and 2
  drawn, never 1; PASS. The 2D layer frame by frame from the row's click (r03 to r07): bafb602 -
  the settings, two frames with no window at all, then the card's first frame with the HUD's bars
  and compass under it; the old rule - one empty frame, then the card with the HUD; after - the
  settings, then the card, nothing between (OBVR-wt-artifacts/films-1130/menus/
  settings-to-card-layer-before-oldrule-after.png and -layer-gap-frames.png).
- **Log.** "Native menus trace: ..." ([Debug] NativeMenuTrace: 30 frames a change, 24 changes a
  session, a line at the tick and one at the frame's end); the windows' own lines as before.

### NM-4: a window closed from outside is let go the tick its close begins

- **The wrong frames.** OBVR knew its window by the root pointer alone, and noticed a close from
  outside (Escape, CloseAllMenus) only when the root was gone; the game reuses the address at once
  (the trace above: the card at the settings' 15037BD0), so a box the game made there - a quest's -
  could be taken for OBVR's page.
- **The gate.** `HeldWindowClosedFromOutside` (ui/NativeHandOver.h): the root gone, another's in
  the slot, or OBVR's own window fading out though OBVR did not close it (its own close lets go in
  the same call). For the guide's pages, the controls card, the places' and the hands' windows,
  whose buttons are not their closing id; the settings and the walkthrough keep their own steps.
- **Test.** native_hand_over_test "An outside close ... then a quest's box at its address": red 3
  of 6 (the guide never ended, the box taken for its page on 9 frames), green 6 of 6.
- **Harness.** window-escape.txt: "controls card closed from outside" in the tick of the close
  (after; PASS).

### NM-3: the right B over OBVR's window is its own back, not the game's pause menu

- **The wrong frames.** In a menu the right B is Escape; the game's Escape over a generic menu
  opens its pause menu on top of it (window-escape.txt with bafb602: "Hands: menu Pause (0x3F5)"
  over the card, the card left under it).
- **The gate.** `EscapeIsWindowBack` (ui/NativeHandOver.h); game/HandControls.cpp sends no Escape
  then and asks the window's back (`RequestNativeWindowBack`): its own close tile at the next tick,
  taken as a close from outside - the guide ends, the places go back, the card and the settings
  close. The walkthrough's window has no way back and keeps the game's Escape.
- **Test.** native_hand_over_test "The right B over OBVR's window": red 3 of 5, green 5 of 5.
- **Harness.** window-escape.txt: after - "Escape over OBVR's window 150371F8 - its own close",
  no pause menu; PASS. Before (bafb602) - the pause menu over the card; FAIL as expected.
- **Not fixed:** the keyboard's Esc (and a gamepad's B) reach the game unchanged: over the settings
  OBVR closes them on Esc and the game's pause menu still comes (derived from the code, not run).
  Consuming it needs the input
  hook: xOBSE's DisableKey masks the key's state but not the buffered key events (DeepWiki,
  llde/xOBSE Hooks_Input), and which of the two the game's Escape reads is unread. Small to medium.

### OB-7: VR Options in the Options menu with one change, from its third frame

- **The wrong frames.** Measured (options-first-frames.txt, the 2D layer frame by frame, bafb602):
  the menu's first frame the game's own; the second the taller frame with VR Options at its
  prefab's place - on LINK's "Mods" row - and its text running off the frame; the third final.
- **Cause (R).** game/OptionsMenuVr.cpp asked for the rows through the next frame's console queue
  and laid them out at that frame's end; and the game knows a new text's width only once it has
  been drawn - the prefab (button_floating_2.xml, Oblivion - Misc.bsa) centres the text by it, so a
  row shown on its first frame stands off its middle.
- **The fix.** The rows put in at once (`RunConsoleLineNow`) on the frame the menu is first seen,
  hidden; the frame's height, the rows' places and the rows shown together on the next
  (`ui::StepOptionsRows`). A version that showed them at once (tried, measured) still drew the
  row's text off its middle for a frame.
- **Test.** options_vr_buttons_test "OBVR's rows coming into the Options menu": red 4 of 9 (the
  text off its middle for a frame, two changes instead of one), green; the test 66 of 66.
- **Harness.** options-first-frames.txt (new), the trace: frame 1 the game's own (state 8, 464
  high), frame 2 the same layout (VR Options there, hidden), frame 3 final (528 high, VR Options at
  446, centred); PASS before and after. Pictures, the layer at f03 to f07, bafb602 against after:
  OBVR-wt-artifacts/films-1130/menus/options-first-frames-before-after.png.
- **Left:** the menu's first frame is drawn before OBVR sees it (the frame's end); the rows before
  its first frame would need the 2D pass's entry (render code).

### OB-3: the main menu hidden in the tick the guide's first window opens

- **The wrong frames.** Asked again from Options (VR Guide), the guide's first window was drawn over
  the visible main menu for a frame: the trace with the old rule, frame 1579's tick the window open
  and the main menu's visible 2; the stage hid it only at that frame's end.
- **The gate.** `ui::GuideHidesMainMenuAtBegin`: in front of the main menu with the dome on, the
  host hides the main menu and holds its film in the tick it opens the first window; the stage does
  the same at the frame's end (idempotent) and shows them at the guide's end.
- **Test.** first_start_turn_test: red 1 of 3, green. **Harness:** guide-again-trace (a copy of
  options-vr-buttons-main.txt with the trace): frame 1574's tick the main menu's visible 1 already.
  At the game's start the guide begins before the main menu is shown at all (guide-begin-trace:
  visible 1 at its first tick with either rule), so there it changes nothing.
- **Left as it is:** the guide's end shows the main menu while the last window closes; the windows
  close with no fade (measured), so the main menu comes as the window goes.

### OB-2: the guide's stage ends where its last settings page closes

- **Cause (R).** `StartGuideShowing()` cleared the comfort page's flag as a side effect, so the
  answer depended on who asked when.
- **The gate.** `ui::GuideSettingsStageStays`, decided in FinishSettings, the page's skip and a
  failed open; the getter is pure.
- **Test.** first_start_turn_test, frame by frame with 0 to 2 asks a frame: 2 of 2; the old getter,
  run in the same model, stood over a page outside the guide on 7 frames when nobody asked as the
  guide ended (a printed comparison, not a failing check: no frame of the game's own flow is known
  to hit it).

### OB-5: the title music back from its beginning when no guide came

- **The gate.** `ui::GuideAheadRestartsTitle`: given back after the six silent seconds, the track
  starts again from its beginning, as at the guide's end (it came in mid-phrase at full level).
- **Test.** guide_stage_test: red 1 of 13 in its section, green. **Harness:** guide-music-late.txt
  (new; the walkthrough in front, so the guide waits): "no guide came - the title music given back
  its volume, from its beginning". Not heard.

### KEY-3: SteamVR's keyboard under a covering menu, and a key left held

- **The wrong frames (R).** A menu over a naming menu (a message box) closed the keyboard and
  dropped the keys not yet sent; a naming menu never opened it again by itself. And clearing the
  key queue mid-tap - its menu closed a frame after a key went down - never sent that key's up: the
  game held it on (a "w" walks on in the world).
- **The gate.** vr/VrKeyboard.h: `KeyboardSession::covered` (Cover: hidden, the keys kept; back
  on top: shown again and the keys go on; its menu gone while covered: Drop); `KeyTapQueue::Step(hold)`
  lets a down key up and sends no new one while covered; `DropPending` keeps a down key's up.
- **Test.** vr_keyboard_test: red 7 of 13 new checks, green 65 of 65. Not run in the game: no
  scenario reaches a naming menu with SteamVR's keyboard (the stand-in has none).

### Checked, not changed

- **NM-2.** No frame shows a window before its fill: the show and every fill line run in one task
  call on the game's thread and the window exists when the line returns (its root read right
  after); the card's first frame (window-escape.txt, the layer at c02) has its words. A failed fill
  line keeps the window up: closing it would end the guide for a missing decorative trait in an
  older XML; the line is logged.
- **OB-6.** A covering menu does not end the guide: a message box over its page (guide-covered.txt)
  stood over it, OBVR's task paused while the box loops, and the page went on after the answer; a
  second generic menu cannot cover it (the game queues it). Only a close from outside ends the
  guide - Escape's back now, by design.
- **OB-8.** The intro's skip at the new game came from a B pressed at black eyes (onboarding-spec,
  "Fixed 2026-11-11: the intro movie in the headset"); a B press is a one-frame Escape tap
  (`vr::PlanHandControls`' rising edge), so one made before the film never reaches it. No change.
- **TUT-1.** The cards' words are set every presented frame from Full VR and SteamVR's connection
  (camera/CameraHook.cpp UpdateHandMode); that does not drop after a load, so a card is not read
  with vanilla words then. No change.
- **CON-4.** The container's episode is set before the overlays are submitted (CameraHook.cpp
  6252 against 6355/6472/6651) and the camera's transform is taken at the world's render, which a
  reached container keeps running (7268): the panel is anchored on the chest in its first frame
  (R, D). Not run.
- **KEY-2 (open).** Enter on Done in the naming menus would end the game's edit, but where no edit
  runs (the keyboard opened on a click that did not start one) Enter goes to the menu itself - in
  the race menu possibly its Done - and how each naming menu takes Enter is unread. The safer step:
  open the keyboard only while the game's edit runs (the editor's flag, the first byte 0x0057DD90
  sets), which needs each naming menu's editor read in the engine. Small to medium; not built.
- **The settings window when a value changes.** Only changed texts are sent (CachedText), with
  the numbers, in one tick: no reopen, no frame between. Message boxes over OBVR's windows:
  window-escape.txt - the box over the card, the card unchanged under it and back after.

### Decisions for Nadi (not built)

| ID | Options | Recommendation | Cost |
|---|---|---|---|
| CON-1 (a hand passing a chest opens and shuts it) | a) open only once the hand has slowed under a speed (a reach is slow at its end); b) 2-3 frames in range; c) as is | a) - keeps the tester's "no dwell" for a real reach and stops a swing past; the speed to be taken from a recorded reach | small: a pure step in vr/ReachOpen.h and its test; Sonnet 5.5, medium |
| CON-2 (switching chests: fade, nothing, the second) | a) activate the second chest during the first one's fade - if the game swaps container menus as it swaps generic ones (NM-1); b) keep the first panel's last picture until the second's first frame; c) as is | first the cheapest step: one harness run that activates during the fade and traces the stack and mode; then a) if it swaps cleanly | the run: small; a): small-medium; b): medium (overlay code); Opus 5.5, high (engine unknown) |
| CON-5 (lock picked: the minigame fades, then the chest) | the same as CON-2 | as CON-2 | as CON-2 |
| MM-2 (the main menu's picture jumps to its new place after a 30-degree turn) | a) glide (as the HUD rows do, `StepViewAnchor`); b) fade out and in at the new place; c) as signed off | a) - no jump, the same feel as the HUD rows | small-medium: vr/FlatFollow.h and its host; Sonnet 5.5, medium |

### The harness runs of this round

All `--headless --no-steamvr --parallel`, the stand-in Dream Air at 72 Hz, OBNG.dll as the slots
load it since 11:22 (f5714a8d). DLLs: bafb602 (the one in Nadi's game, 138cd776), old rules (this
branch with the old rules swapped into the pure headers, 3d10a20c), after (baa90d5e before the
Options rows' last step, dae646d8 final). Every DLL went in under the name OBVR.dll (`--plugin`
copies a file under its own name): each run's notes give the slot's OBVR.dll as the DLL named, and
OBVR's one-time startup line is in each log once - one OBVR loaded. Folders under
artifacts/hand-script/.

| Scenario | DLL | Result | Run |
|---|---|---|---|
| settings-to-card | after (baa90d5e) | PASS | settings-to-card/20261130-114846-slot2 |
| settings-to-card | old rules | PASS (the gap traced) | settings-to-card/20261130-114849-slot4 |
| settings-to-card | final | PASS | settings-to-card/20261130-123235-slot3 |
| settings-to-card | bafb602 | FAIL as expected (no trace in that DLL); the layer pictures | settings-to-card/20261130-123434-slot3 |
| settings-to-card | old rules | PASS; the layer pictures | settings-to-card/20261130-123439-slot4 |
| window-escape | after (baa90d5e) | PASS | window-escape/20261130-120524-slot1 |
| window-escape | bafb602 | FAIL as expected: the pause menu over the card | window-escape/20261130-120659-slot3 |
| window-escape | final | PASS | window-escape/20261130-123240-slot4 |
| options-first-frames | bafb602 | PASS; the layer pictures | options-first-frames/20261130-120909-slot3 |
| options-first-frames | after, shown at once (baa90d5e) | PASS; the text off its middle for a frame | options-first-frames/20261130-121034-slot4 |
| options-first-frames | the hidden frame tried (e2d1df15) | PASS | options-first-frames/20261130-122005-slot4 |
| options-first-frames | final | PASS | options-first-frames/20261130-122353-slot2 |
| guide-begin-trace (a copy of guide-stage.txt with the trace) | after / old rules | PASS / PASS | guide-begin-trace/20261130-121452-slot4, -121427-slot3 |
| guide-again-trace (a copy of options-vr-buttons-main.txt with the trace) | after / old rules | PASS / PASS | guide-again-trace/20261130-122119-slot3, -122154-slot4 |
| guide-covered | after | PASS | guide-covered/20261130-121832-slot4 |
| guide-music-late | after | PASS | guide-music-late/20261130-121437-slot1 |
| first-start | final | PASS | first-start/20261130-122628-slot3 |
| controls-card | final | PASS | controls-card/20261130-122904-slot2 |
| weapon-places-settings | final | PASS | weapon-places-settings/20261130-122438-slot3 |
| stow-guide-esc | final | PASS | stow-guide-esc/20261130-123034-slot1 |
| newgame-after-guide | final | FAIL: its combat page's rows lacked "Toggle grip" since e37d972 (the expectation fixed here) | newgame-after-guide/20261130-123039-slot2 |
| newgame-after-guide | final, the expectation fixed | PASS | newgame-after-guide/20261130-123911-slot3 |
| options-vr-buttons-main | final | PASS | options-vr-buttons-main/20261130-123044-slot3 |
| options-vr-buttons-game | final | PASS | options-vr-buttons-game/20261130-123049-slot4 |
| settings-reopen | final | PASS | settings-reopen/20261130-123225-slot1 |
| guide-stage | final | PASS | guide-stage/20261130-123230-slot2 |

Unit tests: 358 of 358, plain and under AddressSanitizer and UBSan (tools/build-linux.sh --test).

### Review of 2026-12-02 (the code in test5-1201-win)

Read: every change from db418f6 to f67feb6 (in test5) and the WIP 0850c8b (this file, the two
lifecycle docs, guide-covered.txt, newgame-after-guide.txt's expectation).

- **Status.** NM-1, NM-3 (controllers' B), NM-4, OB-2, OB-3 (the guide's start), OB-5, OB-7,
  KEY-3 done; NM-2, OB-6, OB-8, TUT-1, CON-4 checked, no change (R); KEY-2 open; CON-1/2/5 and MM-2
  decisions. The section above was in the worktree, not committed, when the agent stopped.
- **A behaviour change beyond wrong frames (NM-3).** The right B (or any button bound to the pause
  menu) over the guide's pages, the controls card, the places' and the hands' windows is now their
  close from outside: the whole start guide ends, the places go back, the hand fit is cancelled.
  Before, B opened the game's pause menu over the window and the guide went on after it. An
  accidental B now ends the guide (it comes again from Options, VR Guide). Decision below.
- **Low: a close the game never takes leaves the host waiting.** NativeMenuPrototype.cpp Tick:
  with `g_settingsClosing` set, every tick returns until `SettingsCloseTaken()`; if the close
  tile's click did not close the window (the line failed, the window open, state 1), nothing else
  of OBVR's windows runs and the settings no longer answer their own buttons. Before, the settings
  stayed usable. The right B clicks the same tile again; the keyboard's Esc (a close from outside)
  ends it. Never seen; a bound (a few ticks, then back to the open settings with a log line) is
  small.
- **Limit of NM-4 (G).** The outside close is told from the window's fade state; the trace
  measured OBVR's own closes with no fade (gone in the frame of the click). If an outside close
  also deletes the window in one frame and the game makes another at the same address before the
  next tick, it is still taken for OBVR's - as before the change, not worse.
- **Harness, settings-escape.txt (new, the review).** Insert, the right B, Insert again, the right
  B, with the menus' final DLL: PASS 20261202-125027-slot1 - both closes through the window's own
  tile, no pause menu, the settings open again (no wait left behind). bafb602: the settings close
  and open twice and no pause menu either; FAIL only on the new line "Escape over OBVR's window"
  (20261202-125027-slot2). So over the settings B worked before too; the fix matters over the card
  and the guide (window-escape.txt).
- **Suite.** 358 of 358, plain and under ASan/UBSan (the review's build).

| ID | Options | Recommendation | Cost |
|---|---|---|---|
| NM-3's B over the guide | a) as built: B ends the guide; b) B over the guide's pages turns back a page (its Back), and ends it only on the first page; c) B does nothing over the guide's pages | b) - B as "back" is what every menu does, and one press never throws away the guide; the card and the places keep a) | small: one branch in TakeWindowBack for the chain's pages and a test; Sonnet 5.5, medium |

