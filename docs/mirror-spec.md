# A mirror on the tablet (feasibility and plan, 2026-11-28; stage 1 built, section 11; stage 2 built, section 12; stage 3 and the steady picture built, section 13; stage 4, the depth, built, section 14; its two faults fixed, section 15; the water's offset and the near sky, section 16; the head turned with the headset and the glass steadied in the room, section 17; the face made the headset's frame, section 18; the mouth following the voice, section 19; the tablet's camera - selfie, back lens and photos - built, section 20)

The wish (Nadi, 2026-11-28): "neues feature: im inv egal wie eingestellt, gibts oben am ende ein
neuen tab: spiegel, das gibt mir ein echtes spiegel erlebnis und ich kann mich selber ansehen und
den hintergrund wie bei einem echten spiegel, vll mit leichtem dust shader drüber, whl durch ne
kamera."

In English: on the tablet (the inventory held in the hand, `docs/inventory-tablet-spec.md`),
whatever its settings, one more tab at the end of the tabs at the top: Mirror. It shows the player
and what is behind them as a real mirror would, perhaps with a light dust layer on the glass.

Labels, as in the other specs: [R] read in OBVR's code or in the EXE's decompile
(`../OBNG/re/export/rea-all/functions/0x<address>.c`), [M] measured (with the run named),
[D] derived from those, [G] guessed. Every cost number below that is not [M] is a guess until
stage 2 measures it.

## 1. Verdict

**Feasible, large in total, in five stages.** A true mirror needs two more world renders a frame
(one for each eye) while the mirror is on screen. The engine already has the call that renders the
world into a texture of its own, and OBVR already runs the engine's world render a second time with
the camera moved (the dual pass, the menu-world probe). The parts that are new are the mirror's
camera, the per-pass switches (the player's head shown, the clock held, the bone palettes rebased),
and the mirror page on the tablet.

The frame cost is the open question. My estimate is 2 to 4.4 ms of CPU a frame while the mirror is
shown, and nothing while it is not [G, from the [M] pass costs in section 5]. The first world-render
stage measures it before the rest is built.

## 2. What exists and is reused [R]

| Piece | Where | Use for the mirror |
| --- | --- | --- |
| The tablet drawn into each eye as textured pieces, against the game's depth, per eye, from the eye's capture | `render/TabletQuad.h/.cpp` (`DrawIntoWorld`, `TabletQuadPiece`, `kTabletPieces` = 14), called from `HeadsetRenderer::CaptureEye` | the mirror page is one more piece, its texture the eye's own mirror picture |
| The tabs at the page's top edge (page, figure) and the click on them | `vr/TabletLogic.h` `SetFigureTab`, `TabletTabAt`, `TabletTabState`/`StepTabletTab`; `vr/MenuPlace.h` `StepTabletTabs`; `vr/HandMode.cpp:1010` | grows to three tabs; today the strip exists only with `[Tablet] Figure=tab` |
| The game's paper decoded on the CPU and kept as a managed texture, made at the main menu | `vr/TabletPaper.h`, `TabletQuad::Prepare` (13.4 ms once, section 7 of the tablet spec [M]) | the same way for the dust texture |
| Each eye's camera and both controllers' poses in the game's world, per eye | `render/ControllerModels.h` `WorldView` (`eyePos`, `eyeRot`, `hands[]`, `unitsPerMetre` 70) | the mirror's plane (the tablet's corners) and the eyes to reflect in it |
| A second engine world render with the camera moved and the frame clock zeroed | `render/SceneRenderHook.cpp` `HookedRenderScene` (dual pass, lines 429-565) and `RunMenuWorldProbe` (lines 669-707: calls the trampoline with no OBVR callbacks) | the mirror passes are the same kind of call |
| The bone lock: a second render's palettes replaced by the first's, shifted by the camera's move | `render/BoneRebase.h` (palettes are camera-relative, rotation the same in both renders) | the mirror passes need it, with the shift between the eye's camera and the mirror's |
| Culling capture and replay between two renders | `render/CullingSync.h` (`BeginCullingCapture`, `BeginCullingReplay`) | the second mirror eye can replay the first mirror eye's set |
| The actor shadow maps kept for a second render | `render/ShadowShareHook.h` (`[Render] ShareActorShadows`) | the mirror passes keep the eye pass's maps |
| The water reflection rendered once and reused by the second eye | `render/WaterReflectionHook.cpp` (`ShouldRenderWaterReflection`, `NoteWaterReflectionReused`) | the mirror passes reuse it too |
| The head hidden for the draw: Bip01 Head's world transform at scale 0, and the FaceGen node's hidden bit for the world render | `game/PlayerBody.cpp` `HideHeadForThisDraw` (`CollapseForThisDraw`), `game/HeadCullLogic.h`, `[Body] HideHead`/`CullHiddenHead` (both default on, `core/Config.h:213-217`) | undone for the mirror passes only |
| The profiler's spans per pass | `perf::Profiler`, `EventType::ScenePass` | one more span type for the mirror passes |

Naming: OBVR already has `render/EyeMirror` (the eye copy and the monitor window), `game/BoneMirror`
and `vr/SheathMirror` (left-handed play). The new code should carry another word, for example
`MirrorGlass`, so a search for "mirror" does not mix them up.

## 3. The engine side [R]

### 3.1 The world into a texture

- `OSGlobals::RenderScene` 0x0040C830 (`__thiscall`, one argument, a `BSRenderedTexture*` or 0;
  OBVR's `kRenderScene`, `game/GameAddresses.h:1045`) is the world render. Its order
  (`0x40c830.c`; `../OBNG/knowledge/culling-and-draw-setup.md` "The scene pass as a boundary"):
  the water pre-pass `0x0049E880` (outdoors, or a cell with water), the actor shadow maps
  `0x004073D0` (always), the first-person node `0x00660110(1)` hidden for the main scene, the
  target chosen, the main scene through NiDrawScene `0x0070C0B0(camera, scene, cullingProcess, 0)`,
  a first-person pass with a swapped accumulator, image space `0x007B48E0`, release.
- With a texture argument the engine draws into its own texture: `0x0040D160` makes a texture of
  kind 5 (`0x007C23C0(renderer, 5)` into `DAT_00B333E8`), sets the main camera's port
  (`[0x00B333CC] + 0xDC`, +0x110..+0x11C) to the texture's share of the current target, calls
  `0x0040C830(texture)` and resets the port to 0, 1, 1, 0. That is the engine's own recipe for
  "the world in a smaller texture" (`0x40d160.c` lines 38-124).
- Inside `0x0040C830`, the texture argument decides the end (lines 105-113, 310-343):
  - with image space on (byte `0x00B42F3E`), the world goes into a frame-sized texture of kind 4
    and image space writes the result into the argument (`0x007B48E0(renderer, frameTexture,
    argument)`);
  - with it off and a multisampled target (`1 < DAT_00B34FC0`), the world is drawn into the
    current target and copied into the argument's surface through the device's vtable +0x88,
    which is `IDirect3DDevice9::StretchRect` [D: slot 34 of the interface];
  - with it off and one sample, the argument's target is set (`0x007D7280(7, ...)`); what that
    call does is not read.
  - [D] On the multisampled route without image space the world is drawn into the back buffer
    first, so a mirror render on that route destroys whatever eye picture is still there. On the
    image-space route the back buffer is not the target [D, not checked].
  - **Corrected by stage 2's reading (section 12):** with image space on and antialiasing on (the
    owner's route) the world is drawn into the back buffer too, and image space then maps the
    whole frame into the argument. The image-space route leaves the back buffer alone only with
    one sample.
- A texture of any size: `0x007C2420(renderer, size, format, usage, x)` makes a square one through
  `0x007C1B50(renderer, width, height, format, usage, x)` (`../OBNG/knowledge/water-reflections.md`).

### 3.2 The water reflection (the engine's own planar reflection)

`WaterManager::RenderReflections` 0x0049BEF0, called from `0x0049E880` inside the world render
(`0x49e880.c:106`). Mirrored camera about z = the water's height, a 256 x 256 map (OBVR's
`[Render] WaterReflectionMapSize`), the clip plane carried into clip space with
`D3DXPlaneTransform` and `D3DRS_CLIPPLANEENABLE`, and a culling process of its own
(`TESWaterCullingProcess` 0x0049CBF0) that drops statics, actors, trees and items unless the INI
asks. It hides the first-person node (`0x00660110`) and the outer ring of cells for the pass. All of
it is in `../OBNG/knowledge/water-reflections.md`. OBNG measured the pass at 6-13 draws a frame
(`culling-and-draw-setup.md` "The reflection pass takes the eye pass's finish") [M]: it is cheap
because it leaves almost everything out.

What it teaches for the mirror [D]:
- The engine can render the scene from a second camera into its own target in the same frame. The
  entry it uses is not exposed as a function (it builds the camera, culls and draws inline), so
  calling it with another plane is not an option. `0x0040C830(texture)` is the reusable entry.
- The water's culling cannot be borrowed: a mirror has to show actors, statics and the player.
- A mirror camera is built the way the water's is: a proper rotation (no mirrored axes), so the
  triangles keep their winding, and the picture flipped left to right where it is shown.

### 3.3 Why the dual pass's tools are needed

- The bone palettes are camera-relative, and a second render of the frame takes some rows from the
  first unchanged (`render/BoneRebase.h`, the 2026-08 collapse). A mirror render after the eye's is
  a second render. Its rows need the rebase with the shift between the two cameras. The rotation
  part is world-relative and the same in both [R comment in BoneRebase.h], so the rebase should
  hold for a rotated mirror camera too [D, not tested].
- Time-driven updates inside the walk advance by the frame delta. The dual pass zeroes it
  (`kFrameSecondsAddress` 0x00B33E9C) for the second render, and the mirror passes must too.

## 4. The player in the mirror [R/D]

What the eye pass draws today:
- The third-person body under the headset (`game::ShowPlayerBody`), with the head collapsed to a
  point (`CollapseForThisDraw`: the world transform recomputed at scale 0, the local scale put
  back) and, with `CullHiddenHead`, the FaceGen node hidden for the world render; the bit is
  cleared again in `afterWorldRender` (`game/HeadCullLogic.h`).
- With the body IK (default on) the body's arms reach the pinned hands. The hands the player sees
  are the first-person arms laid onto the body's (`docs/player-body-spec.md` "The arms"); the body's
  own hand models and what hangs on them are hidden.

What the mirror pass must change, and only for its own render:
- **The head, face, hair and helmet.** Recompute Bip01 Head's world transforms at its real scale
  (`UpdateNodeTransforms(head)`) and take the FaceGen hidden bit off before the mirror render. Put
  the collapse back after it, if any eye render still follows. The helmet is skinned to the head's
  bones and the hair is a FaceGen part, so both come back with these two steps [D]. The cost is
  one subtree update a mirror pass [G: small, unmeasured].
- **The step back under a bowed head.** The body steps back when the head looks down by more than
  20 degrees, up to 8 units (11 cm) looking straight down at the default near plane
  (`game/BodyPlacement.h` `kLookDownStartDegrees`, `LookDownBackUnitsFor`). In the mirror, a head
  bowed over a low tablet would sit slightly in front of its neck. With a hand mirror held at face
  height the head is level and the shift is 0 [D]. Proposed: leave it, and check it in the headset.
- **The hands.** The first-person pass inside `0x0040C830` draws the first-person node from the
  mirror's camera, so the hands are where they are in the world [D]. Whether that pass clears the
  depth first is not read. If it does, the hands draw over the body in the mirror. A hand in
  front of the body from the glass's side looks right either way; a hand behind the body would not
  [G].
- **What the mirror does not show.** OBVR's own pieces (the tablet itself, the controller models,
  the laser, the hand HUD) are drawn into the eye pictures, not into the world, so they are not in
  the mirror. Real hand mirrors do not show themselves either; the hand holding it shows at the
  glass's edge.
- **`[Body] Visible=0`.** No body in the world, so the mirror shows only the hands and the room.
  That is the owner's decision (section 9).

## 5. Optics and frame cost

### 5.1 What a true mirror needs [D; the method from the sources below]

For each eye: the eye's position reflected in the glass's plane; a camera there whose forward is
the glass's normal (into the mirrored world) and whose up is the glass's up; an off-axis frustum
through the glass's four corners (`NiFrustum` l, r, t, b as tangents, as OBVR's water code writes
them); the near plane at the glass. Because the image plane is parallel to the glass, the picture
maps onto the page with plain texture coordinates (u flipped), and the near plane is the clip
plane, so nothing behind the tablet in the real world shows in the mirror. No oblique clip plane is
needed. Sources: Kooima, "Generalized Perspective Projection" (cited in Wikibooks, Cg
Programming/Unity/Projection for Virtual Reality); Arm's Unity VR guide, "Stereo reflections":
"the reflection must be computed individually for each eye. If both eyes are shown the same
reflection, users quickly notice that there is no depth in the reflections"
(support.arm.com/documentation/102117/0100/Stereo-reflections).

The glass is the tablet's page: its corners are known each frame in the holding controller's frame
(`TabletQuadPiece::corners`), and the controller's pose in the world is in `WorldView::hands`. The
mirror passes must use the same pose the page is drawn with in that frame. Otherwise the
reflection slides on the glass by the pose's change between the two reads [D].

When to skip a frame's passes: the mirror tab is not chosen, the tablet is down, the eye is behind
the glass's plane, the glass is edge-on, or the page is outside the eye's view. Then nothing is
rendered and the page shows the last picture or plain glass [D]. This is what keeps the cost at
zero most of the time.

### 5.2 What a pass costs today [M]

| Run | What | Per pass | Per frame |
| --- | --- | --- | --- |
| single-pass-gold-road-off/20261104-153026 | dual pass, outdoors, Gold Road | 2.40 ms | 4.80 ms |
| single-pass-gold-road-on/20261104-152647 | single pass (default since 2026-11-12) | - | 3.26 ms |
| single-pass-measure-off/20261104-144236, -150032 | dual, the Walkers scene | 2.94-3.23 ms | 5.88-6.46 ms |
| single-pass-measure-on/20261104-145734, -150318 | single, the Walkers scene | - | 4.19-4.26 ms |
| performance-spec.md section 0 | a pass empty / with five people, instruments off | 0.72 / 2.85 ms | - |

All from `docs/single-pass-stereo-spec.md` and `docs/performance-spec.md`. These scenes ran at
75 Hz, held at the vsync with 4.6-7.9 ms of `poses_wait` (idle) left. A frame is 11.1 ms at 90 Hz
and 13.9 ms at 72 Hz. Nadi's heavy Windows places are GPU-bound already, at 15-19 ms of GPU in a
25 ms frame (`docs/dynamic-resolution.md`).

### 5.3 The mirror's pass, estimated [G]

- A mirror pass sees a cone of about 46 degrees (a 0.34 m page at 0.4 m), against the eye's
  100 degrees or more, so it culls more and draws less. Its fixed share stays: the shadow maps if
  not shared, the walk, the first-person pass, image space. Guess: 40-70 % of an eye pass, so
  1.0-2.2 ms. Both eyes: **2.0-4.4 ms a frame.** The second eye replaying the first's culling
  takes some of that back (unmeasured).
- GPU: two pictures of about 1024 x 1088 are 2.2 Mpx against the two Dream Air eyes' 27 Mpx, about
  8 % more pixels. Harness runs showed the GPU time following the draw count more than the pixels
  (`docs/dynamic-resolution.md` [M]), so the draws are the GPU's cost too.
- Sharpness: the page at 0.4 m covers about 46 degrees; the Dream Air's 4036 px give roughly
  35-40 px a degree [G: the lens' spread not read], so about 1700 px across. 1024 is a little softer
  than the world; 1536 matches it at about twice the pixels.

## 6. Options

| | What the player sees | Built new | Risk | Frame cost while shown | Test cost |
| --- | --- | --- | --- | --- | --- |
| A. The menu figure, mirrored and turned to the head | the inventory's paperdoll (a copy of the player in its idle, `menu-paperdoll.md`) on the page, flipped; no room behind, not the real hands or head | a flip and a turn of the figure's holder (manager +0x60, OBVR moves it already) | low; it does not show the player's real pose | ~0 | unit + harness; small |
| B. A selfie screen | one camera at the tablet looking back, a flat picture like a video call; does not change as the head moves relative to the tablet | one extra world pass, a symmetric frustum | the engine route (3.1), the palettes, the head | +1.0-2.2 ms [G] | medium |
| C. A cyclopean mirror | the reflection from between the eyes, the same picture in both eyes: right parallax as the head moves, no depth, reads as a screen showing a mirror | B plus the off-axis frustum | as B | +1.0-2.2 ms [G] | medium |
| **D. A true mirror, each eye every frame (recommended)** | a real mirror: depth in the reflection, the room behind, the player's face, hair, helmet and hands as they are | C for each eye; per-eye textures on the page; culling replay for the second eye | as B, and the cost doubled | +2.0-4.4 ms [G] | large: unit, harness (eye dumps, film), measurement run, headset |
| E. D with the eyes taking turns | each eye's reflection renewed every other frame (36-45 Hz) | D plus a scheduler | the reflection may jitter or trail when the tablet moves (headset) | +1.0-2.2 ms [G] | D plus a headset check |
| F. D through OBNG's draw-twice | as D, both mirror eyes in one walk | OBNG's eyes API called inside a nested render; one frustum covering both glasses and projective texture lookups | OBNG work; unknown whether it can run inside a texture render | maybe +1.3-3 ms [G] | huge |

**Recommended: D.** It is the only option that gives what was asked: a real mirror with depth,
the room behind and the player's own face. A and B look like a picture on a screen, and C's flat
reflection is the fault Arm's guide warns about. D costs one more extra world pass a frame than
C. That cost is paid only while the mirror tab is shown and the glass is in view. Short glances
at oneself are the use, so a slower frame then is easier to accept than a flat mirror. E stays as
the fallback setting in case stage 2's numbers say D does not fit. F is the optimization for later
if the cost hurts.

## 7. Design of D

- **The tab strip in every mode.** `[Tablet] Figure=tab`: page, figure, mirror. `beside` and
  `off`: page, mirror (the strip that is now only in the `tab` mode stands on the page's top edge in
  every mode). The tab state becomes an index (page, figure, mirror) in place of `showFigure`. A
  popup over the page shows the page, as now. A tap on the mirror's tab reaches nothing of the
  game's. The right stick's page flick leaves the mirror for the next page (proposed).
- **The mirror page.** The page's rectangle on the face. Pieces per eye: the glass (the eye's
  mirror texture, u flipped), the dust (below), the paper frame around it. `kTabletPieces` grows
  from 14.
- **The passes.** Inside `HookedRenderScene`, after the frame's eye render, through the trampoline
  as `RunMenuWorldProbe` does (no OBVR callbacks, no scene-call tick): for each eye, the mirror
  camera written into the main camera (transform and frustum, and the port per the engine's own
  recipe of `0x0040D160`), the clock zeroed, the bone lock in replace mode with the mirror's
  shift, the water reflection reused, the actor shadows shared, the head shown, then
  `0x0040C830(mirror texture)`. Everything put back after.
- **When in the frame.** Best: between the eye render and the eye captures, so the reflection is
  this frame's. That only works on routes where the mirror's render leaves the back buffer alone
  (3.1). Where it does not (multisampled, no image space [D]), the passes run after both captures.
  The reflection is then a frame late on the page, as the tablet's 2D content already is
  (tablet spec section 7). Stage 2 decides per route.
- **Size.** One texture per eye, 1024 a side to start (`[Tablet] MirrorSize`). The port is cut
  to the page's size in the eye that frame, so a far tablet costs fewer pixels.
- **The dust.** A texture made once on the CPU at the main menu, like the paper (no file to ship,
  no shader): sparse specks and a few faint smudges, premultiplied, 5-12 % alpha, drawn as one
  blended piece over the glass. Also a slight darkening (a real mirror reflects about 90 %) through
  the piece's tint. The tablet's pieces already blend premultiplied, so no engine shader work is
  needed. `[Tablet] MirrorDust` on or off.
- **`[Tablet] InScene=0`.** The overlay cannot hold a per-eye picture the way the scene pieces do,
  so the mirror page is drawn in the scene in that mode too. The other pages stay on the overlay.
- **The instrument.** A profiler span per mirror pass, and a log line when the mirror closes:
  passes rendered, skipped and why, mean and worst ms.

## 8. Stages

Each stage: pure logic with every flow in a unit test first, then the wiring, then a harness
scenario on Linux (`--headless --no-steamvr --parallel`, `--exclusive` for the timings), then the
headset.

