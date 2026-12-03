#!/usr/bin/env python3
"""Checks for tools/hand-display-lag.py: the views of a frame, a late submit,
the offsets of a hand drawn for its first view and of one drawn 22 ms early,
the jumps, and the window between two marks.
Run with: python3 tools/hand-display-lag-test.py"""
import importlib.util
import math
import tempfile
from pathlib import Path

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("hand_display_lag", here / "hand-display-lag.py")
lag = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lag)

failures = 0


def check(condition, what):
    global failures
    print("  %-5s %s" % ("ok" if condition else "FAIL", what))
    if not condition:
        failures += 1


def near(a, b, eps=1e-6):
    return abs(a - b) < eps


P = 1000.0 / 90.0
HEAD = ("# openvr_mock trace (tools/mock-openvr/MockMotion.h): period_ms %.4f running_start_ms %.4f photons_ms 7.0000 "
        "throttle %d motion sweep sweep_m 0.200 sweep_hz 1.000 origin_tick 1000 frequency 10000000\n")


def trace(throttle, early_ms, submit_late_ms=0.0, count=40):
    """Frames every (1 + throttle) periods, drawn for their first view less early_ms."""
    lines = [HEAD % (P, P, throttle)]
    for k in range(count):
        end = 1000.0 + k * (1 + throttle) * P
        vsync = end + P
        submit = vsync - 3.0 + (submit_late_ms if k == 5 else 0.0)
        first = vsync + (1 + throttle) * P + 7.0
        lines.append("frame %d beat %d call %.3f end %.3f vsync %.3f submit %.3f drawn_for %.3f pose 1\n" % (
            k + 1, k * (1 + throttle), end - 2.0, end, vsync, submit, first - early_ms))
    f = tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False)
    f.writelines(lines)
    f.close()
    return f.name


print("views")
head, frames = lag.parse(trace(0, 0.0))
check(head["throttle"] == 0 and near(head["period"], P, 1e-3) and head["frequency"] == 10000000, "the header read")
shown = lag.views(head, frames)
check(all(len(v) == 1 for v in shown[:-1]), "full rate: every frame seen once")
check(near(shown[0][0], frames[0]["vsync"] + P + 7.0, 1e-3), "its view a period after its vsync, lit 7 ms later")
head, frames = lag.parse(trace(1, 0.0))
shown = lag.views(head, frames)
check(all(len(v) == 2 for v in shown[:-1]), "half rate: every frame seen twice")
check(near(shown[0][0], frames[0]["vsync"] + 2 * P + 7.0, 1e-3), "first two periods after its vsync")
head, frames = lag.parse(trace(0, 0.0, submit_late_ms=5.0))
check(near(lag.first_view(head, frames[5]), frames[5]["vsync"] + 2 * P, 1e-3), "a submit past the vsync: a vsync later")
shown = lag.views(head, frames)
check(len(shown[4]) == 2, "and the frame before it is seen twice")

print("offsets")
head, frames = lag.parse(trace(1, 0.0))
rows, jumps = lag.analyse(head, frames)
check(max(r["offsets"][0] for r in rows) < 0.01, "drawn for the first view: no offset there")
second = [r["offsets"][1] for r in rows if len(r["offsets"]) > 1]
check(max(second) <= 200.0 * 2 * math.pi * P / 1000.0 + 0.01 and max(second) > 10.0,
      "the second view a period of the sweep away, up to 14 mm at 1.26 m/s")
check(all(j < 0.01 for j in jumps), "no jumps")
head, frames = lag.parse(trace(1, 22.2))
rows, jumps = lag.analyse(head, frames)
worst = max(r["offsets"][0] for r in rows)
check(27.0 < worst < 28.0, "drawn 22.2 ms early: up to 27.9 mm off at the first view (%.1f)" % worst)

print("the window between two marks")
with tempfile.NamedTemporaryFile("w", suffix=".log", delete=False) as log:
    # origin tick 1000 at 10 MHz: a mark at tick 1000 + 12 s and one at + 12.2 s
    log.write("HandScript: mark a (t=1.00 s, line 3, scene call 4, tick %d)\n" % (1000 + 120000))
    log.write("HandScript: mark b (t=1.20 s, line 5, scene call 9, tick %d)\n" % (1000 + 2000000 + 120000))
head, frames = lag.parse(trace(0, 0.0))
window = lag.mark_window(head, log.name, "a", "b")
check(near(window[0], 12.0, 1e-6) and near(window[1], 212.0, 1e-6), "the marks' ticks on the trace's clock")
rows, _ = lag.analyse(head, frames, (1000.0, 1100.0))
check(len(rows) == 10, "only the frames whose wait ended inside it (10 of 40)")

print("%d failure(s)" % failures)
raise SystemExit(1 if failures else 0)
