#!/usr/bin/env python3
"""Original procedural loot effects; FO4 NIF serialization adapted from sibling Loot Shine tools by jwvdqx. No game or Borderlands assets are redistributed."""

import os
import math
import struct
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX_OUT = os.path.join(ROOT, "res", "textures", "Effects", "LootBeams")
NIF_OUT = os.path.join(ROOT, "res", "meshes", "Effects", "LootBeams")
MAT_OUT = os.path.join(ROOT, "res", "materials", "Effects", "LootBeams")
STYLES = [
    ((0.92, 0.94, 1), 140, 2.5, 8),
    ((0.20, 1, 0.20), 150, 2.6, 9),
    ((0.18, 0.45, 1), 160, 2.7, 10),
    ((0.67, 0.24, 1), 170, 2.8, 11),
    ((1, 0.49, 0.08), 180, 3.0, 12),
    ((0.18, 1, 0.86), 180, 3.0, 12),
]
CORE_ALPHA = (0.38, 0.40, 0.42, 0.44, 0.46, 0.46)
GLOW_ALPHA = (0.055, 0.06, 0.065, 0.07, 0.08, 0.08)
GLOW_WIDTH = 2.4
STYLES = [(c, h * 0.75, w * 0.90, halo) for c, h, w, halo in STYLES]
PALETTES = [
    ["F2F2F2", "56B4E9", "E69F00", "0072B2", "F0E442"],
    ["F2F2F2", "56B4E9", "E69F00", "CC79A7", "F0E442"],
    ["F2F2F2", "009E73", "E69F00", "D55E00", "CC79A7"],
]
for palette in PALETTES:
    for tier, hexcolor in enumerate(palette):
        c = tuple(int(hexcolor[i : i + 2], 16) / 255 for i in (0, 2, 4))
        _, h, w, halo = STYLES[tier]
        STYLES.append((c, h, w, halo))
CORE_ALPHA = CORE_ALPHA + CORE_ALPHA[:5] * len(PALETTES)
GLOW_ALPHA = GLOW_ALPHA + GLOW_ALPHA[:5] * len(PALETTES)
# Seraph, pearlescent, objective, healing, chem. Preserve all original mesh indices.
for rgb, h, w, halo in [
    ("FF9AB8", 190, 3.1, 13),
    ("00FFFF", 205, 3.2, 14),
    ("00FFFF", 160, 2.7, 10),
    ("CF4747", 135, 2.5, 8),
    ("A41028", 135, 2.5, 8),
]:
    STYLES.append((tuple(v / 255 for v in bytes.fromhex(rgb)), h * 0.75, w * 0.90, halo))
CORE_ALPHA += (0.46, 0.46, 0.46, 0.42, 0.46)
GLOW_ALPHA += (0.08, 0.08, 0.08, 0.065, 0.08)
assert len(STYLES) == len(CORE_ALPHA) == len(GLOW_ALPHA) == 26


def write_dds(path, levels):
    """Uncompressed 32-bit A8R8G8B8 DDS with a full mip chain. levels: list of RGBA images."""
    w, h = levels[0].size
    DDSD_CAPS, DDSD_HEIGHT, DDSD_WIDTH, DDSD_PITCH, DDSD_PIXELFORMAT, DDSD_MIPMAPCOUNT = (
        0x1,
        0x2,
        0x4,
        0x8,
        0x1000,
        0x20000,
    )
    DDPF_ALPHAPIXELS, DDPF_RGB = 0x1, 0x40
    DDSCAPS_COMPLEX, DDSCAPS_TEXTURE, DDSCAPS_MIPMAP = 0x8, 0x1000, 0x400000
    header = struct.pack(
        "<4sIIIIIII44sIIIIIIIIIIIII",
        b"DDS ",
        124,
        DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_MIPMAPCOUNT,
        h,
        w,
        w * 4,
        0,
        len(levels),
        b"\0" * 44,
        32,
        DDPF_RGB | DDPF_ALPHAPIXELS,
        0,
        32,
        0x00FF0000,
        0x0000FF00,
        0x000000FF,
        0xFF000000,
        DDSCAPS_COMPLEX | DDSCAPS_TEXTURE | DDSCAPS_MIPMAP,
        0,
        0,
        0,
        0,
    )
    assert len(header) == 128
    with open(path, "wb") as f:
        f.write(header)
        for im in levels:
            r, g, b, a = im.split()
            f.write(Image.merge("RGBA", (b, g, r, a)).tobytes())  # BGRA in memory = A8R8G8B8


