"""Compare source GX with the independent Azahar software byte model.

Diagnostics remain separate from the continuous model and target acceptance.
Only unchanged within-tolerance diagnostics with exact signatures are reused.
"""
import argparse
import hashlib
import inspect
import json
from pathlib import Path

import numpy as np

from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica


def diagnose(records, continuous, previous):
    results = []
    model = Path(inspect.getfile(evaluate_pica)).read_bytes()
    reference = Path(inspect.getfile(evaluate_tev)).read_bytes()
    # Include this sampler/dispatch implementation when validating cached data.
    implementation = inspect.getsource(diagnose).encode()
    for record in records:
        compiled = record['result']
        group = record['group']
        signature = hashlib.sha256(model + reference + implementation + json.dumps(
            dict(group=group, source=record.get('sourceMaterial'), compiled=compiled, samples=256, threshold=3/255), sort_keys=True).encode()).hexdigest()
        accepted = previous.get(group, {})
        if accepted.get('inputSignature') == signature and accepted.get('diagnostic') == 'within-tolerance':
            results.append(dict(accepted, priorStatus=continuous[group]['status'], cached=True))
            continue
        row = dict(group=group, material=record['material'], priorStatus=continuous[group]['status'],
                   inputSignature=signature, cached=False)
        if not compiled.get('program'):
            row.update(diagnostic='unsupported', reason=compiled.get('reason'))
        else:
            rng = np.random.default_rng(int(group[:8], 16))
            raster = rng.integers(0, 256, (256, 4)) / 255
            raster[:2] = [[0, 0, 0, 0], [1, 1, 1, 1]]
            maps = {i: rng.integers(0, 256, (256, 4)) / 255 for i in range(8)}
            try:
                expected = evaluate_tev(record['sourceMaterial'], maps, raster)
                textures = [np.ones_like(raster) if binding.get('unused') else maps[binding['map']] for binding in compiled['bindings']]
                textures += [np.ones_like(raster)] * (2 - len(textures))
                actual = evaluate_pica((compiled['bufferRgb'], compiled['bufferAlpha'], compiled['program']),
                                       raster, *textures)
                errors = np.abs(expected - actual)
                maximum = float(errors.max())
                row.update(diagnostic='within-tolerance' if maximum <= 3/255 else 'difference',
                           maxError=maximum, meanError=float(errors.mean()), samples=256,
                           usesAddSigned=any(3 in stage[3:5] for stage in compiled['program']))
            except (ValueError, KeyError, IndexError) as error:
                row.update(diagnostic='reference-unsupported', reason=str(error))
        results.append(row)
    return results


def main():
    base = Path('build/dx-feedback-11')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiled', type=Path, default=base/'tev-phase7-final-compiled.json')
    parser.add_argument('--comparison', type=Path, default=base/'tev-phase7-final-comparison.json')
    parser.add_argument('--out', type=Path, default=base/'tev-phase7-byte-diagnostic.json')
    args = parser.parse_args()
    records = json.loads(args.compiled.read_text())
    continuous = {row['group']: row for row in json.loads(args.comparison.read_text())['groups']}
    prior = json.loads(args.out.read_text())['groups'] if args.out.is_file() else []
    rows = diagnose(records, continuous, {row['group']: row for row in prior})
    summary = {status: sum(row['diagnostic'] == status for row in rows)
               for status in sorted({row['diagnostic'] for row in rows})}
    mismatches = [row for row in rows if row['priorStatus'] == 'arithmetic-mismatch']
    remaining = [row for row in mismatches if row['diagnostic'] == 'difference']
    result = dict(scope='Azahar software diagnostic only; ADD_SIGNED 128 uncertain; target acceptance pending',
                  threshold=3/255, summary=summary,
                  oldMismatch=dict(total=len(mismatches),
                                   withinTolerance=sum(row['diagnostic'] == 'within-tolerance' for row in mismatches),
                                   remainingDifferences=len(remaining),
                                   remainingMaxError=max((row['maxError'] for row in remaining), default=None)),
                  groups=rows)
    args.out.write_text(json.dumps(result, indent=2) + '\n')
    print(summary, result['oldMismatch'], 'cached', sum(row['cached'] for row in rows))


if __name__ == '__main__':
    main()
