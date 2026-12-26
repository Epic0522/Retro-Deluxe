#!/usr/bin/env python3
"""Cook the additional RD race textures and the anti-gravity entry cue."""
import argparse
import hashlib
import json
import struct
import subprocess
from pathlib import Path
from zipfile import ZipFile

from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser()
parser.add_argument("--n64", type=Path, required=True)
parser.add_argument("--font", type=Path, required=True)
parser.add_argument("--feather", type=Path, required=True)
parser.add_argument("--hover", type=Path, required=True)
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()

output = args.output / "textures"
output.mkdir(parents=True, exist_ok=True)
tex3ds = "/opt/devkitpro/tools/bin/tex3ds"
inputs = {}


def record_input(path):
    inputs[str(path)] = hashlib.sha256(path.read_bytes()).hexdigest()


def cook(name, im, width, height, *, native=False):
    im = im.convert("RGBA")
    bounds = im.getchannel("A").getbbox()
    if not bounds:
        raise ValueError(f"{name} is fully transparent")
    if native:
        if im.size != (width, height):
            raise ValueError(f"{name} does not match its native dimensions")
        sheet = im
    else:
        im = im.crop(bounds)
        im.thumbnail((width - 4, height - 4), Image.Resampling.LANCZOS)
        sheet = Image.new("RGBA", (width, height))
        sheet.paste(im, ((width - im.width) // 2, (height - im.height) // 2))
    png = args.output / f"{name}.png"
    sheet.save(png)
    subprocess.run([tex3ds, "-f", "rgba8888", "-z", "auto", "-o", str(output / f"{name}.t3x"), str(png)], check=True)


def read_texture(zip_file, name):
    data = zip_file.read(name)
    if data[4:8] != b"XETO":
        raise ValueError(name)
    fmt, width, height, size = struct.unpack_from("<4I", data, 64)
    pixels = data[80:80 + size]
    if len(pixels) != size:
        raise ValueError(name)
    return fmt, width, height, pixels


def decode_rgba16(data):
    palette = []
    for value, in struct.iter_unpack(">H", data):
        palette.append(tuple(((value >> bit) & 31) * 255 // 31 for bit in (11, 6, 1)) + (255 * (value & 1),))
    return palette


with ZipFile(args.n64) as archive:
    _, _, _, palette_data = read_texture(archive, "textures/some_data/gTLUTOnomatopoeia")
    palette = decode_rgba16(palette_data)
    prefix = "textures/other_textures/"
    for name, sprite in [("crash", "Crash"), ("spin", "Whrrrr"), ("land", "Poomp")]:
        # Original Crash is stacked. Whrrrr and Poomp use adjacent quads.
        vertical = name == "crash"
        combined = Image.new("RGBA", (64, 64) if vertical else (128, 32))
        for i in range(2):
            fmt, w, h, data = read_texture(archive, f"{prefix}gTextureOnomatopoeia{sprite}{i+1}")
            if (fmt, w, h) != (4, 64, 32):
                raise ValueError(name)
            image = Image.new("RGBA", (w, h))
            image.putdata([palette[x] for x in data])
            combined.paste(image, (0, i * 32) if vertical else (i * 64, 0))
        cook(f"rd_comic_{name}", combined, *combined.size, native=True)
    fmt, w, h, data = read_texture(archive, prefix + "boing_exclamation")
    if fmt != 8 or len(data) != w*h:
        raise ValueError("Boing uses IA8")
    image = Image.new("RGBA", (w, h))
    image.putdata([(17 * (v >> 4),) * 3 + (17 * (v & 15),) for v in data])
    cook("rd_comic_hop", image, 64, 32, native=True)
    for word, key in [("v", "texture_69B03C"), ("e", "texture_69B140")]:
        fmt, w, h, data = read_texture(archive, prefix + key)
        if fmt != 6 or len(data) != w*h:
            raise ValueError("Drift words use I8")
        image = Image.new("RGBA", (w, h))
        image.putdata([(255, 255, 255, intensity) for intensity in data])
        cook(f"rd_comic_{word}", image, w, h, native=True)

for name, label, color in [("bomb", "BOOOM", "#ffe446"), ("blue", "KABOOOM", "#3eafff")]:
    font = ImageFont.truetype(str(args.font), 32)
    image = Image.new("RGBA", (256, 64))
    draw = ImageDraw.Draw(image)
    draw.text((128, 32), label, font=font, anchor="mm", fill=color, stroke_width=2, stroke_fill="#152232")
    cook(f"rd_comic_{name}", image, 128, 32)

def feather_icon(image):
    image = image.convert("RGBA")
    # The supplied 16×16 reference has an opaque black matte and a detached
    # white strip in its last two rows. The feather itself is red and white.
    if image.size == (16, 16) and all(
        image.getpixel((x, y)) == ((255, 255, 255, 255) if y == 14 else (0, 0, 0, 255))
        for y in (14, 15) for x in range(16)
    ):
        image = image.crop((0, 0, 16, 14))
        for y in range(image.height):
            for x in range(image.width):
                if image.getpixel((x, y)) == (0, 0, 0, 255):
                    image.putpixel((x, y), (0, 0, 0, 0))
    image = image.crop(image.getchannel("A").getbbox())
    factor = min(48 // image.width, 48 // image.height)
    if factor > 0:
        image = image.resize((image.width * factor, image.height * factor), Image.Resampling.NEAREST)
    else:
        image.thumbnail((48, 48), Image.Resampling.NEAREST)
    sheet = Image.new("RGBA", (64, 64))
    sheet.paste(image, ((64 - image.width) // 2, (64 - image.height) // 2))
    return sheet


with Image.open(args.feather) as feather:
    cook("hud_item_19", feather_icon(feather), 64, 64, native=True)

subprocess.run(["ffmpeg", "-nostdin", "-y", "-loglevel", "error", "-i", str(args.hover), "-ac", "1", "-ar", "32728",
                "-af", "volume=0.80", "-f", "s16le", str(output / "rd_hover_enter.bin")], check=True)
for path in (args.n64, args.font, args.feather, args.hover):
    record_input(path)
files = {str(path.relative_to(args.output)): hashlib.sha256(path.read_bytes()).hexdigest()
         for path in sorted(output.iterdir())}
(args.output / "receipt.json").write_text(json.dumps({"inputs": inputs, "assets": files}, indent=2) + "\n")
