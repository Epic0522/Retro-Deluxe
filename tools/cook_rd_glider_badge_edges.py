#!/usr/bin/env python3
"""Feather the kart-paint rim into glider cloth, preserving the badge's interior."""
import argparse
from math import hypot
from pathlib import Path
import subprocess

from PIL import Image


def cloth_edge(badge):
    result = Image.new('RGBA', badge.size)
    pixel, out = badge.load(), result.load()
    x0, y0, x1, y1 = badge.getbbox()
    center_x, center_y = (x0+x1)/2, (y0+y1)/2
    radius_x, radius_y = (x1-x0)/2, (y1-y0)/2
    # The stock whole-kart texture includes a painted outline around the
    # plate. Fade over that ring and pull the feather RGB from the badge side.
    inner = (radius_x-4.25, radius_y-4.25)
    outer = (radius_x-1.75, radius_y-1.75)
    for y in range(y0, y1):
        for x in range(x0, x1):
            dx, dy = x+.5-center_x, y+.5-center_y
            near = hypot(dx/inner[0], dy/inner[1])
            far = hypot(dx/outer[0], dy/outer[1])
            if far >= 1:
                continue
            r, g, b, alpha = pixel[x, y]
            if near > 1:
                fraction = (1-far)/(near-far)
                coverage = fraction*fraction*(3-2*fraction)
                sx, sy = int(center_x+dx*.96/near), int(center_y+dy*.96/near)
                r, g, b, _ = pixel[sx, sy]
                alpha = min(254, round(alpha*coverage))
            out[x, y] = (*((v*alpha+127)//255 for v in (r, g, b)), alpha)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('originals', type=Path, help='RGBA Wii badge crops before premultiplication')
    parser.add_argument('output', type=Path)
    parser.add_argument('--tex3ds', default='tex3ds')
    args = parser.parse_args()
    images = sorted(args.originals.glob('rd_glider_emblem_*.png'))
    assert len(images) == 26
    args.output.mkdir(parents=True, exist_ok=True)
    for source in images:
        badge = Image.open(source).convert('RGBA')
        assert badge.size == (64, 32)
        result = cloth_edge(badge)
        pixels, original = result.get_flattened_data(), badge.get_flattened_data()
        assert sum(pixel[3] == 255 for pixel in pixels) > 800
        assert all(new == old for new, old in zip(pixels, original) if new[3] == 255)
        assert all(max(r,g,b) <= a for r,g,b,a in pixels)
        png = args.output/source.name
        result.save(png)
        subprocess.run([args.tex3ds, '-f', 'rgba8', '-z', 'lz11',
                        '-o', str(png.with_suffix('.t3x')), str(png)],
                       stdout=subprocess.DEVNULL, check=True)
    print(f'PASS {len(images)} badges with feathered premultiplied outer texels and original opaque badge ink')


if __name__ == '__main__':
    main()
