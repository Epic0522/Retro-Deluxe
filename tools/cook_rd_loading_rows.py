#!/usr/bin/env python3
"""Replace only Detailed bottom captions with the settled course-menu draw quads."""
import argparse
from collections import defaultdict
from functools import cache
from math import ceil, floor
from pathlib import Path
import re
import struct

from PIL import Image
from pack_rd_shared import index

ROW_SIZE = (296, 36)
ROW_BYTES = 4 + 4 * ROW_SIZE[0] * ROW_SIZE[1]


def decompress_texture(data, size):
    method = data[0]
    actual = int.from_bytes(data[1:4], 'little')
    offset = 4
    if not actual:
        actual = int.from_bytes(data[offset:offset+4], 'little')
        offset += 4
    assert actual == size
    if method in (0, 0x80):
        return data[offset:offset+size]
    assert method == 0x11
    output = bytearray()
    while len(output) < size:
        flags = data[offset]
        offset += 1
        for bit in range(7, -1, -1):
            if len(output) == size:
                break
            a = data[offset]
            offset += 1
            if not flags & (1 << bit):
                output.append(a)
                continue
            b = data[offset]
            offset += 1
            length = a >> 4
            if length <= 1:
                c = data[offset]
                offset += 1
                if length == 0:
                    length = ((a & 15) << 4 | b >> 4) + 17
                else:
                    d = data[offset]
                    offset += 1
                    length = ((a & 15) << 12 | b << 4 | c >> 4) + 273
                    b, c = c, d
                a, b = b, c
            else:
                length += 1
            distance = ((a & 15) << 8 | b) + 1
            assert distance <= len(output) and len(output) + length <= size
            for _ in range(length):
                output.append(output[-distance])
    return output


