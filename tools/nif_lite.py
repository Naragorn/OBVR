#!/usr/bin/env python3
"""A small reader and writer for the NIF blocks OBVR makes and measures.

Oblivion's own files, version 20.0.0.4 and 20.0.0.5 with user version 11 and
user version 2 11 (the horse's meshes are 20.0.0.4). Only the block types
below, laid out as NifSkope's nif.xml (0.9.0.0) has them for those versions;
pyffi is not needed. tools/nif-lite-test.py checks the reader against itself
and, when the game's archive is there, against vanilla files that hold every
type the writer writes (meshes/creatures/horse/saddle.nif and horse.nif):
each is read to its last byte.

Blocks are plain dicts with a "type" key; references are block indices (-1
for none). Rotations are the nine floats as the file stores them (the
engine's NiMatrix3 row by row).
"""
import struct

NIF_VERSIONS = {0x14000004: "20.0.0.4", 0x14000005: "20.0.0.5"}
# Read only: the bridle's older file (meshes/creatures/horse/bridle.nif) - its
# geometry data has no group ID and no additional data.
READ_ONLY_VERSIONS = {0x0A01006A: "10.1.0.106"}


class Reader:
    def __init__(self, data, at=0, version=0x14000004):
        self.d = data
        self.at = at
        self.version = version
        self.user_version_2 = 11

    def take(self, fmt):
        values = struct.unpack_from("<" + fmt, self.d, self.at)
        self.at += struct.calcsize("<" + fmt)
        return values

    def u8(self):
        return self.take("B")[0]

    def u16(self):
        return self.take("H")[0]

    def u32(self):
        return self.take("I")[0]

    def i32(self):
        return self.take("i")[0]

    def f32(self):
        return self.take("f")[0]

    def vec3(self):
        return self.take("3f")

    def floats(self, n):
        return self.take("%df" % n) if n else ()

    def u16s(self, n):
        return self.take("%dH" % n) if n else ()

    def sstr(self):
        n = self.u32()
        if n > 4096:
            raise ValueError("string of %d bytes at %d" % (n, self.at - 4))
        s = self.d[self.at:self.at + n]
        self.at += n
        return s.decode("latin-1")

    def refs(self):
        n = self.u32()
        if n > 65536:
            raise ValueError("list of %d at %d" % (n, self.at - 4))
        return list(self.take("%di" % n)) if n else []


class Writer:
    def __init__(self):
        self.parts = []

    def put(self, fmt, *values):
        self.parts.append(struct.pack("<" + fmt, *values))

    def u8(self, v):
        self.put("B", v)

    def u16(self, v):
        self.put("H", v)

    def u32(self, v):
        self.put("I", v)

    def i32(self, v):
        self.put("i", v)

    def f32(self, v):
        self.put("f", v)

    def vec3(self, v):
        self.put("3f", *v)

    def floats(self, values):
        values = list(values)
        if values:
            self.put("%df" % len(values), *values)

    def u16s(self, values):
        values = list(values)
        if values:
            self.put("%dH" % len(values), *values)

    def sstr(self, s):
        b = s.encode("latin-1")
        self.u32(len(b))
        self.parts.append(b)

    def refs(self, values):
        self.u32(len(values))
        for v in values:
            self.i32(v)

    def data(self):
        return b"".join(self.parts)


# --- the blocks ---------------------------------------------------------------
def read_net(r, b):
    b["name"] = r.sstr()
    b["extra"] = r.refs()
    b["controller"] = r.i32()


def write_net(w, b):
    w.sstr(b.get("name", ""))
    w.refs(b.get("extra", []))
    w.i32(b.get("controller", -1))


def read_av(r, b):
    read_net(r, b)
    b["flags"] = r.u16()
    b["translation"] = r.vec3()
    b["rotation"] = r.floats(9)
    b["scale"] = r.f32()
    b["properties"] = r.refs()
    b["collision"] = r.i32()


def write_av(w, b):
    write_net(w, b)
    w.u16(b.get("flags", 0x0C))
    w.vec3(b.get("translation", (0.0, 0.0, 0.0)))
    w.floats(b.get("rotation", (1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0)))
    w.f32(b.get("scale", 1.0))
    w.refs(b.get("properties", []))
    w.i32(b.get("collision", -1))


