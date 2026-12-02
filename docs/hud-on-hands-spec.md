# HUD on the hands: feasibility and plan (2026-09-29, not built)

Goal (tester's words, paraphrased):

- **Left hand:** health, magicka, fatigue and the equipped spell.
- **Right hand:** everything else from the HUD.
- **The compass moves into the sky.** It sits above the normal field of view when the head looks straight ahead. When the player looks up ("towards the sun"), it fades in slowly.
- **Every element has its own opacity** and is configurable.
- **Mod compatibility stays:** UI mods such as DarNified UI and NorthernUI must keep working.
- **Dialogue stays as it is**, with two changes:
  - the dialogue panel recentres once on the NPC when a conversation opens;
  - the panel's size is adjustable, default 80 %.

This file is a feasibility analysis. Nothing in it is built.

## 1. What exists today (read from the code)

**The whole interface is one texture.**
- "Route B" redirects Oblivion's interface pass into an OBVR-owned render target (`src/render/HudLayer.cpp:92-98`, `src/render/InterfaceRenderHook.cpp:1932-1968`, bracketed in `CameraHook.cpp` by `BeginCapture` and `HudEndRedirect`).
- HUDMainMenu, HUDInfo, HUDReticle, the subtitles and the menus all land in that one texture. It is shown as a single OpenVR overlay, `obvr.hud`.
- Its placement modes are head, room, or a wrist (`HudLayer.cpp:285-428`).

**The wrist placement already exists.**
- `WristHud` and `WristMenu` in `[Hands]` hang the whole HUD picture on one wrist (`HudLayer::SetWristPlacement`; `docs/hand-tracked-mode.md:127-139`).
- Both default to off, because a headset run found them awkward.
- This moves the whole picture, not single elements.

**Taking one element out of the texture is already proven, by the crosshair.**
- `CrosshairLayer::TakeFromHud` (`src/render/CrosshairLayer.cpp:81-137`) works in two steps:
  1. it StretchRects a rectangle out of the HUD capture into its own texture;
  2. it ColorFills that rectangle transparent in the HUD, so the crosshair is not drawn twice.
- The crosshair is then hung ahead of the right controller (`CrosshairLayer::SetHandPlacement`).
- This is exactly the operation every hand element needs.

**The rest of the pieces:**
- **Per-overlay opacity:** `OpenVRBackend::SetOverlayAlpha` (`OpenVRBackend.h:297`) and `SetOverlayTextureBounds` (`:306`).
- **Tiles:**
  - OBVR knows the tile name, parent and render-node offsets (`GameAddresses.h:651-657`) and the HUD menu ids (`MenuType.h:46-53`).
  - It can write a tile's visible and alpha traits (`SetHudReticleEnabled`, `CrosshairTarget.cpp:136-201`).
  - It does **not** yet walk HUDMainMenu's child tiles or read their positions.
- **Game values:** fatigue is read through the actor-value getter (`PlayerTeleport.cpp:212-224`), and the equipped weapon form is read (`MeleeHits.cpp:251`). Health, magicka and the equipped spell are not read yet.
- **Dialogue:** the dialogue panel uses the shared `HudLayer` room anchor. It is taken when the layer appears and retaken on recenter or after a drift of more than 2 m. Nothing aims it at the NPC. `MenuScale` only affects the flat cinema path (`EyeMirror.cpp:322`).

**OpenVR limits:**
- `k_unMaxOverlayCount = 128` (openvr_capi.h, https://github.com/ValveSoftware/openvr/blob/09240643/headers/openvr_capi.h).
- About 8 extra overlays for the hand elements is well inside that limit.

## 2. The three ways to get single elements

| Route | How | UI mods | Look | Effort |
|---|---|---|---|---|
| A. Fixed crop rectangles | Cut fixed pixel rectangles out of the HUD capture, the way the crosshair does | Break: DarNified UI and others move the elements | The game's own, mods' own | Small |
| **B. Crop rectangles found from the tiles** | Walk HUDMainMenu's tile tree each time the layout changes. Read each element's x, y, width and height traits, and crop exactly that rectangle | Keep working **if** the mod keeps the vanilla tile names (to verify) | The game's own, mods' own | Medium |
| C. Draw our own widgets | Read health, magicka, fatigue, spell and so on from the game, and draw OBVR's own bars and icons | Independent of every UI mod | OBVR's look, not the mod's | Large (every element redrawn, icons loaded) |

**Recommendation: B, with A as the fallback.**
- Every element is cut from the picture the game (or the UI mod) already drew, so a UI mod's look carries over to the hands.
- The rectangles come from the tile tree, so a moved element is still found.
- Where a mod renamed a tile, an INI rectangle (A) can be set for that element.
- An element that is found neither way stays in the main HUD panel, where it is today. Nothing gets lost.
- C stays open for single elements where cropping looks poor, for example bars that are too thin to read on a hand.

**What B stands on (to verify, step 1 below):**
- that the vanilla `hud_main_menu.xml` tiles have stable names for the bars, the compass, the icons and the active effects;
- that DarNified UI and NorthernUI keep those names;
- that the tile's x, y, width and height traits give the rectangle on screen in capture pixels.

The vanilla file is packed in `Oblivion - Misc.bsa` (no loose `Data\menus` on this install). I have not read its tile names; step 1 logs them from the running game instead.

NorthernUI rewrites parts of HUDMainMenu, for example the compass icon alpha (https://github.com/DavidJCobb/NorthernUI/commit/aaaa8c10e8704ab04d1a8e07b27e824dcd820cb1). Its names have to be checked in the same step.

## 3. The layout

**Left hand, above the back of the hand, like a watch face tilted towards the eyes:**
- health, magicka and fatigue bars;
- the equipped spell icon.

**Right hand, same kind of panel:**
- the equipped weapon icon, arrows, and weapon condition;
- the active effects;
- the enemy health bar;
- the sneak eye.

**Subtitles and messages** do not go on a hand. The tester decided this on 2026-09-29:

- **Placement:**
  - Messages (top left in vanilla) show at the top centre of the view.
  - Subtitles show at the bottom centre of the view.
- **They always follow the current view.** Each one is placed in the middle of the headset's view at the moment it appears, not at the room anchor. Once the player has turned away from the recenter point, a room anchor would put them somewhere else entirely.
- **Proposal:** a message stays where it appeared while it is shown, rather than being locked to the head. A head-locked text makes some people sick. `HudTextFollow` could offer "where it appeared" or "locked to the head".
- **Glides after the head (built 2026-10-28, Nadi: "go b"; headset open).** Before, a row turned more than `ViewFollowDegrees` (30) away jumped back to the middle in one frame. Now it glides: `vr::StepViewAnchor` turns its heading and moves its place a share `dt / (ViewFollowSeconds + dt)` of the way each frame, level, until within `kViewSettledDegrees` (2) of the head's heading, where it stands again. Defaults `ViewFollowDegrees=20`, `ViewFollowSeconds=0.4` (about a second from 40 degrees off; both first guesses), `ViewFollowSeconds=0` jumps as before; the settings menu has "Text follow time". Meta's design guide asks for this rather than head-locked text: "Anchor information and digital content to a space, or loosely follow the user using smoothing animation" (https://developers.meta.com/vr/design/mr-design-guideline/), and its VRC.Quest.Functional.10 calls head-locked menus and status information "generally uncomfortable". hand_hud_test covers it (appears at once, under the threshold stays, glides a little a frame, settles and stands, a small turn after leaves it, the place glides level, straight up and no time held, dropped mid-glide, a half turn, 0 seconds jumps, locked every frame). Not run in the harness: the quads need a head pose and the overlays a headset.
- **The rows follow the view's pitch too (built 2026-11-28, Nadi in the headset: the notices, e.g. Basic Primary Needs' "you drink water", could not be read looking down; headset open).** Read in the code before: `StepViewAnchor` took the full head pose when a row appeared, but `CompassPose` flattened it to the heading, the start of a glide looked at the heading only (`HeadingApartDegrees`) and a glide ended in a level pose (`LevelHeadingPose`), so a row always hung 15 degrees (top) or 20 (bottom) over or under the horizon, whatever the head's pitch. Now, with `[HandHud] ViewFollowsPitch=1` (default; 0 is the old level behaviour): the anchor keeps the view's pitch (`vr/ViewAnchor.h`, moved there out of `HandHud.h` with `HeadingApartDegrees`, `LevelHeadingPose` and `HeadPitchDegrees`); a glide starts when the angle between the view direction and the anchor's (great circle, a turn and a nod together: `ViewDirectionApartDegrees`) is more than `ViewFollowDegrees`, glides with `ViewFollowSeconds` in heading, pitch and place, and ends within `kViewSettledDegrees` of the view; `ViewLockedToHead` takes the pitch every frame; 0 seconds jumps. `PlaceHandHud` hangs the row `ViewTopDegrees` above or `ViewBottomDegrees` below where the anchor looks (`ViewRowElevationDegrees`, no further than straight up or down); the row's x axis stays level, no roll. A view straight up or down has no heading: the anchor keeps its own, or takes the head's, and the pitch glides on, so nothing jumps and nothing divides by zero (`math::Asin` stops at 89.19 degrees, so the anchor's pitch never quite reaches 90). `MenuFacing` calls `StepViewAnchor` without the pitch flag: its quad stays level and heading-only, `menu_facing_test` untouched.
  - **Does the 20-degree threshold keep a row in view when pitch is what differs? (derived from measured values.)** A row's middle is at most its own elevation plus the pitch the view may be away before the glide starts: top 15 + 20 = 35 degrees, bottom 20 + 20 = 40. Measured: the headset's raw projection in `OBVR.log` (2026-11-28 20:35, Pimax Dream Air) is t -1.0913 / b 1.0913 per eye, a vertical field of 95.0 degrees, so 47.5 each side. Both rows' middles are inside (12.5 and 7.5 degrees to spare); a one-line row is 45 units x 0.0008 m at 1.2 m, half a height of 0.86 degrees. The existing threshold therefore works for the pitch and is reused, no value of its own. The edge case is a row of several lines on the bottom (7.5 degrees spare), and a headset with a smaller vertical field than 95 degrees (the field is read per run from the log line `Render: left eye fov`): lower `ViewFollowDegrees`. `view_anchor_pitch_test` holds the numbers (47.5, 35, 40, 0.86).
  - **Log.** At most 8 lines a session, one each time a row starts to glide: `HandHud: the top row starts to glide after the view (a nod, ...): X deg apart, heading H, pitch P (the row at A, the view at B), from 20 deg` (`camera/ViewAnchorStep.cpp`). A headset run proves the feature with one look down: a "nod" line for the top or bottom row.
  - **Covered:** `tests/ViewAnchorPitchTest.cpp` (appear at the view's pitch, pitch only below and above the threshold, 17 degrees across and up stays, heading only, both, straight down, straight up and up to down, a rolled head, 0 seconds, the old behaviour, locked, no head, dropped, no time, `ViewFollowDegrees` 0, the place, the rows' height with and without the switch, the zenith and nadir, the threshold against the field). **Not run:** the headset (the feel of the glide in pitch with the same 0.4 s, which is a guess like the yaw's), a harness scenario (none written).

**The crosshair and tooltips** already have their own layers and do not change.

**The compass in the sky:**
- It is placed in the room, at the head's heading (yaw only). It sits at a set elevation above the horizon: default 40°, a setting.
- Its opacity follows the head's pitch:
  - invisible while looking straight;
  - fades in between `CompassFadeStartDegrees` (default 20° up) and `CompassFadeFullDegrees` (default 35° up);
  - reaches at most its own opacity setting.
- It keeps showing the game's compass picture, turned with the **view's** heading, not the body's (`game/CompassHeading.h`): HUDMainMenu's update (0x005A6DE0) reads the player's heading virtual (+0x1E0) at 0x005A6F05; that read is rerouted to the camera's heading as last drawn, levelled even looking straight up (`game::ViewHeadingOf`, compass_heading_test). The markers take their bearing from positions and sit against the strip, so they turn with it; the interior north rotation is still added by the game. So "north" stays correct. Before, the head turned only the camera and the strip stood still (the tester, 2026-10-01: "der kompass wenn man hochschaut dreht sich nicht mit der headset sicht"). Harness `walk-direction` 2026-10-01: the head turned 90 degrees, the body still at 0 - the compass read 270 (W), the engine's heading 0.

**Every element** gets its own settings:
- on or off;
- hand (left, right or main panel);
- opacity 0–100 %;
- size;
- offset from the hand.

**Global settings:**
- `HudOnHands` (on or off);
- when the hand HUD shows: always, when the palm is turned towards the face, or when the hand is raised.
- The "palm towards the face" check reuses the hand gesture code. It is a proposal; the default is always.

**`WristHud`** is replaced by `HudOnHands`, because it becomes one choice among the per-element hands. **`WristMenu`** stays (menus on the wrist is a separate feature).

## 4. Dialogue

**Recentre once on the NPC.**
- When DialogMenu opens, the panel's room anchor is set once. It goes on the line from the head to the NPC's head, at `HudDistanceMetres`, turned towards the player.
- It then stays put, as now. The recenter key still works.
- The NPC comes from the dialogue target. Which engine field holds it is to find; the HUDInfo crosshair reference (`CrosshairTarget.cpp:117-131`) is the fallback, because a conversation normally starts by activating the NPC under the crosshair.
- **Beside the NPC** (agreed 2026-09-29): the panel can sit beside the NPC instead of in front of the face, for example 30 cm to the right and slightly lower, so the NPC stays visible. The setting `DialogPanelSide` offers centre, right or left.

**Size:** `DialogPanelScale`, default 80 %. It scales the panel while DialogMenu is open (and the persuasion minigame with it).

## 5. Mod compatibility

- **Cropping from the capture (B/A)** keeps every UI mod's graphics, because OBVR shows what the mod drew.
- **Nothing is written into the menu XML** and no tile is moved. The only tile writes would be alpha or visible on the elements the hands show, and only if cropping and erasing is not enough (step 2 decides).
- **Erasing** a cropped element from the main panel is a ColorFill on OBVR's own texture, the same as the crosshair. The game's tiles are not touched.
- **NorthernUI** already works with OBVR. Its HUD names are checked in step 1.
- **An element OBVR cannot find** stays in the main panel. A UI mod can never make an element disappear.

## 6. Risks and open questions

- **Thin bars:** vanilla bars are a few pixels wide, so cropping them onto a small hand panel may be blurry. Step 2 shows it.
  - Every hand element gets its own size (zoom) setting (agreed 2026-09-29).
  - If the bars are still too blurry at a readable size, OBVR draws them itself (route C) from the actor values.
- **Layout changes:** a UI mod's scale settings, or a resolution change, move the rectangles. Re-walking the tiles when the HUD's size changes handles that. How often the walk is cheap enough is unknown until measured.
- **Tile coordinates:** they are in the game's UI space. They need the same scaling the crosshair's `CrosshairSourceShare` uses to become capture pixels. This is unverified.
- **Ammo and weapon icons** in vanilla sit right next to the bars (bottom left). That is a guess from memory until step 1 logs it. A single crop of that corner would put the bars and the weapon on the same hand, so they need separate rectangles.
- **Reading the dialogue target field:** still to find in the engine.

## 7. Build steps

1. **Tile probe.**
   - Walk HUDMainMenu's tile tree and log each tile's name, x, y, width, height and visible state.
   - Run it with vanilla. If Nadi has them installed, also run it with DarNified UI and NorthernUI.
   - Result: the list of elements, their names and rectangles. This decides B against A per element.
   - Harness: a scenario that loads the save and logs the tree.
2. **Crop and erase per element.**
   - Generalise `CrosshairLayer::TakeFromHud` to a list of elements, each with its own texture region.
   - Use one shared atlas texture and one overlay per element with `SetOverlayTextureBounds`.
   - Harness screenshots of the atlas.
3. **Hand placement.** Place each overlay relative to its controller, with offsets, opacity and size from the settings. Pure placement maths go in a logic header with tests.
4. **Compass in the sky.** Room placement plus the pitch fade as a pure function (`CompassOpacity(pitch, start, full, max)`) with tests for every flow.
5. **Dialogue recentre and scale.**
   - Find the dialogue target and anchor the panel once per dialogue episode.
   - `DialogPanelScale` defaults to 0.8.
   - Tests for the anchor decision: new episode, same episode, target missing, recenter key.
6. **Settings.**
   - INI rows and menu rows.
   - `WristHud` migration: a set `WristHud=1` means `HudOnHands=1`.
   - Onboarding text.

Step 1 decides how much of B is possible. The rest does not depend on its outcome, only on where the rectangles come from.

## 8. Step 1 results (2026-09-29)

**How it was run.** Built as `[Debug] HudTileProbe` (`src/game/HudTiles.cpp`). It was run with the harness scenario `tools/hand-scripts/hud-tiles.txt`:
- vanilla UI;
- a capture of 3916x3480, with the game believing 3916x2203;
- run folder `artifacts/hand-script/hud-tiles/20260929-184919`.

It PASSED: HUDMainMenu has 34 tiles and HUDInfoMenu has 21.

**The tile layout from xOBSE holds.** The value list is at +0x14 and the child list at +0x30. Every child points back at its parent.

**Units** (measured):
- The HUD is laid out in a space 960 units high and 1706.5 wide (`player_grab_zone`, w 1706.5, h 960). 1706.5 is 960 times the aspect.
- A tile unit is `believedHeight / 960` capture pixels, with the origin at the top left: 2203 / 960 = 2.2948, and 3916 / 1706.5 = 2.2948.
- Check against the dumped capture:
  - the health bar is computed at (98, 864) units, i.e. (225, 1983) pixels;
  - `OBVR-HudTiles-hud.bmp` shows it at about (220, 1985).
- The capture is taller than the believed frame. Only its top `believedHeight` rows hold the HUD.

**Absolute position** is the sum of the `x`/`y` traits up the parent chain. The root is at (0, 0).
- This matches the render nodes' world translation: screen x = world.x + 853.25, screen y = 480 − world.z.
- Tiles without `locus` are the exception. Their offset goes into their geometry, not their node, so their node sits at the parent's position. The trait sum still gives their place.

**Vanilla elements** (absolute rectangles in tile units; all children of `hudmain_background` at (87, 850)):

| Element | Tile | Rectangle (x, y, w, h) |
|---|---|---|
| Health / magicka / fatigue bars | `hudmain_statusbars` → `hudmain_health_empty`, `hudmain_magic_empty`, `hudmain_fatigue_empty` | (87, 862, 189, 52); each bar 189 × 16 at y 862 / 880 / 898 |
| Equipped weapon, ammo count, condition | `hudmain_Weapon_Icon` (+ `hudmain_weapon_ammo`, `hudmain_weapon_status`) | (316, 855, 63, 63), ammo and condition inside to x + 81 |
| Equipped spell | `hudmain_Magic_Icon` | (411, 855, 63, 63) |
| Compass | `hudmain_compass_layout` → `hudmain_compass_window` | (494, 855, 213, 87), frame (480, 845, 220, 84) |
| Region name on discovery | `hudmain_region` | (87, 805, 360, 45) |
| Active effects | `magic_icons` | from (1642.5, 58), grows by its children |
| Level up icon | `hudmain_Levelup_Icon` | (711, 856, 63, 63) |
| Crosshair info (name, action, icons) | HUDInfoMenu `hudinfo_*` | around (1578–1714, 827–965) |

**Menus not loaded at the time:**
- HUDReticle (the enemy health bar and the sneak eye) and HUDSubtitleMenu. The existing persistent root pointers (`kHudReticleRootPointer`) are the way to HUDReticle.
- The top-left messages showed in neither tree. They come and go with a message, so a run that shows one still has to find them.

**Decision:** route B holds for vanilla. Every element the hands need has a stable, named tile with a rectangle that matches the picture.

**The notices and the subtitles** (a later run on 2026-09-29, `tools/hand-scripts/hud-messages.txt`):
- They live in HUDSubtitleMenu, as `hudsubtitle_notice` (with `hudsubtitle_icon`) and `hudsubtitle_text`.
- The tile menu array does not carry that menu. It hangs under `InterfaceManager::menuRoot` (+0x68, xOBSE's GameAPI.h) once the game first shows one.
- A notice read: "Your Blade skill increased.", x 48, y 40, w 554, h 45, visible 2.
- The subtitle text is centre-justified: its x is its middle.
- The enemy health bar and the sneak eye are the persistent HUDReticle roots, drawn at the crosshair. The crosshair layer already carries them. They are not hand elements.

## 9. Built (2026-09-29)

Commits `b4e33e3` and the following.

**`src/vr/HandHud.h`** holds the pure logic (`hand_hud_test`):
- the places;
- the tile rectangles, including justify, and alpha for the region's name;
- the capture pixels and the atlas;
- the rows on the hands;
- the compass pose and its fade;
- the top and bottom of the view, with their anchor.

**`src/render/HandHudLayer.*`** lifts the elements into one 2048² atlas, erases them from the panel, and shows one overlay per element.

**`src/vr/DialogPanel.h`** covers the dialogue panel on the speaker and its size (`dialog_panel_test`).

**Default layout:**
- left hand: bars, spell;
- right hand: weapon, active effects, level-up icon;
- sky: compass;
- top of the view: region name and notices;
- bottom of the view: subtitles.

Every element has its own place, opacity and size. The settings are in `[HandHud]` and the settings menu's HUD page. The dialogue settings are `[Look] DialogRecentre`, `DialogPanelSide` (default right), `DialogPanelSideDegrees` and `DialogPanelScale` (default 0.8).

**Harness runs (a sleeping headset, so no tracked hands and no quads):**
- `hand-hud.txt` PASS: bars, spell, weapon and compass lifted; the atlas and the emptied panel written.
- `hand-hud-text.txt`: the notice lifted at 4–6 s after the console line (atlas picture). The final run with the corrected mark was cut off: the tester had started the game.
- `hud-messages.txt` PASS.

**Not tested:**
- The quads on the hands and in the sky, which need tracked controllers and a head pose.
- The dialogue panel on the speaker, which needs a conversation. Its decision and anchor have unit tests.
- How readable the bars are at 12 cm.

**Headset (2026-09-29):** "ja HUD geht alles habe es getestet." The settings are not tried yet.

**Shown always, the default since 2026-10-14 (the tester: "mach dass die huds an den Händen standardmäßig immer sichtbar sind und sich nicht ausblenden. Eine Einstellung default off kann das dann wider so einstellen wie bisher.").** `[HandHud] ShowOnLook` now defaults to 0: each hand's HUD sits on the back of the hand like a watch (`Panel*`) at its full opacity and never fades. `ShowOnLook=1` ("Show when looked at" in the settings menu, off by default) brings the look below back as it was. The look's decision is `vr::HandHudLookedAt`: without ShowOnLook no look counts, so nothing fades and the log's "is looked at" lines stay away (hand_hud_test, "Shown always, the default"). It still hides with the rest of the HUD: in menus, while a game loads, and after death. The tester's live INI has no `ShowOnLook` line, so it takes the new default. Harness 2026-10-14 on Linux, the controllers off: `hand-hud-always.txt` PASS (the default, each palm turned to the face: the hand HUD up at the marks, no look counted), and `hand-hud-look.txt` PASS as the control (`ShowOnLook=1`, the same moves: the left hand looked at and then not, the right hand looked at). The quads on the hands need the controllers' device indices, so the harness does not show them. Headset: open.

**Shown on a look (`ShowOnLook=1`; the default from 2026-09-29 to 2026-10-14; the tester: "man muss die hand mit vr anschauen und die hand zum gesicht drehen quasi mit offener hand").** A hand's HUD fades in over 0.15 s only while three things hold:
- the hand is within `LookGazeDegrees` (35) of the head's forward;
- its palm is within `LookPalmDegrees` (55) of facing the eyes;
- the hand is not a fist (finger curl < 0.6, or the grip's squeeze without curls).

While shown, the HUD hangs `PalmLiftMetres` (0.06) off the palm, facing the eyes, and is hung on the controller. `ShowOnLook=0` brings the watch on the back of the hand back.

The palm's side is **assumed** to be the controller's +x on the left hand and −x on the right, from OpenVR's controller axes. The headset has not confirmed it. If the HUD shows with the back of the hand instead, that is the sign to flip.

**Open, with `ShowOnLook=1` only since 2026-10-14 (the tester, 2026-10-13 night: "linke hand muss hud auch zeigen
wenn faust geballt aber angewinkelt dass hud eig sehbar wäre").** The left
hand's HUD should come up on a look with the fist closed too, when the hand
is turned so the HUD would be seen. Today the third condition (not a fist)
blocks it on both hands; only the right hand with a drawn melee weapon
counts as open (2026-10-07). The catch: a fist guard - both fists raised
before the face, `IsFistGuard` - holds the palms towards the eyes as well,
so the fist condition dropped on the left hand brings the HUD up in every
guard. A way round it: the look without the fist condition, but not while
the guard holds (`r.blocking`) or a swing runs on that hand. Not built; the
tester's call whether a HUD in the guard is bearable or the guard has to
win.

`tools/hand-scripts/hand-hud-look.txt` covers the look; its first run was 2026-10-14, PASS (see "Shown always" above).

**Reworked (2026-10-06; headset verification pending):** the crosshair cache has been removed. `DialogCameraShim` copies the actual actor position from `SetDialogCamera` before either the POV switch or vanilla zoom runs. This also supplies a target for NPC-initiated greetings. The panel places once per conversation, retrying if the first frame has no valid head/camera pose. Side and size settings remain unchanged. `DialogFocus` clears the copied position on explicit end, menu exit, or cancelled approach. The camera observer stays installed with zoom on; a zoom setting change takes effect for the next conversation so its original exit cleanup is retained. `dialog_panel` and `dialog_camera_hook` exercise the placement policy and engine-facing wiring without running Oblivion.

**Headset (2026-09-29, second look):** "hud an den händen auch zu weit hoch. dachte da eher an das dass hud dann in der handfläche ist". Since then the HUD lies in the palm:
- `PalmDownMetres` 0.05 below the controller's tracked origin, along its −y;
- `PalmLiftMetres` 0.02 off the palm, facing the eyes.

The dialogue panel's side now defaults to centre, because right was "zu weit rechts".

Menus open in front: the room anchor is dropped as a menu opens, so a menu or a book is placed where the head looks. Before, the anchor was kept from the first placement, and with the body and the walking direction turned away from the view a menu could open behind the player.

**The action icon twice (2026-10-07).** The tester saw double tooltips of
two sizes in Full VR: the crosshair quad carries HUDReticle's context icon
(at the laser, or in the reach ring, `render::ReachIconPose`), and the Info
row under the thing carried HUDInfoMenu's `hudinfo_action_icon` as well,
scaled with the distance. The Info element now leaves that tile out
(`vr::kHudInfoActionIcon`, hand_hud_test): the icon is the ring's, the text
the row's. Not seen in the headset.

**The enemy health bars over the fighters (asked 2026-10-07, built
2026-10-13; the tester: "Gegner-Lebensbalken über dem NPC in der Welt. nicht
mehr am crosshair. default an").** Not the plan above (HUDReticle's tile
lifted as a hand-HUD element over the crosshair target): a lifted tile is
one bar for the one fighter the pick is on, and in the headset the pick is
the laser - a fight is not fought by pointing. Instead OBVR's own bars,
`[HandHud] EnemyHealthBars=1` (HUD, "Enemy health over them"),
`EnemyHealthMetres` (25, "Enemy health range (m)") and
`EnemyHealthWidthMetres` (0.35, "Enemy health bar width (m)"), both modes:

- **Who:** every Character or Creature in the process manager's high list
  whose combat target is the player (the combat ring's own test,
  `game::ActorFightsPlayer`: Actor vtable +0x334 in combat, +0x338 the
  target), alive, within the range of the eyes - up to eight, the nearest
  first (`game/EnemyHealthLogic.h`, enemy_health_test; `game/EnemyHealth.h`
  reads them).
- **What:** their health now over their base (GetActorValue_F, vtable
  +0x288, actor value 8; GetBaseActorValue 0x005F1910 - the fatigue's
  readers), as a fraction; painted anew when it moved a 128th
  (`ui/EnemyHealthPainter.h`, 256 by 64): since 2026-10-13 afternoon the
  game's own frame for it (the golden arc, below), and only without the
  game's frames OBVR's own bar - a dark bed, the quick menu's gold frame, a
  red fill as wide as the health.
- **Where:** `EnemyHealthAboveMetres` (0.25, "Enemy health height (m)";
  14 units, 0.2 m, until 2026-10-14 - the tester, 2026-10-13 evening:
  "balken müssen bischen höher wie in vanilla" - then 0.32 m until the
  tester's next run the same day, in the headset under Linux: "die npc
  healtbars müssen noch etwas runter") above the head bone ("Bip01
  Head", through the bones BladeBodies keeps, read on demand -
  `game::ActorBoneNode`), or above the feet by the head's height (122
  units) and the same raise without it, both times the skeleton's scale
  (`EnemyHealthBarPoint`; the log line says it: "0.25 m above the head
  bone"); one CanvasOverlay a bar (the stow spot's kind), turned to the
  eyes and upright
  (`StowSpotPose`), the set width or wider so it keeps about 3.4 degrees far
  off (`EnemyHealthBarWidth`).
- **When:** with the HUD - hidden in menus, while a game loads, when dead.
  A bar lingers two seconds after its fighter dies (empty) or stops
  fighting, then goes; a corpse never gets one.
- **The game's own bar:** while the setting is on, HUDReticle's third
  persistent root (`kHudAuxRootPointer`, the enemy health) has its visible
  trait written false after every HUDReticle update the crosshair tooltip's
  hook wraps (`game::SetEnemyHealthTileHidden`, game/WorldPickHook.cpp) -
  so it never rides the crosshair quad. Each time the engine has it up (the
  root sized before the write) a line says so, with its tiles: the open
  bug below asked whether the game shows it in VR at all.
- Logged "Enemy health: a bar over <ref> - n% health, n m away, above the
  head bone (bar 1 of 8)", "<ref>'s bar went (dead or no longer fighting, 2
  s after)", and at a hand script's marks the state of every bar ("at the
  mark - bar 1 over <ref>: n% (painted n times), n m away, n m wide, the
  overlay up, shown n s").

**The bars only when they tell something, at the fighter's own height
(the tester, 2026-10-25; built the same day, harness below, headset
open).** "der healtbar soll statt immer sichtbar nur kommen wenn in line
of sight mit player headset (also nicht mehr hinter wänden sehbar) und nur
wenn <100% (also player hat zumindest einmal getroffen auf irgendeine
weise) und soll sich auch ausblenden iwann. sodass der eher responsive
ist. außerdem muss der dynamisch zum gegner höhe passen. ratten die nur am
boden sind haben 2m über sich den heaöthbar...." A bar is still kept for
every fighter as above (who, linger, slots); whether it shows is now
decided per frame (`game/EnemyHealthLogic.h`, enemy_health_test):

1. **Only when hurt.** The health below 0.999 of the base, or dead
   (`EnemyHealthHurt`). "Hurt" stands in for "the player has hit them at
   least once, any way": a guard's blow or a trap counts too - not told
   apart (reading the last attacker is more work and was not asked).
   Healed to full hides the bar at once.
2. **Gone after a while.** The time since the health last moved by more
   than a 512th of the base (`EnemyHealthMoved`; a death is a move) runs
   per bar; the bar is fully up for `[HandHud] EnemyHealthShowSeconds`
   (4 s, 1 to 60; HUD, "Enemy health shown (s)") and fades out over 0.5 s
   after (`EnemyHealthTimeAlpha`, the overlay's own opacity -
   `ui::CanvasOverlay::SetAlpha`); the next move brings it back at once. A
   bar that begins on a fighter already hurt (the blow that started the
   fight) shows at once; one that begins at full health waits for the
   first hit.
3. **Only in sight of the eyes.** One ray from the cyclopean eye to the
   point the bar hangs over (the head bone, below) through the blade's
   world (`HavokBladeWorld`, the quiet layer with the player's group) -
   `game::FirstSightBlocker`: hidden by the first fixed body on the way
   (walls, the ground, doors, trees - `ContactKindOf`), passing movable
   ones (clutter, the dead's ragdolls), ignored ones (controllers, water,
   triggers) and fixed bodies on the biped layer (8), so a person - the
   fighter's own bones, another standing between - never hides a bar
   (whether the living's bones are fixed bodies in that world was not
   measured). Up to four casts a ray (`kBladeCastPasses`). A wanted bar
   asks every fourth frame on its slot's turn (eight bars: two rays a
   frame), and at once when it becomes wanted (hit again after fading)
   (`StepEnemyHealthSight`); a bar not wanted casts nothing. Lost sight
   hides it at once; regained sight shows it again while its time is not
   over.
4. **At the fighter's own height.** Read off the vanilla skeletons
   (pyffi, 2026-10-25, `meshes/creatures/*/skeleton.nif`): most creatures
   carry "Bip01 Head" as people do (a boar's at 42 units in the bind, a
   dog's at 57, a bear's at 129), but the rat, the mudcrab, the clannfear,
   the daedroth and the horse do not. The rat's highest bone is its spine
   at 27.6 units; the mudcrab has none of the trunk's bones, only its
   claws'; the horse is all "Bip02". Before, these got the bar over the
   feet by a human head's 122 units - the rat's 2 m. Now
   (`EnemyHealthAnchorOf`, `game::EnemyHealth.cpp` AnchorOf): over the
   head bone as before; else over the highest of the other bones the
   blade keeps for the actor (neck, spine, pelvis, the limbs) as they
   stand now, so a crawling creature's bar is low; else over the top of
   the model's bound (its centre plus its radius); else - no model at all
   - the old head's height over the feet, and such a bar is never shown
   (nothing is drawn there to see). The raise (`EnemyHealthAboveMetres`)
   and the skeleton's scale apply to every source. The highest bone is
   taken only without a head bone: a person's raised sword arm never lifts
   their bar. Among the other bones the trunk's come first (neck, spine,
   pelvis), then where the limbs join it (upper arms, thighs), then the
   limbs (`EnemyHealthBoneTier`), so a raised claw does not lift a
   mudcrab's bar either.
- Logged when a bar's state changes: "<ref>'s bar shown (n% health, in
  sight of the eyes, opacity n)", "hidden - not hurt", "faded - n s since
  the health last moved", "hidden - out of sight (something fixed on layer
  n, n m from the eyes)", "hidden - no model read to see"; the first line
  of a bar says what it hangs over ("above the head bone", "above its
  highest bone (no head bone)", "above its model's bound (no bone
  read)"); the mark line adds the height over the feet and the opacity.
- Harness 2026-10-25 (docs/hand-script-harness.md): enemy-health shows
  every rule (not hurt, shown, faded after 4.5 s, the dead shown empty,
  gone); enemy-health-creatures PASS - the rat's bar 0.63-0.69 m over its
  feet standing (it was about 2 m), the mudcrab's 0.47-0.64 m; the bars
  that failed to come up did so because SteamVR refused the first bar's
  overlay key (KeyInUse, left from games before vrcompositor restarted
  itself - a SteamVR restart clears it).
  enemy-health-sight is inconclusive: the synthetic head could not be put
  behind a wall (asked 3 m ahead it went 1.71 m, still in the hall), so a
  wall between the eyes and a fighter was not staged; statics met between
  marks hid the bar ("out of sight (something fixed on layer 1, 0.8 m from
  the eyes)") and it came back within a second as the fighter moved. The
  wall case is for the headset, or a scenario with a fighter in the next
  room.
- **Headset, Windows, 2026-10-25 evening** (the tester: "healthbars ok
  aber vll buggy testte noch weiter"; nothing named yet). The run's OBVR.log
  (48308 lines, ~40 min): 29 bars begun, 39 "shown", 21 "faded" (each
  4.5 s after the last move), 2 "out of sight" (a static, layer 1, 1.3 m
  from the eyes), no KeyInUse, no "not shown -". Two things a player could
  take for a bug, both by the rules above: a fighter who stopped fighting (fled, probably - not seen) and came back
  hurt gets a new bar shown at once without a new hit (18241AEC, 18 %:
  "went", then "a bar over ... 18 %" and "shown" again - a bar begun on a
  hurt fighter shows); and a one-blow kill shows the empty bar for the
  two seconds' linger. The log's budget ran out after a quarter of the run
  (60 lines for the bars, 80 for their states): raised to 400 and 1000 on
  2026-10-26, so the next run is read whole. Open: what the tester saw.
- **A death is no move** (the tester, 2026-10-26: "Kill mit einem Schlag:
  Der leere Balken bleibt danach noch 2 s stehen. ja kann man das fixen?"):
  the death no longer restarts the bar's time. A bar that was up when its
  fighter died shows them empty for what is left of its time (at most the
  two seconds' linger) and fades as usual; one that was down - not hurt (a
  kill with one blow), faded, or out of sight - stays down
  (`EnemyHealthBar::downAtDeath`, logged "kept down - dead, and it was not
  up when they died"). enemy_health_test: the five deaths (hidden, one
  blow, up, fading, out of sight). enemy-health.txt expects the one-blow
  kill kept down and the bar hurt a second before shown empty - not run
  yet (SteamVR was down).
- Not done: the player's blows are not told from others'; a horse
  (all "Bip02") gets its bar over its bound, which is high (not measured
  in the game); creatures of mods not checked.

**The game's own bar, frame for frame (the tester, 2026-10-13 noon: "ist
es möglich statt unserem eigenen balken den von vanilla zu rendern über
den gegnern" - "mach A"; built the same afternoon).** The game's enemy
health is a model, not an image: hud_reticle.xml's `<nif>`
hudreticle_enemy_health loads `meshes/menus/enemy health bar/
health_bar01.nif` (read with pyffi): one quad, 128 by 32, with a
NiFlipController on its texturing property holding 40 textures,
`textures/menus/misc/sequence_dds/000001..000040.dds` (128 by 32, DXT5, no
mipmaps) - a golden arc, the widest in the first frame (79 of 128 columns)
and a stub in the last (11): full health to none; the HUD runs them by its
sequence "Health_Bar" from the tile's user traits. Now
(`game/EnemyHealthModel.h`) the geometry is found under HUDReticle's enemy
health tile (`kHudAuxRootPointer`, its render node at +0x24, the first
geometry with a NiFlipController on its NiTexturingProperty - the classes
told by their vtables, 0x00A7DB5C and 0x00A7A33C), the controller's
textures (its NiTArray at +0x44, the count at +0x4A) are the frames, and
each frame's pixels are read off the game's own Direct3D texture the first
time a bar wants it (NiTexture's renderer data at +0x24, the
IDirect3DTexture9 at its +0x50 - `LookUpD3DTexture`, since 2026-10-14 the
only dword it follows - told by the vtable a texture OBVR makes shares;
level 0 locked read-only, the DXT5 blocks
decoded by `ui/DxtDecode.h`, enemy_health_test) and kept; the painter
scales the frame for the fraction (`EnemyHealthFrameIndex`: 0 full, 39
empty, the nearest) onto the overlay with the frame's own transparency. A
UI mod's bar comes along: whatever model and textures the HUD loaded are
what is read. Without the game's frames (none found, the texture not
lockable, a format OBVR does not decode) the bar is OBVR's own, said once.

- **Why not the model itself in the world (route A as first tried).** The
  geometry was cloned under each fighter's scene root (NiObject::Clone, the
  bow's way), placed through its local transform, given render states from
  the HUD's own geometry and a fresh BSShaderPPLightingProperty the
  engine's way (0x004ED1B0's recipe: 0xF0 bytes from the game's heap, the
  constructor 0x007D94B0, NiAVObject::AttachProperty 0x00405680, the
  set-up vtable +0x58 = 0x007DA220) - six harness rounds, and the world's
  renderer drew the quad every time but never with its texture: a black box
  round the arc without a shader property (the texture used, its alpha
  not), a white one with it, a grey one lit. The set-up logs it: "TEXTURE
  ERROR : texture does not contain mipmaps & will not be used" (the format
  at 0x00A8F4A0, the check of the texture's mip count at 0x007DA8B8) - the
  world's lighting shader refuses a texture without mipmaps, and the
  frames have none. The HUD draws them through its own path, which does
  not mind. So the frames are read and painted instead; the clone work is
  in the history (commit 57f2f36's follow-ups), not in the tree. Read on
  the way, for later: NiGeometry's property state at +0xAC and effect state
  at +0xB0, built by vtable +0x6C (UpdatePropertiesDownward, 0x00722B30)
  and +0x70 (UpdateEffectsDownward, 0x00722C00) - a geometry made outside
  the loader has none and the renderer crashes on it at 0x00780848;
  NiPropertyState's ten slots from +0x08; the shader property's flags at
  +0x1C (0x100 set by the set-up when the state's alpha property blends,
  0x2 skinned, 0x3000 for the engine's own quads), its texture arrays at
  +0xBC (diffuse) and +0xC0 (normal maps, looked up as "<name>_n.dds");
  NiMaterialProperty's colours as floats - ambient at +0x1C, diffuse +0x28,
  specular +0x34, emissive +0x40, the shine at +0x4C, the alpha at +0x50
  (told by the skin's material against upperbody.nif's values, after a
  first guess of +0x18 read nonsense).
- Hand script `enemy-health.txt` PASS 2026-10-13 15:46 and 15:53 (the
  synthetic head faces the nearest fighter, pitched up; the first bar's
  painted picture saved at the marks as OBVR-EnemyHealth-<mark>.bmp beside
  Oblivion.exe, the runner takes it): "the game's own bar model found -
  geometry 18324EE8 "health:0" (NiTriStrips) ... its flip controller
  carries 40 textures, the frames", "frame 1 of 40 read off the game's
  texture 1601D870 ("textures\menus\misc\sequence_dds\000001.dds") - 128x32
  pixels, the picture opaque from column 26 to 104" (the offline decode's
  26..104 exactly), frame 40 "opaque from column 59 to 69", both bars "the
  overlay up (the game's own frame 1 of 40)" at the marks, "bar went" for
  both; the saved picture is the golden arc on nothing. SteamVR's dumps do
  not carry overlays, so the picture file is the proof of the painting;
  the overlay's place and turn are the bars' as before.
- **Headset (2026-10-13 evening): "balken: passt!"** - the game's arc over
  the fighters, confirmed. And "balken müssen bischen höher wie in
  vanilla": the raise above the head bone is a setting since 2026-10-14,
  `EnemyHealthAboveMetres`, 0.32 m by default (0.2 m before - the bar's
  lower edge sat a hand's width over the skull); harness
  `enemy-health.txt` rerun with it: see the harness table. The same day,
  after a fight under Linux: "die npc healtbars müssen noch etwas runter" -
  0.25 m by default since; the headset run with it is open.

Hand script `enemy-health.txt` (two bandits at an untouchable player, the
state at marks, then `killall` for the linger): PASS 2026-10-13 on its first
whole run, with OBVR's own bars then (the one before was stopped as
SteamVR started, at the tester's word): "a bar over 1B9EC538 - 100% health,
1.7 m away, above the head bone (bar 1 of 8)", the second at 2.2 m; at the
three marks of the fight both "the overlay up", 0.35 m wide at 1.8 to 3.1
m, shown 2.5 to 10.6 s; after the kill "1B9EC538's bar went (dead or no
longer fighting, 2 s after)" for both. Not seen in the run: a bar sinking
(the untouchable player never struck, so the health stayed at 100% and
each bar was painted once - the repaint is enemy_health_test's), the empty
bar at a mark (the kill and the two seconds fell between the marks), and
the game's own bar: no "the game's own bar ... came up" line, so the
engine never had HUDReticle's root sized through the fight - with the
laser ahead and no pick on the bandits, which is also how the tester
fights.

**Open bug (2026-09-29): the enemy health bar is not shown - closed
2026-10-13 by the bars above.** The tester: "wir müssen den healthbar von gegnern rendern ... das ist afaik ein vanilla feature".
- It is vanilla: HUDReticle's `hudreticle_enemy_health`, drawn under the crosshair while a fight target is set.
- The step 1 probe found it as the third persistent HUD root, `kHudAuxRootPointer` 0x00B3B358 (x −1, y −20, visible 1 = hidden when idle, file "Enemy He…").
- Why it was missing in VR was never settled; the candidates (the crosshair
  square's lift and erase, `SetHudReticleEnabled` on the title screen, the
  wrapped HUDReticle update) are moot now: the game's bar is hidden on
  purpose and the fighters carry their own. Whether the engine ever has the
  root up in VR: not in the harness run of 2026-10-13 (no pick on the
  fighters); the hide's own line will say so the first time it does.

**Open bug (2026-10-14): the session's first enemy bar crashes the game
under Proton - fixed the same day, the headset run open.** The tester, in the first run under Linux: "crash als ich
den middlefinger geste zu einem npoc gemacht habe".
- The gesture only started the fight ("Insult: the left hand's middle
  finger at 191E4FAC - their disposition -30", then "in combat 1"). The
  log's last line is the session's first "Enemy health: a bar over
  191E4FAC ... (bar 1 of 8)"; the frames are read off the game's textures
  the first time a bar wants them, and that read crashed.
- Cobb Crash Logger: an access violation at OBVR.dll+0x7FB65, which the map
  of the build of 2026-10-14 09:08 puts at `D3DTextureOf` +0x105, `cmp
  [edx], esi`: edx 0x35545844 - the four characters "DXT5" - is the dword
  at +0x18 (ecx) of the renderer data (ebx 0x1832EC10), followed as a
  pointer.
- The cause: the scan from +0x04 to +0x60 follows every dword that
  `mem::LooksLikeObjectAddress` accepts. The format's FourCC at +0x18 is
  four-aligned and inside that range, and the scan meets it before the
  texture at +0x50. Windows read through it for every frame without a fault
  (the run of 2026-10-13 read all 40 frames), so the address was readable
  there; under Wine nothing was mapped at it. The probe that logs when no
  dword matches follows the same values and has the same fault.
- The fix (built 2026-10-14, the first DLL built on Linux, with clang-cl):
  `LookUpD3DTexture` in `game/EnemyHealthLogic.h` takes the texture from
  +0x50 alone and accepts it by its vtable; it reads the renderer data, the
  dword at +0x50 and that object's vtable and nothing else. The probe prints
  the dwords as they are (`FormatProbeDwords`). enemy_health_test covers
  every flow: found, no vtable, no texture object, no renderer data, nothing
  at +0x50, another object there - each with the reads it may make, the
  format at +0x18 never among them - and the probe's line, whole, cut and
  without room.
- +0x50 confirmed in Oblivion.exe: NiDX9SourceTextureData (vtable
  0x00A883C4) takes the Direct3D texture in its slot +0x24 (0x007609C0),
  asks it for its level count (kept at +0x5C, what the shader property's
  set-up reads through slot +0x10, 0x00625D30), its type (3, a texture)
  and each level's size (the first at +0x54 and +0x58), copies the pixel
  format to +0x0C and keeps the texture at +0x50 (0x00760A7B). xOBSE's
  `NiDX9TextureData` (`obse/obse/NiRenderer.h`) agrees: the 0x44-byte pixel
  format from +0x0C, its dword at +0x0C - +0x18 overall - set to -1 at
  first, an unnamed dword at +0x50.
- Not run: the harness, whose runner does not exist on Linux yet
  (`docs/linux.md`, gate 3); `enemy-health.txt` is the scenario for it.

**The crosshair quad off the laser (2026-10-07).** The tester: "die
tooltips vom laserpointer ausschneiden und stattdessen wie beim heben von
objekten in die welt legen über das objekt wo die hand hinzeigt oder
mittig der vr view (wechselbar in settings). denn so muss man bischen
schielen mit den augen". The quad - the game's reticle with the context
icon it carries - hung ahead of the pointing hand at the aim's depth: off
the line of sight, so the eyes had to cross for it. Now `[Hands]
CrosshairPlace` (Hands, "Crosshair place"; `vr::CrosshairPlace`,
`CrosshairQuadPlace`, hand_hud_test):
- `target` (the default): over the thing the pick has settled on, facing
  the eyes, the mirror of the Info row under it (`TargetHoverPoint` from
  the row's anchor: above a small thing's bound, above the hit of a large
  one by as much as the row hangs below), its apparent size kept over the
  distance; with nothing under the hand the plain reticle rides the laser
  as before, so the dot and the reticle do not come apart. It takes the
  Info row's anchor, so it needs the hand HUD on;
- `laser`: as before;
- `view`: straight ahead of the head at the aim's depth - the crosshair of
  the seated mode.
The reach ring's icon and an arrow on the string still win. The Info row
(the name) is unchanged: "die texte ... finde ich noch ok so". Logged
"Crosshair: the quad over <ref> at <m> (CrosshairPlace=target)". Not seen
in the headset.

## 10. Ultimate Leveling, the effects at the left hand, the game's fades (2026-10-27)

Nadi: "Ultimate Leveling fügt zum HUD eine XP leiste ... über den balken hat sie eine text zeile
... außerdem aktive effekt ... an die linke hand ... außerdem kommt bei jedem spielstart ein
schwarzes bild mit den ausgeschnittenen vierecken".

- **Ultimate Leveling's XP bar.** Its tiles, read with the mod's vanilla preset active
  (`hud-tiles-load.txt`, the plugin switched on in Linux' Plugins.txt for the run and taken out
  again): `hudmain_xp_empty` (0, 66, 189x16 under `hudmain_background`, the bar under fatigue) and
  `hudmain_xp_description` (0, -42, the text line over the bars; as wide as its string, 544 units
  for the start message). The bars element now takes `hudmain_xp_empty` as a fifth tile, and the
  text line as wide as the bars only - its full width would take the weapon, the spell and the
  compass along (`kHudBarsTextTile`, hand_hud_test). Without the mod neither tile is in the tree
  and nothing changes.
- **The effects at the left hand.** `[HandHud] EffectsPlace` defaults to `left`, beside the spell.
- **The black panel after a load: the game's screen fader.** Measured with an alpha count of the
  captured layer at the marks: 0.3 s after the load the whole believed 2568x1444 is opaque black
  (231762 of 231762 sampled pixels there), by 1.3 s it is the HUD again; the interface manager's
  fade (`[manager+4]+0x2C`, the first suspect) stays 0 throughout. The black is one of the engine's
  three screen faders: a table at `0x00B12DC0` (three records of 0x18 bytes, the node at +0x10, the
  opacity at +0x14), stepped every frame by `0x00572F60`, drawn in the 2D pass under the menu root
  ("FaderNode Below/Above Menus", built by `0x005730B0`) - on a monitor the fade from black after a
  load, in the headset a black panel with the hand HUD's lifted elements cut out of it. Now
  (`[Look] FadesInView`, default on; vr/ScreenFade.h, game/ScreenFaders.h, screen_fade_test): the
  fader's node is culled before the redirected pass and its opacity goes to the compositor
  (`FadeToColor`, black) on world frames, so the whole view fades; with a menu up the view is given
  back (fading the cinema screen would black out the loading screen the fader sits behind), and
  the teleport's own fade keeps the compositor while it runs. `screen-fade-load.txt` 2026-10-27
  PASS: "fader 2 kept out of the 2D pass", the view black at 1.00 and back, 208 sampled pixels
  opaque at load0 instead of 231762. `teleport.txt` PASS after it. The same path takes the script
  fades (FadeToBlack, sleeping) - not run. Which colour each fader's texture has is not read; all
  three are sent as black.
- **Bug fixed 2026-11-15: the view black through a scripted scene (Nadi: at a new game, "wenn ich
  mich an die wand stellen soll ... verdunkelt sich der bildschirm"; the same on 2026-11-11 at the
  cell's window).** Read in Oblivion.exe: each fader's record names its texture at +0x04 - fader 0
  `LetterBox.dds`, faders 1 and 2 `Black.dds`. Fader 0 is the bars above and below a scripted
  scene (0x00663070 turns it on over a second and off), opaque for the whole scene. Read in the
  log of 22:06: "fader 0 ... kept out of the 2D pass - the view fades instead", "Hud: hidden while
  the view is faded dark", "the faders at 1.00 0.00 0.00" as the guards walk in. Now the view's
  fade leaves fader 0 out (`vr::ViewFadeOpacity`, `kLetterboxFader`; screen_fade_test); it is
  still culled from the 2D pass with the others, or the bars would be two black strips on the HUD
  panel. **Harness letterbox-no-fade.txt PASS 2026-11-16 08:35 (Windows, -Direct,
  20261116-083513):** DisablePlayerControls turns fader 0 on (found by the run: "Screen fade:
  fader 0 ... kept out of the 2D pass", "the screen faders at 1.00 0.00 0.00" at the marks
  barred and back, 0.00 again after EnablePlayerControls), and the run has only the load's one
  "the view black with the game's fade" and one "Hud: hidden while the view is faded dark".
  **The same on Linux, 2026-11-16 10:31 (headless, DLL d9c1b16a,
  letterbox-no-fade/20261116-103136): PASS**; screen-fade-load, the load's real fade, PASS beside
  it (screen-fade-load/20261116-103446). Open: the headset at a new game.

## 11. Open: other mods' HUD elements to the hand (Primary Needs)

Nadi (Windows, 2026-10-27): "Auch mods zb primary needs kommt am hud an sollte
whl in die Hand". Section 10 did this for Ultimate Leveling only (its tiles
read with the mod active for one run, its XP bar joined to the bars element).
Primary Needs' tiles are not read; the same step - one run with the mod and
[Debug] HudTileProbe - finds them, then they join an element or get their own.
Not built. Noted 2026-10-28.

## 12. Fixed: the active effects stayed top right (2026-11-15)

Nadi (headset): "active effekte / zauber sind noch im hud oben rechts also vor mir in vr ...
die sollen nun auch an die hand links". `EffectsPlace` was `left` on both machines since
2026-10-27, and the icons never left the view.

- **Cause.** Vanilla's `icon_template` (hud_main_menu.xml in `Oblivion - Misc.bsa`) gives each
  `effect_icon` the x and y of `magic_icons` itself (1642.5 - 63 - 75 per index, y 58): the
  icons' place is already the screen's. `magic_icons` has no locus (probe 2026-09-29: "locus -",
  its node at the menu's origin), so the engine draws its children from the menu's origin.
  OBVR summed every parent's x and put the icons at about x 3222, off the 1706.5-wide HUD: no
  rectangle, nothing lifted, the icons left in the main panel.
- **Fix.** `HudTile::locus` is read (`&true;` = 2); a tile's origin adds only the offsets of
  parents with a locus (vr/HudTileTree.h, split out of vr/HandHud.h). No measured vanilla
  element has a child under a tile without a locus besides these, so the others keep their
  rectangles (hand_hud_test).
- **Log.** "Hand HUD: lifted out of the ..." is now written again for each element as it is
  first lifted, so the effects show in the log the first time a spell is on the player.
- **Harness.** `hand-hud-effects.txt`: two self spells cast by the console, then all eight
  places switched in the running game (`ini-at`), each mark checked.
- **The timer arc.** The first fixed run (20261115-184845) left each icon's countdown arc
  (`icon_timer`, `Health_Bar01.NIF`, no width or height) in the panel: measured in the panel
  picture about 5 units left, 8 right and 13 above the icon. The Effects rectangle now keeps a
  margin of 8, 12 and 16 units (hand_hud_test).

## State-change audit (2026-11-28)

Checked against `D:\Modding\claude-md-state-changes.md` ("State changes without
glitches or side effects": 1 hidden first, 2 prepare then show, 3 explicit
state machine, 4 old state stays, 5 clean animations, 6 no pop-in, 7 robust
input, 8 side effects reset; VR: no pop-in or head-locked snap, both eyes;
proof by a per-frame log or a frame-wise test). Scope: the HUD layer, the hand
HUD, the game's screen faders, the HUD around loads and death. Code read at
origin/main 5214464 (this working copy is 88dae75; the cited files are the
same in both unless said); nothing built or run. **read** / **derived** /
**guessed** as usual.

Findings:

- **The HUD layer's per-frame clear is a ColorFill, which DXVK defers
  (principle 4 inverted: an old picture where there should be none).** The
  layer is cleared to transparent with one ColorFill a frame
  (`src/render/HudLayer.cpp:141-157`). The double main menu of 2026-10-27 was
  this same class in the eyes (controls-spec.md, main menu measured
  2026-10-21: "Same class, not changed: HudLayer's per-frame transparent
  ColorFill is deferred too - a frame whose 2D pass draws nothing into the layer
  would hand the overlay last frame's HUD"). Read (code and spec); derived (the
  stale frame). origin/main's new hold-back after the tablet
  (`HudLayer::ShowUnlessPrimed`, `HudLayer.cpp:516-536`) covers one case of
  it, not the clear. Fix: clear with the blit the eyes use
  (`EyeMirror::BlackOut`, `src/render/EyeMirror.cpp:788`).
- **A menu opened during the game's fade cuts the fade at once (principle
  5).** The view's fade is sent only on world frames; on the first menu frame
  `StepScreenFade` sends alpha 0, and when the menu goes with the fader still
  up it sends the fader's alpha again: a fade from black is cut to full light
  and back. Evidence: `src/vr/ScreenFade.h:103-117`,
  `src/camera/CameraHook.cpp` (origin/main, the fade block before `:8524`).
  Read; derived (seen only when a menu opens mid-fade, e.g. a message box at the
  end of a load). Fix: keep the compositor's fade over a menu that opens during
  a fade, and release it with the fader.
- **The HUD pops at the fade's halfway point (principles 5 and 6).** The HUD,
  the hand HUD and the crosshair go and come in one frame when the view's fade
  crosses 0.5 (`vr::HudHiddenByFade`, `src/vr/ScreenFade.h:87-90`;
  `CameraHook.cpp:8524` on origin/main). Read; derived (the pop). Fix: scale
  the overlays' alpha with the fade instead.
- **A hand HUD frame that cannot submit leaves the last one up (principle
  4).** When Vulkan, the image info or the bracket fails, `Submit` returns
  before the loop that places and shows the quads; quads already shown keep
  last frame's texture and place (`src/render/HandHudLayer.cpp:166-183`). Read;
  derived; low (device-relative quads still follow the hand). Fix: hide the
  shown quads on such a frame, or log it once.

Complies (read): each hand HUD quad gets its bounds, place, width, alpha and
texture before `ShowOverlay` (`HandHudLayer.cpp:200-232`), and every overlay is
handed the atlas once while hidden so the first look does not wait for
SteamVR's shared texture (`:188-198`) - principles 1, 2 and 6; the HUD and the
hand HUD stay hidden on any frame while the game loads
(`camera::HudOverlayShown`, `src/camera/FrameLogic.h:929-931`; the black frame
of 2026-10-11 fixed); the faders are culled from the 2D pass and the letterbox
is not a view fade (2026-11-15 fix, screen_fade_test); the text rows glide after
the head instead of jumping (`vr::StepViewAnchor`, hand_hud_test); "Show when
looked at" fades over 0.15 s.

Not verified (needs a per-frame log or the headset):

- The stale-layer frame: a per-frame log of "2D pass drew into the layer this
  frame / layer cleared / overlay shown" across a menu close and a load; any
  read-back flushes DXVK's clear, so only the compositor's picture (headset, or
  a SteamVR mirror capture) shows it.
- A menu opening during the fade after a load: no scenario does it.
- The quads on the hands at all: they need the controllers' device indices,
  which the harness does not have (section 3 above).
- Both eyes: the HUD is an overlay the compositor draws for both; the faders'
  compositor fade darkens both. Not checked per eye.

## 13. The fringes on the letters (2026-11-28; harness and headset open)

Nadi: in the world, bits of the texts stayed in the view instead of going
with them - Ultimate Leveling's line among them - "Fransen an den
Buchstaben".

- **Cause (derived from the code, not yet measured).** A text element was
  cut at its tiles' box exactly: a text tile's width and height are its
  string's measured box (Ultimate Leveling's line 544 x 24 units for the start
  message, section 10), and the letters are drawn past it - the font's
  flourishes and the filtered edge of each glyph at about 2.3 pixels a unit.
  `HandHudLayer::Lift` erases only the rectangle, so those pixels stayed in
  the main panel, and the copy on the hand lost them. The effects had the
  same fault with their timer arcs (section 12), fixed by a margin.
- **Fix.** `vr::PadHudElementRect` (vr/HudElement.h, split out of
  vr/HandHud.h with the element list): the text elements - Region, Messages,
  Subtitles, Info, XpText - keep `kHudTextMarginUnits` (4, a first guess, about
  9 pixels) on every side; the effects keep their measured arc margin.
  `HudElementBox` is the box without it, `HudElementRect` the box with it; the
  tablet's texts (vr/TabletTexts.h) take the same rectangles. In vanilla's
  layout the margin stays clear of the bars and the compass (the XP line's
  bottom 836 against 845 and 847) and the region's name left of the compass;
  the region's box already reaches 3 units into the covers over the weapon
  and the spell and now 7 - those are lifted before it (`Lift` goes in the
  elements' order), so with the default places nothing of them is erased
  (hand_hud_test "The margins round the elements").
- **Cost.** Four additions an element a frame; no read, no allocation. The boxes without the margin are converted only on a probe mark.
- **The instrument.** At a hand script's mark with `[Debug] HudTileProbe`,
  render/HandHudMarks.cpp reads the panel back at full size twice (a GPU
  stall, on the mark's frame only) and logs per element, side by side, how
  many rings of pixels next to the edge are drawn on (vr/HudFringe.h,
  hud_fringe_test): before the cut "<element> drawn past its box" - the
  overhang, what the cut without the margin left, the number the margin must
  cover - and after it "<element> fringe" - 0 on every side is a clean cut.
  A neighbour behind a clear ring does not count; one touching the box (the
  region's name over the XP line) does.
- **Harness.** `hand-hud-fringe.txt` (a notice; with Ultimate Leveling active
  its line too) expects "fringe left 0 px, top 0 px, right 0 px, bottom 0 px"
  at both marks. Written, not run: the change was made in a cloud session
  without the game. If the overhang comes out above the margin, the margin
  takes the measured number, as the effects' did.
- **For OBNG (to write to `knowledge/`, derived, unverified):** a text tile's
  width and height traits are the string's measured box, and the drawn glyphs
  reach past it; a cut-out by the traits needs a margin or the text node's
  drawn bound.


## 14. The name of what you hold (2026-11-29; harness and headset open)

Nadi: "sämtliche objekte die ich aufnehme bekommen den namen des objekts unter
dem objekt angezeigt. bisher ist der ja nur beim draufzeigen nicht beim in der
hand haben." And on top: "kein flickern!!!" - no frame where the name pops,
jumps, doubles or blinks out.

- **History.** On 2026-10-07 the pick was aimed from the holding hand at the
  held thing (`heldRay`, holding-objects-spec), hoping the engine's pick would
  name it. It did not, and why was never found. OBVR then painted the name
  itself, and the tester had it removed the same day ("the vanilla font or
  nothing").
- **How the name comes now: the game's own element, given the held thing
  [read].** The engine builds the info text in one function, 0x005A4980
  (cdecl: ref, outOfReach, refresh). The world pick 0x005806D0 calls it once a
  frame at 0x00580B60 (`push ecx; push esi; call 005A4980; add esp, 0Ch`,
  bytes E8 1B 3E 02 00 read from Oblivion.exe) with whatever its ray hit.
  `game/HeldNameHook.cpp` puts OBVR's call there: while a hand holds a thing,
  it passes the held reference, in reach, instead. So the font, the owner line
  and whatever a UI mod puts in the element all come along. The activation
  target, InterfaceManager+0xC8, is written before that call and kept apart
  (0x00579540 reads it for Activate and the grab key), so no button changes
  what it acts on. The 60-frame refresh 0x005A5540 re-reads HUDInfoMenu+0x54
  itself, which is then the held thing.
- **Which objects.** Everything the engine's grab holds that is an item a hand
  takes (`IsHandItemType`, the list 0x00671170 also puts into the
  inventory): apparatus, armour, books and scrolls, clothing, ingredients,
  misc clutter, weapons and ammo held as objects, soul gems, keys, potions,
  sigil stones, and lights only when they can be carried (torches). Not a
  body, a static (a training dummy's hanging part) or an activator (a hinged
  sign): those are grabbed but not picked up. A reference whose flags carry
  0x2000 is not given: 0x005A4980 hides such a one before building any text
  [read; the bit's meaning unknown].
- **Two hands.** The engine's grab holds one thing (player+0x578), so only one
  hand ever holds a world object; there is never a second name to show.
- **Pointing vs holding.** While a hand holds, OBVR aims the pick at the held
  thing and the near-item search stands down, so no hand points at anything
  else; the held name always wins during a hold. After letting go, pointing
  wins at once: the moment the pick names anything, the element shows that.
- **No flicker (pure logic, held_name_test, per frame).**
  - Grabbing what you point at: the element already shows it, so the text
    stays. The row keeps the same thing and eases (`StepAnchor`, the pointing
    row's 0.08 s) from the pointing place to under the held thing.
  - Under the held thing: `vr::TargetHangPoint` from the bound's middle, the
    pointing row's own rule for a small thing. The bound's radius is taken
    on the first frame and kept for the hold, so a bound that changes as the
    object turns does not move the text. The ease filters the spring's
    wobble: 2 units of shake each frame move the row under 0.3 units.
  - The grab takes another thing than the one named: the old text fades out
    where it was (the engine hides an old text before writing a new one).
    Then the new name comes up and glides over, as the pointing row does
    between two things. Never placed at the pick's stray hits.
  - Letting go: the first frames' pick is not on the thing yet, and given
    nothing the engine would fade the name out and back in. So for 0.15 s
    (`kPickHoldGraceSeconds`, the pick's own grace) the call keeps the thing
    let go of, as long as the pick names nothing and the thing still exists
    (its fingerprint). Then the pointing row takes the same thing over
    without a jump.
  - Hidden until the first correct frame: the row under a held thing shows
    only once HUDInfoMenu+0x54 is that thing and its bound was read.
- **Setting.** HUD, "Name of what you hold" ("See the name of what's in your
  hand, below it"), `[HandHud] HeldName=1`, on by default, Full VR only. Off
  restores the old behaviour exactly: the call passes through untouched.
- **Cost.** Per frame: four reads in the hook (grab mode, grabbed reference,
  base form type, flags) and one world-bound read in the row. No allocation,
  no file I/O. Log lines only on changes, 60 and 40 per session at most.
- **Log lines a run shows.** "Held name: the pick's info call at 00580B60
  goes through OBVR" once at start. "Held name: the game's info is given the
  held thing ..." at each grab, "the thing just let go of" and "the pick's
  own" at the release. "Held name: \"<name>\" (...) hangs under it - N units
  below its middle ..." on the first frame under each held thing. "Held name:
  the row ..." when the row changes mode. A refused hold says why
  ("not something one picks up", "flag 0x2000").
- **Size ratchet.** The Target row's three-frame log moved to
  camera/TargetRowLog.cpp and [HandHud]'s per-element step to
  core/ConfigHandHud.cpp, unchanged, to make room.
- **Unverified.** Nothing of this has run in the game: no headset, no harness
  (`held-name.txt` is written, not run). Open: whether the element's text
  really appears for a grabbed reference given this way (the engine path is
  read, not run); how the engine's own fade looks on the switch from one name
  to another; whether the reticle quad now hovers over the held thing with
  CrosshairPlace=target (it hangs over the element's thing, and that is the
  held one now); whether Activate pressed during a hold makes the name blink,
  since 0x00671620 clears the element on Activate and the next pick gives it
  back.

### 14.x Crash: a held weapon taken and readied (found and fixed 2026-11-29)

Nadi, 2026-11-29 21:03, the DLL of beta 10 (2e305c38): "crash beim aufnehmen eines dolches".

- [R, OBVR.log of that run, kept in D:\Modding\OBVR-run-logs\2026-11-29-crash] "Held name: the
  game's info is given the held thing 80536B6C ("Steel Dagger", type 21)", "hangs under it";
  then "Weapon grab: 80536B6C pulled to the hand and taken (taken) - equipping"; then "CRASH:
  access violation reading 3F800020 at OBVR.dll+14BF4F", edx 3F800000.
- [R, the build's map] OBVR.dll+14BF4F is game::RefWorldBound+0x2F, called from
  camera::StepHeldNameRow+0x66 (MaybeSubmitOverlays). CrashLogger.log has the same three frames.
- **Cause** [R code]: the row read the bound of game::HeldNameGiven(), the reference the info
  call was last given. The grab took the dagger and readied it; a taken reference is deleted
  and its memory reused. The row, later in that frame, read the old address: a float (1.0)
  stood where the 3D node pointer had been. The same fault as 2026-10-10 (game/RefFingerprint.h).
  The hook's own call was guarded by the fingerprint; what it handed out for later was not.
- **Fixed**: game::HeldNameGiven() hands the reference out only while it is the one
  fingerprinted and still there (game::HeldNameGivenNow, pure), and forgets it otherwise, with
  a line "Held name: the thing given its name (...) is gone". And game::RefWorldBound, where
  both crashes faulted, reads a node only through a live reference whose bytes are readable
  (game::RefBoundMayBeRead: the game's vtable, neither deleted nor disabled) - for all twelve
  callers, among them the crosshair quad's remembered row anchor. A refusal says "Bound: ... is
  no live reference any more", twelve times a session at most.
- Tests: held_name_test (the take frame by frame; 4 red on the old rule), ref_fingerprint_test
  (the crash's bytes; 5 red on the old rule). Cost: one ReadProcessMemory more per bound read,
  not measured.
- **Headset, 2026-11-29 evening (DLL dafed7ec):** Nadi - "der crash fix ging! hab getestet."

