"""Byte-model diagnostics reuse only unchanged, within-tolerance inputs."""
import json
from pathlib import Path
import sys
from copy import deepcopy

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from diagnose_pica_tev import diagnose

base = ROOT / 'build/dx-feedback-11'
known = json.loads((base / 'tev-phase8-byte-diagnostic.json').read_text())['groups']
group = next(row['group'] for row in known if row['diagnostic'] == 'within-tolerance')
record = next(row for row in json.loads((base / 'tev-phase8-compiled.json').read_text()) if row['group'] == group)
continuous = {group: dict(status='arithmetic-pass')}
first = diagnose([record], continuous, {})[0]
assert first['diagnostic'] == 'within-tolerance' and not first['cached']
assert diagnose([record], continuous, {group: first})[0]['cached']
changed = deepcopy(record)
changed['sourceMaterial']['colorRegisters'][0]['a'] = .25
assert not diagnose([changed], continuous, {group: first})[0]['cached']
changed_metadata = dict(record, courses=['same source, another course'])
assert diagnose([changed_metadata], continuous, {group: first})[0]['cached']
failed = dict(first, diagnostic='difference')
assert not diagnose([record], continuous, {group: failed})[0]['cached']
print('PASS byte diagnostic exact-input cache and failure recheck')
