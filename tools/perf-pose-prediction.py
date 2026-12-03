#!/usr/bin/env python3
"""When the late pose wait's poses were predicted to be lit, against when the
frame was lit - per world frame of an OBVR profiler capture made in the
headset with [Render] LatePoseWait=1 (docs/late-pose-wait.md, "2026-12-03").

A late-wait frame is one whose poses_wait span lies outside its begin_frame
span: the camera hook predicted the poses (begin_frame, its start is the
prediction's "now") and the wait came at the render's entry. Its compositor
row (compositor.csv) is found by the moment the wait returned; the two clocks
are put together by the median of the matched returns. The frame is first
seen vsyncs_to_first_view periods after its vsync (the row's system time) and
num_presents times in all; each view is lit the display's vsync-to-photons
later.

Both predictions are played on the capture's own moments: the code before
2026-12-03 (the submit pacing's running start, which drops one longer than
55 % of the period, and no half rate) and vr/PosePrediction.h (the frame
timing's running start, throttle and frames predicted further), each with the
finished frame the code had read - GetFrameTiming one back after the last
wait - and the new one from the beat the last wait ended on (its return when
it blocked, else the grid of beats). A millisecond off is a millimetre off for
a hand moving at 1 m/s.

    python3 tools/perf-pose-prediction.py <capture folder> [--hz 90] [--photons-ms 7] [--frames]
"""
import bisect
import csv
import math
import statistics
import sys
from pathlib import Path

MATCH_MS = 4.0


def read_capture(folder):
    folder = Path(folder)
    with open(folder / "manifest.json", encoding="utf-8") as f:
        frequency = float(__import__("json").load(f)["qpc_frequency"])
    spans = {"begin_frame": {}, "poses_wait": {}}
    with open(folder / "cpu_events.csv", newline="") as f:
        for r in csv.DictReader(f):
            kind = r["event_type"]
            if kind in spans:
                spans[kind][int(r["vr_frame_id"])] = (int(r["start_tick"]) * 1000.0 / frequency,
                                                     int(r["end_tick"]) * 1000.0 / frequency)
    rows = []
    with open(folder / "compositor.csv", newline="") as f:
        for r in csv.DictReader(f):
            vsync = float(r["system_time_s"]) * 1000.0
            rows.append({"vsync": vsync, "ready": vsync + float(r["new_poses_ready_ms"]), "read_in": int(r["vr_frame_id"]),
                         "ready_ms": float(r["new_poses_ready_ms"]), "presents": int(r["num_presents"]),
                         "first": int(r["vsyncs_to_first_view"]), "flags": int(r["reprojection_flags"])})
    rows.sort(key=lambda x: x["ready"])
    return spans["begin_frame"], spans["poses_wait"], rows


def nearest(sorted_values, x):
    i = bisect.bisect_left(sorted_values, x)
    best = None
    for j in (i - 1, i):
        if 0 <= j < len(sorted_values) and (best is None or abs(sorted_values[j] - x) < abs(sorted_values[best] - x)):
            best = j
    return best


def clock_offset(waits, rows):
    """OBVR's clock minus SteamVR's, from the waits' returns and the rows' poses."""
    ends = sorted(w[1] for w in waits.values())
    # A first guess: a row read one frame back after a wait is, mostly, the
    # frame two waits before the one that read it.
    offset = statistics.median(waits[r["read_in"] - 2][1] - r["ready"] for r in rows if r["read_in"] - 2 in waits)
    for _ in range(3):
        diffs = []
        for r in rows:
            j = nearest(ends, r["ready"] + offset)
            if j is not None and abs(ends[j] - (r["ready"] + offset)) < MATCH_MS:
                diffs.append(ends[j] - r["ready"])
        if diffs:
            offset = statistics.median(diffs)
    return offset


def old_prediction(now, last, period, ready_ms, photons):
    """The code before 2026-12-03: the submit pacing's running start, no half rate."""
    cap = min(period * 0.55, 7.5)
    running_start = -ready_ms if 0.0 < -ready_ms <= cap else 0.0
    wait_end = last + period
    for _ in range(8):
        if wait_end >= now:
            break
        wait_end += period
    wait_end = max(wait_end, now)
    return wait_end + running_start + period + photons


def new_prediction(now, last, period, ready_ms, flags, photons):
    """vr/PosePrediction.h."""
    running_start = -ready_ms if 0.0 < -ready_ms <= period * 1.05 else 0.0
    throttled = min((flags & 0xF00) >> 8, 4)
    further = min((flags & 0xF0) >> 4, 4)
    step = period * (1 + throttled)
    wait_end = last + step
    for _ in range(8):
        if wait_end + running_start > now:
            break
        wait_end += step
    if wait_end + running_start <= now:
        wait_end = now
    return wait_end + running_start + period * (1 + further) + photons


