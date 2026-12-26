#!/usr/bin/env python3
"""Stage/publish source-proven generated-light objects with exact target checks."""
import argparse, hashlib, json, subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
import cook_rd_material_batch as base
from cook_retro_deluxe import ROOT, OUT, entries
from model_sources import visual_entry
from material_batch_overrides import register_outputs
from plan_rd_material_batch import stable_job_id
from audit_rd_compatibility import exported_materials
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev

GROUPS={'f48c869d45f47f4c1fdf8c5516825f249e482c982aea979a5136d0bbb2709cf1',
        'ae29f49a95babdf42ee91738d4c65ab5c2d69c5f8815abe38041fa4fcc62ef6c'}

def formula(material):
    stages=material['gxMaterial']['tevStages']
    if len(stages)!=3:return False
    key=lambda s,p:tuple(s[p+'In'+k] for k in 'ABCD')
    return (tuple(key(s,'color') for s in stages)==((15,8,11,10),(15,8,0,4),(15,8,1,0)) and
            tuple(key(s,'alpha') for s in stages)==((7,7,6,7),(7,4,6,7),(0,7,7,7)) and
            stages[0]['konstAlphaSel']==stages[1]['konstAlphaSel']==30 and material['colorConstants'][2]['a']==1)

def check_light(job, directory):
    work=directory/job['job_id'];oldpath=Path(job['source_export']);old=json.loads((oldpath/'model.json').read_text());new=json.loads((work/'export/model.json').read_text())
    candidates=job['source_proof']['shape_candidates']
    if not candidates or any(c['group'] not in GROUPS for c in candidates):raise ValueError('Unexpected candidate group')
    expected={(c['shape'],c['material']):c['group'] for c in candidates}
    if len(expected)!=len(candidates):raise ValueError('Ambiguous candidate shape')
    actual={(r['shape'],r['material']):r['group'] for r in exported_materials(oldpath)}
    if any(actual.get(k)!=v for k,v in expected.items()):raise ValueError('Original source group changed')
    def collect(doc):
        result=[]
        for model in doc['models']:
            for shape in model['shapes']:result.append((model['name'],shape['name'],shape['material'],shape))
        return result
    before,after=collect(old),collect(new)
    if len(before)!=len(after):raise ValueError('Shape count changed')
    results=[];seen=set()
    for a,b in zip(before,after):
        if a[:3]!=b[:3]:raise ValueError('Shape identity/order changed')
        name=(a[1],a[2]);source=a[3];shape=b[3]
        if name not in expected:
            if source!=shape:raise ValueError('Non-target shape changed: '+str(a[:3]))
            continue
        if name in seen:raise ValueError('Duplicate target shape')
        seen.add(name)
        if source['sourceMaterial']!=shape['sourceMaterial'] or len(source['vertices'])!=len(shape['vertices']):
            raise ValueError('Target source material/geometry changed: '+str(name))
        for old_vertex,new_vertex in zip(source['vertices'],shape['vertices']):
            # Unit1 is now lm_0: exporter carries the normal-derived preview
            # coordinate there instead of the old fallback's duplicate UV0.
            if old_vertex[:8]!=new_vertex[:8] or old_vertex[10:]!=new_vertex[10:] or any(
                    abs(new_vertex[8+i]-(.5+.5*new_vertex[3+i]))>1e-7 for i in range(2)):
                raise ValueError('Target non-light geometry/UV or lm0 normal coordinate changed: '+str(name))
        mat=shape['sourceMaterial'];stages=mat['gxMaterial']['tevStages'];program=shape.get('tevProgram') or {}
        if not formula(mat) or (shape.get('reflection') or {}).get('mode')!=35 or not program.get('stages'):
            raise ValueError('Target did not become expected mode35 source formula: '+str(name))
        if (shape.get('primaryMap'),shape.get('secondaryMap'))!=(stages[1]['texMap'],stages[0]['texMap']):
            raise ValueError('Generated-light sampler route changed: '+str(name))
        count=65536;seed=int(hashlib.sha256((a[0]+'/'+a[1]+'/'+expected[name]).encode()).hexdigest()[:8],16)
        rng=np.random.default_rng(seed);raster=rng.integers(0,256,(count,4))/255.;maps={i:rng.integers(0,256,(count,4))/255. for i in range(8)}
        for i,x in enumerate((0,1,254,255)):
            raster[i,:]=x/255.
            for t in maps.values():t[i,:]=x/255.
        reference=evaluate_tev(mat,maps,raster);bindings=[stages[1]['texMap'],stages[0]['texMap'],stages[2]['texMap']]
        encoded=(program['bufferRgb'],program['bufferAlpha'],program['stages']);inputs=[maps[i] for i in bindings]
        floats=shade_tev(encoded,raster,*inputs);byte=evaluate_pica(encoded,raster,*inputs)
        ef=float(np.abs(reference-floats).max());eb=float(np.abs(reference-byte).max());af=float(np.abs(reference[:,3]-floats[:,3]).max());ab=float(np.abs(reference[:,3]-byte[:,3]).max())
        if max(ef,eb)>5/255 or max(af,ab)>3/255:raise ValueError(f'Light arithmetic exceeds bounds {name}: {ef}, {eb}, alpha {af}, {ab}')
        results.append({'group':expected[name],'model':a[0],'shape':name[0],'material':name[1],'samples':count,'floatError':ef,'byteError':eb,'alphaFloatError':af,'alphaByteError':ab,'bindings':bindings,'reflectionMode':35})
    if seen!=set(expected):raise ValueError('Missing target candidate')
    oldbank=oldpath/'bank.json';newbank=work/'export/bank.json'
    if not oldbank.is_file() or not newbank.is_file() or json.loads(oldbank.read_text())!=json.loads(newbank.read_text()):raise ValueError('Animation bank metadata changed or unavailable')
    return results

