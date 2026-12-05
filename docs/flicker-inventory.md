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
| DIS-1 | After a load a cut corpse shows whole for 1 s, then the part pops off. | P1, P6 | R: `game/DismemberLogic.h:499` kRedoAfterSeconds 1.0 | **Not seen at loads**: all 15 redos of the session are logged during the loading screen, before "Load: the load is done" (log:1545-1567 < log:1606; log:7509-7537 < the second load's end at log:7616). A cell entered without a load screen is not in the log. | S3 | Hide the part's shapes until the redo. Medium. | **Fixed** (flicker-render-1130, see below): made again the first frame the part's joint is in the Havok world; two in-play redos found in Nadi's log of 2026-11-29 |
| DIS-2 | Gear put on a cut corpse waits up to 0.5 s for its re-point. | P4, P6 | R: `game/DismemberLogic.h:473` | rare | S3 | Catch the shape the frame it appears. Medium. | Open: never seen - no rescan found a shape drawn after a cut in the three logs of 2026-11-28/29 (see below) |
| DR-1 / SP-1 | With dynamic resolution under 1, a dual-pass or menu frame shows the world shrunk into a corner. | P4, eyes | R: `render/DynamicResolution.cpp:103-111` port without `IsSinglePassFrame`, crop `:113-119` with it | `DynamicResolution` defaults to 0 | S3 (S1 if on) | One scale decision a frame read by port, eyes and crop. Medium. | **Fixed** (flicker-render-1130, see below), with the single-pass crops' own error found on the way; the sharpness step at a path switch is a decision |
| DR-2 | The scale steps by up to an eighth in a frame. | P5 | R | only when on | S3 | Smaller steps down. Small. | **Fixed** (flicker-render-1130, see below): a 32nd a frame while on time |
| SP-2 | Path switch differences A6 (near objects culled on the single pass only), A3 (blur across the seam; a texture of another size). | P4 | R (spec) | at menus | S3 | See single-pass-stereo-spec A3/A6. | No switch difference (flicker-render-1130, see below): A6 culls the same on both paths, A3's blur falls outside both crops; a texture of another size now said, its fallback open |
| SP-5 | Path switches logged on change and every 3000 frames only. | verif. | R | - | S0 | Per-frame line at a mark. | **Fixed** (flicker-render-1130, see below): `[Debug] StereoPathTrace` |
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
| NEW-4 | SteamVR's interleaved reprojection: 54 "Compositor: SteamVR shows every frame twice" lines in the session. A doubled-frame judder, not a state change; performance, not this list. R. | - | Not a state change. **2026-12-03:** part of what showed was OBVR's - the late pose wait predicted the head and the hands to the wrong moment (11 ms short at full rate, 22 to 33 ms at half rate on the Dream Air, flipping by a period from frame to frame); the compositor puts the head right, not the hands: the arms flickered in heavy scenes. Fixed on arms-judder-1203 (docs/late-pose-wait.md, "2026-12-03"). The doubled frame itself stays: performance |
| NEW-5 | The free end taken on a page held at its middle (spec 24.4): the roll-up's share started from where the scroll began, so with the palms about as close as together (the free end is half the page's width from the holding palm) it read nothing - the page gone at the grab, closed the next frame; taken further out it jumped too (tablet_scroll_test had 1 to 0.64). R: `vr/TabletScroll.h` StepHeld at db418f6; D the geometry. | S2 | **Fixed** with TAB-10 (flicker-tab-1130) |
| NEW-6 | The free hand letting go while it rolls the page up: the page fully open again in one frame (`amount = 1`). R: `vr/TabletScroll.h` StepHeld at db418f6. | S2 | **Fixed** with TAB-10: it opens again at the unroll's pace |
| NEW-7 | The gesture's end, fully open and one hand let go: the page moves from the hands' middle onto the keeping palm in one frame - half its width, 17 cm (PlaceBetweenHands, then PlaceTablet's middle on the palm, spec 24.4). R; D the distance. | S2 | Open: glide the place over the unroll's time. Small-medium; touches the hold Nadi asked for ("in der Hand") - decision |
| NEW-8 | The left B's close: the page goes with the menu key in one frame (24.2); since 2026-11-30 the gesture's close rolls up, the B's does not. R. | S3 | Decision: roll it up on the B too (the B opens it unrolling by time) - small now, the roll-up is built |
| NEW-9 | The engine shows the game's cursor sprite again by itself ("Menu cursor: the engine showed the sprite again since the last frame", OBVR.log of 2026-11-28 line 320, .prev line 302; said once a session). If that happens before a menu's 2D pass, that frame's layer has the sprite - on the tablet's first eye too. R the line; G how often and on which frames. | S3? | Open: say each re-show (bounded, with the menu) and look in a run; out of the tablet's code (game/MenuType.cpp) |
| NEW-10 | Every change on the tablet's page (a box, a page turn, the cursor) shows in the eye captured after the 2D pass one frame before the other, which draws the layer as the last pass left it. | R: the eye series of tablet-box-first-frames (2026-11-30): the box in the right eye from f04, in the left from f05, both on the page; `camera/CameraHook.cpp` captures the first eye before the 2D pass | S2 | Open, not this round's: capture the first eye after the pass, or run the pass before both captures (the render order). Medium-large, Opus 5.5 high: the render path and the pass's cost |
| NEW-11 | A new box wider than the page (a message, the tutorial's help) is cut to the page's width for its first frame in the eye captured after the 2D pass; from the next frame its parts beyond the page's edges show. | R: the eye series of tablet-box-first-frames after TAB-6's fix (2026-11-30, 20261130-134401-slot1): the right eye's f04 to f05 differ in two strips at the box's side edges; the quad that eye draws was set at the last Present, before the box joined the face | S3 | Open, decision (see "Decisions for Nadi"): add the moved box's piece to the quad at the pass's entry. Medium, Opus 5.5 high |
| NEW-12 | A stripe of a texture or a colour across the top of the view for a few frames on entering The Count's Arms (Anvil, AnvilTheCountsArms 000308D1) by its door, then all well (Nadi's Windows headset run 2026-12-05, once; OBVR.log of that run kept in OBVR-run-logs/2026-12-05-runs/inn-flicker with his quicksave). Not reproduced without SteamVR: inn-load-flicker.txt (coc out and in twice, the right eye filmed: the fade-in clean frame by frame, no band at the top) and inn-quickload-hud.txt (the save loaded from the console twice, per-frame view and HUD fade traces: nothing in the top of the picture to explain it). Read in his log: the culler left one object out after the change that its own test saw (OBNG, up to 2 frames), and one worldless frame bridged with the held pair as the load's black let go - neither a band. Unverified guesses: the compositor's reprojection of the first late frames after the load (the stand-in cannot show it), or the left eye only (the film is the right eye). Seen beside it, not his: after a console `load` the load's black lifts while the game's own fader rises to black - the world at a third of its light for about three frames, then black, then the fade-in (inn-quickload-hud 20261205-144426, frames 1145-1155). | S3 | Open: needs a second sighting (which eye, does it move with the head, which door) or a run with SteamVR. **Probe (branch load-edge-probe):** `[Debug] LoadEdgeProbe=N` in OBVR.ini (N loads kept, at most 8, 0 off) films both eyes and the HUD layer 256 wide for the 45 frames after every load into `OBVR-LoadEdge\<slot>-L/-R/-H-NNNN.bmp` beside Oblivion.exe and writes a "Load edge:" line a frame (the view's fade, the HUD's, the compositor's presents, drops and reprojection); with it on in a play session, the next sighting brings the frames - send the OBVR.log and the folder's slot named in the "Load edge: load N (slot S)" line nearest the sighting. Not yet checked in a run. |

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


## LOAD-BLACK (2026-12-03): the loading screen's black over the whole view

Nadi in the headset, Windows, real SteamVR, DLL b04f7ae5 (main 84b2b53c): "der schwarze screen
nach dem laden füllt nicht die komplette vr sicht. mehr schwarz". Log:
`artifacts/win-run-1203/OBVR.log` (not in Git).

- **Which black (R, log).** An in-game load (a door, a wait, coc) shows no loading art in the
  headset: the held eyes are blacked out behind the loading screen (`[Render] LoadingBlack`,
  `camera::HeldLoadingBlackWanted`; log:5251, 5343 and 7769 "the held eyes blacked out behind a
  loading screen"), the 2D layer stays hidden while a game loads. That black is the "black
  screen". The game's fade from black after it went to the compositor and covered the view
  already (`vr/ScreenFade.h`, "Screen fade: the view black with the game's fade").
- **Cause (R, code; D for what SteamVR shows).** The black was only a picture: the held pair,
  overwritten black (`EyeMirror::BlackOut`) and submitted with `m_heldPose`, the pose of the last
  world frame (`render/HeadsetRenderer.cpp` `SubmitHeldEyes`). A posed picture is reprojected by
  the compositor to where that pose looked, so it stays put in the room: as the head turns during
  the load, its edge comes into view and the compositor's background shows beyond it. When the load
  stalls the game's thread the compositor fades its grid in, OBVR's dark dome in its place (grid
  alpha 0.91 one second into the first load, log:1631), around the frozen black picture. That is
  "does not fill the whole view" (derived: not seen on a compositor capture).
- **Second, smaller (R, log).** The first frame after the loading screen closes the engine is still
  in menu mode with nothing on the stack; the world is drawn and the fader is kept out of its 2D,
  but the view's fade was only sent on frames without menu mode, so that one frame showed the
  world and the HUD at full light before the black (log:1684-1803: "OpenVR overlays shown ...
  obvr.hud" one frame, "the view black with the game's fade" the next). Reproduced in the harness
  (20261203-153330-slot3, the old DLL: "obvr.hud" shown after "the load is done", the fade a frame
  later).
- **Fix.** The load's black is the compositor's fade as well: while the held eyes are black for a
  load (`vr::HeldPairBlackAfter`: blacked this frame or held black since), `StepScreenFade` sends
  alpha 1 - the view, not a picture, so wherever the head turns and whether or not frames come
  (read: Valve's SteamVR_LoadLevel.cs fades the foreground black and then cuts to the grid with the
  black staying). It is kept until the world is shown again and then lifts over at least
  `kLoadBlackLiftSeconds` (0.25 s; a long first frame counts as 0.05 s), the game's fader winning
  when darker - no snap from black to the half-faded world (0.45 at the door's load, log:5366).
  Independent of `[Look] FadesInView` (that switch is the game's faders'). And
  `vr::ViewFadeWorldFrame`: a frame with the world shown, no load and menu mode with nothing on top
  counts as the world's, so the fader's fade is sent on the first frame after a load. The fade is
  stepped once a frame before the eyes go out (`camera/ViewFade.cpp`, out of CameraHook.cpp; the
  overlays read `ViewFadeNow` for HUD-3).
- **Log.** "Render: the held eyes blacked out behind a loading screen (frame N) - ...; the whole
  view black with the compositor's fade" and "Screen fade: the load's black let go (frame N) - the
  world shown again, the view lifts over at least 0.25 s", 12 lines a session; with `[Debug]
  LoadTrace` "View fade trace: frame N - held, held black, loading, menu mode, top, world's, faders,
  the load's black, the compositor" on every frame something is decided, 600 a session.
- **Tests.** screen_fade_test: `TestHeldPairBlack`, `TestWorldFrame`, `TestLoadingBlack`,
  `TestDoorLoad` (the door's load of the log frame by frame: black from the loading screen's first
  frame to the bridged frame after it, no frame lifting faster than the rate, one clear),
  `TestMenuLoadFirstFrame` (the frame after a main-menu load black with the fader),
  `TestPauseMenuUnchanged`. Red on the old rule: 13 failing checks; green after: 57 of 57.
  hud_fade_test unchanged (0 of 43 failed).
- **Harness (Linux, headless, `--no-steamvr`, load-black-view.txt).** Old DLL (main,
  20261203-153330-slot3): no compositor fade during either coc load (the black only in the held
  picture), and after the main menu's load "obvr.hud" shown on the frame after "the load is done",
  the fade a frame later. New (20261203-154706-slot3, PASS): per the "View fade trace", the
  compositor at 1.00 from the loading screen's first frame through the bridged black pair to the
  first world frame - frames 1199-1320 (122 frames) and 1798-1930 (133) - then the game's fade,
  the clear sent once; the main menu's load sent 1.00 on frame 348, the first after it (menu mode,
  nothing on top). The largest step down in a frame, 0.15, is the game's own fader (0.71 to 0.56),
  not the lift. The eye pictures are the same in both runs (black at l1c and l1d, the world at
  arrived1): what changed is the compositor's, which the stand-in does not draw.
- **Only the headset shows** whether the compositor's fade at 1 indeed covers the whole view in
  both eyes during a load (and its grid, the dark dome, during a stall), and that turning the head
  during a load shows no edge. The stand-in runtime draws no fade; the harness shows the decisions
  per frame only. The dark dome is now black during in-game loads too (it showed only around the
  black picture's edge before); a load from the main menu keeps its loading art (flat picture, no
  held pair, no load black).

## LOAD-RIM (2026-12-04): the world at the rim of the black after a load

Nadi in the headset, Windows, Pimax Dream Air, SteamVR branch "previous", DLL from main 10270636
or later: "NACH dem Ladebild wo wir ein paar sekunden schwarz rendern ganz aussen am rand noch das
Spiel zu sehen (Punkt 3) für wenige pixel". The black meant is the game's own fade from black after
a load (log of 2026-12-03 22:18, `OBVR.log` line 858: "Screen fade: the view black with the game's
fade (the faders at 0.00 0.00 1.00)", back at line 1179), not the load's held black.

- **Cause (R for what was handed over; D for how the driver shows it).** That black was only the
  compositor's fade (`IVRCompositor::FadeToColor`, alpha 1): the fresh eye pairs went out with the
  world in them at full light. The Dream Air runs in direct mode (vrcompositor.txt 2026-12-03 22:17:
  "Headset is using direct mode"; Pimax's `driver_aapvr.dll` exports `IVRDriverDirectModeComponent_009`):
  the driver composes and warps the layers itself, and a driver layer is a texture, its bounds and its
  pose, nothing else (`openvr_driver.h` `SubmitLayerPerEye_t`) - so the fade cannot ride on the world's
  layer, and where the driver's warp reaches past it the world's own pixels show. How the driver
  places the fade is closed code and not read; read is that the picture handed over held the world.
- **Fix.** A fresh stereo pair carries the fade itself (`vr::kWholeFade`, `vr::DressFreshPair`,
  `HeadsetRenderer::DressFreshPair`): at a whole black it is blacked out (`EyeMirror::BlackOut`, the
  blit the load's black uses), below it darkened by the fade's alpha through the menu shade's pass
  with a black tone (`lrp` towards black: the picture times 1 - alpha). At a whole black the
  compositor's fade is sent too (black over black, and it covers a frame the picture could not be
  faded on); below it only the picture fades, so nothing darkens twice. Only where the renderer can
  (`HeadsetRenderer::CanFadePicture`: two eyes into the mirror, the shade's pass not refused) and the
  pair has no shade of its own (a menu's sepia, death's grey): everywhere else the compositor's fade as
  before - the held black pair of a load keeps it, since it reaches past the pinned picture's edge.
  The overlays fade with the darker of the two (`ViewFadeNow`).
- **Log.** "Screen fade: the view black with the game's fade (...) - in the eye pictures too,
  nothing of the world in them"; with `[Debug] LoadTrace` the trace rows carry "the picture".
- **Tests.** screen_fade_test: `TestPictureFade`, `TestPictureFadeDoorLoad`, `TestDressFreshPair`
  (25 new checks); all 82 pass.
- **The frame after a load's screen.** The harness found the first world frame after a load, still
  in menu mode with nothing on the stack, dressed with the live pause menu's sepia (frames 346 and
  1301 of the first after-run): a shaded pair, so the fade first stayed the compositor's there. A
  whole black now wins over a shade (`vr::DressFreshPair`, `ScreenFadeInput::pictureShaded`); a
  partial fade on a shaded pair keeps the shade and the compositor's fade, as before.
- **Harness (Windows, `-NoSteamVR`, `load-black-view.txt`, 2026-12-04).** Before (OBVR.dll
  479c1a4d = main 5dfe20f4, run 20261204-120659, FAIL only on the new expect line): 30 world frames
  with the game's fader at 1.00, the compositor at 1.00 and nothing in the pictures - the world at
  full light handed over under the fade. After (OBVR.dll c91f0825, run 20261204-121103, PASS): every
  fresh world frame at the fader's 1.00 has the picture at 1.00 too (12 frames; the other 18 at 1.00
  are the held black pairs of the two coc loads, black already), "the eye pictures black too" at
  frames 347, 1313 and 2010, and while the game's fader lifts the picture carries it with the
  compositor at 0.00 (e.g. 0.42, 0.34 ... 0.11). The eye dumps at the marks land outside the fade
  (the lift takes about 15 frames after a coc load), so they show no difference; the trace rows are
  the evidence.
- **Cost.** A whole black is one blit per eye from a 16x16 black surface. A partial fade is the menu
  shade's pass (a copy aside and a full-eye draw per eye), only on the frames the game's fader is
  between 0 and 1 - after a load and during the scripted fades.
- **Cost, measured (Windows harness, `-NoSteamVR`, `perf-picture-fade.txt`, 2026-12-04, run
  20261204-123555, capture OBVR-performance-2026-12-04_12-37-08-1).** The profiler's
  `picture_black` and `picture_shade` spans (render/HeadsetRenderer.cpp `DressFreshPair`), three coc
  loads at the Dream Air's 4036x3376 an eye, 72 Hz: 12 blacked-out pairs and 54 darkened ones, so
  about 4 black frames and 18 darkened frames a load (a quarter second at 72 Hz). CPU: the black
  0.0024 ms mean (max 0.0034), the shade 0.046 ms mean (p95 0.057, max 0.081) - well under a tenth
  of a millisecond, on those frames only. GPU: every D3D9 timestamp of that capture came back
  with start equal to end - OBVR issued them with D3DISSUE_BEGIN (performance-spec.md, "The zero
  GPU spans", fixed the same day).
- **GPU cost, measured after the timestamp fix** (run 20261204-125839, capture
  OBVR-performance-2026-12-04_12-59-53-1, RTX 4090, the same scenario): `picture_black` 0.12 ms
  mean (median 0.07, max 0.45) on 12 frames; `picture_shade` 1.27 ms mean, median 1.77, p95 2.43,
  max 3.34 ms on 51 frames - against a scene pass of 2.95 ms mean in the same capture. The shade
  is the expensive one: for about 17 frames after every load it adds close to 2 ms of GPU work a
  frame at the Dream Air's resolution. The guess before the fix (a few tenths of a millisecond)
  was wrong by a factor of about five.
- **The darkening made cheaper (2026-12-04).** A shade with a black tone only darkens
  (render/MenuShade.h `ShadeOnlyDarkens`): the sepia shader's lrp towards black is the picture
  times 1 - alpha, which a black quad blended ZERO / INVSRCALPHA over each eye gives without the
  copy aside (render/EyeMirrorDarken.cpp `EyeMirror::DarkenEyes`, colour channels only so the
  picture's alpha stays). The fade sends exactly such a shade; a menu's sepia keeps the shader.
  A/B on the same build, the darkening switched off for "before" (OBVR.dll 0b31108c) and on for
  "after" (c1f23f57), `perf-picture-fade.txt` alternating before, after, after, before (captures
  2026-12-04 13-10-48, 13-12-10, 13-13-58, 13-15-19), `picture_shade` pass_index 1:

  | | frames | mean | median | p95 | max |
  |---|---:|---:|---:|---:|---:|
  | before (copy + sepia shader) | 85 | 1.42 ms | 1.78 ms | 3.67 ms | 5.88 ms |
  | after (blended black quad) | 99 | 0.71 ms | 0.22 ms | 2.92 ms | 5.08 ms |

  Single runs scatter widely (the after runs' medians 0.22 and 1.18 ms, the black blit's median
  0.48 to 0.66 ms for the same work), so only the pooled numbers carry: the mean halved, the worst
  frame barely moved. Why a run's spans scatter so (the GPU's clocks at the stand-in's light
  load are the suspect) is unverified. The picture itself is not compared pixel for pixel: the
  harness's eye dumps land outside the quarter second of the lift; the equality is the
  arithmetic above.
- **Open.** The headset alone shows the rim gone; the stand-in runtime draws no driver warp.
