#!/usr/bin/env python3
"""Cook the shared screen-space CRT overlay for the title's 100x120 cells."""
import hashlib
import json
import math
from pathlib import Path
import subprocess

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/rd-title-crt'
WIDTH, HEIGHT = 100, 120


def main():
    # Bilinear sampling reaches beyond the100x120 content rectangle,
    # including the opposite edge under the UI sampler's repeat mode.
    image = Image.new('RGBA', (128, 128), (3, 4, 5, 255))
    pixels = image.load()
    for y in range(HEIGHT):
        for x in range(WIDTH):
            nx = (x + .5 - WIDTH / 2) / (WIDTH / 2 - 2)
            ny = (y + .5 - HEIGHT / 2) / (HEIGHT / 2 - 2)
            # A bowed superellipse gives a tube face curved sides as well
            # as corners. Its outline and raster share the same glass basis.
            glass_x = nx / (1 - .055 * ny * ny)
            glass_y = ny / (1 - .045 * nx * nx)
            tube = (abs(glass_x) ** 3.4 + abs(glass_y) ** 3.4) ** (1 / 3.4)
            if tube >= 1:
                pixels[x, y] = (3, 4, 5, 255)
                continue
            # The narrow inner rim changes brightness across the glass.
            if tube > .955:
                bevel = round(8 + 16 * max(0, -.5 * glass_x - glass_y))
                pixels[x, y] = (bevel, bevel + 1, bevel + 2, 245)
                continue
            vignette = min(.72, .09 * (nx * nx + ny * ny) + .42 * tube ** 6)
            raster_y = (y + .5 - HEIGHT / 2) / (1 + .13 * nx * nx) + HEIGHT / 2
            scanline = .19 * (.5 - .5 * math.cos(2 * math.pi * raster_y / 2.7))
            opacity = 1 - (1 - vignette) * (1 - scanline) * .94
            phosphor = [(18, 2, 2), (2, 16, 2), (2, 3, 18)][x % 3]
            reflection = .10 * math.exp(-((nx + .42) / .55) ** 2
                                         - ((ny + .62) / .65) ** 2)
            color = tuple(round(c * (1 - reflection) + 210 * reflection)
                          for c in phosphor)
            pixels[x, y] = (*color, round(opacity * 255))
    OUT.mkdir(parents=True, exist_ok=True)
    folder = OUT / 'textures'
    folder.mkdir(exist_ok=True)
    png = folder / 'ui_title_crt_mask.png'
    texture = png.with_suffix('.t3x')
    image.save(png)
    subprocess.run(['/opt/devkitpro/tools/bin/tex3ds', '-f', 'rgba8', '-z', 'none',
                    '-o', str(texture), str(png)], check=True)
    header = ROOT / 'include/mkw/menu_assets.hpp'
    text = header.read_text()
    row = ('{"title_crt_mask","textures/ui_title_crt_mask.t3x",100.f,120.f,'
           '0.78125f,0.9375f,"",0,0,65536},\n')
    text = '\n'.join(line for line in text.split('\n')
                     if not line.startswith('{"title_crt_mask",'))
    text = text.replace('inline constexpr UiSpriteInfo UiSprites[]={\n',
                        'inline constexpr UiSpriteInfo UiSprites[]={\n' + row)
    header.write_text(text)
    record = dict(name='title_crt_mask', path='textures/' + texture.name,
                  width=WIDTH, height=HEIGHT, padded=[128, 128], gpuBytes=65536,
                  sha256=hashlib.sha256(texture.read_bytes()).hexdigest(),
                  bytes=texture.stat().st_size, policy='Bowed CRT mask with opaque matching border padding for subpixel bilinear/repeat sampling')
    (OUT / 'receipt.json').write_text(json.dumps(record, indent=2) + '\n')
    print('PASS shared CRT mask', texture)


if __name__ == '__main__':
    main()
