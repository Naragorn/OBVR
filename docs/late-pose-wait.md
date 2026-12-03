# The late pose wait (`[Render] LatePoseWait`)

Asked (Nadi, 2026-11-20): "go obvr weg" - move OBVR's wait for the headset's
poses from the camera update to just before the render, so the engine's work
in a frame lands in the time the wait spends anyway.

## Why

Each frame OBVR waits once for the compositor (`WaitGetPoses`): it blocks
until the headset wants the next frame and hands back the poses to draw it
with. Until now the wait sat in the camera hook (0x0066BE6E), early in the
engine's update step. OBNG measured the order (2026-11-20, stand-in 75 Hz):
the IO pump, then OBVR's wait, then the grid's move (0x00444FB0), then the
render and the present. In a normal frame the wait takes about 8.9 ms of the
13.3, so work before it is free and work after it pushes the present out.

- A cell crossing's grid move (4.5 to 7.5 ms, up to 15.8) runs after the
  wait: the frame is late and the next misses its beat - one lost period at
  36 of 40 crossings. Derived by OBNG: with the wait after the move, 26 of
  the 40 would lose none.
- Opening a menu: 2.5 to 4.7 ms of the engine's work after the wait, and a
  2D pass of up to 5.6 ms (docs/inventory-tablet-spec.md 13).

## How

With `LatePoseWait=1`:

1. **The camera hook** (`HeadsetRenderer::BeginFrameEarly`) opens the frame
   without waiting. It predicts every device's pose to the moment the frame
   will be lit (`GetDeviceToAbsoluteTrackingPose` in the seated universe the
   compositor uses) and keeps them as the frame's render poses. The head
   tracker, the hands (`vr/HandPoseSource.h`) and everything in the update
   read them as they read `WaitGetPoses`' before.
2. **How far ahead** (`vr/PosePrediction.h`, pose_prediction_test): to where
   `WaitGetPoses` would have predicted. The frame's wait will end on the
   first beat after the last wait's end that is not past. From there it is a
   running start to the vsync (the compositor's `newPosesReadyMs`, kept by
   the submit pacing), a period to the vsync the frame is shown at, and the
   display's vsync-to-photons (`Prop_SecondsFromVsyncToPhotons_Float`, 2001).
   About 25 ms at 90 Hz, as Valve says of `WaitGetPoses`' own.
