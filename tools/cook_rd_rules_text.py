#!/usr/bin/env python3
"""Cook the VS value labels and missing descriptions from the Wii menu font."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

from PIL import Image

from cook_menu_footer import footer_ink
from cook_race_hud import font_strings
from devkitpro import tool

ROOT = Path(__file__).resolve().parents[1]
STRING = r'"(?:[^"\\]|\\.)*"'
STRING_OR_OTHER = re.compile(STRING)
FOOTER_ROW = re.compile(r'^\{"footer_caption_[^"]+","[^"]+",[^,]+,[^,]+,[^,]+,[^,]+,(' + STRING + r'),', re.M)


def strings(code):
    return [json.loads(match.group()) for match in STRING_OR_OTHER.finditer(code)]


def literal_descriptions(source, menu):
    captions = set()
    for body in re.findall(r'const char\* (?:Rd\w+Help|Ui(?:\w+)?Help\w*)\[\]\s*=\s*\{(.*?)\};',
                           source + '\n' + menu, re.S):
        captions.update(strings(body))
    for value in re.findall(r'Rd\w+Help\s*=\s*(' + STRING + r')', source):
        captions.add(json.loads(value))
    for value in re.findall(r'\bhelp\s*=\s*(' + STRING + r')', source):
        captions.add(json.loads(value))
    for value in re.findall(r'\bc\.chrome\(' + STRING + r',\s*(' + STRING + r')', source):
        captions.add(json.loads(value))
    return captions


def course_descriptions(catalog):
    choices, bases = catalog.split('RaceCourseNames[]={', 1)
    names = set(strings(bases.split('};', 1)[0]))
    names.update(json.loads(name) for name in re.findall(r'^\{(' + STRING + r'),static_cast<Kinoko::Course>', choices, re.M))
    prefixes = {
        'GCN': ('NGC', 'GCN', 'GC'), 'SW': ('SW', 'NS'), 'SW2': ('SW2', 'NS2'),
        'GP': ('GP', 'ARC'), 'GP2': ('GP2', 'ARC'), 'GPDX': ('GPDX', 'ARC'),
        'Tour': ('TOUR',),
    }
    descriptions = set()
    for name in names:
        prefix, _, rest = name.partition(' ')
        descriptions.update(f'{label} {rest}' for label in prefixes.get(prefix, (prefix,)))
        if not rest:
            descriptions.discard(name + ' ')
            descriptions.add(name)
    return descriptions


def save_texture(image, key, caption, style, metrics, output):
    w, h = image.size
    padded = tuple(max(8, 1 << (dimension - 1).bit_length()) for dimension in image.size)
    canvas = Image.new('RGBA', padded)
    canvas.paste(image, (0, 0))
    # The lookup key can contain spaces and punctuation. The filesystem path
    # contains only the stable digest of the text.
    short = hashlib.sha256(caption.encode()).hexdigest()[:16]
    stem = ('footer_rd_' if style else 'rule_value_') + short
    path = f'textures/ui_{stem}.t3x'
    (output / path).parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory() as directory:
        png = Path(directory) / 'caption.png'
        canvas.save(png)
        subprocess.run([str(tool('tex3ds')), '-f', 'rgba8', '-z', 'lz11',
                        '-o', str(output / path), str(png)], check=True, stdout=subprocess.DEVNULL)
    row = [json.dumps(key), json.dumps(path), f'{metrics[0]}.f', f'{metrics[1]}.f',
           f'{w/padded[0]:.9f}f', f'{h/padded[1]:.9f}f', json.dumps(caption),
           '0', str(style), str(padded[0]*padded[1]*4)]
    return '{' + ','.join(row) + '},', {
        'caption': caption, 'key': key, 'path': path, 'raster': [w, h],
        'sha256': hashlib.sha256((output / path).read_bytes()).hexdigest(),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT/'build/rd-rules-text')
    parser.add_argument('--source-root', type=Path, default=ROOT)
    parser.add_argument('--header', type=Path, default=ROOT/'include/mkw/rd_rules_text.inc')
    args = parser.parse_args()
    include = args.source_root/'include/mkw'
    menu = (include/'menu_assets.hpp').read_text()
    source = (args.source_root/'src/menu_ui.cpp').read_text()
    catalog = (include/'course_catalog.hpp').read_text()
    existing = set()
    for name in re.findall(r'#include <mkw/([^>]+\.inc)>', menu):
        if name != 'rd_rules_text.inc':
            existing.update(json.loads(value) for value in FOOTER_ROW.findall((include/name).read_text()))
    descriptions = literal_descriptions(source, menu) | course_descriptions(catalog)
    # These help literals are used in conditional expressions alongside the
    # retail indexed arrays.
    descriptions.update(('Manage added features.', 'Race at 200cc with faster karts and items.'))
    descriptions.discard('')
    missing = sorted(descriptions - existing)
    modes = strings((include/'item_mode.hpp').read_text().split('VsItemLabels{', 1)[1].split('}', 1)[0])
    counts = (include/'menu_ui.hpp').read_text().split('UiVsRaceCounts[]={', 1)[1].split('}', 1)[0]
    # Keep the shipped Races: 4 art as the reference for the other values.
    values = modes + ['Races: ' + count.strip() for count in counts.split(',') if count.strip() != '4']
    font = ROOT/'assets/rd-settings-source/kart_kanji_font.brfnt'
    ink = font_strings(font, missing, full_ink=True)
    rows, files = [], []
    for caption in missing:
        image = footer_ink(ink[caption])
        row, record = save_texture(image, 'footer_caption_rd_' + caption, caption, 33, image.size, args.output)
        rows.append(row)
        files.append(record)
    for caption, raw in font_strings(font, values).items():
        h = 16
        image = raw.convert('RGBa').resize((round(raw.width*h/raw.height), h),
                                           Image.Resampling.LANCZOS).convert('RGBA')
        row, record = save_texture(image, 'rule_value_caption_' + caption, caption, 0, raw.size, args.output)
        rows.append(row)
        files.append(record)
    assert len({row['path'] for row in files}) == len(files)
    args.header.write_text('// Generated Wii BRFNT menu captions.\n' + '\n'.join(rows) + '\n')
    (args.output/'receipt.json').write_text(json.dumps({
        'fontSHA256': hashlib.sha256(font.read_bytes()).hexdigest(),
        'existingDescriptions': sorted(descriptions & existing),
        'newDescriptions': len(missing), 'ruleValues': values, 'files': files,
    }, indent=2) + '\n')
    print(f'Cooked {len(missing)} descriptions and {len(values)} VS values')


if __name__ == '__main__':
    main()
