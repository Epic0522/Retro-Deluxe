#!/usr/bin/env python3
"""Cook the RD-supplied title artwork into the existing title compositor."""
import hashlib
import json
from pathlib import Path
from PIL import Image, ImageFilter
from cook_race_items import decode_tpl,cook_image_sprite
from course_catalog import ROOT


# Wii ships preblurred artwork; it does not blur the title at runtime.
# RD's *_bokeboke inputs duplicate its sharp inputs. Recreate a static
# variant at native 832px width, calibrated against Wii's supplied pairs.
# Radius 6 is a measured visual match, not a recovered authoring parameter.
RETAIL_MATCH_BLUR_RADIUS = 6


def title_layer(sharp, supplied_blur, blurred):
    image = decode_tpl(supplied_blur if blurred else sharp)
    if blurred and supplied_blur.read_bytes() == sharp.read_bytes():
        return image.filter(ImageFilter.GaussianBlur(RETAIL_MATCH_BLUR_RADIUS)), True
    return image, False


def main():
    source = ROOT / 'assets/rd-ui'
    out = ROOT / 'build/rd-title'
    out.mkdir(parents=True, exist_ok=True)
    rows = []
    for index, (archive, art) in enumerate([('Title_U','mario0'),('Title','mario'),('Title','mario2'),('Title','peachi'),('Title','luigi'),('Title','koopa')]):
        for blurred in (False, True):
            folder = source / archive / 'title/timg'
            logo_folder = source / 'Title_U/title/timg'
            layers = [(folder / f'tt_title_screen_{art}.tpl',
                       folder / f'tt_title_screen_{art}_bokeboke.tpl', 140),
                      (logo_folder / 'tt_title_screen_title_rogo_r_only.tpl',
                       logo_folder / 'tt_title_screen_title_rogo_bokeboke.tpl', 0)]
            derive_scene = blurred and all(sharp.read_bytes() == supplied.read_bytes()
                                          for sharp, supplied, _ in layers)
            scene = Image.new('RGBA', (832,456), 'white')
            inputs, derived = [], []
            for sharp, supplied_blur, y in layers:
                if derive_scene:
                    image, synthesized = decode_tpl(sharp), True
                else:
                    image, synthesized = title_layer(sharp, supplied_blur, blurred)
                scene.alpha_composite(image, (0,y))
                inputs.append((supplied_blur if blurred else sharp, y))
                if synthesized:
                    derived.append(str(sharp.relative_to(ROOT)))
            if derive_scene:
                # RD splits a continuous background between the logo and art.
                # Blur before cropping/splitting to avoid a seam at y=140.
                scene = scene.filter(ImageFilter.GaussianBlur(RETAIL_MATCH_BLUR_RADIUS))
            key = f'ui_title_{"blur_scene" if blurred else "scene"}_{index}'
            result = cook_image_sprite(scene.crop((112,0,720,456)), key, out)
            result['sources'] = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p,_ in inputs}
            if derived:
                result['derived_blur'] = {
                    'method': 'GaussianBlur', 'radius_native_pixels': RETAIL_MATCH_BLUR_RADIUS,
                    'source_width': 832, 'sharp_sources': derived,
                    'composition_before_blur': derive_scene,
                    'policy': 'Static Wii-style asset; visually calibrated approximation',
                }
            rows.append(result)
    (out/'receipt.json').write_text(json.dumps(rows,indent=2)+'\n')
    print('RD title artwork',len(rows))


if __name__=='__main__':main()
