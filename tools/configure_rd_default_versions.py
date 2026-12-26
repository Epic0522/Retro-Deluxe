#!/usr/bin/env python3
"""Default to the first presented style; shorten the SW2 title. Source only."""
from pathlib import Path
import hashlib,json,re
R=Path(__file__).resolve().parents[1]
POLICY='project/rd-default-version-policy-20261106.json'
RETIRE={'dx:71:1','dx:88:1'}
CITIES={*range(160,170),171,176}
def read(p):return json.loads(p.read_text())
def write(p,v):p.write_text(json.dumps(v,ensure_ascii=False,indent=2)+'\n')
def ordered(c):
    a=[e for cat in c['categories']for e in cat['entries']]
    return [e for e in a if not e['variant']]+[e for e in a if e['variant']]
def rank(e):
    if e['index']in CITIES:
        route=re.fullmatch(r'Route(\d+)',e['variant_label'])
        return (int(route.group(1))if route else 0,e['variant'])
    kind=e['variant_type'];return (1 if kind&1 else 2 if kind&2 else 4,e['variant'])
def main():
    p=R/'project/deluxe-official-catalog.json';catalog=read(p);old=ordered(catalog);oldkeys=[e['key']for e in old]
    races=next(c for c in catalog['categories']if c['category']=='dx');retired=[e for e in races['entries']if e['key']in RETIRE]
    for e in retired:assert not e.get('selectable',True)
    entries=[e for e in races['entries']if e['key']not in RETIRE];changes=[]
    for index in range(204):
        family=[e for e in entries if e['index']==index];current=next(e for e in family if not e['variant'])
        first=min([e for e in family if e.get('selectable',True)],key=rank)
        if first['key']!=current['key']:
            changes.append(dict(index=index,before=current['key'],after=first['key'],beforeLabel=current['variant_label'],afterLabel=first['variant_label']))
            current['variant'],first['variant']=first['variant'],0
        first['name']=first['family_name']
    question=next(e for e in entries if e['index']==154)
    for field in ['name','family_name','display_name']:question[field]=question[field].replace('Question Block','? Block')
    races['entries']=sorted([e for e in entries if not e['variant']],key=lambda e:e['index'])+sorted([e for e in entries if e['variant']],key=lambda e:(e['index'],e['variant']))
    races['variants']=sum(bool(e['variant'])for e in entries)
    catalog['default_version_policy']=POLICY
    catalog['short_name_policy']={'dx:154:0':'SW2 Great ? Block Ruins; source filename/record key retained'}
    write(p,catalog);new=ordered(catalog);keys=[e['key']for e in new];cur={e['key']:e for e in new};assert len(keys)==410
    for name in ['rd_map_assets.hpp','rd_authored_maps.hpp','rd_map_coverage.hpp']:
        p=R/'include/mkw'/name;lines=p.read_text().splitlines();values=[s for s in lines if s.startswith('{')];assert len(values)==len(oldkeys)
        lookup=dict(zip(oldkeys,values));values=iter(lookup[k]for k in keys);out=[]
        for line in lines:
            if not line.startswith('{'):out.append(line);continue
            try:out.append(next(values).rstrip(',')+',')
            except StopIteration:pass
        p.write_text('\n'.join(out)+'\n')
    p=R/'include/mkw/race_intro_layout.hpp';s=p.read_text();s=re.sub(r'(IntroCourseNames\[\]\s*=\s*\{).*?(\};)',lambda m:m[1]+','.join(json.dumps(e.get('display_name',e['name']))for e in new)+m[2],s,flags=re.S);p.write_text(s)
    p=R/'build/rd-art-overview/bindings.json';d=read(p);d['maps']=[e for e in d['maps']if e['key']in cur]
    for e in d['maps']:e['index']=keys.index(e['key'])
    write(p,d)
    p=R/'project/dx81-primary-policy.json';d=read(p);d.update(after_count=len(keys),active_keys=keys,active_legacy_indices=[e['legacy_index']for e in new],old_to_new=[keys.index(k)if k in cur else -1 for k in d['legacy_keys']],old_selection_variants=[cur[k]['variant']if k in cur else 0 for k in d['legacy_keys']]);d['manual_removed_versions']=sorted(set(d['manual_removed_versions'])|RETIRE);d['default_version_policy']=POLICY;write(p,d)
    p=R/'project/rd-course-menu-edits-20261106.json';plan=read(p)
    for e in retired:
        if e['key']not in plan['removedKeys']:plan['removedKeys'].append(e['key']);plan['removedSourceEntries'].append(e)
    plan['removedKeys'].sort();plan.update(remaining=410,remainingRaces=370,selectableRaces=370,selectableTotal=410,newKeys=keys,defaultVersionPolicy=POLICY)
    plan['removedRuntimeIndices']=[i for i,k in enumerate(plan['previousCompactKeys'])if k in plan['removedKeys']]
    plan['extraCaptionKeys']=list(dict.fromkeys(plan.get('extraCaptionKeys',[])+['dx:154:0']))
    plan.setdefault('captionRenames',{}).update({'SW2 Great Question Block Ruins':'SW2 Great ? Block Ruins','SW2 Great Question Block Ruins (Original)':'SW2 Great ? Block Ruins'})
    plan['pendingResourcePublication']['excludeCoursePacks']=['packs/rd_'+k.replace(':','_')+'.pak'for k in plan['removedKeys']]
    plan['pendingResourcePublication']['sharedMusicToKeep']=['audio/tracks/0f6.brstm']
    write(p,plan)
    for name in ['course_lighting.hpp','course_bloom.hpp','course_bloom_banks.hpp','course_dof.hpp','rd_music_gain.hpp']:
        p=R/'include/mkw'/name
        p.write_text(''.join(s for s in p.read_text().splitlines(keepends=True)if not any('"rd_'+k.replace(':','_')+'"'in s or '"Race/Course/rd_'+k.replace(':','_')+'.szs"'in s for k in RETIRE)))
    contents={'rd_'+k.replace(':','_')for k in RETIRE}
    p=R/'include/mkw/rd_visual_feedback.hpp';s=p.read_text()
    for k in contents:s=re.sub('"'+k+'",?','',s)
    p.write_text(s.replace(',};','};'))
    for name in ['rd-static-water-omissions.json','rd-water-surfaces.json']:
        p=R/'project'/name;d=read(p)
        if isinstance(d['courses'],list):d['courses']=[s for s in d['courses']if s not in contents]
        else:
            for k in contents:d['courses'].pop(k,None)
        for field in ['materials','objects']:
            if isinstance(d.get(field),list):d[field]=[e for e in d[field]if e.get('content')not in contents]
        write(p,d)
    p=R/'project/rd-music-loudness.json';d=read(p);d['rows']=[e for e in d['rows']if e['key']not in RETIRE];d['nonstockVersions']=len({e['key']for e in d['rows']});d['catalogSha256']=hashlib.sha256((R/'project/deluxe-official-catalog.json').read_bytes()).hexdigest();write(p,d)
    p=R/'include/mkw/rd_menu_labels.inc';p.write_text(''.join(s for s in p.read_text().splitlines(keepends=True)if not any('"'+e['display_name']+'"'in s for e in retired)))
    p=R/'project/rd-variant-category-policy-20261106.json';d=read(p);d['decisions']=[e for e in d['decisions']if e['key']not in RETIRE];d['default_version_policy']=POLICY;write(p,d)
    write(R/POLICY,dict(schema=1,defaultKeys=[e['key']for e in new[:204]],allCategoriesFirst=True,categoryOrder=['Original','Remake','Alts'],cityRoutesNumeric=True,seasons=['Spring','Summer','Autumn','Winter'],sourceKeysAndAssetsRetained=True,changes=changes,retiredDisabledKeys=sorted(RETIRE),sharedMusicRetained='audio/tracks/0f6.brstm',noBuild=True))
    print('410 source entries;',len(changes),'defaults moved to first; SW2 title shortened; two disabled entries retired')
if __name__=='__main__':main()
