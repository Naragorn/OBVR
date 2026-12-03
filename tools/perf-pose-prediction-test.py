#!/usr/bin/env python3
"""Checks for tools/perf-pose-prediction.py on a capture made up here: the
Dream Air at 90 Hz, frames with the late pose wait at full rate and then at
SteamVR's half rate, SteamVR's clock 500 s behind OBVR's. The prediction from
before 2026-12-03 is a period short at full rate and two at half rate; the
one of vr/PosePrediction.h lands on the first view.
Run with: python3 tools/perf-pose-prediction-test.py"""
import importlib.util
import json
import tempfile
from pathlib import Path

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("perf_pose_prediction", here / "perf-pose-prediction.py")
ppp = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ppp)

failures = 0


def check(condition, what):
    global failures
    print("  %-5s %s" % ("ok" if condition else "FAIL", what))
    if not condition:
        failures += 1


P = 1000.0 / 90.0
RUNNING_START = 10.98
FREQ = 10_000_000  # ticks a second
STEAMVR_BEHIND_S = 500.0


def ticks(ms):
    return int(round(ms * FREQ / 1000.0))


def make_capture(folder, full_frames=40, half_frames=40, menu_frame=False):
    """Frame k waits at its beat; its camera hook 8.6 ms after the last wait's
    end; its wait called 1 ms after the hook. Half rate: beats two periods
    apart, flags 0x11C, presents 2, first view 2."""
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "manifest.json").write_text(json.dumps({"qpc_frequency": FREQ}))
    events = ["event_id,event_type,present_id,scene_id,vr_frame_id,pass_index,eye,mode,start_tick,end_tick,status"]
    rows = ["present_id,vr_frame_id,frame_index,num_presents,mis_presented,dropped_frames,reprojection_flags,"
            "system_time_s,pre_submit_gpu_ms,post_submit_gpu_ms,total_render_gpu_ms,compositor_render_gpu_ms,"
            "compositor_idle_cpu_ms,client_frame_interval_ms,wait_get_poses_called_ms,new_poses_ready_ms,"
            "new_frame_ready_ms,compositor_update_start_ms,compositor_render_start_ms,vsyncs_ready_for_use,"
            "vsyncs_to_first_view"]
    beat = 1_000_000.0  # ms on OBVR's clock
    event_id = 0
    for k in range(1, full_frames + half_frames + 1):
        half = k > full_frames
        hook = beat + 8.6
        step = 2 * P if half else P
        beat_next = beat + step
        call = hook + 1.0
        if menu_frame and k == 5:
            # A menu frame: the wait inside begin_frame, not a late-wait frame.
            begin = (call - 0.05, beat_next + 0.05)
        else:
            begin = (hook, hook + 0.02)
        for kind, span in (("begin_frame", begin), ("poses_wait", (call, beat_next))):
            event_id += 1
            events.append(f"{event_id},{kind},{k},0,{k},0,2,unknown,{ticks(span[0])},{ticks(span[1])},0")
        vsync_steamvr = (beat_next + RUNNING_START) / 1000.0 - STEAMVR_BEHIND_S
        flags, presents, first = (0x11C, 2, 2) if half else (0x0C, 1, 1)
        rows.append(f"{k},{k + 2},{20000 + k},{presents},0,0,{flags},{vsync_steamvr:.6f},5,1,9,0.7,0,{step:.3f},"
                    f"{call - beat_next - RUNNING_START:.3f},{-RUNNING_START},-4,0.1,0.1,1,{first}")
        beat = beat_next
    (folder / "cpu_events.csv").write_text("\n".join(events) + "\n")
    (folder / "compositor.csv").write_text("\n".join(rows) + "\n")


with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp) / "capture"
    make_capture(folder, menu_frame=True)
    rows, offset = ppp.frames(folder, 90.0, 7.0)
    print("reading a capture")
    check(abs(offset - STEAMVR_BEHIND_S * 1000.0) < 0.01, "the clocks put together: %.3f ms apart" % offset)
    check(all(r["frame"] != 5 for r in rows), "a frame with its wait inside begin_frame is not a late-wait frame")
    check(len(rows) == 78, "the late-wait frames matched (%d: 80 less the first and the menu frame)" % len(rows))
    full = [r for r in rows if r["throttled"] == 0 and r["frame"] > 3]
    half = [r for r in rows if r["throttled"] == 1 and r["frame"] > 43]
    print("the two predictions")
    old_full = [r["views"][0] - r["old"] for r in full]
    new_full = [r["views"][0] - r["new"] for r in full]
    check(all(abs(x - RUNNING_START) < 0.01 for x in old_full),
          "before: lit a running start (10.98 ms) after the predicted moment at full rate")
    check(all(abs(x) < 0.01 for x in new_full), "vr/PosePrediction.h: on the first view at full rate")
    old_half = [r["views"][0] - r["old"] for r in half]
    new_half = [r["views"][0] - r["new"] for r in half]
    check(all(abs(x - (RUNNING_START + 2 * P)) < 0.01 for x in old_half),
          "before: 33.2 ms short at half rate (the hook before the next beat: the wrong beat too)")
    check(all(abs(x) < 0.01 for x in new_half), "vr/PosePrediction.h: on the first view at half rate")
    check(all(len(r["views"]) == 2 and abs(r["views"][1] - r["views"][0] - P) < 0.01 for r in half),
          "half rate: two views a period apart")
    lines = ppp.report(rows, P)
    check(any(line.startswith("half rate:") for line in lines) and any("vr/PosePrediction.h" in line for line in lines),
          "the report names both rates and both predictions")

print("%d failure(s)" % failures)
raise SystemExit(1 if failures else 0)