| Stage | What | Cost | Where the risk sits | Test | Model and effort |
| --- | --- | --- | --- | --- | --- |
| 1 | The tab strip in every Figure mode with the Mirror tab; the mirror page as dark glass with the dust and the frame (no world render yet); the tab state as an index | small | none in the engine; the tab's look in the headset | `tablet_test` (three tabs in each mode, the tab step, a popup), `menu_place_test`; harness `tablet-mirror-tab.txt` (tap each tab, eye dumps) | Sonnet 5.5 medium: ordinary code on known patterns |
| 2 | One mirror pass a frame (the left eye's reflection, shown to both eyes for now) into an engine texture: `vr/MirrorGlassLogic.h` (the reflected eye, the camera, the off-axis frustum, every refusal), the route of 3.1, the clock, the bone rebase, water reuse, shared shadows, the profiler span | large | the engine: which target each route writes (3.1), the palettes in a third render, the first-person pass's depth, the port on the single-pass frame | `mirror_glass_test` (reflection, frustum, behind the glass, edge-on, out of view, degenerate corners); harness `tablet-mirror.txt` (eye dumps: the room behind the player in the glass; with and without image space; MSAA 0 and 4); `tablet-mirror-perf.txt --exclusive` in the Walkers scene and on the Gold Road, mirror on against off | Opus 5.5 xhigh: engine unknowns with hard reasoning; Fable 5.2 high if Opus stalls on the route |
| 3 | The player in the mirror: the head, face, hair and helmet for the mirror pass only, the collapse back after it | medium | that a world-transform update between renders is what the skinned head draws with [D]; the step back under a bowed head | `head_cull_test` and `body_*` flows for the per-pass switch; harness `tablet-mirror-self.txt` (the face in the glass's eye dump, the eye pass still headless); a film (`--record`) of the head turning | Opus 5.5 high: engine state across passes |
| 4 | Per eye: the second mirror pass, the culling replay from the first, each eye's own texture on its page; E (eyes taking turns) as a setting if stage 2's numbers ask for it | medium | the cost (measured here); the culling replay from a widened frustum | `mirror_glass_test` (both eyes, the turn-taking schedule); the perf scenario again; disparity of the two glasses' eye dumps (as `tools/disparity.ps1` reads the eyes) | Opus 5.5 high |
| 5 | The trims and the words: skip when not seen, the port cut to the page's size, the settings rows and help lines in player words, the log line | small | none | unit flows; the perf scenario with the tablet turned away (cost 0) | Sonnet 5.5 medium |
| 6 | The headset | one session | the feel: depth, a trailing reflection, the dust, sharpness at 1024, the frame rate in a busy place | Nadi | - |

Total: large. Stage 2 carries most of the risk and settles it: if its pass costs more than about
2.5 ms in the Walkers scene, D becomes E before stage 4.

## 9. Decisions that are the owner's

1. **True per-eye mirror (D) or a screen (B/C)?** Recommended: D. It is what "echtes Spiegel
   Erlebnis" means, and the screens look flat.
2. **Both eyes every frame, or taking turns (E)?** Recommended: every frame, decided again on stage
   2's numbers.
3. **The mirror's sharpness:** 1024 a side (recommended to start), 768 cheaper, 1536 as sharp as
   the world.
4. **How far the mirror shows:** the full view distance (recommended; measure first) or a short far
   plane for speed.
5. **The world keeps running** under the tablet as it does now, and pauses for a message box or a
   book. The mirror then shows the popup's page. Recommended: as now.
6. **Dust on by default?** Recommended: on, light, with a switch.
7. **The tab's name and place:** "Mirror", the last tab at the top, with a small drawn glass as its
   picture. A live picture on the tab would cost the passes all the time, so no.
8. **`[Tablet] Enabled=0` (the traditional inventory):** no tablet, no tabs. Recommended: no mirror
   there. A floating mirror before the menu would be a separate piece of work (medium).
9. **`[Tablet] InScene=0`:** recommended: the mirror page drawn in the scene anyway.
10. **`[Body] Visible=0`:** recommended: the mirror shows what is in the world (hands, no body).
    Showing the body for the mirror only means placing it every frame the mirror is up (medium).
11. **Heavy places already over budget:** accept the slower frame while looking in the mirror, or
    drop to E or a smaller picture by itself there. Recommended: drop by itself, through the
    same measurement dynamic resolution uses.

## 10. Not verified

Stage 2 read the engine side of the first five points; section 12 says what was read and what
stays open. Before stage 2:

- The mirror pass's cost: every number in 5.3 is a guess.
- Which target `0x0040C830(texture)` draws into on each route, and whether it leaves the back
  buffer alone (3.1). `0x007D7280` and `0x007D6FE0` are not read. *(Read in stage 2: 12.2.)*
- Whether the bone rebase holds for a third render from a rotated camera (3.3). *(Derived in
  stage 2, not seen: 12.2.)*
- Whether the first-person pass clears the depth (section 4). *(Read: it does, 12.2.)*
- Whether OBNG's single-pass draw stays out of a texture render when no eyes are set (the eyes are
  set only around the main render in `HandOverEyes`; [D] that it then draws once). *(Read: 12.2.)*
- Whether the actor shadow share and the water reuse can be triggered from a pass that is not the
  dual pass's second eye (both hooks key on the dual pass's state today). *(Built for the shadows;
  the water is rendered again: 12.2.)*
- The px-per-degree of the Dream Air's lens.
- The headset feel of all of it.
- Mobbin was not checked for the tab's look: the Mobbin MCP is not authenticated in this session.
  The tab reuses the tablet's existing tab style, so there is no new layout to compare.

## 11. Stage 1 as built (2026-11-28, branch mirror-1128)

Asked and approved by Nadi, 2026-11-28: stages 1 and 2; the recommendations of section 9 stand
(name "Mirror", the last tab, a small drawn glass, no live picture, dust on by default and light,
no mirror with the traditional inventory). Stage 2 is built since (section 12). What stage 1 built is the tab, the page
and the way in for the reflection.

**What the tab strip is [R].** OBVR's own, not the game's: pieces of the tablet's quad drawn into the
eyes (`render/TabletQuad.h`, textured and plain quads on the holding hand), laid out in the layer's
pixels on the page's top edge (`vr/TabletTabStrip.h` `SetTabs`), clicked by the finger's tip or the
beam on the same face (`vr/MenuPlace.h` `StepTabletTabs`). It was only there with `Figure=tab`, with
two tabs. Now it is there in every figure mode, `page, [figure], mirror`: `vr/TabletTabs.h` `TabsFor`
decides which (the figure's only with `Figure=tab` and a figure fitted behind it; the mirror's with
`[Tablet] Mirror`; one tab alone is no strip). The tab state is an enum (`TabletTab`), not
`showFigure`.

**Built.**
- `vr/TabletTabs.h` (pure): the tabs of a frame, the click's choice with its refusals (a popup over
  the page shows the page and the choice waits; a tab the strip no longer has is forgotten; the
  tablet closed gives the page), the page turn that leaves the mirror.
- `vr/TabletTabStrip.h` (pure): three tabs at 0.28 of the page's width on its top edge, the third
  inside the page's width; `MirrorTabToLayer`: a press on the glass or a tab reaches nothing of the
  game's.