class Out:
    def __init__(self):
        self.b = bytearray()

    def u8(self, v):
        self.b += struct.pack("<B", v)

    def u16(self, v):
        self.b += struct.pack("<H", v)

    def u32(self, v):
        self.b += struct.pack("<I", v)

    def i32(self, v):
        self.b += struct.pack("<i", v)

    def u64(self, v):
        self.b += struct.pack("<Q", v)

    def f32(self, *v):
        self.b += struct.pack("<%df" % len(v), *v)

    def half(self, v):
        self.b += struct.pack("<e", v)

    def sized(self, s):  # SizedString: uint32 length, no terminator
        data = s.encode("ascii")
        self.u32(len(data))
        self.b += data

    def export(self, s):  # ExportString: byte length including the terminator
        data = s.encode("ascii") + b"\0"
        self.u8(len(data))
        self.b += data


IDENTITY = (1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0)
AV_FLAGS = 14  # the usual Fallout 4 value for nodes and shapes

# Fallout 4 shader flags
SF1_SOFT_EFFECT = 1 << 30
SF1_ZBUFFER_TEST = 1 << 31
SF2_DOUBLE_SIDED = 1 << 4
SF2_VERTEX_COLORS = 1 << 5

# Vertex format: half precision position, UV, normal, tangent, colour (24 bytes)
VF_VERTEX, VF_UV, VF_NORMAL, VF_TANGENT, VF_COLORS = 0x1, 0x2, 0x8, 0x10, 0x20
VA_TEXCOORD0, VA_NORMAL, VA_BINORMAL, VA_COLOR = 1, 3, 4, 5


def vertex_desc():
    offsets = {VA_TEXCOORD0: 8, VA_NORMAL: 12, VA_BINORMAL: 16, VA_COLOR: 20}
    size = 24
    desc = size >> 2
    for attr, off in offsets.items():
        desc |= (off >> 2) << (4 * attr + 4)
    desc |= (VF_VERTEX | VF_UV | VF_NORMAL | VF_TANGENT | VF_COLORS) << 44
    return desc, size


def unorm8(x):
    return int(round((x + 1.0) / 2.0 * 255.0))


def net(o, name_index):
    """NiObjectNET: name, no extra data, no controller."""
    o.i32(name_index)
    o.u32(0)
    o.i32(-1)


def block_node(name_index, children):
    o = Out()
    net(o, name_index)
    o.u32(AV_FLAGS)
    o.f32(0.0, 0.0, 0.0)
    o.f32(*IDENTITY)
    o.f32(1.0)
    o.i32(-1)  # collision
    o.u32(len(children))
    for c in children:
        o.i32(c)
    # stream 130: no effects list
    return bytes(o.b)


def column_geometry(kind, height, width):
    """Three double-sided vertical cards in one shape, no tube or caps.
    Core/outer glow share an azimuth; each card has independent UVs.
    """
    r = width * (1 if kind == "Column" else GLOW_WIDTH)
    verts = []
    tris = []
    basis = []
    for degrees in (0, 60, 120):
        angle = math.radians(degrees)
        c, s = math.cos(angle), math.sin(angle)
        k = len(verts)
        verts.extend(
            [
                ((-r * c, -r * s, height), (0, 0)),
                ((r * c, r * s, height), (1, 0)),
                ((r * c, r * s, 0), (1, 1)),
                ((-r * c, -r * s, 0), (0, 1)),
            ]
        )
        basis.extend([((-s, c, 0.0), (c, s, 0.0), (0.0, 0.0, -1.0))] * 4)
        tris.extend([(k, k + 1, k + 2), (k, k + 2, k + 3)])
    # Check actual coverage, not merely angles. At least one card retains
    # >= cos(30 degrees) of its face-on width for every viewing azimuth.
    for i in range(360):
        angle = math.radians(i)
        widths = []
        for j in range(3):
            coords = [x * math.cos(angle) + y * math.sin(angle) for (x, y, z), uv in verts[4 * j : 4 * j + 4]]
            widths.append(max(coords) - min(coords))
        assert max(widths) >= 2 * r * 0.865
    assert len(verts) == 12 and len(tris) == 6
    return verts, tris, basis


