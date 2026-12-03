#!/usr/bin/env python3
"""Reads [Debug] HandFitProbe's lines out of an OBVR.log (camera/hands/HandFitProbe.h).

For each mark: how far each hand's bone was off where its controller puts it
(the most over the mark's frames), and the drawn weapon in the right
controller's axes (x right, y forward, z up) - where its grip is, the line its
blade runs along, and how far that line turned against the first mark that had
a weapon. A blade that lies the same in the fist at every mark reads 0 there.

    python3 tools/hand-fit.py <OBVR.log> [--json]
"""
import json
import math
import re
import sys

LINE = re.compile(
    r"Fit probe: (?P<mark>\S+) (?P<n>\d+) \| R bone (?P<r>[^|]+) \| L bone (?P<l>[^|]+) \| weapon (?P<w>[^|]+) \| "
    r"weight (?P<wcm>-?[\d.]+) cm (?P<wdeg>-?[\d.]+) deg \| action (?P<action>-?\d+) mirrored (?P<mirrored>\d)"
)
BONE = re.compile(r"(-?[\d.]+) cm (-?[\d.]+) deg off")
WEAPON = re.compile(
    r"grip (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) cm, blade (-?[\d.]+) (-?[\d.]+) (-?[\d.]+), (-?[\d.]+) deg off forward, "
    r"(-?[\d.]+) deg rise(?:, in the hand (-?[\d.]+) (-?[\d.]+) (-?[\d.]+))?"
)


def angle_between(a, b):
    dot = sum(x * y for x, y in zip(a, b))
    la = math.sqrt(sum(x * x for x in a))
    lb = math.sqrt(sum(x * x for x in b))
    if la == 0.0 or lb == 0.0:
        return 0.0
    return math.degrees(math.acos(max(-1.0, min(1.0, dot / (la * lb)))))


def read_marks(text):
    """The log's probe lines by mark, in the order the marks came."""
    marks = {}
    for line in text.splitlines():
        m = LINE.search(line)
        if m is None:
            continue
        frame = {"action": int(m["action"]), "mirrored": int(m["mirrored"]), "weight_cm": float(m["wcm"]),
                 "weight_deg": float(m["wdeg"]), "right": None, "left": None, "grip": None, "blade": None}
        for side, key in (("r", "right"), ("l", "left")):
            b = BONE.search(m[side])
            if b is not None:
                frame[key] = (float(b[1]), float(b[2]))
        w = WEAPON.search(m["w"])
        if w is not None:
            frame["grip"] = tuple(float(w[i]) for i in (1, 2, 3))
            frame["blade"] = tuple(float(w[i]) for i in (4, 5, 6))
            frame["off_forward"] = float(w[7])
            frame["rise"] = float(w[8])
            frame["in_hand"] = tuple(float(w[i]) for i in (9, 10, 11)) if w[9] is not None else None
        marks.setdefault(m["mark"], []).append(frame)
    return marks


def summarise(marks):
    """One row a mark; the blade's turn is against the first mark with a weapon."""
    reference = None
    rows = []
    for mark, frames in marks.items():
        row = {"mark": mark, "frames": len(frames), "actions": sorted({f["action"] for f in frames})}
        for key in ("right", "left"):
            have = [f[key] for f in frames if f[key] is not None]
            row[key + "_cm"] = max((h[0] for h in have), default=None)
            row[key + "_deg"] = max((h[1] for h in have), default=None)
        row["weight_cm"] = max(f["weight_cm"] for f in frames)
        armed = [f for f in frames if f["blade"] is not None]
        if armed:
            if reference is None:
                reference = armed[0]
            turns = [angle_between(f["blade"], reference["blade"]) for f in armed]
            moves = [math.dist(f["grip"], reference["grip"]) for f in armed]
            row["blade"] = armed[0]["blade"]
            row["grip"] = armed[0]["grip"]
            row["off_forward"] = armed[0]["off_forward"]
            row["rise"] = armed[0]["rise"]
            row["in_hand"] = armed[0]["in_hand"]
            row["blade_turn_deg"] = max(turns)
            row["grip_move_cm"] = max(moves)
        rows.append(row)
    return rows


def fmt(value, pattern="%.2f"):
    return "-" if value is None else pattern % value


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    with open(argv[1], encoding="utf-8", errors="replace") as handle:
        rows = summarise(read_marks(handle.read()))
    if "--json" in argv:
        print(json.dumps(rows, indent=1))
        return 0 if rows else 1
    print("%-12s %3s %-9s | R bone cm deg | L bone cm deg | lag cm | grip cm (x y z)      | blade line (x y z)     | off fwd  rise | turned  moved | in the hand (x y z)"
          % ("mark", "n", "action"))
    for r in rows:
        blade = r.get("blade")
        in_hand = r.get("in_hand")
        print("%-12s %3d %-9s | %6s %6s | %6s %6s | %6s | %-20s | %-22s | %7s %5s | %6s %6s | %s" % (
            r["mark"], r["frames"], ",".join(str(a) for a in r["actions"]),
            fmt(r["right_cm"]), fmt(r["right_deg"]), fmt(r["left_cm"]), fmt(r["left_deg"]), fmt(r["weight_cm"]),
            "%.1f %.1f %.1f" % r["grip"] if blade else "-",
            "%.3f %.3f %.3f" % blade if blade else "-",
            fmt(r.get("off_forward"), "%.1f"), fmt(r.get("rise"), "%.1f"),
            fmt(r.get("blade_turn_deg"), "%.1f"), fmt(r.get("grip_move_cm"), "%.1f"),
            "%.3f %.3f %.3f" % in_hand if in_hand else "-"))
    return 0 if rows else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
