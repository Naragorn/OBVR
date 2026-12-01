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
| TAB-1 | A page switch (F1-F4) with no page read that frame: the tablet gone from both eyes for a frame, a second such frame the pages on the room panel. | P4 | R: `game/TabletMenu.cpp` ReadShownPage; `vr/MenuPlace.h:225` places only with a page | Not seen: 11 opens, every "put down" is followed by its "closed" (log:3412/3418 ... 12729/12734), none mid-session, across 54 Inventory and 19 Magic page reads | S3 | Hold the last page a few frames while the F1-F4 entry is in the stack. Small, low risk. | **Fixed** (flicker-tab-1130, see below) |
| TAB-2 | After any frame without the tablet, the page unrolls again from nothing over 0.35 s. | P5 | R: `camera/hands/ControlsOut.cpp:377` resets `tabletSeconds` on every such frame | Only after a gap (TAB-1, TAB-13, TAB-14); none seen | S3 | Reset the clock only on a real close (TabletClose's end, menu mode off). Small. | **Fixed** (flicker-tab-1130): kept through a gap of up to 0.2 s with the menus up |
| TAB-3 | A close in a frame with the off hand untracked: one close machine says closing, the other not - the fading menus on the room panel with shade. | P3 | R: `camera/hands/LaserTargets.cpp:36` and `ControlsOut.cpp:436` step `StepTabletClose` on different inputs | Left controller never untracked in the log (0 lines; the right 92) | S3 | Step it once a frame, hand the result to both. Small. | **Not a flicker** (flicker-tab-1130, D): the two steps answer two questions; see below |
| TAB-4 | A frame the raw top menu reads none with the pages up: the walk stops that frame, and a fade starting next frame pauses the world. | P8 | R: `game/MenuPause.cpp:135` raw `TopVisibleMenuId`, world sites `:86-88` the stable top | Not seen: the controls' 18 run/gated lines all name F1-F4 (0x001), none "none" | S3 | The stable top at the controls site too (one gate with CON-3). Small. | **Fixed** (flicker-1129, see below) |
| TAB-5 | The tablet gone from an eye for the frames one of its corners is nearer than the eye's near plane (4 units, 5.7 cm; the tablet held close and turned, an edge beside the face): from both eyes at once when the eyes look in parallel, from one when they are turned (canted); the overlay stand-in (no depth, no paper, another pose) a frame or two later, doubled over the in-eye tablet for a frame as it comes back (NEW-1). The once-a-session line names the left eye because it is captured first. | eyes, P4 | R: `render/TabletQuad.cpp:59-76` (at 3fca204) refused a piece with any corner nearer than the near plane, `:444-451` the eye then drew nothing; pre-transformed vertices are not clipped by the device | **Seen:** log:3393, stand-in episodes log:3394-3403 (3) and log:5862 (1), the first after a mirror tab was chosen (log:3223) - a hand mirror is held close | **S1** | Clip each piece at the near plane instead of refusing, as the device clips the game's own geometry. Medium, render code; the unclipped case stays bit-identical. | **Fixed** (flicker-1129, see below); the stand-in path itself is NEW-1 |
| TAB-6 | A message, quantity box or book shown a frame at the game's place (screen middle, over the page's right half) before it joins the face. | P1 | R: `game/TabletMenu.cpp` JoinFaceMenus moves after the frame's read | G: order of 2D pass vs move | S2 | Layer dump of the box's first two frames; if late, hide its popup the first frame. Small. | **Fixed** (flicker-tab-1130): moved at the 2D pass's entry, before the pass that first draws it; the eye series shows it on the page from its first frame in each eye |
| TAB-7 | A book read alone: its first frame on the room panel ahead of the head. | P2 | R: ReadBookAlone returns no tablet until the book's pictures read | G; 5 Book menus in the log (log "a menu just changed - Book") | S2 | Hide the room panel while the Book menu is in the stack and no page read. Small. | **Fixed** (flicker-tab-1130): kept off up to 0.25 s, no shade |
| TAB-8 | B closes a book after the frame's read: one frame of the book's crop while the menu closes. | P4 | R: `ControlsOut.cpp:571-583` CloseBookByB clicks at once | G | S3 | Click at the next frame's start. Small. | **Not a flicker** (flicker-tab-1130, D): that frame shows the closing book on its own face; see below |
| TAB-9 | Unrolling between the hands: one untracked frame of either controller or the head closes the menus. | P7 | R: `vr/TabletScroll.h:278`, `vr/MenuPlace.h:166` | Gesture not used in the log ("unrolling between the hands" 0); the right controller dropped 92 times in the session | S2 | Hold the share through a few untracked frames, as Held does. Small. | **Fixed** (flicker-tab-1130, with TAB-10): the head's part; the controllers' held since 8fb14c7 |
| TAB-10 | Let go short of open or rolled up: the tablet vanishes at once, no roll-back. | P5 | R: `vr/TabletOverlayGate.h:26-31` share 0 | Every gesture close | S3 | Design: animate the share down, or say in 4.5 that it vanishes. Decision for Nadi. | **Fixed** (flicker-tab-1130; Nadi's decision 2026-11-30: "nein es soll sich einrollen"): it rolls up by itself |
| TAB-11 | Spec 4.5 says the unroll takes about 0.2 s; the code 0.35 s. | - | R: `vr/TabletScroll.h:397` | - | S0 | Update 4.5. | **Fixed** (flicker-tab-1130): 4.5 updated |
| TAB-12 | With the figure beside, the figure's page vanishes and returns with every item info, the face changes width. | P6 | R: by design (26.1) | Every hover on an item with info | S2 | Keep its place reserved while the info shows. Decision for Nadi. | Decision |
| TAB-13 | Esc over the pages: the tablet leaves the hand, the pages on the room panel under the Esc menu; back, it unrolls again. | P4 | R: specified (24.2) | Pause menu 2x in the log, not over the tablet | S2 | Keep the tablet in the hand with Esc on it. Decision. | Decision |
| TAB-14 | Off hand lost while open: the menus to the room panel, back with a new unroll. | VR | R: `vr/MenuPlace.h:225` needs `f.left.valid` | Left never lost in the log | S3 | Hold the last place for a short loss. Small. | **Fixed by 8fb14c7** (the controller's pose held 0.5 s, after the audit); pinned by menu_place_test |
| TAB-15 | No per-frame trace ties tablet, overlay, room panel and share together. | verif. | R | - | S0 | A `[Debug]` per-frame trace around open/close/turn/book close. Small. | **Built** (flicker-tab-1130): `[Debug] TabletTrace` |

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
| HUD-1 | The layer's per-frame clear is a ColorFill DXVK defers: a frame whose 2D pass draws nothing hands the overlay last frame's HUD. | P4 | R: `render/HudLayer.cpp:150` (ColorFill), the eyes use `EyeMirror::BlackOut` `render/EyeMirror.cpp:782` | D, same class as the measured double main menu; only a compositor capture shows it | S2 | Clear with the blit. Small, risk in DXVK. | **Fixed, unverified** (flicker-hud-1130, see below): the clear is a blit; only a compositor capture proves it |
| HUD-2 | A menu opened during the game's fade cuts the fade to full light and back. | P5 | R: `vr/ScreenFade.h:103` sends 0 on a menu frame | 2 fades in the log, no menu opened mid-fade seen | S3 | Keep the compositor's fade over a menu that opens mid-fade. Medium; risk: a message box under black. | **Decision** (flicker-hud-1130, see below) |
| HUD-3 | The HUD, hand HUD and crosshair go and come in one frame when the fade crosses 0.5. | P5, P6 | R: `vr/ScreenFade.h:87-90`, `camera/CameraHook.cpp:8520-8533` | **Seen** at both loads with a fade: log:1689/1899, log:9650/9757 | S2 | Scale the overlays' alpha with the fade. Medium (HUD layer, hand HUD quads, crosshair, enemy bars). | **Fixed** (flicker-hud-1130, see below) |
| HUD-4 | A hand HUD frame that cannot submit leaves the last quads up. | P4 | R: `render/HandHudLayer.cpp:166-183` | failure path only | S3 | Hide the quads on such a frame. Small. | **Fixed** (flicker-hud-1130, see below) |

### Main menu and the laser (main-menu-laser-analysis.md)

| ID | What | P | At 3fca204 | How often | Sev | Fix, cost | Status |
|---|---|---|---|---|---|---|---|
| MM-1 | A trigger pulled on the main menu (a button menu) and still held as Options or Load opens: the touch press arms on the held trigger and the release clicks into the new menu. | P7 | R: `vr/HandMode.cpp:1193` resets the touch press to Idle, `vr/HandInput.h:1520-1534` Idle arms on `triggerDown && hit` | Seen in every main-menu click run (controls-spec 2026-10-21; load-menu-click) | S2 | A reset that remembers a held trigger: arm only on a fresh pull. Small. | **Fixed** (flicker-1129, see below) |
| MM-2 | The main menu's flat picture and quad jump to the new anchor in one frame after a 30 degree turn. | P5, VR | R: `vr/FlatFollow.h:35-53` | Each turn away on the main menu | S2 | Glide as `StepViewAnchor` does. Small-medium; touches the main menu Nadi signed off - decision. | Decision |
| MM-3 | The game's cursor sprite pops back at the last cursor place when the beam leaves a menu. | P6 | R: `camera/hands/ControlsOut.cpp:682-687` | Menus on the controllers only | S3 | Keep it hidden while the menu is up once a laser was on it. Small. | **Fixed** (flicker-tab-1130) |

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
| HO-7 | The spell orb lingers 2 frames after the release and vanishes with no fade; its model loaded inside a frame on the first charge. | P5, P2 | R: `game/SpellOrb.cpp:17`, `:117` | every charged spell | S3 | Preload at the charge's start; keep the idle copy off the hand bone. Small. | **Fixed** for the model load; the lapse and the vanish are by design (flicker-hud-1130, see below) |
| HO-8 | Place circles: hidden at once when the head is invalid; `Show` before `SetAlpha`, and `EndHolsterNear` leaves alpha 1, so a circle could be composed once at a stale alpha. The same Show-then-SetAlpha order in every `ui::CanvasOverlay` user (stow spot `camera/hands/Held.cpp:112-114`, holster sign `Holster.cpp:290-293`, enemy bars `camera/CameraHook.cpp:2054-2058`). | P1 | R: `camera/hands/HolsterNear.cpp:84-87`, `:94`; `ui/CanvasOverlay.cpp:204-207` shows before the caller's alpha | G: whether the compositor ever composes between the two calls | S3 | Give `CanvasOverlay::Show` the alpha and set it before `ShowOverlay`. Small. | **Fixed** (flicker-hud-1130, see below) |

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
| NEW-1 | The tablet's overlay stand-in is eaten by the room panel's return prime: when the eyes miss the tablet (TAB-5), the next frame's `TabletOnOverlay` asks the overlay to stand in, but `StepOverlayReturn` sees "no longer held" and primes it - handed, hidden (`camera/hands/ControlsOut.cpp:459-465`, `vr/TabletOverlayGate.h:70-73`; each is a "Hud: back after the tablet" line, log:3395, 3402, 3403, 5863). So a one-frame miss never gets its stand-in, a longer one gets it a frame late, and the frame both eyes have the tablet again the overlay still shows over it (`TakeDrawnBoth` is last frame's, `render/TabletQuad.h:172`). R; D the frames. | S2 | **Fixed** (flicker-tab-1130, see below): the stand-in shows the frame the eyes miss it, fed while hidden; the "doubled as it comes back" frame is not what the code does (R: the decision reads this frame's captures) |
| NEW-2 | The reverse of MM-1: a trigger still held as a touch menu gives way to a button menu (a list closing into the main menu, a message box) counts as a pull on the button menu's first frame, because the button press is reset with `triggerWas` false (`vr/HandMode.cpp:1205-1208`). R; D. | S2 | **Fixed** with MM-1; a trigger held in the world as a menu opens too |
| NEW-3 | The tablet's refusal line is said once a session and cannot tell its two reasons apart ("no viewport, or a corner behind the eye", `render/TabletQuad.cpp:445-450`), so a run cannot say which happened. R. | S0 | **Fixed** with TAB-5: each refusal is said with its reason and frame (12 lines), the near-plane cut as it begins and ends per eye (24 lines) |
| NEW-4 | SteamVR's interleaved reprojection: 54 "Compositor: SteamVR shows every frame twice" lines in the session. A doubled-frame judder, not a state change; performance, not this list. R. | - | Not a state change |
| NEW-5 | The free end taken on a page held at its middle (spec 24.4): the roll-up's share started from where the scroll began, so with the palms about as close as together (the free end is half the page's width from the holding palm) it read nothing - the page gone at the grab, closed the next frame; taken further out it jumped too (tablet_scroll_test had 1 to 0.64). R: `vr/TabletScroll.h` StepHeld at db418f6; D the geometry. | S2 | **Fixed** with TAB-10 (flicker-tab-1130) |
| NEW-6 | The free hand letting go while it rolls the page up: the page fully open again in one frame (`amount = 1`). R: `vr/TabletScroll.h` StepHeld at db418f6. | S2 | **Fixed** with TAB-10: it opens again at the unroll's pace |
| NEW-7 | The gesture's end, fully open and one hand let go: the page moves from the hands' middle onto the keeping palm in one frame - half its width, 17 cm (PlaceBetweenHands, then PlaceTablet's middle on the palm, spec 24.4). R; D the distance. | S2 | Open: glide the place over the unroll's time. Small-medium; touches the hold Nadi asked for ("in der Hand") - decision |
| NEW-8 | The left B's close: the page goes with the menu key in one frame (24.2); since 2026-11-30 the gesture's close rolls up, the B's does not. R. | S3 | Decision: roll it up on the B too (the B opens it unrolling by time) - small now, the roll-up is built |
| NEW-9 | The engine shows the game's cursor sprite again by itself ("Menu cursor: the engine showed the sprite again since the last frame", OBVR.log of 2026-11-28 line 320, .prev line 302; said once a session). If that happens before a menu's 2D pass, that frame's layer has the sprite - on the tablet's first eye too. R the line; G how often and on which frames. | S3? | Open: say each re-show (bounded, with the menu) and look in a run; out of the tablet's code (game/MenuType.cpp) |
| NEW-10 | Every change on the tablet's page (a box, a page turn, the cursor) shows in the eye captured after the 2D pass one frame before the other, which draws the layer as the last pass left it. | R: the eye series of tablet-box-first-frames (2026-11-30): the box in the right eye from f04, in the left from f05, both on the page; `camera/CameraHook.cpp` captures the first eye before the 2D pass | S2 | Open, not this round's: capture the first eye after the pass, or run the pass before both captures (the render order). Medium-large, Opus 5.5 high: the render path and the pass's cost |
| NEW-11 | A new box wider than the page (a message, the tutorial's help) is cut to the page's width for its first frame in the eye captured after the 2D pass; from the next frame its parts beyond the page's edges show. | R: the eye series of tablet-box-first-frames after TAB-6's fix (2026-11-30, 20261130-134401-slot1): the right eye's f04 to f05 differ in two strips at the box's side edges; the quad that eye draws was set at the last Present, before the box joined the face | S3 | Open, decision (see "Decisions for Nadi"): add the moved box's piece to the quad at the pass's entry. Medium, Opus 5.5 high |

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

## What flicker-tab-1130 fixed

The tablet's rows (and MM-3, NEW-1), second round, branch flicker-tab-1130 from test3-1128-win
db418f6. Each fix: a pure decision tested frame by frame at 90 Hz, 30 Hz and a jittering frame
time where time matters, the old rule run against the same frames (red), a bounded log line at
the transition, and the `[Debug] TabletTrace` frames around it. Harness runs on Linux, headless,
the mock runtime, `--parallel` (the slots' OBNG.dll f5714a8d since 11:22); "before" is bafb602's
DLL (sha256 138cd776), "after" this branch's build (574901d1 unless said), each put in as
OBVR.dll. A plugin under another file name is copied beside the slot's own OBVR.dll - two OBVRs on
the same hooks - so the 13 runs made that way are dropped (marked in the table below) and were
made again. Nothing here was seen in a headset.

### The frame order, read (what NEW-1 and the trace rest on)

[R] `camera/CameraHook.cpp`: the eyes are captured during the frame's scene render - the first
eye before the 2D pass, the second after it (`BetweenScenePasses`, `AfterSecondScenePass` call
`HeadsetRenderer::CaptureEye`, which draws the tablet's quad into the eye,
`render/TabletQuad.cpp DrawIntoWorld`). At Present, `OnPresent` runs `UpdateHandMode` - the
tablet's menus read (`FillLaserTargets`), the hand mode's step, `StepControlsOut`: which eyes had
the tablet (`TakeTabletDrawnEyes`, the captures just made), the quad set for the next frame's
captures, the overlay decided - then `OnFrameEnd` submits this frame's eyes and then the layer's
overlay (`HudLayer::Submit`). So the overlay of frame N is decided from frame N's eyes and goes
to the compositor right after them. [D] NEW-1's "a frame late" was the prime alone, and its
"doubled for a frame as it comes back" is not what the code does: the frame both eyes have the
tablet again, the same step hides the overlay. Whether the compositor shows an overlay's new
visibility with the eyes submitted just before it is SteamVR's [G, not measurable here].

### TAB-15: a per-frame trace of where the tablet's menus are seen

- **What it is.** `[Debug] TabletTrace=1` (camera/hands/TabletTraceLog.cpp, vr/TabletTrace.h): one
  record a frame - menu mode, whether the menus up are the tablet's, its page, placed in a hand,
  its close, the gesture or a book keeping the menus off, the share of the quad the eyes were
  given, the eyes that drew it (`TakeTabletDrawnEyes`) and the layer's overlay as the frame's
  submit left it (`HudLayer::LastSubmit`: not submitted, hidden, primed, as the tablet, on a
  wrist, in the room). Frame N's record is started in step N and finished in step N+1 with submit
  N's outcome. A ring of 6; a change (placed, the menus, the page, the close, kept off, the
  overlay, the eyes, the share) or a wrong frame prints the frames before it not yet printed and
  itself, then 6 more; while the share moves every frame is printed; 600 lines a session at
  most; at each hand-script mark the session's counts.
- **Its verdict** (`JudgeTabletFrame`): `WRONG` when the tablet owns the menus (its menus up,
  placed, closing or kept off) and the overlay shows them in the room or on a wrist; when the eyes
  were given a quad and neither drew it with nothing standing in ("gone"), or only one did ("one
  eye"); when an eye drew it and the overlay stood in over it ("doubled"). Scenarios reject
  `Tablet trace: WRONG`.
- **Cost.** Off: one flag read a frame. On: a 60-byte record a frame and lines around changes.
- **Test.** tablet_trace_test (29 checks): the verdicts and the windows. A new instrument - there is
  no old rule to run red.

### NEW-1: the overlay stands in on the frame the eyes miss the tablet

- **The wrong frames.** A frame the eyes missed a whole tablet: the overlay was asked to stand in
  but primed (handed the picture, kept hidden), so a one-frame miss got nothing - the tablet gone
  from both eyes - and a longer one got its stand-in a frame late.
- **Cause (R).** `vr::StepOverlayReturn` primed every return from a held frame, the stand-in's
  too (`camera/hands/ControlsOut.cpp` PlaceLayerOverlay at db418f6). The prime is for the room's
  panel after the tablet (31.1): the compositor may show, on the frame an overlay is shown, the
  picture it was handed before [G, 31.1]. While the eyes drew the tablet the overlay was handed
  nothing, so a stand-in shown at once could have shown a picture from before the open.
- **The fix.** `StepOverlayReturn(held, standIn)`: no prime for a stand-in. `render::DecideHudSubmit`
  (render/HudPlacementLogic.h): while the eyes' tablet keeps the overlay off, the layer's picture
  is still handed over each frame, hidden, at the tablet's place - so the frame the eyes miss it
  the overlay shows at once, the compositor already holding last frame's picture. Kept off for the
  close or the gesture: nothing handed over, as before.
- **Test.** tablet_stand_in_test (27 checks): the frame's pipeline over 90 frames - captures of the
  last step's quad, the step, the submit, the compositor shown both ways (the picture handed now,
  or the one before) - with misses of 1 and 3 frames, the left eye alone, a second episode, then
  the close and the room's panel. Red, the rule before: 4 frames with the tablet gone from both
  eyes (12, 20, 40, 60) under both compositor readings. Green: none gone, none doubled, none
  stale; the one-eye miss keeps its frame (the other eye has the tablet). Without the hidden
  hand-over, under the "picture handed before" reading, 3 frames would show a stale picture.
- **Log line.** "Tablet: the eyes missed it at the tablet's frame N - the overlay stands in this
  same frame, with the menus' picture it was handed all along" and "... stood in for K frame(s),
  up to the tablet's frame M", 12 a session. tablet-close-flash and tablet-gesture-held-start
  reject it (no miss there).
- **Cost, not measured.** While the tablet is in the hand the layer's picture goes to the
  compositor each frame (the interop bracket and SetOverlayTexture), as it does in the world for
  the HUD. The mock runtime has no compositor; the profiler's interop rows for owner "hud" in a
  headset run would show it.
- **Not proven.** Which picture the compositor shows on an overlay's first shown frame (31.1) -
  both readings are covered by the test.

### TAB-1: the last page held through a frame with none read

- **The wrong frames.** A frame with none of the four pages read under the F1-F4 entry (a page's
  root hidden, or its pictures still clear as it fades in): the tablet not placed that frame -
  gone from both eyes - and from a second such frame the pages on the room's panel.
- **Cause (R).** `game/TabletMenu.cpp` ReadNow: no page read, no tablet (`up` false).
- **The fix.** `vr::StepPageHold` (vr/TabletPageHold.h): the last page read is held up to 0.2 s
  (and 30 frames) - the tablet stays in the hand as it was; past that, or with none ever read (a
  UI mod's layout), the menus' panel as before.
- **Test.** tablet_page_hold_test (23 checks). Red: the old rule lost all 9 of 9 gaps (one, two
  and three frames at each clock). Green: in the hand on every frame.
- **Log line.** "Tablet: no page read for N frame(s) (T ms) under the F1-F4 pages - the last page
  held in the hand meanwhile, a page read again" (or "; still none: the menus to their panel"), 12
  a session.
- **Harness.** tablet-trace-pages.txt (after 2c051b5f, 20261130-114832-slot1): four page turns, no
  frame without a page read (Inventory to Magic, frames 1523-1528, no hold line), 0 of 2051 frames
  wrong. So no gap was seen here; the hold covers the audit's case [D].

### TAB-2: the unroll is not run again after a short gap

- **The wrong frames.** Any frame without the tablet reset the B's unrolling clock: after a gap the
  page unrolled again from nothing over 0.35 s.
- **Cause (R).** `camera/hands/ControlsOut.cpp` (db418f6): `tabletSeconds = menuOnTablet ? + dt : 0`.
- **The fix.** `vr::StepUnrollClock` (vr/TabletOverlayGate.h): the clock is kept through a gap of up
  to 0.2 s with the menus still up; a longer gap (the Esc menu over the pages, a hand lost past
  its hold) and every close start it again. A hitch counts 0.25 s at most.
- **Test.** tablet_unroll_clock_test (33 checks). Red: the old clock unrolled again from nothing in
  12 of 12 gap flows (4 at each clock).
- **Log line.** "Tablet: back in the hand after T ms without it - its unroll kept (S s up), not run
  again", 12 a session. No harness flow has such a gap; not seen in a run.

### TAB-7: a book's first unread frames stay off the room's panel

- **The wrong frames.** A book read alone whose page was not readable on its first frame: the book
  menu on the room's panel ahead of the head for that frame, with the menu shade if the game's
  snapshot is on.
- **Cause (R).** ReadBookAlone returns no tablet until the book's pictures read;
  `camera/hands/ControlsOut.cpp` then placed the layer in the room.
- **The fix.** `TabletFrame::bookWaits` and `vr::StepBookWait`: up to 0.25 s the room's panel is
  kept off and nothing is handed over, and no shade (`ControlsOutState::tabletOwnsMenus`, read by
  CameraHook.cpp's shade - its line count kept); past that the menus' panel, primed.
- **Test.** tablet_overlay_gate_test TestBookWait. Red: the old rule put the book on the room's
  panel ahead of the head in 2 of 2 flows.
- **Log line.** "Tablet: the book's page read after N frame(s) (T ms) - nothing of it shown
  before, not the room's panel either" (or not read in time, or closed before), 12 a session.
- **Harness.** tablet-trace-book.txt (after 2d418b0f, 20261130-120719-slot1): the book opened by
  the game's own activation (see "Not ours" below), its page read on its first frame - no wait
  line, so the wait itself is unit-tested only. From its first frame (1286) the menus up, placed,
  the overlay hidden, then unrolled 0.04 a frame in both eyes; 0 frames wrong.

### TAB-10 (with TAB-9, NEW-5, NEW-6): the tablet rolls up instead of vanishing

Nadi's decision, 2026-11-30: "nein es soll sich einrollen".

- **The wrong frames.** Let go short of open, or brought back together after a pull: the page gone
  in one frame, the menu key sent at once. The free end taken on a page held at its middle (24.4):
  the share read from where the scroll began - nothing, with the palms about as close as together
  - so the page was gone at the grab (NEW-5); taken further out it jumped down (1 to 0.64 in
  tablet_scroll_test). The free hand letting go midway: open again in one frame (NEW-6). A frame
  with the head untracked while unrolling: closed at once; while rolling up: open again (TAB-9).
- **Cause (R).** `vr/TabletScroll.h` at db418f6: StepUnrolling returned false (close) on a let-go
  short of open, an untracked frame, or the hands back after a pull; StepHeld's roll-up took the
  share as `UnrollAmount(apart, base)` and set it to 1 on a let-go or an untracked frame.
- **The fix** (vr/TabletScroll.h): a new phase, RollingBack - the share goes down at the unroll's
  pace (`kTabletUnrollSeconds`, 0.35 s for a whole page) from where it is, the menus kept up so
  the page shows them as they were, and only at nothing the close (the menu key, nothing drawn
  after). Both grips pressed again (between the hands) or the free hand's grip pressed again (in
  the keeper's hand) take it up at the share shown (`RegrabBase`: the hands' distance now means
  that share). The free end taken: `RollUpShare` maps the palms' distance from where it was taken
  down to where the scroll began; with the palms already that close it rolls up by itself
  (`rollRangeLeast`, 4 cm). The hands brought together within one frame (fast at 30 Hz, or a hand
  that jumps as its tracking comes back) leave nothing: the last bit then rolls up by itself from
  at most 0.10 (`LastBitRollsBack`) - never drawn one frame and gone the next. The page stays in
  the keeper's hand while it rolls up there (`ScrollInKeepersHand`, vr/MenuPlace.h), and the
  holding hand's fingers stay behind it (`FingersHeldBehindPage` by place, not share). The free
  hand letting go: held, opening again at the same pace. A hand or the head untracked: kept as it
  is up to 0.5 s (`untrackedHoldSeconds`, the controller's pose hold's), then unrolling rolls up by
  itself and rolling up opens again. The B's open and close are unchanged (NEW-8).
- **Test.** tablet_roll_up_test: let go at 0.3, 0.6, 0.9; brought back 5 mm a frame; taken again
  after 1, 3, 5 frames; the right grip spammed every frame and every other frame; untracked for a
  frame, 0.3 s and past the hold while unrolling; untracked and let go while the free hand rolls
  it; the free end taken far out and as held now; the hands together within one frame, unrolled
  and held; the B unchanged - each at 90 Hz, 30 Hz and jittering 1/120..1/30 s. Red: 97 of 165
  checks against db418f6's header, 12 of 165 against this branch before `LastBitRollsBack`.
  Green: 165 of 165. tablet_scroll_test's checks of the old rule rewritten to the new one.
- **Log line.** "Tablet: rolling up by itself from S open - over T s, the menus kept up until it is
  rolled up", then "rolled up by itself in N frame(s) (T ms) - only now the menus' close sent" or
  "taken again at S open after N frame(s) of rolling up - on from there, no jump", 24 a session;
  the trace prints the share each frame.
- **Harness.** tablet-roll-up.txt - before (20261130-134355-slot2): let go at 0.65, "the scroll
  sends the menu key (the menus close)" in the same step, no roll-up line; taken again likewise,
  and the grip that would have taken it was the inventory's grab. After (20261130-134125-slot4):
  let go at 0.65, rolled up in 17 frames (0.23 s on the scroll's clock), the share down 0.04 a
  frame, the close after it; taken again at 0.41 after 7 frames, then kept by the weapon hand; the
  free end taken in the hand and brought back, the last 0.10 by itself in 3 frames; the grip
  spammed - taken again after 1-2 frames, rolled up in 16 frames; 0 of 2323 frames wrong. The
  line's milliseconds come from another clock than the scroll's (ControlsOut's `deltaSeconds`,
  the scroll the hand frame's `dtSeconds`): the same 17 frames of 0.04 read 63 ms in this run and
  242 ms in 20261130-121237-slot1 [R]; why the two differ in the harness is not traced.
  tablet-close-flash.txt and tablet-scroll.txt PASS after (see "Scenarios put right" below).
- **Changed for the player:** letting go short of open, or rolling it up, the page rolls up in
  about a third of a second instead of vanishing; grabbing it on the way takes it up where it is.

### TAB-6: a new box is moved before the pass that first draws it

- **The wrong frames.** A message, quantity box, Generic box or a book over the pages: its first
  frame at the game's place (the screen's middle, off the page's right edge) in the eye captured
  after the 2D pass, and the next frame in the other eye.
- **Cause (R).** JoinFaceMenus (`game/TabletMenu.cpp`) moved the box at Present, after that
  frame's 2D pass drew it where the game puts it.
- **The fix.** `game::MoveBoxesBeforePass`, called at the 2D pass's entry (`HudBeginRedirect`,
  camera/CameraHook.cpp - its line count kept): a box new over the page (`vr::MoveBoxAtPassEntry`:
  the tablet wanted at the last read, the boxes on the page, a box that moves, not moved yet) is
  moved onto the paper read there and then - in the frame the menus open too - or, with none read
  there while the last page may be held (TAB-1), the last one read. Present's read then finds it
  on the middle and leaves it. The page is read at the pass's entry only for a box to move.
- **The engine question, answered [R, eye series].** A root tile's x and y written at the pass's
  entry are drawn in that pass. tablet-box-first-frames.txt (a MessageBox at the mark, 24 frames
  of each eye): before (this branch without the move, 20261130-120845-slot1) the right eye's f04
  and the left eye's f05 show the box at the game's place, off the page, and the next frame on
  its middle; after (20261130-134401-slot1) the box's first frame in each eye (right f04, left
  f05) is on the page's middle. Strips: films-1130/tab/box-first-frames-before.png and
  -after.png.
- **Test.** tablet_box_pass_test (21 checks): a frame's order (update, first eye, pass entry,
  pass, second eye, Present) with one box, boxes made and answered every other frame, one answered
  and a new one made in the same frame, two in one frame, one made in a frame with no page read
  (held), one made in the frame the menus open, the tablet not wanted (nothing moved, nothing to
  put back). Red without the move at the pass's entry: 9 of 21 (27 eye pictures at the game's
  place over the flows). Green: 21 of 21.
- **Log line.** "Tablet: the Message box moved onto the page's middle before the 2D pass that
  draws it first", 12 a session, after the move's own line.
- **Left over (NEW-11).** The box's first frame in the eye captured after the pass shows it cut
  to the page's width: the quad that eye draws was set at the last Present, before the box joined
  the face; from the next frame its parts beyond the page's edges show (the after run's right eye,
  f04 to f05: two strips at the box's side edges, 6728 pixels; the left eye's first frame is
  whole). And NEW-10: every change on the page shows a frame earlier in that eye than in the other.

### MM-3: the game's cursor sprite stays hidden while the menu is up

- **The wrong frames.** With the menus alone on the controllers (Full VR off), the game's cursor
  sprite was hidden only on frames a laser was on a menu: each frame the beam was gone it showed
  again at its last place.
- **Cause (R).** `camera/hands/ControlsOut.cpp` (db418f6): `SetMenuCursorHidden((active ||
  (menuIsUp && laserVisible)) && !settingsOpen)`.
- **The fix.** `game::StepMenuCursorHidden` (game/MenuCursor.h): once a laser was on the menus,
  hidden until menu mode ends; Full VR and OBVR's own panel as before.
- **Test.** menu_cursor_test TestCursorLatch. Red: the old rule showed the sprite again for the 3
  frames the beam was gone.
- **Log line.** "Menu cursor: the beam gone with the menu up - the game's cursor kept hidden until
  the menu closes (it showed again on such frames before)", once a menu, 12 a session. Full VR off
  is not run in the harness; not seen in a run.

### TAB-14: the off hand lost - fixed before this round

`vr/HandDropoutLogic.h` (8fb14c7, 2026-11-29, after the audit at 3fca204) holds a lost
controller's last pose for 0.5 s before the hand mode reads the frame. menu_place_test
TestOffHandLost runs PlaceMenu over a 0.4 s and a 0.7 s loss at 90 and 30 Hz: in the hand on
every frame of the hold, the menus' panel after it, and without the hold none of the lost frames
in the hand (red).

### TAB-9: the controller part as TAB-14, the head's in the scroll

The controllers: the dropout hold above. The head: the scroll keeps its share up to 0.5 s
untracked (TAB-10); a head loss cannot be scripted in the harness, so this is unit-tested only.

### TAB-3: two close steps, two questions - not a flicker

[R] The walk's step (`camera/hands/LaserTargets.cpp`) takes the page read, the room panel's
(`camera/hands/ControlsOut.cpp`) the page placed in a hand. [D] On a close frame no page is read,
so neither is placed and the off hand's tracking on that frame changes nothing; they part only
when the frame before the close had the page read and not placed - the off hand lost past its
pose's hold - and then the menus were on the room's panel already: the panel fading them there is
their close where they are (P5). One step keyed on the page read, as the audit proposed, would cut
the menus off the panel at once. tablet_close_test TestTwoSteps pins both sequences. No code
changed.

### TAB-8: the B's book close - not a flicker

[R] `CloseBookByB` clicks the book's Exit at Present, after the frame's read; the quad set that
step is the book's face. [D] The next frame's eyes show the closing book through its own face,
where it fades; the frame after, the page's face (over the pages) or nothing (alone). Clicking at
the next frame's start would show the closing book through the next face a frame earlier, not
avoid a wrong frame. [R, harness] tablet-trace-book (20261130-120719-slot1): the B's close at
frame 1440 - closing, share 1, both eyes; 1441 share 0, no eyes, the overlay hidden; the fade's
10 frames kept out of the room; 0 frames wrong.

### TAB-11

Spec 4.5 now says 0.35 s (`vr::kTabletUnrollSeconds`) and describes the gesture's close as built.

### Scenarios put right, and what is not ours

- **tablet-scroll.txt and tablet-close-flash.txt** failed before and after alike (as they were at
  db418f6: 20261130-134812-slot2 and -134627-slot3 before, -121744-slot1 and -121941-slot1
  after): the free hand closed 34 cm from the holding palm, where the page's free end was before
  it was held at its middle (24.4, 17 cm), so the grip was the inventory's grab ("Inventory grab:
  the other hand closed on "Empty Canteen" ... - take 3") and the inventory closed by it. The free
  hand now closes 17 cm out. Then tablet-scroll PASSES after (20261130-135257-slot1: rolled to 0.10
  by the hands, the rest by itself in 3 frames; let go at 0.56, rolled up in 15 frames) and before
  (20261130-134551-slot2: the menus closed in the step the hands came together, nothing rolled).
  One after-run (20261130-134615-slot1) FAILED: the scroll's second open key went out and the game
  never opened the inventory ("menu 0" at the next two marks, no "a menu just opened"), so its
  roll-up ended as "the menus closed another way" with no close key to count; the rerun passed.
  The key's path is not this branch's; not traced further [G: a one-frame key the game missed].
  tablet-close-flash PASSES before (20261130-134504-slot3: the close sent in the step the hands
  came together) and after (20261130-134325-slot3: 1.00 to 0.10 with the hands, then 0.06, 0.02,
  the close; 0 of 1871 frames wrong). tablet-close-flash now runs the trace and rejects a wrong
  frame.
- **book-held-read.txt** (and tablet-trace-book's held-book lines) fail after
  (20261130-121857-slot2; the before-run was one of the dropped): "Held book: the book menu's click (its
  vtable +0x0C at 00A6B340) is 79A50620, not 00595FC0 - another mod's; a held book is not read by
  A". MenuQue sits on that slot (found by the bookhand-1130 session, which owns the held-book
  read): A on a held book has not opened it since 2bea841 - not OBNG, and not this branch's.