def block_trishape(name_index, shader, alpha, kind, height, width, halo):
    o = Out()
    net(o, name_index)
    o.u32(AV_FLAGS)
    o.f32(0.0, 0.0, 0.0)
    o.f32(*IDENTITY)
    o.f32(1.0)
    o.i32(-1)  # collision
    o.f32(
        0.0,
        0.0,
        height / 2 if kind in ("Beam", "Cross", "Diagonal0", "Diagonal1", "Column", "Aura") else 0.0,
        math.hypot(height / 2, width * (GLOW_WIDTH if kind == "Aura" else 1))
        if kind in ("Beam", "Cross", "Diagonal0", "Diagonal1", "Column", "Aura")
        else math.sqrt(2) * halo
        if kind == "Halo"
        else 2.0,
    )  # bounding sphere
    o.i32(-1)  # skin
    o.i32(shader)
    o.i32(alpha)
    desc, vsize = vertex_desc()
    o.u64(desc)
    # unit quad in the XZ plane facing +Y; v runs down the card
    verts = [((-1, 0, 1), (0, 0)), ((1, 0, 1), (1, 0)), ((1, 0, -1), (1, 1)), ((-1, 0, -1), (0, 1))]
    if kind == "Beam":
        verts = [
            ((-width, 0, height), (0, 0)),
            ((width, 0, height), (1, 0)),
            ((width, 0, 0), (1, 1)),
            ((-width, 0, 0), (0, 1)),
        ]
    elif kind == "Cross":
        verts = [
            ((0, -width, height), (0, 0)),
            ((0, width, height), (1, 0)),
            ((0, width, 0), (1, 1)),
            ((0, -width, 0), (0, 1)),
        ]
    elif kind.startswith("Diagonal"):
        x = width / math.sqrt(2)
        y = x if kind == "Diagonal0" else -x
        verts = [
            ((-x, -y, height), (0, 0)),
            ((x, y, height), (1, 0)),
            ((x, y, 0), (1, 1)),
            ((-x, -y, 0), (0, 1)),
        ]
    elif kind == "Halo":
        verts = [
            ((-halo, -halo, 0), (0, 0)),
            ((halo, -halo, 0), (1, 0)),
            ((halo, halo, 0), (1, 1)),
            ((-halo, halo, 0), (0, 1)),
        ]
    tris = [(0, 1, 2), (0, 2, 3)]
    radial = kind in ("Column", "Aura")
    if radial:
        verts, tris, basis = column_geometry(kind, height, width)
    o.u32(len(tris))
    o.u16(len(verts))
    o.u32(vsize * len(verts) + 6 * len(tris))
    normal, tangent, bitangent = (0.0, 1.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, -1.0)
    if kind == "Cross":
        normal, tangent = (-1.0, 0.0, 0.0), (0.0, 1.0, 0.0)
    if kind.startswith("Diagonal"):
        sign = 1 if kind == "Diagonal0" else -1
        q = 1 / math.sqrt(2)
        normal, tangent = (-sign * q, q, 0.0), (q, sign * q, 0.0)
    if kind == "Halo":
        normal, tangent, bitangent = (0.0, 0.0, 1.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)
    for index, ((x, y, z), (u, v)) in enumerate(verts):
        if radial:
            normal, tangent, bitangent = basis[index]
        o.half(x)
        o.half(y)
        o.half(z)
        o.half(bitangent[0])
        o.half(u)
        o.half(v)
        o.u8(unorm8(normal[0]))
        o.u8(unorm8(normal[1]))
        o.u8(unorm8(normal[2]))
        o.u8(unorm8(bitangent[1]))
        o.u8(unorm8(tangent[0]))
        o.u8(unorm8(tangent[1]))
        o.u8(unorm8(tangent[2]))
        o.u8(unorm8(bitangent[2]))
        o.u8(255)
        o.u8(255)
        o.u8(255)
        o.u8(255)
    for a, b, c in tris:
        o.u16(a)
        o.u16(b)
        o.u16(c)
    return bytes(o.b)