def rgba8(data):
    count, dimensions, fmt, mipmaps = struct.unpack_from('<HBBB', data)
    assert fmt == 0 and not mipmaps
    width, height = 8 << (dimensions & 7), 8 << ((dimensions >> 3) & 7)
    raw = decompress_texture(data[5+count*12:], width * height * 4)
    morton = [sum((((x >> bit) & 1) << (2 * bit)) |
                   (((y >> bit) & 1) << (2 * bit + 1)) for bit in range(3))
               for y in range(8) for x in range(8)]
    linear = bytearray(len(raw))
    for yy in range(height):
        tile = (yy // 8) * (width // 8)
        for x in range(width):
            src = 4 * (64 * (tile + x // 8) + morton[8 * (yy % 8) + x % 8])
            dst = 4 * (yy * width + x)
            linear[dst:dst+4] = raw[src:src+4][::-1]
    return Image.frombytes('RGBA', (width, height), bytes(linear))


def embedded_ink(header):
    source = header.read_text()
    arrays = dict(re.findall(r'unsigned char (\w+)\[\]=\{([^}]+)\}', source))
    for path, symbol in re.findall(r'\{"([^"]+)",(\w+),sizeof\(', source):
        yield path, bytes(int(value, 16) for value in re.findall(r'0x([0-9a-fA-F]{2})\b', arrays[symbol]))


def unpack_color(value):
    return tuple((value >> shift) & 255 for shift in (24, 16, 8, 0))


def axis(origin, span, start, end, extent, target):
    for pos in range(max(0, ceil(origin - .5)), min(target, ceil(origin + span - .5))):
        local = (pos + .5 - origin) / span
        sample = min(extent - 1, max(0, (start + (end - start) * local) * extent - .5))
        first = int(sample)
        yield pos, local, first, min(first+1, extent-1), sample-first


def rasterize(target, texture, geometry, material):
    x, y, w, h, u0, v0, u1, v1, opacity = geometry
    tint, lo, hi, *vertices = map(unpack_color, material)
    colors = [tuple((a*b+127)//255 for a, b in zip(vertex, tint)) for vertex in vertices]
    colors = [(*rgb, floor(a*opacity+.5)) for *rgb, a in colors]
    layer = Image.new('RGBA', ROW_SIZE)
    read, write = texture.load(), layer.load()
    across = list(axis(x, w, u0, u1, texture.width, layer.width))
    for dy, v, ty, by, fy in axis(y, h, v0, v1, texture.height, layer.height):
        for dx, u, lx, rx, fx in across:
            tl, tr, bl, br = read[lx, ty], read[rx, ty], read[lx, by], read[rx, by]
            rgba = []
            for c in range(4):
                if u >= v:
                    vertex = colors[0][c] + u*(colors[1][c]-colors[0][c]) + v*(colors[3][c]-colors[1][c])
                else:
                    vertex = colors[0][c] + v*(colors[2][c]-colors[0][c]) + u*(colors[3][c]-colors[2][c])
                upper = tl[c] + (tr[c]-tl[c])*fx
                lower = bl[c] + (br[c]-bl[c])*fx
                texel = upper + (lower-upper)*fy
                mapped = lo[c] + (hi[c]-lo[c])*texel/255
                rgba.append(max(0, min(255, floor(mapped*vertex/255+.5))))
            write[dx, dy] = tuple(rgba)
    target.alpha_composite(layer)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('menu', type=Path)
    parser.add_argument('quads', type=Path)
    parser.add_argument('includes', type=Path, help='mkw/ from the compiler snapshot')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    quads = defaultdict(list)
    for line in args.quads.read_text().splitlines():
        *key, asset, values = line.split(maxsplit=5)
        geometry, material = values.split()[:9], values.split()[9:]
        quads[tuple(map(int, key))].append((asset, tuple(map(float, geometry)), tuple(map(int, material))))
    assert quads and all(len(layers) == 2 for layers in quads.values())
    args.output.mkdir(parents=True, exist_ok=True)
    with args.menu.open('rb') as stream:
        entries = index(stream)
        embedded = dict(embedded_ink(args.includes/'rd_switch_menu_ink.hpp'))
        embedded.update(embedded_ink(args.includes/'rd_arcade_menu_ink.hpp'))

        def read(asset):
            if asset in embedded:
                return embedded[asset]
            offset, length = entries[asset]
            stream.seek(offset)
            data = stream.read(length)
            assert len(data) == length
            return data

        texture = cache(lambda name: rgba8(read(name)))

        @cache
        def row(layers):
            pixels = Image.new('RGBA', ROW_SIZE)
            for asset, geometry, material in layers:
                rasterize(pixels, texture(asset), geometry, material)
            bounds = pixels.getbbox()
            assert bounds and 2 <= bounds[1] < bounds[3] <= 35, bounds
            return struct.pack('<HH', *ROW_SIZE) + pixels.tobytes()

        count = 0
        for asset in entries:
            match = re.fullmatch(r'loading/rd/(?:rr-cup-(\d+)|prefix-(\d+)-(\d+))\.bin', asset)
            if not match:
                continue
            cup, alt_cup, alt = match.groups()
            cup, variant = (int(cup), 1) if cup else (int(alt_cup), int(alt))
            data = read(asset)
            prefix = data[:-8*ROW_BYTES]
            assert prefix.startswith((b'RRU3', b'RRU4', b'RRP1'))
            previous = data[len(prefix):]
            assert all(previous[pos:pos+4] == struct.pack('<HH', *ROW_SIZE)
                       for pos in range(0, len(previous), ROW_BYTES))
            updated = b''.join(row(tuple(quads[(cup, variant, i, selected)]))
                               for i in range(4) for selected in range(2))
            assert len(updated) == len(previous) and updated != previous
            (args.output/Path(asset).name).write_bytes(prefix + updated)
            count += 1
    print(f'PASS {count} caption sets, {count*8} menu rows, {texture.cache_info().currsize} actual menu textures')


if __name__ == '__main__':
    main()
