#!/usr/bin/env python3
"""Writes one hand script per object the free hands brace on - or do not.

Nadi, 2026-12-18: "auf was für objekten triggert das nun alles", then "will
videos im artifacts sehen". hand-brace.txt has the floor, a table and a wall;
here an object is put down before the player and the open right hand brought
onto it, its controller about 20 degrees off the surface (game/HandBraceLogic.h).

    python3 tools/gen-brace-objects.py FOLDER [--capsules]
    python3 tools/hand-script-run.py FOLDER/brace-tree.txt --headless --no-steamvr --parallel --record 7 --plugin build-linux-clangcl/OBVR.dll

Marks: "near" (the hand on its way), "rest" (at the surface), "done".

Read in exploring runs of 2026-12-19:
- an object placed by a `console` line at the start stands about 40 units
  further from the eyes than one placed by `console-at` after the script's
  head pose, for the same distance: indoors placed at the start, outdoors
  after the cow;
- one placed where the player stands (a rock at 68) does not appear;
- the hand has to come at a trunk's or a post's middle: 8 cm beside it the
  surface is 41 to 50 degrees off and nothing braces.
"pressed" goes 27 cm on into the ground: the hand stays flat on it.
"""

import math
import pathlib
import sys

INI = """ini Hands Enabled=1
ini Hands BodyCollision=1
ini Hands FingerTracking=1
ini Hands Fists=0
ini Hands BraceOnSurfaces=1
ini Hands PushPeople=0
ini Hands Shove=0
ini Body Visible=0"""
BRACES = "expect Brace: at the mark rest - the weapon hand braces"
FREE = "expect Brace: at the mark rest - the weapon hand free"
OPENS = "expect its menu opened"

# The eyes stand 32 cm to the left and look 32 degrees right, so the approach is seen from the side.
SIDE_METRES = 0.32
SIDE_DEGREES = 32

# name: (way, form, units ahead, outdoors, from, to, options). "ahead" brings the palm forward
# (from/to: metres ahead), "down" lowers it (metres below the eyes).
OBJECTS = {
    "tree": ("ahead", "00000B7E", 52, True, 0.30, 0.71, {"x": -0.04}),
    "post": ("ahead", "0004D527", 42, True, 0.30, 0.69, {"x": -0.04, "y": -0.35}),
    "rock": ("down", "0009DA82", 85, True, 0.35, 0.86, {"z": -0.86, "x": 0.05, "rot": "40 0 90"}),
    "ground": ("down", None, 0, True, 0.35, 0.79, {"eye": 0.8, "z": -0.58}),
    "pressed": ("down", None, 0, True, 0.35, 1.00, {"eye": 0.8, "z": -0.58}),
    "door": ("ahead", "000793A4", 55, False, 0.30, 0.72, {"x": -0.12, "y": -0.62}),
    "pillar": ("ahead", "0001AD5F", 110, False, 0.28, 0.67, {}),
    "shelf": ("ahead", "0002C6E0", 75, False, 0.35, 0.75, {}),
    "bench": ("down", "0009C821", 50, False, 0.95, 1.41, {"z": -0.72, "x": -0.03}),
    "crate": ("down", "0003FAC3", 40, False, 0.60, 1.06, {"z": -0.72, "x": -0.03}),
    "chest": ("down", "000086C4", 50, False, 0.80, 1.25, {"z": -0.74, "x": -0.03, "expect": OPENS}),
    "person": ("ahead", "00023999", 50, False, 0.20, 0.46,
               {"x": -0.12, "y": -0.28, "expect": FREE, "console": ["console tai"]}),
}


def in_head_frame(x, z, yaw_degrees):
    t = math.radians(yaw_degrees)
    return math.cos(t) * x - math.sin(t) * z, math.sin(t) * x + math.cos(t) * z


def script(name, capsules):
    way, form, ahead, outdoors, start, end, o = OBJECTS[name]
    eye, x, y, z = o.get("eye", 1.6), o.get("x", 0.05), o.get("y", -0.30), o.get("z", -0.58)
    out = [f"# The free hand brought to one object: {name} (tools/gen-brace-objects.py).", INI,
           f"ini Debug ShowHandBodies={int(capsules)}"]
    if outdoors:
        out += ["console-at go cow Tamriel -13 21", "console-at go set gamehour to 12", "console-at go fw 38eee",
                "console-at turn player.setangle z 180"]
        out += [f"console-at place player.placeatme {form} 1 {ahead} 0"] if form else []
    else:
        out += [f"console player.placeatme {form} 1 {ahead} 0"]
    out += o.get("console", [])
    out += ["expect HandScript: finished", o.get("expect", BRACES), "reject HandScript: WARNING",
            "right index 1", "left index 1", "wait 12", "left pos -0.30 -0.10 -0.10", "right pos 0.20 -0.25 -0.20",
            f"head pos 0 {eye} 0", "wait 1"]
    if outdoors:
        out += ["mark go", "wait 25", "mark turn", "wait 2", "mark place", "wait 6"]

    def hand(at):
        if way == "ahead":
            px, pz = in_head_frame(x + SIDE_METRES, -at, -SIDE_DEGREES)
            return f"right pos {px:.3f} {y:.3f} {pz:.3f}"
        return f"right pos {x:.3f} {-at:.3f} {z:.3f}"

    if way == "ahead":
        out += [f"head pos -{SIDE_METRES} {eye} 0", f"head yaw -{SIDE_DEGREES}", "head pitch -18", "right rot 90 52 90"]
    else:
        out += ["head pitch -48", "right rot " + o.get("rot", "0 0 70")]
    out += [hand(start), "wait 1.2", "mark near"]
    for i in range(1, round((end - start) * 100) + 1):
        out += [hand(start + i / 100), "wait 0.1"]
    out += ["wait 0.6", "mark rest", "wait 1.6", "mark done", "wait 0.3"]
    return "\n".join(out) + "\n"


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    capsules = "--capsules" in sys.argv[2:]
    for name in OBJECTS:
        (folder / f"brace-{name}{'-caps' if capsules else ''}.txt").write_text(script(name, capsules))


if __name__ == "__main__":
    main()
