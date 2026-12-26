#!/usr/bin/env python3
"""FO4 record serialization adapted from sibling Loot Shine light generator by jwvdqx."""

import os
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "res", "LootBeams.esp")

FORM_VERSION = 131  # Fallout 4
LIGHT, CELL, REF = 0x800, 0x801, 0x802
BEAM_BASE = 0x809
BEAM_REF = 0x810
SLOTS_PER_TIER = 8
MODEL_COUNT = 26
EXTRA_BASE = 0x840
EXTRA_REF = 0x850


def base_id(tier):
    # Keep the original 21 bases and all persistent references at their saved IDs.
    if tier >= 21:
        return 0x9A0 + tier - 21
    return BEAM_BASE + tier if tier < 6 else EXTRA_BASE + tier - 6


def ref_id(tier, slot):
    return (
        BEAM_REF + tier * SLOTS_PER_TIER + slot
        if tier < 6
        else EXTRA_REF + (tier - 6) * SLOTS_PER_TIER + slot
    )


LIGHT_COUNT = 64
EXTRA_LIGHT = 0x900


def light_base(i):
    return (0x800 if i == 0 else 0x803 + (i - 1) * 2) if i < 4 else EXTRA_LIGHT + (i - 4) * 2


def light_ref(i):
    return (0x802 if i == 0 else light_base(i) + 1) if i < 4 else light_base(i) + 1


ART_BASE = 0x980
NEXT_ID = max(ART_BASE + MODEL_COUNT, base_id(MODEL_COUNT - 1) + 1)
assert EXTRA_LIGHT + (LIGHT_COUNT - 4) * 2 <= ART_BASE
assert EXTRA_REF + (MODEL_COUNT - 6) * SLOTS_PER_TIER <= EXTRA_LIGHT

ESL_FLAG = 0x200
REFR_PERSISTENT = 0x400
REFR_INITIALLY_DISABLED = 0x800
CELL_INTERIOR = 0x0001
CELL_HIDDEN_FROM_LIST = 0x0400

GRUP_TOP, GRUP_INTERIOR_BLOCK, GRUP_INTERIOR_SUBBLOCK = 0, 2, 3
GRUP_CELL_CHILDREN, GRUP_CELL_PERSISTENT = 6, 8


def sub(sig, data):
    assert len(sig) == 4 and len(data) < 0x10000
    return sig.encode("ascii") + struct.pack("<H", len(data)) + data


def zstr(s):
    return s.encode("ascii") + b"\0"


def record(sig, flags, form_id, subrecords):
    data = b"".join(subrecords)
    # type, data size, flags, form ID, version control, form version, unknown
    return sig.encode("ascii") + struct.pack("<IIIIHH", len(data), flags, form_id, 0, FORM_VERSION, 0) + data


def group(label, group_type, contents):
    body = b"".join(contents)
    if isinstance(label, str):
        label_bytes = label.encode("ascii")
    else:
        label_bytes = struct.pack("<I", label)
    # 'GRUP', size including this 24-byte header, label, type, stamp, unknown, version, unknown
    return (
        b"GRUP"
        + struct.pack("<I", 24 + len(body))
        + label_bytes
        + struct.pack("<iHHHH", group_type, 0, 0, FORM_VERSION, 0)
        + body
    )


def light_data():
    return struct.pack(
        "<iI4BIfff3fffffIf",
        -1,  # time (-1: no time limit)
        192,  # radius, game units (the DLL sets it from the MCM)
        255,
        244,
        230,
        0,  # colour R G B, unused (the DLL sets it to the glint colour)
        0,  # flags: none = omnidirectional, no shadow
        1.0,  # falloff exponent
        90.0,  # FOV
        10.0,  # near clip
        0.0,
        0.0,
        0.0,  # flicker period, intensity, movement
        1.0,
        0.0,
        0.0,  # attenuation constant, scalar, exponent (the DLL copies a vanilla light's)
        0.0,  # god rays near clip
        0,  # value
        0.0,  # weight
    )