def block_effect_shader(texture, depth_tested, soft_depth, color, strength, material_index):
    o = Out()
    net(o, material_index)
    o.u32((SF1_ZBUFFER_TEST | (1 << 3)) if depth_tested else (1 << 3))
    o.u32(SF2_DOUBLE_SIDED | SF2_VERTEX_COLORS)
    o.f32(0.0, 0.0)  # UV offset
    o.f32(1.0, 1.0)  # UV scale
    o.sized("textures\\Effects\\LootBeams\\%s.dds" % texture)
    o.u8(0)  # texture clamp mode: clamp S, clamp T
    o.u8(0)  # lighting influence: none, the glint makes its own light
    o.u8(0)  # env map min LOD
    o.u8(0)  # unused
    o.f32(1.0, 1.0, 0.0, 0.0)  # falloff start/stop angle, start/stop opacity (unused)
    o.f32(*color, 1.0)
    o.f32(strength)
    o.f32(soft_depth)  # soft falloff depth: fades where the card meets geometry instead of a hard cut
    o.sized("")  # greyscale
    o.sized("")  # env map
    o.sized("")  # normal
    o.sized("")  # env mask
    o.f32(1.0)  # env map scale
    return bytes(o.b)


def block_alpha(opaque=False, standard=False):
    o = Out()
    net(o, -1)
    o.u16(0 if opaque else 0x10ED if standard else 0x100D)  # blend on, src = SRC_ALPHA, dst = ONE (additive)
    o.u8(0)
    return bytes(o.b)


def build_nif(tier, placed=False):
    color, height, width, halo = STYLES[tier]
    CARDS = [
        ("Beam", "Beam", True, 0.0),
        ("Cross", "Beam", True, 0.0),
        ("Halo", "Halo", True, 0.0),
        ("Mote0", "Mote", True, 0.0),
        ("Mote1", "Mote", True, 0.0),
        ("Mote2", "Mote", True, 0.0),
    ]
    probe = placed and tier == 5
    if placed:
        CARDS = [
            ("Column", "Column", True, 0.0),
            ("Aura", "Aura", True, 0.0),
            ("Halo", "Halo", True, 0.0),
            ("Mote0", "Mote", True, 0.0),
            ("Mote1", "Mote", True, 0.0),
        ]
    if probe:
        CARDS = [("Beam", "Beam", True, 0.0), ("Cross", "Beam", True, 0.0)]
    strings = ["LootBeam"] + [c[0] for c in CARDS]
    material_indices = []
    for name, tex, _, _ in CARDS:
        matname = f"Tier{tier}_{tex}.bgem" if name != "Cross" else f"Tier{tier}_Cross.bgem"
        if probe:
            matname = "Probe.bgem"
        path = "materials\\Effects\\LootBeams\\" + matname
        if path not in strings:
            strings.append(path)
        material_indices.append(strings.index(path))
    blocks = []  # (type, data)
    children = []
    for i in range(len(CARDS)):
        children.append(1 + i * 3)
    blocks.append(("BSFadeNode" if placed else "NiNode", block_node(0, children)))
    for i, (name, tex, tested, soft) in enumerate(CARDS):
        base = 1 + i * 3
        blocks.append(("BSTriShape", block_trishape(1 + i, base + 1, base + 2, name, height, width, halo)))
        blocks.append(
            (
                "BSEffectShaderProperty",
                block_effect_shader(
                    f"Tier{tier}_{tex}", tested, soft, (1.0, 1.0, 1.0), 1.0, material_indices[i]
                ),
            )
        )
        blocks.append(("NiAlphaProperty", block_alpha(probe, name in ("Beam", "Cross", "Column"))))

    types = []
    for t, _ in blocks:
        if t not in types:
            types.append(t)

    o = Out()
    o.b += b"Gamebryo File Format, Version 20.2.0.7\n"
    o.u32(0x14020007)
    o.u8(1)  # little endian
    o.u32(12)  # user version
    o.u32(len(blocks))
    o.u32(130)  # stream (Fallout 4)
    o.export("LootBeams")  # author
    o.export("")  # process script
    o.export("")  # export script
    o.export("")  # max filepath (stream 130)
    o.u16(len(types))
    for t in types:
        o.sized(t)
    for t, _ in blocks:
        o.u16(types.index(t))
    for _, d in blocks:
        o.u32(len(d))
    o.u32(len(strings))
    o.u32(max(len(s) for s in strings))
    for s in strings:
        o.sized(s)
    o.u32(0)  # groups
    for _, d in blocks:
        o.b += d
    o.u32(1)  # roots
    o.i32(0)
    return bytes(o.b)