- `vr/MirrorPage.h` (pure): the frame (0.05 of the page's width), the glass inside it, the tab's
  small hand mirror (a rim and its glass), `GlassTexCoords` (the reflection's rectangle, u flipped).
- `vr/MirrorDust.h` (pure): the dust texture's texels, 256 by 256, the same every time: 2 by 2 texel
  specks of 5 to 12 percent alpha and six faint smudges of at most 5 percent, pale grey,
  premultiplied. Made once on the CPU like the paper (`TabletQuad::Dust`, with `Prepare` at the main
  menu, else at the first draw), drawn as one blended piece over the glass with the tablet's
  premultiplied blend. No shader, no file.
- The game's page underneath is not touched: no key, no click, no scroll reaches it while the
  mirror is shown (`MirrorTabToLayer`, `KeepMirrorFromGame`); a page turn by the right stick leaves
  the mirror (the proposal of section 7) and goes on to the game as it always did. A popup over the
  page shows the page; the mirror comes back when it goes.
- Settings: `[Tablet] Mirror` (default 1; 0 takes the tab away) and `[Tablet] MirrorDust` (default
  1); on the settings page, in "Laser & wrist menus" after "Hand menu in the world": "Mirror on the
  hand menu" ("A mirror tab at the end of your hand menu's tabs") and "Dust on the mirror" ("A
  light layer of dust on the mirror's glass"). `OBVR.ini` documents both.

**Where stage 2 hands in, and how it asks [R].**
- Asking: `render::TabletQuad::MirrorPage()` (through `HeadsetRenderer::MirrorPage()`) returns
  `MirrorPageState`: `up` (the mirror's page is shown this frame, the tablet drawn into the eyes,
  no popup over it) and the glass's four corners in the holding controller's frame (OpenVR's axes,
  metres; top left, top right, bottom left, bottom right). Render only when `up`.
- Handing in: `HeadsetRenderer::SetMirrorGlass(left, right, uv)` (`TabletQuad::SetMirrorGlass`): an
  `IDirect3DTexture9` for each eye (one alone is shown to both) and `MirrorGlassUv` (the part of the
  texture the glass shows, left, top, right, bottom in 0..1). The glass piece (index
  `kTabletMirrorGlassPiece` = 18) is then drawn with that texture, u flipped, in place of its dark
  colour (`TabletQuad::DrawIntoWorld`). The texture must be premultiplied or opaque, as the layer's.

**Deviations from the spec, with the reason.**
- `[Tablet] InScene=0`: stage 1 has no Mirror tab there (section 9, point 9 recommended the mirror
  page drawn in the scene anyway). The strip is made of the scene's pieces and the overlay is
  composited over the scene, so a scene-drawn mirror page would lie behind the overlay's picture of
  the page. Showing it needs the overlay's page hidden while the mirror is chosen, which needs a
  strip on the overlay too. Not built; a decision for stage 2 with the render route in hand.
- The dust is drawn over the glass only; the "slight darkening" of section 7 is the glass's own dark
  colour for now and becomes the piece's tint when the reflection is there.

**Tests.** Written first and run red on stub headers: `tablet_tabs_test` 26 failing checks,
`mirror_page_test` 15, `menu_place_test` 7 (the Mirror tab in the hand mode; one more fix found by
it, `KeepMirrorFromGame`), `tablet_test` 4 (the strip moved to `SetTabs`), `config_test` 3 (the two
settings and the INI's documentation of them), `settings_list_test` 1 (the pinned rows). Green after:
`tablet_tabs_test` 58 checks, `mirror_page_test` 23, `menu_place_test` 120 (11 new). The whole suite:
332 of 334 pass; the two that fail are the known ones (`water_visual_harness`, `grass_flicker_map`:
no numpy on this machine). Scenario `tools/hand-scripts/tablet-mirror-tab.txt` written for the three figure modes,
**not run** (Linux harness).

**Not verified.** How the tab, the frame, the glass and the dust look in the headset (the colours,
the tab's picture, the dust's size and strength); whether the coplanar pieces z-fight in the eye
(the figure's paper pieces draw the same way); the finger's place on the third tab; the dust
texture's creation cost (measured by the log line "the mirror's dust made on the CPU", not yet
read from a run). The unrolled tablet (`share` below 1) draws the mirror page cut like the others.

## 12. Stage 2 as built (2026-11-28, branch mirror-1128)

One reflection a frame on the glass: the world rendered by the engine from a camera behind the
glass, copied into a texture of OBVR's own and drawn on the glass piece. Not run in the game yet:
everything below about the running game is [D] or [G] until the owner's next session.

### 12.1 What the player sees with this build, and what not

- The Mirror tab's glass shows the world as a mirror held there would: the room behind the player,
  the people in it, the player's body from the neck down, the player's hands. 90 percent bright,
  the dust over it. The picture follows the head and the tablet.
- One picture for both eyes, made from between the eyes (the cyclopean eye reflected). It has the
  right parallax as the head moves, but no depth: it reads flatter than a real mirror, like a
  screen showing one. Expected; stage 4 gives each eye its own.
- No head, face, hair or helmet in it: the head stays hidden for every render of the frame, the
  mirror's too. Expected; stage 3 (built since, section 13.1).
- A frame late: the pass runs after the frame's eye pictures are taken (12.2, point 1), so the glass
  shows the previous frame's reflection. The tablet's page lags the same way already.
- The hands are drawn over everything in the mirror (the engine's first-person pass clears the
  depth first, 12.2 point 2): a hand behind the reflected body would show in front of it.
- The glass turned away from the eyes: dark (no old picture on its back). Edge-on, or out of both
  eyes' view: the pass is skipped and the glass keeps its last picture (it is not seen then).
- The first frame after the page opens on a single-pass frame shows the dark glass: the pass waits
  one frame for the bone rows (12.2, point 2).
- `MirrorWorld=0` (settings page: "Live mirror" off): the dark glass of stage 1.
- The monitor (not the headset): while the mirror renders, the back buffer it shows carries the
  mirror's picture in its top left corner over the frame (12.5).

### 12.2 The five unknowns: what was read, what was decided

**1. Which target the world render draws into.** Read in the decompile and OBNG's instruction-level
map of RenderScene (`../OBNG/re/functions/0x0040C830.md`, branches B8, B9, B17, B18, B43-B48) and
the callees: `0x007D7280(flags, group)` begins an offscreen frame (renderer +0x204 := 1 through
vtable +0x130) when no frame is open, then sets the group through `0x007D70A0` -> `0x007D6A80(group,
flags)`; `0x007D71C0` is the same for the default group (+0x200); `0x007D72D0` pops the group stack
(`0x007D7150`) and ends an offscreen frame (vtable +0x134); `0x007D6FE0` is a rendered texture's
group (`[this+8]`, or one picked through its +0x20 object); the image-space copy `0x00803E40`
begins its output group only while +0x200 and +0x204 are both 0 [R]. The routes for a texture
argument [R]:

| Image space | Samples | The world drawn into | Then |
| --- | --- | --- | --- |
| on | 2 or more (the owner's) | the back buffer (renderer vtable +0x7C, 0x0040CA36) | StretchRect of the whole back buffer into a frame-sized texture of kind 4 (0x0040CF5D), image space from it into the argument |
| on | 1 | the kind-4 texture (its port scaled by the engine when the sizes differ) | image space into the argument |
| off | 2 or more | the back buffer | StretchRect into the argument (0x0040D043) |
| off | 1 | the argument's own group | nothing |

The owner's route [R in his OBVR.log of 2026-11-28 08:27]: "back buffer ... 8072x3376 ...
samples=2", the scene's target set from 0x0040CA48 (the multisampled branch of the image-space
route) and image space from 0x0040CF73. So on his machine a world render overwrites the back
buffer whether it is given a texture or not, and image space maps the whole frame into the
argument: a 1024 texture would need the world drawn over the whole 8072x3376 frame. This corrects
section 3.1.

Decided: not the texture argument. The pass takes the eyes' own route (argument 0), with the main
camera's port cut to the picture's size in the frame's top left corner
(`vr::MirrorPortFor`; the engine writes no port on the multisampled route, and on the one-sample
image-space route only when its texture is not frame-sized, B11/B12), and copies that corner into
OBVR's own texture with StretchRect, as the eye captures copy (render/EyeMirror.cpp). That is the
dual pass's mechanism: a world render into the back buffer, taken by a copy. It can disturb the
eyes' pictures only before they are copied, so it runs after both captures of the frame
(`HeadsetRenderer::BothEyesCaptured`), and the glass shows it a frame later. Without antialiasing
and with image space, the frame's copy leaves the frame open and the mirror's copy would draw into
no group (game/SceneFrame.h): the pass closes it first, as the dual pass does between its eyes
(`CloseSceneFrameBetweenPasses`, a no-op on the other routes). After the render it checks that
target 0 is the back buffer, as the second eye's capture does, and copies only then.

**2. The bone rebase, the culling replay, and what is reset.** Read in render/BoneRebase.h and
InterfaceRenderHook.cpp: the palettes' translations are relative to the render's camera (the
origin 0x00B3F92C; the rows that re-evaluate in a second render differ by exactly the camera's
step, which the dual pass measures and calibrates its sign from [M]), the rotations are world
rows, and a second render of a frame takes some rows unchanged or mixed up between look-alike
bodies (the collapse) [R]. The mirror's render is the frame's second (single pass) or third (dual)
render, so the bone lock runs in Replace mode with the shift from the recorded render's camera to
the mirror's: a translation whatever the mirror camera's turn [D, not seen]. A dual frame's first
pass always records; a single-pass frame did not, so it records now while the page is up (Capture
changes no upload; SceneRenderHook.cpp:314). That is decided at the previous frame's pass, so the
first frame with the page up skips the mirror ("eyes not captured"). The culling share (CullingSync)
is closed by the frame's own render, so the mirror culls with its own frustum [R]. The first-person
pass inside RenderScene clears the depth before the arms (renderer vtable +0x13C(0, 4) at 0x0040CE14,
when +0x200 or +0x204 is 1 and the byte +0x20C is 1 [R]; 4 the depth [G: Gamebryo's CLEAR_ZBUFFER,
the value not checked against a header]). The water stays on its single pass: its second-eye
replay (WaterReprojection.cpp, mode 2 the owner's) would lay the first eye's per-draw matrices on
the mirror's water draws, so the reflection map is rendered again inside the mirror's render (a
pass of 6-13 draws, `culling-and-draw-setup.md` [M]). The actor shadows: the mirror keeps the maps
the frame's world render drew (render/ShadowShare.h, under `ShareActorShadows`, the owner's 1).

What the pass changes and where each is put back (render/MirrorGlassPass.cpp RenderFromMirror,
line 169 on): its frustum (set at 210, back at 245) and the main camera's local transform, its
world recomputed after the frustum is in (215, back at 246); its port (218, back at 241); the
device's viewport, which the render leaves at the mirror's corner (saved, back at 239); the bone
lock's mode and shift (223, back at 236); the frame clock, zeroed inside `RunMirrorWorldRender`
(SceneRenderHook.cpp:749) and put back there. The camera moved is the NiCamera itself (the scene
graph's +0xDC, a leaf), the way the water capture moves it (WaterReflectionHook.cpp
RestoreCameraTransforms) - not the camera node, so nothing hanging off the node moves with it and
the camera hook's and the menu stand-in's state is untouched.

**3. The winding.** Read in `0x0049BEF0.c`: the water's camera takes the camera's columns 0 and 2
reflected about z (`0x0070FCC0` builds the matrix from (1,0,0), (0,1,0), (0,0,-1), `0x00710250`
applies it) and makes column 1 again as their cross product, so it stays a proper rotation; the
function writes no cull mode (its only render state is 0x98, the clip plane) [R, in the
pseudocode]. Done the same (`vr::MirrorCameraFor`, `vr::ReflectCameraRotation`): forward the glass's
normal, up the glass's up, right = forward x up, determinant +1; the picture comes out flipped and
the glass flips it back (`vr::GlassTexCoords`, stage 1).

**4. OBNG's single-pass draw.** Read in `../OBNG/plugin/src/RouteStereoDraw.cpp`: with no eye data
set `EyesForDraw` returns none and the draw takes the one-eye plan unless the test shift is set
(`PlanFor(settings, eyes != nullptr || TestMode())`); the owner's OBNG.ini has
`StereoTestEyeShift=0` [R]. OBVR clears the eyes right after the single pass's render
(RenderSinglePassFrame) and never sets them on a dual frame, so the mirror's render draws once [D].
The menu frames: the stand-in arms an ordinary dual frame (PrepareMenuFrameIfNeeded), whose
captures and afterWorldRender are the same callbacks as a world frame's [R]; the pass reads only
the main camera and the tablet's state, so it runs there the same way.

**5. Where the extra render enters.** `RunMirrorWorldRender` (SceneRenderHook.cpp:733) calls the
trampoline like `RunMenuWorldProbe`: no OBVR callbacks, no scene-call tick (the mirror's render
belongs to the frame's scene call), inside the frame's `g_rendering` bracket.

### 12.3 Where it runs in the frame

`AfterWorldRender` (CameraHook.cpp:7758) calls `RunMirrorGlassPass` first (7760): after
`afterSecondPass` - both eyes captured - and before the per-draw changes go back (the hidden head,
the dead body's shift). On the plain path (no second pass) nothing was captured and the pass
refuses. In order: the page's state (render/TabletQuad.h `MirrorPage`: up, the glass's corners, and
from this frame's captures where the glass went into each eye and on which hand pose), the decision
(`vr::DecideMirrorPass`), the texture (made once, MirrorPixels a side, the back buffer's format),
the render (RenderFromMirror), the copy (CopyToGlass), the hand-in (`SetMirrorGlass`, line 348),
the cost line.

### 12.4 The switches and the safety

- `[Tablet] MirrorWorld` (default 1; 0 the dark glass), read with the tablet's keys
  (core/ConfigTablet.cpp), in OBVR.ini, on the settings page as "Live mirror" ("The mirror shows
  the room behind you. Off, its glass stays dark"). `[Tablet] MirrorPixels` (default 1024, 256 to
  2048), in OBVR.ini only: a pixel count is not a player's setting.
- With the page not up the pass reads the page's state, hands back the dark glass once and
  returns: no render, no texture, no capture of bones, no change to the frame. Only while the page
  is up does a single-pass frame record its bone rows (no upload changes).
- The pass runs only on a frame that delivers its two captured eye pictures, both captured.
- The stage trace: the first three passes of a session write "Mirror trace:" lines - the glass, the
  eye's distance and facing, the camera and frustum, the picture's size; the camera set and the
  render starting; the render returned, the picture in the frame or not, copied or not. A log that
  ends in a crash or a lost device names the stage.
- Failures: three passes in a row whose picture did not reach the frame or whose copy was refused
  switch the pass off for the session; a texture that cannot be made, or a copy refused with a lost
  or removed device, at once. Each releases the texture, darkens the glass and writes one line,
  "Mirror: switched off for this session - <why>".
- The device: OBVR hooks no device reset; the texture is in the default pool like the eye copies,
  and a device that is not the one it was made on gets a new one (the old one released).

### 12.5 Reading the cost line

Every 90 frames with the page up, one line:

    Mirror: 90 frames up - 84 passes, 1.83 ms mean, 3.10 ms worst (CPU), 412 draws a pass, picture 704x528 of 1024; skipped 6 (out of view 4, facing away 2, edge-on 0, eyes not captured 0, loading 0, no glass 0, stopped 0, switched off 0)

(the numbers made up). The milliseconds are the pass's own CPU time, QueryPerformanceCounter around
the camera's setting, the engine's render, the putting back and the copy; the draws are OBVR's draw
counter across the render. "stopped" also counts a pass that could not start (no back buffer read,
no texture). With `[Performance] Enabled=1` the profiler's `mirror_pass` span carries the same pass
with its GPU time, and the bone lock's work of the frame is one `bone_lock` span. The decision rule
of section 8 reads off the mean: over about 2.5 ms a pass in the Walkers scene means option E (the
eyes taking turns) before stage 4; the worst says whether single frames stutter.

### 12.6 Tests

Written first, run red, then green (Windows, MSVC):

| Test | Red | Green |
| --- | --- | --- |
| `mirror_glass_test` (new, vr/MirrorGlassLogic.h): reflection of a point, a direction and a camera rotation with its handedness, the glass's plane, the camera and its off-axis frustum (centred, off to one side, tilted), the eye on, near or behind the plane, edge-on, the glass in view, the picture's size and port, the decision with every refusal and its order, the failure budget, the cost window, the trace | 87 of 115 checks failing (a stub header) | 115 |
| `shadow_share_test`: the mirror keeps a single-pass or dual frame's maps, draws with sharing off or at another scene call, its own draw never stands for the world's, the second eye's rule unchanged | 3 of 22 failing | 22 |
| `profile_logic_test`: the `mirror_pass` name | 1 failing | 110 |
| `config_test`: the two settings' defaults, reading and clamps, the INI documenting them | 5 failing | green |
| `settings_list_test`: the pinned rows with "Live mirror" | 1 failing | green, re-pinned |

The whole suite: 333 of 335 pass; the two that fail are the known ones (`water_visual_harness`,
`grass_flicker_map`: no numpy on this machine). Scenario `tools/hand-scripts/tablet-mirror-world.txt`
written (the tablet towards the face, nearer, turned away, edge-on, back, then `MirrorWorld=0`),
**not run** (Linux harness).

### 12.7 Not verified, and what settles each

- **The cost.** Nothing measured. The owner's next session: the cost line, and a capture's
  `mirror_pass` span.
- **That the engine honours an off-axis frustum** (independent l, r, t, b) in its projection and its
  culling planes: NiFrustum keeps them apart, but the projection builder (renderer slot 80 from
  SetCameraData 0x00701970) and the plane builder 0x00717A40 are not read for it; OBVR has only ever
  written symmetric frustums. If not, the picture sits shifted on the glass. Settled by the eye
  dump at the scenario's `mirror-towards` mark: the room in the glass meeting the room around it
  where it should.
- **That the glass's normal points at the eyes** as stage 1's corners are ordered (top left and top
  right as the page is read, derived). If it is the other way, every frame skips as "facing away";
  the cost line says so.
- **The bone lock for a turned camera.** Derived from the palettes' layout, not seen. Settled by the
  eye dumps: bodies in the mirror where they stand; a body a body-length off is the collapse.
- **What image space does on the mirror's render.** The frame is open when it starts (state 1), so
  the image-space copy begins no group of its own and draws into whatever is bound (`0x00803E40`).
  The capture's target check passes after a dual pass's second render on the antialiased route
  (it showed stereo, 2026-10-06 [M]); whether the mirror's corner carries the bloom is not read.
  With HDR (not the owner's: an effective sample count of 2 means no HDR,
  docs/vr-modding/rendering-and-stereo.md) a second image-space run a frame might move the eye
  adaptation; not read.
- **The monitor and a frame that turns flat.** After the pass the back buffer holds the mirror's
  corner over the frame, image-spaced again. The headset never takes it on a stereo frame; the
  monitor shows it while the mirror renders, and a frame that turns flat between the render and
  Present (a menu opening exactly then) would show it on the cinema screen for that frame.
- **The 2D pass after the mirror's render.** After two world renders the game's own later 2D pass
  draws nothing (vr/HeadTracker.h, `hudBetweenPasses`); the layer the tablet shows is captured
  between the passes (`HudBetweenPasses=1`, the owner's), so the page should not change. The
  scenario's layer dumps (pass on, then `MirrorWorld=0`) settle it.
- **Billboards and leaves in the mirror**: OBVR's facing hooks may turn them to the player's eye,
  not the mirror's camera; not read. **The water's reflection seen in the mirror**: the stable
  capture rebuilds the water's world origin from the camera node (`GetCurrentCameraWorldTransform`),
  which the pass leaves at the eye, so the reflection on water seen in the mirror may sit offset.
  **The sky and the distant land** are placed from the camera node too: up to a metre off at the
  horizon [D].
- **The pose the glass is drawn with** is the hands' pose of this frame's captures; the corners'
  frame is the one ControlsOut set before the render. The same pose the page is drawn with, as 5.1
  asks [R].
- The headset: the feel of a flat mirror, the frame of lag, sharpness at 1024.

### 12.8 Deviations from the spec, with the reason

- Not the engine's texture argument (section 7, "the passes"): on the owner's route it needs a
  full-frame render for any texture size and overwrites the back buffer anyway (12.2, point 1).
  The eyes' route into the frame's corner and a copy instead.
- After the captures, a frame late (section 7 allowed it per route): on the owner's route the
  render overwrites the back buffer.
- The size rule of stage 5 (the picture cut to the glass's size on screen) is built now, because
  the port has to be cut anyway.
- Section 8's stage 2 row said the left eye's reflection; built: the eye's middle, as asked for this
  stage.
- `MirrorPixels` (section 7 called it `MirrorSize`), and only in OBVR.ini.
- The glass turned away goes dark instead of keeping its last picture.

### 12.9 The first measurement: the owner's headset run (2026-11-28)

Build: main 40b7b34 (stages 1 and 2), the DLL deployed at 10:14. Log `OBVR.log` of the run ending
12:28 (Windows, Pimax, image space on, 2 samples). The owner: "ja spiegel geht wie erwartet, bis
auf: Kein Spieler Kopf im Spiegelbild [...] außerdem ist das bild super wackelig weil man es ja in
der hand hält, muss also stabilisiert werden."

| What | Value | Mark |
| --- | --- | --- |
| Cost lines | 40 (3597 passes in 3600 frames with the page up) | M |
| The pass's CPU time, the mean over all passes | 1.39 ms | M |
| The lines' means | 0.59 to 4.10 ms, most 1.15 to 1.4 ms | M |
| The worst single pass | 5.28 ms (the line with 4430 draws a pass) | M |
| Draws a pass | 182 to 4581, 1152 the mean over all passes | M |
| The picture | 695x744 to 957x1024 of 1024 | M |
| Skipped | 3 frames in all, each "eyes not captured" (the first frame after the page opens, 12.1); 0 out of view, facing away, edge-on, loading, stopped; no "switched off" line | M |
| The first passes' trace (log lines 9629-9649) | the glass 21.4 x 22.9 units, the eye 41.8 units in front of it (facing 0.96), the frustum -0.350 0.163 -0.003 -0.551 (off-axis), 474-477 draws | M |
| How the cost moves | with the draws (correlation 0.84 over the 40 lines), not with the picture's size (-0.15); a straight fit gives 0.93 ms + 0.40 ms per 1000 draws | D, from the M lines |

Read off it: the picture is the right way round, the off-axis frustum works and the glass's normal
points at the eyes (0 "facing away"), which settles three points of 12.7. The decision rule of
section 8 (over about 2.5 ms a pass means E): the mean is 1.39 ms, over 2.5 ms only in the busy
stretch of seven lines (2.02 to 4.10 ms, 1644 to 4581 draws). So D holds; the busy places are the
open point. The bone lock in the mirror's render: the trace frames show one hair-class row (c31)
rebuilt by the engine with a translation exactly the camera's shift away from its logged pair
(log 9634: delta -34.2 -58.7 47.7 against the shift 34.2 58.7 -47.7) [M]: a palette made inside the
mirror's render is relative to the mirror's camera, which section 13 builds on.

## 13. Stage 3 and the steady picture as built (2026-11-28, branch mirror-3-1128)

Asked by Nadi after the run of 12.9: the head in the mirror only ("lass uns den also nur auf dem
spiegelbild oder wenn der spiegel da ist einblenden dann wieder weg"), and the picture steadied
("muss also stabilisiert werden"). Not run in the game yet.

### 13.1 The head in the mirror's render alone

What the eyes' renders see [R]: Bip01 Head's world transform recomputed at scale 0 after the body is
placed (game/PlayerBody.cpp `CollapseForThisDraw`: local scale 0, the engine's update, the local
scale put back), so everything skinned to the head or hanging under it lands on one point; with
`[Body] CullHiddenHead` the hidden bit on the two FaceGen nodes (the skinned face under the body's
root, the rigid parts under the head: ears, mouth, teeth, tongue, hair, eyes), taken off after the
frame's world render (`ReleasePlayerHeadCull`, CameraHook.cpp AfterWorldRender). The mirror's pass
runs in AfterWorldRender before that release, after both eyes' captures.

The palettes [R/M]: a skinned shape draws through the bone palette 0x007655F0 builds, the head's
row the head's world transform times its bind, every rotation entry multiplied by the composed
scale (`knowledge/bone-palettes.md`) - so the collapsed head's rows are zero. The builder skips a
skin whose stamp (NiSkinInstance +0x18) equals the renderer's (0x00765608 against 0x00422DE0 on
[renderer+0x8B0], read; what that value counts is not read), so a skin built earlier in the frame
can come to the mirror's render with the eyes' zero rows. And the bone lock (Replace) pairs rows by
register and rotation: a zero row pairs with the eyes' zero row and is replaced by it, shifted. A
row the builder makes in the mirror's render with the true head has a rotation the eyes never
uploaded, pairs with nothing and passes through as the engine made it - relative to the mirror's
camera (the engine's SetCameraData 0x00762640 writes the palette's origin 0x00B3F92C from the
camera it is given [R]; and 12.9's rebuilt hair row [M]).

So the direct way, without a second skinning pass of its own: the engine's own builder, made to run
for the skins on the head. What is switched (game/MirrorHeadLogic.h decides, game/MirrorHead.cpp
does; called at render/MirrorGlassPass.cpp:237, right before `RunMirrorWorldRender`, and :239,
right after it):

| Switched for the mirror's render | Where | Put back | Where |
| --- | --- | --- | --- |
| Bip01 Head's world transforms at its own scale (the engine's update of the head's subtree) | MirrorHead.cpp:177 | collapsed again, PlayerBody's three steps | :190 |
| The FaceGen nodes' hidden bit, only where HeadCull.cpp set it | :178 (HeadCull.cpp:132) | set again, until ReleasePlayerHeadCull right after the pass | :191 (HeadCull.cpp:141) |
| The stamp of every skin with a bone on the head (the head or under it), top bit turned: built again at its draw in the mirror's render | :179 | turned again: the rows now hold the shown head, so whatever draws the skin next builds it from the collapse | :189 |

The skins are found by a walk of the body's tree (at most 1024 nodes, 24 deep; NiTriShape and
NiTriStrips, the skin instance at +0xB8, its bones at +0x14, the parents up to 12 steps), into a
fixed list of 32: the face, the FaceGen parts, a helmet or hood skinned to the head, the upper
body's neck ring. A helmet or hood shows as worn: it is one of those skins.

Refusals, in order (each logged once when it changes, "Mirror head: <why>"): no body root; the body
not drawn this frame (`[Body] Visible=0`, the body away for a menu - the mirror shows hands and
room, decision 10); no head bone; the head not collapsed (`[Body] HideHead=0`: it is in the
mirror already); its own scale not a positive number; more than 32 skins on it (a half-shown head
would be worse).

What it costs, by reading [D]: nothing while the mirror does not render (the switch is inside its
pass). In a pass: the walk (a few hundred class lookups, the class names cached); the head's subtree
update twice (the same engine call the collapse makes every frame); the builder for the head's
skins once more (per bone one compose of 13 floats, 0x0053D7A0) - about ten skins, about a hundred
bones; and the head's own draws in the mirror's render (FaceGenFace 0.06 to 0.37 ms a pass, the
FaceGen parts together 0.08 to 0.45 ms in OBNG's occlusion probe, an order of magnitude). The
putting back's second stamp turn costs nothing extra if the stamp changes every frame (the next
frame builds the skins anyway); if it does not, one more build at the next draw. The cost line
says it: "head shown in N of M passes (X ms a pass)", the switch's own time both ways; the pass's
mean shows the draws.

Shadows: the mirror keeps the frame's actor shadow maps (12.2), drawn with the head collapsed: the
head casts no shadow in the mirror either, as before.

### 13.2 Not verified for the head, and what settles it

- That the head's skins come to the mirror's render through 0x007655F0 with the turned stamp and
  build from the restored transform. Settled by the scenario's `mirror-head` mark: the face in the
  glass's eye dump, and "Mirror head: shown".
- That no row of a rebuilt head skin pairs with a logged row by chance (a bit-identical rotation of
  another bone with the same register): only same-posed twins do that (BoneRebase.h), and the
  player's head has none [D]. A face a body-length off in the eye dump would be it.
- That the eyes still see no head: the switch is put back before the pass returns [R]; the
  `Head cull: at the mark` line at `mirror-head` ("culled this render") and the eye dumps settle it.
- The step back under a bowed head (section 4): unchanged; a head bowed over a low glass sits up to
  11 cm in front of its neck in the mirror. Headset.

### 13.3 A steady picture

Why it shook [D]: the glass is held in a hand. A hand's tremor turns the glass by a few tenths of a
degree at 8 to 12 Hz [G: the physiological tremor's known figures; the owner's log carries no glass
pose over frames, only the three trace lines, which agree to 0.1 unit], and a mirror turns its
reflection by twice the glass's turn. On top, the picture is rendered for last frame's glass and
drawn on this frame's (12.1): every move of the hand shifts the picture on the glass by one frame's
move.

The design as built - the projective variant, not the lesser one:

1. **The glass steadied** (vr/MirrorSteadyLogic.h `StepMirrorSteady`, called from
   render/MirrorGlassPass.cpp:169 `SteadyTheGlass`). The held glass's centre and turn (its plane's
   right, up and normal) go through a One Euro filter (Casiez, Roussel, Vogel, CHI 2012): a low-pass
   whose cut-off rises with the filtered speed, so a still hand's tremor is held back and a
   deliberate move is followed. Position and turn each have their speed; the turn is filtered as a
   share of the axis-angle turn from the steadied glass to the held one. It works in the game's
   world on the glass itself: not relative to the head (the head's own moves are real and the
   reflection must follow them, that is its parallax), and not on the controller's origin (a turn of
   the wrist moves the glass's centre). The room would do as well while standing, but its pose is
   not handed to the renderer; walking and turning by the stick are fast moves the filter follows
   at its raised cut-off, and a jump - more than 20 units (29 cm) or 30 degrees in a frame, a
   teleport, a load, a snap turn - is taken at once. A frame time of no number, zero, negative or
   over a quarter of a second starts the filter over from the glass as it is. The clock is the real
   one (the game's stands still in a paused menu). The page going down forgets the filter.
2. **The reflection rendered through the steadied glass with a margin** (`SteadyGlassCorners`):
   the steadied glass's corners grown away from its centre by 1 + 2 x margin, and the mirror camera
   (`MirrorCameraFor`, unchanged) reflected in the steadied plane, its frustum through the grown
   corners. The picture's size grows by the same share, up to MirrorPixels.
3. **The picture laid onto the glass as it is when drawn** (vr/MirrorGlassMap.h `MapGlassCorners`,
   render/TabletQuad.cpp:219 `LayGlass`). The pass hands the camera and frustum it rendered with to
   the glass with the texture (`MirrorGlassUv::view`, MirrorGlassPass.cpp:446). At the next frame's
   draws, each eye's draw projects the glass's four corners as they stand then through that camera,
   and those are the corners' texture coordinates. The glass and the picture's image plane are no
   longer parallel, so the mapping is projective: each corner gets (u q, v q, q), q its depth in the
   camera over the four's mean; the vertex grew a third texture coordinate (32 bytes, FVF
   TEXCOORDSIZE3(0)), and the glass's draw sets D3DTSS_TEXTURETRANSFORMFLAGS to COUNT3 | PROJECTED
   (TabletQuad.cpp:332), which the fixed-function pixel pipeline honours for pre-transformed
   vertices too (Microsoft's D3DTEXTURETRANSFORMFLAGS page; DXVK's fixed-function shader takes the
   third coordinate as the divisor, read through DeepWiki). Per pixel the device then reads exactly
   where that point of the glass projects (mirror_glass_map_test: the diagonal's middle exact,
   plain coordinates 0.5 percent off for a 3 degree turn). So the reflected world stands where it
   was rendered while the glass's frame shakes in the hand, like a real, slightly heavy mirror, and
   the frame of lateness the glass had goes with the same step: the picture no longer rides on last
   frame's glass.
4. **Never garbage past the picture**: the glass's sampler reads black past the texture's edge
   (D3DTADDRESS_BORDER, border colour black, TabletQuad.cpp:300), and the texture is black outside
   the picture (made black, and blackened outside a picture that shrank, MirrorGlassPass.cpp:339:
   two ColorFills only when the size shrinks). A corner at or behind the camera, or of no number,
   would wrap a projective picture round: that glass is drawn plain dark instead.

What stays a frame late: the eye. The picture is made from the eye of the frame before; the glass
is where it is. A head move of a frame shows as a frame-old parallax in the reflection [D].

**The constants [G]** and the one setting on them, `[Tablet] MirrorSteady` (0 to 100, default 60):

| | 1 | 60 (default) | 100 | Why |
| --- | --- | --- | --- | --- |
| Still cut-off | 7.8 Hz | 1.33 Hz | 0.4 Hz | evenly on a log scale from 8 to 0.4 Hz; at 1.33 Hz a 10 Hz tremor comes through about a seventh (first order, fc/f) [D] |
| Margin, each edge | 4.1 % | 7.6 % | 10 % | over the lags below for a 21-unit glass [D] |
| Turn's speed coefficient | 0.15 Hz per degree a second | | | a constant turn lags at most 1/(2 pi 0.15) = 1.1 degrees, however fast [D] |
| Move's speed coefficient | 0.3 Hz per unit a second | | | a constant move lags at most 0.53 units (8 mm) [D] |
| The speeds' own low-pass | 1 Hz | | | the filter paper's value: a tremor's speed swings both ways and averages out |

Measured in the unit test (mirror_steady_test, 90 Hz frames, the default): a 0.3 degree, 10 Hz
tremor comes out at 0.045 degrees (a sixth or less) and its 1 mm of shake at 0.14 mm; a 90 degree a
second turn lags 0.62 degrees after half a second and settles where it was turned to; a half metre
a second move lags 0.29 units. 0 is off: no filter, no margin, the picture stuck to the glass as in
stage 2 (the vertex's third coordinate is then 1 and ignored).

On the settings page, "Laser & wrist menus", after "Live mirror": **"Steady mirror"** - "Keeps the
mirror's picture calm while your hand shakes. 0 lets it shake with your hand" (0 to 100 in steps of
10). OBVR.ini documents it; `tests/settings-rows.txt` is re-pinned.

What it costs [D]: per frame with the page up a filter step (a few dozen float operations); per
eye's draw of the glass four corner projections; two ColorFills of the texture's edge strips when
the picture shrinks; the picture up to (1 + 2 x margin) squared larger - 1.33 times the pixels at
the default, where 12.9 shows the pixels do not move the cost, the draws do.

### 13.4 Reading the new parts of the cost line

    Mirror: 90 frames up - ... switched off 0); head shown in 88 of 88 passes (0.031 ms a pass); steady 60: the glass turned 0.38 degrees mean, 1.20 most from the steadied in 88 passes, laid on 176 eye draws, a corner past the picture in 0, not mapped in 0

(the numbers made up). "head shown": the passes whose head switch went through, and the switch's
own time both ways (13.1). "the glass turned": the angle between the held glass and the steadied
one, a pass each - the tremor the reflection no longer turns with is about twice it; a mean near
the expected few tenths says the filter holds the tremor, a "most" of several degrees with corners
past the picture says the margin is too small for the moves made. "laid on": the eyes' draws of
the glass through the picture's camera (two a frame); "a corner past the picture" are the ones
with a dark edge; "not mapped" the ones drawn plain dark (a corner behind the camera).

### 13.5 Tests

Written first, run red (stub headers, or the new parts stubbed), then green (Windows, MSVC):

| Test | Red | Green |
| --- | --- | --- |
| `mirror_head_test` (new, game/MirrorHeadLogic.h): shown with both bits, someone else's bit, CullHiddenHead=0, no skin; every refusal and its order (no body, body not drawn, no head, not collapsed, a world scale of no number, local scale 0 / no number / endless, too many skins); the skins' list with duplicates and overflow; the stale stamp | 21 of 25 checks failing | 25 |
| `mirror_steady_test` (new, vr/MirrorSteadyLogic.h): the setting's tuning and clamp; the turn between frames; off, the first frame; a still hand's tremor; a deliberate turn and move; jumps of place, turn and a centre of no number; a frame time of no number, zero, backwards, half a second, endless; the corners with the margin | 29 of 43 failing | 43 |
| `mirror_glass_map_test` (new, vr/MirrorGlassMap.h): the view; the same glass on the picture's corners, flipped; the margin; a glass turned 3 degrees, projective exact, plain off; past the picture, behind the camera, at it, of no number, no view | 13 of 20 failing | 20 |
| `mirror_glass_test`: the cost window's head, turn and glass draws | 3, then 4 failing | 122 |
| `config_test`: MirrorSteady's default, 0, clamps, a value as it is | 3 failing | green |
| `settings_list_test`: the pinned rows with "Steady mirror" | 1 failing | green, re-pinned |

The whole suite: 336 of 338 pass; the two that fail are the known ones (`water_visual_harness`,
`grass_flicker_map`: no numpy on this machine). `function_sizes_test` green, no row raised.
Scenario `tools/hand-scripts/tablet-mirror-world.txt`: the `mirror-head` mark (the glass at the
face), two shaking stretches (half a degree each way on two axes, ten times a second, three seconds
each, MirrorSteady 60 then 0) with marks `mirror-shake` and `mirror-shake-off`, and the cost line's
new parts expected. **Written, not run** (Linux harness).

### 13.6 Not verified, and what settles each

- **The head in the mirror and not in the eyes**: 13.2.
- **The projective glass on the owner's driver and under DXVK**: read in the documentation and
  DXVK's source description, not seen. Settled by the eye dump at `mirror-shake` (the room in the
  glass undistorted along the diagonal) and the headset; a picture bent along the glass's diagonal,
  or the glass reading only one corner of the picture, would mean the projected flag is not taken
  for these vertices.
- **The filter's feel**: the constants are guesses from known tremor figures. The cost line's
  "turned" mean and most from the owner's next run, with "a corner past the picture", say whether
  the margin and the cut-off fit; MirrorSteady is the one knob.
- **Walking and turning with the mirror up**: followed at the raised cut-off by the reading of the
  filter; a lag that sends corners past the picture while walking would show in "a corner past the
  picture". A filter in the room (the tracking space) would not see walking at all; it needs the
  room's pose handed to the renderer (small), if the run asks for it.
- **The texture's edge strips**: the ColorFill on a default-pool render target is read in the D3D9
  rules, not seen; a smeared edge where the glass reaches past the picture would mean it failed.

## 14. Stage 4, each eye its own reflection, as built (2026-11-28, branch mirror-4-1128)

Asked by Nadi after seeing stage 3 in the headset ("kopf da im spiegel da. und ruhig ... der sah gut
aus"): "go spiegel tiefe, aber mit option zurückzugehen auf stufe 3." So stage 3 is the accepted
baseline and stays reachable as it is: `[Tablet] MirrorDepth=0` (14.5). Not run in the game yet.

### 14.1 The second measurement: the owner's run of 2026-11-28 13:55

Build: main with stages 1-3 and the steady picture. Log `OBVR.log` of the run ending 13:55
(Windows, Pimax, image space on, 2 samples), the cost lines read and summed here [M]:

| What | Value | Mark |
| --- | --- | --- |
| Cost lines | 127 (10288 passes; 1142 frames skipped: no glass 597, facing away 450, out of view 74, eyes not captured 11, edge-on 10, loading, stopped and switched off 0; no "switched off" line) | M |
| The pass's CPU time, the mean of the lines' means | 1.39 ms (over all passes, weighted: 1.47 ms) | M |
| The highest line's mean | 2.89 ms; 2 of 127 lines over 2.5 ms, 3 over 2.0 | M |
| The worst single pass | 6.00 ms (log line 5849) | M |
| Draws a pass, the mean of the lines | 770 (weighted 813) | M |
| How the cost moves | with the draws: a straight fit over the 127 lines gives 0.24 ms + 1.50 ms per 1000 draws (correlation 0.92). The first run's fit was 0.93 ms + 0.40 ms per 1000 (12.9): the two runs do not agree on the slope, so neither fit is a rule | D, from the M lines |
| The head | shown in 10288 of 10288 passes, 0.00-0.03 ms a pass ("Mirror head: shown ... 2 skin(s) on the head's bones of 322 node(s)") | M |
| Steady 60 | the glass turned 0.43 degrees mean from the steadied over the lines (0 to 1.66 a line, median 0.42); a corner past the picture in 31 of 127 lines, 1362 of 20714 eye draws, at most 174 of a line's draws | M |
| The texture | 1024x1024, format 22 (X8R8G8B8: 4 MiB) | M |

A frame at 90 Hz is 11.1 ms. Two passes a frame at these numbers: about 2.8-2.9 ms a frame on
average, 5.8 ms in the busiest second [D: twice the lines' means].

### 14.2 What was read, and what was decided

**1. Two extra world renders in a frame, and the skin stamp.** The bone palette builder 0x007655F0
rebuilds a skin when its stamp (NiSkinInstance +0x18) differs from the word 0x00422DE0 returns on
`[renderer+0x8B0]` - that is `MOV EAX,[ECX+0x3C]` on the renderer's buffer manager
(`../OBNG/re/functions/0x00776D80.md` C14). Read this stage in the EXE's bytes: 0x00777A40 is
`ADD dword [ECX+0x3C],1; RET`, and its one call in the code is at 0x0076262B inside 0x00762600,
right after `MOV ECX,[ESI+0x8B0]` - the buffer manager's word. 0x00762600 is the NiDX9Renderer
vtable's +0x134 (the vtable at file offset 0x6880A4: +0x140 is 0x00762640, the camera setter, +0x134
is 0x00762600, its only reference), and it calls the device's EndScene (device vtable +0xA8) first,
adding only when that succeeds and `[this+0x6F0]` is 0. So the stamp counts the renderer's ended
scene frames [R]. A search of the decompile for other increments of a +0x3C word found one more,
0x00775FA0 (the cursor of a 4096-slot bit allocator, called from 0x007763A0; not shown to be the
same object); a plain store to the word elsewhere is not excluded by that search. A world render with no texture argument
begins one through 0x007D7280 when neither +0x200 nor +0x204 is set, and at its end calls 0x007D72D0
(image space on: when +0x200 or +0x204 is set), which ends it through +0x134 when +0x204 is 1 and
+0x200 is 0 (`0x40c830.c` lines 107-120, 310-330; `0x7d7280.c`, `0x7d72d0.c`) [R]. So each mirror
render most likely ends with the stamp counted up, and the second pass builds every skin again from
its own camera [D]. That also fits 12.9's hair row, rebuilt in the mirror's render with no stamp
turned [M]. Unproven: that the default group's +0x200 is 0 at those ends on the owner's route; with
it set, no render ends a frame and the two passes share one stamp.

Decided: the second pass is a plain repeat of the first pass's proven steps with its own camera,
which is right in both cases for everything the eyes' render drew (below, point 2) and for the
head (turned per pass). The one case it is not right for: a skinned body the eyes did not draw but
both mirror passes did (behind the player), if the stamp does not move between the passes: the
second pass would draw it with the first pass's rows, 4.4 units (63 mm, the cameras' distance)
off in the right eye's glass. The trace says it: "skin stamp N" before every traced pass with the
renderer's two frame flags, and the cost line "skin stamp moved between the two passes in N of M
frames". N = M settles it; N = 0 means that case is real (then the next step is the rebase of
point 2, recorded from the first pass).

What else is reset "once" in stage 2 and holds for two passes in a row [R in RenderFromMirror,
MirrorGlassPass.cpp:336-420]: the frame clock is zeroed and put back inside each
`RunMirrorWorldRender` (SceneRenderHook.cpp:733); the camera's local transform, frustum and port
and the device's viewport are saved and put back around each pass; `CloseSceneFrameBetweenPasses`
runs before each (a no-op on the owner's route; after the first pass's copy the frame is in the
state the eyes' copy left it in, so the second needs it as the first did).

**2. Riding on the first pass's palettes.** Read in InterfaceRenderHook.cpp (HandleBoneUpload,
SetBonePassMode): Replace mode pairs each row with the eyes' render's log by register and rotation
and serves the logged row shifted by the camera's move; it writes nothing into the log, and entering
Replace resets only the running position (`g_boneCompareIndex`) [R]. So the second pass replaces
from the same log with its own shift (camera 2 minus the eye camera), exactly as the first does,
and both are right whatever the engine rebuilt: a rebuilt row and a stale one pair alike and get
the same logged row shifted [D]. Riding on the first pass (record its output, replace the second's
from it with the 4.4-unit shift, the dual pass's way) would save no work: the engine still builds
the rows (the stamp, point 1), and the lock's lookup runs either way; it would only cover the
mirror-only bodies of point 1, and needs a second log of 1.7 MB and a second mode in the upload
hook. Not built; it is the fix if the cost line says the stamp does not move.

**3. Texture memory.** Each eye's picture is a render target texture of the back buffer's format,
MirrorPixels a side, one level, default pool (`EnsureTarget`, MirrorGlassPass.cpp:200), as stage 2
made the one: 4 MiB at 1024 with the owner's format 22, 16 MiB at 2048. No depth surface of
OBVR's own: the renders draw into the back buffer with the game's depth and are copied out with
StretchRect. The right eye's texture is made at its first pass and let go when MirrorDepth goes
to 0 (`DropRightEye`, :149: the left eye's picture handed to both eyes first, so no frame of dark
glass and nothing on the glass refers to the texture when it goes) or when the mirror is switched
off for the session (both). So depth costs one more 4 MiB texture at the default.

**The culling: each pass culls itself, no replay.** Read in CullingHook.cpp: the dual pass's
"replay" calls the engine's cull again with the camera's position swapped for the first eye's
(:57-66) - it saves no work, it makes both eyes cull the same set, which the bone lock's pairing
of the second eye against the first needed. The mirror's two passes pair against the eyes' log,
not against each other, so that reason does not apply. And it would cost correctness: the second
mirror camera's off-axis frustum moved 4.4 units to the first camera's place misses up to about a
fifth of the glass's width near the glass plane [D: 4.4 units against the frustum's width there,
about 21 units]. Spec section 8's "with culling replay" is not built.

**The water's reflection: rendered in each pass.** Its reuse for a second eye
(`ShouldRenderWaterReflection`, WaterReprojection.h:76) lays the first pass's stored per-draw
matrices on the second's water draws (mode 2, `ReuseStored`); whether those are free of the camera
for a mirror camera is not read, and the saving is 6-13 draws a pass (12.2) - at the measured 0.4
to 1.5 ms per 1000 draws, 0.002-0.02 ms. Not shared.

**The actor shadows: kept both times.** `PlanActorShadows` (ShadowShare.h) lets a mirror pass keep
the maps the frame's world render drew and never notes its own draw, so the second pass keeps them
too [R; shadow_share_test]. The cost line counts it.

**The head: shown and hidden per pass**, not once around both: the stamps are turned per pass, so
each pass builds the head's skins from its own camera whatever point 1 turns out to be; at 0.02 ms a
pass [M] the repeat is cheap.

### 14.3 How it runs

`RunMirrorGlassPass` (MirrorGlassPass.cpp:747), after both eyes' captures as in stage 2: the depth
setting against the last frame's (`NoteDepthSetting`, :164), the page, the steadied glass and the
frame's decision as in stage 3 (the cyclopean camera decides "facing away", "edge-on" and the like),
then with MirrorDepth=1 `RenderEachEye` (:633): both eyes' cameras through the same steadied glass
(`vr::MirrorEyeCamerasFor`), an eye that can render is one whose camera is there and whose glass is
in its view, the eyes this frame (`vr::PlanMirrorEyes`), one `RenderMirror` (:542) per eye into its
own texture (left first), each picture noted with the camera it was rendered with (`NotePicture`),
then both handed to the glass at once (`HandInGlass`, :129). The tablet draws each eye's glass with
its own picture through its own camera (`vr::GlassPictureFor`, TabletQuad.cpp:393; the steady
mapping of 13.3 per eye). A picture not renewed this frame keeps its camera, so it stays laid where
it was rendered. While one eye's picture is not made yet the other's is shown in both
(`vr::MirrorGlassSources`): no dark flash in one eye.

### 14.4 The budget, and the eyes taking turns (option E)

`vr::StepMirrorBudget` (vr/MirrorDepthLogic.h), each frame with the page up: the passes'
milliseconds and count, over a second of the real clock. At the end of each second, the pass's
mean against `[Tablet] MirrorBudgetMs`: over it, the eyes take turns; under 0.8 of it, both again;
between, nothing changes. A change holds at least 3 s. A frame time of no number, zero, backwards
or over a quarter second is not counted. 0 never takes turns. Taking turns, each frame renders the
eye whose picture is older (one without a picture first, the left on a tie), so each eye is renewed
every second frame; the other keeps its picture through its own camera. The page going down or the
depth setting changing starts the budget over (both eyes).

The default, 2.5 ms a pass, is the spec's section 8 rule [G]: in the run of 14.1 it would have made
the eyes take turns in the two busiest seconds only. It is in OBVR.ini, not on the settings page:
a millisecond count is not a player's setting. Each change is one log line: "Mirror: the eyes take
turns now - a pass cost X ms on average over the last second, over the budget of B ms ..." and
"Mirror: both eyes every frame again - ...".

### 14.5 The way back

`[Tablet] MirrorDepth` (default 1), on the settings page in "Laser & wrist menus" right after
"Steady mirror": **"Mirror depth"** - "Each eye sees its own reflection, so the mirror looks deep.
Off, both eyes share one flatter picture". OBVR.ini documents it; `tests/settings-rows.txt` is
re-pinned. 0 runs stage 3's path: `RenderOneForBoth` (:617) - one pass, the cyclopean camera
(`f.camera`, made as stage 3 made it), texture 0, handed in as stage 3 did
(`SetMirrorGlass(texture, nullptr, uv)`); no eye cameras, no budget step. What 0 still runs of
stage 4: the setting's compare each frame and the cost line's depth fields ("one for both N").
Changeable while the mirror is up: on, the right eye's texture is made at its first pass and the
left's picture is shown in both until then; off, the right eye's texture is let go after the left
picture is handed to both (14.2, point 3); both ways the trace logs the next three frames' passes
and one line says "Mirror: depth turned on/off".

### 14.6 The cost line's new parts

    ... in 88 frames, laid on ...; depth on: both eyes 84, taking turns 0, one for both 0 frames, passes left 84 right 84, together 2.81 ms a frame mean, 5.40 worst; budget 2.50 ms a pass (last second 1.41); kept: actor shadow maps 168 times; skin stamp moved between the two passes in 84 of 84 frames

(the numbers made up). The passes, mean, worst and draws at the line's start now count every pass
(two a frame with both eyes). "the glass turned ... in N frames" counts frames (was "passes": one a
frame until now). "depth on/off" is the setting; the three frame counts the mode each rendered
frame ran in; "passes left/right" each eye's (one for both counts as the left); "together" the
passes of a frame added up - the number to hold against the 11.1 ms frame; "budget" the setting and
the last full second's pass mean; "kept" the shadow maps the mirror's passes did not draw again;
"skin stamp" 14.2, point 1.

### 14.7 Tests

Written first, run red, then green (Windows, MSVC):

| Test | Red | Green |
| --- | --- | --- |
| `mirror_depth_test` (new, vr/MirrorDepthLogic.h, and `GlassPictureFor`): each eye's camera its own eye reflected, the two apart by the eye offset reflected (4.4 units), the same turn, mirrored frustums; MirrorDepth=0 exactly stage 3's camera in both; one eye not drawn, behind the glass, no glass; the budget's clamp; the window, the change both ways, the hold, the hysteresis band both ways, no passes, frame times of no number / zero / backwards / half a second, a budget of 0 or no number, a tiny budget; the mode; which eyes render in each mode with every refusal; 20 frames of turns alternating 10 and 10; each eye's picture and age, a stale eye laid through its own camera, the glass's sources in each case; the cost line's new parts | 63 of 84 checks failing (a stub header) | 84 |
| `shadow_share_test`: two mirror passes both keep the maps, counted; the dual pass's second eye not counted | 2 of 25 failing | 25 |
| `config_test`: MirrorDepth's default and 0, MirrorBudgetMs's default, 0, 0.1, the clamps | 5 failing | green |
| `settings_list_test`: the pinned rows with "Mirror depth" | 1 failing | green, re-pinned |

The whole suite: 341 of 343 pass; the two that fail are the known ones (`water_visual_harness`,
`grass_flicker_map`: no numpy on this machine). `function_sizes_test` green, no row raised; the
pass file is 796 lines, its longest function `RenderMirror` 61. The DLL builds with no new
warning. Scenario `tools/hand-scripts/tablet-mirror-world.txt`: marks `mirror-depth`,
`mirror-flat` (MirrorDepth=0), `mirror-turns` (MirrorBudgetMs=0.1) and `mirror-both` (2.5 again),
both eyes dumped at each, the new lines expected. **Written, not run** (Linux harness).

### 14.8 Not verified, and what settles each

- **Anything in the game**: nothing of stage 4 has run. The next log: "Mirror: the reflection's
  texture made for the right eye", the cost line's "depth on: both eyes N", the trace lines with
  "the left eye" and "the right eye".
- **The depth itself**: the two glasses' pictures differ by the reflected disparity [D from the
  test's cameras]. Settled by the eye dumps at `mirror-depth` against `mirror-flat` (the
  reflected room shifted between the glasses by its depth, against the same picture in both), and
  by the headset.
- **The skin stamp between the passes** (14.2, point 1): the cost line's "skin stamp moved ... in N
  of M frames" and the trace's "skin stamp" and frame flags. N less than M with bodies behind the
  player: those bodies sit 4.4 units off in the right eye's glass.
- **The cost of two passes**: twice 14.1's means is a guess for the second pass, which renders the
  same world from 63 mm away (its draws should match the first's within the frustums' edges). The
  cost line's "together" and the passes' mean settle it; the busy places' numbers decide whether
  2.5 ms is the right budget.
- **Taking turns in the headset**: each eye 45 Hz at 90 Hz while the glass moves; the steady mapping
  keeps a stale picture where it was rendered (13.3), but the eye's own move between its renders
  (one frame) shows as parallax a frame older than the other eye's. Headset; with MirrorSteady=0
  the stale picture rides on the glass for a frame.
- **The glass out of one eye's view** (the glass at the edge of one eye's sight): that eye is not
  rendered and keeps its last picture; with both out the frame counts "out of view". Not seen.

### 14.9 Deviations from the brief and the spec, with the reason

- **No culling replay** (section 8's stage 4 row): 14.2 - it saves no work and would cut the
  second picture's edge.
- **The head shown and hidden per pass**, not once around both: the repeat is the proven step and
  is right whatever the skin stamp does; it costs 0.02 ms a pass.
- **The water's reflection not shared** between the two passes: unread for a mirror camera, and
  worth at most 0.02 ms.
- **The port and viewport put back after each pass**, not once after both: each pass's own
  save-and-restore is stage 2's tested code; it costs four floats and one device call.
- **The budget on the pass's mean**, not on the frame's: the spec's 2.5 ms rule is per pass, and the
  mean per pass is the same quantity whether one or two run a frame.

## 15. Stage 4's two faults: face and hair off the head, the water's reflection off (2026-11-28, branch mirror-5-1128)

Nadi ran stage 4 in the headset (main 35abb6a, log `OBVR.log` ending 14:56): "geht aber reflexionen
von wasser, sind noch versetzt und haare + face ist auch noch versetzt am kopf so wie wir das mal
in vr bei npcs hatten am anfang". The depth works; in the mirror his face and hair sit off his head
(as NPCs' did between the eyes in OBVR's early dual pass), and the water's reflections are off. Not
said: which eye, or whether only with depth on. Both fixes below are built and unit-tested, not run
in the game.

### 15.1 The third measurement: the run of 14:56 [M]

| What | Value |
| --- | --- |
| Cost lines | 57 (log lines 4636 to 22183), 9781 passes; skipped: facing away 72, no glass 46, eyes not captured 6, edge-on 1, the rest 0 |
| Modes | both eyes 4788 frames, taking turns 217, one for both 0; passes left 4895, right 4886 |
| A pass | 1.32 ms, the mean of the lines' means (1.30 weighted by passes); the highest line 2.83 ms (line 21819, 3955 draws a pass); the worst pass 5.56 ms; 784 draws a pass, the lines' mean |
| Both passes of a frame together | 2.54 ms, the mean of the lines; the highest line 4.50 ms; the worst frame 8.11 ms |
| The budget | one switch to taking turns at log line 21733 ("a pass cost 2.84 ms on average over the last second") in the heavy stretch |
| The actor shadow maps | kept in all 9781 passes |
| The skin stamp | "moved between the two passes in 0 of N frames" in every line (0 of 4776 frames in all); the trace at 4381 and 4403: "skin stamp 79675, renderer frames open 1 0" before both eyes' passes of scene call 3017, 79704 before both of 3018, 79733 of 3019 - so it moves about 29 a frame, but not between the two mirror passes |

### 15.2 Face and hair: the second pass drew the first camera's rows

**The stamp's answer.** 14.2's unproven case is the real one. The renderer's frame flag +0x200 is 1
during the mirror's renders [M: "renderer frames open 1 0"], so RenderScene opens no frame of its
own (0x007D7280 needs both flags 0) and ends none (0x007D72D0 needs +0x204 1 and +0x200 0)
[R: `0x7d7280.c`, `0x7d72d0.c`]: no end of a scene frame inside or between the two mirror renders,
so the stamp 0x00777A40 counts stays [R+M].

**What each pass draws, derived from the builder's rule** (0x007655F0 builds a skin again only when
its stamp is not the renderer's, then writes the renderer's in, 0x00765614/0x00765638 [R]):

| Skin | The eyes' render (stamp S0) | First mirror pass (left, stamp S) | Second mirror pass (right, still S) |
| --- | --- | --- | --- |
| The player's face and hair (2 skins, "Mirror head: shown ... 2 skin(s)") | built from the collapsed head, stamp S0 | Show turns S0 to S0^bit: built from the shown head for the left camera, stamp S; Hide turns it to S^bit | Show turns S^bit back to S - **the renderer's: not built**. The rows are the left camera's; they pair with nothing in the eyes' log (the eyes' rows were the collapse's zeros) and pass the bone lock unchanged: the face and hair 4.4 units off (63 mm, the cameras' distance, game/MirrorStampLogic.h) in the right eye's glass |
| The body (drawn by the eyes too) | built, logged | built for the left camera (S0 is not S [D: the stamp moved since the eyes, about 29 a frame, and 12.9's rebuilt row M]) | not built - left camera's rows; but the bone lock pairs them with the eyes' log by rotation and serves the eyes' row shifted by the right camera's move: right [R: HandleBoneUpload] |
| An actor only the mirror sees (behind the player) | not drawn | built for the left camera | not built, pairs with nothing: 4.4 units off in the right eye's glass |

So the right eye's reflection had the player's face and hair, and anything only the mirror sees, off
by the two mirror cameras' distance - the early dual pass's fault (a skin drawn with the other
camera's palette origin). The left eye's was right. One pass a frame - MirrorDepth=0 (stage 3) and
the frames taking turns - is right: there the stamp has moved since the eyes' render [D, as above].
The head's own turn (`StaleMirrorStamp`, game/MirrorHeadLogic.h) is a toggle: two turns in one
stamp period cancel, which is how the second pass lost its rebuild.

**The fix, at the stamp.** Two candidates were read. Riding on the first pass's rows (record them,
replace the second's from them, shifted by the cameras' move) would fix the actors and, by pairing,
the head - but it adds a second bone log and mode to the upload hook to work around rows the
engine never rebuilt. The direct one: the second pass is a render of its own, so it gets a stamp of
its own. Before a mirror pass that follows another in the same scene call with the stamp that pass
drew with, the renderer's word is counted up once - exactly what the engine's end of a scene frame
does (`ADD [ECX+0x3C],1`, 0x00777A40) - and every skin the pass draws is built for its camera: the
head (its turn S^bit -> S is then not the renderer's S+1), the body, every other actor
(`NewStampForPass`, render/MirrorGlassPass.cpp:505, called at :598 before the render;
`MirrorPassNeedsNewStamp`, game/MirrorStampLogic.h). One pass a frame never counts (another scene
call). The word's other reader, 0x00767B40 (a skin's geometry pack, also compares and writes the
skin's +0x18 [R: `0x767b40.c` lines 77-81]), then packs again in the second pass, as it does in any
new render. Cost: the second pass now builds every skin's palette the first built [D: per bone one
compose of 13 floats, 13.1]; the cost line's passes say it.

**Proof [unit, plain values].** `mirror_stamp_test` (new): the builder's rule; a frame played as
the log measured it (the eyes at stamp 79646, then 79675 before both passes): the left pass builds
head, body and a mirror-only actor for the left camera; the right pass must build all three for the
right camera; the stamp counted once; the next frame's eyes rebuild the head; when it counts (same
scene call and stamp only; not after the stamp moved by itself, not in another scene call, never for
an unread 0); six frames of one pass never count. **Red: 6 of 24 checks failing** on a stub with
today's behaviour (the head, the body and the actor built for the left camera in the right pass, no
count). **Green: 24.** `mirror_depth_test` gains the cost line's count (85 checks).

### 15.3 The water's reflection: made from the head, looked up from the eye

**Read.** The owner's water runs the stable capture (`StableWaterReflections=1`, `WaterReflectionMode=2`
in his deployed OBVR.ini; OBVR.log 1011 "head-independent camera rendered into the original
target"). In `WaterReflectionHook.cpp` Hooked the capture camera is set to the head-independent
cyclopean camera (`GetHeadIndependentWaterCameraTransforms`, CameraHook.cpp:12136, from the camera
node's tracked pose), whatever camera the engine renders with, and the engine mirrors that pose into
its water camera (0x0049BEF0 copies the passed camera's world rows +0x64..+0x94 and +0x88,
water-reflections.md) [R]. The lookup the replacement water shader gets through c13-c16
(`BuildWaterReprojectionConstantsInner`, WaterReprojection.cpp:247) restores the water's world
matrix from camera-relative with the camera NODE's position (:264, :272) and swaps the live camera
for the capture (`BuildReprojectedWaterMatrix`) [R]. Inside the mirror's render the engine renders
from the NiCamera the pass moved behind the glass - not the camera node, which the pass leaves at the
eye (12.2) - and its camera-relative matrices are relative to that camera (the origin 0x00B3F92C is
written from the render's camera, 0x00762640, bone-palettes.md) [R]. So in the mirror: the map
rendered from the head, not from the mirror's camera, and each water point looked up a camera's
distance off (the eye against the mirror camera: about twice the eye's 32-47 units in front of the
glass in the traces, 0.9-1.3 m) [D]. That is the offset, in both eyes and with MirrorDepth=0 too
(stage 2 already listed it as unverified, 12.7).

**The fix, at the decision.** `CanUseStableWaterCapture` (WaterReprojection.h) takes a sixth input,
the mirror's render, and refuses there: the hook takes the engine's own path (WaterReflectionHook.cpp,
`MirrorRenderRunning()` at :286), the same as `StableWaterReflections=0` - the engine mirrors the
camera it renders with, and with no stable capture the replacement shader is not selected
(`SelectWaterVertexShader`, captures not stable) and the water reads the map through the engine's own
matrices, which match the map by construction [D: the engine's planar reflection]. The eyes' renders
are untouched: their next capture sets the stable state again before any water draw (the water
pre-pass runs first in RenderScene; no map is kept across frames). This changes the MirrorDepth=0
path too: stage 3's mirror render had the same offset (the same capture), and the engine's own
reflection is what the flat game shows; the accepted picture of stage 3 is the head and the room,
which this does not touch.

**Proof [unit].** `water_reprojection_test`: every gate combination with the mirror's render added -
never stable there. **Red: 2 of 684 failing** (the gate's input ignored), **green 684.**

**Unproven, and the trace that settles it.** Whether the engine's water camera covers what the
mirror's strongly off-axis frustum sees of the water (the trace's frustum at 4381: -0.570 0.200
-0.273 -1.097, all below the axis): 0x0049BEF0 copies the camera's place and turn but no frustum
write to its own camera was found in the decompile, and the reflected camera's up is the remade
cross product (its image flipped vertically), so an asymmetric vertical frustum may fall outside the
map. The first four captures inside the mirror's render log "Water reflection in the mirror's
render: the engine's own (no stable capture) - the scene camera at ..., frustum ...; the water camera
read at ..., frustum ..." (`TraceMirrorWater`, WaterReflectionHook.cpp:244). If the water camera
keeps the scene camera's off-axis frustum, or its own symmetric one, and the glass then shows the
water's reflection cut or smeared at an edge, the next step is the capture's frustum made symmetric
over the mirror's tangents for that render (small). The eye dumps with water in the glass, and the
headset, settle the look.

### 15.4 Not run, and what the next log must show

- Nothing of section 15 ran in the game.
- The cost line's end: "skin stamp moved between the two passes in 0 of N frames, counted up by OBVR
  for N passes" - the second number equal to the frames with both eyes; the trace's second pass
  "the skin stamp counted up for this pass (now S+1)".
- The face and hair on the head in both glasses (the right one especially), and people behind the
  player standing where they stand in both: the headset, or the scenario's `mirror-depth` eye dumps.
- "Water reflection in the mirror's render: the engine's own ..." four times when water is in the
  mirror, with both frustums; the reflections in the glass where the water is.
- The second pass's cost now with the palettes built (the passes' mean against 15.1's 1.32 ms).

### 15.5 Tests

| Test | Red | Green |
| --- | --- | --- |
| `mirror_stamp_test` (new, game/MirrorStampLogic.h) | 6 of 24 failing (a stub of today's behaviour) | 24 |
| `water_reprojection_test`: the mirror's render never stable | 2 of 684 failing | 684 |
| `mirror_depth_test`: the cost line's "counted up" | did not build (the note missing) | 85 |

The whole suite: 346 of 348 pass; the two that fail are the known ones (`water_visual_harness`,
`grass_flicker_map`: no numpy here). `function_sizes_test` green, no row raised. The DLL builds with
no new warning. Scenario `tools/hand-scripts/tablet-mirror-world.txt` expects the count, **written,
not run**.

## 16. The water's reflection still off, the sky too near (2026-11-28, branch mirror-6-1128)

Nadi's headset run of 2026-11-28 20:17-20:35 (the DLL from 13577ab, sections 1-15): the face and hair sit on
the head now (log: "skin stamp moved between the two passes in 0 of 90 frames, counted up by OBVR for 90
passes" - 15.2 holds); the water's reflections in the mirror are still off ("wasserreflexionen nein noch
nicht"); and new: "der himmel ist auch viel zu nah im vergleich zur landschaft" - the sky much too near
against the land, with depth on ("depth on: both eyes 90, taking turns 0"). Both fixes below are built and
unit-tested, not run in the game.

### 16.1 What the log shows [M]

`OBVR.log` of the run (Windows, Pimax):

| Line | What |
| --- | --- |
| 1725 | The eyes' game camera: frustum l -1.40194845, r 1.40194845, t 1.09130871, b -1.09130871 - symmetric top to bottom |
| 4393 | The left mirror camera (scene call 3951): at 47380.9 83237.3 255.3, the eye 47.6 units in front of the glass, frustum -0.416 0.102 0.049 -0.506 |
| 4396 | Its water: "the engine's own (no stable capture) - the scene camera at 47380.9 83237.3 255.3, frustum -0.416 0.102 0.049 -0.506; the water camera read at 47380.9 83237.3 -255.3, frustum -0.416 0.102 0.049 -0.506" - the water at height 0, the water camera's frustum the scene camera's |
| 4415, 4417 | The right mirror camera: at 47385.2 83236.8 254.7 (4.3 units from the left), the eye 48.3 in front, frustum -0.320 0.191 0.046 -0.500; its water camera the same frustum |
| 15120 | Later: the eye 32.4 units in front, frustum -0.424 0.337 0.212 -0.603 |

### 16.2 The water: the engine's reflection is right only for a frustum symmetric top to bottom

**Read.**
- 0x0049BEF0 builds its reflection camera from the passed camera's view direction (column 0: +0x64, +0x70,
  +0x7C) and right (column 2: +0x6C, +0x78, +0x84), both reflected about z = the water's height, and makes
  its up (column 1) again as R(right) x R(view) - the decompile's three negated differences before
  0x0070FCC0 assembles the columns. The up is not reflected.
- 0x0070C190 is called at 0x0049C27A with ECX = the manager's camera (`MOV ECX,[ESI]`) and the argument
  EBX + 0xEC (`ADD EBX,0xEC; PUSH EBX`), EBX loaded from [EBP+8], the passed camera, at 0x0049BF4B (read in
  the EXE's bytes; that EBX is not written in between is shown by the log, not by a full disassembly). Its
  body copies l, r, t, b, far and the ortho flag into +0xEC.. and derives the near (a frustum setter; the
  name derived). [M]: lines 4396 and 4417, the water camera's frustum equal to the scene camera's.
- The stock water vertex shader (the patterns `PatchWaterVertexShaderNative` matches,
  render/WaterReprojection.h): oT2-oT4 the rows c0-c2 of the scene's view-projection each plus c3 times the
  half-w term, oT5 = c3: the pixel shader reads the map at the scene camera's own clip coordinates.

**Derived.** For a camera with up = right x view (a proper rotation), the remade up is -R(up): the true
mirror's up turned over, so the map is the true reflection upside down. A water point at the scene
camera's tangents (X, Y) stands in the water camera at (X, -Y). The lookup reads u = 0.5 + 0.5 x,
v = 0.5 + 0.5 y of the scene camera's clip coordinates - v upward, which undoes the turned-over up - and that
is exactly right when t = -b (the only form under which the flat game's reflection is right; the pixel
shader's bytecode is not read). With the same frustum handed to the water camera the map holds the point at
v = 0.5 + (2Y + t + b) / (2 (t - b)), the lookup reads v = 0.5 + (2Y - t - b) / (2 (t - b)): a miss of
-(t + b) / (t - b) of the map's height. For the flat game and the eyes 0 (line 1725); for the left mirror
camera 0.82, the right 0.83 - and the two differ, a false depth on top. Worse, the map was rendered over the
tangents [-t, -b] of the true reflection, the rows above the mirror's view: of the water the mirror sees,
only the band |Y| < t is in the map at all (mirror_water_test: 99 of 121 sampled water points outside it;
all 121 for 15.3's frustum, wholly under the axis). Section 15.3's cause (the stable capture from the head)
was real; this one lay under it. 15.3's open point named the frustum but not the turned-over up.

**The fix, where it is decided.** The engine's reflection copies the frustum it is handed; in the mirror's
render it is handed the camera's frustum with top and bottom mirrored (t' = -b, b' = -t), put back right
after the call: `EngineReflectionFrustumFor` (render/WaterReprojection.h, the rule) and
`RenderEngineReflection` (render/WaterReflectionHook.cpp:278, the hook's non-stable branch, moved out of
`Hooked`). The water camera then covers the tangents [b, t] of the true reflection - what the mirror sees -
and the lookup meets the map's texel exactly (mirror_water_test: 0 of 121 outside, a miss under 1e-6 for
all three measured frustums). Outside the mirror's render nothing changes: the eyes hand theirs as it is,
and theirs is symmetric anyway, where the rule would change nothing. Considered and not taken: a symmetric
frustum for the whole mirror render with the picture cut from it (up to half its pixels thrown away -
0.506 + 0.506 rendered for 0.555 shown - and the glass's mapping changed), for a fault decided in one copy.

Cost: two copies of the 28-byte frustum per mirror pass that renders water.

### 16.3 The sky: centred on the eye, not on the mirror's camera

**Read.**
- RenderScene 0x0040C830 at 0x0040C95F-0x0040C9F0: the scene graph's first child - the camera node -
  its local translation (+0x54..+0x5C) copied into the nodes at [0x00B333D8] and [0x00B333DC], then
  0x00707370(0.0f, 0) on each (OBNG `re/functions/0x0040C830.md` step 6).
- 0x00406950 makes both: [0x00B333D8] named "Sky" (the string at 0x00A30044, read in the EXE's bytes),
  [0x00B333DC] "Weather"; both attached under the node 0x007C7340 makes, under the World root. 0x00406360
  hands [0x00B333D8] to Sky::Init 0x005411D0, which keeps it as the Sky's root (Sky+0x04) and hangs the
  "Moons Root" under it; 0x0053D8F0 takes "Weather" as the precipitation's parent.
- The engine's own water reflection places the Sky root itself: 0x0049BEF0 writes the reflected camera's
  place into [[TES+0x5C]+0x04]+0x54, updates, renders, puts the old place back and updates.
- So the engine's sky stands on whatever camera the camera node carries, render by render. OBVR's dual
  pass moves the camera node to each eye (camera/CameraHook.cpp:7936, back at :8000): each eye's sky is on
  that eye, at infinity. The mirror's pass moves only the NiCamera, the node's leaf
  (render/MirrorGlassPass.cpp RenderFromMirror; 12.2 point 2): both mirror renders copied the node's place,
  the eye's.

**Derived.** In the mirror's render the sky was centred on the eye, twice the eye's distance from the glass
off the mirror camera: 95 units in the first trace (2 x 47.6), 65 at line 15120. Two mirror cameras 4.3
units apart seeing one dome of radius R round one point give a dome point a disparity of 4.3 / R radians
across their baseline (mirror_sky_test: 0.46 degrees at R = 500, 0.06 at 4000) - the stereo of a thing at
the dome's radius, where the far land in the mirror shows its own, smaller one: the sky stands in front of
the land. With MirrorDepth=0 there is one picture and no disparity; the sky is only seen from 95 units off
its centre. The dome's radius is not read [unverified]; the new trace logs the Sky root's world bound
radius, an upper bound (the sun and moons hang in it). This corrects 12.7's guess ("up to a metre off at
the horizon"): it was taken for a shift; the stereo is what shows.

**The fix, where it is decided.** RenderScene places the sky from the camera node's local translation; for
the mirror's render that translation holds the mirror camera's place, expressed in the Sky root's
parent's space, and the engine's own copy puts the Sky and Weather roots on the mirror's camera
(game/MirrorSkyLogic.h `PlanMirrorSky`, pure; game/MirrorSky.cpp `PlaceSkyForMirror`,
`PutSkyBackAfterMirror`; called at render/MirrorGlassPass.cpp:411 and :415, item (8) of RenderFromMirror's
list). Only those 12 bytes: the node's world transform is not updated, so the NiCamera under it stays where
the pass put it. Right after the render - before the camera's own transform goes back - the node's
translation and both roots' are put back and the roots updated as RenderScene updates them, so nothing of
the mirror's sky outlives its render. The water pass inside the mirror's render still places the Sky root
on its own reflected camera first and puts it back as it found it. Considered and not taken: moving the
camera node as the dual pass does (all under the node moves with it; 12.2's reason against holds), and a
patch inside RenderScene after its copy (a mid-function hook for the same 12 bytes).

Refusals, in order, each logged once when it changes ("Mirror sky: not placed on the mirror's camera -
<why>"): no camera node, no Sky root, the Sky root's parent with no usable transform (no number, a scale or
a determinant under 1e-5 - the same guard as `BuildWaterCameraLocalFromParent`), the camera no number. The
sky then stays as before.

Safety: a render that remade the node's world from its local would move the camera under it. Read: no
instruction of RenderScene updates the camera node; the decompile's readers of
[[0x00B333CC+0xB0]]+0x54 are 0x0040C830 (the copy) and 0x0053B3F0 (the sky's construction), its writers
0x006643A0 and 0x0066EAF0 (camera updates of the main loop), and the Sky updates 0x0053F4C0, 0x00541DD0,
0x00542F20 read its world height (+0x90) - none inside the render [R, a search for the expression; a pointer
to the node kept elsewhere is not excluded]. Checked at run time too: after each render the node's world
place is compared with the one before; moved, it is made again from the put-back translation and the trace
says "MOVED".

Cost [D]: per mirror pass about ten pointer reads and three 12-byte writes, and two engine updates of the
sky's and the weather's subtrees - the call RenderScene makes on them in every render, so a frame with both
mirror passes makes four more. The trace's "put back in X ms" measures the putting back for the first four
passes; not measured yet.

### 16.4 MirrorDepth=0: a deviation from the brief

The brief asked that MirrorDepth=0 stay exactly stage 3. Both fixes sit in the render both settings share,
so stage 3's one picture gets them too, as 15.3's water change already did. Stage 3's path itself - one
pass a frame, the cyclopean camera, texture 0, no budget - is untouched. Why: both faults are in that render
with either setting (the cyclopean camera's frustum is off-axis the same way; its sky is seen from 95 units
off its centre), and keeping them for the way back would make depth and no depth differ in more than the
depth. If stage 3 must keep its old water and sky, one condition on `t.mirrorDepth` at the two call sites
does it - the owner's call.

### 16.5 Tests

Written first, run red against a stub of today's behaviour (the frustum handed as it is, the sky never
placed), then green (Windows, MSVC):

| Test | Red | Green |
| --- | --- | --- |
| `mirror_water_test` (new): a model of the engine's planar reflection (0x0049BEF0's camera, the stock shader's lookup) over the eyes' measured frustum (lookup and map agree: the model's check) and the three mirror frustums measured (the miss of (t + b) / (t - b) and the water outside the map before; none after); the rule's refusals (outside the mirror, orthographic, no height, top under bottom, no number, endless) | 9 of 26 checks failing | 26 |
| `mirror_sky_test` (new, game/MirrorSkyLogic.h): placed under an identity, under no parent, under a turned, moved and scaled parent (the engine's update of the copied translation lands on the camera); every refusal and its order; the two measured mirror cameras with the sky on the eye (a disparity of baseline over radius) and on each camera (none, at any radius) | 15 of 19 failing | 19 |

The whole suite: 355 of 357 pass; the two that fail are the known ones (`water_visual_harness`,
`grass_flicker_map`: no numpy here). `function_sizes_test` green, no row raised (the sky's two addresses
live in game/MirrorSky.cpp: GameAddresses.h may not grow). A first full run also showed `config` and
`settings_list` failing and seven tests not run; they passed alone and in two full runs after it, with only
the sky's addresses moved out of GameAddresses.h in between, which none of them reads [unexplained]. The
DLL builds with no new warning. Scenario
`tools/hand-scripts/tablet-mirror-world.txt` expects the sky's trace and rejects a refusal, a moved node and
an unmirrored water frustum: **written, not run**.

### 16.6 What the next log must show

- With water in the glass, four times: "Water reflection in the mirror's render: the engine's own (no stable
  capture), handed the frustum with top and bottom mirrored - the scene camera at ..., frustum l r t b; the
  water camera read at ..., frustum l r -b -t". The water camera still with t and b of its own: the copy
  takes the frustum from somewhere else, and the fix did not reach it.
- Four times: "Mirror sky: in the mirror's render the Sky root stood 0.00 units from the mirror's camera, the
  Weather root 0.00 (both placed); the engine's own copy would have put them on the camera node, 95 units
  from it; the Sky root's world bound radius R; the camera node not moved in the render; put back in X ms".
  The Sky root a unit or more off: its parent is not what was read; the Weather root off alone: their
  parents differ; "MOVED": something in the render updates the camera node.
- No "Mirror sky: not placed".
- The cost line's pass mean against 15.1's 1.32 ms (the sky's put-back is in it).
- The headset: the water's reflections in the glass where the water is; the sky behind the far land.

### 16.7 Not verified

- Nothing of section 16 ran in the game.
- The stock pixel shader's lookup (u and v from oT2 and oT3 over oT5, v upward) is derived from the vertex
  shader's patterns and from the flat game being right, not read in the pixel shader's bytecode.
- That the scene camera's projection ignores its port (the mirror renders into a corner) as the water
  camera's full-target one does: if not, the lookup would be off by the port's scale. The headset settles it.
- The dome's radius: the trace's bound radius.
- Estimated values: none. The one new constant, the refusal guard 1e-5, is the existing
  `BuildWaterCameraLocalFromParent`'s.

## 17. The head does not turn in the mirror; the picture wobbles while running (2026-11-28, branch mirror-7-1128)

Nadi's headset run of 2026-11-28 about 21:30-22:05 (the DLL from 1e6554d, sections 1-16): the water's
reflections and the sky in the mirror are right now. Two faults:

- A: "wenn ich meinen kopf bewege mit dem headset tut der char im spiegel das nicht" - turning or tilting
  his head, the character's head in the mirror does not move with it.
- B: "beim rennen mit offenem spiegel wackelt dieser im tablet frame hin und her mit schwarzen balken" -
  running with the mirror open, its picture wobbles to and fro inside the tablet's frame, with black bars.

Both fixes below are built and unit-tested, not run in the game.

### 17.1 What the log shows [M]

`OBVR.log` of the run (Windows, Pimax), 70 cost lines:

| What | Value |
| --- | --- |
| "a corner past the picture in N" of 176-180 eye draws a line | 0 in 59 lines; 5 to 145 in 11 lines (log lines 4358, 4373, 5102, 5111, 5120, 5141, 5647, 5653, 5664, 6676, 6682) |
| Movement logged in the window since the line before | 8 of the 11 (4373, 5111, 5120, 5141, 5647, 5653, 5664, 6676): "Grass: build N at ..." at new places (the player moved 65-199 units), "Tablet: walked 244 / 114 units with it open", or "the player's controls run - the sticks walk under menu". The other 3 (12, 6 and 24 draws) have none logged in their own window but sit next to such windows (4358 after 248 units of grass builds, 5102 before 5111, 6682 after 6676); these lines are sparse (a grass build every ~50 units, "walked" only when the tablet closes), so a short walk can pass unlogged |
| The 30 lines 5569-5637, no movement logged | 0 corners past the picture in every one |
| "the glass turned ... from the steadied" | 0.25 to 0.72 degrees mean, 0.70 to 3.44 most in the 11 lines; 0.14 to 0.69 mean in the 59 others: the turn is not what sends the corners out |
| The run's speed | 341.3 units a second (log 2751, 4341: "AnalogWalk: ... walk 111.9 run 341.3 a second") |
| The frame | 90 Hz (log 5123: "poses 10.97 ms before its vsync") - 3.79 units of run a frame [D] |
| Arm-swing running | at log 2418 and 15138-15168, away from every mirror window: the runs with the mirror up were by the stick |

### 17.2 B: the glass steadied in the world, while the run carries it through the world

**Read.** The steadying (section 13.3, vr/MirrorSteadyLogic.h `StepMirrorSteady`, render/MirrorGlassPass.cpp
`SteadyTheGlass`) filtered the held glass's centre and turn in the game's world. The picture is rendered
after the frame's eye captures and laid on the glass at the next frame's draws through the camera it was
rendered with, also a world camera (vr/MirrorGlassMap.h `MapGlassCorners`, render/TabletQuad.cpp `LayGlass`).
The hands, and with them the tablet, are drawn through the cyclopean camera, which the run and the stick's
turn carry through the world (camera/CameraHook.cpp HandWorldControllersToRenderer: hand = camera times the
hand relative to the head).

**Derived.** Running, the glass moves 3.79 units a frame through the world with the eye. Two things then
missed the picture's margin (7.6 % of each side at the default, 1.6 units of a 21.4-unit glass):

1. The picture of frame N is laid at frame N+1 through frame N's camera, which stood where the run has since
   carried the glass from: the glass's corners project 3.79 units off where they were, across the glass for a
   run across it, and grown or shrunk by the run's part along the normal.
2. The filter lags any move by its delay: at a constant speed by at most 1/(2 pi 0.3) = 0.53 units, but the
   speed's own 1 Hz low-pass keeps the cut-off low for a fraction of a second after every start, stop or
   change of speed, and the lag grows by units then. That lag changing with the speed is the to and fro.

The direct cause is the frame the steadying works in. Locomotion is not something to smooth away: in the room
(the tracking space the controllers are measured in) the run and the stick's turn do not move the glass at all;
only the hand does, and the hand's tremor is what the filter is for. A bigger margin would only hide it at one
speed.

**Proof [unit, mirror_room_test].** The pass's flow modelled with the real functions (`StepMirrorSteady`,
`SteadyGlassCorners`, `MirrorCameraFor`, `PictureViewOf`, `MapGlassCorners`), the glass of section 12.9's
trace (21.4 x 22.9 units, the eye 41.8 in front), MirrorSteady 60, 90 Hz, standing 10 frames then running at
the measured 341.3 units a second:

| Run | Steadied in the world (before): draws with a corner past the picture, worst | In the room (now) |
| --- | --- | --- |
| Across the glass | 89 of 89 moving frames, 19.8 % of the picture past its edge | 0, 0 % |
| Ahead (along the glass's normal) | 89 of 89, 8.1 % | 0, 0 % |
| Slant, 45 degrees | 89 of 89, 19.1 % | 0, 0 % |
| The stick's turn, 90 degrees a second | 1 (the turn's first frame), 0.2 % | 0 |
| A snap turn of 45 degrees, a teleport | - | 0 |

A still hand's 0.3-degree, 10 Hz tremor while running, steadied in the room: 0.045 degrees left of 0.295
(a sixth), as standing in section 13.3. The model runs without a break in the run; the owner's 5 to 145 of
180 draws fit runs over part of each 90-frame window [D].

**The fix, where it is decided.** The pass works in the room (vr/MirrorRoomLogic.h, pure):

- The room in the world for a frame is the cyclopean camera over the head's pose in the room: rot =
  camera x head^T, pos = camera's place - rot x head's place (`MirrorRoomOf`). The head is the one the
  frame's hands were measured from (HandModeFrame's head, noted in camera/hands/Holster.cpp
  `ReadFrameHeadAndHands` through `NoteHandsHead`, after the hand script's), turned into the game's axes
  and units with HandMode's own conversions (`HeadInRoomOf`). mirror_room_test proves with HandMode's
  formulas that the drawn hand then stands in the room on its tracked pose, whatever the camera carries (the
  player's place and turn, a lean's carry, the eyes' arcs - all the room's).
- camera/hands/WorldHands.cpp `PlaceWorldHands` fills the eye's WorldView with the hands (the eight lines
  moved out of CameraHook.cpp unchanged) and the room (`roomValid`, `roomRot`, `roomPos`,
  render/ControllerModels.h). The tablet keeps the room with the hand pose it drew the glass on
  (`MirrorPageState::room`).
- render/MirrorGlassPass.cpp `ReadMirrorFrame`: the held glass's corners and the eyes taken into the room;
  the steadying, the cameras (cyclopean and each eye's) and the decision in the room; `RenderMirror` carries
  the camera into the world only to render (`MirrorCameraInWorld`: a rigid move keeps the frustum and near
  plane - the test compares it with a camera made in the world); the picture's view is noted in the room
  (`MirrorPictureView::inRoom`).
- render/TabletQuad.cpp `LayGlass`: a view made in the room is placed through the room as it stands at the
  draw (`PictureViewForDraw`); one made with no room as it is; one made in the room with no room now is not
  laid (the glass plain dark, counted "not mapped").
- No room (no head pose): the world as before; the room found or lost starts the filter over
  (`MirrorSteadyStartsOver`).

What changes for the eye: the reflected world is the previous frame's picture carried by the room's step,
so a near thing in the reflection stands up to one frame's run (3.8 units) off while running, the far ones
exactly where they belong; before, the glass-plane depth was right and the far world slid by the step [D].
The jumps of section 13.3 (20 units, 30 degrees a frame) now catch a tracking glitch or a glass that went
and came back, no longer a teleport or a snap turn.

Cost [D, not measured]: per frame with the page up, four corners and two eyes into the room and one carry
(a few dozen multiplies); per pass, one camera into the world (a 3x3 product); per eye's glass draw, one
view placed (four products); per eye capture, the room (one 3x3 product). No allocation, no file I/O; the
mirror's cost line grows a second line at its own cadence (every 90 frames with the page up).

### 17.3 A: nothing turns Bip01 Head by the headset

**Read.**
- The body IK holds the trunk, NonAccum up to Bip01 Head, at the standing idle's locals, written every frame
  (game/BodyIk.cpp `StepTrunk`, lines 938-940), and turns the body's root about the vertical only, with the
  head's yaw plus the torso's lag (`StepBodyTorso`, 968-978). The lean turns Bip01 Spine towards the head
  (`StepBodyLean`, 1089-1104).
- The engine's head tracking is stopped for the player while the body is shown: its object's +0x1DA makes
  every reader answer zero or the identity (game/PlayerHeadTrack.h; OBNG knowledge/actor-head-tracking.md).
- The placement stands the skeleton so that the head bone plus the headset's turn times (eyeForward, eyeUp)
  lands on the cyclopean camera - "the head bone the neck's pivot" (game/PlayerBody.cpp ShowPlayerBody's
  placement, game/BodyPlacement.h `BodyRootLocalPos`). It reads the head bone's place only, never its turn.
- In the eyes' renders the head is collapsed (PlayerBody.cpp `HideHeadForThisDraw`); the mirror shows it for
  its own renders (game/MirrorHead.cpp, section 13.1).

So the head in the mirror had the held idle's turn on a body turned only by yaw, with a lag: the headset's
pitch, roll and the yaw within the torso's free turn never reached it [R].

**The fix.** For the mirror's renders only, with the head's showing (game/MirrorHeadTurnLogic.h pure,
game/MirrorHead.cpp):

- Right before the lean, PlayerBody.cpp notes the skeleton's root, Bip01 Head's world turn and the headset's
  world turn the body was stood under (`NoteMirrorHeadRest`, one line; the frame's `headRot`, the cyclopean
  camera's). Before the lean because its tilt carries the head and the headset's own turn already holds it.
- The plan: the headset's turn from the body's level facing (the root's heading, HeadingOf's sense - the
  facing StepBodyTorso gives the root) laid on the noted head, about the head bone's own place:
  world = headset x facing^T x head. With the headset level and facing the body's way it is the held head
  exactly; a turn, a nod, a tilt of the headset turn it by as much (mirror_head_turn_test).
- At each mirror pass, `ShowPlayerHeadForMirror` writes the head's local as the inverse of its parent as it
  stands then (the lean, the arms done) times the plan - the true inverse, as every world target in OBVR is
  laid (a race's height is in the matrices; the test has an Altmer's); `HidePlayerHeadAfterMirror` puts the
  local back before the collapse. The eyes' renders, the booking of the IK's writes and the placement see the
  held local as before.
- Only Bip01 Head, not split onto the neck: the placement takes the head bone as the neck's pivot with the
  eyes at bone + headset x (eyeForward, eyeUp); turning the bone by the headset puts the head's own eyes
  exactly there (the test, for any headset); a share on the neck would move the bone off the place the body
  was stood from, and the face in the mirror off the cameras. Derived from the code, not chosen by look.
- Refusals, in order, each logged when it changes ("Mirror head: not turned with the headset - <why>"; the
  head is then shown as held): no pose noted this frame, no headset, a rotation of no number, a root with no
  heading, at the pass another skeleton or its root turned since the note (`BodyMoved`), the head's parent
  turned over (the left-handed mirror, game/BonePin.h). The note is forgotten after each frame's passes.

Cost [D, not measured]: per pass two 3x3 products, a heading, an inverse, four arc tangents, a walk of at most
eight parents, two writes of the local; nothing while the mirror does not render.

### 17.4 Tests

Written first and run red against stub headers, then green (Windows, MSVC):

| Test | Red | Green |
| --- | --- | --- |
| `mirror_room_test` (new, vr/MirrorRoomLogic.h, with HandMode's conversions): the room from camera and head, round trips, no room as the world, no number; the drawn hands on their tracked pose in the room, the camera moved and turned, an eye beside it; the camera made in the room equal to one made in the world; the view placed for the draw, kept, refused; the run across, ahead, slant, the stick's turn, a snap turn and a teleport, before and now; the tremor while running; the filter started over; the cost's carry | 19 of 42 checks failing | 42 |
| `mirror_head_turn_test` (new, game/MirrorHeadTurnLogic.h): level forward unchanged; a turn, a nod, a tilt, a lagging body; the eyes on the placement's cameras; the local under a leaned and a race-scaled parent; every refusal and its order; the cost | 34 of 38 failing | 38 |

The whole suite: 358 of 360 pass; the two that fail are the known ones (`water_visual_harness`,
`grass_flicker_map`: no numpy here). `function_sizes_test` green; CameraHook.cpp's row lowered to 12375 (the
hands moved out), no row raised. The DLL builds with no new warning. Scenario
`tools/hand-scripts/tablet-mirror-world.txt`: marks `mirror-head-turn`, `mirror-head-nod`, `mirror-head-tilt`
(the head turned 25 left, 15 down, 10 towards the right ear) and `mirror-run` (four seconds of the stick),
expecting the new lines and rejecting a refused turn and a frame not steadied in the room: **written, not
run**.

### 17.5 What the next log must show

- Every 90 frames up, under the cost line: "Mirror: steadied in the room in N frames, in the world (no room)
  in 0; the room carried the glass X units a frame mean, Y most; the head turned with the headset in P of P
  passes, D degrees from the body's facing mean, E most". While running X about 3.8 (the run's step), and
  the cost line above it "a corner past the picture in 0" or near it - against 5 to 145 before. Frames in the
  world while the headset is on: the room was not found (the head pose missing), which the fix needs.
- "Mirror head: turned with the headset - D degrees from the body's facing (L left, U up, R towards the right
  ear)" for the first three passes; L, U and R as the head was held then.
- No "Mirror head: not turned with the headset - ..."; "body turned since" would mean something turns the
  skeleton's root between the body's pose and the mirror's pass (the body's give, game/BodyGive).
- The trace's "steadied in the room".
- The headset: the face turning, nodding and tilting with the head; the picture whole in the frame while
  running, the reflection carried along with the tablet.

### 17.6 Not verified

- Nothing of section 17 ran in the game.
- That the noted head is the head the frame's hands were measured from in every frame kind (menus, the menu
  stand-in, hand scripts): read for the camera pass's UpdateHandMode path; the cost line's "in the world"
  count and a corner count near 0 while running settle it.
- How the neck reads at a large turn: if the body's neck is skinned to both the neck and the head bones [G:
  the run of 14.1 found 2 skins on the head's bones, which ones not logged], a head turned far from the body
  stretches it; the torso follows the head past its free turn. Headset.
- The face stays still in the mirror (no blinks, no expressions): the engine's head-tracking stop freezes the
  face with it (OBNG knowledge/actor-head-tracking.md). Not changed here.
- That the head's own eyes stand at (eyeForward, eyeUp) from the bone in the held pose is the placement's
  calibration, not re-measured; if they do not, the face in the mirror sits off the cameras by the
  calibration's error, as it did before the turn.
- The left-handed mirror: the head is not turned (refused, logged).
- Estimated values: none. The new code introduces no tuned constant; the log budgets (three "turned" lines,
  24 lines in all) follow `NoteRefusal`'s 24. The test's inputs - 341.3 units a second, 90 Hz, the glass of
  12.9 - are the logs' measurements.

## 18. The head in the mirror looks at the holding hand, not out of the glass (2026-11-29, branch mirror-8-1129)

Nadi's headset run of 2026-11-28, late (the DLL from 9ef7f22, section 17): the head in the mirror turns
with the headset now, "nur dass der player kopf die tablet haltende hand anschaut und nicht den spiegel" -
the reflection looks at the hand holding the tablet instead of out of the glass at him. What a real mirror
gives: looking at it, the reflection looks back (eye contact).

The fix below is built and unit-tested, not run in the game.

### 18.1 What the log shows [M], and what follows from it [D]

Log `OBVR-run-logs/2026-11-28-2307/OBVR.log`, the first mirror passes (the right hand pointing its laser,
log 2809 and 2811, so the tablet in the left [D]):

| Log line | Read |
| --- | --- |
| 2815, left eye | the glass's middle at 165.0 -13.4 65.7, 24.7 x 26.4 units; the eye 44.6 in front (facing 0.94); the mirror's camera at 176.7 -58.1 54.9; frustum -0.480 0.073 -0.005 -0.597, near 44.6 |
| 2865, right eye | the eye 45.5 in front (facing 0.95); the camera at 172.5 -59.0 53.8; frustum -0.376 0.166 -0.004 -0.584, near 45.5 |
| 2818 | "turned with the headset - 33.9 degrees from the body's facing (6.4 left, -33.3 up, 1.9 towards the right ear)" |

The mirror camera's frame is the glass's (vr/MirrorGlassLogic.h `MirrorCameraFor`: forward the normal,
up the glass's up, right the glass's left), so each frustum gives the glass's middle in it: for the left
eye 9.07 units to the glass's right of the eye's foot on the glass and 13.4 below it, 44.6 deep; the right
eye's 4.78 and 13.4, 45.5. With the two camera positions this fixes the glass's frame in the world [D]:
normal (-0.094 0.847 0.524) - 31.6 degrees above level, towards the player; right (-0.990 -0.022 -0.142);
up (-0.109 -0.531 0.840). The eyes, reflected back: left 168.3 17.4 101.6, right 164.0 18.1 101.4,
4.42 units apart (the log's IPD 63.1 mm, log 192, at 70 units a metre: 4.42 - it checks out); their baseline 2.0 degrees off
level, right side down - the logged 1.9 towards the right ear [check].

The headset's forward [D] is square to that baseline, 33.3 degrees down: (-0.099 -0.830 -0.549). Against
the glass:

| What | Value [D] |
| --- | --- |
| The eyes' own reflection (where the line from the eyes square into the glass meets it) | 6.9 units left of the glass's middle, 13.4 up - at its top edge (half height 13.2) |
| Where the headset's forward meets the glass | 2.0 right of the middle, 13.0 up |
| The headset's forward from eye contact (the line square into the glass) | 11.2 degrees, all of it across: towards the glass's right (the viewer's right); 0.6 down |
| The headset's forward from the glass's middle | 16.0 degrees |

So a face looking exactly along the headset would have its reflection look 11.2 degrees past the viewer's
eyes to his right - the share of his gaze his eyes made inside the headset (they looked at the reflection's
eyes, 11 degrees left of where the head pointed). That is not "at the holding hand" (the left hand, low
and left). What the face really did is in no log line: the held head's own face direction was never
logged. The new lines (18.5) log it.

### 18.2 The cause [R/D]

Section 17's plan (game/MirrorHeadTurnLogic.h, until now): world = headset x facing^T x held, the facing
the body's level facing (the root's heading), held the head bone's world turn read right before the lean.
The face then points along headset x (facing^T x held x face-in-bone) [R: the code]. That is the headset's
forward only if the held head's face looks straight along the body's facing, level - and nothing makes it
so [R]: the idle animates Bip01 Head (a controlled block of `meshes/characters/_male/idle.kf`, no constant
pose among its plain interpolators), the body IK holds the trunk from whichever idle frame it took
(game/BodyIk.cpp `StepTrunk`) and stands it upright about the body's forward only
(game/BodyUprightLogic.h) - its pitch and yaw stay. However far that held face looked off the body's
facing - down, to a side - the face in the mirror looked off the headset by exactly as much, in the
headset's own frame, at every turn of the head [D]. A head bowed in the idle and turned with a player
looking 33 degrees down at the tablet looks further down still: at the tablet's lower edge, where the
holding hand is.

The test's version (mirror_head_turn_test, `TestLevelForward`): a held face 12 left and 18 down of the
facing leaves the old plan's face 21.5 degrees off the headset's forward.

The brief's other suspects, each checked:

- A sign mirrored in the turn: no [R]. NiMatrix33's product is the plain one (game/NiMath.h), the headset
  matrix has Oblivion's camera axes (x right, y forward, z up, core/Rotation.h `ForwardOf`), and the log's
  numbers agree: the logged roll 1.9 matches the eyes' baseline 2.0 taken from the trace.
- The eyes' offset (parallax): the face's own eyes stand at (+-2.05, 8.14, 6.02) in the face model
  [R: EyeLeft/RightHuman.nif vertices, below]; the placement puts the cameras at (0, 5.6, 6.0) from the head
  bone in the headset's frame ([Body] EyeForward, EyeUp). With the face made the headset's frame (the fix),
  the face's eyes stand 2.54 units ahead of the cameras on their own line of sight, 0.02 off it - no
  angle between the two [D, mirror_head_turn_test].
- The eyeballs turned of their own: Oblivion moves the eyes through the face's animation (the FaceGen
  head-tracking object, which also carries the expressions); OBVR stops that object for the player with
  its +0x1DA (game/PlayerHeadTrack.h), whose readers then answer zero (OBNG knowledge
  actor-head-tracking.md) [R]. So the eyes stay at their mesh's rest, straight along the face's +y [D];
  whether the frozen values are exactly zero in the game is not verified.
- The head bone's own axes: they do not matter to either plan by themselves (both lay a turn on the held
  head); what matters is where the face is in the bone, read below.

### 18.3 The face's frame, read [R]

- `meshes/characters/imperial/headhuman.nif` (Oblivion - Meshes.bsa, file version 20.0.0.4): the face
  skin's root-parent-to-skin turn is the identity, its translation (0, 1.187, -112.441) - the skin's space
  is the model's axes (x right, y forward, z up; skeleton.nif's toes stand at +y, the left thigh at -x)
  with its origin on the head bone's bind place. Bip01 Head's skin to bone (file offset 0xEB0A):
  rows (0 0.0028 1), (0 1 -0.0028), (-1 0 0) - the face's forward along the bone's +y, its up along the
  bone's +x, its right along the bone's -z.
- `eyelefthuman.nif`, `eyerighthuman.nif` (186 vertices each): centroids (-2.052 8.138 6.022) and
  (2.052 8.138 6.022); x from 0.99 to 3.05, z from 5.00 to 7.06 (symmetric about the centroid), y from
  7.40 to 8.86: each eyeball's cap faces +y, level, straight ahead.
- In the game OBVR reads the skin to bone from the drawn face itself (FaceGenFace, the skinned face under
  "BSFaceGenNiNodeSkinned", log 1730): NiSkinData's bone rows at +0x44, 0x4C each, the skin-to-bone
  NiTransform at +0x00 (as game/BodyView.cpp reads them), for the bone that is Bip01 Head. A direction d of
  the face model stands in the world at headWorld x skinToBone x d (game/BodyViewLogic.h SkinVertices).

The engine's own head tracking has a fixed head frame too [R, Oblivion.exe]: `0x0054B5A0` builds
`A = FromEulerAnglesXYZ(1.55246, 0.13530, 1.56943)` (`0x00711580`, X x (Y x Z) with Gamebryo's rotations,
read from its assembly) and returns the local that makes Bip01 Head's world NonAccum x B(yaw, pitch) x A
(`0x007117C0` builds B; the only call of `0x0054B5A0`, at `0x0055D71D`, writes parent-world x local x a matrix of the
face's animation object into the world turn of its node's parent - by its +0x106/+0x108 flags and that
object, a BSFaceGenNiNode's update writing Bip01 Head [D]). A stands 7.78 degrees from skeleton.nif's bind head in NonAccum's frame. OBVR does not
use A: it is the engine's reference for its own look-at, and the face skin is the frame actually drawn.
Written to OBNG knowledge actor-head-tracking.md.

### 18.4 The fix, where it is decided

game/MirrorHeadTurnLogic.h `PlanMirrorHeadTurn(rest, face)`: world = headset x face^T x held, the face the
held head's face frame (game/MirrorHeadFaceLogic.h `FaceFrameIn`: the columns of held x skinToBone, the
forward made unit, the up square to it, the right their cross). The face's right, forward and up become
the headset's, for any headset; a held face looking straight along the facing leaves the head as held;
the held head is turned by a rotation about its own place, so a race's height laid into its matrix stays
as it was (the tests). The turn from the body's facing is still worked out, for the log only.

- game/MirrorHead.cpp: the walk that finds the head's skins also reads the face's skin to bone - the
  FaceGenFace shape's, else the first skin with the head bone itself among its bones; a rotation only
  (`UsableFaceRotation`). `KeepMirrorHeadFace` keeps it for its head bone: a pass whose read fails turns
  the head with the face read before - no frame of the held pose between two turned ones (no flicker,
  `TestFrames`). A head whose face was never read is not turned ("no face read", logged), from its first
  pass on: never half turned.
- After the head's true transform is written, the face's forward is read back from it and measured
  against the glass (render/MirrorGlassPass.cpp `GazeOfPass`, `MirrorGazeOf`): the trace's "Mirror gaze"
  line and the cost line's mean and most.
- Refusals, in order: no pose noted, no headset, no number, **no face read (new)**, no facing, then at the
  pass: body turned since, mirrored. Each refusal shows the head as held, as before.

Cost [D, not measured]: the walk now looks at every bone of each skin on the head for the head bone itself
(it stopped at the first bone on the head): about ten skins of up to five bones, a parent walk each, on
the passes it already ran (0.017 ms a pass with it, log 2897); per pass one more 3x3 product and a
Gram-Schmidt for the plan, one for the drawn face, a few dot products and three arc tangents for the gaze.
Nothing while the mirror does not render; no allocation; the new log lines at most eight face lines a
session and one gaze line per trace pass.

### 18.5 Tests

Written first and run red against stub headers (the face logic returning nothing, the plan of section 17
unchanged), then green (Windows, MSVC):

| Test | Red | Green |
| --- | --- | --- |
| `mirror_head_face_test` (new, game/MirrorHeadFaceLogic.h): usable face turns (the vanilla skin's, scaled, sheared, mirrored, no number); the face kept frame by frame, another head, no head; the face's frame with and without a race's height, degenerate heads; the angle between rotations; the gaze with the geometry of 18.1 (11.2 past the eyes to the right, 16.0 from the middle, meeting 8.9 right of the eyes' reflection), eye contact, a face turned away, no number; the cost line's gaze | 19 of 35 failing | 35 |
| `mirror_head_turn_test` (changed): the face the headset's frame for a level, turned, nodded, tilted headset and a lagging body; the held face reported (12 left, 18 down) and the old plan's 21.5-degree miss; a straight held face left as held; the face's eyes 2.54 ahead of the cameras on their line; the local under a leaned and a race-scaled parent; the new refusal and its place; five passes with failed reads in between all turned alike; a face never read refused from the first pass | 17 of 53 failing | 53 |

The whole suite: 362 of 364 pass; the two that fail are the known ones (`water_visual_harness`,
`grass_flicker_map`: no numpy here). `function_sizes_test` green, no row raised. The DLL builds with no
new warning. Scenario `tools/hand-scripts/tablet-mirror-world.txt` expects the face line, the gaze line and
the cost line's gaze, rejects "no face read": **written, not run**.

### 18.6 What the next log must show

- Once: "Mirror head: the face from FaceGenFace's skin - its forward along the head bone's (0.0028 1.0000
  0.0000), its up along (1.0000 -0.0028 0.0000); the FaceGen node of the eyes turned E degrees from it".
  The forward and up as read in 18.3 for a vanilla head (a replaced head mesh may differ); E near 0 says
  the eyes hang in the face's frame. "no face read" would mean no skin on the head has Bip01 Head itself.
- The first three passes: "Mirror head: turned with the headset - ... ; the held head's face looked L left,
  U up, R towards the right ear of the body's facing". L and U are what the face in the mirror was off the
  headset with the DLL of 2026-11-28: the size of the fault fixed here, measured. If both are within a
  few degrees, the fault was not there and the gaze line below has the rest.
- Each trace pass: "Mirror gaze: the face drawn D degrees from eye contact (X towards the glass's right,
  Y up), C from the glass's middle; its line meets the glass's plane in front, R units right, U up of the
  eye's own reflection". D is now the share of the gaze the eyes make inside the headset: about 11 in
  the geometry of 18.1, across, not down.
- Every 90 frames up, the second cost line ends "the face drawn M degrees from eye contact mean, N most
  in P passes".
- The headset: the reflection's face looks along the player's head - nodding, turning, tilting with it -
  and no longer down at the holding hand.

### 18.7 What is left: eye contact needs the eyes

A face that follows the headset meets the viewer's eyes only when he looks straight down the line of his
head. Looking at his reflection's eyes he also turns his own eyes in the headset (11.2 degrees in 18.1),
and the headset does not track eyes; the character's eyeballs stay at their rest. Two ways, the owner's
choice, neither built:

| Way | What it gives | Cost |
| --- | --- | --- |
| Turn the reflection's eyes towards the viewer (the FaceGen look modifiers, which OBVR's +0x1DA freezes with the rest of the face's animation) | real eye contact while the head follows the headset | large: the face's animation object would have to be split (look and face kept, look-at off) or its eye modifiers written; engine unknowns |
| Aim the head itself at eye contact when the eyes' reflection is in the glass | eye contact, the head off the player's by the eyes' share (about 11 degrees) | small: one more turn in the plan; but the reflection's head no longer matches the player's exactly |

### 18.8 Not verified

- Nothing of section 18 ran in the game.
- That the game's face is FaceGenFace with the vanilla head's skin to bone: read from the file, the log's
  face line checks it.
- How far the held face looked off the facing in the run of 2026-11-28: not logged then; the new turned
  line measures it. Until then the cause is shown in the code and the tests, its size in that run is not.
- That the eyes' rest is straight ahead in the game (the frozen look modifiers at zero): derived from the
  readers answering zero, not measured.
- Constants the new code introduces, none tuned to a look: `kFaceRotationSlack` 0.01 (a column 0.5 %
  off unit length or two columns 0.6 degrees off square is no rotation - a guard against a misread row,
  the vanilla skin's columns are unit to 0.0001); the 1e-8 floors against a zero vector; the gaze's
  meeting needs the face at least 0.01 into the glass (89.4 degrees). The log budgets: eight face lines a
  session, as `NoteRefusal`'s pattern.

## 19. The mouth follows the voice (2026-11-30, branch claude/mirror-mode-mouth-animation-5fwphw)

The wish, passed on by Nadi (2026-11-30, "Füge das hinzu beim Mirror mode"): "It would be cool to
have your mouth move when you talk. I know some content creators would like that." Built and
unit-tested, the DLL built by MSVC in CI; **not run in the game** (19.6).

### 19.1 What the player gets

- A setting, "Mouth moves when you talk" ("Your mouth in the mirror moves as you speak. Listens to
  your microphone only while the mirror is up"), on the settings page after "Mirror depth";
  `[Tablet] MirrorMouth`, **0 by default**. Off by default because a microphone that listens is
  the player's choice (the same call as `docs/voice-spec.md` 2 for Voice), and Windows shows its
  microphone mark while one is open.
- With it on and the mirror up: the mouth in the glass opens as the player talks - a quiet voice a
  little, a loud one wide - and shuts in the pauses; the room's own noise (a fan, the headset's
  hiss) opens nothing. A voice already going when the mirror opens shows from its first pause.
- The microphone is Windows' default recording device (SteamVR can make the headset's the default,
  voice-spec 6); OBVR.log names it. It opens with the mirror's page and closes five seconds after
  the page goes, so a turn of the page or a glance away does not close and open it again. Only how
  loud each block is is read; nothing of the sound is kept, written or sent.
- It needs the live mirror (`MirrorWorld=1`) and the head in it (section 13); with `[Body]
  Visible=0` there is no face to move.

### 19.2 How it runs

| Where | What | Unit |
| --- | --- | --- |
| The microphone's thread (`platform/MicLevel.cpp`), started on the first frame the page is up with the setting on, ended when the five seconds run out | COM in its own apartment; the default capture endpoint, WASAPI shared mode with the device's own mix format (float, 16, 24 or 32 bit, any channels), a 200 ms buffer, looked at every 10 ms; each block's mean power in dB (`platform/MicLevelLogic.h` `MicBlockLevelDb`), through the envelope (`game/MouthEnvelopeLogic.h`) into an atomic opening, 0 to 1 | pure: `ReadMicFormat`, `MicBlockLevelDb`, `StepMicWant`, `MicRetryMs`, `StepMouthEnvelope` |
| The mirror's pass, once a frame (`render/MirrorGlassPass.cpp` `StepMouth`) | the microphone wanted or not; the opening read (or `[Debug] MirrorMouthTest`'s fixed one); the page down: the mouth shut once | `game/MirrorMouthLogic.h` `PlanMirrorMouthClose` |
| Before each of the mirror's world renders (`RenderFromMirror`, right after the head is shown) | the opening as the two jaw phonemes, written into the face; the face's shapes made from them for both FaceGen nodes | `MouthPhonemesFor`, `PlanMirrorMouthRender` |

The envelope: the room's noise followed as a floor (down with a 0.4 s time constant, up at
2 dB a second, held between -80 and -25 dB); the opening 0 at 8 dB above the floor, 1 at 28 dB, a
straight line in dB between; opening with a 25 ms time constant, closing with 60 ms. All of these
are first guesses, checked only against made-up voices in `mouth_envelope_test` (syllables at four
a second over a fan: 0.98 open at the first syllable, 0.83 after ten seconds, 0.16 in the pauses).

The phonemes: Aah carries the first half of the opening, BigAah the second, crossing so the two
never add past one (`MouthPhonemesFor`: 0.25 is Aah 0.5; 0.5 Aah 1; 0.75 both 0.5; 1 BigAah 1).

### 19.3 The engine side: what was read and what was derived

| Fact | Source | Mark |
| --- | --- | --- |
| The player's head-tracking object is the process's +0x15C, through HighProcess's slot +0xE8 = 0x0064B350 | `game/PlayerHeadTrack.cpp` (its bytes checked at the start) | [R] |
| That object also carries the face's animation (expressions, phonemes, modifiers); its +0x1DA stops it, every reader answering zero | OBNG `knowledge/actor-head-tracking.md` | [R by OBNG] |
| It is xOBSE's `BSFaceGenAnimationData` (0x1E0 bytes, +0x1D5 and +0x1DA where xOBSE has them) | xOBSE `obse/obse/NiExtraData.h` (llde/xOBSE 99930e1) against the offsets above | [D] |
| Its methods 0x15/0x16, 0x17/0x19, 0x1A/0x1B, 0x1C/0x1D are read/write pairs over 13, 17, 16 and 1 values (xOBSE's comments "max = 0x0C / 0x10 / 0x0F / 0") | xOBSE's declaration order; OBNG read the slots 0x18, 0x23-0x26 and 0x37 in 0x0055D4C0 at exactly the places that order gives (`re/functions/0x0055D4C0.md` C2) | [D] |
| 16 values are the phonemes, in the lip files' order (Aah, BigAah, BMP, ChJSh, DST, Eee, Eh, FV, I, K, N, Oh, OohQ, R, Th, W): so 0x1A (+0x68) reads a phoneme's weight and 0x1B (+0x6C) writes it, Aah 0 and BigAah 1 | the count; the order is the one the later games of the engine keep | [D/G] |
| 0x0055D1B0 (this = a FaceGen node, one dword whose low byte is "changed") is what the FaceGen node's update 0x0055D4C0 calls to carry the animation into the face (step 9; for the player whenever the animation changed, branch B24) | OBNG `re/functions/0x0055D4C0.md` | [R by OBNG], what it does inside [D] |
| The player's two FaceGen nodes: the skinned face (the player's virtual at 0x134) and the parts under Bip01 Head (mouth, teeth, tongue among them) | `game/HeadCull.cpp` (Debug.BodyTreeProbe) | [R/M] |

So a write is: the stop byte +0x1DA lifted (OBVR sets it while the body is shown,
`PlayerHeadTrack.cpp`); Aah and BigAah written through +0x6C; the morph 0x0055D1B0 called for each
FaceGen node with 1; the stop byte put back as it was. Nothing else of the frame sees the byte
lifted, so the head tracking and the spine's turn stay stopped. The eyes never see the face (the
head is collapsed for them), so writing it between the eyes' renders and the mirror's changes only
the mirror.

The write is made at every mirror render while the mouth is open, after the head switch's
`UpdateNodeTransforms(head)`: that update reaches the FaceGen node under the head, and whether it
carries the face's old weights into the parts is not read - written after it, it does not matter.
A shut mouth over a shut mouth writes nothing.

### 19.4 The checks, and the refusals

Before the first write and whenever what they check changes (`MirrorMouthRefusalFor`, in order):
the face's object read (else it waits: loading, no body yet); its table's +0x68 and +0x6C inside
the game's code (0x00401000 to 0x00BB0000, the function list's range); at least one FaceGen node;
each node a FaceGen node (its class BSFaceGenNiNode, as HeadCull.cpp finds the parts' node, or the
FaceGen update 0x0055D4C0 in its table's first 64 slots); the update's call
of 0x0055D1B0 found in its bytes between 0x0055D858 and 0x0055D864 (an `E8` whose target is
0x0055D1B0). The first write is read back through +0x68: a weight that does not come back as
written puts the old weights back and turns the mouth off for the session. The checks that say
"not the game this was written against" (`MirrorMouthRefusalStops`) all turn it off for the
session; each refusal is logged once when it changes ("Mirror mouth: ...").

The microphone: a missing device, a format it cannot read or a device that refuses is logged once
("Microphone: none to listen to - <why> (<code>)") and tried again while the mirror is up, after 1,
2, 5, then 10 seconds; a device that fails while listening (unplugged) is closed and opened again.

### 19.5 The cost

- **Per frame on the game thread**, the mirror's page down: two comparisons and a branch (no clock
  read once the microphone is closed). Page up with the setting on: a clock read, an atomic store
  and an atomic load.
- **Per mirror render while the mouth is open**: the checks (cached), two virtual calls and the
  morph of both FaceGen nodes. The morph's cost is **not measured**; the engine itself calls it
  3 500 to 4 600 times in ten seconds with 60 NPCs near (OBNG `knowledge/skinned-vertex-streams.md`,
  run -220046), so it is work the game does all the time. With `MirrorDepth=1` it runs twice a frame
  (once per eye's render).
  The cost line "Mirror mouth: 90 writes - X ms mean, Y ms worst" measures it; if the second
  render's write proves unneeded (the head's update leaves the face alone), the write moves to the
  first render only.
- **On events**: the thread's start (CreateThread on the game thread) when the microphone opens;
  everything else of the device on its own thread, which sleeps 10 ms between looks.

### 19.6 Tests, and what ran

| Test | Checks |
| --- | --- |
| `mouth_envelope_test` (new, `game/MouthEnvelopeLogic.h`) | 39 |
| `mic_level_test` (new, `platform/MicLevelLogic.h`) | 51 |
| `mirror_mouth_test` (new, `game/MirrorMouthLogic.h`) | 50 |
| `config_test` (Windows only): MirrorMouth's default and reading, MirrorMouthTest | 4 new, not run here |
| `settings_list_test`: the new row pinned in `tests/settings-rows.txt` | green |

Written in a Linux cloud session without the game, the EXE's decompile or the Windows SDK: the
tests were written with the code, not run red first; the envelope's tuning was changed once by the
syllables check (the release from 80 to 60 ms, so a pause shuts the mouth to 0.16, not 0.26). The
native suite there (clang 18, `-m32`): 336 of 340 pass; the four that fail - `holster_sign`,
`water_reprojection`, `scroll_menu`, `mirror_glass_map` - fail the same on the untouched HEAD
(4806b0b) with that compiler. `function_sizes_test` green, no row raised. The DLL could not be
built there (no Windows SDK); the repository's workflow, started by hand on the branch (run
46378716924, commit ad3f343, windows-latest), built it with MSVC - no warning in a new or changed
file (the one in `vr/TabletLogic.h`, `side` at line 811, is the old one, moved down four lines) - and
ran the Windows suite: 354 of 354 pass, `config_test`, `settings_list_test` and the three new ones
among them.
Scenario `tools/hand-scripts/tablet-mirror-mouth.txt` (the mouth wide, half, shut at fixed
openings, then the microphone, then the tablet put away), **written, not run**.

### 19.7 Not verified, and what settles each

- **That +0x6C writes a phoneme's weight and +0x68 reads it.** The first-write line ("Aah ... BigAah
  ... written, ... read back") and the scenario's `mouth-wide` eye dump.
- **That the morph shows the weights the setter writes.** If the read-back holds and the glass still
  shows a shut mouth, the morph reads a blend the timed advance (the object's +0xDC, step 6 of
  0x0055D4C0) makes and the write does not reach: read +0xDC and +0x8C first, then call the advance
  with no time before the morph.
- **That BigAah and Aah are 1 and 0.** The eye dumps at `mouth-wide` (BigAah) and `mouth-half`
  (Aah): another phoneme shows as another mouth shape (lips pressed for BMP, rounded for OohQ).
- **That lifting +0x1DA is needed, and harmless for the length of the write.** Read the readers
  0x00549640..0x0054ABC0 for what they test.
- **The microphone under Proton** (winepulse's capture) and on Windows; the log's "Microphone:
  listening to ..." with the device's name.
- **The feel in the headset**: the gate, the full level, the attack and release; whether the jaw
  alone reads as talking, or the lips want a second shape (Oh or Eh by the voice's brightness: a
  later step).
- **The cost**: the cost line's mean and worst, and the frame's worst with the mouth moving against
  shut (the profiler, `--exclusive`).

### 19.7a First run in the game (2026-12-03, Linux, headless, stand-in runtime)

- **Found [R]:** +0x6C does not write what +0x68 reads. The shipped bytes (Oblivion.exe 1.2.0416):
  0x0054BF70 (+0x68) is `mov edx,[ecx+0x100]; add ecx,0x100; ... call [edx+0x48]` - the current
  phonemes' keyframe; 0x0054BFB0 (+0x6C) is `mov edx,[ecx+0xC8]; add ecx,0xC8; ... call [edx+0x4C]`
  - the speech's keyframe (tes4decomp-public names them `CurrentPhonemeData` and
  `CurrentSpeechPhonemeData`). Only the face's own update carries the speech's into the current
  ones, and OBVR stops that update while the body shows (+0x1DA). The morph reads the current ones
  through the getter (tes4decomp-public `BSFaceGenNiNode::ApplyFacialPhonemes`). So the first run
  logged "Aah 0.000 and BigAah 1.000 written, 0.000 and 0.000 read back - not the same" and turned
  the mouth off (tablet-mirror-mouth 20261203-110809-slot1, FAIL).
- **Fix:** the weights go into the getter's keyframe (+0x100) through that keyframe's own write
  (+0x4C of its table), both read from the two methods' bytes at the first write
  (`ReadPhonemeMethod`, `PhonemeAccessFor` in `game/MirrorMouthLogic.h`; bytes of another shape
  refuse as "phoneme methods outside the game's code"). `mirror_mouth_test` red before (no such
  functions), green after with the shipped bytes and five refusing shapes.
- **After [M]:** "the weights written into its keyframe +0x100 (the getter's, the morph's), through
  its +0x4C"; "BigAah 1.000 written, 0.000 and 1.000 read back"; "written - the mouth in the mirror
  moves with the voice"; the glass's eye dump at `mouth-wide` shows the jaw open, at `mouth-shut`
  closed. The write and both morphs: 0.022 to 0.029 ms mean over 90 writes, 0.057 ms worst (not
  `--exclusive`). tablet-mirror-mouth 20261203-111227-slot2 PASS.
- Before the fix no mirror scenario had chosen the Mirror tab: their finger places were from
  2026-11-20, before the page was held like the sword. Placed anew from the run's reads
  (tablet-mirror-tab.txt's header); tablet-mirror-tab, -camera and -world PASS the same day.

### 19.8 For OBNG

The derived map of `BSFaceGenAnimationData`'s read/write pairs (19.3: expressions 0x15/0x16,
modifiers 0x17/0x19, phonemes 0x1A/0x1B at +0x68/+0x6C, custom 0x1C/0x1D) belongs in
`../OBNG/knowledge/actor-head-tracking.md` as [D], with the first run's read-back as its check. Not
written there from the session that built this: its copy of OBNG was read-only.

## 20. The tablet's camera: selfie, back lens, photos (feasibility and build, 2026-12-02)

The wish (Nadi, 2026-12-02): "Machbarkeitsstudie zu einem selfie mode und einem camera mode am
inventory mirror tab. Also screenshots von dem was der mirror sieht und wenn ich einmal hoch oder
runter swipe dreht er sich und ich kann wie mit einer Tablet Kamera fotos schiessen. Mit swipe
zurück zu selfie mode. Wie auf einem echten tablet mit kamera. Wenn machbar dann Implementierung."

### 20.1 Verdict

**Feasible, small to medium, built.** Everything hard is there already: the world rendered from a
camera of OBVR's choice into a texture of its own once a frame (sections 12-15), the finger read on
the tablet's face as on a touch screen (`vr/TabletTouch.h`), a PNG writer (`stage/PngStream.h`,
miniz). What is new [R, this change]:

- **The back lens** is one more camera for the same pass: in the glass's middle, looking away from
  the face, a phone's 65 degrees across the glass's long side [G], the near plane at 10 units (14 cm).
  It is a plain proper rotation whose right is the glass's right, so the picture goes onto the
  glass unflipped (`vr::GlassTexCoords(..., flipped=false)`), stuck to the corners like a screen.
  The bone rebase holds for it as for the mirror's camera: a translation whatever the turn (12.2,
  point 2). The head is shown for its render as for the mirror's (`game/MirrorHead.h`).
- **Cost:** the back lens renders one picture for both eyes (a screen has no depth), so with
  `MirrorDepth=1` it costs one world render a frame where the selfie costs two: about half of the
  selfie's 1.3-2.6 ms (14.1, 15.1 [M]) [D, not measured]. It sees a 65-degree cone, wider than the
  mirror's about 46, so a pass may draw somewhat more than one selfie pass [G].
- **The photo** costs nothing per frame. On the tap's frame: the picture rendered at the texture's
  full size (`MirrorPixels`, 1024) instead of the glass's size on screen, a system-memory surface
  made, and `GetRenderTargetData` queued. Two frames later the copy is locked and cut (the GPU has
  long finished it, so the lock should not wait [G: on Windows' own D3D9 GetRenderTargetData may
  itself wait for the GPU - the log line says]), and a thread of its own packs the PNG and writes it.
  The log line "Mirror: photo taken ... the copy N ms, read N ms" measures the render thread's
  share of each photo; "photo saved ... written in N ms on its own thread" the rest.

