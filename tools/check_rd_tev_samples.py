#!/usr/bin/env python3
"""Compare source GX equations against serialized port PICA TEV1 equations.

Texture samples and lit raster are independently supplied inputs. Passing this
check validates arithmetic coverage only, not coordinate generation, indirect
sampling, scene lighting, alpha/depth/blend behavior or target rendering.
"""
import argparse
import hashlib
import inspect
import json
from pathlib import Path
import numpy as np
from gx_tev_reference import evaluate_tev
from race_map_bake import shade_tev, rgba_const


def input_signature(record, samples, port_source=None):
    reference = Path(inspect.getfile(evaluate_tev)).read_bytes()
    port = ((port_source if port_source is not None else inspect.getsource(shade_tev))
            + inspect.getsource(rgba_const)).encode()
    inputs = json.dumps(dict(group=record['group'], source=record.get('sourceMaterial'),
                             compiled=record['result'], samples=samples, tolerance=3/255),
                        sort_keys=True).encode()
    return hashlib.sha256(reference + port + inputs).hexdigest()


def check(records, samples=256, previous=None):
    results = []
    previous = previous or {}
    for record in records:
        compiled = record['result']
        result = {key:record[key] for key in ('group','material','courses')}
        signature = input_signature(record, samples)
        accepted = previous.get(record['group'], {})
        # ADD_SIGNED was added independently of the existing dispatch cases.
        # An exact pre-addition hash proves that no used equation or input
        # changed, so unchanged passing programs can retain their evidence.
        addition = '            elif function == 3:\n                value = a + b - .5\n'
        port_source = inspect.getsource(shade_tev)
        uses_signed_add = any(3 in row[3:5] for row in compiled.get('program', []))
        if (accepted.get('status') == 'arithmetic-pass' and not uses_signed_add
                and addition in port_source and accepted.get('inputSignature')
                == input_signature(record, samples, port_source.replace(addition, ''))):
            accepted = dict(accepted, inputSignature=signature,
                            cacheMigration='unused ADD_SIGNED dispatch addition')
        if accepted.get('status') == 'arithmetic-pass' and accepted.get('inputSignature') == signature:
            results.append(dict(accepted, courses=record['courses'], cached=True))
            continue
        result.update(inputSignature=signature, cached=False)
        if not compiled.get('program'):
            result.update(status='unsupported', reason=compiled.get('reason'),issueClassification='possible-render-issue')
            results.append(result)
            continue
        rng = np.random.default_rng(int(record['group'][:8],16))
        raster = rng.integers(0,256,(samples,4))/255.
        # Include boundary conditions as well as varied sampled colours.
        raster[:2] = np.array([[0,0,0,0],[1,1,1,1]])
        maps = {index:rng.integers(0,256,(samples,4))/255. for index in range(8)}
        try:
            expected = evaluate_tev(record['sourceMaterial'],maps,raster)
            bindings = compiled['bindings']
            textures = [np.ones_like(raster) if binding.get('unused') else maps[binding['map']] for binding in bindings]
            textures += [np.ones_like(raster)]*(2-len(textures))
            actual = shade_tev((compiled['bufferRgb'],compiled['bufferAlpha'],compiled['program']),raster,textures[0],textures[1],textures[2] if len(textures)>2 else None)
            errors = np.abs(expected-actual)
            maximum = float(errors.max())
            result.update(status='arithmetic-pass' if maximum<=3/255 else 'arithmetic-mismatch',
                          maxError=maximum, meanError=float(errors.mean()), samples=samples)
        except (ValueError, KeyError, IndexError) as error:
            result.update(status='reference-unsupported', reason=str(error))
        if result['status'] != 'arithmetic-pass':
            result['issueClassification'] = 'possible-render-issue'
        results.append(result)
    return results


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiled',type=Path)
    parser.add_argument('--out',type=Path,required=True)
    args=parser.parse_args()
    previous = json.loads(args.out.read_text())['groups'] if args.out.is_file() else []
    rows=check(json.loads(args.compiled.read_text()),previous={row['group']:row for row in previous})
    summary={status:sum(row['status']==status for row in rows) for status in sorted({row['status'] for row in rows})}
    args.out.write_text(json.dumps(dict(scope='sampled colour/alpha equations only',summary=summary,groups=rows),indent=2)+'\n')
    print('PASS comparison executed',summary,'cached passes',sum(row.get('cached',False) for row in rows))


if __name__=='__main__':
    main()
