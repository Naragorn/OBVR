#!/usr/bin/env python3
"""How far the drawn hands were from the controllers when each frame was lit,
from the stand-in runtime's trace (tools/mock-openvr/MockMotion.h, the
runner's --env OBVR_MOCK_TRACE=<file> with OBVR_MOCK_MOTION=sweep).

Each frame of the trace says when its wait ended, its vsync, its last submit
and the moment the head pose it was submitted with belongs to - OBVR reads
the head and both controllers in one call, so that is the moment its hands
were drawn for too. The stand-in shows a frame first (1 + throttle) periods
after its vsync, a vsync later for every one its submit missed (a frame has
to be in before the vsync ahead of its view), and again at every vsync until
the next frame's first view; each view is lit the headset's photons later.
At each view the right controller is somewhere on its sweep; the frame drew
it where the sweep was at drawn_for. The offset between the two, along the
sweep, in millimetres - what the eyes see of the hand against the world once
the compositor has put the head right.

    python3 tools/hand-display-lag.py <trace> [more traces]
        [--log OBVR.log --from-mark A [--to-mark B]] [--frames]

--log with --from-mark (and --to-mark) keeps the frames between two of the
hand script's marks (their ticks in OBVR.log); --frames prints every frame.
"""
import math
import re
import sys

HEADER = re.compile(r"period_ms ([\d.]+) running_start_ms ([\d.]+) photons_ms ([\d.]+) throttle (\d+) motion (\S+) "
                    r"sweep_m ([\d.]+) sweep_hz ([\d.]+)(?: origin_tick (\d+) frequency (\d+))?(?: drift_mps ([\d.]+))?")
FRAME = re.compile(r"frame (\d+) beat (\d+) call ([-\d.]+) end ([-\d.]+) vsync ([-\d.]+) submit ([-\d.]+) "
                   r"drawn_for ([-\d.]+) pose (\d)")
MARK = re.compile(r"HandScript: mark (\S+) \(.*tick (\d+)\)")
HALF_PERIOD_JUMP = 0.5  # a frame-to-frame change of more than half a period is a jump


def parse(path):
    head = None
    frames = []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if head is None:
                m = HEADER.search(line)
                if m:
                    head = {
                        "period": float(m.group(1)), "running_start": float(m.group(2)),
                        "photons": float(m.group(3)), "throttle": int(m.group(4)), "motion": m.group(5),
                        "sweep_m": float(m.group(6)), "sweep_hz": float(m.group(7)),
                        "origin_tick": int(m.group(8)) if m.group(8) else 0,
                        "frequency": int(m.group(9)) if m.group(9) else 0,
                        "drift": float(m.group(10)) if m.group(10) else 0.0,
                    }
                    continue
            m = FRAME.match(line)
            if m:
                frames.append({
                    "index": int(m.group(1)), "beat": int(m.group(2)), "call": float(m.group(3)),
                    "end": float(m.group(4)), "vsync": float(m.group(5)), "submit": float(m.group(6)),
                    "drawn_for": float(m.group(7)), "pose": m.group(8) == "1",
                })
    if head is None:
        raise SystemExit(f"{path}: no trace header")
    return head, frames


def sweep_x(head, t_ms):
    """The right controller's sideways place at t (MockMotion.h SweepX)."""
    t = t_ms / 1000.0
    return head["drift"] * t + 0.20 + head["sweep_m"] * math.sin(2.0 * math.pi * head["sweep_hz"] * t)


def first_view(head, frame):
    """The vsync of the frame's first view (ms): (1 + throttle) periods after
    its vsync, later by a vsync for each its submit missed."""
    period = head["period"]
    m = 1 + head["throttle"]
    if frame["submit"] >= 0.0:
        while frame["vsync"] + (m - 1) * period < frame["submit"]:
            m += 1
    return frame["vsync"] + m * period


def views(head, frames):
    """Per frame: its views' photon times (ms), until the next frame's first view."""
    period = head["period"]
    firsts = [first_view(head, f) for f in frames]
    out = []
    for i, f in enumerate(frames):
        start = firsts[i]
        end = firsts[i + 1] if i + 1 < len(firsts) else start + (1 + head["throttle"]) * period
        shown = []
        v = start
        while v < end - 0.01 * period:
            shown.append(v + head["photons"])
            v += period
        out.append(shown)
    return out


