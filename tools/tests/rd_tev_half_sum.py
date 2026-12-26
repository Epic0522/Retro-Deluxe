#!/usr/bin/env python3
"""Check half-scaled sums, including a previous-register operand."""
import json, subprocess, tempfile, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path('tools').resolve()))
from gx_tev_reference import evaluate_tev
from race_map_bake import shade_tev
rows=json.loads(Path('build/dx-feedback-11/tev-phase6-compiled.json').read_text())
m=next(r['sourceMaterial'] for r in rows if r['material']=='N64RStar_00_Alb')
s=m['gxMaterial']['tevStages']
s[:]=s[:2]
for st in s:
 st.update(colorOp=0,alphaOp=0,colorBias=0,alphaBias=0,colorRegId=0,alphaRegId=0,colorClamp=True,alphaClamp=True,indTexMatrix=0,channelId=0)
s[0].update(colorInA=15,colorInB=8,colorInC=12,colorInD=15,colorScale=0,alphaInA=7,alphaInB=4,alphaInC=6,alphaInD=7,alphaScale=0,konstAlphaSel=0)
s[1].update(colorInA=8,colorInB=8,colorInC=15,colorInD=0,colorScale=3,alphaInA=4,alphaInB=4,alphaInC=7,alphaInD=0,alphaScale=3)
with tempfile.TemporaryDirectory() as d:
 p=Path(d); (p/'material.json').write_text(json.dumps(m)); out=p/'compiler.mjs'
 subprocess.run(['node','-e',"require('esbuild').buildSync({entryPoints:['tools/gx_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:process.argv[1]})",str(out)],check=True)
 script="import fs from 'node:fs';import {compileTev} from "+json.dumps(out.as_uri())+";console.log(JSON.stringify(compileTev(JSON.parse(fs.readFileSync(process.argv[1])))))"
 result=json.loads(subprocess.check_output(['node','--input-type=module','-e',script,str(p/'material.json')],text=True))
 assert len(result.get('program',[]))==3, result
 assert result['bufferRgb'] and result['bufferAlpha'],result
 rng=np.random.default_rng(99); raster=rng.integers(0,256,(4096,4))/255
 maps={i:rng.integers(0,256,(4096,4))/255 for i in range(8)}
 textures=[maps[b['map']] for b in result['bindings']]; textures += [np.ones_like(raster)]*(2-len(textures))
 expected=evaluate_tev(m,maps,raster); actual=shade_tev((result['bufferRgb'],result['bufferAlpha'],result['program']),raster,*textures)
 error=float(np.abs(expected-actual).max()); assert error<=3/255,error
 print('PASS half RGB and alpha sums with previous buffer; max error',error)
