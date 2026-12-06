#!/usr/bin/env python3
"""Makes OBVR's rein: assets/meshes/obvr/rein.nif (docs/riding-reins-spec.md, 7.2).

One leather strap, laid along +x from its root: 13 rings of 8 vertices (a flat
cross-section, 1.5 cm wide and 4 mm thick, every face with its own normals),
each ring skinned wholly to its own bone, so OBVR bends the strap by placing
the 13 bones (game/ReinsDrawn.cpp). The bones are flat children of the root,
"Rein00" at the bit's end to "Rein12" at the hand's; the skin's root is the
root, as the engine's own body parts have it (saddle.nif).

It wears the game's tack leather by path (textures\\creatures\\horse\\Tack.dds,
the saddle's own texture; its _n normal map by the engine's naming), mapped to
the plain black strap of that texture (pixels 78..102 across, 240..444 along,
read off the texture), back and forth along the length so it is not
stretched. A tangent space for the normal map as the vanilla meshes carry it
(NiBinaryExtraData "Tangent space (binormal & tangent vectors)": the vectors
along v first, then those along u - measured on saddle.nif). A skinned
shape's bound is the bones' (NiGeometry::UpdateWorldBound 0x00722AA0 merges
each bone's sphere, NiSkinInstance::UpdateModelBound 0x0072BB30 - tes4decomp),
so each bone carries its ring's sphere; the data's own bound is the strap at
rest.

Usage: make-rein-nif.py [out.nif]          (default assets/meshes/obvr/rein.nif)
       make-rein-nif.py --check [file.nif]  (exit 1 when the file differs)
Plain Python, no pyffi (tools/nif_lite.py). Tested by tools/make-rein-nif-test.py.
"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nif_lite  # noqa: E402

UNITS_PER_METRE = 69.99125  # vr/BodyMeasure.h
BONES = 13
LENGTH_M = 1.6  # the rest length: [Hands] ReinsLength's default
WIDTH_M = 0.015
THICK_M = 0.004
TEXTURE = "textures\\creatures\\horse\\Tack.dds"
TEX_SIZE = 512.0
STRAP_U = (78.5 / TEX_SIZE, 101.5 / TEX_SIZE)
STRAP_V0 = 240.0 / TEX_SIZE
EDGE_U = (78.5 / TEX_SIZE, 80.0 / TEX_SIZE)
TANGENT_NAME = "Tangent space (binormal & tangent vectors)"
RING = 8


def segment_units():
    return LENGTH_M * UNITS_PER_METRE / (BONES - 1)


def strap_v_span():
    # The texture's strap: 23 pixels for the width, as many along per unit.
    pixels_per_unit = (STRAP_U[1] - STRAP_U[0]) * TEX_SIZE / (WIDTH_M * UNITS_PER_METRE)
    return segment_units() * pixels_per_unit / TEX_SIZE


def ring_vertices(i):
    """Ring i's 8 vertices: (position, normal, uv)."""
    x = i * segment_units()
    hw = WIDTH_M * UNITS_PER_METRE * 0.5
    ht = THICK_M * UNITS_PER_METRE * 0.5
    v = STRAP_V0 + (strap_v_span() if i % 2 else 0.0)
    return [
        ((x, -hw, ht), (0.0, 0.0, 1.0), (STRAP_U[0], v)),   # top face
        ((x, hw, ht), (0.0, 0.0, 1.0), (STRAP_U[1], v)),
        ((x, -hw, -ht), (0.0, 0.0, -1.0), (STRAP_U[0], v)),  # bottom face
        ((x, hw, -ht), (0.0, 0.0, -1.0), (STRAP_U[1], v)),
        ((x, -hw, -ht), (0.0, -1.0, 0.0), (EDGE_U[0], v)),  # the -y edge
        ((x, -hw, ht), (0.0, -1.0, 0.0), (EDGE_U[1], v)),
        ((x, hw, -ht), (0.0, 1.0, 0.0), (EDGE_U[0], v)),    # the +y edge
        ((x, hw, ht), (0.0, 1.0, 0.0), (EDGE_U[1], v)),
    ]


def quad(a, b, c, d):
    """Two triangles of the quad a b c d, wound as the vanilla meshes are
    ((b - a) x (c - a) along the outward normal)."""
    return [(a, b, c), (a, c, d)]


def triangles():
    tris = []
    for i in range(BONES - 1):
        r0 = i * RING
        r1 = (i + 1) * RING
        tris += quad(r0 + 0, r1 + 0, r1 + 1, r0 + 1)  # top (+z)
        tris += quad(r0 + 2, r0 + 3, r1 + 3, r1 + 2)  # bottom (-z)
        tris += quad(r0 + 4, r1 + 4, r1 + 5, r0 + 5)  # the -y edge
        tris += quad(r0 + 6, r0 + 7, r1 + 7, r1 + 6)  # the +y edge
    return tris


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def unit(a):
    n = math.sqrt(dot(a, a))
    return tuple(x / n for x in a) if n > 0 else (0.0, 0.0, 0.0)


