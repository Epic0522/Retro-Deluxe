#!/usr/bin/env python3
"""Bake Graphics headings and complete setting labels from the Wii BRFNT."""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import re

from PIL import Image

from cook_menu_ui import font_style
from cook_race_hud import font_strings
from cook_race_items import cook_image_sprite

ROOT = Path(__file__).resolve().parents[1]


def strings(source, declaration):
    text = source.split(declaration, 1)[1].split(';', 1)[0]
    return [json.loads(value) for value in re.findall(r'"(?:[^"\\]|\\.)*"', text)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT/'build/rd-graphics-text')
    parser.add_argument('--header', type=Path, default=ROOT/'include/mkw/rd_graphics_text.inc')
    args = parser.parse_args()
    menu = (ROOT/'src/menu_ui.cpp').read_text()
    graphics = (ROOT/'include/mkw/graphics_settings.hpp').read_text()
    titles = strings(menu, 'GraphicsMenuTitles[]=')
    options = strings(menu, 'GraphicsOptionCaptions[][2]=')
    presets = strings(graphics, 'GraphicsPresetNames') + ['Custom']
    labels = titles + options + [line for preset in presets for line in (preset, preset + ' (Current)')]
    labels += strings(menu, 'LoadingCaptions[]=')
    assert len(titles) == 3 and len(options) == 14 and len(presets) == 5 and len(set(labels)) == len(labels)

    font = ROOT/'assets/rd-settings-source/kart_kanji_font.brfnt'
    rows, files = [], []
    for index, (caption, ink) in enumerate(font_strings(font, labels, full_ink=True).items()):
        # Preserve Wii glyph metrics in UiSpriteInfo. Storage uses a smaller
        # native-screen raster and a premultiplied filter for the outline.
        height = 28
        image = ink.convert('RGBa').resize((round(ink.width*height/ink.height), height),
                                           Image.Resampling.LANCZOS).convert('RGBA')
        sprite = cook_image_sprite(image, f'ui_rd_graphics_text_{index:02d}', args.output)
        key = 'rd_graphics_caption_' + caption
        gpu_bytes = sprite['padded'][0]*sprite['padded'][1]*4
        fields = [json.dumps(key), json.dumps(sprite['path']), f'{ink.width}.f', f'{ink.height}.f',
                  f"{sprite['u']:.9f}f", f"{sprite['v']:.9f}f", json.dumps(caption),
                  '0', '0', str(gpu_bytes)]
        rows.append('{' + ','.join(fields) + '},')
        files.append(dict(caption=caption, metrics=list(ink.size), gpuBytes=gpu_bytes,
                          sha256=sha256((args.output/sprite['path']).read_bytes()).hexdigest(), **sprite))

    shortcut = strings(menu, 'GraphicsShortcutCaption=')[0]
    ink = font_strings(font, [shortcut])[shortcut]
    menu_art = json.loads((ROOT/'sd-card/3ds/rd-3ds/models/menu-ui.json').read_text())
    # Reuse FileAdmin's caption and shadow materials for the two focus states.
    styles = sorted({pane['textStyle']
                     for group in ('license_edit_free', 'license_edit_select')
                     for pane in menu_art['panes'][group].values()
                     if pane.get('kind') == 'txt1'})
    for style_id in styles:
        style = menu_art['textStyles'][style_id-1]
        image = font_style(ink, style['colors'], style['vertices'])
        name = f'ui_rd_graphics_shortcut_{style_id}'
        sprite = cook_image_sprite(image, name, args.output)
        gpu_bytes = sprite['padded'][0]*sprite['padded'][1]*4
        fields = [json.dumps(name), json.dumps(sprite['path']), f'{ink.width}.f', f'{ink.height}.f',
                  f"{sprite['u']:.9f}f", f"{sprite['v']:.9f}f", json.dumps(shortcut),
                  '0', str(style_id), str(gpu_bytes)]
        rows.append('{' + ','.join(fields) + '},')
        files.append(dict(caption=shortcut, style=style_id, metrics=list(ink.size), gpuBytes=gpu_bytes,
                          sha256=sha256((args.output/sprite['path']).read_bytes()).hexdigest(), **sprite))

    args.header.write_text('// Generated whole Wii BRFNT text boxes for the Graphics menus.\n' +
                           '\n'.join(rows) + '\n')
    receipt = dict(font=str(font.relative_to(ROOT)), fontSHA256=sha256(font.read_bytes()).hexdigest(),
                   files=files)
    (args.output/'receipt.json').write_text(json.dumps(receipt, ensure_ascii=False, indent=2) + '\n')
    print(f'Cooked {len(files)} complete Graphics labels')


if __name__ == '__main__':
    main()
