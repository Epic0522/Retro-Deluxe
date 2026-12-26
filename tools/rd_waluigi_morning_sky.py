"""Map Morning's sky strip onto a cylinder with a clear-blue ceiling."""
from pathlib import Path
import hashlib
import math

ROOT = Path(__file__).resolve().parents[1]
SOURCE_SHA256 = '14416b65a829512a4177aef6fb052ccf23d79b5aefd54c63bd33a17400cf4fde'


def adjust(data, prefix):
    if prefix != 'rd_dx_63_1_sky':
        return
    source = ROOT/'assets/courses/rd_dx_63_1/vrcorn_model.brres'
    if hashlib.sha256(source.read_bytes()).hexdigest() != SOURCE_SHA256:
        raise ValueError('Waluigi Morning sky source changed')
    shapes = [shape for model in data['models'] for shape in model['shapes']
              if shape['name'] == 'polygon0' and shape['material'] == 'sky_tx']
    if len(shapes) != 1:
        raise ValueError('Waluigi Morning sky shape changed')
    vertices = shapes[0]['vertices']
    levels = sorted({vertex[1] for vertex in vertices})
    if len(levels) != 5 or abs(levels[-2]-59123.37109375) > .01:
        raise ValueError('Waluigi Morning sky rings changed')
    apex = [vertex for vertex in vertices if vertex[1] == levels[-1]]
    wall = [vertex for vertex in vertices if vertex[1] != levels[-1]]
    if len(apex) != 20 or len(wall) != 400:
        raise ValueError('Waluigi Morning sky topology changed')
    centre_x, centre_z = apex[0][0], apex[0][2]
    radius = max(math.hypot(vertex[0]-centre_x, vertex[2]-centre_z) for vertex in wall)
    repeats = 5
    angular_scale = math.tau/repeats
    # Preserve the source panorama's azimuth and handedness while removing
    # the shrinking radius that stretches clouds into the dome's pole.
    fits = []
    for sign in (-1, 1):
        angles = [math.atan2(vertex[2]-centre_z, vertex[0]-centre_x)
                  - sign*vertex[6]*angular_scale for vertex in wall]
        real = sum(math.cos(angle) for angle in angles)
        imaginary = sum(math.sin(angle) for angle in angles)
        fits.append((math.hypot(real, imaginary), sign, math.atan2(imaginary, real)))
    score, sign, phase = max(fits)
    if score/len(wall) < .99:
        raise ValueError('Waluigi Morning panorama alignment changed')
    texture = next(texture for texture in data['textures'] if texture['name'] == 'real_sky')
    # Equal world units per source texel in S and T retain the cloud image's
    # aspect ratio. The source's bottom edge remains at its original height.
    units_per_v = radius*angular_scale*texture['height']/texture['width']
    row_v = {level: sum(vertex[7] for vertex in wall if vertex[1] == level)
             / sum(vertex[1] == level for vertex in wall) for level in levels[:-1]}
    row_v[levels[-2]] = 1.0
    base_y = levels[0] - row_v[levels[0]]*units_per_v
    top_y = base_y + units_per_v
    normal_sign = 1 if sum(vertex[3]*(vertex[0]-centre_x)
                          + vertex[5]*(vertex[2]-centre_z) for vertex in wall) > 0 else -1
    for vertex in wall:
        level = vertex[1]
        angle = math.atan2(vertex[2]-centre_z, vertex[0]-centre_x)
        u = (angle-phase)/(sign*angular_scale)
        u += repeats*round((vertex[6]-u)/repeats)
        vertex[6], vertex[7] = u, row_v[level]
        # Retain the source's lower boundary and its angular coverage. This
        # clamped strip lies below the image's colour-bearing V range.
        if level == levels[0]:
            continue
        cosine, sine = math.cos(angle), math.sin(angle)
        vertex[:6] = [centre_x+radius*cosine, base_y+vertex[7]*units_per_v,
                      centre_z+radius*sine, normal_sign*cosine, 0, normal_sign*sine]
    for vertex in apex:
        vertex[:6] = [centre_x, top_y, centre_z, 0, -1, 0]
        vertex[7] = 1.0
    # Shared source positions keep one cylindrical position. Unwrap each
    # triangle through the original full-circle seam before interpolation.
    for first in range(0, len(vertices), 3):
        reference = vertices[first][6]
        for vertex in vertices[first:first+3]:
            vertex[6] += repeats*round((reference-vertex[6])/repeats)
    data['limitations'].append('Feedback sky adaptation: source panorama uses an equal-texel-aspect cylindrical wall and a clear-blue ceiling; original texture, triangle topology and material retained')
