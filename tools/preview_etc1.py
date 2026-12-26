"""Encode opaque preview frames into PICA's tiled, little-endian ETC1 layout."""
import etcpak
import numpy as np


def encode(image):
    width, height = image.size
    if width % 8 or height % 8:
        raise ValueError('PICA movie dimensions must be multiples of eight')
    blocks = etcpak.compress_etc1_rgb(image.convert('RGBA').tobytes(), width, height)
    # The compressor emits row-major, big-endian 4x4 blocks. PICA stores
    # four such blocks inside each 8x8 tile, with little-endian block words.
    rows = np.frombuffer(blocks, np.uint8).reshape(height // 8, 2, width // 8, 2, 8)
    return rows.transpose(0, 2, 1, 3, 4).reshape(-1, 8)[:, ::-1].copy().tobytes()
