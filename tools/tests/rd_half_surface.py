"""Independent GX / float and byte PICA arithmetic for the four source materials."""
import hashlib, json, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from gx_tev_reference import evaluate_tev
from race_map_bake import shade_tev
from pica_tev_reference import evaluate_pica
with tempfile.TemporaryDirectory(prefix='rd-half-surface-check-') as tmp:
 out=Path(tmp)/'materials.json'
 subprocess.run(['node','tools/tests/rd_half_surface.mjs',str(out)],cwd=ROOT,check=True)
 rows=json.loads(out.read_text());results=[]
 for row in rows:
  rng=np.random.default_rng(106);raster=rng.integers(0,256,(65536,4))/255.;tex={i:rng.integers(0,256,(65536,4))/255. for i in range(2)}
  raster[:2]=[[0,0,0,0],[1,1,1,1]]
  result=row['result'];program=(result['bufferRgb'],result['bufferAlpha'],result['program']);inputs=[tex[b['map']] for b in result['bindings']]
  source=evaluate_tev(row['sourceMaterial'],tex,raster);floating=shade_tev(program,raster,*inputs);byte=evaluate_pica(program,raster,*inputs)
  errors=[float(np.abs(source-value).max()) for value in (floating,byte)];alpha=[float(np.abs(source[:,3]-value[:,3]).max()) for value in (floating,byte)]
  assert max(errors)<=5/255,(row['material'],errors)
  results.append({'material':row['material'],'samples':len(raster),'floatError':errors[0],'byteError':errors[1],'alphaFloatError':alpha[0],'alphaByteError':alpha[1],'actualStaticEligibility':row['actualStaticEligibility'],'animationFrames':row['animationFrames']})
 source_file=ROOT/'build/rd-courses/rd_dx_106_0/course/model.json'
 evidence={'scope':'GX versus float and byte PICA, already-sampled RGBA; no coordinate or target validation',
   'source':str(source_file),'sourceSha256':hashlib.sha256(source_file.read_bytes()).hexdigest(),
   'materials':[{'name':r['material'],'shape':r['shape'],'stages':r['sourceMaterial']['gxMaterial']['tevStages'],
    'texGens':r['sourceMaterial']['gxMaterial']['texGens'],'texSrts':r['sourceMaterial']['texSrts'][:2],
    'samplers':r['sourceMaterial']['samplers'],'registers':r['sourceMaterial']['colorRegisters'],
    'animationFrames':r['animationFrames'],'uvSamples':r['uvSamples'],'program':r['result']} for r in rows],
   'results':results,'strictThreshold':3/255,'approximationLimit':5/255}
 (ROOT/'build/dx-feedback-11/half-surface-source-check.json').write_text(json.dumps(evidence,indent=2)+'\n')
 print(json.dumps(results,indent=2));print('Default disabled and swap, indirect, coordinate, normal, clamp and animation negatives passed')