class In:
    def __init__(self, data):
        self.d, self.p = data, 0

    def take(self, fmt):
        v = struct.unpack_from("<" + fmt, self.d, self.p)
        self.p += struct.calcsize("<" + fmt)
        return v if len(v) > 1 else v[0]

    def sized(self):
        n = self.take("I")
        s = self.d[self.p : self.p + n].decode("ascii")
        self.p += n
        return s

    def export(self):
        n = self.take("B")
        s = self.d[self.p : self.p + n]
        self.p += n
        assert s.endswith(b"\0"), "export string without terminator"
        return s[:-1].decode("ascii")


def check_nif(data):
    """Parses the file field by field and checks every block ends exactly where its size says."""
    r = In(data)
    line_end = data.index(b"\n")
    assert data[:line_end] == b"Gamebryo File Format, Version 20.2.0.7"
    r.p = line_end + 1
    assert r.take("I") == 0x14020007 and r.take("B") == 1 and r.take("I") == 12
    nblocks = r.take("I")
    assert r.take("I") == 130
    for _ in range(4):
        r.export()
    types = [r.sized() for _ in range(r.take("H"))]
    idx = [r.take("H") for _ in range(nblocks)]
    sizes = [r.take("I") for _ in range(nblocks)]
    nstr = r.take("I")
    r.take("I")
    strings = [r.sized() for _ in range(nstr)]
    assert r.take("I") == 0
    report = []
    for b in range(nblocks):
        t = types[idx[b]]
        start = r.p
        name = r.take("i")
        assert r.take("I") == 0 and r.take("i") == -1
        label = strings[name] if name >= 0 else ""
        if t in ("NiNode", "BSFadeNode"):
            r.take("I")
            r.take("3f")
            r.take("9f")
            r.take("f")
            r.take("i")
            kids = [r.take("i") for _ in range(r.take("I"))]
            assert all(0 < k < nblocks and types[idx[k]] == "BSTriShape" for k in kids)
            report.append("%d NiNode %r children %s" % (b, label, kids))
        elif t == "BSTriShape":
            r.take("I")
            r.take("3f")
            r.take("9f")
            r.take("f")
            r.take("i")
            r.take("4f")
            assert r.take("i") == -1
            shader, alpha = r.take("i"), r.take("i")
            assert types[idx[shader]] == "BSEffectShaderProperty" and types[idx[alpha]] == "NiAlphaProperty"
            desc = r.take("Q")
            ntri, nvert, dsize = r.take("I"), r.take("H"), r.take("I")
            vsize = (desc & 0xF) * 4
            assert dsize == vsize * nvert + 6 * ntri
            uvs = []
            for _ in range(nvert):
                x, y, z, _bx = r.take("4e")
                u, v = r.take("2e")
                uvs.append((x, y, z, u, v))
                r.take("8B")
                r.take("4B")
            tris = [r.take("3H") for _ in range(ntri)]
            assert all(max(t3) < nvert for t3 in tris)
            report.append("%d BSTriShape %r verts %s tris %s desc %#x" % (b, label, uvs, tris, desc))
        elif t == "BSEffectShaderProperty":
            f1, f2 = r.take("I"), r.take("I")
            r.take("2f")
            r.take("2f")
            tex = r.sized()
            r.take("4B")
            r.take("4f")
            color, scale, soft = r.take("4f"), r.take("f"), r.take("f")
            extra = [r.sized() for _ in range(4)]
            r.take("f")
            assert not any(extra)
            assert os.path.isfile(os.path.join(ROOT, "res", tex.replace("\\", os.sep))), tex
            assert label.lower().endswith(".bgem") and os.path.isfile(
                os.path.join(ROOT, "res", label.replace("\\", os.sep))
            ), label
            report.append(
                "%d BSEffectShaderProperty flags %#x/%#x %s colour %s x%g soft %g"
                % (b, f1, f2, tex, color, scale, soft)
            )
        elif t == "NiAlphaProperty":
            report.append("%d NiAlphaProperty flags %#x threshold %d" % (b, r.take("H"), r.take("B")))
        else:
            raise AssertionError("unexpected block " + t)
        assert r.p - start == sizes[b], "%s: read %d bytes, header says %d" % (t, r.p - start, sizes[b])
    assert r.take("I") == 1 and r.take("i") == 0
    assert r.p == len(data), "trailing bytes"
    return report