def build():
    lights = []
    refs = []
    for i in range(LIGHT_COUNT):
        bid = light_base(i)
        rid = light_ref(i)
        lights.append(
            record(
                "LIGH",
                0,
                bid,
                [
                    sub("EDID", zstr(f"LB_Light{i}")),
                    sub("OBND", struct.pack("<6h", -8, -8, -8, 8, 8, 8)),
                    sub("DATA", light_data()),
                    sub("FNAM", struct.pack("<f", 0.5)),
                ],
            )
        )
        refs.append(
            record(
                "REFR",
                REFR_PERSISTENT | REFR_INITIALLY_DISABLED,
                rid,
                [
                    sub("EDID", zstr(f"LB_Ref{i}")),
                    sub("NAME", struct.pack("<I", bid)),
                    sub("DATA", struct.pack("<6f", 0, 0, 0, 0, 0, 0)),
                ],
            )
        )
    beam_bases = []
    for tier in range(MODEL_COUNT):
        bid = base_id(tier)
        beam_bases.append(
            record(
                "MSTT",
                0x200,
                bid,
                [
                    sub("EDID", zstr(f"LB_BeamBase{tier}")),
                    sub("OBND", struct.pack("<6h", -40, -40, 0, 40, 40, 240)),
                    sub("MODL", zstr(f"Effects\\LootBeams\\PlacedTier{tier}.nif")),
                    sub("DATA", b"\x00"),
                ],
            )
        )
        for slot in range(SLOTS_PER_TIER):
            rid = ref_id(tier, slot)
            refs.append(
                record(
                    "REFR",
                    REFR_PERSISTENT | REFR_INITIALLY_DISABLED,
                    rid,
                    [
                        sub("EDID", zstr(f"LB_BeamRef{tier}_{slot}")),
                        sub("NAME", struct.pack("<I", bid)),
                        sub("DATA", struct.pack("<6f", 0, 0, 0, 0, 0, 0)),
                    ],
                )
            )
    arts = [
        record(
            "ARTO",
            0,
            ART_BASE + tier,
            [
                sub("EDID", zstr(f"LB_Art{tier}")),
                sub("OBND", struct.pack("<6h", -40, -40, 0, 40, 40, 240)),
                sub("MODL", zstr(f"Effects\\LootBeams\\PlacedTier{tier}.nif")),
                sub("DNAM", struct.pack("<I", 1)),
            ],
        )
        for tier in range(MODEL_COUNT)
    ]
    cell = record(
        "CELL",
        0,
        CELL,
        [
            sub("EDID", zstr("LB_HoldingCell")),
            sub("DATA", struct.pack("<H", CELL_INTERIOR | CELL_HIDDEN_FROM_LIST)),
        ],
    )
    groups = [
        group("LIGH", 0, lights),
        group("MSTT", 0, beam_bases),
        group("ARTO", 0, arts),
        group(
            "CELL",
            0,
            [
                group(
                    CELL % 10,
                    2,
                    [group((CELL // 10) % 10, 3, [cell, group(CELL, 6, [group(CELL, 8, refs)])])],
                )
            ],
        ),
    ]
    return record(
        "TES4",
        ESL_FLAG,
        0,
        [
            sub(
                "HEDR",
                struct.pack(
                    "<fII",
                    1.0,
                    1 + 8 + 2 * LIGHT_COUNT + 2 * MODEL_COUNT + MODEL_COUNT * SLOTS_PER_TIER,
                    NEXT_ID,
                ),
            ),
            sub("CNAM", zstr("LootBeams")),
            sub("SNAM", zstr("64 initially disabled pooled loot lights")),
            sub("INCC", struct.pack("<I", 1)),
        ],
    ) + b"".join(groups)


EXPECTED_SUBS = {
    "TES4": ["HEDR", "CNAM", "SNAM", "INCC"],
    "LIGH": ["EDID", "OBND", "DATA", "FNAM"],
    "CELL": ["EDID", "DATA"],
    "REFR": ["EDID", "NAME", "DATA"],
    "MSTT": ["EDID", "OBND", "MODL", "DATA"],
    "ARTO": ["EDID", "OBND", "MODL", "DNAM"],
}
SUB_SIZES = {
    ("TES4", "HEDR"): 12,
    ("TES4", "INCC"): 4,
    ("LIGH", "OBND"): 12,
    ("LIGH", "DATA"): 64,
    ("LIGH", "FNAM"): 4,
    ("CELL", "DATA"): 2,
    ("REFR", "NAME"): 4,
    ("REFR", "DATA"): 24,
    ("MSTT", "OBND"): 12,
    ("MSTT", "DATA"): 1,
    ("ARTO", "OBND"): 12,
    ("ARTO", "DNAM"): 4,
}


def parse_record(data, pos, end, found):
    sig = data[pos : pos + 4].decode("ascii")
    size, flags, form_id, _vc, version, _unk = struct.unpack_from("<IIIIHH", data, pos + 4)
    assert version == FORM_VERSION, (sig, version)
    body_end = pos + 24 + size
    assert body_end <= end, "%s overruns its group" % sig
    subs = []
    p = pos + 24
    while p < body_end:
        ssig = data[p : p + 4].decode("ascii")
        (ssize,) = struct.unpack_from("<H", data, p + 4)
        p += 6
        assert p + ssize <= body_end, "%s/%s overruns the record" % (sig, ssig)
        want = SUB_SIZES.get((sig, ssig))
        assert want is None or want == ssize, "%s/%s is %d bytes, expected %d" % (sig, ssig, ssize, want)
        if ssig in ("EDID", "CNAM", "SNAM", "MODL"):
            assert data[p + ssize - 1] == 0, "%s/%s not zero-terminated" % (sig, ssig)
        subs.append((ssig, data[p : p + ssize]))
        p += ssize
    assert p == body_end, "%s: subrecords do not fill the record exactly" % sig
    assert [s for s, _ in subs] == EXPECTED_SUBS[sig], (sig, [s for s, _ in subs])
    if sig != "TES4":
        assert 0x800 <= form_id <= 0xFFF, "%s %X is outside the ESL range" % (sig, form_id)
    found.append((sig, flags, form_id, dict(subs)))
    return body_end


def parse_group(data, pos, end, parents, found, groups):
    assert data[pos : pos + 4] == b"GRUP"
    (size,) = struct.unpack_from("<I", data, pos + 4)
    label = data[pos + 8 : pos + 12]
    gtype, _stamp, _u, version, _u2 = struct.unpack_from("<iHHHH", data, pos + 12)
    assert version == FORM_VERSION
    gend = pos + size
    assert gend <= end, "group overruns its parent"
    groups.append((gtype, label, parents))
    p = pos + 24
    while p < gend:
        if data[p : p + 4] == b"GRUP":
            p = parse_group(data, p, gend, parents + [(gtype, label)], found, groups)
        else:
            p = parse_record(data, p, gend, found)
    assert p == gend, "group contents do not fill the group exactly"
    return gend


def main():
    data = build()
    found = []
    groups = []
    p = parse_record(data, 0, len(data), found)
    while p < len(data):
        p = parse_group(data, p, len(data), [], found, groups)
    assert (
        len(found) == 2 + 2 * LIGHT_COUNT + 2 * MODEL_COUNT + MODEL_COUNT * SLOTS_PER_TIER
        and len(groups) == 8
    )
    assert len({r[2] for r in found}) == len(found)
    assert struct.unpack("<fII", found[0][3]["HEDR"])[1] == len(found) - 1 + len(groups)
    lights = {r[2] for r in found if r[0] == "LIGH"}
    bases = {r[2] for r in found if r[0] == "MSTT"}
    refs = [r for r in found if r[0] == "REFR"]
    arts = {r[2]: r[3] for r in found if r[0] == "ARTO"}
    assert set(arts) == set(range(ART_BASE, ART_BASE + MODEL_COUNT))
    for i in range(MODEL_COUNT):
        assert arts[ART_BASE + i]["MODL"] == zstr(f"Effects\\LootBeams\\PlacedTier{i}.nif")
        assert arts[ART_BASE + i]["DNAM"] == struct.pack("<I", 1)
    assert (
        len(lights) == LIGHT_COUNT
        and len(bases) == MODEL_COUNT
        and len(refs) == LIGHT_COUNT + MODEL_COUNT * SLOTS_PER_TIER
    )
    assert all(r[1] & 0xC00 == 0xC00 and struct.unpack("<I", r[3]["NAME"])[0] in lights | bases for r in refs)
    assert [light_base(i) for i in range(4)] == [0x800, 0x803, 0x805, 0x807]
    assert [light_ref(i) for i in range(4)] == [0x802, 0x804, 0x806, 0x808]
    for i in range(LIGHT_COUNT):
        assert light_base(i) in lights and any(
            r[2] == light_ref(i) and struct.unpack("<I", r[3]["NAME"])[0] == light_base(i) for r in refs
        )
    for i in range(MODEL_COUNT):
        assert sum(struct.unpack("<I", r[3]["NAME"])[0] == base_id(i) for r in refs) == SLOTS_PER_TIER
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "wb") as f:
        f.write(data)
    print("64 lights, 208 native beam references and 26 ARTO records; ESL-flagged ESP validated")


if __name__ == "__main__":
    main()