def read_node(r, b):
    read_av(r, b)
    b["children"] = r.refs()
    b["effects"] = r.refs()


def write_node(w, b):
    write_av(w, b)
    w.refs(b.get("children", []))
    w.refs(b.get("effects", []))


def read_geometry(r, b):
    read_av(r, b)
    b["data"] = r.i32()
    b["skin"] = r.i32()
    b["has_shader"] = r.u8()
    if b["has_shader"]:
        b["shader_name"] = r.sstr()
        b["shader_extra"] = r.i32()


def write_geometry(w, b):
    write_av(w, b)
    w.i32(b.get("data", -1))
    w.i32(b.get("skin", -1))
    w.u8(1 if b.get("has_shader") else 0)
    if b.get("has_shader"):
        w.sstr(b["shader_name"])
        w.i32(b.get("shader_extra", -1))


def read_geometry_data(r, b):
    b["group_id"] = r.i32() if r.version >= 0x0A010072 else 0
    n = b["num_vertices"] = r.u16()
    b["keep_flags"] = r.u8()
    b["compress_flags"] = r.u8()
    b["has_vertices"] = r.u8()
    b["vertices"] = [r.vec3() for _ in range(n)] if b["has_vertices"] else []
    vf = b["vector_flags"] = r.u16()
    b["has_normals"] = r.u8()
    b["normals"] = [r.vec3() for _ in range(n)] if b["has_normals"] else []
    if b["has_normals"] and vf & 0x1000:
        b["tangents"] = [r.vec3() for _ in range(n)]
        b["bitangents"] = [r.vec3() for _ in range(n)]
    b["center"] = r.vec3()
    b["radius"] = r.f32()
    b["has_colors"] = r.u8()
    b["colors"] = [r.floats(4) for _ in range(n)] if b["has_colors"] else []
    b["uv_sets"] = [[r.floats(2) for _ in range(n)] for _ in range(vf & 63)] if b["has_vertices"] else []
    b["consistency"] = r.u16()
    b["additional"] = r.i32() if r.version >= 0x14000004 else -1
    b["num_triangles"] = r.u16()


def write_geometry_data(w, b):
    vertices = b["vertices"]
    n = len(vertices)
    uv_sets = b.get("uv_sets", [])
    normals = b.get("normals", [])
    colors = b.get("colors", [])
    w.i32(b.get("group_id", 0))
    w.u16(n)
    w.u8(b.get("keep_flags", 0))
    w.u8(b.get("compress_flags", 0))
    w.u8(1)
    for v in vertices:
        w.vec3(v)
    w.u16((b.get("vector_flags", 0) & ~63) | len(uv_sets))
    w.u8(1 if normals else 0)
    for v in normals:
        w.vec3(v)
    w.vec3(b["center"])
    w.f32(b["radius"])
    w.u8(1 if colors else 0)
    for c in colors:
        w.floats(c)
    for uvs in uv_sets:
        for uv in uvs:
            w.floats(uv)
    w.u16(b.get("consistency", 0))
    w.i32(b.get("additional", -1))
    w.u16(b["num_triangles"])


def read_tri_shape_data(r, b):
    read_geometry_data(r, b)
    b["num_triangle_points"] = r.u32()
    b["has_triangles"] = r.u8()
    b["triangles"] = [r.u16s(3) for _ in range(b["num_triangles"])] if b["has_triangles"] else []
    groups = r.u16()
    b["match_groups"] = [list(r.u16s(r.u16())) for _ in range(groups)]


def write_tri_shape_data(w, b):
    b = dict(b, num_triangles=len(b["triangles"]))
    write_geometry_data(w, b)
    w.u32(3 * len(b["triangles"]))
    w.u8(1)
    for t in b["triangles"]:
        w.u16s(t)
    groups = b.get("match_groups", [])
    w.u16(len(groups))
    for g in groups:
        w.u16(len(g))
        w.u16s(g)


def read_tri_strips_data(r, b):
    read_geometry_data(r, b)
    strips = r.u16()
    lengths = r.u16s(strips)
    b["has_points"] = r.u8()
    b["strips"] = [list(r.u16s(n)) for n in lengths] if b["has_points"] else []


