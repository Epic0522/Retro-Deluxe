#!/usr/bin/env python3
"""Generate resource-scoped solar shadow sources from the reviewed source pins."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def generate():
    recipe = json.loads((ROOT / 'project/rd-shadow-lights.json').read_text())
    rows = recipe['entries']
    # The original audit predates later additions and includes retired courses.
    # Validate its own scope rather than equating it to today's selectable set.
    if len({r['content'] for r in rows}) != recipe['auditedCourses'] or len(rows) != recipe['auditedCourses']:
        raise ValueError('Incomplete solar source audit')
    checked = {}
    for row in rows:
        for pin in [dict(path=row['kmp'], sha256=row['kmpSha256']), *row['sources']]:
            path = ROOT / pin['path']
            if path not in checked:
                checked[path] = hashlib.sha256(path.read_bytes()).hexdigest()
            if checked[path] != pin['sha256']:
                raise ValueError('Solar source changed and needs review: ' + str(path))
    write_sources(rows, ROOT / 'include/mkw/course_shadow_lights.hpp')


def write_sources(rows, target):
    lines = ['#pragma once', '#include <mkw/math.hpp>', '#include <cstring>',
             'namespace mkw::courseShadowLight {',
             '// Positions follow the visible source disk. kind 0 retains native lighting.',
             'struct Source {const char* content;Vec3 position,center;int object;unsigned kind;};',
             'inline constexpr Source Sources[]={']
    def vector(values):
        return '{' + ','.join(f'{value:.9f}f' for value in values) + '}'
    if not rows:
        lines.append('{"",{},{},-1,0},')
    for row in rows:
        kind = {'native': 0, 'celestial': 1, 'calibrated': 2, 'baked': 3}[row['kind']]
        lines.append('{' + ','.join([json.dumps(row['content']), vector(row['position']),
                                    vector(row['center']), str(row['objectIndex']), str(kind)]) + '},')
    lines += ['};',
              'inline const Source* find(const char* content){',
              ' for(const auto& source:Sources)if(!std::strcmp(source.content,content))return &source;',
              ' return nullptr;', '}', '}']
    target.write_text('\n'.join(lines) + '\n')
    print('Solar sources', len(rows), 'celestial', sum(r['kind'] == 'celestial' for r in rows))


if __name__ == '__main__':
    generate()
