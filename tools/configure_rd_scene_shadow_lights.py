#!/usr/bin/env python3
"""Generate local-light anchors from reviewed luminous source faces and fires."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def generate(*, output=None):
    # A source audit checks the original meshes. Re-emitting the already
    # reviewed recipe needs no meshes and is verified by the release hash.
    audit = output is None
    recipe = json.loads((ROOT / 'project/rd-scene-shadow-lights.json').read_text())
    points, static_points, bindings, groups, hashes = [], [], [], {}, {}
    effects = []
    surface_policy = recipe.get('rainbowSurfacePolicy', {})
    rainbow_courses = set(surface_policy.get('courses', []))
    for pin in surface_policy.get('kclPins', []) if audit else ():
        path = ROOT / pin['path']
        if hashlib.sha256(path.read_bytes()).hexdigest() != pin['sha256']:
            raise ValueError('Rainbow road collision changed and needs surface review: ' + str(path))
    for course in recipe['courses']:
        for effect in course.get('effects', []):
            for pin in effect['sources'] if audit else ():
                path = ROOT / pin['path']
                if hashlib.sha256(path.read_bytes()).hexdigest() != pin['sha256']:
                    raise ValueError('Effect-light source changed: ' + str(path))
            effects.append((course['content'], effect['name'], effect['radius']))
        for source in course['bindings']:
            path = ROOT / source['source']
            if audit and path not in hashes:
                hashes[path] = hashlib.sha256(path.read_bytes()).hexdigest()
            if audit and hashes[path] != source['sha256']:
                raise ValueError('Local-light source changed and needs review: ' + str(path))
            if course['content'] in rainbow_courses:
                for point in source['points']:
                    if point.get('surfaceRole') not in ('fixture', 'guardrail'):
                        raise ValueError('Rainbow source needs road/fixture classification')
            models = sorted({p.get('model', '') for p in source['points']})
            for model in models:
                selected = [p for p in source['points'] if p.get('model', '') == model]
                group = (source['sha256'], source['resource'], model, json.dumps(selected, sort_keys=True))
                if group not in groups:
                    target = static_points if source['resource'] == 'course_model' else points
                    groups[group] = (len(target), len(selected))
                    target.extend(selected)
                first, count = groups[group]
                bindings.append((course['content'], source['resource'], model, first, count))
    lines = ['#pragma once', '#include <mkw/math.hpp>',
             'namespace mkw::sceneShadowData {',
             '// Source-face positions are authored. Ranges are new 3DS presentation parameters.',
             'struct Anchor {Vec3 position;float radius;Vec3 direction;float coneCos;const char* node;Vec3 localPosition,localDirection;unsigned kind,submesh;Vec3 halfExtent;};',
             'struct Binding {const char* content;const char* resource;const char* model;unsigned first,count;};',
             'inline constexpr Anchor Anchors[]={']
    for point in points:
        vector = '{' + ','.join(f'{v:.9f}f' for v in point['position']) + '}'
        direction = '{' + ','.join(f'{v:.9f}f' for v in point.get('direction', [0, 0, 0])) + '}'
        cone = f"{point.get('coneCos', -1):.9f}f"
        local_position = '{' + ','.join(f'{v:.9f}f' for v in point.get('localPosition', point['position'])) + '}'
        local_direction = '{' + ','.join(f'{v:.9f}f' for v in point.get('localDirection', point.get('direction', [0, 0, 0]))) + '}'
        lines.append('{' + ','.join([vector, str(point['radius']) + '.f', direction, cone, json.dumps(point.get('node', '')), local_position, local_direction, '1' if point['kind'] == 'fire' else '0', str(point.get('submesh', 4294967295)) + 'u', '{'+','.join(f'{v:.9f}f' for v in point.get('halfExtent', [0,0,0]))+'}']) + '},')
    lines += ['};', 'struct StaticAnchor {Vec3 position;float radius;unsigned kind;};', 'inline constexpr StaticAnchor StaticAnchors[]={']
    for point in static_points:
        vector = '{' + ','.join(f'{v:.9f}f' for v in point['position']) + '}'
        lines.append('{' + ','.join([vector, str(point['radius']) + '.f', '1' if point['kind'] == 'fire' else '0']) + '},')
    lines += ['};', 'struct StaticArea {unsigned anchor;Vec3 halfExtent;};', 'inline constexpr StaticArea StaticAreas[]={']
    for index, point in enumerate(static_points):
        if 'halfExtent' in point:
            lines.append('{'+str(index)+',{'+','.join(f'{v:.9f}f' for v in point['halfExtent'])+'}},')
    lines += ['};', 'struct StaticCone {unsigned anchor;Vec3 direction;float coneCos;};', 'inline constexpr StaticCone StaticCones[]={']
    for index, point in enumerate(static_points):
        if point.get('coneCos', -1) > -1:
            direction = '{' + ','.join(f'{v:.9f}f' for v in point['direction']) + '}'
            lines.append('{' + str(index) + ',' + direction + f",{point['coneCos']:.9f}f" + '},')
    lines += ['};', 'inline constexpr Binding Bindings[]={']
    for content, resource, model, first, count in bindings:
        lines.append('{' + ','.join([json.dumps(content), json.dumps(resource), json.dumps(model),
                                    str(first), str(count)]) + '},')
    lines += ['};', 'struct EffectBinding {const char* content;const char* name;float radius;};', 'inline constexpr EffectBinding EffectBindings[]={']
    for content, name, radius in effects:
        lines.append('{' + ','.join([json.dumps(content), json.dumps(name), str(radius) + '.f']) + '},')
    lines += ['};', 'inline constexpr const char* DaylightCourses[]={']
    for content in recipe.get('daylightLampPolicy', {}).get('courses', []):
        lines.append(json.dumps(content) + ',')
    lines += ['};', '}']
    (output or ROOT / 'include/mkw/scene_shadow_lights.hpp').write_text('\n'.join(lines) + '\n')
    print('Local-light static anchors', len(static_points), 'dynamic anchors', len(points), 'bindings', len(bindings))


if __name__ == '__main__':
    generate()
