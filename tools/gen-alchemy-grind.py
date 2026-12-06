#!/usr/bin/env python3
"""Writes the circling lines of tools/hand-scripts/alchemy-bench-grind.txt.

The hand moves round a circle in the hand script's frame (x right, y up, z
back, metres from the level eyes) every `--step` seconds: what the grinding
gesture (vr/AlchemyGrind.h) is to count. Prints the lines; the scenario keeps
them between its "# circling begins" and "# circling ends" lines.

  python3 tools/gen-alchemy-grind.py --centre 0.35 -1.40 -0.42 --radius 0.03 --speed 0.3 --seconds 6 --hand right
"""

import argparse
import math


def lines(centre, radius, speed, seconds, step, hand):
    out = []
    t = 0.0
    omega = speed / radius
    while t < seconds:
        x = centre[0] + radius * math.cos(omega * t)
        z = centre[2] + radius * math.sin(omega * t)
        out.append(f"{hand} pos {x:.4f} {centre[1]:.4f} {z:.4f}")
        out.append(f"wait {step:g}")
        t += step
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--centre", nargs=3, type=float, required=True)
    p.add_argument("--radius", type=float, default=0.03)
    p.add_argument("--speed", type=float, default=0.3, help="metres a second round the circle")
    p.add_argument("--seconds", type=float, default=6.0)
    p.add_argument("--step", type=float, default=0.02)
    p.add_argument("--hand", default="right")
    a = p.parse_args()
    print("\n".join(lines(a.centre, a.radius, a.speed, a.seconds, a.step, a.hand)))


if __name__ == "__main__":
    main()
