#!/usr/bin/env python3
"""Checks the rein model (tools/make-rein-nif.py) and the small NIF reader and
writer it is made with (tools/nif_lite.py):

  - the shipped assets/meshes/obvr/rein.nif is what the script makes;
  - read back, the file is the strap: a root over one skinned shape and 13
    bones "Rein00".."Rein12", the skin over those bones with the root as its
    skeleton root, every vertex wholly on one bone, the bones and rings in
    step, one partition of 4 weights a vertex, every triangle facing out (as
    the vanilla meshes wind theirs), the leather by path, the tangent space
    the size the vanilla meshes have;
  - written again from what was read, the same bytes.

With OBVR_TEST_GAME_DATA set to the game's Data folder it also reads the
vanilla saddle.nif and horse.nif - every block type the writer writes, in the
version it writes - to their last byte (that reads the whole meshes archive,
so it is not run by default).
"""
import importlib.util
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import nif_lite  # noqa: E402

FAILURES = []


def check(condition, what):
    print("  %s  %s" % ("ok  " if condition else "FAIL", what))
    if not condition:
        FAILURES.append(what)


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, os.path.join(HERE, file))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_shipped(rein):
    print("the shipped model is what the script makes")
    path = os.path.join(os.path.dirname(HERE), "assets", "meshes", "obvr", "rein.nif")
    with open(path, "rb") as f:
        check(f.read() == rein.make(), "assets/meshes/obvr/rein.nif")


def test_structure(rein):
    print("the strap, read back")
    data = rein.make()
    h, blocks, roots = nif_lite.read_nif(data)
    check(h["version"] == 0x14000004 and h["user_version"] == 11 and h["user_version_2"] == 11,
          "Oblivion's 20.0.0.4, user versions 11 and 11")
    check(roots == [0] and blocks[0]["type"] == "NiNode" and blocks[0]["name"] == "OBVRRein", "one root, OBVRRein")
    shape = blocks[1]
    bones = [blocks[i] for i in blocks[0]["children"][1:]]
    check(shape["type"] == "NiTriShape" and blocks[0]["children"][0] == 1, "the root's first child the shape")
    check([b["name"] for b in bones] == ["Rein%02d" % i for i in range(13)], "13 bones Rein00..Rein12 under the root")
    skin = blocks[shape["skin"]]
    check(skin["bones"] == blocks[0]["children"][1:] and skin["skeleton_root"] == 0,
          "the skin over those bones, the root its skeleton root")
    geometry = blocks[shape["data"]]
    n = geometry["num_vertices"]
    check(n == 13 * 8 and len(geometry["triangles"]) == 12 * 8, "13 rings of 8 vertices, 96 triangles")
    skin_data = blocks[skin["data"]]
    owner = {}
    for b, bone in enumerate(skin_data["bones"]):
        for index, weight in bone["weights"]:
            owner.setdefault(index, []).append((b, weight))
    check(len(owner) == n and all(len(w) == 1 and w[0][1] == 1.0 for w in owner.values()),
          "every vertex wholly on one bone")
    step = rein.segment_units()
    in_step = all(abs(geometry["vertices"][v][0] - w[0][0] * step) < 1e-4 for v, w in owner.items())
    check(in_step, "each ring on its own bone")
    check(all(abs(b["translation"][0] - i * step) < 1e-4 for i, b in enumerate(bones)) and
          all(abs(sd["transform"]["translation"][0] + i * step) < 1e-4 for i, sd in enumerate(skin_data["bones"])),
          "each bone at its ring, the skin's bind the bone's inverse")
    check(abs(step * 12 - 1.6 * 69.99125) < 1e-3, "1.6 m long at rest")
    part = blocks[skin["partition"]]["partitions"]
    check(len(part) == 1 and part[0]["weights_per_vertex"] == 4 and part[0]["bones"] == list(range(13)) and
          len(part[0]["triangles"]) == 96 and all(idx[0] == owner[v][0][0] for v, idx in enumerate(part[0]["bone_indices"])),
          "one partition: 4 weights a vertex, its bone indices the skin's")
    v = geometry["vertices"]
    normals = geometry["normals"]
    out = 0
    for a, b, c in geometry["triangles"]:
        e1 = [v[b][k] - v[a][k] for k in range(3)]
        e2 = [v[c][k] - v[a][k] for k in range(3)]
        cr = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
        out += 1 if sum(cr[k] * normals[a][k] for k in range(3)) > 0 else 0
    check(out == 96, "every triangle facing out")
    widths = [p[1] for p in v]
    thick = [p[2] for p in v]
    check(abs(max(widths) - min(widths) - 0.015 * 69.99125) < 1e-4 and abs(max(thick) - min(thick) - 0.004 * 69.99125) < 1e-4,
          "1.5 cm wide, 4 mm thick")
    texturing = blocks[shape["properties"][0]]
    source = blocks[texturing["base"]["source"]]
    check(source["file_name"] == "textures\\creatures\\horse\\Tack.dds", "the saddle's leather by path")
    uvs = geometry["uv_sets"][0]
    check(all(rein.STRAP_U[0] - 1e-6 <= u <= rein.STRAP_U[1] + 1e-6 for u, _ in uvs) and
          all(rein.STRAP_V0 - 1e-6 <= vv <= 444.0 / 512 + 1e-3 for _, vv in uvs), "the strap's own pixels of it")
    tangents = blocks[shape["extra"][0]]
    check(tangents["name"] == rein.TANGENT_NAME and len(tangents["bytes"]) == 24 * n, "a tangent space as the vanilla's")
    flat = all(abs(sum(a * b for a, b in zip(struct.unpack_from("<3f", tangents["bytes"], 12 * i), normals[i % n]))) < 1e-4
               for i in range(2 * n))
    check(flat, "its vectors square to the normals")
    sphere = skin_data["bones"][0]["sphere_radius"]
    check(abs(sphere - math.hypot(1.05, 0.28) * 0.5) < 0.01, "each bone's sphere round its ring")


def test_round_trip(rein):
    print("written again from what was read, the same bytes")
    data = rein.make()
    h, blocks, roots = nif_lite.read_nif(data)
    check(nif_lite.write_nif(blocks, roots, h["version"], tuple(h["export"])) == data, "the same bytes")


def test_vanilla():
    root = os.environ.get("OBVR_TEST_GAME_DATA")
    if not root:
        print("the vanilla meshes: skipped (OBVR_TEST_GAME_DATA not set)")
        return
    print("the vanilla meshes, read to their last byte")
    bsa = load("bsa_extract", "bsa-extract.py")
    measure = load("nif_reins_measure", "nif-reins-measure.py")
    meshes = bsa.load(os.path.join(root, "Oblivion - Meshes.bsa"))
    for name in ("saddle", "horse"):
        blob = measure.bsa_file(bsa, meshes, "meshes/creatures/horse/%s.nif" % name)
        try:
            h, blocks, roots = nif_lite.read_nif(blob)
            check(roots == [0] and len(blocks) > 10, "%s.nif: %d blocks" % (name, len(blocks)))
        except (ValueError, struct.error) as e:
            check(False, "%s.nif: %s" % (name, e))


def main():
    rein = load("make_rein_nif", "make-rein-nif.py")
    test_shipped(rein)
    test_structure(rein)
    test_round_trip(rein)
    test_vanilla()
    print("%s (%d failure(s))" % ("PASS" if not FAILURES else "FAIL", len(FAILURES)))
    return 0 if not FAILURES else 1


if __name__ == "__main__":
    sys.exit(main())