def read_skin_instance(r, b):
    b["data"] = r.i32()
    b["partition"] = r.i32()
    b["skeleton_root"] = r.i32()
    b["bones"] = r.refs()


def write_skin_instance(w, b):
    w.i32(b["data"])
    w.i32(b["partition"])
    w.i32(b["skeleton_root"])
    w.refs(b["bones"])


def read_transform(r):
    return {"rotation": r.floats(9), "translation": r.vec3(), "scale": r.f32()}


def write_transform(w, t):
    w.floats(t.get("rotation", (1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0)))
    w.vec3(t.get("translation", (0.0, 0.0, 0.0)))
    w.f32(t.get("scale", 1.0))


def read_skin_data(r, b):
    b["skin_transform"] = read_transform(r)
    count = r.u32()
    b["has_weights"] = r.u8()
    bones = []
    for _ in range(count):
        bone = {"transform": read_transform(r), "sphere_center": r.vec3(), "sphere_radius": r.f32()}
        n = r.u16()
        bone["weights"] = [(r.u16(), r.f32()) for _ in range(n)] if b["has_weights"] == 1 else []
        bones.append(bone)
    b["bones"] = bones


def write_skin_data(w, b):
    write_transform(w, b.get("skin_transform", {}))
    w.u32(len(b["bones"]))
    w.u8(1)
    for bone in b["bones"]:
        write_transform(w, bone["transform"])
        w.vec3(bone["sphere_center"])
        w.f32(bone["sphere_radius"])
        w.u16(len(bone["weights"]))
        for index, weight in bone["weights"]:
            w.u16(index)
            w.f32(weight)


def read_skin_partition(r, b):
    parts = []
    for _ in range(r.u32()):
        p = {}
        nv = r.u16()
        nt = r.u16()
        nb = r.u16()
        ns = r.u16()
        per = p["weights_per_vertex"] = r.u16()
        p["bones"] = list(r.u16s(nb))
        p["vertex_map"] = list(r.u16s(nv)) if r.u8() else []
        p["weights"] = [r.floats(per) for _ in range(nv)] if r.u8() == 1 else []
        lengths = r.u16s(ns)
        has_faces = r.u8()
        p["strips"] = [list(r.u16s(n)) for n in lengths] if has_faces and ns else []
        p["triangles"] = [r.u16s(3) for _ in range(nt)] if has_faces and not ns else []
        p["bone_indices"] = [r.take("%dB" % per) for _ in range(nv)] if r.u8() else []
        p["num_vertices"] = nv
        parts.append(p)
    b["partitions"] = parts


def write_skin_partition(w, b):
    w.u32(len(b["partitions"]))
    for p in b["partitions"]:
        per = p["weights_per_vertex"]
        w.u16(len(p["vertex_map"]))
        w.u16(len(p["triangles"]))
        w.u16(len(p["bones"]))
        w.u16(0)
        w.u16(per)
        w.u16s(p["bones"])
        w.u8(1)
        w.u16s(p["vertex_map"])
        w.u8(1)
        for ws in p["weights"]:
            w.floats(ws)
        w.u8(1)
        for t in p["triangles"]:
            w.u16s(t)
        w.u8(1)
        for idx in p["bone_indices"]:
            w.put("%dB" % per, *idx)


def read_material(r, b):
    read_net(r, b)
    for key in ("ambient", "diffuse", "specular", "emissive"):
        b[key] = r.floats(3)
    b["glossiness"] = r.f32()
    b["alpha"] = r.f32()


def write_material(w, b):
    write_net(w, b)
    for key in ("ambient", "diffuse", "specular", "emissive"):
        w.floats(b[key])
    w.f32(b["glossiness"])
    w.f32(b["alpha"])


def read_tex_desc(r):
    t = {"source": r.i32(), "clamp": r.u32(), "filter": r.u32(), "uv_set": r.u32()}
    t["has_transform"] = r.u8()
    if t["has_transform"]:
        t["transform"] = r.floats(5) + (r.u32(),) + r.floats(2)
    return t