3. **The wait** (`HeadsetRenderer::WaitLate`) comes at the render's entry -
   `ScenePassWanted`, after the update and the hands' work before the first
   pass - or at Present for a frame with no world render. The pacing after it
   (submit past the vsync, the half-rate watch, the compositor's timing) is
   unchanged. Its own poses are not used for drawing; they are compared with
   the predicted ones for the log ("Poses: the late wait's head was ... mm
   and ... degrees from the one predicted before it").
4. **The submit** carries the pose the frame was drawn with
   (`Submit_TextureWithPose`, `OpenVRBackend::SubmitEye`). Valve: the
   compositor reprojects against `WaitGetPoses`' poses unless told otherwise
   (openvr issue 518); told, it corrects from the predicted one.

Falls back to the wait at the camera hook when it cannot predict: no wait yet
(the first frame), no display rate, no valid head pose.

What stays as it was: the menu stand-in (`PrepareMenuFrameIfNeeded`) already
waits at the render's entry on menu frames; the present path's own wait for
a menu delivered flat; the alternate-eyes and held pictures, which submit
with their own poses.

## Measured (2026-11-20, harness without SteamVR, --exclusive)

**Cell crossings** (OBNG's rides, obng-profile-ride-anvil, stand-in 75 Hz,
10 crossings a ride, OBNG's tools/re/crossing-slack.py):

| Ride | Crossings without a lost period | Frames over 20 ms at crossings | Frames over 14.5 ms (all / away from crossings) | p99 |
|---|---|---|---|---|
| both off, 20261120-145414 | 1 of 10 | 13 | 125 / 72 | 14.8 ms |
| OBNG's GridMoveDefer, -144725 / -145739 | 6, 5 | 10, 6 | 119 / 70, 121 / 68 | 14.8 ms |
| LatePoseWait, 20261120-145049 / -150104 | 6, 7 | 8, 5 | 47 / 17, 42 / 20 | 14.1 ms |

**Recounted 2026-11-25** (OBNG's tools/re/ride-frame-split.py; OBNG
knowledge/background-loading.md, "2026-11-25: the cell crossing as played",
the bullet "Corrected"). The column over 14.5 ms counts the gaps between two
presents, and a present that comes late within its period loses no period.
Counted at the pose wait's end (a period is lost when two wait ends lie more
than 1.5 periods apart), the whole rides lost 28 periods with both off, 26 and
23 with GridMoveDefer, 28 and 22 with LatePoseWait - about the same. The
crossings hold: without a lost period 0 of 10 with both off, 6 of 10 in each
of the four other rides.

Both clear the crossings about equally. The late wait took two thirds of the
long gaps between presents away, but not the periods lost over the whole
ride (the recount above). GridMoveDefer stays off (OBNG's fallback). The crossings
that still lose a period have 9.8-14.7 ms of update before the wait - more
than the 8.7 ms of slack; the grid's move itself is OBNG's next lever.
OBNG's split of a ride with the late wait on (obng-profile-ride-anvil-late,
15:31, the update step's callees timed; 18 steps that missed a period in
119 s): the grid's move 7.0-11.0 ms in 4 (moves of 4-6.5 ms now fit), the IO
pump 0x00433590 8.3-15.4 ms in 6 (task ends that are not cell unloads),
0x004402F0 8.1-25.0 ms in 3, the sound update 0x006AE860 once, the actors'
ProcessManager in 2, the render alone in 1-2 - all the engine's, none of
OBVR's. With the late wait the crossings are no longer the main group.

**At 72 and 90 Hz** (OBNG's rides of 2026-11-25 with the late wait on,
obng-profile-ride-anvil-late/20261125-143623 and -144020 at 72 Hz, -150703
and -151457 at 90 Hz; the same section of OBNG's knowledge): 72 Hz lost 5 and
9 of about 8 270 periods, none at a crossing; 90 Hz lost 8 and 13 of about
9 330, 2 and 4 of them at the crossings - at the diagonal one, where nine
cells come in (9.7-9.9 ms of update, then their first render).

**The menus' opening** (tablet-open-hitch-late.txt against
tablet-open-hitch.txt, the same DLL, 20261120-150502 and -150732): no
change. The long frame on opening is 17-28 ms either way; its cost is the 2D
pass that draws the newly opened menu (5-6 ms of hud_between), which comes
after the wait in both orders - the render's own work, which no place of the
wait can take in.

## 2026-12-03: predicted to the frame's first view (the arms in heavy scenes)

Nadi, Windows headset run of 2026-12-03 (the Pimax Dream Air at 90 Hz): the
arms flicker, and only in heavy scenes. His capture of Anvil's harbour
(OBVR-performance-2026-12-03_14-37-55-2, 904 world frames with the late wait;
OBNG's artifacts/windows/2026-12-03-harbour) and his OBVR.log.

**Cause.** The prediction aimed at the wrong moment, and the compositor
corrects only the head.
- [R] `SecondsToPhotons` took its running start from the submit pacing
  (`m_lastToVsyncMs`), which drops a running start longer than 55 % of the
  period (render/SubmitPacing.h: a hold does not pay there). The Dream Air
  hands the poses out 10.98 ms before the vsync - a whole period: the log
  says "this one's vsync is -1.00 ms away (not a running start ...)" - so the
  prediction counted none.
- [R] It knew nothing of SteamVR's half rate. The capture's half-rate frames
  all carry reprojection flags 0x11C: the throttle 1 (`VRCompositor_ThrottleMask`,
  the waits end every second beat) and one frame predicted further
  (`VRCompositor_PredictionMask`); their compositor rows say
  `vsyncs_to_first_view` 2 and `num_presents` 2.
- [R] It took the frame's beat as "the first not already past", but a wait
  called after its beat and before that beat's vsync ends at once on that
  beat (46 of the capture's 55 such calls).
- [D, from the capture] When a frame is lit: its vsync (the row's system time),
  then `vsyncs_to_first_view` periods (1 at full rate, 2 at half rate), then
  the 7 ms vsync-to-photons; at half rate again a period later. SteamVR's own
  WaitGetPoses predicts to the first view: the hands' lead in the log before
  the late wait was on (25.7 to 27.5 ms ahead of the moment of asking, a
  little after the wait) matches 29.1 ms from the wait's end.
- [D on M: tools/perf-pose-prediction.py, the code's formula played on the
  capture's measured moments; the compositor's rows matched to OBVR's waits by
  the wait's return, the two clocks 432.494753 s apart, residual p5/p50/p95
  -0.06/0.00/2.06 ms] The frames were lit after the moment their poses were
  predicted for by 11.0 ms at full rate (median; p90 22.0) and by 22.1 ms at
  half rate at the first view, 33.2 ms at the second (p90 33.2 and 44.3). 98 %
  of the frames were off by more than half a period; from frame to frame the
  error jumped by a period in 3.9 % of the full-rate and 10.0 % of the
  half-rate frames, as the camera hook fell before or after the next beat (it
  fell 8.8 to 14.0 ms after the last wait, p10 to p90, around the 11.1 ms
  period).
- [D on M] And a smaller one: the next prediction started from the wait's
  return, which for a wait called after its beat is later than the beat by
  however late it was called - 74 of the 904 frames 0.2 to 5.5 ms off from
  that alone (p90 1.9 ms).
- [D] The frame is submitted with the pose it was drawn with, so the
  compositor turns the world to where the head is when it is lit. The hands
  are drawn where the controllers were at the predicted moment, and nothing
  moves them: at half rate they stood 22 to 44 ms of hand motion behind the
  controllers - 28 to 55 mm at 1.26 m/s - and every jump moved them a period's
  way against the world. In a light scene (full rate, no jumps) the 11 ms
  showed as no more than a lag.

**Fix** (vr/PosePrediction.h, render/HeadsetFramePoses.cpp). The prediction
reads the last finished frame's timing as SteamVR reports it: the running
start whatever its length up to a period, the throttle (the beats a wait ends
on) and the frames predicted further (the first view). The beat is the first
whose vsync is still ahead, counted from the beat the last wait ended on: its
return when it blocked, else the grid of beats the last blocking wait laid
(`BeatOfWaitEnd`). It predicts to `wait end + running start + (1 + frames
predicted further) periods + vsync-to-photons` - 29.1 ms past the wait's end
on the Dream Air at full rate, 40.2 at half rate. The frame timing is read for
it also with `SubmitPastVsync=0`. The submit pacing keeps its own cap. A line
when the pacing changes, at most 16 a session: "Poses: the late pose wait
predicts to ... ms after the frame's wait".

**Played on the capture** [D on M, the same tool, the new formula on the
capture's own moments]:

| 904 frames of the harbour | before: first view p50 / p90 | after | before: last view p50 / p90 | after | off by over half a period, before / after | frame-to-frame jumps, before / after |
|---|---|---|---|---|---|---|
| full rate, 520 | 11.0 / 22.0 ms | 0.0 / 0.1 ms | 11.0 / 22.1 ms | 0.0 / 11.1 ms | 96.5 % / 6.3 % | 3.9 % / 3.1 % |
| half rate, 384 | 22.1 / 33.2 ms | 0.0 / 0.1 ms | 33.2 / 44.3 ms | 11.1 / 11.2 ms | 100 % / 6.0 % | 10.0 % / 5.9 % |
| all | 11.0 / 33.2 ms | 0.0 / 0.1 ms | 22.1 / 44.3 ms | 11.1 / 11.2 ms | 98.0 % / 6.2 % | 7.3 % / 4.7 % |

The second view at half rate stays 11.1 ms behind - a period, as for any game
SteamVR shows twice. The frames still off are late frames (their wait or
their submit missed) and the turns into and out of the half rate (the frame
timing the prediction reads is a frame behind there) - SteamVR's own
prediction misses those too. From the grid of beats alone: 5 frames 0.2 to
5.5 ms off instead of 74.

**Harness** [M] (tools/hand-scripts/arms-judder-half-rate.txt, Linux, headless,
the stand-in Dream Air at 90 Hz moving and pacing as SteamVR does: the right
hand sweeping 20 cm either side at 1 Hz, up to 1.26 m/s; the head and both
hands the runtime's; read with tools/hand-display-lag.py between the marks
`sweep` and `sweep_end`). The offset of the drawn right hand from where the
controller is when each view is lit:

| | lit after the drawn-for moment: first / last view | offset at the first view, p50 / p90 / max | at every view, p50 / p90 / max | frame-to-frame jumps |
|---|---|---|---|---|
| full rate, before (main's prediction, OBVR.dll 82708a2c, 20261203-173349-slot1) | 11.1 / 11.1 ms | 10.0 / 13.8 / 14.0 mm | the same (one view) | 0 of 719 |
| full rate, after (2a2f0cd7, 20261203-173354-slot4) | 0.0 / 0.0 ms | 0.0 / 0.0 / 1.1 mm | the same | 0 of 719 |
| half rate, before (20261203-173235-slot1) | 33.3 / 44.4 ms | 29.5 / 41.2 / 41.8 mm | 33.4 / 53.3 / 55.7 mm | 0 of 359 |
| half rate, after (20261203-173210-slot2) | 0.0 / 11.1 ms | 0.0 / 0.0 / 0.6 mm | 0.3 / 13.3 / 14.0 mm | 0 of 359 |

The "before" DLL is this branch with main's prediction put back (the submit
pacing's running start, no half rate, the wait's return as the beat). The
commit's own DLL (764eae03, the grid's floor an int's conversion) again:
full rate 20261203-173812-slot3 0.0 / 0.0 / 1.2 mm, half rate
20261203-173807-slot2 0.0 / 0.0 / 0.8 mm at the first view and up to 14.0 at
the second, no jumps. In all six runs the drawn hand bone sat where the frame's controller pose put it
([Debug] HandLagTrace: 0.000 units apart over 240 frames): the offset is the
prediction's alone. The stand-in's scene is light and its hook falls at the
same place every frame, so the frame-to-frame flips of the headset capture do
not happen there (0 jumps before and after); pose_prediction_test runs those
with the hook jittering across the beat. The game window and OBVR's eye
pictures cannot show any of this: a frame is drawn consistent with the moment
it was predicted for, and the offset appears only when the compositor turns
the picture to the head of the moment it is lit - in the headset.

Cost [M]: the prediction with the beat grid 9 to 14 ns a frame instead of 3.3
(the pure functions, ten million frames, clang -O2 32-bit SSE2 as the DLL,
under a load average of 7 from other runs); `std::floor` there cost 68 ns on
x87 and was replaced by an int's conversion. No new OpenVR call with
SubmitPastVsync=1 (the default) - the frame timing is the one the submit
pacing already reads; with SubmitPastVsync=0 one GetFrameTiming a frame (not
measured).

What only the headset shows: whether the arms are calm at half rate now. The
second view of every frame is still a period behind - that is the half rate
itself, and motion smoothing's to fill. The next Windows log tells whether
the prediction lands: "Poses: the late pose wait predicts to 29.1 ms after the
frame's wait" (40.2 at half rate); and "the late wait's head was ... from the
one predicted before it", which compares OBVR's head with SteamVR's own for
the same frame, read 0.0 to 2.2 mm and 0.00 to 0.81 degrees in its sampled
lines on 2026-12-03 with the two aimed 11 ms or more apart - aimed at the same
moment now, it should read less [G].

## Not known yet

- The prediction on a real headset: the stand-in does not move the head
  between the two calls and does not say its vsync-to-photons (taken as 0
  there). On SteamVR the log says how far the late wait's head was from the
  predicted one, in mm and degrees. (2026-12-03: the stand-in can now - see
  the section above and docs/hand-script-harness.md.)
- How the reprojection from the submitted pose looks - the headset's.

## Files

`vr/PosePrediction.h` (pure), `vr/OpenVRFramePoses.cpp` (WaitGetPoses moved
here, PredictFramePoses, the log), `render/HeadsetFramePoses.cpp` (the wait
split out of BeginFrame, BeginFrameEarly, WaitLate), `camera/CameraHook.cpp`
(the three calls), `[Render] LatePoseWait` in OBVR.ini (default 0 until beta 10; 1 since 2026-11-29, in the code and the shipped INI - Nadi played with 1 through the Windows runs of 2026-11-28 he called flawless at 90 Hz, and asked for the beta to ship as he has it).
Since 2026-12-03: `vr/PosePrediction.h` also reads the frame timing
(`PacingFromFrameTiming`) and the beat a wait ended on (`BeatOfWaitEnd`),
`render/HeadsetFramePoses.cpp` keeps both (`KeepPredictionPacing`, the
"predicts to" line in `NotePredictionPacing`); tests pose_prediction_test and
mock_motion_test; `tools/perf-pose-prediction.py` plays a headset capture,
`tools/hand-display-lag.py` reads the stand-in's trace,
`tools/hand-scripts/arms-judder-half-rate.txt` is the harness scenario.