def beats_seen(waits, period):
    """vr/PosePrediction.h BeatOfWaitEnd: the beat each wait ended on as the
    code takes it - its return when it blocked (0.5 ms or more), else the grid
    the last blocking wait laid, one every period (before the first, the
    return)."""
    anchor = 0.0
    seen = {}
    for k in sorted(waits):
        called, returned = waits[k]
        if returned - called >= 0.5:
            anchor = returned
            seen[k] = returned
        elif anchor <= 0.0 or returned < anchor:
            seen[k] = returned
        else:
            seen[k] = anchor + math.floor((returned - anchor) / period + 0.05) * period
    return seen


def frames(folder, hz, photons):
    begins, waits, rows = read_capture(folder)
    period = 1000.0 / hz
    offset = clock_offset(waits, rows)
    readys = [r["ready"] + offset for r in rows]
    seen = beats_seen(waits, period)
    out = []
    for k in sorted(waits):
        begin, wait, last = begins.get(k), waits[k], waits.get(k - 1)
        if begin is None or last is None or begin[0] <= wait[0] <= begin[1]:
            continue  # not a late-wait frame
        j = nearest(readys, wait[1])
        if j is None or abs(readys[j] - wait[1]) > MATCH_MS or rows[j]["presents"] == 0:
            continue
        row = rows[j]
        finished = rows[j - 2] if j >= 2 else row  # GetFrameTiming(1) after the last wait
        first = row["vsync"] + offset + row["first"] * period + photons
        views = [first + i * period for i in range(row["presents"])]
        out.append({
            "frame": k, "hook_after_wait": begin[0] - last[1], "views": views,
            "throttled": (row["flags"] & 0xF00) >> 8,
            "old": old_prediction(begin[0], last[1], period, finished["ready_ms"], photons),
            "new": new_prediction(begin[0], seen[k - 1], period, finished["ready_ms"], finished["flags"], photons),
        })
    return out, offset


def percentile(xs, q):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, int(q * len(xs)))] if xs else float("nan")


def report(rows, period):
    lines = []
    for name, group in (("full rate", [r for r in rows if r["throttled"] == 0]),
                        ("half rate", [r for r in rows if r["throttled"] > 0]), ("all", rows)):
        if not group:
            continue
        lines.append(f"{name}: {len(group)} frames")
        for key, label in (("old", "before 2026-12-03"), ("new", "vr/PosePrediction.h")):
            first = [r["views"][0] - r[key] for r in group]
            last = [r["views"][-1] - r[key] for r in group]
            jumps = [abs((b["views"][0] - b[key]) - (a["views"][0] - a[key]))
                     for a, b in zip(group, group[1:]) if b["frame"] == a["frame"] + 1]
            off = sum(1 for x in first if abs(x) > period / 2)
            big = sum(1 for x in jumps if x > period / 2)
            lines.append("  %-20s lit after the predicted moment, ms: first view p50 %.1f p90 %.1f, last view p50 %.1f "
                         "p90 %.1f; off by over half a period %d of %d (%.1f %%); frame-to-frame jumps %d of %d (%.1f %%)" % (
                             label, percentile(first, 0.5), percentile(first, 0.9), percentile(last, 0.5),
                             percentile(last, 0.9), off, len(first), 100.0 * off / len(first), big, len(jumps),
                             100.0 * big / max(1, len(jumps))))
    return lines


def main(argv):
    if not argv or argv[0].startswith("-"):
        print(__doc__)
        return 2
    hz, photons, every = 90.0, 7.0, False
    i = 1
    while i < len(argv):
        if argv[i] == "--hz":
            hz = float(argv[i + 1])
            i += 1
        elif argv[i] == "--photons-ms":
            photons = float(argv[i + 1])
            i += 1
        elif argv[i] == "--frames":
            every = True
        i += 1
    rows, offset = frames(argv[0], hz, photons)
    print(f"{argv[0]}: {len(rows)} late-wait world frames, the clocks {offset:.3f} ms apart")
    for line in report(rows, 1000.0 / hz):
        print(line)
    if every:
        for r in rows:
            print("  frame %d hook %.1f ms after the wait, views %s, old %.1f new %.1f" % (
                r["frame"], r["hook_after_wait"], " ".join("%.1f" % v for v in r["views"]), r["old"], r["new"]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
