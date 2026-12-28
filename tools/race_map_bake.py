"""Offline top-down render of a cooked course for the bottom-screen map.

Reads exactly what the 3DS draws: the course's GMDL parts (models/course_NN.list,
build/course-materials overrides first), their cooked textures (the PNG each
.t3x was encoded from) and the submesh material flags the renderer interprets
(src/renderer.cpp Renderer::drawNow). Nothing here runs on the console.

The view is orthographic, looking straight down: +x to the right and -z up,
the retail minimap's orientation (Map2DRenderer, posLD below posRU). Depth is
height, so the highest surface wins, as seen from above.

Roofs, tunnels and banners over the road are removed with the course's own
collision: a fragment more than CLEARANCE units above the highest drivable
road surface beneath it (KCL road types) is discarded, so the road shows
through, as on Mario Kart 7's maps. This reads course.kcl as data; the game
itself never queries KCL for presentation.
"""
import math
import io
import re
import zipfile
import struct
from pathlib import Path

from gx_material import GMDL_SUBMESH_BYTES
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SD = ROOT / 'sd-card/3ds/rd-3ds'
OVERLAY = ROOT / 'build/course-materials'

# KCL collision types (attribute & 0x1f) that are road a kart drives on.
# Off-road (0x02-0x04), walls and triggers do not cut geometry above them.
ROAD_TYPES = {0x00, 0x01, 0x05, 0x06, 0x07, 0x08, 0x09, 0x13, 0x15, 0x16, 0x17, 0x1D}
# Every ground type, for the road-surface statistics (area / route length).
FLOOR_TYPES = ROAD_TYPES | {0x02, 0x03, 0x04, 0x0A, 0x0B}
CLEARANCE = 700.0

SUBMESH = struct.Struct('<IIiIiI4fIIII')


def course_path(relative):
    for base in (OVERLAY, SD):
        p = base / relative
        if p.is_file():
            return p
    raise FileNotFoundError(relative)


class Part:
    """One GMDL v3/v4 part as numpy arrays."""

    def __init__(self, path):
        b = path.read_bytes()
        magic, version, nv, ni, ns, nt = struct.unpack_from('<4s5I', b)
        if magic != b'GMDL' or version not in GMDL_SUBMESH_BYTES:
            raise ValueError(f'Not a GMDL v3/v4 model: {path}')
        record = GMDL_SUBMESH_BYTES[version]
        self.submeshes = []
        self.reflections = []
        self.tev_programs = [None] * ns
        self.tev_colors = {}
        self.samplers = [[(0., 5, 1, 0, 0)] * 3 for _ in range(ns)]
        for i in range(ns):
            raw = b[24 + i * record:24 + (i + 1) * record]
            if version == 3:
                raw += bytes(12)
            self.submeshes.append(SUBMESH.unpack(raw[:56]))
            self.reflections.append(struct.unpack('<III6f', raw[56:92]) if version == 5 else (0, 0, 0, 1., 0., 0., 0., 1., 0.))
        at = 24 + ns * record
        self.textures = [b[at + i * 64:at + (i + 1) * 64].split(b'\0')[0].decode() for i in range(nt)]
        at += nt * 64
        v = np.frombuffer(b, dtype=np.dtype([('p', '<f4', 3), ('n', '<f4', 3), ('uv', '<f4', 2),
                                             ('uv1', '<f4', 2), ('c', 'u1', 4)]), count=nv, offset=at)
        self.position = v['p'].astype(np.float64)
        self.normal = v['n'].astype(np.float64)
        self.uv = v['uv'].astype(np.float64)
        self.uv1 = v['uv1'].astype(np.float64)
        self.color = v['c'].astype(np.float64) / 255.0
        at += nv * 44
        self.indices = np.frombuffer(b, dtype='<u2', count=ni, offset=at).astype(np.int64)
        at += ni * 2
        while at < len(b):
            tag, count = struct.unpack_from('<4sI', b, at)
            at += 8
            if tag == b'WIN2':
                for _ in range(count):
                    width, height, frames = struct.unpack_from('<III', b, at)
                    levels = struct.unpack_from('<I', b, at + 72)[0]
                    at += 76 + sum(max(1, width >> i) * max(1, height >> i) * 3 for i in range(levels))
                    if frames & 0x80000000:
                        at += (frames & 0x3fffffff) * 24
            elif tag == b'UVM1':
                for _ in range(count):
                    _, frames, _ = struct.unpack_from('<III', b, at)
                    at += 12 + frames * 48
            elif tag == b'TCA1':
                for _ in range(count):
                    index, stage, frames, loop = struct.unpack_from('<4I', b, at)
                    at += 16
                    if index >= ns or stage >= 5 or not 0 < frames <= 65535 or loop > 1:raise ValueError('Invalid TEV colour track')
                    self.tev_colors[index] = (stage, loop, np.frombuffer(b, '<u4', frames, at))
                    at += frames * 4
            elif tag == b'SMP1':
                if count != ns:raise ValueError('Invalid sampler submesh count')
                self.samplers = [[struct.unpack_from('<f4B', b, at+i*24+j*8) for j in range(3)] for i in range(count)]
                at += count * 24
            elif tag == b'BBM1':
                at += count * 4
            elif tag == b'TEV1':
                if count != ns:
                    raise ValueError('Invalid TEV1 submesh count')
                for i in range(count):
                    stages, rgb, alpha = struct.unpack_from('<III', b, at)
                    at += 12
                    rows = [struct.unpack_from('<HHIHHIHH', b, at + j * 20) for j in range(stages)]
                    self.tev_programs[i] = (rgb, alpha, rows) if stages else None
                    at += stages * 20
            else:
                raise ValueError('Unknown GMDL extension ' + str(tag))
        if at != len(b):
            raise ValueError('Truncated GMDL extension')


