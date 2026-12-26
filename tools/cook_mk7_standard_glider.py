#!/usr/bin/env python3
"""Port the local MK7 standard glider pole, canopy and decal UVs to GMDL."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct

from cook_mk7_water_propeller import t3x
from mk7_assets import RomFS

SOURCE = "/Kart/Wing/wing_std/wing_std.bcmdl"
SOURCE_SHA = "c3aa17e819166216c0333a49e526cbf01080c016da4a1e4133220e5fb8ffded4"


def convert(data):
    if sha256(data).hexdigest() != SOURCE_SHA:
        raise ValueError("Unexpected MK7 standard glider source revision")

    def word(at):
        return struct.unpack_from("<I", data, at)[0]

    def ptr(at):
        return at + struct.unpack_from("<i", data, at)[0]

    def string(at):
        start = ptr(at)
        return data[start:data.index(0, start)].decode("ascii")

    def dictionary(at):
        assert data[at:at+4] == b"DICT"
        return {string(at+36+i*16): ptr(at+40+i*16) for i in range(word(at+8))}

    def entries(at):
        return [ptr(ptr(at+4)+i*4) for i in range(word(at))]

    def upright(v):
        # The original root's Z rotation maps Maya's X-up mesh into Y-up.
        return -v[1], v[0], v[2]

    model = dictionary(ptr(0x20))["wing_std"]
    skeleton = dictionary(ptr(ptr(model+0xe0)+0x1c))
    assert tuple(skeleton) == ("skl_root", "wing")
    root_angle, = struct.unpack_from("<f", data, skeleton["skl_root"]+0x34)
    assert abs(root_angle-1.5708) < .0001
    pivot = upright(struct.unpack_from("<3f", data, skeleton["wing"]+0x38))

    output = {}
    for name, shape in zip(("pole", "sheet"), entries(model+0xc4)[2:], strict=True):
        group, = entries(shape+0x2c)
        primitive, = entries(group+0xc)
        face, = entries(primitive)
        assert word(face) == 0x1401 and word(group+8) == int(name == "sheet")
        count, start = word(face+8), ptr(face+12)
        assert count % 3 == 0
        indices = data[start:start+count]
        stream, = entries(shape+0x38)
        stride, size, start = word(stream+36), word(stream+20), ptr(stream+24)
        assert stride == (36 if name == "pole" else 48) and size % stride == 0
        vertices = size//stride
        assert max(indices) < vertices
        vertices_out = bytearray()
        joints = bytearray()
        for i in range(start, start+size, stride):
            values = struct.unpack_from("<8f", data, i)
            pos, normal = upright(values[:3]), upright(values[3:6])
            if name == "sheet" and data[i+44] == 1:
                # The rigid-skin stream is bone-local. Restore the wing joint's
                # bind translation before storing the shared upright geometry.
                pos = tuple(a+b for a, b in zip(pos, pivot, strict=True))
            uv = values[6:8]
            decal = uv if name == "pole" else struct.unpack_from("<2f", data, i+32)
            color = tuple(data[i+(32 if name == "pole" else 40):i+(36 if name == "pole" else 44)])
            vertices_out.extend(struct.pack("<10f4B", *pos, *normal, *uv, *decal, *color))
            if name == "sheet":
                joints.append(data[i+44])
        if name == "sheet":
            assert set(joints) == {0, 1}
            output["models/rd_mk7_glider_sheet_joints.bin"] = joints
        is_pole = name == "pole"
        mesh = bytearray(struct.pack("<4s5I", b"GMDL", 4, vertices, count, 1, int(is_pole)))
        flags = 8 | (((3 << 8) | (3 << 10)) if is_pole else 4)
        # The stock PICA pole is back-face culled with CCW front faces.
        ccw_cull = 1 << 30 if is_pole else 0
        mesh.extend(struct.pack("<IIiIiI4fIIII", 0, count, 0 if is_pole else -1, flags,
                                -1, 0xffffffff, 0, 0, 0, 0, 0, ccw_cull, 0, 0))
        if is_pole:
            mesh.extend(b"rd_mk7_glider_pole".ljust(64, b"\0"))
        mesh.extend(vertices_out)
        mesh.extend(struct.pack(f"<{count}H", *indices))
        output[f"models/rd_mk7_glider_{name}.gmdl"] = mesh

    texture = dictionary(ptr(0x28))["wing_std_pole"]
    height, width = struct.unpack_from("<2I", data, texture+24)
    mips, fmt = word(texture+40), word(texture+52)
    image = ptr(texture+56)
    start = ptr(image+12)
    pixels = data[start:start+word(image+8)]
    assert (width, height, mips, fmt, len(pixels)) == (32, 64, 3, 13, 2688)
    output["textures/rd_mk7_glider_pole.t3x"] = t3x(width, height, fmt, mips, pixels)
    return output, pivot


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path)
    parser.add_argument("stage", type=Path)
    args = parser.parse_args()
    rom = RomFS(args.dump)
    try:
        assets, pivot = convert(rom.get(SOURCE))
    finally:
        rom.f.close()
    for name, payload in assets.items():
        path = args.stage/name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(payload)
    (args.stage/"standard-glider-source.json").write_text(json.dumps(
        dict(source=SOURCE, sourceSha256=SOURCE_SHA, wingPivot=pivot,
             files={name: sha256(payload).hexdigest() for name, payload in assets.items()}),
        indent=2)+"\n")


if __name__ == "__main__":
    main()