def tangent_space(vertices, normals, uvs, tris):
    """Per vertex the directions along u and along v, made square to the
    normal: the bytes of the vanilla extra data, the v ones first."""
    du = [[0.0, 0.0, 0.0] for _ in vertices]
    dv = [[0.0, 0.0, 0.0] for _ in vertices]
    for a, b, c in tris:
        e1 = [vertices[b][k] - vertices[a][k] for k in range(3)]
        e2 = [vertices[c][k] - vertices[a][k] for k in range(3)]
        s1 = uvs[b][0] - uvs[a][0]
        s2 = uvs[c][0] - uvs[a][0]
        t1 = uvs[b][1] - uvs[a][1]
        t2 = uvs[c][1] - uvs[a][1]
        det = s1 * t2 - s2 * t1
        if abs(det) < 1e-12:
            continue
        f = 1.0 / det
        along_u = [(e1[k] * t2 - e2[k] * t1) * f for k in range(3)]
        along_v = [(e2[k] * s1 - e1[k] * s2) * f for k in range(3)]
        for idx in (a, b, c):
            for k in range(3):
                du[idx][k] += along_u[k]
                dv[idx][k] += along_v[k]

    def square(v, n):
        d = dot(v, n)
        return unit(tuple(v[k] - n[k] * d for k in range(3)))

    us = [square(du[i], normals[i]) for i in range(len(vertices))]
    vs = [square(dv[i], normals[i]) for i in range(len(vertices))]
    return b"".join(struct.pack("<3f", *v) for v in vs) + b"".join(struct.pack("<3f", *u) for u in us)


def build():
    """The blocks and roots of the rein."""
    seg = segment_units()
    verts, norms, uvs, weights = [], [], [], []
    for i in range(BONES):
        for p, n, uv in ring_vertices(i):
            verts.append(p)
            norms.append(n)
            uvs.append(uv)
            weights.append(i)
    tris = triangles()
    n_vertices = len(verts)
    # Block indices.
    ROOT, SHAPE, TANGENTS, TEXTURING, SOURCE, MATERIAL, DATA, SKIN, SKIN_DATA, PARTITION = range(10)
    first_bone = 10
    bone_refs = list(range(first_bone, first_bone + BONES))
    blocks = [
        {"type": "NiNode", "name": "OBVRRein", "flags": 0x0E, "children": [SHAPE] + bone_refs},
        {"type": "NiTriShape", "name": "Rein:0", "flags": 0x0E, "extra": [TANGENTS],
         "properties": [TEXTURING, MATERIAL], "data": DATA, "skin": SKIN},
        {"type": "NiBinaryExtraData", "name": TANGENT_NAME, "bytes": tangent_space(verts, norms, uvs, tris)},
        {"type": "NiTexturingProperty", "apply_mode": 2, "texture_count": 7,
         "base": {"source": SOURCE, "clamp": 3, "filter": 2, "uv_set": 0}},
        {"type": "NiSourceTexture", "file_name": TEXTURE, "format_prefs": (6, 1, 3)},
        {"type": "NiMaterialProperty", "name": "Rein", "ambient": (1.0, 1.0, 1.0), "diffuse": (1.0, 1.0, 1.0),
         "specular": (1.0, 1.0, 1.0), "emissive": (0.0, 0.0, 0.0), "glossiness": 10.0, "alpha": 1.0},
        {"type": "NiTriShapeData", "vertices": verts, "normals": norms, "uv_sets": [uvs],
         "center": ((BONES - 1) * seg * 0.5, 0.0, 0.0), "radius": (BONES - 1) * seg * 0.5 + 1.0,
         "triangles": tris},
        {"type": "NiSkinInstance", "data": SKIN_DATA, "partition": PARTITION, "skeleton_root": ROOT,
         "bones": bone_refs},
        {"type": "NiSkinData", "bones": [
            {"transform": {"translation": (-i * seg, 0.0, 0.0)},
             "sphere_center": (0.0, 0.0, 0.0),
             "sphere_radius": math.hypot(WIDTH_M, THICK_M) * UNITS_PER_METRE * 0.5,
             "weights": [(v, 1.0) for v in range(n_vertices) if weights[v] == i]}
            for i in range(BONES)]},
        {"type": "NiSkinPartition", "partitions": [{
            "weights_per_vertex": 4,
            "bones": list(range(BONES)),
            "vertex_map": list(range(n_vertices)),
            "weights": [(1.0, 0.0, 0.0, 0.0)] * n_vertices,
            "triangles": tris,
            "bone_indices": [(weights[v], 0, 0, 0) for v in range(n_vertices)],
        }]},
    ]
    for i in range(BONES):
        blocks.append({"type": "NiNode", "name": "Rein%02d" % i, "flags": 0x0E, "translation": (i * seg, 0.0, 0.0)})
    return blocks, [ROOT]


def make():
    blocks, roots = build()
    return nif_lite.write_nif(blocks, roots, export=("OBVR", "make-rein-nif.py", ""))


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    default = os.path.join(root, "assets", "meshes", "obvr", "rein.nif")
    data = make()
    if argv and argv[0] == "--check":
        path = argv[1] if len(argv) > 1 else default
        with open(path, "rb") as f:
            same = f.read() == data
        print("%s %s what make-rein-nif.py makes" % (path, "is" if same else "is NOT"))
        return 0 if same else 1
    path = argv[0] if argv else default
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)
    print("wrote %s: %d bytes, %d bones, %d vertices, %d triangles, %.1f units long" % (
        path, len(data), BONES, BONES * RING, len(triangles()), (BONES - 1) * segment_units()))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
