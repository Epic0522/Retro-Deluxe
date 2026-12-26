#!/usr/bin/env python3
import json, subprocess, tempfile, sys
from pathlib import Path
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'tools'))
from check_rd_tev_samples import check
source=json.loads((root/'build/rd-courses/rd_dx_119_1/course/model.json').read_text())
materials=[s['sourceMaterial'] for s in source['models'][0]['shapes'] if s['material'] in ('rd_saturn.001','rd_moon_side.001')]
with tempfile.TemporaryDirectory() as tmp:
 bundle=Path(tmp)/'planet.mjs'
 subprocess.run([str(root/'node_modules/.bin/esbuild'),str(root/'tools/rd_planet.ts'),'--bundle','--platform=node','--format=esm',f'--outfile={bundle}'],check=True,stdout=subprocess.DEVNULL)
 script="const f=await import(process.argv[1]);let s='';for await (const x of process.stdin)s+=x;let m=JSON.parse(s);let fn=m.name==='rd_saturn.001'?f.compileSaturn:f.compileMoonSide;let out=fn(m);m.gxMaterial.tevStages[1].colorBias=1;if(fn(m)!==null)throw Error('invalid match');console.log(JSON.stringify(out));"
 for mat in materials:
  compiled=json.loads(subprocess.run(['node','--input-type=module','-e',script,bundle.as_uri()],input=json.dumps(mat),text=True,capture_output=True,check=True).stdout)
  assert compiled
  record=dict(group='12345678',material=mat['name'],courses=['dx119:1'],sourceMaterial=mat,result=compiled)
  result=check([record],samples=65536)[0]
  print(json.dumps(result,indent=2))
  assert result['status']=='arithmetic-pass'
