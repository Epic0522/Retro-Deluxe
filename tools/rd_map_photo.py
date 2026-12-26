"""Reviewed, source-pinned layer choices for offline RD scene photographs."""
from functools import lru_cache
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
POLICY = ROOT / 'project/rd-map-photo-policy.json'


@lru_cache(maxsize=1)
def policy():
    data = json.loads(POLICY.read_text())
    if data.get('version') != 1:
        raise ValueError('Unsupported map photo policy')
    return data


@lru_cache(maxsize=None)
def validate_model(name, path):
    rule = policy()['models'].get(name)
    if rule is None:
        return None
    model_hashes = (rule['sha256'], *rule.get('alternateSha256', ()))
    for file, expected in [(Path(path), model_hashes),
                           (ROOT / rule['sourceMaterials'], (rule['sourceMaterialsSha256'],))]:
        if hashlib.sha256(file.read_bytes()).hexdigest() not in expected:
            raise ValueError('Map photo source changed: ' + str(file))
    return rule


def prepare(part, path):
    """Keep the source model intact on disk and specialize its photo copy."""
    rule = validate_model(Path(path).stem, str(path))
    part.photo_surfaces = frozenset(rule['surface']) if rule else frozenset()
    if rule:
        excluded = frozenset(rule['exclude'])
        part.submeshes = [sub if index not in excluded else (sub[0], 0, *sub[2:])
                          for index, sub in enumerate(part.submeshes)]
    # Bone-Dry Dunes (Optimized): Plane.029 / WT_grass02 caps the
    # cave at Y=10002..10212. The road clearance cut leaves the roof
    # over the infield. Omit only this cap in both overhead photographs.
    if Path(path).stem == 'rd_dx_133_1_000':
        index = 17
        sub = part.submeshes[index]
        first, count, texture = sub[:3]
        heights = part.position[part.indices[first:first + count], 1]
        if ((first, count, texture) != (27078, 117, 10)
                or part.textures[texture] != 'rd_dx_133_1_010'
                or not (10001 < heights.min() <= heights.max() < 10213)):
            raise ValueError('Bone-Dry Dunes cave roof geometry changed')
        part.submeshes[index] = (first, 0, *sub[2:])
    return part


def extra_models(content):
    return policy()['extraModels'].get(content, {}).get('models', [])


def input_paths(content):
    return [POLICY, Path(__file__), *[
        ROOT / policy()['models'][name]['sourceMaterials']
        for name in policy()['courses'].get(content, [])]]
