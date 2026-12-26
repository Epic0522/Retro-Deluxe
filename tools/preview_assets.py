"""Read the port's scene meshes, textures and animation tracks for preview rendering."""
from functools import lru_cache
from pathlib import Path
import struct

import numpy as np
import texture2ddecoder

from race_map_bake import Part


def tiled_pixels(data, width, height, size):
    pixels = np.frombuffer(data, dtype=np.uint8, count=width * height * size)
    tiles = pixels.reshape(height // 8, width // 8, 64, size)
    y, x = np.indices((8, 8))
    morton = sum(((x >> bit) & 1) << (2 * bit) | ((y >> bit) & 1) << (2 * bit + 1)
                 for bit in range(3))
    return tiles[:, :, morton].transpose(0, 2, 1, 3, 4).reshape(height, width, size)


@lru_cache(maxsize=512)
def texture_rgba(path):
    data = Path(path).read_bytes()
    count, dimensions, fmt, _ = struct.unpack_from('<HBBB', data)
    width = 8 << (dimensions & 7)
    height = 8 << ((dimensions >> 3) & 7)
    at = 5 + count * 12
    if data[at] == 0:
        at += 4
    elif data[at] == 0x80:
        at += 8
    else:
        raise ValueError('Preview requires the cooked uncompressed texture ' + str(path))
    raw = data[at:]
    if fmt in (12, 13):
        stride = 16 if fmt == 13 else 8
        blocks = np.frombuffer(raw, np.uint8, count=width * height // 16 * stride)
        blocks = blocks.reshape(height // 8, width // 8, 2, 2, stride)
        blocks = blocks.transpose(0, 2, 1, 3, 4).reshape(-1, stride)
        colors = blocks[:, -8:][:, ::-1].copy()
        pixels = texture2ddecoder.decode_etc1(colors.tobytes(), width, height)
        rgba = np.frombuffer(pixels, np.uint8).reshape(height, width, 4)[:, :, [2, 1, 0, 3]].copy()
        if fmt == 13:
            alpha = blocks[:, :8].copy().view('<u8').reshape(-1)
            y, x = np.indices((4, 4))
            values = ((alpha[:, None, None] >> (4 * (x * 4 + y)).astype(np.uint64)) & 15) * 17
            rgba[:, :, 3] = values.reshape(height // 4, width // 4, 4, 4).transpose(0, 2, 1, 3).reshape(height, width)
        return rgba
    sizes = {0: 4, 1: 3, 2: 2, 3: 2, 4: 2, 5: 2, 7: 1, 8: 1}
    if fmt not in sizes:
        raise ValueError('Unsupported preview texture format ' + str(fmt))
    pixels = tiled_pixels(raw, width, height, sizes[fmt])
    rgba = np.full((height, width, 4), 255, np.uint8)
    if fmt == 0:
        rgba[:] = pixels[:, :, ::-1]
    elif fmt == 1:
        rgba[:, :, :3] = pixels[:, :, ::-1]
    elif fmt in (2, 3, 4):
        word = pixels[:, :, 0].astype(np.uint16) | pixels[:, :, 1].astype(np.uint16) << 8
        if fmt == 3:
            rgba[:, :, :3] = np.stack([(word >> 11) * 255 // 31,
                                      ((word >> 5) & 63) * 255 // 63,
                                      (word & 31) * 255 // 31], axis=2)
        elif fmt == 4:
            rgba[:] = np.stack([(word >> shift & 15) * 17 for shift in (12, 8, 4, 0)], axis=2)
        else:
            rgba[:, :, :3] = np.stack([(word >> shift & 31) * 255 // 31 for shift in (11, 6, 1)], axis=2)
            rgba[:, :, 3] = (word & 1) * 255
    else:
        rgba[:, :, :3] = pixels[:, :, -1, None]
        if fmt == 5:
            rgba[:, :, 3] = pixels[:, :, 0]
        elif fmt == 8:
            rgba[:, :, :3] = 255
            rgba[:, :, 3] = pixels[:, :, 0]
    return rgba


class AnimationBank:
    def __init__(self, path):
        data = Path(path).read_bytes()
        magic, version, nv, self.matrices, shapes, nodes, nchr, npat, nsrt, nclr = struct.unpack_from('<4s9I', data)
        if magic != b'DOBJ' or version != 1:
            raise ValueError('Invalid preview animation bank')
        at = 40
        vertex_type = np.dtype([('position', '<f4', 3), ('normal', '<f4', 3), ('matrix', '<u4')])
        self.vertices = np.frombuffer(data, vertex_type, nv, at)
        at += nv * 28 + shapes * 8
        self.bind = np.frombuffer(data, '<f4', self.matrices * 12, at).reshape(self.matrices, 3, 4)
        at += self.matrices * 48 + nodes * 140
        self.clips = {}
        for _ in range(nchr):
            name, frames, loop, step, count = struct.unpack_from('<32s4I', data, at)
            at += 48
            indices = np.frombuffer(data, '<u4', count, at)
            at += count * 4
            base = np.frombuffer(data, '<f4', self.matrices * 12, at).reshape(self.matrices, 3, 4)
            at += base.nbytes
            samples = 1 + (frames - 1 + step - 1) // step
            poses = np.frombuffer(data, '<f4', samples * count * 12, at).reshape(samples, count, 3, 4)
            at += poses.nbytes
            self.clips[name.split(b'\0')[0].decode()] = (frames, loop, step, indices, base, poses)
        self.patterns = {}
        for _ in range(npat):
            name, frames, loop = struct.unpack_from('<32s2I', data, at)
            at += 40
            values = np.frombuffer(data, '<i4', frames * shapes * 2, at).reshape(frames, shapes, 2)
            at += values.nbytes
            self.patterns[name.split(b'\0')[0].decode()] = (loop, values)
        self.srts = {}
        for _ in range(nsrt):
            name, frames, loop, step, count = struct.unpack_from('<32s4I', data, at)
            at += 48
            indices = np.frombuffer(data, '<u4', count, at)
            at += count * 4
            samples = 1 + (frames - 1 + step - 1) // step
            values = np.frombuffer(data, '<f4', samples * count * 12, at).reshape(samples, count, 12)
            at += values.nbytes
            self.srts[name.split(b'\0')[0].decode()] = (frames, loop, step, indices, values)
        self.colors = {}
        for _ in range(nclr):
            name, frames, loop, count = struct.unpack_from('<32s3I', data, at)
            at += 44
            indices = np.frombuffer(data, '<u4', count, at)
            at += count * 4
            flags = np.frombuffer(data, '<u4', count, at)
            at += count * 4
            values = np.frombuffer(data, '<u4', frames * count * 3, at).reshape(frames, count, 3)
            at += values.nbytes
            self.colors[name.split(b'\0')[0].decode()] = (loop, indices, flags, values)

    def clip_name(self, model, resource):
        for name in [model, resource, 'wait', 'flying', 'fly', 'swim', 'walk']:
            if name in self.clips:
                return name
        return None

    @staticmethod
    def sample(frames, loop, step, frame):
        frame = frame % frames if loop else min(max(frame, 0), frames - 1)
        last = (frames - 1 + step - 1) // step
        if frame >= frames - 1:
            return last, 0 if loop else last, frame - (frames - 1) if loop else 0
        first = int(frame) // step
        begin = first * step
        end = min((first + 1) * step, frames - 1)
        return first, min(first + 1, last), (frame - begin) / (end - begin)

    def pose(self, name, frame):
        clip = self.clips.get(name)
        if clip is None:
            return self.bind
        frames, loop, step, indices, base, values = clip
        first, second, weight = self.sample(frames, loop, step, frame)
        output = base.copy()
        output[indices] = values[first] + (values[second] - values[first]) * weight
        return output


class PreviewPart(Part):
    def __init__(self, path, bank=None):
        super().__init__(path)
        if Path(path).stem == 'obj1438_koopafigure__koopafigure_000':
            # Loose preview models may predate the approved packed course fix.
            # Reuse its source-pinned geometry check and Wii colour table.
            from rd_wiiu_statue_colours import restore
            vertices = np.concatenate([self.position, self.normal, self.uv,
                                       self.uv1, self.color * 255], axis=1).tolist()
            data = {'models': [{'shapes': [{'material': 'kupa', 'vertices': vertices, 'flags': self.submeshes[0][3]}]}]}
            restore(data, 'obj1438_koopafigure__koopafigure')
            self.color = np.asarray(vertices, dtype=np.float64)[:, -4:] / 255
            submesh = list(self.submeshes[0])
            submesh[3] = data['models'][0]['shapes'][0]['flags']
            self.submeshes[0] = tuple(submesh)
        self.bank = bank
        self.bone = np.full(len(self.position), -1, np.float32)
        if bank is not None and len(bank.vertices):
            if len(bank.vertices) != len(self.position):
                raise ValueError('Preview model/animation vertex mismatch ' + str(path))
            self.position = bank.vertices['position'].copy()
            self.normal = bank.vertices['normal'].copy()
            self.bone = bank.vertices['matrix'].astype(np.float32)


class ObjectFrames:
    """Transport of the production object presenters' poses and materials."""
    override_type = np.dtype([('uv', '<f4', 12), ('tint', '<f4', 4),
                              ('texture', '<i4', 2), ('constant', '<u4'),
                              ('add', '<u4'), ('flags', '<u4')])

    def __init__(self, path):
        self.data = Path(path).read_bytes()
        magic, count = struct.unpack_from('<4sI', self.data)
        if magic != b'PVO2':
            raise ValueError('Invalid production object sample')
        self.models = []
        for i in range(count):
            fields = struct.unpack_from('<64s64s', self.data, 8 + i * 128)
            self.models.append(tuple(v.split(b'\0')[0].decode() for v in fields))
        self.start = 8 + count * 128

    def __iter__(self):
        at = self.start
        while at < len(self.data):
            count, = struct.unpack_from('<I', self.data, at)
            at += 4
            records = []
            for _ in range(count):
                model, bones, shapes, vertices = struct.unpack_from('<4I', self.data, at)
                at += 16
                matrix = np.frombuffer(self.data, '<f4', 12, at).reshape(3, 4)
                at += 48
                palette = np.frombuffer(self.data, '<f4', bones * 12, at).reshape(bones, 3, 4)
                at += bones * 48
                overrides = np.frombuffer(self.data, self.override_type, shapes, at)
                at += shapes * self.override_type.itemsize
                geometry = np.frombuffer(self.data, '<f4', vertices * 6, at).reshape(vertices, 6)
                at += vertices * 24
                records.append((model, matrix, palette, overrides, geometry))
            yield records