def stage(job,directory,recipe):
    if job['job_id']!=stable_job_id(job):raise ValueError('Job ID/source identity mismatch')
    proof=job['source_proof']
    for rec in [proof['source_model'],*proof.get('raw_textures',[]),proof.get('owner_receipt'),proof.get('mesh_receipt')]:
        if rec and base.digest(Path(rec['path']))!=rec['sha256']:raise ValueError('Pinned source proof changed: '+rec['path'])
    # stage() performs the existing archive, BRRES, external texture and named
    # source texture validation and emits the original material-batch metadata.
    receipt=base.stage(job,directory,recipe)
    # An unrelated register approximation cannot authorize a light job. A
    # rejection must leave no independently publishable light receipt behind.
    receipt['targetApplied']=False
    receipt['comparison']=[]
    base.write_json(directory/job['job_id']/'staged.json',receipt)
    results=check_light(job,directory)
    receipt['comparison']=results;receipt['targetApplied']=bool(results);base.write_json(directory/job['job_id']/'staged.json',receipt)
    return receipt

def verify_references(jobs):
    specs={(j['resource'],j['model'],j['mesh'],j['bank']):j for j in jobs}
    if len(specs)!=len(jobs):raise ValueError('Duplicate target runtime binding')
    seen={spec:set() for spec in specs}
    for entry in entries():
        content=entry['content'];listing=OUT/'models'/(content+'_visuals.list')
        receipt=ROOT/'build/rd-courses'/content/'receipt.json'
        rows=[visual_entry(line) for line in listing.read_text().splitlines() if line.strip()]
        data=json.loads(receipt.read_text());expected=[[str(x[k]) for k in ('resource','model','gmdl','bank')] for x in data['objects']]
        if rows!=expected:raise ValueError('Course receipt/visuals disagree: '+content)
        for row in rows:
            spec=tuple(row)
            if spec in seen:seen[spec].add((entry['key'],content))
    for spec,job in specs.items():
        if seen[spec]!={(r['key'],r['content']) for r in job['references']}:
            raise ValueError('Target course references changed: '+job['mesh'])

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--plan',type=Path,required=True);p.add_argument('--workers',type=int,default=4);p.add_argument('--limit',type=int);p.add_argument('--apply',action='store_true');p.add_argument('--exporter',type=Path,help='Temporary test bundle; cannot publish');a=p.parse_args()
    if a.apply and a.exporter:raise ValueError('Temporary exporter cannot publish')
    plan=json.loads(a.plan.read_text())
    for name,expected in plan['input_pins'].items():
        if base.digest(Path(name))!=expected:raise ValueError('Plan input changed: '+name)
    jobs=plan['jobs'][:a.limit] if a.limit else plan['jobs'];exporter=a.exporter.resolve() if a.exporter else ROOT/'build/export_brres.mjs'
    verify_references(jobs)
    recipe_files=['tools/cook_rd_light_batch.py','tools/cook_rd_material_batch.py','tools/cook_course_objects.py','tools/cook_model.py','tools/gx_material.py','tools/gx_samplers.py','tools/coplanar_layers.py','tools/world_uv.py','tools/course_layer_policy.py','tools/cook_shape_morph.py','tools/gx_tev_reference.py','tools/pica_tev_reference.py','tools/race_map_bake.py']
    recipe=hashlib.sha256(b''.join((ROOT/name).read_bytes() for name in recipe_files)+exporter.read_bytes()).hexdigest()
    directory=ROOT/'build/dx-feedback-11/material-batch-staging'/recipe;directory.mkdir(parents=True,exist_ok=True)
    if a.exporter:
        original=subprocess.run
        def use_temporary(args,*args2,**kwargs):
            if isinstance(args,(tuple,list)) and len(args)>1 and str(args[0])=='node' and str(args[1])==str(ROOT/'build/export_brres.mjs'):
                args=list(args);args[1]=str(exporter)
            return original(args,*args2,**kwargs)
        subprocess.run=use_temporary
    failures=[];staged=[]
    def attempt(job):
        try:return stage(job,directory,recipe),None
        except Exception as exc:return None,{'job_id':job['job_id'],'mesh':job['mesh'],'reason':str(exc)}
    with ThreadPoolExecutor(max_workers=a.workers) as pool:
        for receipt,error in pool.map(attempt,jobs):
            if error:failures.append(error);print('REJECT',error['mesh'],error['reason'],flush=True)
            else:staged.append(receipt)
    if a.apply:
        for receipt in staged:
            if receipt['targetApplied']:base.publish(receipt,directory)
    report={'recipe':recipe,'jobs':len(staged),'attempted':len(jobs),'applied':a.apply,'targetApplied':sum(x['targetApplied'] for x in staged),
            'references':sorted({r['key'] for x in staged if x['targetApplied'] for r in x['job']['references']}),
            'receipts':[str(directory/x['job']['job_id']/'staged.json') for x in staged],'failures':failures,
            'exporter':str(exporter),'exporterSha256':base.digest(exporter)}
    base.write_json(directory/'summary.json',report)
    if a.apply:
        for receipt in staged:
            if receipt['targetApplied']:register_outputs(receipt,directory/receipt['job']['job_id']/'output',recipe)
    print('LIGHT BATCH',len(staged),'passed',len(failures),'rejected',len(report['references']),'courses',recipe,flush=True)
    return bool(failures)

if __name__=='__main__':raise SystemExit(main())
