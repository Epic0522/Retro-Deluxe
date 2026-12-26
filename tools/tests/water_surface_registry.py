#!/usr/bin/env python3
"""Exercise real water registry gates without modifying source or package data."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from water_surface_registry import load_water_registry, validate_water_surface


def digest(data):
    return hashlib.sha256(data).hexdigest()


def reject(fn):
    try:
        fn()
    except ValueError:
        return
    raise AssertionError('stale or missing input accepted')


with tempfile.TemporaryDirectory(prefix='water-registry-test-') as d:
    root = Path(d)
    content = 'rd_dx_77_2'
    inputs = {
        'tools/cook_water_surfaces.py': b'recipe-v1',
        f'build/rd-courses/{content}/course/model.json': b'model-v1',
        f'assets/courses/{content}/course.kmp': b'kmp-v1',
        f'build/rd-courses/{content}/receipt.json': b'receipt-v1',
    }
    for name, data in inputs.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    raw = b'WTR1-valid-fixture'
    recipe = digest(inputs['tools/cook_water_surfaces.py'])
    record = {'metadata_path': f'models/{content}_water.bin', 'metadata_sha256': digest(raw),
              'model_json_sha256': digest(inputs[f'build/rd-courses/{content}/course/model.json']),
              'kmp_sha256': digest(inputs[f'assets/courses/{content}/course.kmp']),
              'geometry_receipt_sha256': digest(inputs[f'build/rd-courses/{content}/receipt.json']),
              'recipe_sha256': recipe}
    reg = {'version': 1, 'recipe_path': 'tools/cook_water_surfaces.py', 'recipe_sha256': recipe, 'courses': {content: record}}
    path = root / 'registry.json'
    path.write_text(json.dumps(reg))
    registry = load_water_registry(path, root)
    assert validate_water_surface(content, raw, registry, root)
    assert not validate_water_surface('rd_dx_1_0', None, registry, root)
    reject(lambda: validate_water_surface(content, None, registry, root))
    reject(lambda: validate_water_surface('rd_dx_1_0', raw, registry, root))
    reject(lambda: validate_water_surface(content, raw + b'changed', registry, root))
    reject(lambda: validate_water_surface('../evil', None, registry, root))
    spoof = dict(record, metadata_path='models/rd_dx_84_0_water.bin')
    reject(lambda: validate_water_surface('rd_dx_84_0', raw, dict(registry, courses={'rd_dx_84_0': spoof}), root))
    for name, data in inputs.items():
        target = root / name
        target.write_bytes(data + b'-changed')
        if name.startswith('tools/'):
            reject(lambda: load_water_registry(path, root))
            reject(lambda: validate_water_surface(content, raw, registry, root))
        else:
            reject(lambda: validate_water_surface(content, raw, registry, root))
        target.unlink()
        if name.startswith('tools/'):
            try:
                load_water_registry(path, root)
            except (ValueError, FileNotFoundError):
                pass
            else:
                raise AssertionError('missing recipe accepted')
        else:
            reject(lambda: validate_water_surface(content, raw, registry, root))
        target.write_bytes(data)
    print('valid and unregistered-empty passed; changed or missing recipe, model, KMP, receipt, metadata and invalid key rejected')
