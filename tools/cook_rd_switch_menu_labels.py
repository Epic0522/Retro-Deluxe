#!/usr/bin/env python3
"""Bake dynamic platform and custom-item captions at the Wii native raster scale."""
import argparse
import json
import math
from pathlib import Path
import re
import subprocess

from PIL import Image
from cook_menu_footer import footer_ink
from cook_race_hud import font_strings
from devkitpro import tool

ROOT = Path(__file__).resolve().parents[1]
NATIVE = ROOT.parent / 'mkw-3ds-build/builder/assets/race-ui/Font/kart_kanji_font.brfnt'
TOKEN = re.compile(r'(?<![^ (])SW(2?)(?=$|[ )])')
ARCADE = re.compile(r'(?<![^ (])GP(?:2|DX)?(?=$|[ )])')
TOUR = re.compile(r'(?<![^ (])Tour(?=$|[ )])')
ROW = re.compile(r'^\{"(?:\\.|[^"\\])*","(?:\\.|[^"\\])*",[^,]+,[^,]+,[^,]+,[^,]+,("(?:\\.|[^"\\])*"),0,0,\d+\},$', re.M)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--font', type=Path, default=NATIVE)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--arcade-and-items', action='store_true')
    parser.add_argument('--source-include', type=Path, default=ROOT/'include/mkw')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    include = ROOT / 'include/mkw'
    stem = 'rd_arcade_menu' if args.arcade_and_items else 'rd_switch_menu'
    bank_name = 'RdArcadeMenuInk' if args.arcade_and_items else 'RdSwitchMenuInk'
    assets = (args.source_include / 'menu_assets.hpp').read_text()
    rows = assets.split('inline constexpr UiSpriteInfo UiSprites[]={', 1)[1].split('};', 1)[0]
    for name in re.findall(r'#include <mkw/([^>]+)>', rows):
        if name != stem + '_labels.inc':
            rows += '\n' + (args.source_include / name).read_text()
    existing = {json.loads(text) for text in ROW.findall(rows)}
    footer = []
    if args.arcade_and_items:
        labels = {ARCADE.sub('ARC', TOUR.sub('TOUR', text)) for text in existing if ARCADE.search(text) or TOUR.search(text)}
        labels.update(TOUR.sub('TOUR', text) for text in existing if TOUR.search(text))
        labels.update(('Arcade', 'ARC', 'TOUR', 'Fever', 'Item Switch'))
        footer = ['Use GP, GP2, and GPDX, or a single ARC prefix.', 'Press A to choose items.',
                  'Choose which items can appear in this VS race.']
    else:
        labels = {TOKEN.sub(r'NS\1', text) for text in existing if TOKEN.search(text)}
    labels = sorted(labels - existing)
    baked = font_strings(args.font, labels)
    if footer:
        baked.update((text, footer_ink(image)) for text, image in font_strings(args.font, footer, full_ink=True).items())
    declarations, catalog, bank = [], [], []
    for i, text in enumerate(labels + footer):
        image = baked[text]
        width, height = image.size
        is_footer = text in footer
        assert is_footer or height == 51
        size = (width, height) if is_footer else (max(1, math.ceil(width * 18 / height)), 18)
        padded = tuple(max(8, 1 << (v - 1).bit_length()) for v in size)
        canvas = Image.new('RGBA', padded)
        canvas.paste(image.convert('RGBa').resize(size, Image.Resampling.LANCZOS).convert('RGBA'), (0, 0))
        key = f'{stem}_{i:02d}'
        name = f'ui_{key}'
        if is_footer:
            key = 'footer_caption_' + key
        png, t3x = (args.output / (name + suffix) for suffix in ('.png', '.t3x'))
        canvas.save(png)
        subprocess.run([str(tool('tex3ds')), '-f', 'rgba8', '-z', 'lz11', '-o', str(t3x), str(png)],
                       check=True, stdout=subprocess.DEVNULL)
        path = 'textures/' + t3x.name
        fields = [json.dumps(key), json.dumps(path), f'{width}.f', f'{height}.f',
                  f'{size[0]/padded[0]:.9f}f', f'{size[1]/padded[1]:.9f}f', json.dumps(text),
                  '0', '33' if is_footer else '0', str(padded[0]*padded[1]*4)]
        catalog.append('{' + ','.join(fields) + '},')
        data = t3x.read_bytes()
        symbol = f'{bank_name}Data{i}'
        declaration = f'static constexpr unsigned char {symbol}[]={{\n'
        declaration += ''.join(' ' + ','.join(f'0x{b:02x}' for b in data[at:at+20]) + ',\n'
                               for at in range(0, len(data), 20))
        declarations.append(declaration + '};')
        bank.append(f' {{{json.dumps(path)},{symbol},sizeof({symbol})}},')
    if args.arcade_and_items:
        # The menu uses the actual HUD thumbnails directly from the shared pack.
        items = (include / 'race_assets.hpp').read_text().split('HudItems{{', 1)[1].split('}};', 1)[0]
        for i, path in enumerate(re.findall(r'"(textures/hud_item_\d+\.t3x)"', items)[:-1]):
            catalog.append(f'{{"item_switch_icon_{i}","{path}",64.f,64.f,1.f,1.f,"",0,0,16384}},')
    (include / (stem + '_labels.inc')).write_text('\n'.join(catalog) + '\n')
    (include / (stem + '_ink.hpp')).write_text(
        '#pragma once\n#include <cstddef>\nnamespace mkw {\n' + '\n'.join(declarations)
        + '\ninline constexpr struct {const char* path;const unsigned char* data;std::size_t size;} ' + bank_name + '[]={\n'
        + '\n'.join(bank) + '\n};\n}\n')
    print(f'Baked {len(labels)} captions and {len(footer)} footer labels using the Wii BRFNT')


if __name__ == '__main__':
    main()