class Texture:
    """A cooked course texture with box-filtered mip levels (RGBA float)."""

    cache = {}

    @classmethod
    def get(cls, name):
        if name not in cls.cache:
            cls.cache[name] = cls(name)
        return cls.cache[name]

    def __init__(self, name):
        # Sample the same cooked texels as the preview and target renderer.
        from preview_assets import texture_rgba
        level = texture_rgba(str(course_path(f'textures/{name}.t3x'))).astype(np.float32) / 255.0
        self.levels = [level]
        while min(level.shape[0], level.shape[1]) > 1:
            h, w = level.shape[0] // 2 * 2, level.shape[1] // 2 * 2
            level = level[:h, :w].reshape(h // 2, 2, w // 2, 2, 4).mean(axis=(1, 3))
            self.levels.append(level)

    def sample(self, u, v, wrap_s, wrap_t, lod):
        """Bilinear sample at GMDL UVs (V stored as 1-v), GX wrap modes 0 clamp, 1 repeat, 2 mirror."""
        tex = self.levels[min(max(int(lod), 0), len(self.levels) - 1)]
        h, w = tex.shape[:2]
        x = u * w - 0.5
        y = (1.0 - v) * h - 0.5

        def wrap(c, n, mode):
            if mode == 1:
                return np.mod(c, n)
            if mode == 2:
                c = np.mod(c, 2 * n)
                return np.where(c < n, c, 2 * n - 1 - c)
            return np.clip(c, 0, n - 1)
        x0 = np.floor(x)
        y0 = np.floor(y)
        fx = (x - x0)[:, None]
        fy = (y - y0)[:, None]
        x0 = x0.astype(np.int64)
        y0 = y0.astype(np.int64)
        xa, xb = wrap(x0, w, wrap_s), wrap(x0 + 1, w, wrap_s)
        ya, yb = wrap(y0, h, wrap_t), wrap(y0 + 1, h, wrap_t)
        return ((tex[ya, xa] * (1 - fx) + tex[ya, xb] * fx) * (1 - fy) +
                (tex[yb, xa] * (1 - fx) + tex[yb, xb] * fx) * fy)


def kcl_triangles(path):
    """Course collision prisms as (A, B, C) triangles plus their attribute."""
    b = path.read_bytes()
    pos_off, nrm_off, prism_off, block_off = struct.unpack_from('>4I', b, 0)
    positions = np.frombuffer(b, '>f4', count=(nrm_off - pos_off) // 4, offset=pos_off).reshape(-1, 3).astype(np.float64)
    normals = np.frombuffer(b, '>f4', count=(prism_off + 0x10 - nrm_off) // 4, offset=nrm_off)
    normals = normals[:len(normals) // 3 * 3].reshape(-1, 3).astype(np.float64)
    count = (block_off - prism_off - 0x10) // 0x10
    prisms = np.frombuffer(b, np.dtype([('h', '>f4'), ('p', '>u2'), ('f', '>u2'), ('e1', '>u2'), ('e2', '>u2'),
                                        ('e3', '>u2'), ('a', '>u2')]), count=count, offset=prism_off + 0x10)
    a = positions[prisms['p']]
    face = normals[prisms['f']]
    cross_a = np.cross(normals[prisms['e1']], face)
    cross_b = np.cross(normals[prisms['e2']], face)
    e3 = normals[prisms['e3']]
    h = prisms['h'].astype(np.float64)[:, None]
    with np.errstate(divide='ignore', invalid='ignore'):
        bpt = a + cross_b * (h / np.sum(cross_b * e3, axis=1, keepdims=True))
        cpt = a + cross_a * (h / np.sum(cross_a * e3, axis=1, keepdims=True))
    ok = np.isfinite(bpt).all(axis=1) & np.isfinite(cpt).all(axis=1)
    return a[ok], bpt[ok], cpt[ok], (prisms['a'][ok] & 0x1f).astype(np.int64), face[ok]


class Frame:
    """World XZ rectangle -> pixel grid (x right, -z up)."""

    def __init__(self, x0, z0, x1, z1, width, height):
        self.x0, self.z0, self.x1, self.z1 = x0, z0, x1, z1
        self.width, self.height = width, height
        self.sx = width / (x1 - x0)
        self.sz = height / (z1 - z0)

    def to_pixels(self, p):
        return np.stack([(p[..., 0] - self.x0) * self.sx, (p[..., 2] - self.z0) * self.sz], axis=-1)


def raster(tri_xy, width, height):
    """Pixel centres covered by one 2D triangle: (iy, ix, w0, w1, w2) or None."""
    (ax, ay), (bx, by), (cx, cy) = tri_xy
    area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
    if abs(area) < 1e-12:
        return None
    x0 = max(int(math.floor(min(ax, bx, cx))), 0)
    x1 = min(int(math.ceil(max(ax, bx, cx))), width - 1)
    y0 = max(int(math.floor(min(ay, by, cy))), 0)
    y1 = min(int(math.ceil(max(ay, by, cy))), height - 1)
    if x0 > x1 or y0 > y1:
        return None
    ys, xs = np.mgrid[y0:y1 + 1, x0:x1 + 1]
    px = xs.ravel() + 0.5
    py = ys.ravel() + 0.5
    w0 = ((bx - px) * (cy - py) - (by - py) * (cx - px)) / area
    w1 = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) / area
    w2 = 1.0 - w0 - w1
    inside = (w0 >= -1e-9) & (w1 >= -1e-9) & (w2 >= -1e-9)
    if not inside.any():
        return None
    return ys.ravel()[inside], xs.ravel()[inside], w0[inside], w1[inside], w2[inside]


def floor_maps(kcl, frame):
    """Highest road surface and highest ground of any kind per pixel (-inf where none)."""
    a, b, c, kind, face = kcl
    road = np.full((frame.height, frame.width), -np.inf)
    ground = np.full((frame.height, frame.width), -np.inf)
    upward = face[:, 1] > 0.2
    for i in np.nonzero(upward & np.isin(kind, list(FLOOR_TYPES)))[0]:
        tri = np.stack([a[i], b[i], c[i]])
        cov = raster(frame.to_pixels(tri), frame.width, frame.height)
        if cov is None:
            continue
        iy, ix, w0, w1, w2 = cov
        y = w0 * tri[0, 1] + w1 * tri[1, 1] + w2 * tri[2, 1]
        np.maximum.at(ground, (iy, ix), y)
        if kind[i] in ROAD_TYPES:
            np.maximum.at(road, (iy, ix), y)
    return road, ground


def dilate_max(values, radius):
    out = values.copy()
    for dy in range(-radius, radius + 1):
        for dx in range(-radius, radius + 1):
            if dx * dx + dy * dy > radius * radius:
                continue
            shifted = np.full_like(values, -np.inf)
            ys = slice(max(dy, 0), values.shape[0] + min(dy, 0))
            yd = slice(max(-dy, 0), values.shape[0] + min(-dy, 0))
            xs = slice(max(dx, 0), values.shape[1] + min(dx, 0))
            xd = slice(max(-dx, 0), values.shape[1] + min(-dx, 0))
            shifted[yd, xd] = values[ys, xs]
            np.maximum(out, shifted, out=out)
    return out


def course_lighting(archive, source_asset=None):
    """Lights (flags, space, direction, colour) and ambient colours of one course
    from include/mkw/course_lighting.hpp (tools/cook_course_lighting.py)."""
    import re
    if source_asset is not None or Path(archive).stem.startswith(('rd_dx_', 'rd_slot_')):
        from cook_course_lighting import archive as read_archive, parse_blight
        source = ROOT / 'assets/courses' / (source_asset or Path(archive).stem) / 'posteffect/posteffect.blight'
        if source.is_file():
            data = source.read_bytes()
        else:
            common = read_archive(SD / 'Race/Common.szs')
            data = common.get('lightset/default.blight') or common['./lightset/default.blight']
        parsed = parse_blight(data)
        rgba = lambda channels: int.from_bytes(bytes(channels), 'big')
        lights = [(light['flags'], light['space'], light['direction'], rgba(light['color']))
                  for light in parsed['lights'][:16]]
        ambient = [rgba(color) for color in parsed['ambients'][:16]]
        return lights, ambient + [0] * (16 - len(ambient))
    text = (ROOT / 'include/mkw/course_lighting.hpp').read_text()
    start = text.index('{"' + archive + '"')
    body = text[start:text.index('\n', start)]
    lights = [(int(f), int(s), (float(x), float(y), float(z)), int(c, 16))
              for f, s, t, x, y, z, c, d in re.findall(
                  r'\{(\d+),(\d+),(\d+),\{([-\d.e]+)f,([-\d.e]+)f,([-\d.e]+)f\},0x([0-9a-f]+)u,0x([0-9a-f]+)u\}', body)][:16]
    ambient_block = body[body.index('}},{', body.index('{{')) + 4:]
    ambient = [int(v, 16) for v in re.findall(r'0x([0-9a-f]+)u', ambient_block)[:16]]
    return lights, ambient


# The top-down camera: view rows right (+x), up (-z) and back toward the eye (+y).
VIEW = np.array([[1.0, 0.0, 0.0], [0.0, 0.0, -1.0], [0.0, 1.0, 0.0]])


def light_toward(light):
    """L (toward the light) in view space, as retailLightViewDirection."""
    flags, space, direction, colour = light
    d = np.array(direction)
    if space == 2:
        v = d
    elif space == 3:
        v = np.array([0.0, 0.0, -1.0])
    elif space == 4:
        v = np.array([0.0, 0.0, 1.0])
    elif space == 1:
        forward = -VIEW[2]
        half = -d / max(np.linalg.norm(d), 1e-9) + -forward
        v = -(VIEW @ (half / max(np.linalg.norm(half), 1e-9)))
    else:
        v = VIEW @ d
    return -v


def unit(colour, i):
    return ((colour >> (24 - 8 * i)) & 255) / 255.0


def primary_colour(sub, part_colors, normals, lights, ambient):
    """GX colour channel 0: vertex colour times the retail channel (or as authored)."""
    first, count, tex, flags, sec, constant, u0, v0, u1, v1, anim, lighting, amb, add = sub
    if not (lighting & 1):
        return part_colors
    channel = (lighting >> 2) & 3
    if channel == 0:
        return part_colors
    light_set = (lighting >> 4) & 7
    alpha_lit = bool(lighting & (1 << 7))
    amb_rgba = [math.floor(0.5 + unit(ambient[0], i) * 255 * unit(amb, i)) / 255.0 for i in range(4)]
    if not alpha_lit:
        amb_rgba[3] = 1.0
    light = lights[light_set]
    on = (light[0] & 0x41) == 0x41
    diffuse = [unit(light[3], i) if on and (light[0] & 0x200) else 0.0 for i in range(3)]
    diffuse.append(unit(light[3], 3) if alpha_lit and on and (light[0] & 0x400) else 0.0)
    toward = light_toward(light)
    fn = (lighting >> 8) & 3
    a, b, c = [(0, 1, 0), (1, 0, -2), (1, 0, 0)][fn if fn < 3 else 2]
    nv = normals @ VIEW.T
    nv /= np.maximum(np.linalg.norm(nv, axis=1, keepdims=True), 1e-6)
    df = np.maximum(nv @ toward * a + b, c)
    scale = np.minimum(np.array(amb_rgba)[None, :] + np.array(diffuse)[None, :] * df[:, None], 1.0)
    return part_colors * scale


SCALES = (1.0, 2.0, 4.0, 1.0)


def rgba_const(constant):
    """Submesh constants are 0xAABBGGRR (PICA TEV colour order)."""
    return np.array([(constant >> s & 255) / 255.0 for s in (0, 8, 16, 24)])


def shade_tev(program, raster_color, t0, t1, t2=None):
    """Evaluate serialized TEV1 PICA colour/alpha chains for the offline map."""
    rgb_mask, alpha_mask, stages = program
    previous = np.zeros_like(raster_color)
    buffer = previous.copy()
    history = []
    for index, row in enumerate(stages):
        if index >= 2:
            if rgb_mask & (1 << (index-2)): buffer[:, :3] = history[index-2][:, :3]
            if alpha_mask & (1 << (index-2)): buffer[:, 3] = history[index-2][:, 3]
        sources = {0: raster_color, 3: t0, 4: t1, 5: t2 if t2 is not None else np.ones_like(t0), 13: buffer,
                   14: np.broadcast_to(rgba_const(row[5]), previous.shape), 15: previous}

        def channel(alpha):
            values = []
            for i in range(3):
                source = sources[(row[int(alpha)] >> (i * 4)) & 15]
                operand = (row[2] >> ((12 if alpha else 0) + i * 4)) & 15
                if alpha:
                    value = source[:, 3 if operand < 2 else operand // 2 - 1]
                elif operand < 2:
                    value = source[:, :3]
                else:
                    value = np.repeat(source[:, 3 if operand < 4 else operand // 4 - 1, None], 3, axis=1)
                values.append(1 - value if operand & 1 else value)
            a, b, c = values
            function = row[4 if alpha else 3]
            if function == 0:
                value = a
            elif function == 1:
                value = a * b
            elif function == 2:
                value = a + b
            elif function == 3:
                value = a + b - .5
            elif function == 4:
                value = a * c + b * (1 - c)
            elif function == 8:
                value = a * b + c
            else:
                raise ValueError('Unsupported serialized PICA function')
            return np.clip(value * (2 ** row[7 if alpha else 6]), 0, 1)

        previous = np.concatenate([channel(False), channel(True)[:, None]], axis=1)
        history.append(previous)
    return previous


def shade(sub, textures, vc, uv0, uv1, lod0, lod1, program=None, reflection=None, projected=None):
    """TEV stages of Renderer::drawNow's default material path; returns RGBA (N,4)."""
    first, count, tex, flags, sec, constant, *_ = sub
    n = len(vc)
    white = np.ones((n, 4))
    t0 = textures[tex].sample(uv0[:, 0], uv0[:, 1], (flags >> 8) & 3, (flags >> 10) & 3, lod0) if tex >= 0 else white
    t1 = textures[sec].sample(uv1[:, 0], uv1[:, 1], (flags >> 16) & 3, (flags >> 18) & 3, lod1) if sec >= 0 else white
    t2 = None
    reflection_mode = reflection[0] if reflection else 0
    if projected is not None and reflection_mode == 33:
        third = (reflection[1] & 65535) - 1
        t2 = t1
        t1 = t0
        t0 = textures[third].sample(projected[:, 0], projected[:, 1], (reflection[1] >> 16) & 3, (reflection[1] >> 18) & 3, 0)
    elif projected is not None and reflection_mode == 34:
        t1 = t0
        t0 = textures[sec].sample(projected[:, 0], projected[:, 1], (flags >> 16) & 3, (flags >> 18) & 3, 0)
    elif projected is not None and reflection_mode in (11, 22):
        t1 = textures[sec].sample(projected[:, 0], projected[:, 1], (flags >> 16) & 3, (flags >> 18) & 3, 0)
    if reflection_mode == 36:
        third = (reflection[1] & 65535) - 1
        if 0 <= third < len(textures):
            uv = projected if reflection[2] == 2 else uv1 if reflection[2] == 1 else uv0
            t2 = textures[third].sample(uv[:, 0], uv[:, 1], (reflection[1] >> 16) & 3, (reflection[1] >> 18) & 3, lod1 if reflection[2] == 1 else lod0)
    if program:
        if reflection_mode == 34 and reflection[2] == 0x53554e31:
            # A top-down orthographic photo has no unique screen position for
            # an infinitely distant sun. Suppress only this pinned water's
            # projected highlight while retaining its blue base, wave and
            # final alpha. Gameplay retains the directional highlight.
            expected = (3, 3635, 0, 0, 8, 536870912, 0, 0)
            if tuple(program[2][0]) != expected:
                raise ValueError('Unexpected directional water photo program')
            stages = list(program[2])
            stages[0] = (3, 14, 0, 0, 0, 536870912, 0, 0)
            program = (program[0], program[1], stages)
        # Modes 11/22 swap the bound PICA units; the legacy non-TEV
        # equations below refer to their original primary/secondary names.
        rgba = shade_tev(program, vc, t1, t0, t2) if reflection_mode in (11, 22) else shade_tev(program, vc, t0, t1, t2)
        rgba[:, :3] = np.clip(rgba[:, :3] + np.array([unit(sub[13], i) for i in range(3)])[None, :], 0, 1)
        return rgba
    k = rgba_const(constant)
    mode = (flags >> 12) & 3
    bit25 = bool(flags & (1 << 25))
    scale0 = SCALES[(flags >> 4) & 3]
    rgb = t0[:, :3] * vc[:, :3] * scale0
    alpha = t0[:, 3] * vc[:, 3]
    water = bool(flags & (1 << 29)) and not (flags & 1)
    if water:
        rgb = np.broadcast_to(np.array([0x40, 0x5a, 0x88]) / 255.0, (n, 3)).copy()
    if bit25 and mode == 0:
        rgb = vc[:, :3] * t0[:, :3] + k[None, :3] * (1 - t0[:, :3])
    if water:
        pass
    elif bit25 and mode in (1, 2):
        rgb = t0[:, :3] * vc[:, :3] + k[None, :3] * (1 - vc[:, :3])
        if mode == 1:
            rgb = t0[:, :3] * vc[:, :3] + rgb
    elif mode == 1:
        rgb = (vc[:, :3] * t1[:, :3] + k[None, :3] * (1 - t1[:, :3])) * SCALES[(flags >> 14) & 3]
        rgb = np.clip(rgb, 0, 1) * t0[:, :3] * scale0
        alpha = t1[:, 3]
    elif mode == 2:
        rgb = np.clip(rgb, 0, 1) + t1[:, :3] * k[3]
    elif bit25 and mode == 3:
        rgb = t0[:, :3] * k[None, :3]
        rgb = np.clip(np.clip(rgb, 0, 1) + t1[:, :3] - 0.5, 0, 1) * vc[:, :3]
    elif mode == 3:
        rgb = t1[:, :3] * k[None, :3]
        alpha = t1[:, 3] * vc[:, 3]
        rgb = np.clip(rgb, 0, 1) + t0[:, :3]
        alpha = alpha + t0[:, 3]
    am = (flags >> 20) & 7
    if am == 1:
        alpha = t0[:, 3] * vc[:, 3]
    elif am == 2:
        alpha = t1[:, 3] * vc[:, 3]
    elif am in (3, 6):
        alpha = t0[:, 3] * t1[:, 3] * (2 if am == 6 else 1)
        alpha = np.clip(alpha, 0, 1) * vc[:, 3]
    elif am == 4:
        alpha = vc[:, 3]
    elif am == 5:
        alpha = t0[:, 3] * k[3] + t1[:, 3] * (1 - k[3])
    elif am == 7:
        alpha = np.clip(t1[:, 3] * vc[:, 3] + k[3], 0, 1)
    if reflection_mode == 12:
        # Same existing lava ramp as Renderer::drawNow. Keep the GX clamp
        # before its alpha-weighted second layer, including waterfall bias.
        ramp = k[None, :3] + (vc[:, :3] - k[None, :3]) * t0[:, :3]
        if reflection[1] & 1:
            ramp = (ramp - .5) * 2
        rgb = np.clip(ramp, 0, 1) + t0[:, 3:4] * t1[:, :3]
    elif reflection_mode == 14:
        rgb = t0[:, :3] * vc[:, :3] + t1[:, :3] * k[None, :3]
    elif reflection_mode == 22:
        rgb = np.clip(2 * t0[:, :3] * k[None, :3], 0, 1) + t1[:, :3] * rgba_const(reflection[2])[None, :3]
    elif reflection_mode == 23:
        factor = (t0[:, 3] * vc[:, 3])[:, None]
        rgb = 2 * vc[:, :3] * (t0[:, :3] * (1-factor) + t1[:, :3] * factor)
    elif reflection_mode == 25:
        rgb = np.broadcast_to(k[None, :3], (n, 3)).copy()
    if reflection and reflection[0] == 11:
        bits=reflection[2]
        glow=k[None,:3]+((.5 if bits&4 else 1)-k[None,:3])*t1[:,:3]
        if bits&2:glow*=.5
        endpoint=vc[:,:3] if bits&1 else glow
        rgb=np.clip(k[None,:3]+(endpoint-k[None,:3])*t0[:,:3],0,1)+glow
        alpha=t1[:,3]*vc[:,3]
    if reflection and reflection[0] == 24:
        tint=rgba_const(reflection[1])
        rgb=tint[None,:3]+(vc[:,:3]-tint[None,:3])*t0[:,:3]+t0[:,:3]
    rgb += np.array([unit(sub[13], i) for i in range(3)])[None, :]
    return np.concatenate([np.clip(rgb, 0, 1), np.clip(alpha, 0, 1)[:, None]], axis=1)


ALPHA_COMPARE = [lambda a, r: np.zeros_like(a, bool), lambda a, r: a < r, lambda a, r: a == r, lambda a, r: a <= r,
                 lambda a, r: a > r, lambda a, r: a != r, lambda a, r: a >= r, lambda a, r: np.ones_like(a, bool)]


def alpha_pass(sub, alpha8):
    """Alpha test of drawNow (sourceState: exact GX compare/reference)."""
    first, count, tex, flags, sec, constant, u0, v0, u1, v1, anim, *_ = sub
    if not flags & 1:
        return np.ones_like(alpha8, bool)
    source = bool(flags & (1 << 31))
    if source:
        extended = anim >> 16
        ref = (extended & 255) or (0, 128, 165, 255)[(flags >> 29) & 3]
        return ALPHA_COMPARE[(flags >> 26) & 7](alpha8, ref)
    return alpha8 > 127


def blend_mode(sub):
    """(blended, additive) of drawNow's alpha blend state."""
    flags = sub[3]
    blended = bool(flags & 2)
    source = bool(flags & (1 << 31))
    return blended, blended and source and bool(flags & 64)


def render(parts, frame, ceiling, lights, ambient, background, road=None):
    """Top-down render: RGBA float image, height buffer (-inf empty)."""
    H, W = frame.height, frame.width
    colour = np.empty((H, W, 3))
    colour[:] = background
    depth = np.full((H, W), -np.inf)
    blended = []
    texel_world = None
    for part in parts:
        textures = [Texture.get(name) for name in part.textures]
        pix = frame.to_pixels(part.position)
        lit = None
        for sub_index, sub in enumerate(part.submeshes):
            if sub[11] & (1 << 31):
                continue
            first, count, tex, flags, sec = sub[:5]
            if count == 0:
                continue
            tris = part.indices[first:first + count].reshape(-1, 3)
            if blend_mode(sub)[0]:
                for t in tris:
                    blended.append((part.position[t, 1].mean(), part, sub_index, sub, t, textures, pix))
                continue
            vc_all = None
            for t in tris:
                draw_triangle(part, sub_index, sub, t, textures, pix, frame, ceiling, lights, ambient, colour, depth, False)
    # GX blended surfaces must keep their original non-occluding depth state.
    # The map's relief/edge pass still needs to know that a visible surface
    # was drawn there, independently of the opaque depth buffer.
    coverage_depth = depth.copy()
    blended.sort(key=lambda e: e[0])
    for _, part, sub_index, sub, t, textures, pix in blended:
        draw_triangle(part, sub_index, sub, t, textures, pix, frame, ceiling, lights, ambient, colour, depth, True, coverage_depth, road)
    return colour, coverage_depth


def lod_for(uv, xy, texture):
    """Mip level from the triangle's texel/pixel area ratio."""
    if texture is None:
        return 0
    base = texture.levels[0]
    (a, b, c) = xy
    pixel_area = abs((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]))
    ua, ub, uc = uv
    texel_area = abs((ub[0] - ua[0]) * (uc[1] - ua[1]) - (ub[1] - ua[1]) * (uc[0] - ua[0])) * base.shape[0] * base.shape[1]
    if pixel_area <= 1e-9:
        return len(texture.levels) - 1
    return max(0.0, 0.5 * math.log2(max(texel_area / pixel_area, 1e-9)))


def draw_triangle(part, sub_index, sub, t, textures, pix, frame, ceiling, lights, ambient, colour, depth, blend, coverage_depth=None, road=None):
    override = part.overrides[sub_index] if hasattr(part, 'overrides') else None
    override_flags = int(override['flags']) if override is not None else 0
    if override_flags:
        sub = list(sub)
        if override_flags & 1: sub[5] = int(override['constant'])
        if override_flags & 8:
            add = int(override['add'])  # PICA AABBGGRR -> baked RDGGBBAA
            sub[13] = ((add & 255) << 24) | ((add & 0xff00) << 8) | ((add >> 8) & 0xff00) | (add >> 24)
        if override_flags & 32:
            for unit, field in enumerate((2, 4)):
                index = int(override['texture'][unit])
                if 0 <= index < len(textures): sub[field] = index
        sub = tuple(sub)
    first, count, tex, flags, sec = sub[:5]
    xy = pix[t]
    cov = raster(xy, frame.width, frame.height)
    if cov is None:
        return
    iy, ix, w0, w1, w2 = cov
    p = part.position[t]
    y = w0 * p[0, 1] + w1 * p[1, 1] + w2 * p[2, 1]
    keep = y >= depth[iy, ix]
    # A water surface can sit thousands of units above the collision at the
    # bottom of its basin. The road/roof cut must not remove that surface.
    if sub_index not in getattr(part, 'photo_surfaces', ()):
        keep &= y <= ceiling[iy, ix]
    if not keep.any():
        return
    iy, ix, w0, w1, w2, y = iy[keep], ix[keep], w0[keep], w1[keep], w2[keep], y[keep]
    w = np.stack([w0, w1, w2], axis=1)
    vc = w @ primary_colour(sub, part.color[t], part.normal[t], lights, ambient)
    if override_flags & 2: vc *= override['tint']
    uv0 = w @ part.uv[t]
    uv1 = w @ part.uv1[t]
    reflection = part.reflections[sub_index]
    if reflection[0] == 32:
        normals = part.normal[t] @ VIEW.T
        normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-6)
        u, v = .5 + .5 * normals[:, 0], .5 + .5 * normals[:, 1]
        a, b, tx, c, d, ty = reflection[3:]
        coordinates = np.stack([a * u - b * v + b + tx, -c * u + d * v + 1 - d - ty], axis=1)
        uv1 = w @ coordinates
    if override_flags & 16:
        rows = override['uv'].reshape(4, 3)
        uv0 = np.column_stack((uv0, np.ones(len(uv0)))) @ rows[:2].T
        if reflection[0] != 32:
            uv1 = np.column_stack((uv1, np.ones(len(uv1)))) @ rows[2:].T
    t0 = textures[tex] if tex >= 0 else None
    t1 = textures[sec] if sec >= 0 else None
    lod_uv0, lod_uv1 = part.uv[t], part.uv1[t]
    if override_flags & 16:
        lod_uv0 = np.column_stack((lod_uv0, np.ones(3))) @ rows[:2].T
        if reflection[0] != 32:
            lod_uv1 = np.column_stack((lod_uv1, np.ones(3))) @ rows[2:].T
    lod0 = lod_for(lod_uv0, xy, t0)
    lod1 = lod_for(lod_uv1, xy, t1)
    # Orthographic camera projection, followed by the authored GX SRT and V
    # flip, matches the preview/target projected-water sampler path.
    u, v = (ix+.5)/frame.width, (iy+.5)/frame.height
    a, b, tx, c, d, ty = reflection[3:]
    if reflection[0] == 34 and override_flags & 16:
        flip = np.array([[1.,0.,0.],[0.,-1.,1.],[0.,0.,1.]])
        base = np.array([[a,b,tx],[c,d,ty],[0.,0.,1.]])
        delta = np.vstack((rows[2:], [0.,0.,1.]))
        a,b,tx,c,d,ty = (flip @ delta @ flip @ base)[:2].reshape(-1)
    projected = np.stack([a*u+b*v+tx, 1-(c*u+d*v+ty)], axis=1)
    program = part.tev_programs[sub_index]
    if sub_index in part.tev_colors:
        stage, _, samples = part.tev_colors[sub_index]
        rows = [list(row) for row in program[2]]
        rows[stage][5] = int(samples[0])
        program = (program[0], program[1], rows)
    if override_flags & 64 and program:
        stage = (override_flags >> 8) & 7
        if stage < len(program[2]):
            rows = [list(row) for row in program[2]]
            rows[stage][5] = int(override['constant'])
            program = (program[0], program[1], rows)
    if reflection[0] == 36 and reflection[2] == 2:
        projected = w @ part.normal[t, :2]
    rgba = shade(sub, textures, vc, uv0, uv1, lod0, lod1, program, reflection, projected)
    if override_flags & 4 and not program and ((flags >> 20) & 7) == 4:
        rgba[:, 3] = math.floor(np.clip(float(override['tint'][3]), 0, 1)*255+0.5)/255
    ok = alpha_pass(sub, np.round(rgba[:, 3] * 255))
    if not ok.any():
        return
    iy, ix, y, rgba = iy[ok], ix[ok], y[ok], rgba[ok]
    if blend:
        dst = colour[iy, ix]
        source=bool(flags&(1<<31));extended=sub[10]>>16 if source else 0
        src=((extended>>8)&15)-1;dest=((extended>>12)&15)-1
        if src<0:src=1 if source and flags&128 else 6
        if dest<0:dest=1 if source and flags&64 else 7
        a=rgba[:,3:4]
        # The map's RGB target is opaque. Preserve source colour factors for
        # multiplicative water instead of treating every layer as source-alpha.
        factors=(np.zeros_like(a),np.ones_like(a),rgba[:,:3],1-rgba[:,:3],dst,1-dst,a,1-a,np.ones_like(a),np.zeros_like(a))
        result = np.clip(rgba[:,:3]*factors[src]+dst*factors[dest],0,1)
        colour[iy, ix] = result
        visible = np.any(np.abs(result - dst) > 1e-6, axis=1)
        if road is not None and sub_index not in getattr(part, 'photo_surfaces', ()):
            # Register translucent road geometry, not decorative glow/cloud
            # planes over the void. KCL supplies the authored driving surface.
            floor = road[iy, ix]
            visible &= np.isfinite(floor) & (np.abs(y-floor) <= CLEARANCE)
        if coverage_depth is not None and visible.any():
            yy, xx = iy[visible], ix[visible]
            coverage_depth[yy, xx] = np.maximum(coverage_depth[yy, xx], y[visible])
        return
    # Several fragments of one triangle never share a pixel: plain assignment.
    colour[iy, ix] = rgba[:, :3]
    depth[iy, ix] = y


def blur(values, radius):
    """Separable box blur, approximately Gaussian after three passes (edges clamped)."""
    out = values.astype(np.float64)
    if radius < 1:
        return out
    k = 2 * radius + 1
    for _ in range(3):
        for axis in (0, 1):
            pad = [(0, 0), (0, 0)]
            pad[axis] = (radius + 1, radius)
            c = np.cumsum(np.pad(out, pad, mode='edge'), axis=axis)
            if axis == 0:
                out = (c[k:] - c[:-k]) / k
            else:
                out = (c[:, k:] - c[:, :-k]) / k
    return out


def finish(colour, depth, frame, background, ground_height):
    """Map look: occlusion and relief from the height buffer, soft shadows under
    raised pieces, and a dark surround where the course model has no geometry.

    colour/depth come from render(); units_per_pixel converts world heights."""
    upp = (frame.x1 - frame.x0) / frame.width
    covered = np.isfinite(depth)
    h = np.where(covered, depth, ground_height)
    # Ambient occlusion: how far a pixel lies below its neighbourhood, at two radii.
    ao = np.ones_like(h)
    for radius_world, strength in ((350.0, 0.45), (1400.0, 0.30)):
        r = max(1, int(round(radius_world / upp)))
        lower = np.clip(blur(h, r) - h, 0, None)
        ao -= strength * np.clip(lower / (radius_world * 1.2), 0, 1)
    # Relief: light from the upper left (north-west, above) on the height field.
    gy, gx = np.gradient(blur(h, max(1, int(round(120.0 / upp)))), upp)
    n = np.stack([-gx, np.ones_like(h), -gy], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    light = np.array([-0.45, 0.80, -0.40])
    light /= np.linalg.norm(light)
    relief = 0.82 + 0.18 * np.clip(n @ light / light[1], 0, 1.25)
    # Soft drop shadow toward the lower right of anything raised above its surroundings.
    shift = max(1, int(round(220.0 / upp)))
    raised = np.full_like(h, -np.inf)
    raised[shift:, shift:] = h[:-shift, :-shift]
    shadow = np.clip((raised - h - 250.0) / 900.0, 0, 1)
    shadow = blur(shadow, max(1, int(round(180.0 / upp))))
    shade = np.clip(ao, 0.35, 1) * relief * (1 - 0.35 * shadow)
    out = colour * shade[..., None]
    # Gentle lift toward MK7's brighter, saturated map look.
    mean = out.mean(axis=-1, keepdims=True)
    out = np.clip(mean + (out - mean) * 1.12, 0, 1) ** 0.92
    # The surround takes the course's own edge colour, darkened, so the model's
    # border fades into it instead of ending at a hard line.
    border = covered & (blur(covered.astype(float), max(2, frame.width // 128)) < 0.9)
    if border.any():
        background = 0.42 * np.median(out[border], axis=0)
    surround = background[None, None, :] * (0.8 + 0.2 * blur(covered.astype(float), max(2, frame.width // 64)))[..., None]
    edge = blur(covered.astype(float), 2)[..., None]
    return out * edge + surround * (1 - edge)


def ceiling_map(road, ground, frame):
    """Highest visible height per pixel: CLEARANCE over the drivable road beneath,
    the course's highest road where no ground lies within ~3000 units (floating
    decorations over the void), and unbounded elsewhere."""
    upp = (frame.x1 - frame.x0) / frame.width
    top = np.max(road[np.isfinite(road)])
    ceiling = dilate_max(road, max(1, int(round(150.0 / upp)))) + CLEARANCE
    near_ground = blur(np.isfinite(ground).astype(float), max(1, int(round(1000.0 / upp)))) > 1e-4
    ceiling[~np.isfinite(ceiling)] = np.inf
    ceiling[~near_ground] = np.minimum(ceiling[~near_ground], top)
    return ceiling


def course_frame(kmp, margin=3000.0, battle=False):
    """World rectangle around everything a racer can reach (KMP checkpoints, enemy and
    item routes, respawn and start points) plus a margin, and a texture size (512 or
    1024 a side, at most 1024x1024 = 512 KB of ETC1) with square texels."""
    pts = []
    # Battle does not use lap checkpoints. Galaxy Colosseum retains remote
    # race CKPT coordinates far beyond its actual arena.
    if not battle:
        for r in kmp['CKPT']['records']:
            pts += [r['left'], r['right']]
    for section in ('ENPT', 'ITPT', 'JGPT', 'KTPT') + (('MSPT',) if battle else ()):
        pts += [(q['position'][0], q['position'][2]) for q in kmp.get(section, {}).get('records', [])]
    pts = np.array(pts)
    x0, x1 = pts[:, 0].min() - margin, pts[:, 0].max() + margin
    z0, z1 = pts[:, 1].min() - margin, pts[:, 1].max() + margin
    w, h = x1 - x0, z1 - z0
    size = [1024, 1024]
    if w >= h * 1.6:
        size[1] = 512
    elif h >= w * 1.6:
        size[0] = 512
    # Grow the shorter side so both axes share one texel size.
    texel = max(w / size[0], h / size[1])
    cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
    return (cx - texel * size[0] / 2, cz - texel * size[1] / 2, cx + texel * size[0] / 2, cz + texel * size[1] / 2), tuple(size)


def road_width(kcl, route_length):
    """Mean drivable road width: road surface area seen from above over the lap length."""
    a, b, c, kind, face = kcl
    road = np.isin(kind, list(ROAD_TYPES)) & (face[:, 1] > 0.2)
    ab, ac = b[road] - a[road], c[road] - a[road]
    area = 0.5 * np.abs(ab[:, 0] * ac[:, 2] - ab[:, 2] * ac[:, 0]).sum()
    return area / max(route_length, 1.0)


# KCL walls (attribute & 0x1f): wall, invisible, item, wall 2, player-only,
# weak, special and second invisible walls.
WALL_TYPES = {0x0C, 0x0D, 0x0E, 0x0F, 0x14, 0x19, 0x1E, 0x1F}


def road_span(kcl, left, right, anchor, step=25.0, gap=300.0):
    """The part of a KMP checkpoint segment (left, right; world XZ) that crosses
    drivable road, seen from above: the run of road containing the sample nearest
    `anchor` (the first start position: x, y, z), bridging gaps shorter than `gap`
    units and ending at the first wall either side. Checkpoints reach well past
    the road's edges; Mario Kart 7 draws its start line across the road only."""
    a, b, c, kind, face = kcl
    road = np.isin(kind, list(ROAD_TYPES)) & (face[:, 1] > 0.2)
    p0, p1 = np.asarray(left, float), np.asarray(right, float)
    lo_xz, hi_xz = np.minimum(p0, p1), np.maximum(p0, p1)
    xs = np.stack([a[:, 0], b[:, 0], c[:, 0]], axis=1)
    zs = np.stack([a[:, 2], b[:, 2], c[:, 2]], axis=1)
    near = road & (xs.max(axis=1) >= lo_xz[0]) & (xs.min(axis=1) <= hi_xz[0]) & (zs.max(axis=1) >= lo_xz[1]) & (zs.min(axis=1) <= hi_xz[1])
    ta, tb, tc = a[near][:, [0, 2]], b[near][:, [0, 2]], c[near][:, [0, 2]]
    length = float(np.hypot(*(p1 - p0)))
    n = max(2, int(length / step) + 1)
    t = np.linspace(0.0, 1.0, n)
    pts = p0[None, :] + t[:, None] * (p1 - p0)[None, :]

    def side(p, u, v):
        return (u[None, :, 0] - p[:, None, 0]) * (v[None, :, 1] - p[:, None, 1]) - (u[None, :, 1] - p[:, None, 1]) * (v[None, :, 0] - p[:, None, 0])
    s0, s1, s2 = side(pts, ta, tb), side(pts, tb, tc), side(pts, tc, ta)
    on = (((s0 >= 0) & (s1 >= 0) & (s2 >= 0)) | ((s0 <= 0) & (s1 <= 0) & (s2 <= 0))).any(axis=1)
    if not on.any():
        return tuple(p0), tuple(p1)
    # Bridge short gaps (seams, a narrow strip of another surface).
    idx = np.nonzero(on)[0]
    bridge = int(gap / (length / (n - 1)))
    for i, j in zip(idx[:-1], idx[1:]):
        if j - i <= bridge:
            on[i:j] = True
    d = (p1 - p0) / max(length, 1e-9)
    anchor_xz = np.asarray([anchor[0], anchor[2]], float)
    k = int(np.clip(round(float(np.dot(anchor_xz - p0, d)) / length * (n - 1)), 0, n - 1))
    if not on[k]:
        k = int(idx[np.argmin(np.abs(idx - k))])
    # Walls at the start's height that cross the segment end the run.
    wall = np.isin(kind, list(WALL_TYPES)) & (np.abs(face[:, 1]) < 0.7)
    ys = np.stack([a[:, 1], b[:, 1], c[:, 1]], axis=1)
    wall &= (ys.max(axis=1) > anchor[1] - 300.0) & (ys.min(axis=1) < anchor[1] + 1500.0)
    wall &= (xs.max(axis=1) >= lo_xz[0]) & (xs.min(axis=1) <= hi_xz[0]) & (zs.max(axis=1) >= lo_xz[1]) & (zs.min(axis=1) <= hi_xz[1])
    cuts = []
    r = p1 - p0
    for u, v in ((a, b), (b, c), (c, a)):
        q0, q1 = u[wall][:, [0, 2]], v[wall][:, [0, 2]]
        s = q1 - q0
        den = r[0] * s[:, 1] - r[1] * s[:, 0]
        with np.errstate(divide='ignore', invalid='ignore'):
            tt = ((q0[:, 0] - p0[0]) * s[:, 1] - (q0[:, 1] - p0[1]) * s[:, 0]) / den
            uu = ((q0[:, 0] - p0[0]) * r[1] - (q0[:, 1] - p0[1]) * r[0]) / den
        hit = np.isfinite(tt) & (tt >= 0) & (tt <= 1) & (uu >= 0) & (uu <= 1)
        cuts += list(tt[hit])
    for x in cuts:
        i = int(round(x * (n - 1)))
        if i != k:
            on[np.clip(i, 0, n - 1)] = False
    lo = k
    while lo > 0 and on[lo - 1]:
        lo -= 1
    hi = k
    while hi < n - 1 and on[hi + 1]:
        hi += 1
    half = 0.5 / (n - 1)
    ends = np.clip([t[lo] - half, t[hi] + half], 0.0, 1.0)
    return tuple(p0 + ends[0] * (p1 - p0)), tuple(p0 + ends[1] * (p1 - p0))


def water_object_parts(archive_key, course_objects=(), snapshot=None):
    """Freeze water/lava and explicitly authored course objects at capture time."""
    from preview_assets import ObjectFrames, AnimationBank
    path = Path(snapshot) if snapshot is not None else ROOT / 'build/rd-previews' / (archive_key+'.pvs.objects')
    if not path.is_file():
        if course_objects or snapshot is not None:
            raise FileNotFoundError(path)
        return []
    frames = ObjectFrames(path)
    records = next(iter(frames), [])
    cache = {}
    parts = []
    for identity, matrix, palette, overrides, geometry in records:
        # A zero-scale hidden draw collapses every triangle to one point.
        # Skip only this exact case; rank-one/two transforms remain errors
        # until their visible geometry and normal semantics are established.
        if not np.any(matrix[:, :3]):
            continue
        name, bank_name = frames.models[identity]
        if identity not in cache:
            if snapshot is not None and name == 'coconut_escalator_000':
                import os, json
                from gclib.texture_utils import decode_image
                from gclib.gx_enums import ImageFormat, PaletteFormat
                part = Part(Path(os.environ['MKW_MAP_ESCALATOR_MODEL']))
                exported = Path(os.environ['MKW_MAP_ESCALATOR_MODEL']).parents[2] / 'coconut-exports/coconut_escalator'
                data = json.loads((exported / 'model.json').read_text())
                for texture_name, t in zip(part.textures, data['textures']):
                    if texture_name in Texture.cache:
                        continue
                    raw = (exported / (t['file'] + '.bin')).read_bytes()
                    pal_path = exported / (t['file'] + '.pal')
                    pal = pal_path.read_bytes() if pal_path.exists() else b''
                    im = decode_image(io.BytesIO(raw), io.BytesIO(pal), ImageFormat(t['format']), PaletteFormat(t['paletteFormat'] or 0), len(pal)//2, t['width'], t['height']).convert('RGBA')
                    tex = object.__new__(Texture); level = np.asarray(im, dtype=np.float32) / 255; tex.levels = [level]
                    while min(level.shape[:2]) > 1:
                        h, w = level.shape[0]//2*2, level.shape[1]//2*2
                        level = level[:h,:w].reshape(h//2,2,w//2,2,4).mean(axis=(1,3)); tex.levels.append(level)
                    Texture.cache[texture_name] = tex
            else:
                source_path = course_path('models/'+name+'.gmdl')
                part = Part(source_path)
                if snapshot is not None:
                    from rd_map_photo import prepare
                    part = prepare(part, source_path)
            selected = [i for i, r in enumerate(part.reflections) if r[0] in (11, 12, 14, 22, 23, 24, 33, 34) and not part.submeshes[i][11] & (1 << 31)]
            if snapshot is not None or name in course_objects:
                selected = list(range(len(part.submeshes)))
            cache[identity] = (part, selected)
        original, selected = cache[identity]
        if not selected:
            continue
        import copy
        part = copy.copy(original)
        if snapshot is not None:
            part.overrides = overrides.copy()
        part.submeshes = [s if i in selected else (s[0], 0, *s[2:]) for i, s in enumerate(original.submeshes)]
        positions, normals = original.position, original.normal
        if len(geometry):
            positions, normals = geometry[:, :3], geometry[:, 3:]
        elif len(palette) and bank_name != '-':
            bank = AnimationBank(course_path('models/'+bank_name+'.dobj'))
            if len(bank.vertices):
                rows = palette[bank.vertices['matrix']]
                positions = np.einsum('nij,nj->ni', rows[:, :, :3], bank.vertices['position']) + rows[:, :, 3]
                if len(positions) != len(original.position):
                    raise ValueError('Water-object vertex binding differs from capture')
                # Match the presenter's skinned normal matrix before applying
                # the separate object-to-world normal matrix below.
                normal_matrices = np.linalg.pinv(palette[:, :, :3]).transpose(0, 2, 1)
                normals = np.einsum('nij,nj->ni', normal_matrices[bank.vertices['matrix']], bank.vertices['normal'])
        part.position = positions @ matrix[:, :3].T + matrix[:, 3]
        part.normal = normals @ np.linalg.inv(matrix[:, :3])
        part.normal /= np.maximum(np.linalg.norm(part.normal, axis=1, keepdims=True), 1e-8)
        parts.append(part)
    return parts


def bake(archive_key, model_list, lighting_archive, frame_rect, size, supersample=2, object_snapshot=None, lighting_asset=None):
    """The finished map image (RGB uint8, rows -z first) and render statistics."""
    kcl = kcl_triangles(ROOT / 'assets/courses' / archive_key / 'course.kcl')
    from rd_map_photo import prepare, extra_models
    names = (SD / f'models/{model_list}.list').read_text().split()
    names += extra_models(model_list)
    parts = []
    for name in names:
        path = course_path(f'models/{name}.gmdl')
        parts.append(prepare(Part(path), path))
    course_objects = ('obj1369_sun__sun_000',) if archive_key == 'rd_dx_79_1' else ()
    water_objects = water_object_parts(archive_key, course_objects, object_snapshot)
    parts.extend(water_objects)
    x0, z0, x1, z1 = frame_rect
    frame = Frame(x0, z0, x1, z1, size[0] * supersample, size[1] * supersample)
    road, ground = floor_maps(kcl, frame)
    ceiling = ceiling_map(road, ground, frame)
    lights, ambient = course_lighting(lighting_archive, lighting_asset)
    background = np.array([0.10, 0.13, 0.18])
    colour, depth = render(parts, frame, ceiling, lights, ambient, background, road)
    ground_height = np.median(ground[np.isfinite(ground)])
    image = finish(colour, depth, frame, background, ground_height)
    full = Image.fromarray((np.clip(image, 0, 1) * 255 + 0.5).astype(np.uint8))
    return full.resize(size, Image.Resampling.BOX), {
        'photoSkySubmeshesExcluded': sum(sum(s[1]==0 for s in p.submeshes) for p in parts),
        'photoLiquidSubmeshes': sum(len(getattr(p, 'photo_surfaces', ())) for p in parts),
        'vrcornModels': extra_models(model_list),
        'waterObjectParts': len(water_objects), 'parts': len(parts), 'triangles': int(sum(len(p.indices) for p in parts) // 3),
        'coverage': float(np.isfinite(depth).mean()), 'cutPixels': float((np.isfinite(road)).mean())}