def texture(tier, name, w, h):
    # Baked hue plus independent opacity. Standard blending for the beam
    # preserves saturation even against daylight; additive halo/motes are softer.
    color = STYLES[tier][0]
    im = Image.new("RGBA", (w, h))
    for y in range(h):
        for x in range(w):
            u = 2 * x / (w - 1) - 1
            v = y / (h - 1)
            if name == "Beam":
                # Narrow luminous spine, tapered envelope, no square borders.
                taper = 0.30 + 0.70 * v**0.55
                q = u / taper
                a = 0.88 * math.exp(-((q / 0.115) ** 2)) + 0.25 * math.exp(-((q / 0.36) ** 2))
                a *= v**0.55 * min(1.0, v * 9) * min(1.0, (1 - abs(u)) * 8)
                white = 0.25 * math.exp(-((q / 0.075) ** 2))
            elif name in ("Column", "Aura"):
                # z=0 at the weapon; hold constant width and brightness
                # until the upper third, then smoothly fade to zero.
                z = 1 - v
                t = max(0.0, min(1.0, (z - 0.58) / 0.42))
                vertical = (1 - t * t * (3 - 2 * t)) * (
                    0.86 + 0.14 * math.exp(-z * 7) + 0.04 * math.exp(-((z / 0.06) ** 2))
                )
                # A small alpha bump at the contact, not a broad opaque base.
                if name == "Column":
                    horizontal = math.exp(-((u / 0.42) ** 2)) * max(0.0, min(1.0, (1 - abs(u)) * 8))
                    a = CORE_ALPHA[tier] * vertical * horizontal
                    white = 0.18 * math.exp(-((u / 0.18) ** 2))
                else:
                    horizontal = math.exp(-((u / 0.52) ** 2)) * max(0.0, min(1.0, (1 - abs(u)) * 5))
                    a = GLOW_ALPHA[tier] * vertical * horizontal
                    white = 0.0
            else:
                r = math.hypot(u, 2 * v - 1)
                a = math.exp(-r * r * (8 if name == "Mote" else 4)) * max(0, 1 - r) ** 1.5
                a *= 0.55 if name == "Mote" else 0.48
                white = 0.18 * math.exp(-r * r * 15)
            if tier == 25:
                white *= 0.25  # Keep the chem spine dark red under additive lighting.
            rgb = tuple(round(255 * (c + (1 - c) * white)) for c in color)
            im.putpixel((x, y), (*rgb, round(255 * max(0, min(1, a)))))
    levels = []
    while True:
        levels.append(im)
        if im.size == (1, 1):
            break
        im = im.resize((max(1, im.width // 2), max(1, im.height // 2)), Image.Resampling.LANCZOS)
    path = os.path.join(TEX_OUT, f"Tier{tier}_{name}.dds")
    write_dds(path, levels)
    # Read actual DDS base-level pixel, not merely generator parameters.
    with open(path, "rb") as f:
        f.seek(128 + ((h * 3 // 4) * w + w // 2) * 4)
        b, g, r, alpha = f.read(4)
    if name in ("Beam", "Column") and (tier in (1, 2, 3, 4) or tier >= 21):
        assert max(r, g, b) - min(r, g, b) > 50 and alpha > 80
    if name in ("Column", "Aura"):
        # Check actual top mip alpha values at the center, edge and tip.
        peak = levels[0].getpixel((w // 2, h - 1))[3]
        assert levels[0].getpixel((w // 2, 0))[3] == 0
        assert all(levels[0].getpixel((0, y))[3] == 0 for y in range(h))
        assert (80 <= peak <= 125) if name == "Column" else (10 <= peak <= 22)
        assert abs(levels[0].getpixel((w // 2, h // 2))[3] - peak) < peak * 0.25


def write_bgem(tier, kind, texture_name, strength, opaque=False):
    """FO4 version-2 BGEM, checked against Material-Editor BaseMaterialFile.cs/BGEM.cs.
    Additive SRC_ALPHA/ONE, depth test on, depth write off, two-sided, no falloff,
    no environment or external scene lighting. The BGEM path is a NIF string-table entry.
    """

    def p(fmt, *args):
        return struct.pack("<" + fmt, *args)

    def string(s):
        b = s.encode("ascii") + b"\0"
        return p("I", len(b)) + b

    # 63-byte FO4 v2 material header.
    data = b"BGEM" + p("II5f", 2, 0, 0.0, 0.0, 1.0, 1.0, 1.0)
    blend = (0, 0, 0) if opaque else (1, 6, 7) if kind in ("Beam", "Cross", "Column") else (1, 6, 0)
    data += p("BII", *blend)
    data += p("BB", 0, 0)  # alpha threshold and test
    data += bytes(
        [0, 1, 0, 0, 0, 1, 0, 1, 0, 0]
    )  # zwrite,ztest,SSR,wetSSR,decal,two-sided,decalnofade,nonoccluder,refraction,refractionfalloff
    data += p("fBfB", 0.0, 0, 0.0, 0)
    assert len(data) == 63
    # Bethesda material texture paths are relative to the textures directory.
    data += string(f"Effects\\LootBeams\\Tier{tier}_{texture_name}.dds") + string("") * 4
    color = (1.0, 1.0, 1.0)
    data += bytes(6)  # blood, lighting, falloff, falloff color, palette alpha, soft
    data += p("3f6fBf", *color, strength, 1.0, 1.0, 1.0, 1.0, 0.0, 0, 0.0)
    assert len(data[-47:]) == 47  # v2 effect tail (6 booleans + 9 floats + byte + float)
    path = os.path.join(MAT_OUT, "Probe.bgem" if opaque else f"Tier{tier}_{kind}.bgem")
    with open(path, "wb") as f:
        f.write(data)
    # Independently walk all strings and assert exact tail length, fixed header and flags.
    cursor = 63
    for i in range(5):
        n = struct.unpack_from("<I", data, cursor)[0]
        cursor += 4
        assert n > 0 and data[cursor + n - 1] == 0
        if i == 0:
            tex = data[cursor : cursor + n - 1].decode("ascii")
            assert os.path.isfile(os.path.join(ROOT, "res", "textures", tex.replace("\\", os.sep)))
        cursor += n
    assert len(data) - cursor == 47 and data[:8] == b"BGEM" + p("I", 2)
    assert data[32:41] == p("BII", *blend)


def main():
    os.makedirs(TEX_OUT, exist_ok=True)
    os.makedirs(NIF_OUT, exist_ok=True)
    os.makedirs(MAT_OUT, exist_ok=True)
    for i in range(len(STYLES)):
        for name, w, h in [
            ("Beam", 128, 256),
            ("Halo", 128, 128),
            ("Mote", 32, 32),
            ("Column", 64, 256),
            ("Aura", 64, 256),
        ]:
            texture(i, name, w, h)
        for kind, tex, strength in [
            ("Beam", "Beam", 1.0),
            ("Cross", "Beam", 1.0),
            ("Halo", "Halo", 1.0),
            ("Mote", "Mote", 1.0),
            ("Column", "Column", 1.0),
            ("Aura", "Aura", 1.0),
        ]:
            write_bgem(i, kind, tex, strength)
        data = build_nif(i)
        check_nif(data)
        with open(os.path.join(NIF_OUT, f"Tier{i}.nif"), "wb") as out:
            out.write(data)
        if i == 5:
            write_bgem(i, "Probe", "Beam", 2.0, opaque=True)
        data = build_nif(i, placed=True)
        check_nif(data)
        with open(os.path.join(NIF_OUT, f"PlacedTier{i}.nif"), "wb") as out:
            out.write(data)
    for name in ("Beam", "Halo", "Mote", "Column", "Aura"):
        with open(os.path.join(TEX_OUT, f"Tier22_{name}.dds"), "rb") as pearl, open(
            os.path.join(TEX_OUT, f"Tier23_{name}.dds"), "rb"
        ) as objective:
            assert pearl.read() == objective.read()
    print(
        f"{len(STYLES) * 2} meshes, {len(STYLES) * 5} DDS textures and {len(STYLES) * 6 + 1} BGEMs generated and structurally checked"
    )


if __name__ == "__main__":
    main()
