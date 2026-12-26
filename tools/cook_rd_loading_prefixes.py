#!/usr/bin/env python3
"""Cook alternate Detailed loading captions using the course selector's Wii panes."""
import argparse
from itertools import product
import json
from pathlib import Path
import re

from PIL import Image

from cook_rd_detailed_loading import FONT, ROOT, bitmap, resized
from cook_menu_ui import font_style
from cook_race_hud import font_strings
from menu_layout import render_layout

ROW_SIZE = (296, 36)
PREFIXES = (r'GCN', r'SW2?', r'GP(?:2|DX)?')


def replace_prefix(name, pattern, replacement):
    return re.sub(r'(^|[ (])(' + pattern + r')(?=$|[ )])',
                  lambda m: m[1] + replacement(m[2]), name)


def caption(ink, panes):
    result = Image.new('RGBA', ROW_SIZE)
    for key in ('text_shadow', 'text'):
        pane = panes[key]
        x, y, right, bottom = pane['rect']
        available, cell_height = right - x, bottom - y
        height = pane['fontSize'][1] * ink.height / 51
        width = height * ink.width / ink.height * (240/456) / (400/608)
        scale = min(1, available / width, cell_height / height)
        height, width = height * scale, width * scale
        y += (cell_height - height) * .5
        center = x + available * .5
        width *= (400/608) * (36/(48*(240/456))) / (296/286)
        x = center - width * .5
        layer = font_style(ink, pane['textColors'], pane['textVertexColors'])
        # Resample the authored control into the same LCD button rectangle.
        result.alpha_composite(layer.convert('RGBa').transform(
            ROW_SIZE, Image.Transform.AFFINE,
            (ink.width/(width*296/286), 0, -(x+143)*ink.width/width,
             0, ink.height/(height*36/48), -(y+24)*ink.height/height),
            Image.Resampling.BILINEAR).convert('RGBA'))
    return bitmap(result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--menu-source', type=Path, default=ROOT/'assets/menu-ui/MenuSingle')
    args = parser.parse_args()
    header = (ROOT/'include/mkw/course_catalog.hpp').read_text().split('Courses[]={', 1)[1].split('\n};', 1)[0]
    catalog = [re.findall(r'"([^"]*)"', line) for line in header.splitlines() if line.startswith('{"')]
    constants = (ROOT/'include/mkw/rd_constants.hpp').read_text()
    race_cups, battle_cups = (int(re.search(name + r'=(\d+)', constants)[1])
                             for name in ('RaceCupCount', 'BattleCupCount'))
    base = catalog[:race_cups*4] + [row for row in catalog if row[1].startswith('Race/Course/rd_bt_')]
    assert len(base) == (race_cups + battle_cups) * 4

    course = args.menu_source/'button/blyt/common_w087_course_movie.brlyt'
    panes = [render_layout(course, lambda p: None, animations=[
        course.parent.parent/'anim'/f'{course.stem}_{state}.brlan'],
        include=(), bounds=(-143, -24, 143, 24))[2] for state in ('free', 'select')]
    args.output.mkdir(parents=True, exist_ok=True)
    variants = []
    for cup in range(len(base)//4):
        members = base[cup*4:cup*4+4]
        labels = [members[0][4], *(re.sub(r'(?:\s+\([^()]+\))+$', '', row[0]) for row in members)]
        has = [any(replace_prefix(label, pattern, lambda token: '') != label for label in labels)
               for pattern in PREFIXES]
        for cube, systems, arcade in product(range(3) if has[0] else (1,),
                                             range(2) if has[1] else (0,),
                                             range(2) if has[2] else (0,)):
            variant = cube + 3*systems + 6*arcade
            if variant == 1:
                continue
            names = [replace_prefix(label, PREFIXES[0], lambda _: ('NGC', 'GCN', 'GC')[cube])
                     for label in labels]
            if systems:
                names = [replace_prefix(label, PREFIXES[1], lambda token: 'NS' + token[2:])
                         for label in names]
            if arcade:
                names = [replace_prefix(label, PREFIXES[2], lambda _: 'ARC') for label in names]
            variants.append((cup, variant, names))

    glyphs = font_strings(FONT, list(dict.fromkeys(name for _, _, names in variants for name in names[1:])))
    titles = font_strings(FONT, list(dict.fromkeys(names[0] for _, _, names in variants)), full_ink=True)
    receipt = {}
    for cup, variant, (title, *names) in variants:
        name = f'prefix-{cup:02d}-{variant}.bin'
        rows = b''.join(caption(glyphs[label], pane) for label in names for pane in panes)
        (args.output/name).write_bytes(b'RRP1'+bitmap(resized(titles[title], 239, 15))+rows)
        receipt[name] = [title, *names]
    args.receipt.write_text(json.dumps(receipt, ensure_ascii=False, indent=2)+'\n')
    print(f'Cooked {len(receipt)} prefix caption sets')


if __name__ == '__main__':
    main()