def write_tex_desc(w, t):
    w.i32(t["source"])
    w.u32(t.get("clamp", 3))
    w.u32(t.get("filter", 2))
    w.u32(t.get("uv_set", 0))
    w.u8(0)


TEX_SLOTS = ("base", "dark", "detail", "gloss", "glow", "bump", "decal0", "decal1", "decal2", "decal3")


def read_texturing(r, b):
    read_net(r, b)
    b["apply_mode"] = r.u32()
    count = b["texture_count"] = r.u32()
    for i, slot in enumerate(TEX_SLOTS):
        if i >= 5 and count <= i:
            break
        if r.u8():
            b[slot] = read_tex_desc(r)
            if slot == "bump":
                b["bump_extra"] = r.floats(6)
    shader = r.u32()
    b["shader_textures"] = []
    for _ in range(shader):
        has = r.u8()
        b["shader_textures"].append((read_tex_desc(r) if has else None, r.u32()))


def write_texturing(w, b):
    write_net(w, b)
    w.u32(b.get("apply_mode", 2))
    count = b.get("texture_count", 7)
    w.u32(count)
    for i, slot in enumerate(TEX_SLOTS):
        if i >= 5 and count <= i:
            break
        if slot in b:
            if slot == "bump":
                raise ValueError("a bump map is not written")
            w.u8(1)
            write_tex_desc(w, b[slot])
        else:
            w.u8(0)
    w.u32(0)


def read_source_texture(r, b):
    read_net(r, b)
    b["use_external"] = r.u8()
    b["file_name"] = r.sstr()
    b["link"] = r.i32()
    b["format_prefs"] = r.take("3I")
    b["is_static"] = r.u8()
    b["direct_render"] = r.u8()


def write_source_texture(w, b):
    write_net(w, b)
    w.u8(1)
    w.sstr(b["file_name"])
    w.i32(-1)
    w.put("3I", *b.get("format_prefs", (6, 2, 3)))
    w.u8(b.get("is_static", 1))
    w.u8(b.get("direct_render", 1))


def read_string_extra(r, b):
    b["name"] = r.sstr()
    b["string"] = r.sstr()


def write_string_extra(w, b):
    w.sstr(b["name"])
    w.sstr(b["string"])


def read_binary_extra(r, b):
    b["name"] = r.sstr()
    n = r.u32()
    b["bytes"] = r.d[r.at:r.at + n]
    r.at += n


def write_binary_extra(w, b):
    w.sstr(b["name"])
    w.u32(len(b["bytes"]))
    w.parts.append(bytes(b["bytes"]))


def read_geom_morpher(r, b):
    b["next"] = r.i32()
    b["flags"] = r.u16()
    b["frequency"], b["phase"], b["start"], b["stop"] = r.floats(4)
    b["target"] = r.i32()
    if 0x0A010068 <= r.version <= 0x0A01006C:
        b["manager_controlled"] = r.u8()
    b["extra_flags"] = r.u16()
    b["data"] = r.i32()
    b["always_update"] = r.u8()
    b["interpolators"] = r.refs()
    b["unknown_ints"] = [r.u32() for _ in range(r.u32())] if r.version >= 0x0A020000 else []


def read_morph_data(r, b):
    count = r.u32()
    n = r.u32()
    b["relative"] = r.u8()
    legacy = 0x0A010068 <= r.version <= 0x14010002 and r.user_version_2 < 10
    b["morphs"] = []
    for _ in range(count):
        m = {"name": r.sstr()}
        if legacy:
            m["legacy_weight"] = r.f32()
        m["vectors"] = [r.vec3() for _ in range(n)]
        b["morphs"].append(m)


READERS = {
    "NiGeomMorpherController": read_geom_morpher,
    "NiMorphData": read_morph_data,
    "NiNode": read_node,
    "NiTriShape": read_geometry,
    "NiTriStrips": read_geometry,
    "NiTriShapeData": read_tri_shape_data,
    "NiTriStripsData": read_tri_strips_data,
    "NiSkinInstance": read_skin_instance,
    "NiSkinData": read_skin_data,
    "NiSkinPartition": read_skin_partition,
    "NiMaterialProperty": read_material,
    "NiTexturingProperty": read_texturing,
    "NiSourceTexture": read_source_texture,
    "NiStringExtraData": read_string_extra,
    "NiBinaryExtraData": read_binary_extra,
}

