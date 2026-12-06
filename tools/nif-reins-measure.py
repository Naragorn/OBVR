#!/usr/bin/env python3
"""Measures the horse for the drawn reins (docs/riding-reins-spec.md, 7.5):
where the bit's rein rings are, how thick the neck and the head are, where
the front of the saddle is - in the frames of the bones OBVR reads at run
time (vr/ReinsDrawn.h takes the numbers printed here).

Read from the game's own meshes in "Oblivion - Meshes.bsa":
  - bridle.nif: the bit's two rein rings, the bridle's metal found by the
    colour of Tack.dds under each vertex (bright, grey), the lower ring of
    each side by its place (the shank's end, below and ahead of the cheek
    ring the headstall hangs from).
  - horsehead.nif: the head's slices (the head's capsules) and the tip of the
    muzzle, for Chasm's numbers as the check (6 units behind the tip, 70 %
    down it, 1.5 units out).
  - horse.nif: the neck bones' bind places and, of the body's vertices each
    bone owns most, how far they are from the bone's line (the neck's
    capsules).
  - saddle.nif: the front of the saddle's top, in Bip02 Spine3's frame.
Both head parts hang on "Bip02 Head" (their NiStringExtraData "Prn") under a
root turned by R: a point p of the part is R p in the head bone's frame.

Usage: nif-reins-measure.py "<Data>/Oblivion - Meshes.bsa" "<Data>/Oblivion - Textures - Compressed.bsa"
Needs PIL for the texture (Tack.dds).
"""
import importlib.util
import io
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nif_lite  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))


