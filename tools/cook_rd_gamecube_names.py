#!/usr/bin/env python3
"""Cook prefix alternatives using the existing Wii font and license artwork."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess
import sys

from PIL import Image
from cook_race_hud import font_strings
from cook_menu_ui import font_style
from cook_menu_footer import footer_ink
from devkitpro import tool

ROOT = Path(__file__).resolve().parents[1]
TOKEN = re.compile(r'(?<![^ (])GCN(?=$|[ )])')
ROW = re.compile(r'^\{("(?:\\.|[^"\\])*"),("(?:\\.|[^"\\])*"),([^,]+),([^,]+),([^,]+),([^,]+),("(?:\\.|[^"\\])*"),(\d+),(\d+),(\d+)\},$', re.M)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    source = (ROOT/'include/mkw/menu_assets.hpp').read_text().split('inline constexpr UiSpriteInfo UiSprites[]={', 1)[1].split('};', 1)[0]
    for relative in re.findall(r'#include <mkw/([^>]+)>', source):
        if relative != 'rd_gamecube_names.inc':
            source += '\n' + (ROOT/'include/mkw'/relative).read_text()
    captions = {}
    for match in ROW.finditer(source):
        fields = match.groups()
        text = json.loads(fields[6])
        if TOKEN.search(text):
            assert fields[7] == '0', 'A new font needs its own original BRFNT'
            captions[text, int(fields[8])] = json.loads(fields[0]).startswith('rd_unlock_')
    font = ROOT.parent/'mkw-3ds-build/builder/assets/race-ui/Font/kart_kanji_font.brfnt'
    choices = {(TOKEN.sub(prefix, text), style): full for (text, style), full in captions.items()
               for prefix in ('NGC', 'GC')}
    # Settings labels use the full 51px source ink. Footer descriptions use
    # the shared 28px precoloured profile, matching the existing RD rows.
    choices.update({('GameCube', 0): True, ('Choose the GameCube name prefix.', 33): True})
    extension = ROOT/'assets/rd-unlock-source/tt_kart_extension_font.brfnt'
    metrics = {}
    star = font_strings(extension, ['\uf061'], metrics=metrics)['\uf061']
    fallbacks = {'\uf061': (star, metrics['\uf061']['origin'], metrics['\uf061']['advance'])}
    raw = font_strings(font, sorted({part for text, _ in choices for part in text.split('\n') if part}), fallback_glyphs=fallbacks)
    styles = []
    for line in (ROOT/'include/mkw/menu_text_styles.hpp').read_text().splitlines():
        if line.startswith('{0x'):
            codes = [int(s, 16) for s in re.findall(r'0x([0-9a-fA-F]+)u', line)]
            rgba = lambda c: [c>>24&255, c>>16&255, c>>8&255, c&255]
            styles.append(([rgba(c) for c in codes[:2]], [rgba(codes[2]), rgba(codes[4])]))
    lines, records = [], []
    for i, ((text, style), full) in enumerate(sorted(choices.items())):
        parts = text.split('\n')
        cell = raw[next(part for part in parts if part)].height
        image = Image.new('RGBA', (max(raw[part].width for part in parts if part), cell*len(parts)))
        for y, part in enumerate(parts):
            if part:
                image.alpha_composite(raw[part], ((image.width-raw[part].width)//2, y*cell))
        if style == 33:
            image = footer_ink(font_strings(font, [text], full_ink=True)[text])
        elif style:
            image = font_style(image, *styles[style-1])
        width, height = image.size
        scale = min(1, 1024/max(image.size)) if full else 18/cell
        size = max(1, math.ceil(width*scale)), max(1, round(height*scale))
        image = image.convert('RGBa').resize(size, Image.Resampling.LANCZOS).convert('RGBA')
        padded = tuple(max(8, 1 << (v-1).bit_length()) for v in size)
        canvas = Image.new('RGBA', padded)
        canvas.paste(image, (0, 0))
        key = f'rd_gamecube_text_{i:03d}'
        path = f'textures/ui_{key}.t3x'
        png = (out/path).with_suffix('.png')
        png.parent.mkdir(exist_ok=True)
        canvas.save(png)
        target = out/path
        subprocess.run([str(tool('tex3ds')), '-f', 'rgba8', '-z', 'lz11', '-o', str(target), str(png)], check=True, stdout=subprocess.DEVNULL)
        fields = [json.dumps(key), json.dumps(path), f'{width}.f', f'{height}.f',
                  f'{size[0]/padded[0]:.9f}f', f'{size[1]/padded[1]:.9f}f', json.dumps(text), '0', str(style), str(padded[0]*padded[1]*4)]
        lines.append('{'+','.join(fields)+'},')
        records.append(dict(key=key, path=path, text=text, style=style, width=width, height=height, sha256=hashlib.sha256(target.read_bytes()).hexdigest()))
    staged = out/'license-cards'
    subprocess.run([sys.executable, str(ROOT/'tools/configure_rd_license_headers.py'),
                    '--output', str(staged), '--scrolling', '--convert'],
                   check=True, stdout=subprocess.DEVNULL)
    receipt = json.loads((staged/'receipt.json').read_text())
    for prefix in ('NGC', 'GC'):
        for row in receipt['panels']:
            key = row['key']+'_'+prefix.lower()
            path = f'textures/ui_{key}.t3x'
            (out/path).write_bytes((staged/row['path']).read_bytes())
            lines.append(row['spriteRow'].replace('"'+row['key']+'"', '"'+key+'"', 1).replace(row['path'], path))
            records.append(dict(key=key, path=path, sha256=hashlib.sha256((out/path).read_bytes()).hexdigest()))
    (ROOT/'include/mkw/rd_gamecube_names.inc').write_text('\n'.join(lines)+'\n')
    header = ROOT/'include/mkw/menu_assets.hpp'
    text = header.read_text()
    if '#include <mkw/rd_gamecube_names.inc>' not in text:
        at = text.index('};', text.index('inline constexpr UiSpriteInfo UiSprites[]={'))
        header.write_text(text[:at]+'#include <mkw/rd_gamecube_names.inc>\n'+text[at:])
    (out/'receipt.json').write_text(json.dumps(dict(originalWiiFont=str(font), fontSHA256=hashlib.sha256(font.read_bytes()).hexdigest(), canonicalCaptionVariants=len(captions), cards=20, records=records), ensure_ascii=False, indent=2)+'\n')
    print('PASS', len(choices), 'caption alternatives and 20 card alternatives')


if __name__ == '__main__':
    main()
