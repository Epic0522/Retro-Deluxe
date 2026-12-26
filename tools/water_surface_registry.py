"""Source and recipe guard for course-local water metadata before packing."""
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTRY = ROOT / 'project/rd-water-surfaces.json'
RECIPE = 'tools/cook_water_surfaces.py'
# DS84:0 uses an additional compiled-in mesh fallback. These four pins must
# be reviewed together if its source or generated header is ever changed.
DS_FALLBACK = {
    'build/rd-courses/rd_dx_84_0/course/model.json': '303d8fedeab15da5b01aceb2ae5dca4da274c67c3ac3b47109fc894aea0804d0',
    'assets/courses/rd_dx_84_0/course.kmp': '355825c881d919263d67d8e4004ed14dc52826f7d573a4cf5cb385241113add9',
    'tools/generate_feedback14_water.py': 'b60059221859e3fe049ed9355b4ce5c63b07d5fed2e7bd1632c50c7239580b7a',
    'include/mkw/water_feedback14_data.hpp': 'fded134527b3741e460ae61537befbcf5cf77621872445faffac213d0339542e',
}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as source:
        while chunk := source.read(1024 * 1024):
            h.update(chunk)
    return h.hexdigest()


def load_water_registry(path=REGISTRY, root=ROOT):
    path = Path(path)
    if not path.is_file():
        raise ValueError(f'Water registry missing: {path}')
    registry = json.loads(path.read_text())
    if registry.get('version') != 1 or registry.get('recipe_path') != RECIPE or not isinstance(registry.get('courses'), dict):
        raise ValueError('Invalid water registry format')
    if sha256(Path(root) / RECIPE) != registry.get('recipe_sha256'):
        raise ValueError('Water classification recipe changed; regenerate and review water registry')
    return registry


def validate_water_surface(content, raw, registry, root=ROOT):
    """Validate bytes to be packed. Return True if registered, False if absent.

    `raw` must be the exact bytes handed to the packer, or None if absent.
    Registration without bytes and bytes without registration both fail.
    """
    if not re.fullmatch(r'rd_(?:dx|bt)_\d+_\d+', content):
        raise ValueError('Invalid water content key: ' + str(content))
    root = Path(root)
    if sha256(root / RECIPE) != registry.get('recipe_sha256'):
        raise ValueError('Water classification recipe changed; regenerate and review water registry')
    record = registry['courses'].get(content)
    if record is None:
        if raw is not None:
            raise ValueError('Unregistered water metadata: ' + content)
        return False
    if raw is None:
        raise ValueError('Registered water metadata missing: ' + content)
    if record.get('recipe_sha256') != registry.get('recipe_sha256'):
        raise ValueError('Water recipe mismatch: ' + content)
    if record.get('metadata_path') != 'models/' + content + '_water.bin':
        raise ValueError('Water metadata path mismatch: ' + content)
    # Lagoon Remake uses an explicitly source-pinned supplemental classifier;
    # the already accepted Alt1 and all other course records stay unchanged.
    if 'course_recipe_path' in record:
        recipes = {'rd_dx_106_0': 'tools/cook_lagoon_water.py',
                   'rd_dx_155_0': 'tools/cook_sw2_falls_water.py',
                   'rd_dx_152_0': 'tools/cook_oasis_water.py',
                   'rd_dx_112_0': 'tools/cook_plant_slide_water.py',
                   'rd_dx_112_1': 'tools/cook_plant_slide_water.py'}
        recipes['rd_dx_113_1'] = 'tools/cook_shipyard_water.py'
        recipes['rd_dx_15_2'] = 'tools/cook_missing_water_surfaces.py'
        recipes['rd_dx_59_0'] = 'tools/cook_desert_water.py'
        recipes['rd_dx_62_1'] = 'tools/rd_daisy_water.py'
        recipes['rd_dx_62_2'] = 'tools/rd_daisy_water.py'
        recipes['rd_dx_170_1'] = 'tools/rd_bangkok_feedback.py'
        recipes['rd_dx_147_0'] = 'tools/rd_squeaky_clean_water.py'
        recipes.update({key:'tools/cook_missing_water_surfaces.py' for key in ['rd_dx_22_1', 'rd_dx_25_1', 'rd_dx_34_1', 'rd_dx_41_1', 'rd_dx_56_1', 'rd_dx_64_1', 'rd_dx_122_0', 'rd_dx_124_0', 'rd_dx_143_0', 'rd_dx_153_0', 'rd_dx_176_0', 'rd_dx_184_1', 'rd_dx_187_0', 'rd_dx_188_0', 'rd_dx_190_0', 'rd_dx_1_2', 'rd_dx_10_2', 'rd_dx_16_2', 'rd_dx_46_2', 'rd_dx_61_1', 'rd_dx_66_2', 'rd_dx_74_3', 'rd_dx_190_1']})
        if content not in recipes or record['course_recipe_path'] != recipes[content]:
            raise ValueError('Unrecognized course water recipe: ' + content)
        if sha256(root / record['course_recipe_path']) != record.get('course_recipe_sha256'):
            raise ValueError('Course water recipe changed: ' + content)
        if sha256(root / 'assets/courses' / content / 'course.kcl') != record.get('kcl_sha256'):
            raise ValueError('Course water KCL changed: ' + content)
    if 'tunnel_recipe_sha256' in record:
        if (content not in ('rd_dx_112_0', 'rd_dx_112_1', 'rd_dx_113_1') or
                sha256(root / 'tools/cook_tunnel_water.py') != record['tunnel_recipe_sha256']):
            raise ValueError('Tunnel water recipe changed: ' + content)
    if 'authored_gap_recipe_sha256' in record or 'authored_gap_policy_sha256' in record:
        for key, relative in (
            ('authored_gap_recipe_sha256', 'tools/cook_authored_water_gaps.py'),
            ('authored_gap_policy_sha256', 'project/rd-authored-water-gaps.json'),
            ('kcl_sha256', f'assets/courses/{content}/course.kcl'),
        ):
            if sha256(root / relative) != record.get(key):
                raise ValueError(f'Authored water {key} changed: {content}')
    if 'sky_model_sha256' in record and sha256(root/'build/rd-courses'/content/'sky/model.json')!=record['sky_model_sha256']:
        raise ValueError('Sky water source changed: '+content)
    if content == 'rd_dx_84_0':
        for name, expected in DS_FALLBACK.items():
            path = root / name
            if not path.is_file() or sha256(path) != expected:
                raise ValueError('DS compiled water fallback changed or is stale; review and regenerate: ' + str(path))
    checks = [
        ('model_json_sha256', root / 'build/rd-courses' / content / 'course/model.json'),
        ('kmp_sha256', root / 'assets/courses' / content / 'course.kmp'),
        ('geometry_receipt_sha256', root / 'build/rd-courses' / content / 'receipt.json'),
    ]
    for key, path in checks:
        if not path.is_file() or sha256(path) != record.get(key):
            raise ValueError(f'Water {key} changed or missing for {content}; regenerate and review: {path}')
    if hashlib.sha256(raw).hexdigest() != record.get('metadata_sha256'):
        raise ValueError('Water metadata changed for ' + content + '; regenerate and review')
    return True
