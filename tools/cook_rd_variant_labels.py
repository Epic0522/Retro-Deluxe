#!/usr/bin/env python3
"""Cook complete Wii font captions for the course version buttons."""
import argparse
import json
import math
import re
from pathlib import Path

from PIL import Image

from cook_retro_deluxe import ROOT
from cook_race_hud import font_strings
from cook_race_items import cook_image_sprite


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--catalog-header', type=Path, default=ROOT/'include/mkw/course_catalog.hpp')
    parser.add_argument('--output', type=Path, default=ROOT/'build/rd-variant-labels')
    args = parser.parse_args()
    table = re.search(r'CourseVariantNames\[\]=\{([^\n]+)\};', args.catalog_header.read_text())
    labels = sorted(set(json.loads('['+table[1]+']')))
    font = ROOT/'assets/race-ui/Font/kart_kanji_font.brfnt'
    if not font.is_file():
        font = ROOT.parent/'mkw-3ds-build/builder/assets/race-ui/Font/kart_kanji_font.brfnt'
    glyphs = font_strings(font, labels, full_ink=True)
    output = args.output
    include = output/'include/mkw/rd_course_variant_labels.inc'
    include.parent.mkdir(parents=True, exist_ok=True)
    lines, records = [], []
    for i, label in enumerate(labels):
        key = 'variant_caption_'+label
        assert len(key.encode()) < 64
        image = glyphs[label]
        width, height = image.size
        raster = (max(1, math.ceil(width*18/height)), 18)
        image = image.convert('RGBa').resize(raster, Image.Resampling.LANCZOS).convert('RGBA')
        assert image.getchannel('A').getbbox() and image.getchannel('A').histogram()[1:255] != [0]*254
        sprite = cook_image_sprite(image, f'ui_rd_variant_{i:02d}', output)
        sprite.update(text=label, key=key)
        records.append(sprite)
        bytes_used = math.prod(sprite['padded'])*4
        lines.append('{'+','.join((json.dumps(key),json.dumps(sprite['path']),f'{width}.f',f'{height}.f',
            f'{sprite["u"]:.9f}f',f'{sprite["v"]:.9f}f',json.dumps(label),'0','0',str(bytes_used)))+'},')
    include.write_text('\n'.join(lines)+'\n')
    (output/'receipt.json').write_text(json.dumps(records,ensure_ascii=False,indent=2)+'\n')
    print(f'PASS {len(records)} complete Wii font captions')


if __name__ == '__main__':
    main()
