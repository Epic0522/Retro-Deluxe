"""Fresh BRRES export through isolated bundle; never touches production assets."""
import json,os,pathlib,subprocess,tempfile
ROOT=pathlib.Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='rd-light-export-test-') as temp:
    temp=pathlib.Path(temp);bundle=temp/'bundle';env={**os.environ,'MKW_EXPORTER_OUTPUT':str(bundle)}
    subprocess.run(['node','tools/bundle_cooker.mjs','tools/export_brres.ts'],cwd=ROOT,env=env,check=True)
    for key,resource,material in [('rd_dx_5_0','puchi_pakkun','pakkun_tx'),('rd_dx_7_0','monte_a','monM_mat')]:
        folder=ROOT/'assets/courses'/key;out=temp/key;out.mkdir();bank=out/'bank.dobj'
        source_paths=[folder/n for n in ('course_model.brres','vrcorn_model.brres') if (folder/n).exists()]
        env={**os.environ,'MKW_FREEZE_NONLINEAR_UV':'1','MKW_OBJECT_MATERIALS':'1','MKW_RETAIL_LIGHTING':'1','MKW_OBJECT_BANK':str(bank),'MKW_TEXTURE_SOURCES':os.pathsep.join(map(str,source_paths))}
        subprocess.run(['node',str(bundle/'export_brres.mjs'),str(folder/(resource+'.brres')),str(out),resource],cwd=ROOT,env=env,check=True,stdout=subprocess.DEVNULL)
        doc=json.loads((out/'model.json').read_text());prior=json.loads((ROOT/'build/object-exports'/key/resource/resource/'model.json').read_text())
        old={(m['name'],s['name'],s['material']):s for m in prior['models'] for s in m['shapes']}
        matches=[(m['name'],s) for m in doc['models'] for s in m['shapes'] if s['material']==material];assert matches
        for model,s in matches:
            assert s['sourceMaterial']==old[(model,s['name'],material)]['sourceMaterial']
            assert 'retailLightStaticAnimationProof' not in s['sourceMaterial']
            assert s.get('tevProgram') and (s.get('reflection') or {}).get('mode')==35 and (s['retail']['word']>>2)&3==2
            assert s['primaryMap']==0 and s['secondaryMap']==1 and len(s['tevProgram']['stages'])==3
        info=json.loads((out/'bank.json').read_text());assert not info['clr'] and not info['srt'] and not info['pat']
        assert 'Fallback material: '+material not in doc['limitations']
        print('PASS temporary actual BRRES',key,material,'mode35, source material, bindings, empty material animation')
    key='rd_dx_119_0';folder=ROOT/'assets/courses'/key;baseline=ROOT/'build/dx-feedback-11/shared-third-real-staging-02'/key/'export/model.json'
    old=json.loads(baseline.read_text());oldshape={(m['name'],s['name'],s['material']):s for m in old['models'] for s in m['shapes']}
    for enabled in (False,True):
        out=temp/('third-gated' if enabled else 'third-untrusted');out.mkdir()
        env={**os.environ,'MKW_FREEZE_NONLINEAR_UV':'1','MKW_COURSE_MATERIALS':'1','MKW_RETAIL_LIGHTING':'1',
             'MKW_TEXTURE_SOURCES':os.pathsep.join(str(p) for p in sorted(folder.glob('*.brres')) if p.name!='map_model.brres')}
        if enabled:env['MKW_SHARED_THIRD_COURSE']=key
        else:env.pop('MKW_SHARED_THIRD_COURSE',None)
        subprocess.run(['node',str(bundle/'export_brres.mjs'),str(folder/'course_model.brres'),str(out)],cwd=ROOT,env=env,check=True,stdout=subprocess.DEVNULL)
        doc=json.loads((out/'model.json').read_text());selected=[(m['name'],s) for m in doc['models'] for s in m['shapes'] if (s.get('reflection') or {}).get('mode')==36]
        if not enabled:assert not selected;continue
        legacy=[(m['name'],s) for m in doc['models'] for s in m['shapes'] if (s.get('reflection') or {}).get('mode')==32]
        assert len(selected)==3 and len(legacy)==3
        for model,s in selected+legacy:
            previous=oldshape[(model,s['name'],s['material'])]
            assert s['sourceMaterial']==previous['sourceMaterial'] and s['tevProgram']==previous['tevProgram'] and s['reflection']==previous['reflection']
    print('PASS three legacy normal programs, mode36 source profiles and missing-context rejection')
