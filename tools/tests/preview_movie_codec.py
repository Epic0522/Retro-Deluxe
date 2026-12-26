"""Small codec regression for native tiling, word order and RGB channels."""
import numpy as np
from PIL import Image
import texture2ddecoder
from preview_etc1 import encode

image = Image.new('RGB', (16, 16))
colors = [(240, 20, 10), (10, 230, 20), (10, 20, 240), (220, 200, 30)]
for i, color in enumerate(colors):
    image.paste(color, (i % 2 * 8, i // 2 * 8, i % 2 * 8 + 8, i // 2 * 8 + 8))
native = encode(image)
tiles = np.frombuffer(native, np.uint8).reshape(2, 2, 2, 2, 8)
standard = tiles.transpose(0, 2, 1, 3, 4).reshape(-1, 8)[:, ::-1].copy().tobytes()
pixels = np.frombuffer(texture2ddecoder.decode_etc1(standard, 16, 16), np.uint8).reshape(16, 16, 4)[:, :, [2, 1, 0]]
for i, color in enumerate(colors):
    sample = pixels[i // 2 * 8 + 4, i % 2 * 8 + 4].astype(int)
    assert np.max(np.abs(sample - color)) < 20
print('PASS PICA ETC1 tile order, little-endian words and RGB channels')