WRITERS = {
    "NiNode": write_node,
    "NiTriShape": write_geometry,
    "NiTriShapeData": write_tri_shape_data,
    "NiSkinInstance": write_skin_instance,
    "NiSkinData": write_skin_data,
    "NiSkinPartition": write_skin_partition,
    "NiMaterialProperty": write_material,
    "NiTexturingProperty": write_texturing,
    "NiSourceTexture": write_source_texture,
    "NiStringExtraData": write_string_extra,
    "NiBinaryExtraData": write_binary_extra,
}


# --- the file -----------------------------------------------------------------
def read_header(data):
    line_end = data.index(b"\n")
    r = Reader(data, line_end + 1)
    h = {"line": data[:line_end].decode("latin-1"), "version": r.u32()}
    r.version = h["version"]
    if h["version"] not in NIF_VERSIONS and h["version"] not in READ_ONLY_VERSIONS:
        raise ValueError("version %08X is not one this reader knows" % h["version"])
    h["endian"] = r.u8() if h["version"] >= 0x14000003 else 1
    h["user_version"] = r.u32()
    num_blocks = r.u32()
    h["user_version_2"] = r.user_version_2 = r.u32()
    h["export"] = []
    for _ in range(3):
        n = r.u8()
        h["export"].append(data[r.at:r.at + n].rstrip(b"\0").decode("latin-1"))
        r.at += n
    types = [r.sstr() for _ in range(r.u16())]
    h["block_types"] = [types[i] for i in r.u16s(num_blocks)]
    groups = r.u32()
    r.at += 4 * groups
    return h, r


def read_nif(data, stop_at_unknown=False):
    """The header, the blocks read in order and the roots. With
    stop_at_unknown the blocks end at the first type this reader does not
    know (and the roots are None); else such a type is an error."""
    h, r = read_header(data)
    blocks = []
    for kind in h["block_types"]:
        if kind not in READERS:
            if stop_at_unknown:
                return h, blocks, None
            raise ValueError("block type %s is not one this reader knows" % kind)
        if h["version"] <= 0x0A01006A:
            r.at += 4  # files up to 10.1.0.106 put a zero uint before each block (seen in bridle.nif)
        b = {"type": kind, "offset": r.at}
        READERS[kind](r, b)
        blocks.append(b)
    roots = r.refs()
    if r.at != len(data):
        raise ValueError("%d bytes after the footer" % (len(data) - r.at))
    return h, blocks, roots


def read_last_block(data, kind, earliest):
    """The file's last block, of `kind`, found by trying each start from
    `earliest` on: the one whose read ends exactly at the footer. For a file
    whose earlier blocks this reader does not know."""
    h, _ = read_header(data)
    roots_at = len(data) - 8  # one root
    for start in range(earliest, roots_at):
        r = Reader(data, start, h["version"])
        b = {"type": kind, "offset": start}
        try:
            READERS[kind](r, b)
        except (struct.error, ValueError, UnicodeDecodeError, MemoryError, OverflowError):
            continue
        if r.at == roots_at and struct.unpack_from("<I", data, roots_at)[0] == 1:
            return b
    raise ValueError("no %s ends at the footer" % kind)


def write_nif(blocks, roots, version=0x14000004, export=("OBVR", "", "")):
    w = Writer()
    w.parts.append(("Gamebryo File Format, Version %s\n" % NIF_VERSIONS[version]).encode("latin-1"))
    w.u32(version)
    w.u8(1)
    w.u32(11)
    w.u32(len(blocks))
    w.u32(11)
    for s in export:
        b = s.encode("latin-1") + b"\0"
        w.u8(len(b))
        w.parts.append(b)
    types = []
    for b in blocks:
        if b["type"] not in types:
            types.append(b["type"])
    w.u16(len(types))
    for t in types:
        w.sstr(t)
    w.u16s(types.index(b["type"]) for b in blocks)
    w.u32(0)
    for b in blocks:
        WRITERS[b["type"]](w, b)
    w.refs(roots)
    return w.data()
