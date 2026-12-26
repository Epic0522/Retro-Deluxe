"""Persist explicitly published, source-proven material-batch runtime outputs.

The caller registers only after batch publication has completed. Runtime reads
are always verified against the pinned staged bytes; missing or changed sources
fail closed instead of silently falling back to the older stock pack.
"""
import fcntl
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import tempfile
from course_catalog import ROOT

REGISTRY = ROOT / 'build/dx-feedback-11/material-batch-overrides.json'
STAGING = ROOT / 'build/dx-feedback-11/material-batch-staging'
OUT = ROOT / 'sd-card/3ds/rd-3ds'
HEX = re.compile(r'^[0-9a-f]{64}$')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def valid_name(name):
    if not isinstance(name, str) or '\\' in name:
        return False
    p = PurePosixPath(name)
    return (len(p.parts) == 2 and str(p) == name and p.parts[1] not in ('.', '..') and
            ((p.parts[0] == 'models' and p.suffix in ('.gmdl', '.dobj')) or
             (p.parts[0] == 'textures' and p.suffix == '.t3x')))


def read_registry():
    raw = REGISTRY.read_bytes() if REGISTRY.is_file() else b''
    if not raw:
        if REGISTRY.is_file():
            raise ValueError('Empty material batch override registry')
        return {'version': 1, 'assets': {}}, digest(raw)
    data = json.loads(raw)
    if data.get('version') != 1 or not isinstance(data.get('assets'), dict):
        raise ValueError('Invalid material batch override registry')
    for name, item in data['assets'].items():
        if not valid_name(name) or not isinstance(item, dict) or not HEX.fullmatch(item.get('sha256', '')) or not HEX.fullmatch(item.get('recipe', '')) or not HEX.fullmatch(item.get('job_id', '')):
            raise ValueError('Invalid material batch override record: ' + str(name))
        source = Path(item.get('source', ''))
        expected = (STAGING / item['recipe'] / item['job_id'] / 'output' / name).resolve()
        if not source.is_absolute() or source.resolve() != expected or not expected.is_relative_to(STAGING.resolve()):
            raise ValueError('Invalid material batch override source: ' + name)
    return data, digest(raw)


def load_registry():
    return read_registry()[0]


def registry_signature():
    return read_registry()[1]


def read_override(registry, name):
    item = registry['assets'].get(name)
    if item is None:
        return None
    data = Path(item['source']).read_bytes()
    if digest(data) != item['sha256']:
        raise ValueError('Material batch override source changed: ' + name)
    return data


def register_outputs(receipt, stage_output, recipe):
    """Atomically register one already-published staged receipt's runtime files.

    `receipt` is a staged.json dict or path. `stage_output` must be its exact
    recipe/job/output directory. Both an applied summary and matching published
    runtime files are required; non-runtime receipt metadata stays in staging.
    """
    if isinstance(receipt, (str, Path)):
        receipt = json.loads(Path(receipt).read_text())
    if not isinstance(receipt, dict) or receipt.get('targetApplied') is not True:
        raise ValueError('Material batch receipt was not applied to its target')
    if not isinstance(recipe, str) or not HEX.fullmatch(recipe):
        raise ValueError('Invalid material batch recipe')
    job = receipt.get('job', {})
    job_id = job.get('job_id', '')
    if not isinstance(job_id, str) or not HEX.fullmatch(job_id):
        raise ValueError('Invalid material batch job ID')
    work = (STAGING / recipe / job_id).resolve()
    stage_output = Path(stage_output).resolve()
    if not work.is_relative_to(STAGING.resolve()) or stage_output != work / 'output':
        raise ValueError('Invalid material batch staging directory')
    staged_path = work / 'staged.json'
    if json.loads(staged_path.read_text()) != receipt:
        raise ValueError('Material batch staged receipt changed')
    expected_signature = digest((recipe + json.dumps(job, sort_keys=True)).encode())
    if receipt.get('signature') != expected_signature:
        raise ValueError('Material batch recipe/job signature mismatch')
    summary = json.loads((work.parent / 'summary.json').read_text())
    if summary.get('recipe') != recipe or summary.get('applied') is not True or not any(
            Path(p).resolve() == staged_path for p in summary.get('receipts', [])):
        raise ValueError('Material batch publication has not been confirmed')
    records = {}
    for row in receipt.get('files', []):
        name = row.get('path')
        if not valid_name(name):
            # The model receipt is audit metadata, not a runtime override.
            if isinstance(name, str) and name == 'models/' + job['stem'] + '-receipt.json':
                continue
            raise ValueError('Invalid material batch runtime path: ' + str(name))
        if name in records or not HEX.fullmatch(row.get('sha256', '')):
            raise ValueError('Invalid or duplicate material batch output: ' + name)
        source = (stage_output / name).resolve()
        if not source.is_relative_to(stage_output):
            raise ValueError('Escaped material batch output: ' + name)
        data = source.read_bytes()
        if digest(data) != row['sha256'] or len(data) != row.get('bytes'):
            raise ValueError('Material batch staged output changed: ' + name)
        published = OUT / name
        if not published.is_file() or digest(published.read_bytes()) != row['sha256']:
            raise ValueError('Material batch output is not published: ' + name)
        records[name] = dict(source=str(source), sha256=row['sha256'], recipe=recipe,
                             job_id=job_id, staged_receipt=str(staged_path),
                             staged_receipt_sha256=digest(staged_path.read_bytes()),
                             source_proof=job.get('source_proof'), archive=job.get('archive'),
                             brres=job.get('brres'), texture_sources=job.get('texture_sources'))
    required = {'models/' + job['mesh'] + '.gmdl'}
    if job.get('bank') != '-':
        required.add('models/' + job['bank'] + '.dobj')
    if not required <= records.keys():
        raise ValueError('Missing published material batch model or bank')
    REGISTRY.parent.mkdir(parents=True, exist_ok=True)
    with (REGISTRY.parent / (REGISTRY.name + '.lock')).open('a+b') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        registry = load_registry()
        registry['assets'].update(records)
        with tempfile.NamedTemporaryFile(mode='w', dir=REGISTRY.parent, prefix=REGISTRY.name+'.', delete=False) as stream:
            json.dump(registry, stream, indent=2, sort_keys=True)
            stream.write('\n')
            temporary = Path(stream.name)
        os.replace(temporary, REGISTRY)
    return records
