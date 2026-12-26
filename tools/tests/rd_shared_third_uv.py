"""62 real source groups: animation/UV gates and independent GX/PICA samples."""
import hashlib,json,subprocess,sys,tempfile
from collections import Counter
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev

def main():
 compiled=json.loads((ROOT/'build/dx-feedback-11/tev-phase13-compiled.json').read_text());groups=json.loads((ROOT/'build/dx-feedback-11/audit-phase13-final/material-groups.json').read_text());records=[r for r in compiled if r['result'].get('reason')=='independent third coordinate'];assert len(records)==62
 grouped={}
 for r in records:grouped.setdefault(r['source'],[]).append(r)
 rows=[];static=[];archives=set();classes=Counter()
 for source,items in grouped.items():
  folder=ROOT/source;doc=json.loads(folder.read_text());srt=json.loads((folder.parent/'srt0.json').read_text())
  for r in items:
   example=groups[r['group']]['example'];matches=[s for m in doc['models'] for s in m['shapes'] if s['name']==example['shape'] and s['material']==example['material']];assert len(matches)==1,(source,example)
   material=matches[0]['sourceMaterial'];g=material['gxMaterial'];bindings=[]
   for s in g['tevStages']:
    if any(s['colorIn'+x] in (8,9) or s['alphaIn'+x]==4 for x in 'ABCD'):
     pair=(s['texMap'],s['texCoordId'])
     if pair not in bindings:bindings.append(pair)
   assert len(bindings)==3
   third=bindings[2][1];a=g['texGens'][third];choices=[];same_source=False
   for _,coord in bindings[:2]:
    b=g['texGens'][coord];same_source|=a['source']==b['source']
    if all(a[k]==b[k] for k in ('source','type','matrix','normalize')) and a['postMatrix']==64+3*third and b['postMatrix']==64+3*coord and material['texSrts'][third]==material['texSrts'][coord]:choices.append(coord)
   animated=any(any(m.get('materialName')==material['name'] for m in c.get('matAnimations',[])) for c in srt)
   kind='static_equal' if choices and not animated else 'animated_equal' if choices else 'different_srt' if same_source else 'different_source';classes[kind]+=1
   row={'group':r['group'],'source':source,'material':r['material'],'shape':example['shape'],'courses':r['courses'],'sourceMaterial':material,'srt0':srt,'classification':kind}
   rows.append(row)
   if kind=='static_equal':
    static.append({'group':r['group']});parts=Path(source).parts;assert parts[1]=='rd-courses';archive=ROOT/'assets/courses'/parts[2]/('vrcorn_model.brres' if parts[3]=='sky' else 'course_model.brres');assert archive.is_file();archives.add(str(archive.relative_to(ROOT)))
 assert classes=={'static_equal':25,'animated_equal':10,'different_srt':12,'different_source':15},classes
 with tempfile.TemporaryDirectory(prefix='rd-shared-third-') as t:
  t=Path(t);(t/'rows.json').write_text(json.dumps(rows));(t/'static.json').write_text(json.dumps(static));(t/'archives.json').write_text(json.dumps(sorted(archives)))
  build="require('esbuild').buildSync({entryPoints:['tools/rd_shared_third_uv.ts'],bundle:true,platform:'node',format:'esm',outfile:process.argv[1]})"
  subprocess.run(['node','-e',build,str(t/'helper.mjs')],cwd=ROOT,check=True)
  bundle="""import * as esbuild from 'esbuild';import fs from 'node:fs';import path from 'node:path';const src=fs.readFileSync('tools/bundle_cooker.mjs','utf8');const body=src.slice(src.indexOf('const entry=')).replace('const entry=process.argv[2];',\"const entry='tools/tests/rd_shared_third_context.ts';\").replace(/if \\(!entry \\|\\|.*throw new Error\\('Specify exactly one existing tools\\/<name>\\.ts exporter'\\);/, '');process.env.MKW_EXPORTER_OUTPUT=process.argv[1];await new (Object.getPrototypeOf(async function(){}).constructor)('esbuild','fs','path',body)(esbuild,fs,path);"""
  subprocess.run(['node','--input-type=module','-e',bundle,str(t)],cwd=ROOT,check=True)
  subprocess.run(['node',str(t/'rd_shared_third_context.mjs'),str(t/'archives.json'),str(t/'context.json')],cwd=ROOT,check=True)
  subprocess.run(['node','tools/tests/rd_shared_third_uv.mjs',str(t/'rows.json'),str(t/'static.json'),str(t/'context.json'),str(t/'results.json'),str(t/'helper.mjs')],cwd=ROOT,check=True)
  result=json.loads((t/'results.json').read_text()); report=[]
  for row in result['rows']:
   r=row['result'];entry={k:row[k] for k in ('group','source','material','shape','courses','classification')};entry['result']=r
   if r.get('program'):
    n=65536;rng=np.random.default_rng(int(row['group'][:8],16));raster=rng.integers(0,256,(n,4))/255;maps={i:rng.integers(0,256,(n,4))/255 for i in range(8)}
    expected=evaluate_tev(row['sourceMaterial'],maps,raster);inputs=[maps[b['map']] for b in r['bindings']];program=(r['bufferRgb'],r['bufferAlpha'],r['program']);f=float(np.max(np.abs(expected-shade_tev(program,raster,*inputs))));b=float(np.max(np.abs(expected-evaluate_pica(program,raster,*inputs))))
    entry.update(samples=n,floatError=f,byteError=b,strictPass=max(f,b)<=3/255,approxCandidate=max(f,b)<=5/255,archive=row['archive'],archiveSha256=hashlib.sha256((ROOT/row['archive']).read_bytes()).hexdigest(),assumption='no material CLR0/PAT0/SRT0; identical full texgen/SRT and mesh input; sampling/fog/target unverified')
    entry['arithmeticStatus']='strict-within-samples' if entry['strictPass'] else 'quantization-approximation' if entry['approxCandidate'] else 'over-5-255-do-not-enable'
   report.append(entry)
  summary=Counter('strict' if r.get('strictPass') else 'approx' if r.get('approxCandidate') else 'over-limit' if r.get('samples') else 'rejected' for r in report)
  out={'scope':'frozen phase13 source groups; sampled RGBA arithmetic only; no runtime integration','classification':dict(classes),'summary':dict(summary),'groups':report}
  (ROOT/'build/dx-feedback-11/shared-third-uv-check.json').write_text(json.dumps(out,indent=2)+'\n')
  print('results',dict(summary),'report build/dx-feedback-11/shared-third-uv-check.json')
if __name__=='__main__':main()
