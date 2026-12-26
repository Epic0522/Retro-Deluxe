"""Check inactive GX indirect selectors without discarding coordinate effects."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from check_rd_tev_samples import check


def main():
    work = ROOT / 'build/dx-feedback-11'
    before = {row['group']: row for row in json.loads((work / 'tev-phase7-full-compiled.json').read_text())}
    after = json.loads((work / 'tev-phase7-final-compiled.json').read_text())
    cases = [row for row in after if row['result'].get('program')
             and before[row['group']]['result'].get('reason') == 'indirect texture matrix']
    assert cases, 'No real inactive-indirect regression fixtures'
    for row in cases:
        gx = row['sourceMaterial']['gxMaterial']
        assert not gx['indTexStages']
        assert all(not stage['indTexWrapS'] and not stage['indTexWrapT']
                   and not stage['indTexAddPrev'] for stage in gx['tevStages'])
    results = check(cases, samples=4096)
    assert all(row['status'] == 'arithmetic-pass' for row in results), results
    with tempfile.TemporaryDirectory() as directory:
        bundle = Path(directory) / 'tev.mjs'
        subprocess.run(['node_modules/.bin/esbuild', 'tools/gx_tev.ts', '--bundle',
                        '--platform=node', '--format=esm', '--outfile=' + str(bundle)],
                       cwd=ROOT, check=True, capture_output=True)
        script = '''
import fs from 'node:fs';
const {compileTev}=await import(process.argv[1]);
const m=JSON.parse(fs.readFileSync(0,'utf8'));
for(const key of ['indTexWrapS','indTexWrapT','indTexAddPrev']){
 const variant=structuredClone(m);
 variant.gxMaterial.tevStages[0][key]=1;
 if(compileTev(variant).program)throw Error('Ignored '+key);
}
const active=structuredClone(m);
active.gxMaterial.indTexStages.push({texCoordId:0,texture:0});
if(compileTev(active).reason!=='indirect texture matrix')throw Error('Ignored active indirect stage');
'''
        subprocess.run(['node', '--input-type=module', '-e', script, bundle.as_uri()],
                       input=json.dumps(cases[0]['sourceMaterial']), text=True, check=True)
    print('PASS', len(cases), 'real inactive indirect materials and active/wrap/accumulation negatives')


if __name__ == '__main__':
    main()
