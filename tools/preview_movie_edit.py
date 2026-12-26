"""Copy or replace preview atlas rectangles while preserving shared ETC1 neighbours."""
import numpy as np
import texture2ddecoder
from PIL import Image
from preview_etc1 import encode
from halve_menu_movies import decode


def patch_region(raw, width, height, rectangle, image):
    x, y, w, h = rectangle
    assert x % 8 == 0 and w % 8 == 0
    first, end = y // 8 * 8, (y + h + 7) // 8 * 8
    atlas = np.frombuffer(raw, np.uint8).reshape(height // 8, width // 8, 32).copy()
    if y % 8 == 0 and h % 8 == 0:
        atlas[y // 8:(y+h) // 8, x // 8:(x+w) // 8] = np.frombuffer(encode(image), np.uint8).reshape(h // 8, w // 8, 32)
        return atlas.tobytes()
    original = decode(raw, width, height)
    patch = original.crop((x, first, x+w, end)).convert('RGB')
    patch.paste(image, (0, y-first))
    encoded = np.frombuffer(encode(patch), np.uint8).reshape((end-first) // 8, w // 8, 32)
    desired = np.asarray(patch, dtype=np.int32)
    for row in range((end-first) // 8):
        for col in range(w // 8):
            for block in range(4):
                bx, by = block % 2 * 4, block // 2 * 4
                top = first + row * 8 + by
                mask = np.array([y <= top+r < y+h for r in range(4)])
                at = block * 8
                if mask.all():
                    atlas[first//8+row, x//8+col, at:at+8] = encoded[row, col, at:at+8]
                elif mask.any():
                    old = atlas[first//8+row, x//8+col, at:at+8].tobytes()
                    word = int.from_bytes(old, 'little')
                    base = word & ~0xffffffff
                    palettes = []
                    for selector in range(4):
                        bits = (0xffff if selector & 1 else 0) | (0xffff0000 if selector & 2 else 0)
                        pixels = texture2ddecoder.decode_etc1((base | bits).to_bytes(8, 'big'), 4, 4)
                        palettes.append(np.frombuffer(pixels, np.uint8).reshape(4,4,4)[:,:,[2,1,0]].astype(np.int32))
                    for py_value in np.flatnonzero(mask):
                        py = int(py_value)
                        for px in range(4):
                            rgb = desired[row*8+by+py, col*8+bx+px]
                            selector = min(range(4), key=lambda s: int(((palettes[s][py,px]-rgb)**2).sum()))
                            bit = px*4+py
                            word &= ~((1 << bit) | (1 << (bit+16)))
                            word |= (selector & 1) << bit | ((selector >> 1) & 1) << (bit+16)
                    atlas[first//8+row, x//8+col, at:at+8] = np.frombuffer(word.to_bytes(8, 'little'), np.uint8)
    return atlas.tobytes()
