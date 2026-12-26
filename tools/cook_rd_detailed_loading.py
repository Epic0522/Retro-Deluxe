#!/usr/bin/env python3
"""Cook RD loading-screen artwork and the RR-style route reveal from RD sources."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import struct
import sys

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'vendor/gclib'))
from cook_race_hud import font_strings
from menu_layout import render_layout
FONT = ROOT / 'assets/rd-settings-source/kart_kanji_font.brfnt'
ART = ROOT / 'assets/retro-deluxe-title'


def resized(image, width, height):
    scale = min(width / image.width, height / image.height)
    size = tuple(max(1, round(side * scale)) for side in image.size)
    return image.convert('RGBa').resize(size, Image.Resampling.LANCZOS).convert('RGBA')


def bitmap(image):
    return struct.pack('<HH', *image.size) + image.tobytes()


def section(data, name):
    if data[:4] != b'RKMD':
        raise ValueError('Invalid KMP')
    count, start = struct.unpack_from('>HH', data, 8)
    for i in range(count):
        offset = start + struct.unpack_from('>I', data, 16 + 4*i)[0]
        if data[offset:offset+4] == name:
            return offset + 8, struct.unpack_from('>H', data, offset+4)[0]
    return 0, 0


def race_path(data):
    start, count = section(data, b'ENPT')
    points = [struct.unpack_from('>3f', data, start + 20*i)[::2] for i in range(count)]
    start, count = section(data, b'ENPH')
    if not count:
        return []
    groups = [data[start+16*i:start+16*(i+1)] for i in range(count)]
    # Follow the authored first next link, preferring the main lap if a
    # branching route closes a smaller loop without returning to the start.
    stack = [[0]]
    best, longest, steps = [], 0, 0
    while stack and steps < 20000:
        chain = stack.pop()
        steps += 1
        links = [i for i in groups[chain[-1]][8:14] if i < count]
        size = sum(groups[g][1] for g in chain)
        if 0 in links and size > longest:
            best, longest = chain, size
        stack.extend(chain + [link] for link in reversed(links) if link not in chain)
    if not best:
        return []
    return [points[i] for g in best for i in range(groups[g][0], sum(groups[g][:2]))]


def find_image(name, folders):
    for folder in folders:
        path = folder / name
        if path.is_file():
            return path
    return None


def cook_map(image, frame, kmp):
    image = image.convert('RGBA')
    alpha = image.getchannel('A')
    box = alpha.getbbox()
    if not box:
        return b''
    map_image = resized(image.crop(box), 147, 146)
    array = np.asarray(map_image)
    y, x = np.nonzero(array[:,:,3])
    offsets = np.full(len(x), 65535, dtype=np.uint16)
    path = race_path(kmp) if kmp else []
    if len(path) >= 3:
        points = np.array(path + [path[0]], np.float32)
        low, high = np.reshape(frame, (2,2))
        points = ((points-low)/(high-low)*image.size - box[:2]) * (np.array(map_image.size)/(np.array(box[2:])-box[:2]))
        steps = np.linalg.norm(np.diff(points, axis=0), axis=1)
        distance = np.r_[0, np.cumsum(steps)]
        if distance[-1] > 4:
            arc = np.linspace(0, distance[-1], 320, endpoint=False, dtype=np.float32)
            samples = np.c_[np.interp(arc, distance, points[:,0]), np.interp(arc, distance, points[:,1])]
            xerr = (np.arange(map_image.width, dtype=np.float32)[:,None]+.5-samples[:,0])**2
            yerr = (np.arange(map_image.height, dtype=np.float32)[:,None]+.5-samples[:,1])**2
            for start in range(0, len(x), 512):
                sl = slice(start, start+512)
                err = xerr[x[sl]] + yerr[y[sl]]
                index = err.argmin(axis=1)
                track = err[np.arange(len(index)),index] < 100
                offsets[sl][track] = (62000 * arc[index[track]]/distance[-1]).astype(np.uint16)
    order = np.argsort(offsets, kind='stable')
    pixels = bytearray()
    for i in order:
        opacity = int(array[y[i], x[i], 3])
        pixels.extend(struct.pack('<BBBH', x[i], y[i], opacity, offsets[i]))
    return struct.pack('<BBH', *map_image.size, len(x)) + pixels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--art-only', action='store_true')
    args = parser.parse_args()
    folder = args.output / 'loading/rd'
    folder.mkdir(parents=True, exist_ok=True)
    with Image.open(ART/'mk.png') as source:
        image = source.convert('RGBA')
    wordmark = resized(image.crop(image.getbbox()), 212, 37)
    footer = font_strings(FONT, ['LOADING'], full_ink=True)['LOADING']
    bg, *_ = render_layout(ROOT/'assets/rd-ui/MenuSingle/bg/blyt/bg.brlyt', lambda path: None,
                           bounds=(-304,-228,304,228))
    # The menu material's stripe image varies only by row. Store the native
    # baked rows and reuse the pause background's vertical scroll speed.
    assert bg.size == (608, 456)
    gray = np.asarray(bg)[:,:,0]
    assert np.max(np.abs(gray.astype(int) - gray[:, 304:305])) <= 1
    (folder/'art.bin').write_bytes(b'RDL2' + bitmap(wordmark) + bitmap(resized(footer, 86, 14))
                                  + gray[:,304].tobytes())
    if args.art_only:
        return
    catalog = (ROOT/'include/mkw/course_catalog.hpp').read_text().split('Courses[]={', 1)[1].split('\n};', 1)[0]
    courses = [re.findall(r'"([^"]*)"', line) for line in catalog.splitlines() if line.startswith('{"')]
    auth = (ROOT/'include/mkw/rd_authored_maps.hpp').read_text().split('RdAuthoredMaps[]={',1)[1].split('\n};',1)[0]
    photos = (ROOT/'include/mkw/rd_map_assets.hpp').read_text()
    authored = [line for line in auth.splitlines() if line.startswith('{')]
    photos = [line for line in photos.splitlines() if line.startswith('{')]
    assert len(courses)==len(authored)==len(photos), (len(courses),len(authored),len(photos))
    labels = list(dict.fromkeys(label for name, _, _, _, cup, *_ in courses for label in (name, cup)))
    ink = font_strings(FONT, labels, full_ink=True)
    search = [ROOT / p for p in ('build/rd-pause-side-lines-20261128/textures',
        'build/rd-art-overview/textures', 'build/rd-maps/textures', 'build/race-maps/textures')]

    def one(row):
        i, (name, archive, _, _, cup, *_) = row
        for source in (authored[i],photos[i]):
            keys = re.findall(r'"textures/([^"]+).t3x"',source)
            map_path = find_image(keys[-1]+'.png',search) if keys else None
            if map_path:
                frame = tuple(float(x) for x in re.findall(r'(-?\d+(?:\.\d*)?(?:[eE][+-]?\d+)?)f',source)[:4])
                break
        if not map_path:
            raise ValueError(f'{i} has no forward map source ({archive})')
        kmp_path = ROOT/'assets/courses'/Path(archive).stem/'course.kmp'
        kmp = kmp_path.read_bytes() if kmp_path.is_file() else None
        name = bitmap(resized(ink[name], 244, 24))
        cup = bitmap(resized(ink[cup], 239, 15))
        map_data = cook_map(Image.open(map_path), frame, kmp)
        if not map_data:
            raise ValueError(f'{i} has a blank map')
        (folder/f'{i:03d}.bin').write_bytes(b'RDC1' + name + cup + map_data)
        return bool(kmp)
    with ThreadPoolExecutor(max_workers=6) as pool:
        have_kmp = sum(pool.map(one, enumerate(courses)))
    print(f'Cooked {len(courses)} loading cards with maps, {have_kmp} with original KMP input', flush=True)


if __name__ == '__main__':
    main()