def mark_window(head, log_path, start_mark, end_mark):
    """The trace-clock window (ms) between two marks of OBVR.log."""
    if not head["frequency"]:
        raise SystemExit("the trace has no clock origin: a stand-in from before 2026-12-03")
    ticks = {}
    with open(log_path, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = MARK.search(line)
            if m:
                ticks.setdefault(m.group(1), int(m.group(2)))
    def at(name):
        if name not in ticks:
            raise SystemExit(f"no mark {name} in {log_path}")
        return (ticks[name] - head["origin_tick"]) * 1000.0 / head["frequency"]
    return at(start_mark), at(end_mark) if end_mark else float("inf")


def percentile(xs, q):
    xs = sorted(xs)
    if not xs:
        return float("nan")
    return xs[min(len(xs) - 1, int(q * len(xs)))]


def analyse(head, frames, window=None):
    """Offsets in mm and timing errors in ms of the drawn right hand at each view."""
    shown = views(head, frames)
    rows = []
    for f, vs in zip(frames, shown):
        if f["drawn_for"] < 0.0 or not vs:
            continue
        if window is not None and not (window[0] <= f["end"] <= window[1]):
            continue
        drawn = sweep_x(head, f["drawn_for"])
        offsets = [abs(sweep_x(head, t) - drawn) * 1000.0 for t in vs]
        rows.append({"frame": f, "views": vs, "offsets": offsets, "first_error": vs[0] - f["drawn_for"],
                     "last_error": vs[-1] - f["drawn_for"]})
    jumps = []
    for a, b in zip(rows, rows[1:]):
        if b["frame"]["index"] == a["frame"]["index"] + 1:
            jumps.append(abs(b["first_error"] - a["first_error"]))
    return rows, jumps


def summary(head, rows, jumps):
    first_mm = [r["offsets"][0] for r in rows]
    every_mm = [o for r in rows for o in r["offsets"]]
    first_ms = [r["first_error"] for r in rows]
    last_ms = [r["last_error"] for r in rows]
    big = sum(1 for j in jumps if j > HALF_PERIOD_JUMP * head["period"])
    lines = [
        f"  frames {len(rows)}, views {len(every_mm)} (throttle {head['throttle']}, period {head['period']:.2f} ms, "
        f"photons {head['photons']:.1f} ms)",
        "  drawn for -> lit, ms: first view p50 %.1f p90 %.1f max %.1f; last view p50 %.1f p90 %.1f max %.1f" % (
            percentile(first_ms, 0.5), percentile(first_ms, 0.9), max(first_ms, default=float("nan")),
            percentile(last_ms, 0.5), percentile(last_ms, 0.9), max(last_ms, default=float("nan"))),
        "  the right hand's offset, mm: first view p50 %.1f p90 %.1f max %.1f; every view p50 %.1f p90 %.1f max %.1f" % (
            percentile(first_mm, 0.5), percentile(first_mm, 0.9), max(first_mm, default=float("nan")),
            percentile(every_mm, 0.5), percentile(every_mm, 0.9), max(every_mm, default=float("nan"))),
        f"  frame to frame, the first view's timing changed by more than half a period: {big} of {len(jumps)}",
    ]
    return lines


def main(argv):
    paths, log, start, end, every = [], None, None, None, False
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--log":
            log = argv[i + 1]
            i += 1
        elif a == "--from-mark":
            start = argv[i + 1]
            i += 1
        elif a == "--to-mark":
            end = argv[i + 1]
            i += 1
        elif a == "--frames":
            every = True
        else:
            paths.append(a)
        i += 1
    if not paths:
        print(__doc__)
        return 2
    for path in paths:
        head, frames = parse(path)
        window = mark_window(head, log, start, end) if log and start else None
        rows, jumps = analyse(head, frames, window)
        print(path)
        for line in summary(head, rows, jumps):
            print(line)
        if every:
            for r in rows:
                f = r["frame"]
                print("    frame %d end %.2f drawn_for %.2f views %s offsets %s" % (
                    f["index"], f["end"], f["drawn_for"], " ".join("%.2f" % v for v in r["views"]),
                    " ".join("%.1f" % o for o in r["offsets"])))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
