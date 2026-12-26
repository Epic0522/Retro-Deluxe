#!/usr/bin/env python3
"""Split the supplied title artwork into aligned glyph states and one UI atlas."""
import hashlib
import json
from pathlib import Path
import subprocess

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'assets/retro-deluxe-title'
OUT = ROOT / 'build/rd-title-logo'
STATES = ['class', 'evo', 'moder']
LETTERS = 'RETRODELUXE'
SCALE = .32


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / 'letters').mkdir(exist_ok=True)
    (OUT / 'textures').mkdir(exist_ok=True)
    images = [np.array(Image.open(SOURCE / (name + '.png')).convert('RGBA'))
              for name in STATES]
    pieces = []
    for name, image in zip(STATES, images):
        # Warm-coloured letter faces provide eleven unambiguous seeds. Expand
        # those seeds through the shared outline/shadow without losing pixels.
        faces = ((image[:, :, 0].astype(int) - image[:, :, 2].astype(int) > 65)
                 & (image[:, :, 3] > 200))
        labels, _ = ndimage.label(faces)
        objects = ndimage.find_objects(labels)
        components = [(box[1].start, index + 1) for index, box in enumerate(objects)
                      if (labels[box] == index + 1).sum() > 300]
        components.sort()
        assert len(components) == len(LETTERS)
        seeds = np.zeros(labels.shape, np.uint8)
        for letter, (_, label) in enumerate(components, 1):
            seeds[labels == label] = letter
        nearest = ndimage.distance_transform_edt(seeds == 0, return_distances=False,
                                                 return_indices=True)
        owners = seeds[tuple(nearest)]
        state = []
        rebuilt = np.zeros_like(image)
        for letter in range(1, 12):
            part = image.copy()
            part[owners != letter] = 0
            rebuilt += part
            state.append(Image.fromarray(part))
        assert np.array_equal(rebuilt[image[:, :, 3] > 0], image[image[:, :, 3] > 0])
        pieces.append(state)

    atlas = Image.new('RGBA', (512, 512))
    rows = []
    metadata = []
    for letter, character in enumerate(LETTERS):
        bounds = [state[letter].getbbox() for state in pieces]
        box = (min(b[0] for b in bounds), min(b[1] for b in bounds),
               max(b[2] for b in bounds), max(b[3] for b in bounds))
        width = round((box[2] - box[0]) * SCALE)
        height = round((box[3] - box[1]) * SCALE)
        assert width <= 60 and height <= 60
        states = []
        for state, name in enumerate(STATES):
            native = pieces[state][letter].crop(box)
            native.save(OUT / 'letters' / f'{letter:02d}-{character}-{name}.png')
            # RGBa keeps dark transparent pixels from creating a filter halo.
            reduced = native.convert('RGBa').resize((width, height), Image.Resampling.LANCZOS).convert('RGBA')
            cell = letter * 3 + state
            x, y = cell % 8 * 64 + 2, cell // 8 * 64 + 2
            atlas.paste(reduced, (x, y))
            states.append([x / 512, y / 512, (x + width) / 512, (y + height) / 512])
        metadata.append(dict(index=letter, letter=character, sourceBox=box,
                             size=[width, height], uv=states))
        uv = ','.join('{' + ','.join(f'{v:.9f}f' for v in state) + '}' for state in states)
        rows.append('{' + f'{box[0]}.f,{box[1]}.f,{box[2]-box[0]}.f,{box[3]-box[1]}.f,'
                    + '{{' + uv + '}}' + '},')

    main_image = Image.open(SOURCE / 'mk.png').convert('RGBA')
    main_box = main_image.getbbox()
    main_size = (504, round((main_box[3] - main_box[1]) * 504 / 1600))
    main_tile = main_image.crop(main_box).convert('RGBa').resize(main_size, Image.Resampling.LANCZOS).convert('RGBA')
    assert main_size[1] <= 64
    atlas.paste(main_tile, (4, 328))
    png = OUT / 'textures/ui_rd_title_atlas.png'
    atlas.save(png)
    texture = png.with_suffix('.t3x')
    subprocess.run(['/opt/devkitpro/tools/bin/tex3ds', '-f', 'rgba8', '-z', 'none',
                    '-o', str(texture), str(png)], check=True)
    header = ROOT / 'include/mkw/menu_assets.hpp'
    text = '\n'.join(line for line in header.read_text().split('\n')
                     if not line.startswith('{"rd_title_atlas",'))
    text = text.replace('inline constexpr UiSpriteInfo UiSprites[]={\n',
                        'inline constexpr UiSpriteInfo UiSprites[]={\n'
                        '{"rd_title_atlas","textures/ui_rd_title_atlas.t3x",512.f,512.f,1.f,1.f,"",0,0,1048576},\n')
    header.write_text(text)
    main_uv = [4 / 512, 328 / 512, (4 + main_size[0]) / 512, (328 + main_size[1]) / 512]
    generated = ('#pragma once\n#include <array>\nnamespace mkw {\n'
                 'struct UiTitleLetter {float x,y,w,h;std::array<std::array<float,4>,3> uv;};\n'
                 'inline constexpr UiTitleLetter UiTitleLetters[]={\n' + '\n'.join(rows) + '\n};\n'
                 'inline constexpr std::array<float,4> UiTitleMainUv={'
                 + ','.join(f'{v:.9f}f' for v in main_uv) + '};\n'
                 f'inline constexpr std::array<float,4> UiTitleMainBox={{{main_box[0]}.f,{main_box[1]}.f,{main_box[2]-main_box[0]}.f,{main_box[3]-main_box[1]}.f}};\n'
                 f'inline constexpr std::array<float,4> UiTitleBounds={{0.f,{main_box[1]}.f,1600.f,{max(g["sourceBox"][3] for g in metadata)-main_box[1]}.f}};\n'
                 '}\n')
    (ROOT / 'include/mkw/title_logo_assets.hpp').write_text(generated)
    receipt = dict(inputs={name + '.png': sha(SOURCE / (name + '.png'))
                           for name in ['mk', *STATES]},
                   glyphs=metadata, mainBox=main_box, mainUv=main_uv,
                   sourcePixelsReconstructed=True, states=STATES, sharedGpuBytes=1048576,
                   files=[dict(path='textures/' + texture.name, bytes=texture.stat().st_size, sha256=sha(texture))])
    (OUT / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print('PASS 33 source glyph cuts, exact native reassembly, one shared 1MiB title atlas')


if __name__ == '__main__':
    main()
