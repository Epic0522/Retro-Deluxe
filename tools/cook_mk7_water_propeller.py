#!/usr/bin/env python3
"""Convert the stock screw and water-tail texture from a local MK7 dump."""
import argparse
import hashlib
from pathlib import Path
from struct import pack, unpack_from

from mk7_assets import RomFS, name_hash, sarc

MODEL = "/Kart/Screw/screw_std/screw_std.bcmdl"
TAIL = "Effect/GPUPtclTail_Screw.bin"
TEXTURES = "Effect/Menu/GPUEnvPtcl.ctpk"


def checked(data, digest):
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError("This converter expects the verified USA asset revision")
    return data


def t3x(width, height, fmt, mips, pixels):
    dims = (width.bit_length() - 4) | ((height.bit_length() - 4) << 3)
    return (
        pack("<HBBB6H", 1, dims, fmt, mips - 1, width, height, 0, 1024, 1024, 0)
        + b"\0" + len(pixels).to_bytes(3, "little") + pixels
    )


def model_assets(data):
    def word(at):
        return unpack_from("<I", data, at)[0]

    def ptr(at):
        return at + unpack_from("<i", data, at)[0]

    def only(container):
        assert data[container:container + 4] == b"DICT"
        assert word(container + 8) == 1
        return ptr(container + 40)

    def entries(at):
        return [ptr(ptr(at + 4) + 4 * i) for i in range(word(at))]

    model = only(ptr(0x20))
    shape, = entries(model + 0xc4)
    face_group, = entries(shape + 0x2c)
    primitive, = entries(face_group + 0xc)
    faces, = entries(primitive)
    stream, _ = entries(shape + 0x38)
    stride, length, start = word(stream + 36), word(stream + 20), ptr(stream + 24)
    assert (stride, length) == (32, 76 * 32)
    assert word(faces) == 0x1401 and word(faces + 8) == 360
    indices = data[ptr(faces + 12):ptr(faces + 12) + 360]
    assert max(indices) < 76

    texture = only(ptr(0x28))
    height, width = unpack_from("<2I", data, texture + 24)
    mips, fmt = word(texture + 40), word(texture + 52)
    image = ptr(texture + 56)
    begin = ptr(image + 12)
    pixels = data[begin:begin + word(image + 8)]
    assert (width, height, mips, fmt, len(pixels)) == (16, 64, 2, 13, 1280)
    # Match the source mirrored-repeat sampler on both coordinates. Draw the
    # small double-sided rotor with the native mesh normals and vertex white.
    mesh = bytearray(pack("<4s5I", b"GMDL", 4, 76, 360, 1, 1))
    mesh += pack("<IIiIiI4fIIII", 0, 360, 0, 4 | (2 << 8) | (2 << 10),
                 -1, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    mesh += b"mk7_water_propeller".ljust(64, b"\0")
    for at in range(start, start + length, stride):
        values = unpack_from("<8f", data, at)
        mesh += pack("<10f4B", *values, *values[6:], 255, 255, 255, 255)
    mesh += pack("<360H", *indices)
    return mesh, t3x(width, height, fmt, mips, pixels)


def tail_texture(table, archive):
    # The single CSVParam row follows the 20 fixed-length column descriptors
    # and their per-column range metadata. The draw code resolves textureIndex
    # against the common environment CTPK table in its stored order.
    index = int(unpack_from("<f", table, 0x324)[0])
    assert index == 9 and archive[:4] == b"CTPK"
    base = unpack_from("<I", archive, 8)[0]
    entry = 0x20 + index * 0x20
    name, size, offset, fmt, width, height, mips = unpack_from("<4I2HB", archive, entry)
    assert archive[name:archive.index(0, name)] == b"cdu_envrain.tga"
    return t3x(width, height, fmt, mips, archive[base + offset:base + offset + size])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path)
    parser.add_argument("stage", type=Path)
    args = parser.parse_args()
    rom = RomFS(args.dump)
    try:
        parts = checked(rom.get(MODEL), "99307c12919e82bcee3300393c841116c69a938b72aa1a629c8fe0004bd3820d")
        tail = checked(sarc(rom.get("/RaceCommon.szs"))[name_hash(TAIL)],
                       "593cd57506e97c22334a19daf70b9669d15f4e5b5dcc8b2a893fa694e48d514b")
        atlas = checked(sarc(rom.get("/Common.szs"))[name_hash(TEXTURES)],
                        "717812482930f80aaa90b255e5b2ad3815aa903e66458ec6eef16815fb779f87")
    finally:
        rom.f.close()
    mesh, texture = model_assets(parts)
    assets = {
        "models/mk7_water_propeller.gmdl": mesh,
        "textures/mk7_water_propeller.t3x": texture,
        "textures/mk7_water_propeller_tail.t3x": tail_texture(tail, atlas),
    }
    for name, data in assets.items():
        path = args.stage / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


if __name__ == "__main__":
    main()