### 20.2 How it works

- **The touch** (`vr/MirrorCameraLogic.h` `StepMirrorTouch`, read in `vr/MenuPlace.h`
  `StepMirrorFinger` from `StepFingerOnTarget`): only on the Mirror tab, only on the glass (inside the
  frame, `vr::MirrorPageOf`), with the tablet's own contact (`StepTabletContact`: where a touch begins
  and ends is the same as on the page). A tap - down and up within the slop (2 cm) and a second - is
  a photo; drawn up or down past 4 cm (more up-down than across) turns the camera once per touch, the
  moment it passes, as a camera app turns while the finger is still down. Held longer, moved and let
  go, off the glass's edge, curled, pushed far through: nothing. The game's page underneath still
  gets nothing (`MirrorTabToLayer`, `KeepMirrorFromGame`). The gesture rides out in
  `TabletTouchReport::mirror` (so `HandMode.h`, at its size limit, did not grow) and
  `camera/hands/ControlsOut.cpp` hands it to `render::NoteMirrorGesture` (counted atomically, taken
  at the next pass).
- **The A button** (Nadi, 2026-12-02: "lass uns auch per button auslösen ... mit A buttons auf einem
  der beiden controller"): an A on either controller, on its press, is a photo too
  (`vr::StepMirrorButton`, in `KeepMirrorFromGame`, which the hand mode calls last in every menu
  frame). The press is tracked on every tab, so an A still held when the Mirror tab is chosen takes
  nothing. In a menu the right A did nothing and the left A dropped the inventory's item under the
  cursor [R, `PlanHandControls`, `JudgeDropPress`]: on the Mirror tab that drop's click was already
  kept from the game, and now its gate says nothing either (`dropGate` None).
- **The snap** (Nadi: "wir wollen einen schnapp ton"): `OBVR_Sounds\shutter.wav` through
  `game::PlayPluginWave` (winmm, as the slap) when a photo is asked, not when a tap is dropped. The
  file is synthesised by `tools/make-shutter-sound.py` - two clicks of band-limited noise 70 ms apart,
  a thump under the first, a ring on the second, 0.16 s - so nothing is recorded and no licence is
  carried; it is in the self-check's and the doctors' lists and the release's zip
  (`assets/sounds`). Remade on 2026-12-03 as a phone's mechanical click, with a tick for the
  self-timer (20.6).
- **The lens** (`render/MirrorGlassPass.cpp` `TakeGestures`): an odd count of swipes turns it; the
  glass goes dark until the other lens's first picture (no old picture shown the wrong way round),
  the eyes' budget and the trace start over, one line "Mirror: the camera turned to the back camera /
  selfie". The lens is kept for the session (a camera app remembers it).
- **The back lens's camera** (`vr::LensCameraFor`): built only while the mirror's camera says the eyes
  see the glass's face (Ok); turned away, edge-on or out of view it skips as the mirror does. It
  stands on the steadied glass (`MirrorSteady`): a phone's steadied video. Its picture is not laid
  through its camera (that mapping is a mirror's: the glass lies behind a back camera) - stuck to the
  corners, unflipped.
- **The shutter** (`vr::MirrorShadeLevelAt`): the glass's tint drops to black for 60 ms and comes
  back to the mirror's 90 percent over 0.25 s, as a phone's screen blinks; the turn of the camera
  blinks the same. `TabletQuad::SetMirrorShade`, handed on only when it changes.
- **The photo** (`render/MirrorPhoto.cpp`, `vr::StepMirrorPhoto`): one at a time; a tap while one is
  on its way is said and dropped. The steadied margin is cut off a selfie's picture
  (`vr::MirrorPhotoCropOf`), so the photo is the glass. A selfie is saved as the glass shows it, as
  WhatsApp's selfie camera does (Nadi, 2026-12-02: "selfies sollen so wie in WhatsApp sein, also so wie
  man es im Moment auf der selfie cam sieht ist das foto"): the mirror camera's raw render is the
  right way round, the glass flips it, and the photo's rows are flipped the same at the read
  (`vr::MirrorPhotoMirrored`, `MirrorPhotoRowToRgb(..., mirrored)`; the first build saved it
  unflipped, as an iPhone does). The back lens's photo is as rendered, which is as shown.
  With `MirrorDepth=1` the selfie's photo is the left eye's picture. The file:
  `Documents\My Games\Oblivion\OBVR Photos\OBVR Photo 2026-12-02 14-03-11.png` (" (2)" for a second
  in the same second), or `OBVR Photos` beside Oblivion.exe without that folder. A tap whose glass is
  not seen for 90 frames is given up with a line. Only 32-bit colour back buffers (X8R8G8B8,
  A8R8G8B8 - the owner's) make photos; another format says so once a tap.
- **Words:** the settings row "Mirror on the hand menu" says how: "A mirror tab on your hand menu.
  Tap the glass or press A for a photo, swipe up or down to turn the camera".

### 20.3 Tests

| Test | What |
| --- | --- |
| `mirror_camera_test` (new, `vr/MirrorCameraLogic.h`) | the lens step; the tap, a wobbling tap, swipes up and down (once each, however long), sideways, diagonal, short moves, held over a second, turned back from behind the glass, off the edge, curled, the tab left mid-touch, pushed far through, a finger only in front; the back lens's camera (forward, up, right, determinant, place, frustum portrait and landscape, near, no glass) and the frame's camera per lens (the glass's back to the eyes: none); the blink's curve and colours; the crop with and without margin, a margin that makes no sense, no picture; the file name, a second in the same second, buffers too small; the pixel row's colour order, the row mirrored (even and odd widths), which lens's photo is mirrored; the photo's way (asked, a second tap dropped, copied, read after the lag, given up) |
| `menu_place_test` (`TestMirrorCamera`) | through the hand mode: a tap on the glass gives a photo and no game click; a swipe gives a turn, no scroll, no click, no photo on its release; a tap on the mirror's frame nothing; the same tap with the page's tab chosen is the game's tap, no photo. Red with the touch read on the wrong tab: 3 failing |
| `mirror_camera_test` (`TestButton`), `menu_place_test` | the A button: a photo on the press, one a press, the next after letting go, nothing on another tab, nothing from a button held as the mirror is chosen, the hold remembered across the touch's reset; through the hand mode the right and the left A, no drop said and no click sent on the mirror, the inventory's drop as before on the page. Red with the button's answer forced off: 4 failing |
| `obvr_doctor`, `self_check_assets` | the shutter's file in the lists (47 files) |
| `mirror_page_test` | the unflipped texture coordinates |
| `settings_list_test` | the pinned row with the new help line |

Written logic first, the tests next; `menu_place_test` was shown red against a broken wiring. The
whole suite on Linux (32-bit, clang, this container): 333 of 338 pass; the 5 that fail (`eye_geometry`,
`hand_hud`, `dismember`, `touch_handover`, `mirror_glass_map`) fail the same on the unchanged parent
commit here (float checks; not looked into). `function_sizes_test` green, no row raised. The
sanitizer builds were not run (no 32-bit AddressSanitizer runtime in the container). The DLL was not built in the session's container (no Windows SDK); the branch merged with main
(af15eba) was built and tested by the Windows workflow (run 46930267379, MSVC): the DLL builds, 354 of
354 tests pass - the five that fail in the Linux container pass there. One new warning, C4996 for
`fopen` in MirrorPhoto.cpp, taken out after that run (`fopen_s`). Scenario `tools/hand-scripts/tablet-mirror-camera.txt`
**written, not run** (no game here).

### 20.4 Not verified, and what settles each

- **That it runs:** it builds (20.3); the scenario and the headset (20.5) settle the rest.
- **Where the scenario's tip lands:** derived from the tab's place (the scenario's header); its log's
  "Mirror: a photo asked" settles it.
- **The back lens's look and cost:** its field of view (65 degrees [G]), the near plane, and a pass's
  draws and milliseconds - the cost line with the back lens up ("one for both N frames"), the eye
  dumps at `back-lens`.
- **The photo's stall:** the "photo taken" line's copy and read milliseconds, on Windows' own D3D9
  and under DXVK. If the read waits on Windows, the copy moves to a frame after the GPU's fence
  (an event query) - small.
- **The headset:** the swipe's 4 cm and the tap's second, the blink's feel, whether the laser should
  take photos too (it does not: the finger and the A buttons).
- **The snap's sound:** made and looked at as numbers only (two bursts at 5 and 75 ms, silent after
  110 ms, peak 0.8) - **never listened to**. Its tone and loudness are for the headset; the
  script's constants (the bands, the decays, the gap) are the knobs. winmm plays one sound at a
  time, so a snap cuts a slap still playing and the other way round.

### 20.5 For Nadi: what to test, and what accepts it (merged to main 2026-12-02)

Merged without a run in the game: built and unit-tested by the Windows workflow only (20.3). The steps below are the
acceptance; each names what counts as passed and what to send back when it does not.

**Before the headset**

1. Build and deploy **with the assets** (`tools/build-linux.sh --assets`, or the release's zip):
   the snap is a new file, `OBVR_Sounds\shutter.wav`, not part of the DLL. Without it photos work
   and stay silent, and the log says "the shutter's sound could not be played".
2. Optional, Linux: `python3 tools/hand-script-run.py tools/hand-scripts/tablet-mirror-camera.txt
   --headless --no-steamvr --parallel --plugin build-linux-clangcl/OBVR.dll`. Its finger places are
   derived, not measured (the scenario's header): if it fails at "Mirror: a photo asked", the tip
   missed the glass, and the eye dump at `mirror-shown` shows where the glass is.

**In the headset** (the hand menu open, the Mirror tab chosen)

| # | Do | Passed when | If not |
| --- | --- | --- | --- |
| 1 | Tap the glass with the index finger | the glass blinks dark, a snap sounds, a PNG is in `Documents\My Games\Oblivion\OBVR Photos` | the log's "Mirror:" lines of that moment |
| 2 | Open that selfie | it is what the glass showed: mirrored, like WhatsApp's selfie camera; no frame, no dust, no margin around it | the photo and what was wrong |
| 3 | Press A on the right controller, then A on the left | a photo each, one a press; nothing dropped from the inventory by the left A | which hand, and what happened instead |
| 4 | Swipe up or down on the glass, about 4 cm | the glass blinks and shows what is in front of the tablet, the right way round (text on a sign readable), the same in both eyes | whether nothing happened (the swipe's length) or the picture is wrong (flipped, upside down, cut) |
| 5 | Take a photo with the back camera | the photo is what the glass showed | the photo |
| 6 | Point the back camera around, walk with it | the picture follows steadily; people and the player's own hands stand where they are | a film or what jumps |
| 7 | Swipe again | back to the selfie, the mirror as before this change (depth, steady picture, the head in it) | what differs from before |
| 8 | Tap, scroll and page through the page's own tab | the inventory as before: taps click, the left A drops | what changed |
| 9 | Take five photos in a row, a second apart | no stutter that is felt; five files | the log's "photo taken ... the copy N ms, read N ms" lines - these are the stall's measure |

**Yours to judge, each a small change if you want it different**

- The snap's sound (never listened to here): tone, loudness, the gap between its two clicks -
  the constants in `tools/make-shutter-sound.py`.
- The back camera's width (65 degrees) and its near edge (14 cm).
- The swipe's length (4 cm) and the tap's patience (1 s).
- The blink (dark for 60 ms, back within 0.25 s).
- The photo's size (`[Tablet] MirrorPixels`, 1024 a side at most).
- Whether the laser's trigger should take photos too (it does not).
- Where the photos go.

**Numbers to send back for the spec** (AGENTS.md, "Measure, never guess"): the cost line with the
back camera up for a few seconds ("Mirror: N frames up - ... ms mean ... one for both N frames"),
and the "photo taken" lines of step 9.

### 20.6 The camera's buttons, the self-timer and a new snap (2026-12-03, branch camera-ui-1203)

Nadi's Windows headset run of 2026-12-03: "spiegel ja geht. mund bewegung auch. spiegel selfie und
camera pic gemacht" - six photos saved. Then: "der schnappschuss sound ist schlecht. besseren!",
"und am spiegel eine anzeige wie am android handy also den kreis mit ring aussenrum und einen drehen
button drüber die geste geht nat weiter", "füg noch einen 3s timer ein mit button" and "nicht unten
mitte, sondern rechts mitte. alle buttons".

**What it looks like** (`vr/MirrorCameraUi.h`, `vr/MirrorCameraIcons.h`). One column at the glass's
right edge, its middle at the glass's middle height, as on a phone held sideways:

- on top, the lens button: two curved arrows on a see-through dark round, 3 cm across;
- in the middle, the shutter: a white disc in a white ring, 4 cm across, 1.5 cm in from the glass's
  right edge;
- below, the self-timer: a stopwatch with a 3 in it on the same dark round, 3 cm across, yellow while
  the timer is on.

1 cm between the buttons' edges. The order is Nadi's (the lens above the shutter); the timer went
below so that all three stand in one column as asked (phones mostly keep the timer in a bar at the top
[G: from memory; Mobbin, the design reference, needs a paid plan and was not checked]). On the
harness's glass, 30.6 x 32.7 cm [M], the column takes the right 5.5 cm, clear of a face in the middle
[D: from the layout; in the harness's pose the head is above the glass, so no picture shows it]. A
glass too small for them shrinks them to fit (at most 60 % of its height and 30 % of its width); the
tablet's own glass is far bigger than that needs.

While the timer counts, a big 3, 2, 1 stands in the glass's middle (white with a dark edge, 0.4 of
the glass's smaller side) and the shutter's disc is red: a press now stops the count. The disc
shrinks while a finger holds it (0.66 of the ring instead of 0.76, grey) and dips once as a photo
goes (to 0.64, back within 0.2 s). A held lens or timer button turns grey. The photo itself never
shows the buttons: they are the tablet's pieces, not part of the picture.

**Drawn without flicker** (`render/TabletQuad.cpp`, `camera/hands/MirrorCameraOut.cpp`). One texture of
1024 x 512, eight 256-texel cells (ring, disc, arrows, stopwatch, 1, 2, 3, one spare), made on the CPU
at the main menu with the paper and the dust (`TabletQuad::Prepare`, only with the mirror on): 22 to
23 ms there [M, the harness's log], nothing in play. The buttons are the tablet's pieces 20 to 24, drawn over the glass and its dust,
before the HUD's texts and the touch mark (the texts moved to 25, the mark to 26). They come with the
mirror page in its first frame (`MirrorPagePieces`), unroll with it (their texture coordinates are cut
with their rectangle, `vr::RectOnTablet`), and stay through the shutter's blink and the lens's turn.
Only the count's piece comes and goes, with the count. If the texture could not be made no button is
drawn (one log line); the gestures and the A still work.

**A press** (`vr::StepMirrorTouch`, `vr::MirrorButtonAt`). Where a touch goes down the tip is tested
against the buttons, each 5 mm bigger than drawn. A touch that went down on a button does that
button's thing when it is let go over the same button, however long it was held, as a phone's button.
Slid off first: nothing. A swipe up or down past 4 cm still turns the lens, wherever it began. A
touch that begins on the glass beside the buttons is what it was: a tap is a photo.

**The self-timer** (`vr::StepMirrorCameraUi`, stepped in every menu frame by `KeepMirrorFromGame`).
Its button turns it on or off; it stays on for the session, through the menu's close
(`FreshTabletTouch`). On, any shutter press - the button, a tap on the glass, an A - starts the count:
3 at once, 2 after a second, 1 after two, each with a tick, then the photo and the snap at 3 s.
Another shutter press during the count stops it without a photo; so do the timer's button, leaving
the Mirror tab and closing the menu. Turning the lens during the count does not stop it: the photo is
the new lens's. A frame that takes no time (a pause) does not move the count. The log says "Mirror:
the self-timer on", "the self-timer counts 3" (2, 1), "the self-timer's count stopped - no photo",
"the shutter (lens, self-timer) button pressed", and "a touch on the glass at X Y cm (right, up) from
the face's middle - <button>" for the first 200 touches - where a finger lands, against the
"camera's buttons" line's places.

**The snap and the tick** (`tools/make-shutter-sound.py`, `assets/sounds/README.txt`). The first snap
was two bursts of filtered noise, and Nadi found it bad. The new one is a phone camera's mechanical
"ch-chk": two clicks 62 ms apart, each a struck small metal part (five damped resonances from 1.6 to
9.6 kHz rung by a 1.5 ms noise burst) over a short low knock, a faint whirr between them, two early
reflections and a low-pass at 11 kHz. 0.17 s long, silent after 0.12 s, peak 0.9; its loudest 50 ms
at 0.16 RMS against the slap's 0.32 (the old snap: 0.11) [M]. The tick (`timer-tick.wav`, new) is one
smaller, higher click: 0.06 s, 0.08 RMS. Both made by the script, nothing recorded, no licence. The
tick is in the self-check's and the doctors' lists (48 files). **Neither was listened to here**: the
headset judges them.

**A real snap, buttons more opaque (2026-12-03 evening).** Nadi after the headset: the selfie camera
works, but the snap "muss noch mehr nach schnappschuss klingen", and "die buttons mehr opaque". The
snap is now a recording: one shot of an Olympus E-1 digital SLR, CC0 (Internet Archive
CameraShutterSound; the cut and the levels in `assets/sounds/README.txt`), 0.205 s, its loudest 50 ms
at 0.16 RMS as the synthesised one was [M]; `tools/make-shutter-sound.py` makes only the tick now. The
buttons: the small buttons' dark round from 0.45 to 0.80 alpha, the white lines' shadow from 0.45 to
0.65, and a dark round of 0.55 inside the shutter's ring, under its disc (vr/MirrorCameraIcons.h;
mirror_camera_ui_test red before, green after). Not seen or heard in the headset yet.

**Softer, see-through buttons (2026-12-04).** Nadi after the next session: "die camera buttons noch
weicher und durchsichtiger machen" - the other way from the evening before. vr/MirrorCameraIcons.h:
the white lines and the shutter's disc at 0.8 alpha instead of solid; no shadow under the white, so
the picture shows through it undarkened; the lines' shadow 0.35 at the line's edge, fading out
quadratically over 0.025 of the cell instead of a flat band; the small buttons' dark round 0.30
(was 0.80), the shutter ring's 0.20 (was 0.55). The count's digits are unchanged (they must read on
a bright picture). mirror_camera_ui_test: the new checks fail on the header before (5 FAIL) and pass
after. Not seen in the headset; the numbers are a first guess at "softer" [G].

**Cost.** Per frame: the step and the layout (a few dozen float operations) and four more tablet
pieces in each eye, five while the count runs. Measured [M]: the scenario run twice side by side in
parallel slots, once with the buttons drawn (20261203-154703-slot2) and once with the same logic but
the buttons not drawn (-slot1). The tablet's whole draw into an eye with the mirror page up took
0.100 ms against 0.095 ms on the CPU, mean over 5166 and 5150 eye draws: +0.006 ms an eye, about
+0.012 ms a frame. The medians of the 17 marks' means: 0.099 against 0.088 ms. The worst draws (3.1
and 2.9 ms) are noise from the other agents' runs beside them, in both. The GPU's share was not
measured (small blended quads). The instrument stays: "Tablet: drawn into N eye(s) with the mirror page
up since the last mark - X ms mean, Y worst (CPU)" at every hand-script mark
(`TabletQuad::SayDrawCost`, two counter reads a draw). The icons' texture is made only with the mirror
on (`[Tablet] Mirror`), at the main menu, or at the first draw that wants it.

### 20.7 Tests and the harness (camera-ui-1203)

| Test | What |
| --- | --- |
| `mirror_camera_ui_test` (new) | the layout (sizes, the column at the right edge, its middle at the glass's, clear of the middle; a small glass shrinks it; no glass, no scale); the hit (each middle, the slack, past it, between two, the glass's middle); the touch on the buttons (a press, held 3 s, slid off, slid onto another, a swipe that began on the shutter, a tap that began beside them, pushed through, the tab left mid-press, the menu's close keeping the timer); the step with the timer off (the shutter, a tap, an A, the lens, spam, the dip's end) and on, frame by frame at 90 Hz (the count's start, its ticks at 1 and 2 s, the photo at frame 268-271, the digits 3-2-1-0, a press at 1.1 s stopping it, an A stopping it, the lens turned at 0.5 s with the photo still at 3 s, the tab left, the timer's button during the count, a press every 4 frames, frames of no time, a negative time, one long frame past 3 s); the look (the pieces at rest, held, the dip's curve, the timer on, the count's digit and the red disc, no layout); the lens turned in the middle of a photo's blink, frame by frame (`vr::MirrorBlinkStarts`: the glass dark again at once, whole a full blink after the turn, only brightening on the way; the shutter's dip runs on); the icons' texels (premultiplied, the same every time, the ring's middle clear and its line white, the disc solid, the round see-through, the arrows and the stopwatch where drawn, the digits with their edge, the spare cell empty, the cells inside the texture) |
| `menu_place_test` (`TestMirrorCameraButtons`, new; `TestMirrorCamera` now reads `camera.shot`) | through the hand mode: the finger on the shutter drawn pressed, the photo on the release with nothing clicked underneath; the lens turns the camera; the timer on; the shutter then counts 3, two more ticks, one photo 3 s later; the menu closed and opened keeps the timer |
| `obvr_doctor` (`ObvrDoctorTest.py`), `self_check` | the tick in the lists: 48 files |

**Red first.** Against three broken builds the new checks fail and name the flow: the button under the tip
never found (`menu_place_test`: 7 failing - nothing pressed, no photo, no turn, no timer, no count);
a shutter press that never stops the count and a press that slides off still counted
(`mirror_camera_ui_test`: 9 failing - the count not stopped by a press or an A, spam photos, a slide
off taken). Green with the real code. The whole suite on Linux, plain and under AddressSanitizer and
UBSan, with main merged in: 383 of 383 [M]. `function_sizes_test` green: no row raised; the camera's log state has an owner
(`ControlsOutState::mirrorCamera`) instead of file globals, which the test refused.

**Harness** (`tools/hand-scripts/tablet-mirror-camera.txt`, Linux, `--headless --no-steamvr
--parallel`, the new sounds put into the slot with the runner's new `--plugin-sound`). PASS
20261203-153912-slot2, its presses 1.5 cm low but still on the buttons: the taps' "middle" is the
glass's middle, which is 1.5 cm below the face's. With the presses moved onto the buttons' middles,
PASS 20261203-154703-slot2: every press landed where aimed ("a touch on the glass at 11.8 -1.5 cm ...
- shutter", "11.8 3.0 - lens", "11.9 -6.0 - self-timer"); "the shutter button pressed" with its
photo; "the lens button pressed" twice with both turns; "the self-timer on"; "counts 3", "2", "1"
and the photo; a second count "stopped - no photo"; "the self-timer off"; no reject line (no tick
missing, no texture failure, no photo dropped). The eye pictures show the column from the page's first
mark on, the disc small and grey under the finger, the back camera, the yellow stopwatch, the big 3, 2,
1 with the red disc, and the count gone after the photo and after the stop. A headless run cannot say
whether a sound came out, only that it was played (no "could not be played" line). On the build with
main merged and the follow-up commit (78391ce9, DLL 8a070b93): PASS 20261203-161716-slot2.

**Films** (a variant of the scenario in the session's scratch, not committed: two marks, `--record 5
--clothed`, the eye cut to the tablet; camera-film/20261203-161703-slot1, 352 pictures each, none
dropped). Checked frame by frame from the pixels: the Mirror tab's press shows the inventory page in
frames 1 and 2 and from frame 3 the glass and the three buttons together, the buttons in every one
of the 148 frames after - no frame of the glass without them. The count: the disc red from the
press's release for 209 frames (the game's own pace, about 3 s), white again in the photo's frame, the
glass dark in the next while the buttons stay, back over the blink.

### 20.8 Not verified, and for Nadi

Not verified here, and what settles each:

- **The sounds** were made and measured as numbers only - never listened to. The headset settles
  them; the script's constants (the resonances, the decays, the 62 ms gap, the levels) are the knobs.
- **The buttons' size and place in the hand**: 4 and 3 cm, the column 1.5 cm in from the right edge,
  5 mm of slack - for a finger in the headset, with the tablet held as the player holds it. The log's
  "a touch on the glass at ... - <button>" lines of a headset run say where the finger lands against
  them.
- **Clear of the face**: in the harness's pose the head is above the glass (the eye pictures show the
  body), so that the column stays clear of a face is derived from the layout (the right 5.5 cm of a
  30.6 cm glass), not seen.
- **Windows' own D3D9**: the pieces draw as the dust does (a managed A8R8G8B8 texture, modulated by
  the vertices' colour); seen only under DXVK in the harness.
- **SteamVR**: the runs had no SteamVR (`--no-steamvr`); the tablet's pieces are OBVR's own draw into
  the eyes, which the stand-in runtime exercises the same.

**For Nadi (the headset).** Deploy with the assets (`tools/build-linux.sh --assets`): the snap is
remade and `OBVR_Sounds\timer-tick.wav` is new. Without the tick the timer counts in silence and the
log says "its tick could not be played".

| # | Do | Passed when | If not |
| --- | --- | --- | --- |
| 1 | Open the Mirror tab | three round buttons stand at the glass's right edge from the first moment: arrows on top, the white shutter in the middle, the stopwatch below; nothing flickers in or out | a film or what you saw |
| 2 | Press the shutter with the finger | the disc shrinks while you touch it; on letting go the glass blinks, the new snap sounds, a photo is saved | the log's "a touch on the glass at" line |
| 3 | Touch the shutter, slide off it, let go | nothing | |
| 4 | Press the arrows | the camera turns to the back lens; again: the selfie | |
| 5 | Press the stopwatch | it turns yellow | |
| 6 | Press the shutter | a big 3, 2, 1 in the glass's middle, a tick each second, the disc red; then the snap and a photo | |
| 7 | Start the count again and press the shutter at 2 | the count stops, no photo | |
| 8 | The old ways | a tap on the glass, a swipe up or down, the A buttons all work as before (with the timer on, they start the count too) | which |
| 9 | The snap and the tick | they sound like a phone's camera and its timer | what is wrong: too loud, too sharp, too dull, the gap |

**Yours to judge** (each a small change): the timer below the shutter (phones mostly keep it in a
bar at the top); that turning the lens keeps the count running (the photo is the new lens's); that the A and a
tap on the glass also start the count while the timer is on; the buttons' size; the count's size; the
red disc during the count; the settings row's help line, unchanged ("Tap the glass or press A for a
photo, swipe up or down to turn the camera") - the buttons explain themselves, as a phone's do.
