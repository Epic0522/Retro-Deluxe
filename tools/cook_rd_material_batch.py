"""Forward-cook proven shared object models with their existing runtime names."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import shutil

import numpy as np

from cook_course_objects import cook_object_model
from cook_retro_deluxe import ROOT, OUT
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev


def digest(path):
    value = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(4 * 1024 * 1024), b''):
            value.update(block)
    return value.hexdigest()


def write_json(path, value):
    temporary = path.with_suffix(path.suffix + '.next')
    temporary.write_text(json.dumps(value, indent=2) + '\n')
    temporary.replace(path)


def compare_programs(document):
    results = []
    for model in document['models']:
        for shape in model['shapes']:
            program = shape.get('tevProgram') or {}
            if not program.get('quantizedEndpointApproximation'):
                continue
            count = 65536
            seed = int(hashlib.sha256((model['name'] + '/' + shape['name']).encode()).hexdigest()[:8], 16)
            rng = np.random.default_rng(seed)
            raster = rng.integers(0, 256, (count, 4)) / 255.
            maps = {index: rng.integers(0, 256, (count, 4)) / 255. for index in range(8)}
            expected = evaluate_tev(shape['sourceMaterial'], maps, raster)
            bindings = [shape['primaryMap'], shape['secondaryMap']]
            if (shape.get('reflection') or {}).get('mode') == 34:
                bindings.reverse()
            textures = [maps[index] if index >= 0 else np.ones_like(raster) for index in bindings]
            encoded = program['bufferRgb'], program['bufferAlpha'], program['stages']
            continuous = shade_tev(encoded, raster, *textures)
            byte = evaluate_pica(encoded, raster, *textures)
            float_error = float(np.abs(expected - continuous).max())
            byte_error = float(np.abs(expected - byte).max())
            if max(float_error, byte_error) > 5 / 255:
                raise ValueError(f"Unverified approximation error {shape['material']}: {float_error}, {byte_error}")
            results.append(dict(material=shape['material'], shape=shape['name'], samples=count,
                                floatError=float_error, byteError=byte_error, precision='explicit approximation',
                                endpointKind='konst' if shape['sourceMaterial']['gxMaterial']['tevStages'][0]['colorInA'] == 14 else 'register'))
    return results


def stage(job, directory, recipe):
    for source in [job['archive'], job['brres'], *job['texture_sources']]:
        if digest(Path(source['path'])) != source['sha256']:
            raise ValueError('Source changed: ' + source['path'])
    work = directory / job['job_id']
    work.mkdir(parents=True, exist_ok=True)
    receipt_path = work / 'staged.json'
    signature = hashlib.sha256((recipe + json.dumps(job, sort_keys=True)).encode()).hexdigest()
    if receipt_path.is_file():
        receipt = json.loads(receipt_path.read_text())
        if receipt.get('signature') == signature and all(
                (work / 'output' / row['path']).is_file() and
                digest(work / 'output' / row['path']) == row['sha256'] for row in receipt['files']):
            return receipt
    output = work / 'output'
    export = work / 'export'
    export.mkdir(exist_ok=True)
    report = cook_object_model(
        course=job['owner'], archive=Path(job['brres']['path']), model=job['model'],
        texture_sources=[Path(row['path']) for row in job['texture_sources']],
        stem=job['stem'], texture_prefix=job['texture_prefix'], work=export, output=output,
        shared=job['shared'], encoded_textures=set(), texture_overrides={})
    if report is None or report['gmdl'] != job['mesh'] or report['bank'] != job['bank']:
        raise ValueError('Model or animation bank changed its fixed runtime binding: ' + job['mesh'])
    document = json.loads((export / 'model.json').read_text())
    comparison = compare_programs(document)
    old = json.loads((Path(job['source_export']) / 'model.json').read_text())
    old_textures = {row['name']: row for row in old['textures']}
    raw_pins = {(row['name'], row['suffix']): row
                for row in job['source_proof'].get('raw_textures', [])}
    for texture in document['textures']:
        previous = old_textures.get(texture['name'])
        if previous is None:
            raise ValueError('Texture was absent from the proven export: ' + texture['name'])
        for field in ['width', 'height', 'format', 'paletteFormat']:
            if texture.get(field) != previous.get(field):
                raise ValueError('Texture layout changed: ' + texture['name'])
        for suffix in ['.bin', '.pal']:
            current = export / (texture['file'] + suffix)
            original = Path(job['source_export']) / (previous['file'] + suffix)
            pin = raw_pins.get((texture['name'], suffix))
            if pin is not None:
                if digest(Path(pin['path'])) != pin['sha256'] or not current.is_file() or digest(current) != pin['sha256']:
                    raise ValueError('Named texture source differs from proof: ' + texture['name'] + suffix)
            elif current.is_file() != original.is_file() or current.is_file() and digest(current) != digest(original):
                raise ValueError('Texture source differs from proven export: ' + texture['name'] + suffix)
    model_receipt = output / 'models' / (job['stem'] + '-receipt.json')
    metadata = json.loads(model_receipt.read_text())
    metadata['material_batch_source'] = job
    metadata['material_batch_recipe'] = recipe
    write_json(model_receipt, metadata)
    files = [dict(path=str(path.relative_to(output)), sha256=digest(path), bytes=path.stat().st_size)
             for path in sorted(output.rglob('*')) if path.suffix in ['.gmdl', '.dobj', '.t3x']]
    files.append(dict(path=str(model_receipt.relative_to(output)), sha256=digest(model_receipt),
                      bytes=model_receipt.stat().st_size))
    receipt = dict(signature=signature, job=job, report=report, comparison=comparison, files=files,
                   targetApplied=any(row['endpointKind'] == 'register' for row in comparison))
    write_json(receipt_path, receipt)
    print('STAGED', job['mesh'], len(comparison), 'approximated shapes', flush=True)
    return receipt


def publish(receipt, directory):
    job = receipt['job']
    work = directory / job['job_id']
    backup = work / 'previous'
    pending = []
    for row in receipt['files']:
        source = work / 'output' / row['path']
        destination = OUT / row['path']
        if digest(source) != row['sha256']:
            raise ValueError('Staged output changed: ' + row['path'])
        if destination.is_file() and digest(destination) == row['sha256']:
            continue
        previous = backup / row['path']
        if destination.is_file() and not previous.exists():
            previous.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(destination, previous)
        destination.parent.mkdir(parents=True, exist_ok=True)
        temporary = destination.with_suffix(destination.suffix + '.next')
        shutil.copy2(source, temporary)
        if digest(temporary) != row['sha256']:
            raise ValueError('Incomplete staged copy: ' + row['path'])
        pending.append((temporary, destination))
    for temporary, destination in pending:
        temporary.replace(destination)
    print('PUBLISHED', job['mesh'], len(pending), 'files', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', type=Path, required=True)
    parser.add_argument('--workers', type=int, default=4)
    parser.add_argument('--limit', type=int)
    parser.add_argument('--apply', action='store_true')
    args = parser.parse_args()
    plan = json.loads(args.plan.read_text())
    for name, expected in plan['input_pins'].items():
        if digest(Path(name)) != expected:
            raise ValueError('Plan input changed: ' + name)
    jobs = plan['jobs'][:args.limit] if args.limit else plan['jobs']
    recipe_files = ['tools/cook_rd_material_batch.py', 'tools/cook_course_objects.py', 'tools/cook_model.py',
                    'tools/gx_material.py', 'tools/gx_samplers.py', 'tools/coplanar_layers.py',
                    'tools/world_uv.py', 'tools/course_layer_policy.py', 'tools/cook_shape_morph.py',
                    'tools/gx_tev_reference.py', 'tools/pica_tev_reference.py', 'tools/race_map_bake.py',
                    'build/export_brres.mjs']
    recipe = hashlib.sha256(b''.join((ROOT / name).read_bytes() for name in recipe_files)).hexdigest()
    directory = ROOT / 'build/dx-feedback-11/material-batch-staging' / recipe
    directory.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        staged = list(pool.map(lambda job: stage(job, directory, recipe), jobs))
    if args.apply:
        for receipt in staged:
            if receipt['targetApplied']:
                publish(receipt, directory)
    report = dict(recipe=recipe, jobs=len(staged), applied=args.apply,
                  targetApplied=sum(receipt['targetApplied'] for receipt in staged),
                  references=sorted({row['key'] for receipt in staged if receipt['targetApplied']
                                     for row in receipt['job']['references']}),
                  receipts=[str(directory / receipt['job']['job_id'] / 'staged.json') for receipt in staged])
    write_json(directory / 'summary.json', report)
    print('PASS material batch', len(staged), 'jobs', len(report['references']), 'courses', flush=True)


if __name__ == '__main__':
    main()
