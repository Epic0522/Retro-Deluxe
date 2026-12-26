#!/usr/bin/env python3
"""Cook RD's race hit-notification art and render its two 400x240 previews."""

import argparse
from math import cos, pi, sin
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "vendor/gclib"))
from cook_race_effects import Emitter, entries, texture
from cook_race_items import decode_tpl
from devkitpro import tool

ART = {
    "Badge": (2, 2, 56, 46),
    "Spark": (2, 51, 26, 26),
    "Hit": (2, 80, 33, 14),
    "Ouch": (2, 97, 47, 15),
}
ATLAS = (64, 128)
PROFILE = ((5, 18, 24), (28, 17, 25))
ORIGIN = (19, 71)


def badge():
    scale = 4
    image = Image.new("RGBA", (56 * scale, 46 * scale))
    draw = ImageDraw.Draw(image)

    def points(rx, ry, dx=0, dy=0):
        corners = []
        for tooth in range(14):
            angle = tooth * 2 * pi / 14 - pi / 14
            for offset, depth in ((-.18, .84), (0, 1), (.18, .84)):
                a = angle + offset
                corners.append(((28 + dx + cos(a) * rx * depth) * scale,
                                (23 + dy + sin(a) * ry * depth) * scale))
        return corners

    draw.polygon(points(26.1, 22.4, dy=1.0), fill=(13, 16, 27, 144))
    draw.polygon(points(26, 22), fill=(15, 21, 36, 247))
    draw.polygon(points(24.9, 20.9), fill=(102, 130, 146, 225))
    draw.polygon(points(23.8, 19.8), fill=(33, 47, 62, 244))
    return image.resize((56, 46), Image.Resampling.LANCZOS)


def label(font_file, words, fill, size, angle):
    font = ImageFont.truetype(str(font_file), 112)
    l, t, r, b = font.getbbox(words, stroke_width=7)
    image = Image.new("RGBA", (r - l + 30, b - t + 40))
    ImageDraw.Draw(image).text((15 - l, 18 - t), words, font=font, fill=fill,
                              stroke_width=7, stroke_fill=(13, 20, 24, 255))
    image = image.rotate(angle, Image.Resampling.BICUBIC, expand=True)
    image = image.crop(image.getbbox())
    image.thumbnail((size[0] * 4, size[1] * 4), Image.Resampling.LANCZOS)
    result = Image.new("RGBA", (size[0] * 4, size[1] * 4))
    result.alpha_composite(image, ((result.width - image.width)//2, (result.height - image.height)//2))
    return result.resize(size, Image.Resampling.LANCZOS)


def spark(work):
    import os
    initial = os.environ.get("MKW_EFFECT_DEBUG_PNG")
    source = ROOT / "assets/common/Effect/RKRace.breff"
    br = source.read_bytes()
    reft = source.with_suffix(".breft").read_bytes()
    emitter = Emitter(br, entries(br), "rk_hitA")
    name = emitter.textures[0]
    try:
        os.environ["MKW_EFFECT_DEBUG_PNG"] = "1"
        decoded = texture(reft, entries(reft), name, work)[0]
    finally:
        if initial is None:
            del os.environ["MKW_EFFECT_DEBUG_PNG"]
        else:
            os.environ["MKW_EFFECT_DEBUG_PNG"] = initial
    original = Image.open(work / (decoded + ".png")).convert("RGBA")
    tinted = Image.new("RGBA", original.size, (255, 224, 66, 255))
    tinted.putalpha(original.getchannel("A").point(lambda a: round(255 * (a / 255) ** .63)))
    return tinted.resize((26, 26), Image.Resampling.LANCZOS)


def preview(assets, ui, output):
    def source_sprite(name, size, face=False):
        im = decode_tpl(ui / (name + ".tpl")).convert("RGBA")
        if face:
            im = im.resize((28, 28), Image.Resampling.LANCZOS)
        return im.resize((size, size), Image.Resampling.LANCZOS)

    examples = (("Hit", "tt_item_kame_red", "st_catherine_32x32", (113, 142, 149)),
                ("Ouch", "tt_item_banana", "st_baby_luigi_32x32", (42, 55, 70)))
    full = Image.new("RGB", (800, 240))
    detail = Image.new("RGBA", (56*2, 50), (0, 0, 0, 0))
    for i, (kind, item, face, color) in enumerate(examples):
        card = Image.new("RGBA", (56, 50))
        card.alpha_composite(assets["Badge"], (0, 4))
        card.alpha_composite(assets["Spark"], (15, 16))
        for name, (x, y, size) in zip((item, face), PROFILE):
            card.alpha_composite(source_sprite(name, size, name == face), (x, y))
        word = assets[kind]
        card.alpha_composite(word, ((56 - word.width) // 2, 0))
        screen = Image.new("RGBA", (400, 240), color + (255,))
        screen.alpha_composite(card, ORIGIN)
        full.paste(screen.convert("RGB"), (400 * i, 0))
        detail.alpha_composite(card, (56 * i, 0))
    full.save(output / "preview-400x240-pair.png")
    detail.resize((448, 200), Image.Resampling.NEAREST).save(output / "preview-detail.png")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", type=Path, required=True)
    parser.add_argument("--retail-ui", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--header", type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="rd-badge-art-") as temporary:
        work = Path(temporary)
        assets = {
            "Badge": badge(),
            "Spark": spark(work),
            "Hit": label(args.font, "HIT!", (188, 255, 95), ART["Hit"][2:], 5),
            "Ouch": label(args.font, "OUCH!", (255, 159, 57), ART["Ouch"][2:], -3),
        }
        atlas = Image.new("RGBA", ATLAS)
        for key, (x, y, w, h) in ART.items():
            assert assets[key].size == (w, h)
            atlas.alpha_composite(assets[key], (x, y))
        atlas.save(args.output / "badge-atlas.png")
        encoded = work / "badge.t3x"
        subprocess.run([str(tool("tex3ds")), "-f", "rgba8", "-z", "auto", "-o", str(encoded),
                        str(args.output / "badge-atlas.png")], check=True)
        data = encoded.read_bytes()
        body = ["// Generated by tools/cook_rd_hit_badge.py.",
                "// Letterforms: Super Mario 256 by fsuarez913 (DaFont).",
                "#pragma once", "#include <cstdint>", "namespace mkw {",
                "struct HitBadgeRect {float x,y,w,h;};",
                f"inline constexpr float HitBadgeAtlasW={ATLAS[0]},HitBadgeAtlasH={ATLAS[1]};"]
        for name, (x, y, w, h) in ART.items():
            body.append(f"inline constexpr HitBadgeRect HitBadge{name}{{{x},{y},{w},{h}}};")
        body.append("inline constexpr std::uint8_t HitBadgeTextureData[]{")
        for i in range(0, len(data), 24):
            body.append("    " + ",".join(map(str, data[i:i+24])) + ",")
        body.extend(("};", "} // namespace mkw"))
        args.header.write_text("\n".join(body)+"\n")
        preview(assets, args.retail_ui, args.output)
        print(f"Badge atlas: {ATLAS[0]}x{ATLAS[1]}, {len(data)} encoded bytes")


if __name__ == "__main__":
    main()