def bsa_module():
    spec = importlib.util.spec_from_file_location("bsa_extract", os.path.join(HERE, "bsa-extract.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def bsa_file(bsa, loaded, path):
    import zlib
    data, files, compressed_default = loaded
    size, off = files[path]
    compressed = compressed_default
    if size & 0x40000000:
        compressed = not compressed
        size &= ~0x40000000
    blob = data[off:off + size]
    if compressed:
        blob = zlib.decompress(blob[4:])
    return blob


def mat(rows9):
    return [list(rows9[0:3]), list(rows9[3:6]), list(rows9[6:9])]


def mul(m, v):
    return tuple(sum(m[i][k] * v[k] for k in range(3)) for i in range(3))


def mul_t(m, v):
    return tuple(sum(m[k][i] * v[k] for k in range(3)) for i in range(3))


def head_part(blob):
    """The part's root rotation, its Prn and its shape's vertices and UVs."""
    h, blocks, _ = nif_lite.read_nif(blob, stop_at_unknown=True)
    root, prn = blocks[0], blocks[1]
    data = nif_lite.read_last_block(blob, "NiTriStripsData", blocks[-1]["offset"] + 10)
    return mat(root["rotation"]), prn["string"], data


def rein_rings(bridle, texture):
    rot, prn, data = bridle
    width, height = texture.size
    rings = {}
    for side, name in ((1, "right"), (-1, "left")):
        points = []
        for (x, y, z), (u, v) in zip(data["vertices"], data["uv_sets"][0]):
            r, g, b = texture.getpixel((min(width - 1, int(u * width)), min(height - 1, int(v * height))))
            metal = max(r, g, b) > 110 and max(r, g, b) - min(r, g, b) < 60
            # The lower ring: past the cheek ring, at the shank's end (seen in a drawing of the part).
            if x * side > 4.5 and y > 27.8 and z < -26.6:
                points.append((x, y, z, metal))
        xs = [p[0] for p in points]
        ys = [p[1] for p in points]
        zs = [p[2] for p in points]
        centre = (sum(xs) / len(xs), (min(ys) + max(ys)) / 2, (min(zs) + max(zs)) / 2)
        rings[name] = {
            "part": centre,
            "head": mul(rot, centre),
            "vertices": len(points),
            "metal": sum(1 for p in points if p[3]),
            "half": ((max(ys) - min(ys)) / 2, (max(zs) - min(zs)) / 2),
        }
    return prn, rings


def chasm_check(head):
    rot, prn, data = head
    verts = data["vertices"]
    tip = max(v[1] for v in verts)
    y = tip - 6.0
    slice_ = [v for v in verts if abs(v[1] - y) < 0.75]
    top = max(v[2] for v in slice_)
    bottom = min(v[2] for v in slice_)
    z = top - 0.7 * (top - bottom)
    near = [abs(v[0]) for v in slice_ if abs(v[2] - z) < 1.0]
    half = max(near) if near else float("nan")
    return tip, (half + 1.5, y, z)


def head_slices(head):
    rot, prn, data = head
    verts = data["vertices"]
    out = []
    for y in range(0, 36, 3):
        s = [v for v in verts if abs(v[1] - y) < 1.5]
        if s:
            top = max(v[2] for v in s)
            bottom = min(v[2] for v in s)
            out.append((y, (top + bottom) / 2, (top - bottom) / 2, max(abs(v[0]) for v in s)))
    return out


def bones_of(blocks):
    return {b["name"]: b for b in blocks if b["type"] == "NiNode"}


def neck_radii(blob):
    h, blocks, _ = nif_lite.read_nif(blob)
    shape = next(b for b in blocks if b["type"] == "NiTriShape")
    data = blocks[shape["data"]]
    skin = blocks[shape["skin"]]
    skin_data = blocks[skin["data"]]
    rot = mat(shape["rotation"])
    t = shape["translation"]
    verts = [tuple(t[i] + c for i, c in enumerate(mul(rot, v))) for v in data["vertices"]]
    names = [blocks[i]["name"] for i in skin["bones"]]
    place = {blocks[i]["name"]: blocks[i]["translation"] for i in skin["bones"]}
    owner = {}
    for bi, bone in enumerate(skin_data["bones"]):
        for index, weight in bone["weights"]:
            if weight > owner.get(index, (0.0, None))[0]:
                owner[index] = (weight, names[bi])
    chain = ["Bip02 Neck", "Bip02 Neck1", "Bip02 Neck2", "Bip02 Neck3", "Bip02 Neck4", "Bip02 Head"]
    out = []
    for k in range(len(chain) - 1):
        a = place[chain[k]]
        b = place[chain[k + 1]]
        ab = [b[i] - a[i] for i in range(3)]
        length2 = sum(c * c for c in ab)
        sides = []
        dists = []
        for index, (weight, name) in owner.items():
            if name != chain[k]:
                continue
            p = verts[index]
            t_ = sum(ab[i] * (p[i] - a[i]) for i in range(3)) / length2
            if not 0.0 < t_ < 1.0:
                continue
            q = [a[i] + ab[i] * t_ for i in range(3)]
            d = [p[i] - q[i] for i in range(3)]
            dists.append(math.sqrt(sum(c * c for c in d)))
            if abs(d[0]) > abs(d[2]):
                sides.append(abs(d[0]))
        dists.sort()
        out.append((chain[k], chain[k + 1], len(dists), dists[len(dists) // 2] if dists else float("nan"),
                    max(sides) if sides else float("nan")))
    return place, out


def saddle_front(blob, spine3):
    h, blocks, _ = nif_lite.read_nif(blob)
    shape = blocks[1]
    rot = mat(shape["rotation"])
    t = shape["translation"]
    verts = [tuple(t[i] + c for i, c in enumerate(mul(rot, v))) for v in blocks[shape["data"]]["vertices"]]
    top = max(v[2] for v in verts)
    near_top = [v for v in verts if v[2] > top - 12.0]
    front = max(near_top, key=lambda v: v[1])
    srot = mat(spine3["rotation"])
    spos = spine3["translation"]
    out = {}
    for side, name in ((1, "right"), (-1, "left")):
        p = (side * 5.0, front[1] + 1.0, front[2] - 1.0)
        out[name] = (p, mul_t(srot, tuple(p[i] - spos[i] for i in range(3))))
    return front, out


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    from PIL import Image
    bsa = bsa_module()
    meshes = bsa.load(argv[0])
    textures = bsa.load(argv[1])
    tack = Image.open(io.BytesIO(bsa_file(bsa, textures, "textures/creatures/horse/tack.dds"))).convert("RGB")
    head = head_part(bsa_file(bsa, meshes, "meshes/creatures/horse/horsehead.nif"))
    bridle = head_part(bsa_file(bsa, meshes, "meshes/creatures/horse/bridle.nif"))
    prn, rings = rein_rings(bridle, tack)
    print("The bridle hangs on %s, the head on %s; R (row by row) %s" % (prn, head[1], [[round(c, 4) for c in r] for r in bridle[0]]))
    for name in ("right", "left"):
        r = rings[name]
        print("  %s rein ring: %d vertices (%d of them metal), centre %s in the part, %s in the head bone's frame, "
              "half size %.2f along by %.2f down" % (name, r["vertices"], r["metal"],
                                                    tuple(round(c, 2) for c in r["part"]),
                                                    tuple(round(c, 2) for c in r["head"]), r["half"][0], r["half"][1]))
    tip, chasm = chasm_check(head)
    print("The muzzle's tip at y %.2f; Chasm's point (6 behind, 70 %% down, 1.5 out) at %s in the part, %s in the head "
          "bone's frame" % (tip, tuple(round(c, 2) for c in chasm), tuple(round(c, 2) for c in mul(head[0], chasm))))
    print("The head's slices (y, the middle's z, half height, half width), in the part:")
    for s in head_slices(head):
        print("  y %2d: z %.1f, half height %.1f, half width %.1f" % s)
    place, radii = neck_radii(bsa_file(bsa, meshes, "meshes/creatures/horse/horse.nif"))
    print("The neck, bone to bone: the vertices the first bone owns most, their distance from the line (median) and "
          "the widest to a side:")
    for a, b, n, median, side in radii:
        print("  %s -> %s: %d vertices, median %.1f, side %.1f" % (a, b, n, median, side))
    h, blocks, _ = nif_lite.read_nif(bsa_file(bsa, meshes, "meshes/creatures/horse/saddle.nif"))
    spine3 = bones_of(blocks)["Bip02 Spine3"]
    front, rest = saddle_front(bsa_file(bsa, meshes, "meshes/creatures/horse/saddle.nif"), spine3)
    print("The saddle's front at the top: %s (the skeleton's frame)" % (tuple(round(c, 2) for c in front),))
    for name in ("right", "left"):
        p, local = rest[name]
        print("  %s rest end %s, in Bip02 Spine3's frame %s" % (name, tuple(round(c, 2) for c in p),
                                                             tuple(round(c, 2) for c in local)))
    h, body_blocks, _ = nif_lite.read_nif(bsa_file(bsa, meshes, "meshes/creatures/horse/horse.nif"))
    head_bone = bones_of(body_blocks)["Bip02 Head"]
    for name in ("right", "left"):
        p, _ = rest[name]
        r = tuple(head_bone["translation"][i] + c
                  for i, c in enumerate(mul(mat(head_bone["rotation"]), rings[name]["head"])))
        print("  at bind the %s ring at %s (the skeleton's frame), %.1f units from its rest end" % (
            name, tuple(round(c, 1) for c in r), math.dist(r, p)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