### Harness runs of this round

| Scenario | DLL | Result | Run |
|---|---|---|---|
| tablet-roll-up | after 2c051b5f | FAIL (the scenario: its hands at 0.34 m were fully open - held, not let go) | 20261130-114832-slot3 |
| tablet-trace-pages | after 2c051b5f | PASS | 20261130-114832-slot1 |
| tablet-trace-book | after 2d418b0f | FAIL (held-book click, not ours) | 20261130-120719-slot1 |
| tablet-roll-up | after 2d418b0f | FAIL (the free end jumped in one step - led to `LastBitRollsBack`) | 20261130-120715-slot2 |
| tablet-box-first-frames | after 2d418b0f | PASS (the box a frame at the game's place - the before picture) | 20261130-120845-slot1 |
| tablet-roll-up | after 2d418b0f | PASS | 20261130-121237-slot1 |
| tablet-pages | after 2d418b0f | PASS | 20261130-121523-slot3 |
| tablet-roll-up | before | dropped (plugin not named OBVR.dll) | 20261130-121523-slot1 |
| tablet-close | after 2d418b0f | PASS | 20261130-121730-slot3 |
| tablet-scroll | after 2d418b0f | FAIL (the free hand 34 cm out) | 20261130-121744-slot1 |
| book-held-read | after 2d418b0f | FAIL (held-book click) | 20261130-121857-slot2 |
| tablet-box-first-frames | TAB-6 build a3c76d0d | dropped (plugin not named OBVR.dll) | 20261130-121902-slot3 |
| tablet-close-flash | after 2d418b0f | FAIL (the free hand 34 cm out) | 20261130-121941-slot1 |
| tablet-message | after 2d418b0f | PASS | 20261130-122049-slot2 |
| tablet-gesture-held-start | after 2d418b0f | PASS | 20261130-122120-slot1 |
| tablet-walk-torch + trace | after 2d418b0f | PASS, 0 wrong | 20261130-122153-slot2 |
| tablet-sword + trace | after 2d418b0f | PASS, 0 wrong | 20261130-122234-slot1 |
| tablet-scroll | before | dropped (plugin not named OBVR.dll) | 20261130-122410-slot1 |
| tablet-close-flash | before | dropped (plugin not named OBVR.dll) | 20261130-122454-slot4 |
| book-held-read | before | dropped (plugin not named OBVR.dll) | 20261130-122622-slot1 |
| tablet-scroll, fixed | after 81fcfa7b | dropped (plugin not named OBVR.dll) | 20261130-123359-slot2 |
| tablet-box-first-frames | after 81fcfa7b | dropped (plugin not named OBVR.dll) | 20261130-123359-slot1 |
| tablet-close-flash, fixed | before | dropped (plugin not named OBVR.dll) | 20261130-123555-slot2 |
| tablet-close-flash, fixed | after 81fcfa7b | dropped (plugin not named OBVR.dll) | 20261130-123609-slot1 |
| tablet-scroll, fixed | before | dropped (plugin not named OBVR.dll) | 20261130-123739-slot2 |
| tablet-roll-up | after 81fcfa7b | dropped (plugin not named OBVR.dll) | 20261130-123749-slot1 |
| tablet-close-flash, fixed | after 574901d1 | dropped (plugin not named OBVR.dll) | 20261130-124909-slot1 |
| tablet-pages | after 574901d1 | dropped (plugin not named OBVR.dll) | 20261130-124909-slot2 |
| tablet-roll-up | after 574901d1 | PASS, 0 of 2323 wrong | 20261130-134125-slot4 |
| tablet-close-flash, fixed | after 574901d1 | PASS, 0 of 1871 wrong | 20261130-134325-slot3 |
| tablet-roll-up | before | FAIL (no roll-up: closed at once) | 20261130-134355-slot2 |
| tablet-box-first-frames | after 574901d1 | PASS (on the page from its first frame) | 20261130-134401-slot1 |
| tablet-close-flash, fixed | before | PASS (no roll-up: closed at once) | 20261130-134504-slot3 |
| tablet-scroll, fixed | before | PASS (no roll-up: closed at once) | 20261130-134551-slot2 |
| tablet-scroll, fixed | after 574901d1 | FAIL (the second open key did not open the inventory) | 20261130-134615-slot1 |
| tablet-close-flash as at db418f6 | before | FAIL (the free hand 34 cm out) | 20261130-134627-slot3 |
| tablet-scroll as at db418f6 | before | FAIL (the free hand 34 cm out) | 20261130-134812-slot2 |
| tablet-pages | after 574901d1 | PASS | 20261130-134910-slot3 |
| tablet-scroll, fixed | after 574901d1 | PASS (rerun) | 20261130-135257-slot1 |

No run showed geometry missing or popping, or an NPC frozen, in the frames looked at (the eye
pictures at the marks and the box's eye series).

### Decisions for Nadi

| ID | Options | Recommended | Cost, model |
|---|---|---|---|
| TAB-12 (Figure=beside: the figure's page goes and comes with each item info, the face changes width) | (a) as is - Figure=tab, the default and Nadi's setting, has none of it; (b) keep the figure's page and the width while an info shows, the figure's picture left out under the box the game draws there; (c) move the item info past the figure's page - the figure stays, the face grows while it shows | (a) while beside is not played; (b) if it is: no width change, the box over the figure's page as the game lays it | (b) small, Sonnet 5.5 medium; (c) medium, Opus 5.5 high (the game sets the info's place on each hover) |
| TAB-13 (the Esc menu over the pages: the tablet leaves the hand, the Esc menu and the pages on the room's panel, back with an unroll) | (a) as is (24.2): the Esc menu is a change of context, its own panel; back, the open's unroll (TAB-2 keeps that for a gap over 0.2 s); (b) the Esc menu carried on the tablet as a box over the page, the world paused - its Options, Load and Save still go to the room's panel; (c) the tablet left in the hand with the Esc menu on the room's panel beside it | (a): no wrong frame in the switch (one primed frame, then the panel), and the menus the Esc menu opens would leave the tablet anyway | (b) small-medium, Sonnet 5.5 high; (c) medium |
| NEW-7 (the gesture's end: the page from the hands' middle onto the keeping palm in one frame) | (a) as is; (b) glide the place over the unroll's time | (b) | small-medium, Sonnet 5.5 medium |
| NEW-8 (the B's close still vanishes) | (a) as is (24.2); (b) roll up on the B too, the menu key after it (the roll-up is built) | (b): the same rule both ways, the B opens it unrolling | small, Sonnet 5.5 medium |
| NEW-11 (a new box wider than the page cut to it for one frame in one eye) | (a) as is; (b) at the pass's entry, add the moved box's piece to the quad the second eye draws | (b) if Nadi sees it; it is a few pixels at each side for one frame | medium, Opus 5.5 high (the quad set twice a frame) |

## What flicker-hud-1130 fixed

Branch flicker-hud-1130, from test3-1128-win db418f6. Built on Linux; the unit suite is green
(357 of 357, plain and ASan/UBSan). Two harness runs (--no-steamvr, --parallel) show what was sent
to the overlays; nothing was seen in a headset, and the harness does not compose overlays.

### HUD-3: the overlays follow the view's fade a frame at a time

- **The wrong frames.** `HudHiddenByFade` hid the HUD layer, the hand HUD, the crosshair and the
  enemy bars whole when the compositor's fade reached 0.5 and showed them whole again below it:
  gone in one frame, back in one frame (seen: log:1689 at 1.00, log:1899 at 0.48; log:9650 at
  0.81, log:9757 at 0.48 of Nadi's 2026-11-28 Windows session).
- **Cause (R).** `vr/ScreenFade.h` `kHudHiddenFade = 0.5` and `camera/CameraHook.cpp`
  `MaybeSubmitOverlays` (`hudHidden = ... || HudHiddenByFade(viewFade)`), which gated all four
  overlays on a bool.
- **The gate.** `vr::HudFadeScale(fade)` = 1 - fade, 0 once less than one fade step (0.02) is
  left; `vr::HudFadedAlpha(alpha, scale)`. The scale comes from the value the compositor was last
  sent, so overlay and view move in the same frame. The scale is the overlay's opacity for the
  HUD layer (`HudLayer::Submit`), the crosshair (`CrosshairLayer::Submit`), the hand HUD quads (their
  own alpha times the scale) and the enemy bars (`StepEnemyHealthBars`). The opacity goes to the
  compositor before the overlay is shown (`vr/OverlayAlpha.h` `StepOverlayAlpha`, sent only when it
  changes). Death still hides at once (`hiddenForDeath`, not a fade).
- **Test.** `tests/HudFadeTest.cpp` (hud_fade_test), frame by frame through `StepScreenFade`: a
  load's fade-in at 90 and at 30 frames a second, a script's fade out and in, uneven frames
  (8 to 58 ms), a fade turned round in the middle (0.5 crossed four times), a one-frame gap in the
  faders' reading, a menu up mid-fade. Three checks per run: no frame cuts the overlays by more
  than the fade moved, every frame they hold what the fade leaves, up whenever the view is not
  black. `hud_fade_test --old-rule` runs the same checks on the old rule and lists the frames it
  fails. Red on the old rule: 21 of 43 checks fail (a load's fade-in: frame 55 at fade 0.49 cut
  from 0 to 1, frames 11-98 hidden or at the wrong opacity; a script's fade: frames 35 and 115 cut;
  the turned-round fade: 4 cut frames at 25, 55, 76, 136). Green after: 0 of 43.
- **Log lines.** "Hud: fading with the view (the view's fade F, the overlays at S)" and "Hud: back
  at full light, the view's fade lifted", 16 lines a session (`camera/HudFadeTrace.cpp`
  `SayHudFade`). With `[Debug] HudTileProbe=1` a line for every frame a fade is on, at most 1200 a
  session: "Hud fade trace: frame N fade F scale S world W | hud U a=A | hand HUD Q quads a=A |
  crosshair U a=A | enemy bars Q a=A". Run it through a load (tools/hand-scripts/hud-tiles-load.txt
  sets the switch; load-loop.txt with `ini Debug HudTileProbe=1` shows ramps).
- **Harness, before and after** (load-loop.txt plus that line, slot runs 20261130-12xxxx):
  before (DLL bafb602 copied as OBVR.dll, one OBVR in the slot, digest 138cd776; run
  load-loop-hud/20261130-134401-slot4), the second load: "Hud: hidden while the view is faded dark
  (the view's fade 0.88)" ... "Hud: back, the view's fade lifted (the view's fade 0.47)", and the
  same at 0.92/0.49 and 0.94/0.49 in the next two - the pop of Nadi's log (0.81/0.48). After: frames 1318-1337 of the same load, one line
  each: fade 0.869 scale 0.131 hud a=0.131; 0.835/0.165; 0.739/0.261; ... 0.514/0.486;
  0.469/0.531 (the frame the old rule popped the HUD in); ... 0.051/0.949; 0.005/0.995; 0.000/1.000,
  with the HUD layer, the hand HUD quads and the crosshair at that alpha in every frame and no frame
  step larger than the fade's own.
- **What is not proven.** That the compositor draws an overlay at alpha 1 - fade over the faded
  view as intended (the old code's comment says the overlays stay over the black; the new
  behaviour assumes alpha applies to the overlay as for the hand HUD's compass, which already
  fades that way). A --no-steamvr harness run does not show overlays; the trace shows what was
  sent, not what the compositor composed.

### HO-8: CanvasOverlay::Show takes the alpha

- `Show(..., widthMetres, alpha, ...)` gives the alpha before `ShowOverlay`. Every user: stow
  spot (near: the near alpha; placing: 1), holster sign (the sign's alpha), place circles near
  (`nearAlpha[i]`) and in the fit window (1), enemy bars (their alpha times the fade scale), hint
  sign, shake sign, menu-hold ring, fit panel, quick-menu and spell ring (1 each; they never set
  another alpha). `EndHolsterNear` still sets 1 on the circles as it ends.
- **Not changed.** Place circles still hide at once when the head is not valid
  (`HolsterNear.cpp`); the head being invalid is a tracking loss, not a transition.
- **What is not proven.** That the compositor ever composed between the old Show and SetAlpha (G);
  the new order costs nothing and removes the possibility. No test (the order is two calls in one
  function; the opacity step itself is `hud_fade_test`'s "opacity is sent when it changes").

### HUD-4: a hand HUD frame that cannot submit

- `HandHudLayer::Submit` holds the quads for up to 5 frames of failed hand-overs (Vulkan context,
  bracket) and then hides them (`vr::StepOverlayHold`). Hiding at the first failed frame would blink
  a one-frame hiccup, which is worse than holding it; holding for good leaves a frozen sky compass.
  The line "Hand HUD: no picture could be handed over for 6 frames - the quads are hidden until one
  can" is said once per run of failures.
- Test: `hud_fade_test` "A frame that cannot submit holds the quads a few frames" (green; the
  failure path itself was not forced in a harness run).

### HUD-1: the layer cleared by a blit

- `HudLayer::BeginCapture` clears the layer with `StretchRect` from a 4x4 transparent render target
  (`ClearByBlit`), as the eyes are blacked out (`EyeMirror::BlackOut`); when that cannot be made it
  fills as before and says so once ("Hud: the layer could not be cleared by a blit - it is filled
  instead").
- **Not proven.** That the layer is affected as the eyes were (D). Only a compositor capture of a
  frame whose 2D pass draws nothing, before and after, would show it. No test is possible without a
  device.

### HO-7: the spell orb's model made before the orb shows

- `vr::SpellOrbFor` now says `prepare` from half the tap time held (`kSpellOrbPrepareShare`) while
  the cast control is held, and in every frame the orb shows; `game::PrepareOrb` makes the copy on
  the bone, culled, so the frame the orb first shows loads nothing. A quick tap never makes it.
- **Not changed, on purpose.** "Lingers 2 frames after the release": the code hides at once when
  the charge says not shown (`WantSpellOrb(false)`); the two frames are the lapse that holds the
  orb when a frame brings no want at all (`kLapseFrames`), one grace frame in a steady stream
  (R, D). Whether the stepping order makes a release show one extra frame is not known (G). "Vanishes
  with no fade": the orb goes at the release by design (spec: the spell itself flies); a fade would
  change what the player sees - Nadi's decision.
- Test: `tests/SpellChargeTest.cpp` `TestOrbPrepared`, frame by frame from the press (green).
  Red before: the test does not compile without the `prepare` field. Not filmed: the model load
  is a hitch, not a wrong picture, and a film under load could not show it; the load time itself
  was not measured.

### HUD-2: left open, for Nadi

A menu that opens during a fade sends the compositor a fade of 0 (`StepScreenFade`, `worldFrame`
false), so the view jumps to full light and back. Keeping the fade over a menu is not a plain
removal of wrong frames: a script fade to black with a message box on top would hide the box under
black, and a loading menu must show. Options: (a) leave it as it is, (b) keep the fade over every
menu but the loading one and let the fade finish, (c) ease the fade out over a short time on a
menu frame. Recommendation: (b), medium cost (a pure rule in `StepScreenFade` plus its frame tests;
the risk is a message box under black, so also lift the fade when the menu is not a loading menu
and the fader's opacity stands at 1 for more than a second). Not built.
